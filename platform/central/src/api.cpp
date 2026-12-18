#include "api.h"

#include <ArduinoJson.h>
#include <Preferences.h>
#include <functional>
#include <time.h>
#include <vector>

#include "home/sync_service.h"
#include "board.h"
#include "messages_logic.h"
#include "peer.h"
#include "remote.h"
#include "pairing.h"
#include "version.h"

namespace {

constexpr char kAllowedOrigins[][36] = {"https://lstux.github.io",
                                        "https://homeplanner.lslinux.org"};
constexpr size_t kMaxBody = 28000;
constexpr size_t kMaxPayload = 12288;
constexpr size_t kMaxId = 64;
constexpr size_t kMaxCommands = 4;
constexpr size_t kMaxEntities = 64;
constexpr size_t kKeyLength = 8;

WebServer* http = nullptr;
home::JournaledSyncCore** store = nullptr;
String key;  // code d'appairage de la maison, affiché sur les écrans
hpair::Registry registry;
const hpair::Device* caller = nullptr;  // appareil de la requête en cours (voir authorized)

// Réglages du foyer, contacts, lieux et poubelles : réservés aux adultes validés.
bool adultOnly(const home::Command& c) {
  return c.entity_type == "config" || (c.entity_type == "list" && (c.entity_id == "contacts" || c.entity_id == "places" || c.entity_id == "bins"));
}

void sendJson(int code, const JsonDocument& doc) {
  String body;
  serializeJson(doc, body);
  hpCors(*http);
  http->send(code, "application/json; charset=utf-8", body);
}

void sendError(int code, const char* message) {
  StaticJsonDocument<192> doc;
  doc["ok"] = false;
  doc["error"] = message;
  sendJson(code, doc);
}

// Texte inséré à la main dans du JSON : sans guillemet ni barre oblique inverse.
String jsonSafe(const std::string& text) {
  String out;
  for (char c : text) out += (c == '"' || c == '\\') ? ' ' : c;
  return out;
}

String centralId() {
  char id[24];
  snprintf(id, sizeof(id), "hp-%012llx",
           static_cast<unsigned long long>(ESP.getEfuseMac()));
  return String(id);
}

constexpr char kBackupFile[] = "/sd/home/devices.tsv";

// Copie sur la carte SD (si elle est là) de la clé et des appareils.
void writeBackup() {
  FILE* f = fopen(kBackupFile, "w");
  if (!f) return;
  const std::string text = hpair::makeBackup(key.c_str(), registry.dump());
  fwrite(text.data(), 1, text.size(), f);
  fclose(f);
}

// Journal en flux : writeCheckpoint() écrit tout l'état, on l'envoie au fil de l'eau (réponse sans taille annoncée).
class HttpLog : public home::ByteLog {
 public:
  bool size(std::uint64_t& result) const override { result = sent_; return true; }
  bool readAt(std::uint64_t, void*, std::size_t) override { return false; }
  bool append(const void* data, std::size_t length) override {
    if (!http->client().connected()) return false;  // le téléphone ou le satellite a coupé
    http->sendContent(static_cast<const char*>(data), length);
    sent_ += length;
    return true;
  }
  bool truncate(std::uint64_t) override { return false; }
  bool sync() override { return true; }

