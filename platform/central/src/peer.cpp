#include "peer.h"

#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_random.h>

#include "api.h"
#include "board.h"
#include "board_config.h"
#include <stdio.h>
#include <string>
#include <vector>
#include "version.h"

namespace {
constexpr char kPrimaryName[] = "homeplanner";  // nom réseau de la centrale principale
constexpr uint32_t kReadMs = 15000, kJoinPollMs = 2000, kRetryMs = 60000, kTimeoutMs = 4000, kGiveUpMs = 10 * 60000;
#if HP_HAS_TOUCH
constexpr size_t kMaxSnapshot = 160 * 1024;  // avec les listes de l'agenda (écrans à mémoire PSRAM)
#else
constexpr size_t kMaxSnapshot = 48 * 1024;
#endif

HpPeerState state = PEER_NONE;
HpMirror mirror;
String address, token, name, requestId;
uint32_t lastRead = 0, lastPoll = 0, lastTry = 0;
bool failedOnce = false, gaveUp = false;
uint32_t waitingSince = 0;

String suffix() {
  char text[8];
  snprintf(text, sizeof(text), "%04x", static_cast<unsigned>((ESP.getEfuseMac() >> 32) & 0xffff));
  return String(text);
}

String defaultName() { return String("Centrale ") + suffix(); }

void save() {
  Preferences prefs;
  prefs.begin("homeplanner", false);
  prefs.putString("ptok", token);
  prefs.putString("padr", address);
  prefs.putString("pname", name);
  prefs.end();
}

// Adresse de la principale par son nom réseau ; vide si elle ne répond pas.
String resolve() {
  IPAddress ip = MDNS.queryHost(kPrimaryName, 2500);
  if (ip == IPAddress(0, 0, 0, 0) || ip == WiFi.localIP()) return "";
  return ip.toString();
}

// POST ou GET en JSON sur la principale ; rend le code HTTP et le texte reçu.
int call(const String& ip, const char* path, const char* method, const String& body, String& answer, const String& key = "") {
  HTTPClient http;
  http.setConnectTimeout(kTimeoutMs);
  http.setTimeout(kTimeoutMs);
  if (!http.begin(String("http://") + ip + path)) return -1;
  if (key.length()) {
    http.addHeader(HP_KEY_HEADER, key);
    http.addHeader("X-HP-Firmware", HP_FIRMWARE);
    http.addHeader("X-HP-Board", HP_BOARD_ID);
  }
  if (body.length()) http.addHeader("Content-Type", "application/json");
  const int code = strcmp(method, "GET") == 0 ? http.GET() : http.POST(body);
  if (code > 0) {
    const int size = http.getSize();
    if (size > static_cast<int>(kMaxSnapshot)) {
      http.end();
      return -2;
    }
    answer = http.getString();  // gère aussi les réponses découpées
    if (answer.length() > kMaxSnapshot) answer = "";
  }
  http.end();
  return code;
}

bool isPrimary(const String& ip) {
  String answer;
  if (call(ip, "/api/v1/health", "GET", "", answer) != 200) return false;
  StaticJsonDocument<1024> doc;
  if (deserializeJson(doc, answer)) return false;
  return doc["product"] == "Home" && String(doc["role"] | "primary") == "primary";
}

// Une demande de rejoindre, puis l'attente de l'accord.
bool startRequest() {
  String answer;
  StaticJsonDocument<192> body;
  body["peer"] = true;
  body["name"] = name;
  String json;
  serializeJson(body, json);
  if (call(address, "/api/v1/pairing/request", "POST", json, answer) != 200) return false;
  StaticJsonDocument<256> doc;
  if (deserializeJson(doc, answer) || !doc["request_id"].is<const char*>()) return false;
  requestId = doc["request_id"].as<const char*>();
  return true;
}

void pollRequest() {
  String answer;
  StaticJsonDocument<192> body;
  body["request_id"] = requestId;
  body["name"] = name;
  String json;
  serializeJson(body, json);
  const int code = call(address, "/api/v1/pairing/claim", "POST", json, answer);
  if (code == 202) return;  // pas encore accepté
  if (code == 200) {
    StaticJsonDocument<384> doc;
    if (!deserializeJson(doc, answer) && doc["token"].is<const char*>()) {
      token = doc["token"].as<const char*>();
      save();
      Serial.println("[PEER] accepted: restarting as satellite");
      delay(300);
      ESP.restart();
    }
  }
  requestId = "";  // refusée, expirée ou perdue : on redemandera
}


// --- Copie du journal sur la carte SD d'un satellite (pour pouvoir le promouvoir sans déplacer la carte) ---
home::JournalStore* replica = nullptr;
uint64_t replicaSeq = 0, replicaTried = 0;
uint32_t lastReplica = 0, lastReplicaDevices = 0;
constexpr uint32_t kReplicaMs = 60000, kReplicaDevicesMs = 5 * 60000;

// Reçoit le flux HTTP et l'ajoute au journal en cours d'écriture.
class LogSink : public Stream {
 public:
  explicit LogSink(home::ByteLog& log) : log_(log) {}
  size_t write(const uint8_t* data, size_t length) override {
    if (!ok_ || !length) return length;
    if (!log_.append(data, length)) ok_ = false;
    return length;
  }
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  bool ok() const { return ok_; }

