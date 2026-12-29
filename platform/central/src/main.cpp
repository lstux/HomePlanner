#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include "board.h"
#include "draw.h"
#include "gfx.h"
#include "version.h"
#include "config.h"
#include "screen.h"
#include "screen_state.h"
#include "life.h"
#include "weather_fetch.h"
#include <sys/time.h>
#include <time.h>
#include "api.h"
#include "peer.h"
#include "bins.h"
#include "remote.h"
#include "update.h"
#include "env.h"
#if HP_HAS_TOUCH
#include "screen_dash.h"
#endif
#include "sd_journal_store.h"
#include "home/journal_rotation.h"
#include <esp_system.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <errno.h>
namespace {
constexpr char kJournalDir[]="/sd/home";
constexpr uint32_t kStaTimeoutMs=12000,kWifiGraceMs=30000,kWifiRetryMs=120000;
WebServer server(80); DNSServer dns; Preferences prefs;
home::RotatingJournal* rotation=nullptr; home::JournaledSyncCore* journal=nullptr;
bool sdOk=false,journalOk=false,apMode=false,httpStarted=false,otaWriting=false,otaComplete=false;
hpui::ScreenState screen; String shown;
String otaToken,hpHost; uint32_t bootButtonAt=0; bool bootWasDown=false;
// Compaction du journal quand il devient gros ; depuis loop(), donc jamais pendant une requête.
void maintainJournal(){if(!rotation||!rotation->compactionDue())return;uint32_t start=millis();if(rotation->compact())Serial.printf("[JOURNAL] compacted to gen %lu, %llu bytes in %lu ms\n",(unsigned long)rotation->generation(),(unsigned long long)journal->bytes(),(unsigned long)(millis()-start));else Serial.printf("[JOURNAL] compaction failed: %s\n",rotation->error().c_str());journalOk=journal->healthy();}
// Routines en cours et ville de la météo, relues quand les données changent ou toutes les 5 s.
std::vector<hpui::RoutineView> views; bool hasPlace=false; double placeLat=0,placeLon=0;
// Poubelles (rappel de la veille ou du jour) et courses, sur les centrales tactiles ; « sortie » se valide d'un toucher
// et reste annulable une minute.
bool binsDirty=true;
#if HP_HAS_ENV
// Capteur d'ambiance (BMP/BME) : cherché au démarrage et tant qu'il manque, puis une mesure par minute ;
// perdu après trois lectures ratées de suite.
hpenv::Sensor envSensor; hpenv::Reading envReading; uint32_t envAt=0; int envFails=0; bool envFound=false,envTried=false;
void pollEnv(){
  const uint32_t now=millis();
  if(envTried&&now-envAt<(envFound?60000u:30000u))return;
  envTried=true;envAt=now;
  hpenv::Bus& bus=boardEnvBus();
  if(!envFound){envFound=envSensor.begin(bus);if(envFound)Serial.printf("[ENV] %s found\n",hpenv::chipName(envSensor.chip()));}
  if(!envFound)return;
  const hpenv::Reading r=envSensor.read(bus);
  if(r.ok){envReading=r;envFails=0;}
  else if(++envFails>=3){envReading=hpenv::Reading();envFound=false;envFails=0;Serial.println("[ENV] sensor lost");}
}
#endif
#if HP_HAS_TOUCH
std::string binsJson,shoppingJson,todoJson,binsMarkedNames; hpbins::Reminder binsDue; std::vector<std::string> binsMarked; uint32_t binsMarkedAt=0; bool binsMarkedOn=false;
// Tableau de bord : ce qu'il montre, l'onglet affiché et les réglages d'écran de cette centrale.
HpDash board; dash::Navigation nav; dash::ScreenSettings screenCfg=dash::screenSettings("",""); std::string today;
constexpr uint32_t kBinsUndoMs=60000;
std::string binsNames(const hpbins::Reminder& r){std::string out;for(const auto& item:r.items){std::string word=item.name.substr(0,item.name.find(' '));out+=(out.empty()?"":" + ")+word;}return out;}
void refreshBins(const struct tm& t,const std::string& familyJson){
  binsDue=hpbins::reminder(familyJson,binsJson,t.tm_year+1900,t.tm_mon+1,t.tm_mday,t.tm_hour);
  if(binsMarkedOn&&millis()-binsMarkedAt>=kBinsUndoMs)binsMarkedOn=false;
}
HpBins binsState(){return binsMarkedOn?BINS_DONE:binsDue.when!=hpbins::WHEN_NONE?BINS_DUE:BINS_NONE;}
uint64_t nowMs(){struct timeval tv;gettimeofday(&tv,nullptr);return static_cast<uint64_t>(tv.tv_sec)*1000+tv.tv_usec/1000;}
// Écrit sur la principale, ou sur cette centrale si c'est elle.
bool writeShared(const char* type,const char* id,const std::function<std::string(const std::string&)>& change){return hpIsSatellite()?hpPeerUpdate(type,id,change):hpEntityUpdate(type,id,change);}
// Écrit « sorties » (ou l'annule).
bool writeBins(const std::vector<std::string>& keys,bool out){
  const uint64_t ms=nowMs();
  return writeShared("list","bins",[&](const std::string& current){return hpbins::mark(current,keys,out,ms);});
}
// Un toucher sur le bouton des poubelles : les valide, ou annule pendant la minute qui suit.
void tapBins(){
  const HpBins state=binsState();
  if(state==BINS_NONE)return;
  if(state==BINS_DUE){
    std::vector<std::string> keys;for(const auto& item:binsDue.items)keys.push_back(item.key);
    if(writeBins(keys,true)){binsMarked=keys;binsMarkedNames=binsNames(binsDue);binsMarkedAt=millis();binsMarkedOn=true;Serial.println("[BINS] marked out");}
    else Serial.println("[BINS] could not save");
  }else{
    if(writeBins(binsMarked,false)){binsMarkedOn=false;Serial.println("[BINS] undone");}
    else Serial.println("[BINS] could not undo");
  }
}
// Coche ou décoche une étape de la routine affichée, ou un article de courses.
void tapStep(size_t column,size_t index){
  if(column>=board.routine.columns.size()||index>=board.routine.columns[column].steps.size())return;
  const std::string entity=board.routine.columns[column].entity;const dash::Step step=board.routine.columns[column].steps[index];const int64_t ms=nowMs();
  if(!writeShared("progress",entity.c_str(),[&](const std::string& current){return dash::markStep(current,today,step.id,!step.done,ms);}))Serial.println("[ROUTINE] could not save");
}
void tapItem(size_t index){
  const bool todo=nav.tab==dash::TODO;const std::vector<dash::Item>& list=todo?board.todo:board.shopping;
  if(index>=list.size())return;
  const dash::Item item=list[index];const uint64_t ms=nowMs();
  if(!writeShared("list",todo?"todo":"shopping",[&](const std::string& current){return dash::markItem(current,item.id,!item.done,ms);}))Serial.println(todo?"[TODO] could not save":"[SHOPPING] could not save");
}
#endif
void refreshLife(){
  static uint64_t sequence=UINT64_MAX; static uint32_t last=0; static hp::Config family; static std::string familyJson;
  const bool sat=hpIsSatellite();
  if(!sat&&!journal)return;
  const uint64_t current=sat?hpMirror().sequence:journal->core().lastSequence();
  const bool changed=current!=sequence;
#if !HP_HAS_TOUCH
  // Une donnée reçue (case cochée, ajout...) rallume l'écran ; la synchro sans changement n'écrit rien.
  // Les écrans tactiles suivent leurs plages d'extinction.
  if(changed&&sequence!=UINT64_MAX)screen.activity(millis());
#endif
  if(!changed&&!binsDirty&&millis()-last<5000)return;
  sequence=current;last=millis();binsDirty=false;
  std::map<std::string,std::string> progress;
  const auto takeFamily=[&](const std::string& json){
    if(familyJson==json)return;
    familyJson=json;
    if(!hp::parseConfig(familyJson.c_str(),family))family=hp::Config();
    hasPlace=hpui::weatherPlace(familyJson.c_str(),placeLat,placeLon);
    hpUpdateSetAuto(hpUpdateAutoFrom(familyJson));
#if HP_HAS_TOUCH
    screenCfg=dash::screenSettings(familyJson,hpIsSatellite()?std::string(hpPeerName().c_str()):std::string("primary"));
#endif
  };
#if HP_HAS_TOUCH
  std::vector<std::string> events;
#endif
  if(sat){progress=hpMirror().progress;if(changed&&hpMirror().known)takeFamily(hpMirror().family);
#if HP_HAS_TOUCH
    binsJson=hpMirror().bins;shoppingJson=hpMirror().shopping;todoJson=hpMirror().todo;
    for(const auto& list:hpMirror().events)events.push_back(list.second);
#endif
  }
  else{
#if HP_HAS_TOUCH
    binsJson.clear();shoppingJson.clear();todoJson.clear();
#endif
  for(const auto& item:journal->core().entities()){
    const home::Entity& e=item.second;
    if(e.deleted)continue;
    if(e.entity_type=="progress")progress[e.entity_id.c_str()]=e.payload.c_str();
    else if(changed&&e.entity_type=="config"&&e.entity_id=="family")takeFamily(e.payload.c_str());
#if HP_HAS_TOUCH
    else if(e.entity_type=="list"&&e.entity_id=="bins")binsJson=e.payload;
    else if(e.entity_type=="list"&&e.entity_id=="shopping")shoppingJson=e.payload;
    else if(e.entity_type=="list"&&e.entity_id=="todo")todoJson=e.payload;
    else if(e.entity_type=="list"&&e.entity_id.compare(0,6,"events")==0)events.push_back(e.payload);
#endif
  }}
  views.clear();
#if HP_HAS_TOUCH
  board.agenda.clear();board.routine=dash::Routine();
  // Pendant qu'on fait les courses, les lignes ne bougent pas sous le doigt.
  std::vector<dash::Item> items=dash::shopping(shoppingJson);
  if(nav.tab==dash::SHOPPING)dash::keepOrder(items,board.shopping);
  board.shopping.swap(items);
  std::vector<dash::Item> tasks=dash::shopping(todoJson);
  if(nav.tab==dash::TODO)dash::keepOrder(tasks,board.todo);
  board.todo.swap(tasks);
#endif
  struct timeval tv;gettimeofday(&tv,nullptr);
  if(tv.tv_sec<=1700000000)return;
  struct tm t;localtime_r(&tv.tv_sec,&t);char date[12];strftime(date,sizeof(date),"%Y-%m-%d",&t);
  hpui::Moment now;now.date=date;now.weekday=t.tm_wday;now.minute=t.tm_hour*60+t.tm_min;now.ms=static_cast<int64_t>(tv.tv_sec)*1000+tv.tv_usec/1000;
  views=hpui::routineViews(family,progress,now);
#if HP_HAS_TOUCH
  refreshBins(t,familyJson);
  today=date;
  board.agenda=dash::agenda(familyJson,events,today,now.minute);
  board.routine=dash::routine(familyJson,progress,now);
#endif
}
hpui::Mode screenMode(){
#if HP_HAS_TOUCH
  struct tm t={};const time_t clock=time(nullptr);int minute=-1;if(clock>1700000000){localtime_r(&clock,&t);minute=t.tm_hour*60+t.tm_min;}
  screen.schedule(dash::inOffWindow(screenCfg,minute),screenCfg.delay_ms);
#endif
  return screen.mode(apMode||(!hpIsSatellite()&&(!sdOk||!journalOk)),millis(),!views.empty());}
// Redessine seulement quand le contenu change.
void drawScreen(){
#ifdef HP_CAN_FLIP
  // Écran retourné par le réglage de l'application : l'orientation change avant le redessin (la signature en tient compte).
  static bool flipped=false;
  if(screenCfg.flip!=flipped){flipped=screenCfg.flip;boardFlip(flipped);shown="";}
#endif
#if HP_HAS_TOUCH
  // Une routine qui commence rallume l'écran et passe devant ; sans toucher, on y revient.
  static bool routine=false;if(!views.empty()&&!routine)screen.wake(millis());routine=!views.empty();
  nav.update(routine,millis(),screenCfg.delay_ms);
#endif
  const hpui::Mode mode=screenMode();
  const String ip=apMode?WiFi.softAPIP().toString():WiFi.localIP().toString(),ssid=apMode?hpConfig.apSsid:WiFi.SSID();
  struct tm t={};const time_t now=time(nullptr);const bool timeKnown=now>1700000000;if(timeKnown)localtime_r(&now,&t);
  const int minute=timeKnown?t.tm_hour*60+t.tm_min:-1;
  #ifdef HP_EPAPER
  const bool night=false;  // e-paper : toujours le thème clair
#else
  const bool night=hpIsNight(minute);
#endif
  hpSetNight(night);
  // Cette centrale demande à rejoindre la principale : message d'attente à la place du reste.
  String next(static_cast<int>(mode));
#if HP_HAS_TOUCH
  if(mode==hpui::IDLE){
    const hpui::Forecast& sky=hpWeather();char date[12]="";if(timeKnown)strftime(date,sizeof(date),"%Y-%m-%d",&t);
    board.tab=nav.tab;board.page=nav.page;board.minute=minute;board.day=t.tm_mday;board.month=t.tm_mon+1;board.weekday=t.tm_wday;
    board.weather=sky;board.weather.known=timeKnown&&sky.known&&sky.date==date;board.place=hasPlace;
#ifdef HP_HAS_BATTERY
    {const int b=boardBatteryPercent();board.battery=b<0?-1:(b+2)/5*5;}
#endif

    if(nav.tab==dash::WEATHER||nav.tab==dash::HOME){board.outlook=hpOutlook();board.outlook.known=board.outlook.known&&board.weather.known;}else board.outlook=hpui::Outlook();board.live=!views.empty();board.satellite=hpIsSatellite();
#if HP_HAS_ENV
    board.env=HpEnv();
    if(envReading.ok){board.env.known=true;board.env.tenths=static_cast<int>(lroundf(envReading.temperature*10));if(envReading.humidity>=0)board.env.humidity=static_cast<int>(lroundf(envReading.humidity));if(envReading.pressure>=0)board.env.pressure=static_cast<int>(lroundf(envReading.pressure));}
#endif
    board.bins=binsState();board.binsNames=binsMarkedOn?binsMarkedNames:binsNames(binsDue);board.binsWhen=binsDue.when==hpbins::WHEN_EVE?"Ce soir":"Ce matin";
    next+=hpDashSignature(board).c_str();
  }
#else
  size_t index=0;hpui::Page page=hpui::PAGE_CLOCK;
  if(mode==hpui::IDLE&&timeKnown){
    char today[12];strftime(today,sizeof(today),"%Y-%m-%d",&t);
    const hpui::Forecast& sky=hpWeather();
    page=hpui::idlePage(millis(),views.size(),sky.known&&sky.date==today,index);
  }
  if(mode==hpui::IDLE){
    next+=String("/")+minute+"/"+static_cast<int>(page);
    if(page==hpui::PAGE_ROUTINE){const hpui::RoutineView& v=views[index];next+=String("/")+v.name.c_str()+"/"+static_cast<int>(v.mood)+"/"+hpui::gaugeShort(v.slack).c_str()+(v.done?"d":"")+(v.passed?"p":"")+v.target.c_str()+v.target_minute;}
    if(page==hpui::PAGE_WEATHER){const hpui::Forecast& f=hpWeather();next+=String("/")+static_cast<int>(f.sky)+"/"+f.tmin+"/"+f.tmax;}
  }
#endif
  else if(mode==hpui::PAIRING)next+=hpKey();
  else if(mode!=hpui::OFF)next+=ip+ssid+hpKey()+(sdOk?"s":"")+(journalOk?"j":"")+(apMode?"a":"")+(hpIsSatellite()?(hpMirror().reachable?"S":"s"):"")+(hpUpdate().newer?hpUpdate().latest:String());
  next+=night?"/n":"/d";
  if(hpPeerState()==PEER_WAITING&&mode!=hpui::OFF){
    const String waiting=String("w")+(night?"n":"d");
    if(waiting==shown)return;
    shown=waiting;lcdBacklight(hpTheme().backlight);
    hpScreenMessage("Je rejoins la maison","Accepte sur la centrale (bouton)");
    return;
  }
#ifdef HP_EPAPER
  if(next==shown){lcdPresent();return;}  // réessaie un rafraîchissement reporté faute de mémoire
#endif
  if(next==shown)return;
  const bool wasOff=shown.startsWith("0")||!shown.length();
  shown=next;
  if(mode==hpui::OFF){lcdBacklight(0);return;}
#if HP_HAS_TOUCH
  if(mode==hpui::IDLE)nav.page=hpDashDraw(board);
#else
  if(mode==hpui::IDLE&&page==hpui::PAGE_ROUTINE)hpScreenRoutine(minute,views[index]);
  else if(mode==hpui::IDLE&&page==hpui::PAGE_WEATHER)hpScreenWeather(minute,hpWeather());
  else if(mode==hpui::IDLE){
    HpHome home;home.minute=minute;home.day=t.tm_mday;home.month=t.tm_mon+1;
    hpScreenIdle(home);
  }
#endif
  else if(mode==hpui::PAIRING)hpScreenPairing(hpKey().c_str());
  else{HpStatus s;s.sd=sdOk;s.journal=journalOk;s.ap=apMode;s.apPass=!apMode?"":hpApOpen()?"":hpConfig.apCustom?nullptr:hpConfig.apPassword.c_str();s.ip=ip.c_str();s.wifi=ssid.c_str();s.host=hpHost.c_str();s.key=hpKey().c_str();s.satellite=hpIsSatellite();s.primary=hpPrimaryAddress().c_str();s.primaryOk=hpMirror().reachable;auto shortV=[](const String& v){const int d=v.indexOf('-');return d>0?v.substring(0,d):v;};const String ver=shortV(HP_FIRMWARE),upd=hpUpdate().newer?shortV(hpUpdate().latest):String();s.version=ver.c_str();s.update=upd.c_str();hpScreenInfo(s);}
  const int light=hpTheme().backlight;static int lit=-1;
  if(wasOff||light!=lit)lcdBacklight(light);
  lit=light;
  lcdPresent();
}
void sendJson(int code,JsonDocument& doc){String body;serializeJson(doc,body);hpCors(server);server.send(code,"application/json; charset=utf-8",body);}
void sendError(int code,const char* msg){StaticJsonDocument<192>d;d["ok"]=false;d["error"]=msg;sendJson(code,d);}
void handleHealth(){StaticJsonDocument<1280>d;d["ok"]=true;d["product"]="Home";d["firmware"]=HP_FIRMWARE;d["board"]=HP_BOARD_ID;d["reset_reason"]=(int)esp_reset_reason();d["devices"]=hpDeviceCount();d["role"]=hpIsSatellite()?"satellite":"primary";if(hpIsSatellite()){d["primary"]=hpPrimaryAddress();d["primary_reachable"]=hpMirror().reachable;}d["protocol_version"]=1;d["schema_version"]=1;d["storage"]="sd-journal";d["sd_mounted"]=sdOk;d["journal_healthy"]=journalOk&&journal&&journal->healthy();d["wifi_connected"]=!apMode&&WiFi.status()==WL_CONNECTED;d["ap_mode"]=apMode;d["ip"]=(apMode?WiFi.softAPIP():WiFi.localIP()).toString();d["last_sequence"]=journal?journal->core().lastSequence():0;d["journal_bytes"]=journal?journal->bytes():0;d["journal_generation"]=rotation?rotation->generation():0;
#ifdef HP_HAS_BATTERY
if(boardBatteryMv()>0){d["battery_percent"]=boardBatteryPercent();d["battery_mv"]=boardBatteryMv();}
#endif
hpUpdateJson(d.createNestedObject("update"));sendJson(200,d);}
void handleOptions(){hpCors(server);server.send(204,"text/plain","");}
String portalPage(){return String(F("<!doctype html><html lang='fr'><meta charset='utf-8'><meta name='viewport' content='width=device-width,initial-scale=1'><title>HomePlanner Wi-Fi</title><style>body{font:16px system-ui;max-width:520px;margin:32px auto;padding:0 18px;background:#101827;color:#f4f6fb}input,button{box-sizing:border-box;width:100%;padding:13px;margin:8px 0;border-radius:8px;border:1px solid #526078}button{background:#49b6d2;color:#08121d;font-weight:700}</style><h1>HomePlanner</h1><p>Configuration du Wi-Fi</p><form method='post' action='/wifi'><button type='button' id='sc'>Rechercher les réseaux</button><div id='nets'></div><label>Réseau Wi-Fi (SSID)</label><input name='ssid' id='ssid' maxlength='32' required><label>Mot de passe</label><input name='password' type='password' maxlength='63'><button>Enregistrer et redémarrer</button></form><form method='post' action='/_cfg/appass'><h3>Mot de passe de ce point d\'accès</h3><p>Au moins 8 caractères. Vide : mot de passe par défaut.</p><input name='appass' type='password' minlength='8' maxlength='63'><button>Changer le mot de passe</button></form><p>Adresse du portail : 192.168.4.1</p><script>var n=document.getElementById('nets'),b=document.getElementById('sc');b.onclick=function(){b.disabled=true;b.textContent='Recherche…';fetch('/wifi/scan').then(function(r){return r.json()}).then(function(l){n.innerHTML='';l.forEach(function(w){var x=document.createElement('button');x.type='button';x.textContent=(w.lock?'🔒 ':'')+w.ssid+' ('+w.rssi+' dBm)';x.onclick=function(){document.getElementById('ssid').value=w.ssid};n.appendChild(x)});if(!l.length)n.textContent='Aucun réseau trouvé.'}).catch(function(){n.textContent='Recherche impossible.'}).then(function(){b.disabled=false;b.textContent='Rechercher les réseaux'})};</script></html>"));}
bool setupOnly(){if(apMode)return true;server.send(403,"text/plain; charset=utf-8","Configuration possible uniquement depuis le point d'acces de la centrale (bouton BOOT 5 s).");return false;}
void handlePortal(){if(!setupOnly())return;server.send(200,"text/html; charset=utf-8",portalPage());}
void handleWifiScan(){if(!setupOnly())return;int n=WiFi.scanNetworks();DynamicJsonDocument d(2048);JsonArray l=d.to<JsonArray>();for(int i=0;i<n&&l.size()<20;i++){String id=WiFi.SSID(i);if(!id.length())continue;bool dup=false;for(JsonObject o:l)if(id==o["ssid"].as<String>())dup=true;if(dup)continue;JsonObject o=l.createNestedObject();o["ssid"]=id;o["rssi"]=WiFi.RSSI(i);o["lock"]=WiFi.encryptionType(i)!=WIFI_AUTH_OPEN;}WiFi.scanDelete();String out;serializeJson(d,out);server.send(200,"application/json",out);}
void handleWifiSave(){if(!setupOnly())return;String ssid=server.arg("ssid"),pass=server.arg("password");ssid.trim();if(!ssid.length()||ssid.length()>32||pass.length()>63){server.send(400,"text/plain","SSID ou mot de passe invalide");return;}hpConfigAddNetwork(ssid,pass);hpConfigSave();server.send(200,"text/html; charset=utf-8","<meta charset=utf-8><h2>Configuration enregistrée</h2><p>Redémarrage...</p>");delay(900);ESP.restart();}
void handleApPass(){if(!setupOnly())return;String p=server.arg("appass");if(p.length()&&p.length()<8){server.send(400,"text/plain; charset=utf-8","8 caractères au moins");return;}hpApSetPassword(p);hpConfigSave();server.send(200,"text/html; charset=utf-8","<meta charset=utf-8><h2>Mot de passe enregistré</h2><p>Redémarrage...</p>");delay(900);ESP.restart();}
void handleForget(){if(!setupOnly())return;hpConfigClear();server.send(200,"text/plain","Wi-Fi effacé. Redémarrage...");delay(500);ESP.restart();}
// Mise à jour par Wi-Fi : le jeton de service (NVS « ota », commande série ota-token) ou la clé d'un téléphone admin.
// Sur un satellite, c'est la principale qui dit si la clé est celle d'un admin. Vérifié une fois au début de l'envoi.
bool otaGranted=false;
bool otaCheck(){
  if(!otaToken.isEmpty()&&server.header("X-HomePlanner-OTA")==otaToken)return true;
  const String phone=server.header(HP_KEY_HEADER);if(phone.isEmpty())return false;
  return hpIsSatellite()?hpPeerAdminCheck(phone.c_str()):hpAdminKey(phone.c_str());
}
void handleOtaUpload(){HTTPUpload&u=server.upload();
  if(u.status==UPLOAD_FILE_START){otaComplete=false;otaWriting=false;otaGranted=otaCheck();if(!otaGranted){Serial.println("[OTA] refused");return;}otaWriting=Update.begin(UPDATE_SIZE_UNKNOWN);if(!otaWriting)Update.printError(Serial);else Serial.println("[OTA] start");}
  else if(!otaGranted)return;
  else if(u.status==UPLOAD_FILE_WRITE){if(otaWriting&&Update.write(u.buf,u.currentSize)!=u.currentSize){Update.printError(Serial);otaWriting=false;Update.abort();}}
  else if(u.status==UPLOAD_FILE_END){if(otaWriting){otaComplete=Update.end(true);if(otaComplete)Serial.printf("[OTA] %u bytes écrits\n",u.totalSize);else Update.printError(Serial);}otaWriting=false;}
  else if(u.status==UPLOAD_FILE_ABORTED){Update.abort();otaWriting=false;}}
void handleOtaResult(){if(!otaGranted){sendError(401,"ota_not_allowed");return;}const bool good=otaComplete&&!Update.hasError();otaGranted=false;otaComplete=false;if(!good){sendError(500,"ota_update_failed");return;}StaticJsonDocument<128>d;d["ok"]=true;d["message"]="update_valid_rebooting";sendJson(200,d);delay(500);ESP.restart();}
// Mise à jour depuis le site : GET lit l'état (?check=1 relit le site), POST (admin) lance l'installation.
void handleUpdateInfo(){if(server.arg("check")=="1"&&!apMode)hpUpdateCheck();StaticJsonDocument<384>d;d["ok"]=true;hpUpdateJson(d.createNestedObject("update"));sendJson(200,d);}
void handleUpdateStart(){if(!otaCheck()){sendError(401,"ota_not_allowed");return;}if(apMode){sendError(503,"no_internet");return;}hpUpdateRequest();StaticJsonDocument<128>d;d["ok"]=true;d["message"]="update_started";sendJson(202,d);}
void startHttp(){const char*headers[]={"Origin","X-HomePlanner-OTA",HP_KEY_HEADER,"X-HP-Firmware","X-HP-Board"};server.collectHeaders(headers,5);if(!hpIsSatellite())hpApiRegister(server,journal);server.on("/",HTTP_GET,handlePortal);server.on("/_cfg",HTTP_GET,handlePortal);server.on("/wifi",HTTP_POST,handleWifiSave);server.on("/wifi/scan",HTTP_GET,handleWifiScan);server.on("/_cfg/forget",HTTP_POST,handleForget);server.on("/_cfg/appass",HTTP_POST,handleApPass);server.on("/api/v1/health",HTTP_GET,handleHealth);server.on("/api/v1/health",HTTP_OPTIONS,handleOptions);server.on("/api/v1/ota",HTTP_OPTIONS,handleOptions);server.on("/api/v1/update",HTTP_OPTIONS,handleOptions);server.on("/api/v1/update",HTTP_GET,handleUpdateInfo);server.on("/api/v1/update",HTTP_POST,handleUpdateStart);server.on("/api/v1/ota",HTTP_POST,handleOtaResult,handleOtaUpload);server.onNotFound([](){if(apMode){server.sendHeader("Location","http://192.168.4.1/");server.send(302,"text/plain","");}else sendError(404,"not_found");});server.begin();httpStarted=true;Serial.println("[HTTP] server started");}
void startAp(){apMode=true;WiFi.disconnect(true);WiFi.mode(WIFI_AP_STA);WiFi.softAP(hpConfig.apSsid.c_str(),hpApOpen()?nullptr:hpConfig.apPassword.c_str());dns.start(53,"*",WiFi.softAPIP());if(!httpStarted)startHttp();Serial.printf("[WiFi] AP %s (%s) ; portal http://192.168.4.1/\n",hpConfig.apSsid.c_str(),hpApOpen()?"ouvert":hpConfig.apCustom?"mot de passe personnalisé":hpConfig.apPassword.c_str());drawScreen();}
void startMdns(){MDNS.end();if(MDNS.begin(hpHost.c_str())){MDNS.addService("http","tcp",80);MDNS.addServiceTxt("http","tcp","role",hpIsSatellite()?"satellite":"primary");}
  // Heure française, dès qu'Internet répond.
  configTzTime(hpui::TZ_FRANCE,"fr.pool.ntp.org","pool.ntp.org");}
bool connectKnown(){for(uint8_t i=0;i<hpConfig.count;i++){String ssid=hpConfig.networks[i].ssid;Serial.printf("[WiFi] trying %s\n",ssid.c_str());WiFi.begin(ssid.c_str(),hpConfig.networks[i].password.c_str());uint32_t start=millis();while(WiFi.status()!=WL_CONNECTED&&millis()-start<kStaTimeoutMs)delay(100);if(WiFi.status()==WL_CONNECTED){apMode=false;Serial.printf("[WiFi] connected: %s\n",WiFi.localIP().toString().c_str());return true;}WiFi.disconnect();}return false;}
// Perte du Wi-Fi : 30 s de grâce (reconnexion automatique), puis point d'accès.
// Depuis le point d'accès, on réessaie les réseaux connus tant que personne n'y est connecté.
void maintainWifi(){static uint32_t lostAt=0,lastRetry=0;uint32_t now=millis();if(!apMode){if(WiFi.status()==WL_CONNECTED){lostAt=0;return;}if(!lostAt){lostAt=now;Serial.println("[WiFi] lost; waiting for reconnection");return;}if(now-lostAt<kWifiGraceMs)return;Serial.println("[WiFi] still lost; starting setup AP");lostAt=0;lastRetry=now;startAp();return;}if(!hpConfig.count||now-lastRetry<kWifiRetryMs||WiFi.softAPgetStationNum()>0)return;Serial.println("[WiFi] retrying saved networks");dns.stop();WiFi.softAPdisconnect(true);WiFi.mode(WIFI_STA);if(connectKnown()){startMdns();drawScreen();}else startAp();lastRetry=millis();}
// Satellite : 5 s puis relâcher efface le Wi-Fi ; 10 s puis relâcher le fait devenir la principale (carte SD à insérer).
constexpr uint32_t kPromoteMs=10000;
void handleButton(){bool down=digitalRead(HP_PIN_BUTTON)==LOW;if(down){if(!bootWasDown){bootWasDown=true;bootButtonAt=millis();}else if(!hpIsSatellite()&&millis()-bootButtonAt>=hpui::CLEAR_MS){Serial.println("[CFG] clearing Wi-Fi settings");hpConfigClear();hpConfigSave();delay(300);ESP.restart();}}else if(bootWasDown){bootWasDown=false;const uint32_t held=millis()-bootButtonAt;if(hpIsSatellite()&&held>=kPromoteMs){hpScreenMessage("Principale","Redémarrage...");hpPeerPromote();return;}if(hpIsSatellite()&&held>=hpui::CLEAR_MS){Serial.println("[CFG] clearing Wi-Fi settings");hpConfigClear();hpConfigSave();delay(300);ESP.restart();}if(held>=hpui::PRESS_MIN_MS&&held<hpui::HOLD_MS&&hpPairingButton()){Serial.println("[PAIRING] button");drawScreen();return;}
#ifdef HP_BUTTON_PAGES
  if(held>=hpui::PRESS_MIN_MS&&held<hpui::HOLD_MS&&screenMode()==hpui::IDLE){const uint32_t now=millis();nav.touch(now);screen.activity(now);nav.page++;binsDirty=true;refreshLife();drawScreen();return;}
#endif
  screen.release(held,millis());drawScreen();}}
#if HP_HAS_TOUCH
// Un toucher compte au relâchement. Écran éteint : il ne fait que rallumer. Sur les écrans d'infos et de code, un point
// marque l'endroit lu, pour vérifier la calibration.
void handleTouch(){static uint32_t lastRead=0,lastDown=0;static bool down=false;static int x=0,y=0,rawA=0,rawB=0;if(millis()-lastRead<25)return;lastRead=millis();int nx,ny,na,nb;if(touchRead(nx,ny,na,nb)){down=true;lastDown=millis();x=nx;y=ny;rawA=na;rawB=nb;return;}if(!down||millis()-lastDown<80)return;down=false;
  if(hpPeerState()==PEER_WAITING)return;
  const hpui::Mode mode=screenMode();Serial.printf("[TOUCH] x=%d y=%d raw=%d,%d\n",x,y,rawA,rawB);
  nav.touch(millis());
  if(mode==hpui::IDLE){
    screen.activity(millis());
    const HpHit hit=hpDashHit(x,y);
    switch(hit.action){
      case ACT_TAB:nav.open(static_cast<dash::Tab>(hit.arg),millis());break;
      case ACT_PAGE:nav.page=hit.arg;break;
      case ACT_BINS:tapBins();break;
      case ACT_STEP:tapStep(hit.arg,hit.step);break;
      case ACT_ITEM:tapItem(hit.arg);break;
      case ACT_PAIR:screen.tap(hpui::TAP_CODE,millis());break;
      case ACT_INFO:screen.tap(hpui::TAP_ELSEWHERE,millis());break;
      case ACT_OFF:screen.tap(hpui::TAP_SCREEN_OFF,millis());break;
      case ACT_NONE:return;
    }
    binsDirty=true;refreshLife();drawScreen();return;
  }
  screen.tap(hpTapZone(mode,apMode,x,y),millis());drawScreen();
  const hpui::Mode now=screenMode();if(now!=hpui::OFF&&now!=hpui::IDLE)drawRect(x-3,y-3,7,7,hpTheme().accent);}
#endif
}
#ifdef HP_KEY_NEXT
// Boutons de la carte (sans tactile) : onglet précédent, onglet suivant (page suivante : HP_PIN_BUTTON). Un bouton relâché compte ; il n'est
// pris en compte qu'après avoir été vu au repos (une entrée qui flotte ne déclenche pas de fausses touches).
void handleKeys(){
  static const int pins[2]={HP_KEY_PREV,HP_KEY_NEXT};
  static bool armed[2]={false,false},down[2]={false,false};static uint32_t since[2]={0,0};
  static const dash::Tab order[]={dash::HOME,dash::WEATHER,dash::AGENDA,dash::ROUTINE,dash::SHOPPING,dash::TODO,dash::MORE};
  constexpr int count=sizeof(order)/sizeof(order[0]);
  static bool begun=false;if(!begun){begun=true;for(int pin:pins)pinMode(pin,INPUT);}
  const uint32_t now=millis();int pressed=-1;
  for(int i=0;i<2;i++){
    const bool low=digitalRead(pins[i])==LOW;
    if(!low){armed[i]=true;if(down[i]&&now-since[i]>=40)pressed=i;down[i]=false;}
    else if(armed[i]&&!down[i]){down[i]=true;since[i]=now;}
  }
  if(pressed<0||hpPeerState()==PEER_WAITING)return;
  Serial.printf("[KEY] button %d\n",pins[pressed]);
  nav.touch(now);screen.activity(now);
  if(screenMode()!=hpui::IDLE){screen.tap(hpui::TAP_ELSEWHERE,now);drawScreen();return;}
  int at=0;for(int i=0;i<count;i++)if(order[i]==nav.tab)at=i;
  if(pressed==0)nav.open(order[(at+count-1)%count],now);
  else nav.open(order[(at+1)%count],now);
  binsDirty=true;refreshLife();drawScreen();
}
#endif
#ifdef HP_AUX_KEYS
// Boutons en plus de OK (sans tactile) : retour ramène à l'accueil (quitte les infos ou le code), haut et bas rallument l'écran.
// Un menu viendra plus tard.
void handleAux(){
  const int keys=boardKeys();if(!keys)return;
  const uint32_t now=millis();Serial.printf("[KEY] %s\n",keys&1?"back":keys&2?"up":"down");
  if((keys&1)&&screenMode()!=hpui::IDLE)screen.tap(hpui::TAP_ELSEWHERE,now);else screen.activity(now);
  drawScreen();
}
#endif
// Carte puis journal. Plusieurs essais : au branchement, la carte met parfois du temps à répondre.
static void startStorage(int attempts){
  for(int i=0;i<attempts&&!sdOk;i++){if(i)delay(300);sdOk=sdMount();}
  if(sdOk){struct stat st;if(stat(kJournalDir,&st)!=0&&mkdir(kJournalDir,0755)!=0)Serial.printf("[SD] mkdir failed: %d\n",errno);struct stat ds;if(stat(kJournalDir,&ds)==0&&S_ISDIR(ds.st_mode)){static home::SdJournalStore journalStore(kJournalDir);rotation=new home::RotatingJournal(journalStore);auto r=rotation->open();journalOk=r.ok;if(!r.ok)Serial.printf("[JOURNAL] recovery failed: %s\n",r.error.c_str());else{journal=rotation->journal();Serial.printf("[JOURNAL] gen %lu, %llu bytes, recovered seq %llu\n",(unsigned long)rotation->generation(),(unsigned long long)journal->bytes(),(unsigned long long)journal->core().lastSequence());}}}else Serial.println("[SD] unavailable; Wi-Fi diagnostics remain available");
}
void hpPairingRequested(uint32_t client){screen.askPairing(client,millis());}
void hpClientAuthorized(uint32_t client){screen.authorized(client);}
void setup(){boardPower();delay(250);Serial.begin(115200);uint32_t wait=millis();while(!Serial&&millis()-wait<1800)delay(10);Serial.println("\n=== HomePlanner " HP_FIRMWARE " : " HP_BOARD_NAME " ===");Serial.printf("[BOOT] reset reason %d (1 power-on, 3 software, 4 panic, 15 brown-out)\n",(int)esp_reset_reason());pinMode(HP_PIN_BUTTON,INPUT_PULLUP);if(!boardInit())Serial.println("[BOARD] LCD/SPI init failed");else hpScreenMessage("Démarrage",HP_FIRMWARE);hpConfigLoad();hpUpdateBegin();hpRemoteBegin();prefs.begin("homeplanner",false);otaToken=prefs.getString("ota","");prefs.end();const bool sat=hpPeerLoad();hpHost=sat?hpPeerHostname():hpConfig.hostname;if(!sat){hpScreenMessage("Carte SD","Lecture...");startStorage(3);}else{for(int i=0;i<2&&!sdOk;i++){if(i)delay(300);sdOk=sdMount();}if(sdOk){struct stat st;if(stat(kJournalDir,&st)!=0)mkdir(kJournalDir,0755);static home::SdJournalStore replicaStore(kJournalDir);hpPeerReplicaStore(&replicaStore);Serial.println("[REPLICA] SD found, journal copy enabled");}}WiFi.persistent(false);WiFi.setSleep(false);WiFi.setHostname(hpHost.c_str());WiFi.mode(WIFI_STA);hpKeyLoad();hpScreenMessage("Wi-Fi","Connexion...");
  if(connectKnown()){
    // Centrale neuve : y a-t-il déjà une centrale dans la maison ? Si oui, on demande à la rejoindre au lieu de prendre son nom.
    const bool skipSearch=hpPeerSkipSearch();const bool fresh=!sat&&!skipSearch&&hpDeviceCount()==0&&(!journal||journal->core().entities().empty());
    if(fresh){hpHost=hpPeerHostname();startMdns();hpScreenMessage("Recherche","d'une centrale...");if(!hpPeerSearch()){hpHost=hpConfig.hostname;startMdns();}}
    else startMdns();
    startHttp();drawScreen();
  }else startAp();Serial.println("[READY] s=status, compact, key, newkey, x=clear Wi-Fi, ota-token <secret>, devices, unpair-all, peer-forget, promote");}