 private:
  std::uint64_t sent_ = 0;
};

void saveDevices() {
  Preferences prefs;
  prefs.begin("homeplanner", false);
  prefs.putString("devs", registry.dump().c_str());
  prefs.end();
  writeBackup();
}

std::string randomText(size_t length) {
  // Sans 0/O ni 1/I : les codes se lisent sur un petit écran.
  static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  std::string out;
  for (size_t i = 0; i < length; ++i) out += alphabet[esp_random() % 32];
  return out;
}

// Checks the device token and the storage; sends the error response itself.
uint32_t wallClock() {
  const time_t t = time(nullptr);
  return t > 1700000000 ? static_cast<uint32_t>(t) : 0;
}

const hpair::Device* authorized() {
  registry.setClock(wallClock());
  const std::string token = http->header(HP_KEY_HEADER).c_str();
  const hpair::Device* device = registry.authorize(token, millis());
  if (!device) sendError(401, "pairing_key_required");
  else if (device->peer)
    registry.setInfo(token, http->client().remoteIP().toString().c_str(), http->header("X-HP-Firmware").c_str(),
                     http->header("X-HP-Board").c_str());
  caller = device;
  return device;
}

bool ready() {
  if (!authorized()) return false;
  if (!*store || !(*store)->healthy()) {
    sendError(503, "journal_unavailable");
    return false;
  }
  return true;
}

// Streamed one entity at a time to keep the response buffer small.
void handleSnapshot() {
  if (!ready()) return;
  const home::SyncCore& core = (*store)->core();
  hpCors(*http);
  http->setContentLength(CONTENT_LENGTH_UNKNOWN);
  http->send(200, "application/json; charset=utf-8", "");
  // « me » : identité et droits de l'appareil ; « pending » : demandes à valider (montrées aux adultes seulement).
  const hpair::Device& me = *caller;
  http->sendContent(String("{\"ok\":true,\"me\":{\"member\":\"") + jsonSafe(me.member) + "\",\"kind\":" + String(me.kind) +
                    ",\"ok\":" + (me.ok ? "true" : "false") + ",\"admin\":" + (me.admin ? "true" : "false") +
                    "},\"pending\":" + String(hpair::isAdult(me) ? registry.pending() : 0) +
                    ",\"join\":\"" + jsonSafe(hpair::isAdult(me) ? registry.joining(millis()) : std::string()) +
                    "\",\"central_id\":\"" + centralId() +
                    "\",\"last_sequence\":" +
                    String(static_cast<unsigned long>(core.lastSequence())) +
                    ",\"entities\":[");
  bool first = true;
  // « types=config,progress » : un satellite ne relit que ce qu'il affiche (réponse plus petite).
  const String types = String(",") + http->arg("types") + ",";
  const bool onlyTypes = http->hasArg("types");
  for (const auto& item : core.entities()) {
    const home::Entity& entity = item.second;
    // « types=config,progress,list:bins » : un type entier, ou une seule liste (« type:id »).
    if (onlyTypes && types.indexOf(String(",") + entity.entity_type.c_str() + ",") < 0 &&
        types.indexOf(String(",") + entity.entity_type.c_str() + ":" + entity.entity_id.c_str() + ",") < 0) continue;
    StaticJsonDocument<256> doc;  // strings are referenced, not copied
    doc["type"] = entity.entity_type.c_str();
    doc["id"] = entity.entity_id.c_str();
    doc["revision"] = static_cast<uint32_t>(entity.revision);
    doc["deleted"] = entity.deleted;
    doc["payload"] = entity.payload.c_str();
    String chunk = first ? "" : ",";
    String json;
    serializeJson(doc, json);
    chunk += json;
    http->sendContent(chunk);
    first = false;
  }
  http->sendContent("]}");
  http->sendContent("");
}

bool readString(JsonVariantConst value, size_t max, std::string& out) {
  const char* text = value.as<const char*>();
  if (!text || strlen(text) > max) return false;
  out = text;
  return true;
}

// Une autre centrale de la maison (satellite) valide ce qui se fait depuis la pièce : cases des routines, poubelles sorties
// articles de courses et tâches cochés.
// Réglages, contacts, lieux et droits restent aux adultes depuis un téléphone.
bool peerMayWrite(const home::Command& c) {
  return c.entity_type == "progress" || (c.entity_type == "list" && (c.entity_id == "bins" || c.entity_id == "shopping" || c.entity_id == "todo"));
}

// Copie du journal pour un satellite qui a une carte SD (ou un admin) : l'état entier, révisions et séquence comprises.
void handleReplica() {
  const hpair::Device* caller = authorized();
  if (!caller) return;
  if (!caller->peer && !caller->admin) {
    sendError(403, "forbidden");
    return;
  }
  if (!store || !*store || !(*store)->healthy()) {
    sendError(503, "journal_unavailable");
    return;
  }
  http->setContentLength(CONTENT_LENGTH_UNKNOWN);
  http->send(200, "application/octet-stream", "");
  HttpLog log;
  std::uint64_t bytes = 0;
  if (!(*store)->writeCheckpoint(log, bytes)) Serial.println("[REPLICA] stream interrupted");
  http->sendContent("");
}

// Clé et appareils (le même texte que la copie sur la carte SD de la principale).
void handleReplicaDevices() {
  const hpair::Device* caller = authorized();
  if (!caller) return;
  if (!caller->peer && !caller->admin) {
    sendError(403, "forbidden");
    return;
  }
  http->send(200, "text/plain", hpair::makeBackup(key.c_str(), registry.dump()).c_str());
}

void handlePush() {
  if (!ready()) return;
  const String body = http->arg("plain");
  if (!body.length() || body.length() > kMaxBody) {
    sendError(413, "invalid_or_oversized_body");
    return;
  }
  DynamicJsonDocument in(body.length() + 2048);
  if (deserializeJson(in, body) || in["protocol_version"] != 1) {
    sendError(400, "invalid_json_or_protocol");
    return;
  }
  JsonArrayConst list = in["commands"].as<JsonArrayConst>();
  if (list.isNull() || !list.size() || list.size() > kMaxCommands) {
    sendError(400, "invalid_command_count");
    return;
  }

  // Validate the whole batch before writing anything.
  std::vector<home::Command> commands;
  std::vector<bool> forbidden;
  size_t creations = 0;
  for (JsonObjectConst item : list) {
    home::Command c;
    if (!readString(item["op_id"], kMaxId, c.op_id) ||
        !readString(item["entity_type"], kMaxId, c.entity_type) ||
        !readString(item["entity_id"], kMaxId, c.entity_id) ||
        !readString(item["action"], 8, c.action) ||
        !readString(item["payload"], kMaxPayload, c.payload) ||
        !item["expected_revision"].is<uint32_t>() ||
        (c.entity_type != "config" && c.entity_type != "progress" &&
         c.entity_type != "list")) {
      sendError(400, "invalid_command");
      return;
    }
    c.expected_revision = item["expected_revision"].as<uint32_t>();
    forbidden.push_back(caller->peer ? !peerMayWrite(c) : adultOnly(c) && !hpair::isAdult(*caller));
    if (!forbidden.back() && c.action == "create") ++creations;
    commands.push_back(c);
  }
  if (creations && (*store)->core().entities().size() + creations > kMaxEntities) {
    sendError(507, "entity_limit");
    return;
  }

  std::vector<home::Command> allowed;
  for (size_t i = 0; i < commands.size(); ++i) if (!forbidden[i]) allowed.push_back(commands[i]);
  home::SyncService::PushResponse pushed;
  pushed.ok = true;
  if (!allowed.empty()) {
    home::SyncService service(**store);
    pushed = service.push(allowed);
    if (!pushed.ok) {
      sendError(503, "journal_write_failed");
      return;
    }
  }
  DynamicJsonDocument out(2048);
  out["ok"] = true;
  JsonArray results = out.createNestedArray("results");
  size_t next = 0;
  for (size_t i = 0; i < commands.size(); ++i) {
    JsonObject o = results.createNestedObject();
    o["op_id"] = commands[i].op_id.c_str();
    if (forbidden[i]) {
      o["status"] = "forbidden";  // droits d'adulte requis
      continue;
    }
    const home::CommandResult& r = pushed.results[next++];
    o["status"] = home::resultStatusName(r.status);
    o["entity_revision"] = static_cast<uint32_t>(r.entity_revision);
    o["change_seq"] = static_cast<uint32_t>(r.change_seq);
  }
  sendJson(200, out);
}

// Sans jeton. Ouvre une fenêtre de 60 s : le code s'affiche sur les centrales avec écran, et un appui
// sur le bouton de la centrale (écran ou non) accepte la demande.
void handlePairingRequest() {
  const std::string request = randomText(12);
  StaticJsonDocument<256> in;
  const String body = http->arg("plain");
  const bool parsed = body.length() && body.length() < 240 && !deserializeJson(in, body);
  const bool asAdmin = parsed && in["admin"] == true;
  // Une autre centrale de la maison demande à rejoindre : fenêtre de 5 min, acceptée par BOOT ou par un adulte.
  const bool peer = parsed && in["peer"] == true;
  registry.open(request, millis(), asAdmin, peer, parsed ? (in["name"] | "Centrale") : "Centrale");
  hpPairingRequested(static_cast<uint32_t>(http->client().remoteIP()));
  StaticJsonDocument<128> doc;
  doc["ok"] = true;
  doc["request_id"] = request.c_str();
  doc["window_s"] = (peer ? hpair::PEER_WINDOW_MS : hpair::WINDOW_MS) / 1000;
  sendJson(200, doc);
}

// Sans jeton. Avec « code » : le code d'appairage de la maison ; avec « request_id » : la demande ci-dessus,
// en attente de l'appui sur le bouton (réponse 202 tant qu'il n'a pas eu lieu).
void handlePairingClaim() {
  const String body = http->arg("plain");
  StaticJsonDocument<384> in;
  if (!body.length() || body.length() > 360 || deserializeJson(in, body)) {
    sendError(400, "invalid_json");
    return;
  }
  const std::string name = in["name"] | "";
  const std::string code = in["code"] | "";
  hpair::Device device;
  hpair::Claim claim;
  if (!code.empty()) claim = registry.claimCode(code, key.c_str(), name, millis(), randomText, device);
  else claim = registry.claimButton(in["request_id"] | "", name, millis(), randomText, device);
  switch (claim) {
    case hpair::CLAIM_OK: {
      saveDevices();
      hpClientAuthorized(static_cast<uint32_t>(http->client().remoteIP()));
      StaticJsonDocument<192> out;
      out["ok"] = true;
      out["token"] = device.token.c_str();
      out["device_id"] = device.id.c_str();
      out["admin"] = device.admin;
      sendJson(200, out);
      return;
    }
    case hpair::CLAIM_WAITING: {
      StaticJsonDocument<64> out;
      out["ok"] = true;
      out["status"] = "waiting";
      sendJson(202, out);
      return;
    }
    case hpair::CLAIM_EXPIRED: sendError(410, "pairing_expired"); return;
    case hpair::CLAIM_LOCKED: sendError(429, "too_many_attempts"); return;
    case hpair::CLAIM_FULL: sendError(409, "device_limit"); return;
    default: sendError(403, "pairing_refused"); return;
  }
}

// Appareils appairés : un adulte validé ou un admin voit tous les appareils, les autres seulement le leur.
void handleDevices() {
  const hpair::Device* self = authorized();
  if (!self) return;
  DynamicJsonDocument out(4608);
  out["ok"] = true;
  JsonObject central = out.createNestedObject("central");  // cette centrale (la principale)
  central["firmware"] = HP_FIRMWARE;
  central["board"] = HP_BOARD_ID;
  central["ip"] = http->client().localIP().toString();
  out["pending"] = hpair::isAdult(*self) ? registry.pending() : 0;
  out["join"] = hpair::isAdult(*self) ? registry.joining(millis()) : std::string();
  JsonArray list = out.createNestedArray("devices");
  const uint32_t now = millis();
  for (const hpair::Device& d : registry.devices()) {
    const bool mine = d.token == self->token;
    if (!mine && !hpair::isAdult(*self)) continue;
    JsonObject o = list.createNestedObject();
    o["id"] = d.id.c_str();
    o["name"] = d.name.c_str();
    o["member"] = d.member.c_str();
    o["kind"] = d.kind;
    o["validated"] = d.ok;
    o["admin"] = d.admin;
    o["peer"] = d.peer;
    o["self"] = mine;
    const uint32_t wall = wallClock();
    if (d.peer && d.epoch && wall >= d.epoch) o["seen_s_ago"] = d.seenKnown ? (now - d.seen) / 1000 : wall - d.epoch;  // la date murale survit au redémarrage
    else if (d.seenKnown) o["seen_s_ago"] = (now - d.seen) / 1000;
    else o["seen_s_ago"] = nullptr;
    if (d.peer) {
      o["ip"] = d.ip.c_str();
      o["firmware"] = d.fw.c_str();
      o["board"] = d.board.c_str();
    }
  }
  sendJson(200, out);
}

void sendAct(hpair::Act act) {
  switch (act) {
    case hpair::ACT_OK: {
      saveDevices();
      StaticJsonDocument<64> out;
      out["ok"] = true;
      sendJson(200, out);
      return;
    }
    case hpair::ACT_UNKNOWN: sendError(404, "unknown_device"); return;
    default: sendError(403, "forbidden"); return;
  }
}

bool readBody(StaticJsonDocument<256>& in) {
  const String body = http->arg("plain");
  if (!body.length() || body.length() > 240 || deserializeJson(in, body)) {
    sendError(400, "invalid_json");
    return false;
  }
  return true;
}

// « Qui je suis » : { member, kind: 1 enfant | 2 adulte }.
void handleIdentify() {
  const hpair::Device* self = authorized();
  if (!self) return;
  StaticJsonDocument<256> in;
  if (!readBody(in)) return;
  sendAct(registry.identify(self->id, in["member"] | "", in["kind"] | 0));
}

// Accepter ou refuser une demande : { id, approve }. Droits d'adulte requis.
void handleValidate() {
  const hpair::Device* self = authorized();
  if (!self) return;
  StaticJsonDocument<256> in;
  if (!readBody(in)) return;
  sendAct(registry.validate(self->id, in["id"] | "", in["approve"] | false));
}

// Nommer ou retirer un admin : { id, admin }. Droits d'admin requis.
void handleAdmin() {
  const hpair::Device* self = authorized();
  if (!self) return;
  StaticJsonDocument<256> in;
  if (!readBody(in)) return;
  sendAct(registry.setAdmin(self->id, in["id"] | "", in["admin"] | false));
}

// Accepter ou refuser la centrale qui demande à rejoindre : { approve }. Droits d'adulte requis.
void handleJoin() {
  const hpair::Device* self = authorized();
  if (!self) return;
  StaticJsonDocument<256> in;
  if (!readBody(in)) return;
  sendAct(in["approve"] == true ? registry.approveBy(self->id, millis()) : registry.refuseBy(self->id, millis()));
}

void handleRevoke() {
  const hpair::Device* self = authorized();
  if (!self) return;
  StaticJsonDocument<256> in;
  if (!readBody(in)) return;
  sendAct(registry.revokeBy(self->id, in["id"] | ""));
}

// Accès hors de la maison par le relais : l'état pour tout appareil appairé, le réglage pour un admin
// (et seulement depuis le réseau de la maison : le relais ne transmet pas cette route). Le secret n'est jamais relu.
void handleRemoteGet() {
  if (!authorized()) return;
  StaticJsonDocument<512> doc;
  doc["ok"] = true;
  hpRemoteInfoJson(doc.to<JsonObject>());
  sendJson(200, doc);
}

void handleRemoteSet() {
  const hpair::Device* self = authorized();
  if (!self) return;
  if (!self->admin) return sendError(403, "forbidden");
  if (!hpRemoteInfo().supported) return sendError(501, "not_supported");
  StaticJsonDocument<768> in;
  const String body = http->arg("plain");
  if (!body.length() || body.length() > 400 || deserializeJson(in, body)) return sendError(400, "invalid_json");
  const String url = in["url"] | "", household = in["household"] | "", secret = in["secret"] | "";
  if (!hpRemoteApply(url, household, secret, false)) return sendError(400, "invalid_remote");
  handleRemoteGet();
}

void handleOptions() {
  hpCors(*http);
  http->send(204, "text/plain", "");
}

#if HP_HAS_MESSAGES
// Messagerie du foyer (ADR-011) : un fichier à part sur la carte (ou la partition de la T5), à côté du journal.
hpmsg::Store messages(std::string(SD_MOUNT) + "/home/messages.jsonl");

// L'appareil peut-il écrire et lire des messages ? Il lui faut un membre et une identité validée (adulte, enfant ou admin).
bool messageCaller(hpmsg::Who& who) {
  const hpair::Device* self = authorized();
  if (!self) return false;
  if (self->peer || self->member.empty() || !(self->ok || self->admin)) {
    sendError(403, "identity_required");
    return false;
  }
  if (!messages.ready() && (!sdMounted() || !messages.open())) {
    sendError(503, "storage_unavailable");
    return false;
  }
  who.member = self->member;
  who.adult = hpair::isAdult(*self);
  return true;
}

void sendMessageResult(hpmsg::Result r) {
  if (r == hpmsg::OK || r == hpmsg::DUPLICATE) {
    StaticJsonDocument<128> doc;
    doc["ok"] = true;
    doc["duplicate"] = r == hpmsg::DUPLICATE;
    doc["last"] = messages.lastSeq();
    return sendJson(200, doc);
  }
  const int code = r == hpmsg::FORBIDDEN ? 403 : r == hpmsg::NOT_FOUND ? 404 : r == hpmsg::STORAGE ? 503 : 400;
  sendError(code, hpmsg::resultText(r));
}

bool messageBody(StaticJsonDocument<3072>& in) {
  const String body = http->arg("plain");
  if (!body.length() || body.length() > 2800 || deserializeJson(in, body)) {
    sendError(400, "invalid_json");
    return false;
  }
  return true;
}

// GET /api/v1/messages?since=<séquence> : ce qui a changé dans les conversations de l'appareil, par pages.
void handleMessagesGet() {
  hpmsg::Who who;
  if (!messageCaller(who)) return;
  const uint64_t since = strtoull(http->arg("since").c_str(), nullptr, 10);
  const std::string out = messages.since(who, since, 12000);
  hpCors(*http);
  http->send(200, "application/json; charset=utf-8", out.c_str());
}

// POST /api/v1/messages { id, conv, at, text } : l'auteur est le membre de l'appareil.
void handleMessagesPost() {
  hpmsg::Who who;
  if (!messageCaller(who)) return;
  StaticJsonDocument<3072> in;
  if (!messageBody(in)) return;
  sendMessageResult(messages.post(who, in["id"] | "", in["conv"] | "", in["at"] | static_cast<int64_t>(0), in["text"] | "",
                                  static_cast<int64_t>(time(nullptr))));
}

// POST /api/v1/messages/delete { id } : seulement ses propres messages.
void handleMessagesDelete() {
  hpmsg::Who who;
  if (!messageCaller(who)) return;
  StaticJsonDocument<3072> in;
  if (!messageBody(in)) return;
  sendMessageResult(messages.remove(who, in["id"] | "", static_cast<int64_t>(time(nullptr))));
}

// POST /api/v1/messages/read { conv, upto } : dernier message lu dans une conversation.
void handleMessagesRead() {
  hpmsg::Who who;
  if (!messageCaller(who)) return;
  StaticJsonDocument<3072> in;
  if (!messageBody(in)) return;
  sendMessageResult(messages.read(who, in["conv"] | "", in["upto"] | "", static_cast<int64_t>(time(nullptr))));
}

#else
// Pas de messagerie sur cette carte : les routes existent et le disent (501), l'application l'explique.
void handleMessagesGet() {
  if (authorized()) sendError(501, "not_supported");
}
void handleMessagesPost() { handleMessagesGet(); }
void handleMessagesDelete() { handleMessagesGet(); }
void handleMessagesRead() { handleMessagesGet(); }
#endif

}  // namespace