 private:
  home::ByteLog& log_;
  bool ok_ = true;
};

// Télécharge l'état complet, le relit pour le vérifier, puis seulement le valide ; la génération précédente reste en secours.
bool replicateJournal() {
  std::vector<home::JournalFile> files;
  if (!replica->list(files)) return false;
  std::uint32_t top = 0, previous = 0;
  for (size_t i = 0; i < files.size(); i++) {
    if (files[i].generation >= top) {
      previous = top;
      top = files[i].generation;
    } else if (files[i].generation > previous) previous = files[i].generation;
  }
  const std::uint32_t next = top + 1;
  std::unique_ptr<home::ByteLog> log = replica->open(next);
  if (!log) return false;
  HTTPClient http;
  http.setConnectTimeout(kTimeoutMs);
  http.setTimeout(10000);
  bool good = false;
  if (http.begin(String("http://") + address + "/api/v1/replica")) {
    http.addHeader(HP_KEY_HEADER, token);
    if (http.GET() == 200) {
      LogSink sink(*log);
      const int got = http.writeToStream(&sink);
      home::JournaledSyncCore check(*log);
      good = got > 0 && sink.ok() && log->sync() && check.recover(true).ok && check.core().lastSequence() == mirror.sequence;
    }
    http.end();
  }
  log.reset();
  if (!good || !replica->commit(next)) {
    replica->remove(next);
    return false;
  }
  for (size_t i = 0; i < files.size(); i++)
    if (files[i].generation != top && files[i].generation != next) replica->remove(files[i].generation);  // ne garde que la précédente et la nouvelle
  (void)previous;
  replicaSeq = mirror.sequence;
  Serial.printf("[REPLICA] generation %lu, sequence %llu\n", (unsigned long)next, (unsigned long long)replicaSeq);
  return true;
}

// Clé et appareils : le même fichier que la principale garde sur sa carte, pour qu'une promotion retrouve les téléphones.
void replicateDevices() {
  String text;
  if (call(address, "/api/v1/replica/devices", "GET", "", text, token) != 200 || !text.length()) return;
  FILE* f = fopen("/sd/home/devices.tsv", "w");
  if (!f) return;
  const bool ok = fwrite(text.c_str(), 1, text.length(), f) == text.length();
  fclose(f);
  if (ok) Serial.println("[REPLICA] devices saved");
}

void readPrimary() {
  String answer;
  String path = "/api/v1/sync/snapshot?types=config,progress,list:bins,list:shopping";
#if HP_HAS_TOUCH
  path += ",list:todo";
  for (int i = 0; i < 8; ++i) path += String(",list:events") + i;
#endif
  const int code = call(address, path.c_str(), "GET", "", answer, token);
  if (code == 401) {  // retirée de la maison par un adulte : redevient une centrale neuve
    Serial.println("[PEER] removed from the household");
    hpPeerForget();
    delay(300);
    ESP.restart();
  }
  if (code != 200 || !answer.length()) {
    mirror.reachable = false;
    if (code <= 0 && failedOnce) {  // l'adresse a peut-être changé
      const String found = resolve();
      if (found.length() && found != address) {
        address = found;
        save();
      }
    }
    failedOnce = code <= 0;
    return;
  }
  failedOnce = false;
  DynamicJsonDocument doc(answer.length() + 6144);
  if (deserializeJson(doc, answer)) {
    mirror.reachable = false;
    return;
  }
  HpMirror next;
  next.sequence = doc["last_sequence"] | 0;
  for (JsonObjectConst entity : doc["entities"].as<JsonArrayConst>()) {
    const char* type = entity["type"] | "";
    const char* id = entity["id"] | "";
    const char* payload = entity["payload"] | "";
    next.revisions[std::string(type) + ":" + id] = entity["revision"] | 0;  // gardée aussi pour une donnée effacée
    if (entity["deleted"] == true) continue;
    if (!strcmp(type, "config") && !strcmp(id, "family")) next.family = payload;
    else if (!strcmp(type, "progress")) next.progress[id] = payload;
    else if (!strcmp(type, "list") && !strcmp(id, "bins")) next.bins = payload;
    else if (!strcmp(type, "list") && !strcmp(id, "shopping")) next.shopping = payload;
    else if (!strcmp(type, "list") && !strcmp(id, "todo")) next.todo = payload;
    else if (!strcmp(type, "list") && !strncmp(id, "events", 6)) next.events[id] = payload;
  }
  next.known = true;
  next.reachable = true;
  mirror = next;
}
}  // namespace

