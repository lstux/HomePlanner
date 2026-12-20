// Écran de la centrale sur ordinateur : états du bouton et rendu.
// Avec un dossier en argument, écrit aussi chaque écran en image PPM.
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <string>

#include "draw.h"
#include "gfx.h"
#include "board_config.h"
#include "screen.h"
#include "screen_state.h"
#if HP_HAS_TOUCH && LCD_W > LCD_H
#include "screen_dash.h"
#endif

static uint16_t frame[LCD_H][LCD_W];
void lcdBlit(int x, int y, int w, int h, const uint16_t* p) {
  assert(x >= 0 && y >= 0 && w > 0 && h > 0 && h <= HP_SLICE && x + w <= LCD_W && y + h <= LCD_H);
  for (int row = 0; row < h; ++row) memcpy(&frame[y + row][x], p + row * w, w * 2);
}

#if defined(HP_EPAPER) || defined(HP_MONO)
void lcdPresent() {}
#endif

static std::string out;
static void save(const char* name) {
  if (out.empty()) return;
  FILE* f = fopen((out + "/" + name + ".ppm").c_str(), "wb");
  assert(f);
  fprintf(f, "P6\n%d %d\n255\n", LCD_W, LCD_H);
  for (auto& row : frame)
    for (uint16_t c : row) {
      const unsigned char rgb[3] = {static_cast<unsigned char>((c >> 11) << 3), static_cast<unsigned char>(((c >> 5) & 63) << 2), static_cast<unsigned char>((c & 31) << 3)};
      fwrite(rgb, 1, 3, f);
    }
  fclose(f);
}

#if !(HP_HAS_TOUCH && LCD_W > LCD_H)
static HpHome homeAt(int minute, int day, int month, int weekday) {
  HpHome h;
  (void)weekday;
  h.minute = minute; h.day = day; h.month = month;
  return h;
}
#endif

static void testState() {
  using namespace hpui;
  ScreenState s;
  assert(s.mode(false, 0) == IDLE);
  assert(s.mode(true, 0) == FAULT);
  s.release(10, 100);  // rebond
  assert(s.mode(false, 100) == IDLE);
  s.release(200, 1000);
  assert(s.mode(false, 1000) == INFO && s.mode(false, 1000 + INFO_MS - 1) == INFO);
  assert(s.mode(false, 1000 + INFO_MS) == IDLE);
  s.release(200, 50000);
  s.release(200, 51000);
  assert(s.mode(false, 51000) == IDLE);
  s.release(HOLD_MS, 60000);
  assert(s.mode(false, 60000) == OFF && s.mode(true, 60000) == OFF);
  s.askPairing(7, 61000);  // même écran éteint
  assert(s.mode(false, 61000) == PAIRING);
  s.authorized(8);  // un autre téléphone déjà relié se synchronise
  assert(s.mode(false, 62000) == PAIRING);
  s.authorized(7);
  assert(s.mode(false, 62000) == OFF);
  s.release(200, 63000);  // un appui rallume
  assert(s.mode(false, 63000) == IDLE);
  s.askPairing(7, 70000);
  assert(s.mode(false, 70000 + PAIRING_MS) == IDLE);
  s.release(CLEAR_MS, 200000);  // l'effacement du Wi-Fi n'éteint rien
  assert(s.mode(false, 200000) == IDLE);
  // écran tactile
  ScreenState t;
  t.tap(TAP_ELSEWHERE, 1000);
  assert(t.mode(false, 1000) == INFO);
  t.tap(TAP_CODE, 2000);
  assert(t.mode(false, 2000) == PAIRING && t.mode(false, 2000 + PAIRING_MS) == IDLE);
  t.tap(TAP_ELSEWHERE, 70000);
  t.tap(TAP_SCREEN_OFF, 71000);
  assert(t.mode(true, 71000) == OFF);
  t.tap(TAP_ELSEWHERE, 72000);  // un toucher rallume
  assert(t.mode(false, 72000) == IDLE);
  t.tap(TAP_CODE, 73000);
  t.tap(TAP_ELSEWHERE, 74000);  // et ferme le code
  assert(t.mode(false, 74000) == IDLE);
  // veille sans activité
  ScreenState v;
  assert(v.mode(false, SLEEP_MS - 1) == IDLE && v.mode(false, SLEEP_MS) == OFF);
  assert(v.mode(false, SLEEP_MS + 1, true) == IDLE);  // routine : allumé
  assert(v.mode(false, SLEEP_MS + 2) == OFF);         // finie : de nouveau en veille
  assert(v.mode(true, SLEEP_MS + 3) == FAULT);        // panne : allumé
  assert(v.mode(false, SLEEP_MS + 4) == OFF);
  v.release(200, 2000000);  // l'appui rallume sans ouvrir les infos
  assert(v.mode(false, 2000000) == IDLE && v.mode(false, 2000000 + SLEEP_MS) == OFF);
  v.tap(TAP_ELSEWHERE, 4000000);  // le toucher aussi
  assert(v.mode(false, 4000000) == IDLE);
  v.activity(4600000);  // donnée reçue : le délai repart
  assert(v.mode(false, 4000000 + SLEEP_MS) == IDLE && v.mode(false, 4600000 + SLEEP_MS) == OFF);
  v.askPairing(3, 6000000);
  assert(v.mode(false, 6000000) == PAIRING);
  v.authorized(3);
  assert(v.mode(false, 6000001) == IDLE);
  v.release(HOLD_MS, 6000002);  // éteint à la main : une donnée ne rallume pas
  v.activity(6000003);
  assert(v.mode(false, 6000003, true) == OFF);
  // plages d'extinction (écrans tactiles)
  ScreenState w;
  w.schedule(false, 30000);
  assert(w.mode(false, SLEEP_MS * 4) == IDLE);  // hors plage : toujours allumé
  w.schedule(true, 30000);
  assert(w.mode(false, SLEEP_MS * 4) == OFF);  // la plage commence, personne ne touche depuis longtemps
  w.tap(TAP_ELSEWHERE, 4000000);               // un toucher rallume sans rien activer
  assert(w.mode(false, 4000000) == IDLE && w.mode(false, 4029999) == IDLE);
  assert(w.mode(false, 4030000) == OFF);
  assert(w.mode(false, 4040000, true) == IDLE);  // routine : allumé
  assert(w.mode(true, 4050000) == FAULT);        // panne aussi
  w.askPairing(1, 4100000);                      // et l'appairage
  assert(w.mode(false, 4100000) == PAIRING);
  w.authorized(1);
  assert(w.mode(false, 4101000) == IDLE && w.mode(false, 4130000) == OFF);
  w.schedule(false, 30000);  // fin de la plage : l'écran se rallume
  assert(w.mode(false, 4200000) == IDLE);
  w.tap(TAP_SCREEN_OFF, 4200001);
  assert(w.mode(false, 4200001, true) == OFF);  // éteint à la main
  w.wake(4200003);  // une routine commence : rallumé même après une extinction à la main
  assert(w.mode(false, 4200003, true) != OFF);
  // débordement de millis()
  s.activity(0xFFFFFF00u);
  s.release(200, 0xFFFFFF00u);
  assert(s.mode(false, 100) == INFO);
}