// Une fois par heure, depuis loop() : retire ce qui a plus de 30 jours.
void hpMessagesMaintain() {
#if HP_HAS_MESSAGES
  static uint32_t last = 0;
  if (last && millis() - last < 3600000UL) return;
  last = millis();
  if (!messages.ready() && (!sdMounted() || !messages.open())) return;
  if (messages.purge(static_cast<int64_t>(time(nullptr)))) Serial.println("[MESSAGES] purged messages older than 30 days");
#endif
}

void hpCors(WebServer& server) {
  const String origin = server.header("Origin");
  bool allowed = origin.startsWith("http://localhost:") ||
                 origin.startsWith("http://127.0.0.1:");
  for (const char* candidate : kAllowedOrigins) allowed |= origin == candidate;
  if (allowed) {
    server.sendHeader("Access-Control-Allow-Origin", origin);
    server.sendHeader("Vary", "Origin");
  }
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers",
                    "Content-Type, X-HomePlanner-Key, X-HomePlanner-OTA");
  server.sendHeader("Access-Control-Allow-Private-Network", "true");
}

void hpKeyRenew() {
  // No 0/O or 1/I: the key is read from the small screen and typed on a phone.
  static const char alphabet[] = "ABCDEFGHJKLMNPQRSTUVWXYZ23456789";
  key = "";
  for (size_t i = 0; i < kKeyLength; ++i) key += alphabet[esp_random() % 32];
  Preferences prefs;
  prefs.begin("homeplanner", false);
  prefs.putString("key", key);
  prefs.end();
  writeBackup();
}