void loop(){
#if HP_HAS_ENV
  pollEnv();
#endif
  if(apMode)dns.processNextRequest();if(httpStarted)server.handleClient();maintainJournal();handleButton();hpPeerTick(!apMode&&WiFi.status()==WL_CONNECTED);if(hpPeerGaveUp()){hpHost=hpConfig.hostname;startMdns();shown="";}
#if HP_HAS_TOUCH
handleTouch();
#ifdef HP_KEY_NEXT
handleKeys();
#endif
#ifdef HP_AUX_KEYS
handleAux();
#endif
#endif
static String line;while(Serial.available()){char c=(char)Serial.read();if(c=='\r')continue;if(c=='\n'){line.trim();if(line=="promote"&&hpIsSatellite()){hpPeerPromote();}
#ifdef HP_PIN_CONFIG
      else if(line=="pins"||line.startsWith("pins ")){boardPinsCommand(line);}
#endif
      else if(line=="compact"){if(rotation&&rotation->compact())Serial.printf("[JOURNAL] compacted to gen %lu, %llu bytes\n",(unsigned long)rotation->generation(),(unsigned long long)journal->bytes());else Serial.printf("[JOURNAL] compaction failed: %s\n",rotation?rotation->error().c_str():"no journal");}else if(line=="s")Serial.printf("mode=%s ip=%s sd=%s journal=%s heap=%u\n",apMode?"AP":"STA",(apMode?WiFi.softAPIP():WiFi.localIP()).toString().c_str(),sdOk?"ok":"error",journalOk?"ok":"error",(unsigned)ESP.getFreeHeap());else if(line=="x"){hpConfigClear();hpConfigSave();ESP.restart();}else if(line=="key")Serial.printf("[KEY] %s\n",hpKey().c_str());else if(line=="devices")Serial.printf("[DEVICES] %u paired\n",(unsigned)hpDeviceCount());else if(line=="unpair-all"){hpDevicesClear();Serial.println("[DEVICES] all removed");}else if(line=="peer-forget"){hpPeerForget();Serial.println("[PEER] forgotten, restarting");delay(300);ESP.restart();}else if(line=="newkey"){hpKeyRenew();Serial.printf("[KEY] %s\n",hpKey().c_str());drawScreen();}else if(line=="update-check"){if(hpUpdateCheck())Serial.printf("[UPDATE] %s%s\n",hpUpdate().latest.c_str(),hpUpdate().newer?" available":" (up to date)");else Serial.printf("[UPDATE] %s\n",hpUpdate().error.c_str());}else if(line=="update"){hpUpdateRequest();Serial.println("[UPDATE] requested");}else if(line.startsWith("ota-token ")){otaToken=line.substring(10);otaToken.trim();prefs.begin("homeplanner",false);prefs.putString("ota",otaToken);prefs.end();Serial.println("[OTA] token stored in NVS");}else if(line.length())Serial.println("Commands: s=status, compact, key, newkey, devices, unpair-all, x=clear Wi-Fi, ota-token <secret>, update-check, update");line="";}else if(line.length()<180)line+=c;}static uint32_t lastDraw=0;if(millis()-lastDraw>5000){lastDraw=millis();maintainWifi();}static uint32_t lastCard=0,lastRedraw=0;if(!sdOk&&!hpIsSatellite()&&millis()-lastCard>30000){lastCard=millis();startStorage(1);shown="";}if(millis()-lastRedraw>60000){lastRedraw=millis();shown="";}static uint32_t lastMaint=0;if(!hpIsSatellite()&&millis()-lastMaint>60000){lastMaint=millis();hpDevicesMaintain();hpMessagesMaintain();}static uint32_t lastUpdate=0;if(millis()-lastUpdate>1000){lastUpdate=millis();int minute=-1;time_t tt=time(nullptr);if(tt>1700000000){struct tm lt;localtime_r(&tt,&lt);minute=lt.tm_hour*60+lt.tm_min;}hpUpdateTick(httpStarted&&!apMode&&WiFi.status()==WL_CONNECTED,minute);hpRemoteTick(httpStarted&&!apMode&&!hpIsSatellite()&&WiFi.status()==WL_CONNECTED);}static uint32_t lastScreen=0;if(millis()-lastScreen>250){lastScreen=millis();refreshLife();hpWeatherPoll(!apMode&&WiFi.status()==WL_CONNECTED&&time(nullptr)>1700000000,hasPlace,placeLat,placeLon);drawScreen();}delay(5);}
