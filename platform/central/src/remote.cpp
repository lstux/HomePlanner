#include "remote.h"

void hpRemoteInfoJson(JsonObject out) {
  const HpRemoteInfo info = hpRemoteInfo();
  out["supported"] = info.supported;
  out["configured"] = info.configured;
  if (info.configured) {
    out["url"] = info.url;
    out["household"] = info.household;
    out["connected"] = info.connected;
    out["served"] = info.served;
    if (info.connected) out["last_ok_seconds"] = info.lastOkSeconds;
    if (info.error.length()) out["error"] = info.error;
  }
}

#if HP_HAS_RELAY

#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <Preferences.h>
#include <WiFi.h>
#include <mutex>

#include "remote_logic.h"
#include "version.h"

namespace {
constexpr uint32_t kPollTimeoutMs = 35000, kLocalTimeoutMs = 12000, kConnectedWithinMs = 70000;
#if HP_HAS_TOUCH
constexpr size_t kMaxLocalReply = 96000;  // cartes avec PSRAM
#else
constexpr size_t kMaxLocalReply = 32000;  // sans PSRAM : 512 Ko de RAM en tout
#endif
constexpr uint32_t kBackoffMinMs = 5000, kBackoffMaxMs = 60000;

std::mutex mu;
String url, household, secret;  // protégés par mu (copiés par la tâche)
volatile uint32_t generation = 1;
volatile bool online = false;
bool taskStarted = false;
String lastError;
uint32_t lastOk = 0, served = 0;
bool everOk = false;

void setError(const String& e) {
  mu.lock();
  lastError = e;
  mu.unlock();
}
void markOk() {
  mu.lock();
  lastOk = millis();
  everOk = true;
  lastError = "";
  mu.unlock();
}

// Exécute la requête sur notre propre serveur (par l'adresse locale) : mêmes jetons, mêmes droits que depuis la maison.
void serveLocally(const HpRemoteRequest& request, int& status, String& contentType, String& body) {
  status = 502;
  contentType = "application/json";
  body = "{\"ok\":false,\"error\":\"local_error\"}";
  WiFiClient client;
  HTTPClient local;
  local.setConnectTimeout(3000);
  local.setTimeout(kLocalTimeoutMs);
  const char* wanted[] = {"Content-Type"};
  local.collectHeaders(wanted, 1);
  if (!local.begin(client, String("http://") + WiFi.localIP().toString() + request.path.c_str())) return;
  if (!request.key.empty()) local.addHeader("X-HomePlanner-Key", request.key.c_str());
  int code;
  if (request.method == "POST") {
    local.addHeader("Content-Type", "application/json");
    code = local.POST(String(request.body.c_str()));
  } else {
    code = local.GET();
  }
  if (code <= 0) {
    body = String("{\"ok\":false,\"error\":\"local_") + HTTPClient::errorToString(code) + "\"}";
  } else if (local.getSize() > static_cast<int>(kMaxLocalReply)) {
    body = "{\"ok\":false,\"error\":\"reply_too_large\"}";
  } else {
    status = code;
    body = local.getString();
    const String type = local.header("Content-Type");
    if (type.length()) contentType = type;
  }
  local.end();
}

void task(void*) {
  NetworkClientSecure tls;
  HTTPClient http;
  String base, user, pass;
  uint32_t seen = 0, backoff = kBackoffMinMs;
  for (;;) {
    if (!online) {
      http.end();
      tls.stop();
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    if (seen != generation) {
      mu.lock();
      base = url;
      user = household;
      pass = secret;
      seen = generation;
      mu.unlock();
      http.end();
      tls.stop();
      backoff = kBackoffMinMs;
    }
    if (base.isEmpty()) {
      vTaskDelay(pdMS_TO_TICKS(2000));
      continue;
    }
    tls.useBuiltinCACertBundle();  // le certificat du relais est vérifié (racines Mozilla du framework)
    http.setReuse(true);
    http.setConnectTimeout(8000);
    http.setTimeout(kPollTimeoutMs);
    http.setUserAgent("HomePlanner/" HP_FIRMWARE);
    if (!http.begin(tls, base + "/relay/v1/poll")) {
      setError("relay_url");
      vTaskDelay(pdMS_TO_TICKS(backoff));
      continue;
    }
    http.setAuthorization(user.c_str(), pass.c_str());
    const int code = http.GET();
    if (code == 204) {
      http.end();
      markOk();
      backoff = kBackoffMinMs;
      continue;
    }
    if (code != 200) {
      setError(code < 0 ? String("relay_") + HTTPClient::errorToString(code) : String("relay_http_") + code);
      http.end();
      tls.stop();
      vTaskDelay(pdMS_TO_TICKS(backoff));
      backoff = min(backoff * 2, kBackoffMaxMs);
      continue;
    }
    const String text = http.getString();
    http.end();
    markOk();
    backoff = kBackoffMinMs;

    HpRemoteRequest request;
    if (!hpRemoteParseRequest(text.c_str(), request)) {
      setError("request_refused");  // refusée par la centrale : le téléphone attendra la fin du délai du relais
      continue;
    }
    int status;
    String type, body;
    serveLocally(request, status, type, body);
    const std::string payload = hpRemoteReplyJson(status, type.c_str(), body.c_str());
    body = "";
    if (!http.begin(tls, base + "/relay/v1/reply/" + request.id.c_str())) continue;
    http.setAuthorization(user.c_str(), pass.c_str());
    http.addHeader("Content-Type", "application/json");
    const int back = http.POST(String(payload.c_str()));
    http.end();
    if (back == 204) {
      mu.lock();
      served++;
      mu.unlock();
    } else if (back != 404) {  // 404 : le téléphone avait déjà renoncé
      setError(back < 0 ? String("reply_") + HTTPClient::errorToString(back) : String("reply_http_") + back);
    }
  }
}
}  // namespace

void hpRemoteBegin() {
  Preferences prefs;
  prefs.begin("homeplanner", true);
  const String u = prefs.getString("rurl", ""), h = prefs.getString("rhh", ""), s = prefs.getString("rsec", "");
  prefs.end();
  mu.lock();
  if (!hpRemoteNormalizeUrl(u.c_str()).empty() && hpRemoteHouseholdOk(h.c_str()) && s.length()) {
    url = u;
    household = h;
    secret = s;
  }
  generation++;
  mu.unlock();
}

void hpRemoteTick(bool isOnline) {
  online = isOnline;
  if (!isOnline || taskStarted || url.isEmpty()) return;
  taskStarted = xTaskCreate(task, "relay", 16384, nullptr, 1, nullptr) == pdPASS;
}

bool hpRemoteApply(const String& newUrl, const String& newHousehold, const String& newSecret, bool keepSecret) {
  Preferences prefs;
  if (newUrl.isEmpty()) {  // tout oublier
    prefs.begin("homeplanner", false);
    prefs.remove("rurl");
    prefs.remove("rhh");
    prefs.remove("rsec");
    prefs.end();
    mu.lock();
    url = household = secret = "";
    lastError = "";
    everOk = false;
    generation++;
    mu.unlock();
    return true;
  }
  const std::string normalized = hpRemoteNormalizeUrl(newUrl.c_str());
  if (normalized.empty() || !hpRemoteHouseholdOk(newHousehold.c_str())) return false;
  String finalSecret = newSecret;
  if (keepSecret || finalSecret.isEmpty()) {
    mu.lock();
    finalSecret = secret;
    mu.unlock();
  }
  if (finalSecret.isEmpty() || finalSecret.length() > 64) return false;
  prefs.begin("homeplanner", false);
  prefs.putString("rurl", normalized.c_str());
  prefs.putString("rhh", newHousehold);
  prefs.putString("rsec", finalSecret);
  prefs.end();
  mu.lock();
  url = normalized.c_str();
  household = newHousehold;
  secret = finalSecret;
  lastError = "";
  everOk = false;
  generation++;
  mu.unlock();
  return true;
}

HpRemoteInfo hpRemoteInfo() {
  HpRemoteInfo info;
  info.supported = true;
  mu.lock();
  info.configured = !url.isEmpty();
  info.url = url;
  info.household = household;
  info.error = lastError;
  info.served = served;
  const uint32_t age = millis() - lastOk;
  info.connected = everOk && age < kConnectedWithinMs;
  info.lastOkSeconds = everOk ? age / 1000 : 0;
  mu.unlock();
  return info;
}

#endif  // HP_HAS_RELAY