void hpKeyLoad() {
  Preferences prefs;
  prefs.begin("homeplanner", false);
  key = prefs.getString("key", "");
  registry.load(prefs.getString("devs", "").c_str());
  prefs.end();
  // Centrale neuve avec la carte SD d'une ancienne principale : on reprend sa clé et ses appareils.
  if (registry.devices().empty() && !hpIsSatellite()) {
    std::string text;
    if (FILE* f = fopen(kBackupFile, "r")) {
      char buffer[256];
      size_t n;
      while ((n = fread(buffer, 1, sizeof(buffer), f)) > 0 && text.size() < 16384) text.append(buffer, n);
      fclose(f);
    }
    std::string savedKey, devices;
    if (hpair::splitBackup(text, savedKey, devices) && savedKey.length() == kKeyLength) {
      hpair::Registry restored;
      restored.load(devices);
      if (!restored.devices().empty()) {
        registry.load(devices);
        key = savedKey.c_str();
        Preferences back;
        back.begin("homeplanner", false);
        back.putString("key", key);
        back.end();
        saveDevices();
        Serial.printf("[PAIRING] %u appareil(s) repris de la carte SD\n", static_cast<unsigned>(registry.devices().size()));
      }
    }
  }
  if (key.length() != kKeyLength) hpKeyRenew();
}