static void testLife() {
  using namespace hpui;
  const char* json =
      "{\"version\":1,\"holidays\":false,\"weather\":{\"name\":\"Ville\",\"lat\":48.11,\"lon\":-1.68},"
      "\"members\":[{\"id\":\"a\",\"name\":\"L\xC3\xA9o\"},{\"id\":\"b\",\"name\":\"Mia\"}],"
      "\"routines\":[{\"id\":\"m\",\"name\":\"Matin\",\"period\":\"morning\",\"days\":[5],\"deadline\":\"08:10\",\"deadlineLabel\":\"D\xC3\xA9part\","
      "\"steps\":[{\"id\":\"x\",\"label\":\"Lever\",\"minutes\":10},{\"id\":\"y\",\"label\":\"Dents\",\"minutes\":5}]}]}";
  hp::Config config;
  assert(hp::parseConfig(json, config));
  std::map<std::string, std::string> progress;
  Moment now;
  now.date = "2026-11-27";
  now.weekday = 5;
  now.ms = 1795762800000LL;
  now.minute = 6 * 60;  // trop tôt, rien de coché
  assert(routineViews(config, progress, now).empty());
  now.minute = 7 * 60 + 30;
  auto views = routineViews(config, progress, now);
  assert(views.size() == 2 && views[0].mood == BRAVO && views[0].target_minute == 8 * 60 + 10);
  now.minute = 7 * 60 + 52;  // 18 min pour 15 min d'étapes
  views = routineViews(config, progress, now);
  assert(views[0].mood == THINK && views[0].slack > 0);
  now.minute = 8 * 60;
  views = routineViews(config, progress, now);
  assert(views[0].mood == COMFORT && views[0].slack < 0);
  now.minute = 8 * 60 + 20;
  assert(routineViews(config, progress, now)[1].passed);
  now.minute = 8 * 60 + 26;
  assert(routineViews(config, progress, now).empty());
  // Léo a tout coché tôt : fêté un quart d'heure ; Mia n'a pas commencé.
  now.minute = 6 * 60;
  char done[160];
  snprintf(done, sizeof(done), "{\"date\":\"2026-11-27\",\"steps\":{\"x\":%lld,\"y\":%lld}}",
           static_cast<long long>(now.ms - 60000), static_cast<long long>(now.ms - 30000));
  progress["a/m"] = done;
  views = routineViews(config, progress, now);
  assert(views.size() == 1 && views[0].done && views[0].mood == BRAVO);
  now.ms += 20 * 60000;
  assert(routineViews(config, progress, now).empty());
  now.date = "2026-11-28";  // coches d'hier ignorées
  now.ms -= 20 * 60000;
  assert(routineViews(config, progress, now).empty());

  assert(gaugeShort(30) == "Pile poil" && gaugeShort(300) == "+5 min" && gaugeShort(-3900) == "-1 h 05");
  assert(skyOf(0) == SUN && skyOf(2) == PARTLY && skyOf(61) == RAIN && skyOf(75) == SNOW && skyOf(95) == STORM && skyOf(48) == FOG);
  double lat = 0, lon = 0;
  assert(weatherPlace(json, lat, lon) && lat > 48 && lon < 0);
  assert(!weatherPlace("{\"version\":1}", lat, lon));
  assert(forecastUrl(48.11, -1.68).find("latitude=48.11&longitude=-1.68&") != std::string::npos);
  Forecast f;
  assert(parseForecast("{\"daily\":{\"time\":[\"2026-11-27\"],\"weather_code\":[61],\"temperature_2m_max\":[9.4],\"temperature_2m_min\":[-2.6]}}", f));
  assert(f.known && f.sky == RAIN && f.tmax == 9 && f.tmin == -3);
  assert(!parseForecast("{}", f));

  size_t index = 9;
  assert(idlePage(0, 0, true, index) == PAGE_CLOCK && idlePage(CLOCK_MS, 0, true, index) == PAGE_WEATHER);
  assert(idlePage(CLOCK_MS, 0, false, index) == PAGE_CLOCK && idlePage(CLOCK_MS + WEATHER_MS, 0, true, index) == PAGE_CLOCK);
  assert(idlePage(MEMBER_MS, 2, true, index) == PAGE_ROUTINE && index == 1);

#if !(HP_HAS_TOUCH && LCD_W > LCD_H)
  RoutineView v;
  v.name = "L\xC3\xA9o";
  v.target = "D\xC3\xA9part";
  v.target_minute = 8 * 60 + 10;
  v.slack = 17 * 60;
  v.mood = BRAVO;
  hpScreenRoutine(7 * 60 + 30, v); save("routine-avance");
  v.slack = 2 * 60;
  v.mood = THINK;
  hpScreenRoutine(7 * 60 + 53, v); save("routine-juste");
  v.slack = -7 * 60;
  v.mood = COMFORT;
  v.target = "\xC3\x80 table";
  v.target_minute = 19 * 60;
  hpScreenRoutine(18 * 60 + 56, v); save("routine-retard");
  v.done = true;
  v.mood = BRAVO;
  hpScreenRoutine(8 * 60 + 1, v); save("routine-finie");
  // Étape finale à nom long (coupée proprement, avec l'heure) et pose de l'étape en cours.
  v.done = false;
  v.name = "Camille";
  v.target = "Chaussures et manteau";
  v.target_minute = 8 * 60 + 22;
  v.slack = 10 * 60;
  v.mood = CONTENT;
  v.pose = POSE_TEETH;
  hpScreenRoutine(7 * 60 + 45, v); save("routine-pose-nom-long");
  v.target = "Chaussures, manteau, \xC3\xA9" "charpe, bonnet et sac \xC3\xA0 dos";
  v.pose = POSE_NONE;
  hpScreenRoutine(7 * 60 + 45, v); save("routine-nom-tres-long");
  assert(poseOfStep("dents") == POSE_TEETH && poseOfStep("lever") == POSE_WAKE && poseOfStep("depart") == POSE_NONE);
  for (int sky = SUN; sky <= STORM; ++sky) {
    f.sky = static_cast<Sky>(sky);
    hpScreenWeather(7 * 60 + 5, f);
    save(("meteo-" + std::to_string(sky)).c_str());
  }
#endif
}