bool hpPeerAdminCheck(const char* phoneKey) {
  if (state != PEER_SATELLITE || !phoneKey || !*phoneKey) return false;
  String answer;
  if (call(address, "/api/v1/devices", "GET", "", answer, phoneKey) != 200) return false;
  DynamicJsonDocument doc(answer.length() + 1024);
  if (deserializeJson(doc, answer)) return false;
  for (JsonObject d : doc["devices"].as<JsonArray>())
    if (d["self"] | false) return (d["admin"] | false) && !(d["peer"] | false);
  return false;
}

bool hpPeerUpdate(const char* type, const char* id, const std::function<std::string(const std::string&)>& change) {
  if (state != PEER_SATELLITE || !mirror.known) return false;
  const bool progress = !strcmp(type, "progress");
  if (!progress && strcmp(id, "bins") && strcmp(id, "shopping") && strcmp(id, "todo")) return false;
  const std::string key = std::string(type) + ":" + id;
  static uint32_t counter = 0;
  for (int attempt = 0; attempt < 2; ++attempt) {
    std::string& current = progress ? mirror.progress[id] : !strcmp(id, "bins") ? mirror.bins : !strcmp(id, "todo") ? mirror.todo : mirror.shopping;
    const uint32_t revision = mirror.revisions.count(key) ? mirror.revisions[key] : 0;
    const std::string payload = change(current);
    DynamicJsonDocument push(payload.size() + 512);
    push["protocol_version"] = 1;
    JsonObject command = push.createNestedArray("commands").createNestedObject();
    char op[48];
    // L'identifiant doit rester unique d'un démarrage à l'autre : la principale ignore un « op_id » déjà vu.
    snprintf(op, sizeof(op), "peer-%08lx-%08lx-%lu", static_cast<unsigned long>(esp_random()), static_cast<unsigned long>(millis()),
             static_cast<unsigned long>(++counter));
    command["op_id"] = op;
    command["entity_type"] = type;
    command["entity_id"] = id;
    command["action"] = revision ? "set" : "create";
    command["expected_revision"] = revision;
    command["payload"] = payload;
    String request, answer;
    serializeJson(push, request);
    if (call(address, "/api/v1/sync/push", "POST", request, answer, token) != 200) return false;
    DynamicJsonDocument reply(answer.length() + 512);
    if (deserializeJson(reply, answer)) return false;
    const char* status = reply["results"][0]["status"] | "";
    if (!strcmp(status, "applied") || !strcmp(status, "duplicate")) {
      current = payload;
      mirror.revisions[key] = reply["results"][0]["entity_revision"] | revision + 1;
      return true;
    }
    if (strcmp(status, "conflict")) return false;
    readPrimary();  // quelqu'un d'autre a modifié la donnée entre-temps : on reprend sur ses données
  }
  return false;
}