const String& hpKey() { return key; }
bool hpPairingButton() { return registry.approve(millis()); }
bool hpPairingOpen() { return registry.windowOpen(millis()); }
size_t hpDeviceCount() { return registry.devices().size(); }
// Modifie une donnée partagée depuis cette centrale (toucher sur l'écran d'une principale) : change() reçoit le texte
// actuel (vide s'il n'existe pas) et rend le nouveau.
bool hpEntityUpdate(const char* type, const char* id, const std::function<std::string(const std::string&)>& change) {
  if (!store || !*store || !(*store)->healthy()) return false;
  std::string current;
  uint32_t revision = 0;
  for (const auto& item : (*store)->core().entities()) {
    const home::Entity& e = item.second;
    if (e.entity_type != type || e.entity_id != id) continue;
    if (!e.deleted) {
      current = e.payload;
      revision = static_cast<uint32_t>(e.revision);
    } else {
      revision = static_cast<uint32_t>(e.revision);
    }
    break;
  }
  home::Command c;
  static uint32_t counter = 0;
  c.op_id = "local-" + std::to_string(millis()) + "-" + std::to_string(++counter);
  c.entity_type = type;
  c.entity_id = id;
  c.action = revision ? "set" : "create";
  c.expected_revision = revision;
  c.payload = change(current);
  if (c.payload.size() > kMaxPayload) return false;
  home::SyncService service(**store);
  const auto pushed = service.push({c});
  return pushed.ok && !pushed.results.empty() && (pushed.results[0].status == home::ResultStatus::Applied || pushed.results[0].status == home::ResultStatus::Duplicate);
}

