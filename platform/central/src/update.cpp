#include "update.h"

#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <Update.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

#include "board.h"
#include "screen.h"
#include "version.h"

// Le cœur Arduino valide un nouveau firmware dès son démarrage ; on préfère attendre qu'il ait retrouvé le Wi-Fi.
extern "C" bool verifyRollbackLater() { return true; }

namespace {
constexpr uint32_t kCheckEveryMs = 24UL * 3600 * 1000, kFirstCheckMs = 90000, kRetryMs = 3600000;
constexpr uint32_t kValidAfterMs = 30000, kGiveUpMs = 180000;
constexpr int kMinSize = 100000;

HpUpdateInfo info;
String md5;
int size = 0;
bool requested = false, checkedOnce = false;
uint32_t lastTry = 0;
int nightDone = -1;  // jour (tm_yday) de la dernière tentative de nuit

String url(const char* file) { return String(HP_UPDATE_BASE) + HP_UPDATE_DIR + "/" + file; }

bool runningPending() {
  esp_ota_img_states_t state;
  const esp_partition_t* running = esp_ota_get_running_partition();
  return running && esp_ota_get_state_partition(running, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY;
}

void remember(const char* name, const String& value) {
  Preferences prefs;
  prefs.begin("homeplanner", false);
  if (value.length()) prefs.putString(name, value);
  else prefs.remove(name);
  prefs.end();
}

// GET en HTTPS, certificats racine fournis par le framework (ceux de Mozilla).
bool open(HTTPClient& http, NetworkClientSecure& tls, const String& address, int& code) {
  tls.useBuiltinCACertBundle();
  http.setConnectTimeout(8000);
  http.setTimeout(15000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  if (!http.begin(tls, address)) return false;
  http.setUserAgent("HomePlanner/" HP_FIRMWARE);
  code = http.GET();
  return code == 200;
}

int lastPercent = -1;
void progress(size_t done, size_t total) {
  const int percent = total ? static_cast<int>(done * 100 / total) : 0;
  if (percent / 5 == lastPercent / 5) return;
  lastPercent = percent;
  char text[24];
  snprintf(text, sizeof(text), "Téléchargement %d %%", percent);
  hpScreenMessage("Mise à jour", text);
}

bool install() {
  if (!hpUpdateCheck() || !info.newer) {
    if (info.error.isEmpty()) info.error = "already_up_to_date";
    return false;
  }
  Serial.printf("[UPDATE] installing %s\n", info.latest.c_str());
  hpScreenMessage("Mise à jour", info.latest.c_str());
  NetworkClientSecure tls;
  HTTPClient http;
  int code = 0;
  if (!open(http, tls, url("firmware.bin"), code)) {
    info.error = String("download_http_") + code;
    http.end();
    return false;
  }
  const int length = http.getSize();
  if (length < kMinSize || (size && length != size)) {
    info.error = "bad_size";
    http.end();
    return false;
  }
  if (!Update.begin(length)) {
    info.error = "no_room";
    http.end();
    return false;
  }
  if (md5.length() == 32) Update.setMD5(md5.c_str());
  lastPercent = -1;
  Update.onProgress(progress);
  const size_t written = Update.writeStream(*http.getStreamPtr());
  http.end();
  if (written != static_cast<size_t>(length) || !Update.end()) {
    info.error = String("write_failed_") + Update.getError();
    Update.abort();
    Serial.printf("[UPDATE] failed: %s\n", info.error.c_str());
    hpScreenMessage("Mise à jour", "Échec : on garde la version actuelle");
    delay(2000);
    return false;
  }
  remember("upd_try", info.latest);  // si on revient en arrière, on le saura au démarrage
  Serial.println("[UPDATE] done, restarting");
  hpScreenMessage("Mise à jour", "Redémarrage...");
  delay(800);
  ESP.restart();
  return true;
}
}  // namespace

void hpUpdateBegin() {
  Preferences prefs;
  prefs.begin("homeplanner", true);
  const String tried = prefs.getString("upd_try", "");
  info.failed = prefs.getString("upd_bad", "");
  prefs.end();
  info.pending = runningPending();
  if (tried.length() && !info.pending && hpNewerVersion(tried.c_str(), HP_FIRMWARE)) {
    // La tentative précédente n'a pas tenu : la puce est revenue sur ce firmware.
    Serial.printf("[UPDATE] %s was rolled back\n", tried.c_str());
    info.failed = tried;
    info.error = "rolled_back";
    remember("upd_bad", tried);
  }
  if (tried.length() && !info.pending) remember("upd_try", "");
  if (info.pending) Serial.println("[UPDATE] new firmware, waiting for Wi-Fi before keeping it");
}

void hpUpdateTick(bool online, int minute) {
  const uint32_t now = millis();
  if (info.pending) {
    if (online && now > kValidAfterMs) {
      esp_ota_mark_app_valid_cancel_rollback();
      info.pending = false;
      remember("upd_try", "");
      if (info.failed == HP_FIRMWARE) {
        info.failed = "";
        remember("upd_bad", "");
      }
      Serial.println("[UPDATE] new firmware kept");
    } else if (now > kGiveUpMs) {
      Serial.println("[UPDATE] no Wi-Fi with the new firmware, going back");
      hpScreenMessage("Mise à jour", "Retour à la version précédente");
      delay(1500);
      esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    return;  // ni lecture ni installation tant que ce firmware n'est pas validé
  }
  if (!online) return;
  if (requested) {
    requested = false;
    install();
    return;
  }
  const bool due = !checkedOnce ? now > kFirstCheckMs : now - info.checkedAt > kCheckEveryMs;
  if (due && (!lastTry || now - lastTry > kRetryMs)) {
    lastTry = now;
    checkedOnce = true;
    hpUpdateCheck();
  }
  if (info.autoNight && info.newer && info.latest != info.failed && minute >= 0) {
    time_t t = time(nullptr);
    struct tm local;
    localtime_r(&t, &local);
    if (local.tm_yday != nightDone && hpInNightSlot(minute, hpNightMinute(ESP.getEfuseMac()))) {
      nightDone = local.tm_yday;  // une seule tentative par nuit
      Serial.println("[UPDATE] night update");
      install();
    }
  }
}

bool hpUpdateCheck() {
  NetworkClientSecure tls;
  HTTPClient http;
  int code = 0;
  if (!open(http, tls, url("manifest.json"), code)) {
    info.error = code > 0 ? String("manifest_http_") + code : String("unreachable");
    http.end();
    return false;
  }
  const String body = http.getString();
  http.end();
  StaticJsonDocument<128> filter;
  filter["version"] = true;
  filter["ota"] = true;
  DynamicJsonDocument doc(1024);
  if (deserializeJson(doc, body, DeserializationOption::Filter(filter)) || !(doc["version"] | "")[0]) {
    info.error = "bad_manifest";
    return false;
  }
  info.latest = doc["version"].as<const char*>();
  md5 = doc["ota"]["md5"] | "";
  size = doc["ota"]["size"] | 0;
  info.newer = hpNewerVersion(info.latest.c_str(), HP_FIRMWARE);
  info.checkedAt = millis() ? millis() : 1;
  checkedOnce = true;
  info.error = "";
  Serial.printf("[UPDATE] published %s (running %s)\n", info.latest.c_str(), HP_FIRMWARE);
  return true;
}

void hpUpdateRequest() { requested = true; }
bool hpUpdateRequested() { return requested; }
void hpUpdateSetAuto(bool on) { info.autoNight = on; }
const HpUpdateInfo& hpUpdate() { return info; }

void hpUpdateJson(JsonObject out) {
  out["current"] = HP_FIRMWARE;
  if (info.latest.length()) out["latest"] = info.latest;
  out["available"] = info.newer;
  if (info.checkedAt) out["checked_s_ago"] = (millis() - info.checkedAt) / 1000;
  if (info.error.length()) out["error"] = info.error;
  if (info.failed.length()) out["rolled_back"] = info.failed;
  out["auto"] = info.autoNight;
  out["pending"] = info.pending;
  out["installing"] = requested;
}
