// Tests de la partie portable de l'accès à distance.
#include <ArduinoJson.h>
#include <cassert>
#include <cstdio>

#include "remote_logic.h"

int main() {
  assert(hpRemoteNormalizeUrl("https://relay.example.org/") == "https://relay.example.org");
  assert(hpRemoteNormalizeUrl("https://relay.example.org:8443//") == "https://relay.example.org:8443");
  assert(hpRemoteNormalizeUrl("https://relay.example.org/base") == "https://relay.example.org/base");
  assert(hpRemoteNormalizeUrl("http://relay.example.org").empty());  // jamais en clair
  assert(hpRemoteNormalizeUrl("https://").empty() && hpRemoteNormalizeUrl("").empty());
  assert(hpRemoteNormalizeUrl("https://a b.example").empty() && hpRemoteNormalizeUrl("https://a.example/?x=1").empty());
  assert(hpRemoteNormalizeUrl("https:///x").empty() && hpRemoteNormalizeUrl("https://:80").empty());

  assert(hpRemoteHouseholdOk("dupont") && hpRemoteHouseholdOk("a1") && hpRemoteHouseholdOk("mon-foyer_2"));
  assert(!hpRemoteHouseholdOk("a") && !hpRemoteHouseholdOk("Dupont") && !hpRemoteHouseholdOk("-x") && !hpRemoteHouseholdOk("a b") &&
         !hpRemoteHouseholdOk(std::string(33, 'a')));

  for (const char* ok : {"/api/v1/health", "/api/v1/sync/snapshot", "/api/v1/sync/snapshot?types=list:shopping,config&x=1.2", "/api/v1/devices"})
    assert(hpRemotePathAllowed("GET", ok));
  for (const char* ok : {"/api/v1/sync/push", "/api/v1/devices/identify", "/api/v1/devices/validate", "/api/v1/devices/admin", "/api/v1/devices/revoke"})
    assert(hpRemotePathAllowed("POST", ok));
  for (const char* no : {"/api/v1/pairing/request", "/api/v1/pairing/claim", "/api/v1/ota", "/api/v1/update", "/api/v1/devices/join", "/api/v1/replica",
                         "/api/v1/replica/devices", "/api/v1/remote", "/", "/_cfg", "/wifi", "/api/v1/../ota", "/api/v1/sync/snapshot?a=b c", "/api/v1/sync/snapshot?a=%20"}) {
    assert(!hpRemotePathAllowed("GET", no));
    assert(!hpRemotePathAllowed("POST", no));
  }
  assert(!hpRemotePathAllowed("GET", "/api/v1/sync/push") && !hpRemotePathAllowed("POST", "/api/v1/sync/snapshot"));
  // Messagerie (ADR-011).
  assert(hpRemotePathAllowed("GET", "/api/v1/messages?since=12") && hpRemotePathAllowed("POST", "/api/v1/messages") &&
         hpRemotePathAllowed("POST", "/api/v1/messages/delete") && hpRemotePathAllowed("POST", "/api/v1/messages/read"));
  assert(!hpRemotePathAllowed("GET", "/api/v1/messages/read") && !hpRemotePathAllowed("POST", "/api/v1/messages/other"));
  assert(!hpRemotePathAllowed("POST", "/api/v1/sync/push?x=1") && !hpRemotePathAllowed("DELETE", "/api/v1/health"));
  assert(!hpRemotePathAllowed("POST", "/api/v1/remote"));  // le réglage du relais ne se change qu'à la maison

  HpRemoteRequest r;
  assert(hpRemoteParseRequest("{\"id\":\"a1b2c3d4e5f60718\",\"method\":\"POST\",\"path\":\"/api/v1/sync/push\",\"key\":\"abcd1234\",\"body\":\"{\\\"x\\\":1}\"}", r));
  assert(r.id == "a1b2c3d4e5f60718" && r.method == "POST" && r.path == "/api/v1/sync/push" && r.key == "abcd1234" && r.body == "{\"x\":1}");
  assert(hpRemoteParseRequest("{\"id\":\"x1\",\"method\":\"GET\",\"path\":\"/api/v1/health\"}", r) && r.body.empty() && r.key.empty());
  assert(!hpRemoteParseRequest("", r) && !hpRemoteParseRequest("pas du json", r));
  assert(!hpRemoteParseRequest("{\"id\":\"\",\"method\":\"GET\",\"path\":\"/api/v1/health\"}", r));
  assert(!hpRemoteParseRequest("{\"id\":\"../x\",\"method\":\"GET\",\"path\":\"/api/v1/health\"}", r));
  assert(!hpRemoteParseRequest("{\"id\":\"x1\",\"method\":\"POST\",\"path\":\"/api/v1/pairing/claim\"}", r));
  assert(!hpRemoteParseRequest("{\"id\":\"x1\",\"method\":\"GET\",\"path\":\"/api/v1/health\",\"key\":\"a\\r\\nX: y\"}", r));
  assert(!hpRemoteParseRequest(std::string(30000, ' '), r));

  const std::string reply = hpRemoteReplyJson(200, "application/json", "{\"a\":\"b\\\"c\",\n\"é\":1}\t\x01");
  StaticJsonDocument<256> back;
  assert(!deserializeJson(back, reply));
  assert(back["status"] == 200 && std::string(back["content_type"] | "") == "application/json");
  assert(std::string(back["body"] | "") == "{\"a\":\"b\\\"c\",\n\"é\":1}\t\x01");
  assert(hpRemoteReplyJson(204, "", "") == "{\"status\":204,\"content_type\":\"\",\"body\":\"\"}");

  std::puts("remote tests OK");
  return 0;
}