bool hpAdminKey(const char* key) {
  if (!key || !*key) return false;
  const hpair::Device* d = registry.authorize(key, millis());
  return d && d->admin && !d->peer;
}

// Une fois par minute : écrit les dates de lecture des centrales (au plus toutes les 30 min chacune) et retire celles
// qu'on n'a pas vues depuis deux semaines.
void hpDevicesMaintain() {
  registry.setClock(wallClock());
  registry.prune(wallClock(), 14UL * 86400UL);
  if (registry.takeDirty()) saveDevices();
}

void hpDevicesClear() {
  registry.clear();
  saveDevices();
}

void hpApiRegister(WebServer& server, home::JournaledSyncCore*& journal) {
  http = &server;
  store = &journal;
  server.on("/api/v1/sync/snapshot", HTTP_GET, handleSnapshot);
  server.on("/api/v1/sync/snapshot", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/sync/push", HTTP_POST, handlePush);
  server.on("/api/v1/sync/push", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/pairing/request", HTTP_POST, handlePairingRequest);
  server.on("/api/v1/pairing/request", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/pairing/claim", HTTP_POST, handlePairingClaim);
  server.on("/api/v1/pairing/claim", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/replica", HTTP_GET, handleReplica);
  server.on("/api/v1/replica/devices", HTTP_GET, handleReplicaDevices);
  server.on("/api/v1/remote", HTTP_GET, handleRemoteGet);
  server.on("/api/v1/remote", HTTP_POST, handleRemoteSet);
  server.on("/api/v1/remote", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/messages", HTTP_GET, handleMessagesGet);
  server.on("/api/v1/messages", HTTP_POST, handleMessagesPost);
  server.on("/api/v1/messages", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/messages/delete", HTTP_POST, handleMessagesDelete);
  server.on("/api/v1/messages/delete", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/messages/read", HTTP_POST, handleMessagesRead);
  server.on("/api/v1/messages/read", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/devices", HTTP_GET, handleDevices);
  server.on("/api/v1/devices", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/devices/revoke", HTTP_POST, handleRevoke);
  server.on("/api/v1/devices/revoke", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/devices/identify", HTTP_POST, handleIdentify);
  server.on("/api/v1/devices/identify", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/devices/validate", HTTP_POST, handleValidate);
  server.on("/api/v1/devices/validate", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/devices/join", HTTP_POST, handleJoin);
  server.on("/api/v1/devices/join", HTTP_OPTIONS, handleOptions);
  server.on("/api/v1/devices/admin", HTTP_POST, handleAdmin);
  server.on("/api/v1/devices/admin", HTTP_OPTIONS, handleOptions);
}
