#include "remote_logic.h"

#ifdef ARDUINO
#include "board.h"  // HP_HAS_RELAY : selon la carte
#endif
#if !defined(ARDUINO) || HP_HAS_RELAY

#include <ArduinoJson.h>
#include <cctype>
#include <cstdio>
#include <cstring>

namespace {
constexpr size_t kMaxRequestJson = 24000;

bool startsWith(const std::string& s, const char* prefix) { return s.rfind(prefix, 0) == 0; }

bool tokenChars(const std::string& s, const char* extra) {
  for (char c : s)
    if (!std::isalnum(static_cast<unsigned char>(c)) && !std::strchr(extra, c)) return false;
  return true;
}
}  // namespace

std::string hpRemoteNormalizeUrl(const std::string& url) {
  std::string u = url;
  while (!u.empty() && u.back() == '/') u.pop_back();
  if (!startsWith(u, "https://") || u.size() <= 8 || u.size() > 120) return "";
  const std::string rest = u.substr(8);
  if (rest.find_first_of(" ?#\"\\\t\r\n") != std::string::npos || rest[0] == '/' || rest[0] == ':') return "";
  return u;
}

bool hpRemoteHouseholdOk(const std::string& id) {
  if (id.size() < 2 || id.size() > 32) return false;
  for (size_t i = 0; i < id.size(); i++) {
    const char c = id[i];
    const bool ok = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || (i > 0 && (c == '-' || c == '_'));
    if (!ok) return false;
  }
  return true;
}

bool hpRemotePathAllowed(const std::string& method, const std::string& path) {
  const size_t q = path.find('?');
  const std::string route = path.substr(0, q);
  const std::string query = q == std::string::npos ? "" : path.substr(q + 1);
  if (query.size() > 256 || !tokenChars(query, "_:,=&.-")) return false;
  if (method == "GET") {
    if (route == "/api/v1/health" || route == "/api/v1/sync/snapshot" || route == "/api/v1/devices" || route == "/api/v1/messages") return true;
    return false;
  }
  if (method == "POST") {
    if (!query.empty()) return false;
    return route == "/api/v1/sync/push" || route == "/api/v1/devices/identify" || route == "/api/v1/devices/validate" ||
           route == "/api/v1/devices/admin" || route == "/api/v1/devices/revoke" || route == "/api/v1/messages" ||
           route == "/api/v1/messages/delete" || route == "/api/v1/messages/read";
  }
  return false;
}

bool hpRemoteParseRequest(const std::string& json, HpRemoteRequest& out) {
  if (json.empty() || json.size() > kMaxRequestJson) return false;
  DynamicJsonDocument doc(kMaxRequestJson + 512);
  if (deserializeJson(doc, json)) return false;
  HpRemoteRequest r;
  r.id = doc["id"] | "";
  r.method = doc["method"] | "";
  r.path = doc["path"] | "";
  r.key = doc["key"] | "";
  r.body = doc["body"] | "";
  if (r.id.empty() || r.id.size() > 32 || !tokenChars(r.id, "-_")) return false;
  if (r.key.size() > 64 || r.key.find_first_of("\r\n") != std::string::npos) return false;
  if (!hpRemotePathAllowed(r.method, r.path)) return false;
  out = r;
  return true;
}

std::string hpRemoteReplyJson(int status, const std::string& contentType, const std::string& body) {
  std::string out;
  out.reserve(body.size() + body.size() / 8 + 96);
  auto quoted = [&out](const std::string& text) {
    out += '"';
    for (unsigned char c : text) {
      switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
          if (c < 0x20) {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\u%04x", c);
            out += buf;
          } else out += static_cast<char>(c);
      }
    }
    out += '"';
  };
  out += "{\"status\":" + std::to_string(status) + ",\"content_type\":";
  quoted(contentType);
  out += ",\"body\":";
  quoted(body);
  out += "}";
  return out;
}

#endif  // !ARDUINO || HP_HAS_RELAY