// L'heure affichée, à partir de l'heure universelle donnée par le réseau.
static void expectLocal(time_t utc, int day, int hour, int minute) {
  struct tm t;
  assert(localtime_r(&utc, &t));
  assert(t.tm_mday == day && t.tm_hour == hour && t.tm_min == minute);
}
static void testTimezone() {
  setenv("TZ", hpui::TZ_FRANCE, 1);
  tzset();
  expectLocal(1795760100, 27, 7, 15);   // 27/11/2026 06:15 UTC : hiver, +1 h
  expectLocal(1782907200, 1, 14, 0);    // 01/07/2026 12:00 UTC : été, +2 h
  expectLocal(1774745999, 29, 1, 59);   // juste avant le passage à l'heure d'été
  expectLocal(1774746000, 29, 3, 0);
  expectLocal(1792889999, 25, 2, 59);   // juste avant le retour à l'heure d'hiver
  expectLocal(1792890000, 25, 2, 0);
}

#if HP_HAS_TOUCH && LCD_W > LCD_H
// Le premier endroit de l'écran qui déclenche cette action.
static bool find(HpAction action, int arg, int step = 0) {
  for (int y = 0; y < LCD_H; y += 2)
    for (int x = 0; x < LCD_W; x += 2) {
      const HpHit hit = hpDashHit(x, y);
      if (hit.action == action && hit.arg == arg && hit.step == step) return true;
    }
  return false;
}
static void testDash() {
  HpDash d;
  d.minute = 18 * 60 + 40; d.day = 1; d.month = 12; d.weekday = 2;
  d.weather.known = true; d.weather.sky = hpui::PARTLY; d.weather.tmin = 4; d.weather.tmax = 10;
  d.weather.next = true; d.weather.next_sky = hpui::RAIN; d.weather.next_tmin = -3; d.weather.next_tmax = 12;
  dash::Day today, tomorrow;
  today.label = "Aujourd'hui";
  today.events = {{"Piscine", "19:30", 0xffd3a8}, {"Mamie à la maison pour le week-end prolongé", "", 0xb9e0ff}};
  tomorrow.label = "Demain";
  tomorrow.events = {{"Dentiste", "08:30", 0xc9efc0}};
  d.agenda = {today, tomorrow};
  const char* const names[] = {"Lait", "Pain complet de la boulangerie", "Pommes", "Pâtes", "Œufs", "Café", "Riz", "Savon", "Sel", "Thé"};
  for (int i = 0; i < 10; ++i) d.shopping.push_back({std::to_string(i), names[i], i >= 8});
  hpDashDraw(d); save("accueil");
  assert(hpDashHit(30*LCD_W/320, 220*LCD_H/240).action == ACT_TAB && hpDashHit(30*LCD_W/320, 220*LCD_H/240).arg == dash::HOME);
  // Sept onglets, dans l'ordre : Accueil, Météo, Agenda, Routine, Courses, À faire, Plus.
  const dash::Tab order[] = {dash::HOME, dash::WEATHER, dash::AGENDA, dash::ROUTINE, dash::SHOPPING, dash::TODO, dash::MORE};
  for (int i = 0; i < 7; ++i) {
    const HpHit tab = hpDashHit((i * 320 / 7 + 320 / 14) * LCD_W / 320, 220 * LCD_H / 240);
    assert(tab.action == ACT_TAB && tab.arg == order[i]);
  }
  assert(hpDashHit(LCD_W - 2, LCD_H - 4).arg == dash::MORE);
  assert(!find(ACT_BINS, 0));
  assert(hpDashHit(60*LCD_W/320, 100*LCD_H/240).action == ACT_NONE);  // l'heure et la mascotte ne font rien
  d.bins = BINS_DUE; d.binsWhen = "Ce soir"; d.binsNames = "Tri + Ordures";
  hpDashDraw(d); save("accueil-poubelles");
  assert(find(ACT_BINS, 0));
  d.bins = BINS_DONE; hpDashDraw(d); save("accueil-sorties");
  // Routine en cours : la mascotte de l'accueil prend la pose de l'étape à faire du premier enfant (sauf s'il est en retard).
  d.bins = BINS_NONE;
  const std::string calm = hpDashSignature(d);
  d.live = true;
  d.routine.columns = {{"Léo", "a/soir", "+6 min", 40, 0, {{"a", "Ranger", true, false}, {"douche", "Douche", false, true}}, 0},
                       {"Mia", "b/soir", "+2 min", 10, 0, {{"dents", "Dents", false, true}}, 0}};
  hpDashDraw(d); save("accueil-pose-douche");
  const std::string bath = hpDashSignature(d);
  assert(bath != calm);
  d.routine.columns[0].steps = {{"a", "Ranger", true, false}, {"dents", "Dents", false, true}};
  hpDashDraw(d); save("accueil-pose-dents");
  assert(hpDashSignature(d) != bath);
  d.routine.columns[0].steps = {{"a", "Chaussures", false, true}};  // étape sans pose : la mascotte habituelle
  assert(hpDashSignature(d) != bath);
  hpDashDraw(d); save("accueil-sans-pose");
  d.routine.columns[0].steps = {{"douche", "Douche", false, true}};
  d.routine.columns[0].tone = 2;  // en retard : pas de pose
  const std::string late = hpDashSignature(d);
  hpDashDraw(d); save("accueil-retard");
  d.routine.columns[0].tone = 0;
  assert(hpDashSignature(d) != late);
  d.live = false; d.routine.columns.clear();
  // Capteur d'ambiance : « Maison » sur l'accueil (écrans larges) et dans l'onglet Météo.
  const std::string noEnv = hpDashSignature(d);
  d.env.known = true; d.env.tenths = 213; d.env.humidity = 48; d.env.pressure = 1012;
  assert(hpDashSignature(d) != noEnv);
  hpDashDraw(d); save("accueil-maison");
  // Batterie (T5) : dans la signature ; affichée sous la date en 960x540.
  const std::string noBattery = hpDashSignature(d);
  d.battery = 75;
  assert(hpDashSignature(d) != noBattery);
  hpDashDraw(d); save("accueil-batterie");
  d.battery = -1;
  d.env.tenths = -5; d.env.humidity = -1;  // sous zéro, sans humidité (BMP)
  hpDashDraw(d); save("accueil-maison-bmp");
  d.weather.known = false;
  hpDashDraw(d); save("accueil-maison-sans-meteo");
  d.weather.known = true;
  d.tab = dash::WEATHER; d.env.tenths = 213; d.env.humidity = 48;
  hpDashDraw(d); save("meteo-maison");
  d.weather.known = false;
  hpDashDraw(d); save("meteo-maison-sans-meteo");
  d.weather.known = true; d.env = HpEnv(); d.tab = dash::HOME;
  HpDash empty;
  hpDashDraw(empty); save("accueil-sans-heure");

  d.bins = BINS_NONE;
  d.tab = dash::AGENDA;
  assert(hpDashDraw(d) == 0); save("agenda");
  for (int i = 0; i < (LCD_W >= 900 ? 14 : 6); ++i) d.agenda.push_back({"jeu. 10 déc.", {{"Rendez-vous " + std::to_string(i), "10:00", 0xddd0ff}}});
  assert(hpDashDraw(d) == 0 && find(ACT_PAGE, 1)); save("agenda-pages");
  d.page = 99;
  assert(hpDashDraw(d) > 0); save("agenda-fin");
  d.page = 0;

  d.tab = dash::SHOPPING;
  assert(hpDashDraw(d) == 0); save("courses");
  const bool wide = LCD_W >= 400;  // 480x320 : deux colonnes, cinq rangées (quatre avec les pages) ; 960x540 : trois colonnes, huit (sept)
  if (wide) {
    // Rangées sans pager : de la place jusqu'aux onglets ; avec pager : sous le pager (mêmes calculs que screen_dash.cpp).
    const bool hd = LCD_W >= 900;
    const int tabsY = LCD_H - (hd ? 62 : 56), pagerY = tabsY - (hd ? 50 : 34) - 3, step = hd ? 58 : 46, cols = hd ? 3 : 2;
    const int full = cols * ((tabsY - 4) / step), paged = cols * ((pagerY - 6) / step);
    const int have = static_cast<int>(d.shopping.size());
    hpDashDraw(d);
    if (have <= full) assert(find(ACT_ITEM, have - 1) && !find(ACT_PAGE, 1));
    else assert(find(ACT_PAGE, 1));
    while (static_cast<int>(d.shopping.size()) < 2 * full + 2) d.shopping.push_back({std::to_string(d.shopping.size()), "Article " + std::to_string(d.shopping.size()), false});
    hpDashDraw(d); save("courses-pages");
    assert(find(ACT_ITEM, 0) && find(ACT_ITEM, paged - 1) && !find(ACT_ITEM, paged) && find(ACT_PAGE, 1));
    d.page = 1;
    assert(hpDashDraw(d) == 1 && find(ACT_ITEM, 2 * paged - 1)); save("courses-2");
    d.shopping.resize(10);
  } else {
    assert(find(ACT_ITEM, 0) && find(ACT_ITEM, 5) && !find(ACT_ITEM, 6) && find(ACT_PAGE, 1));
    d.page = 1;
    assert(hpDashDraw(d) == 1 && find(ACT_ITEM, 9)); save("courses-2");
  }
  d.page = 0;
  d.shopping.resize(5);
  hpDashDraw(d); save("courses-peu");
  assert(!find(ACT_PAGE, 1));

  d.tab = dash::ROUTINE;
  hpDashDraw(d); save("routine-vide");
  d.routine.title = "Soir d'école · Au lit 20:30";
  for (const char* name : {"Léo", "Alexandrine-Marguerite", "Zoé"}) {
    dash::Column c;
    c.name = name; c.entity = "a/soir"; c.gauge = "+6 min"; c.percent = 40;
    c.steps = {{"a", "Ranger", true, false}, {"b", "Prendre la douche", false, true}, {"c", "Dents", false, false}, {"d", "Pyjama", false, false}};
    d.routine.columns.push_back(c);
  }
  d.routine.columns[1].gauge = "C'est l'heure"; d.routine.columns[1].percent = -100; d.routine.columns[1].tone = 2;
  d.live = true;
  assert(hpDashDraw(d) == 0); save("routine");
  assert(find(ACT_STEP, 0, 0) && find(ACT_STEP, 0, 2) && (wide ? find(ACT_STEP, 0, 3) : !find(ACT_STEP, 0, 3)) && find(ACT_STEP, 1, 1));
  const bool threeAcross = LCD_W >= 900;  // 960x540 : les trois enfants sur la même page
  assert(threeAcross ? find(ACT_STEP, 2, 0) && !find(ACT_PAGE, 1) : find(ACT_PAGE, 1));
  d.bins = BINS_DUE;
  hpDashDraw(d); save("routine-poubelles");
  assert(hpDashHit(290*LCD_W/320, 10*LCD_H/240).action == ACT_BINS);
  d.page = 1;
  assert(hpDashDraw(d) == (threeAcross ? 0u : 1u) && find(ACT_STEP, 2, 0)); save("routine-3e");
  d.routine.columns.resize(1); d.page = 0; d.live = false; d.bins = BINS_NONE;
  hpDashDraw(d); save("routine-seul");

  // À faire : même liste cochable que les courses.
  d.tab = dash::TODO; d.page = 0;
  hpDashDraw(d); save("a-faire-vide");
  const std::string noTodo = hpDashSignature(d);
  d.todo = {{"a", "Appeler la mairie", false}, {"b", "Réserver le dentiste", false}, {"c", "Changer l'ampoule du couloir", true}};
  assert(hpDashSignature(d) != noTodo);
  assert(hpDashDraw(d) == 0); save("a-faire");
  assert(find(ACT_ITEM, 0) && find(ACT_ITEM, 2) && !find(ACT_ITEM, 3));
  d.tab = dash::SHOPPING;
  hpDashDraw(d);
  assert(!find(ACT_ITEM, 12));  // chaque onglet montre sa liste
  d.todo.clear();

  d.tab = dash::MORE;
  hpDashDraw(d); save("plus");
  assert(find(ACT_PAIR, 0) && find(ACT_INFO, 0) && find(ACT_OFF, 0));
  d.satellite = true;
  hpDashDraw(d); save("plus-satellite");
  assert(!find(ACT_PAIR, 0) && find(ACT_OFF, 0));
  d.tab = dash::WEATHER;
  hpDashDraw(d); save("meteo-jours");
  const std::string before = hpDashSignature(d);
  d.weather.next_tmax = 13;
  assert(hpDashSignature(d) != before);

  // Fond qui suit l'heure et le ciel : la signature change quand il change (toutes les 10 minutes), et selon le ciel.
  {
    HpDash w = d;
    w.tab = dash::HOME; w.minute = 12 * 60 + 30; w.weather.known = true; w.weather.sky = hpui::SUN;
    const std::string sun = hpDashSignature(w);
    w.weather.sky = hpui::RAIN;
    assert(hpDashSignature(w) != sun);
    hpDashDraw(w); save("accueil-pluie-midi");
    w.weather.sky = hpui::STORM; w.minute = 22 * 60 + 10;
    hpDashDraw(w); save("accueil-orage-nuit");
    w.weather.sky = hpui::SNOW; w.minute = 8 * 60;
    hpDashDraw(w); save("accueil-neige-matin");
    w.weather.sky = hpui::SUN; w.minute = 19 * 60 + 15;
    hpDashDraw(w); save("accueil-soleil-couchant");
    w.tab = dash::AGENDA;  // l'accueil change chaque minute (l'heure) ; ailleurs seul le fond compte
    w.minute = 7 * 60 + 5;
    const std::string early = hpDashSignature(w);
    w.minute = 7 * 60 + 9;
    assert(hpDashSignature(w) == early);  // même tranche de dix minutes
    w.minute = 7 * 60 + 10;
    assert(hpDashSignature(w) != early);
    w.minute = 19 * 60 + 15; w.weather.sky = hpui::SUN;
    hpDashDraw(w); save("agenda-fond-couchant");
  }
  // Météo détaillée : maintenant et heures (page 1), jours et détails (page 2).
  {
    hpui::Outlook& o = d.outlook;
    o.known = true; o.temp = 12; o.feels = 9; o.humidity = 82; o.pressure = 1012; o.wind = 18; o.gust = 40; o.direction = 225;
    o.sky = hpui::RAIN;
    for (int i = 0; i < 16; ++i) {
      hpui::HourFc h; h.hour = (10 + i) % 24; h.temp = 12 - i / 3; h.sky = i < 5 ? hpui::RAIN : (i < 10 ? hpui::CLOUD : hpui::PARTLY); h.pop = i < 5 ? 80 - 10 * i : (i < 10 ? 20 : 0);
      o.hours.push_back(h);
    }
    for (int i = 0; i < 5; ++i) {
      hpui::DayFc day; day.weekday = (5 + i) % 7; day.sky = static_cast<hpui::Sky>(i + 1); day.tmin = 4 + i; day.tmax = 11 + i; day.pop = 90 - 20 * i;
      day.rain_tenths = 32 - 6 * i; day.wind = 25; day.uv = 1; day.sunrise = 8 * 60 + 12; day.sunset = 17 * 60 + 3;
      o.days.push_back(day);
    }
  }
  const std::string basic = hpDashSignature(d);
  d.page = 0;
  assert(hpDashDraw(d) == 0); save("meteo-complete");
  const bool onePage = LCD_W >= 900;  // 960x540 : tout sur une seule page
  assert(onePage ? !find(ACT_PAGE, 1) : find(ACT_PAGE, 1));
  d.page = 1;
  assert(hpDashDraw(d) == (onePage ? 0u : 1u)); save("meteo-complete-jours");
  d.env.known = true; d.env.tenths = 213; d.env.humidity = 48; d.env.pressure = 1012;
  hpDashDraw(d); save("meteo-complete-maison");
  d.env = HpEnv();
  d.page = 7;
  assert(hpDashDraw(d) == (onePage ? 0u : 1u));  // ramenée dans les bornes
  d.page = 0;
  hpSetNight(true);
  d.minute = 22 * 60;
  hpDashDraw(d); save("meteo-complete-nuit");
  hpSetNight(false);
  d.minute = -1;
  d.outlook.known = false;
  assert(hpDashDraw(d) == 0 && !find(ACT_PAGE, 1));  // sans détail : l'ancien écran, sans pages
  assert(hpDashSignature(d) != basic);
  d.outlook = hpui::Outlook();

  hpSetNight(true);
  d = HpDash();
  d.minute = 21 * 60 + 30; d.day = 1; d.month = 12; d.weekday = 2; d.agenda = {today, tomorrow};
  d.bins = BINS_DUE; d.binsWhen = "Ce soir"; d.binsNames = "Tri";
  hpDashDraw(d); save("nuit-accueil");  // la mascotte dort
  d.tab = dash::ROUTINE; d.live = true; d.routine.title = "Soir · Au lit 22:00";
  d.routine.columns = {{"Léo", "a/s", "+6 min", 40, 0, {{"a", "Ranger", true, false}, {"b", "Douche", false, true}}, 0},
                       {"Mia", "b/s", "-3 min", -20, 1, {{"a", "Ranger", false, true}}, 0}};
  hpDashDraw(d); save("nuit-routine-onglet");
  d.tab = dash::HOME; d.minute = 20 * 60 + 15; d.routine.columns[0].steps[1].id = "teeth";
  hpDashDraw(d); save("routine-accueil");  // l'accueil pendant une routine : mascotte en pose, étape et bouton
  {
    HpHit hit; bool found = false;
    for (int y = 0; y < LCD_H && !found; y += 2)
      for (int x = 0; x < LCD_W && !found; x += 2) { hit = hpDashHit(x, y); found = hit.action == ACT_STEP; }
    assert(found && hit.arg == 0 && hit.step == 1);  // le bouton valide l'étape en cours de Léo
  }
  d.routine.columns[0].steps[1].next = false; d.routine.columns[0].steps[1].done = true;
  d.routine.columns[1].steps[0].next = true;
  hpDashDraw(d); save("routine-accueil-2");
  hpSetNight(false);
}
#endif