bool hpPeerLoad() {
  Preferences prefs;
  prefs.begin("homeplanner", false);
  token = prefs.getString("ptok", "");
  address = prefs.getString("padr", "");
  name = prefs.getString("pname", "");
  prefs.end();
  if (!name.length()) name = defaultName();
  if (token.length() >= 8 && address.length()) {
    state = PEER_SATELLITE;
    Serial.printf("[PEER] satellite of %s\n", address.c_str());
  }
  return state == PEER_SATELLITE;
}

void hpPeerReplicaStore(home::JournalStore* store) { replica = store; }
uint64_t hpReplicaSequence() { return replicaSeq; }

bool hpIsSatellite() { return state == PEER_SATELLITE; }
String hpPeerHostname() { return String("home-") + suffix(); }
const String& hpPrimaryAddress() { return address; }
const String& hpPeerName() { return name; }
HpPeerState hpPeerState() { return state; }
const HpMirror& hpMirror() { return mirror; }

bool hpPeerGaveUp() {
  const bool was = gaveUp;
  gaveUp = false;
  return was;
}

void hpPeerForget() {
  Preferences prefs;
  prefs.begin("homeplanner", false);
  prefs.remove("ptok");
  prefs.remove("padr");
  prefs.remove("pname");
  prefs.end();
  token = "";
  address = "";
  state = PEER_NONE;
}

void hpPeerPromote() {
  hpPeerForget();
  Preferences prefs;
  prefs.begin("homeplanner", false);
  prefs.putBool("nopeer", true);
  prefs.end();
  Serial.println("[PEER] promoted to primary, restarting");
  delay(300);
  ESP.restart();
}

bool hpPeerSkipSearch() {
  Preferences prefs;
  prefs.begin("homeplanner", false);
  const bool skip = prefs.getBool("nopeer", false);
  if (skip) prefs.remove("nopeer");
  prefs.end();
  return skip;
}

bool hpPeerSearch() {
  if (state != PEER_NONE) return false;
  state = PEER_SEARCH;
  for (int attempt = 0; attempt < 2; ++attempt) {
    const String found = resolve();
    if (found.length() && isPrimary(found)) {
      address = found;
      Serial.printf("[PEER] central found at %s, asking to join as '%s'\n", address.c_str(), name.c_str());
      if (startRequest()) {
        state = PEER_WAITING;
        lastPoll = lastTry = waitingSince = millis();
        return true;
      }
    }
    delay(500);
  }
  state = PEER_NONE;
  return false;
}

void hpPeerTick(bool wifi) {
  if (!wifi) return;
  const uint32_t now = millis();
  if (state == PEER_WAITING) {
    if (now - waitingSince >= kGiveUpMs) {  // personne n'a accepté : cette centrale reste seule (principale)
      Serial.println("[PEER] nobody accepted, staying standalone");
      state = PEER_NONE;
      gaveUp = true;
      return;
    }
    if (now - lastPoll < kJoinPollMs) return;
    lastPoll = now;
    if (requestId.length()) pollRequest();
    else if (now - lastTry >= kRetryMs) {  // demande expirée ou refusée : on repose la question
      lastTry = now;
      if (!startRequest()) Serial.println("[PEER] request failed, will retry");
    }
  } else if (state == PEER_SATELLITE) {
    if (lastRead && now - lastRead < kReadMs) return;
    lastRead = now ? now : 1;
    readPrimary();
    if (replica && mirror.reachable && mirror.sequence) {
      if (now - lastReplica >= kReplicaMs && mirror.sequence != replicaSeq && mirror.sequence != replicaTried) {
        lastReplica = now;
        replicaTried = mirror.sequence;  // pas de nouvel essai tant que rien ne change : on ne boucle pas sur un échec
        replicateJournal();
      }
      if (now - lastReplicaDevices >= kReplicaDevicesMs) {
        lastReplicaDevices = now;
        replicateDevices();
      }
    }
  }
}