int main(int argc, char** argv) {
  if (argc > 1) out = argv[1];
  testState();
  testLife();
  testTimezone();
  // Les accents ont leur dessin ; un caractère inconnu est ignoré.
  assert(textWidth("\xC3\x89t\xC3\xA9", hp_font_medium) > 0);
  assert(textWidth("a\xF0\x9F\x98\x80", hp_font_medium) == textWidth("a", hp_font_medium));
  assert(textWidth("00:00", hp_font_clock) == textWidth("19:47", hp_font_clock) && textWidth("00:00", hp_font_clock) <= 160);
  assert(!hpIsNight(-1) && hpIsNight(6 * 60 + 59) && !hpIsNight(7 * 60) && !hpIsNight(19 * 60 + 59) && hpIsNight(20 * 60));
#if HP_HAS_TOUCH && LCD_W > LCD_H
  testDash();
#else
  hpScreenIdle(homeAt(19 * 60 + 5, 27, 11, 5)); save("veille-renard");
  hpScreenIdle(homeAt(7 * 60 + 42, 28, 11, 6)); save("veille-lapin");
  assert(frame[0][0] == hpTheme().bg);
  hpScreenIdle(homeAt(-1, 0, 0, 0)); save("veille-sans-heure");
#endif
  HpStatus s;
  s.sd = s.journal = true; s.ip = "192.168.1.42"; s.wifi = "Maison"; s.host = "homeplanner"; s.key = "ABCD2345";
  s.version = "0.17.0";
  hpScreenInfo(s); save("infos");
  s.update = "0.18.0";
  hpScreenInfo(s); save("infos-mise-a-jour");
  s.update = "";
  s.ap = true; s.sd = false; s.ip = "192.168.4.1"; s.wifi = "HomePlanner-1A2B";
  s.apPass = "";  hpScreenInfo(s); save("configuration");
  s.apPass = "homeplan1"; hpScreenInfo(s); save("configuration-mdp");
  s.apPass = nullptr; hpScreenInfo(s); save("configuration-perso");
  s.apPass = "";
  hpScreenPairing("ABCD2345"); save("appairage");
  hpScreenMessage("Wi-Fi", "Connexion..."); save("demarrage");
  hpScreenMessage("Je rejoins la maison", "Accepte sur la centrale (BOOT)"); save("rejoindre");
  s.ap = false; s.satellite = true; s.primaryOk = true; s.host = "home-1a2b"; s.primary = "192.168.1.20";
  hpScreenInfo(s); save("satellite");
  s.satellite = false; s.host = "homeplanner"; s.ap = true;
  hpSetNight(true);
#if !(HP_HAS_TOUCH && LCD_W > LCD_H)
  hpScreenIdle(homeAt(21 * 60 + 5, 27, 11, 5)); save("nuit-veille");
#endif
  hpScreenPairing("ABCD2345"); save("nuit-appairage");
  s.ap = false; s.sd = true; s.ip = "192.168.1.42"; s.wifi = "Maison";
  hpScreenInfo(s); save("nuit-infos");
#if !(HP_HAS_TOUCH && LCD_W > LCD_H)
  hpui::RoutineView v;
  v.name = "Mia"; v.target = "Au lit"; v.target_minute = 20 * 60 + 30; v.slack = 6 * 60; v.mood = hpui::BRAVO;
  hpScreenRoutine(20 * 60 + 12, v); save("nuit-routine");
#endif
  hpSetNight(false);
#if LCD_W > LCD_H && !defined(HP_MONO)  // l'OLED 128x64 n'est pas tactile
  assert(hpTapZone(hpui::INFO, false, 40*LCD_W/320, 210*LCD_H/240) == hpui::TAP_CODE);
  assert(hpTapZone(hpui::FAULT, false, 160*LCD_W/320, 235*LCD_H/240) == hpui::TAP_SCREEN_OFF);
  assert(hpTapZone(hpui::INFO, false, 300*LCD_W/320, 210*LCD_H/240) == hpui::TAP_ELSEWHERE);
  assert(hpTapZone(hpui::INFO, false, 40*LCD_W/320, 100*LCD_H/240) == hpui::TAP_ELSEWHERE);
  assert(hpTapZone(hpui::INFO, true, 40*LCD_W/320, 210*LCD_H/240) == hpui::TAP_ELSEWHERE);
  assert(hpTapZone(hpui::IDLE, false, 40*LCD_W/320, 210*LCD_H/240) == hpui::TAP_ELSEWHERE);
#else
  assert(hpTapZone(hpui::INFO, false, 40*LCD_W/320, 210*LCD_H/240) == hpui::TAP_ELSEWHERE);
#endif
  puts("screen tests OK (" HP_BOARD_ID ")");
  return 0;
}
