import test from "node:test";
import assert from "node:assert/strict";
import { householdOk, relayAddress, parseRemote, relayable, relayUrl, remoteToKeep, remoteStateText, relayStatusMessage } from "../remote.js";

test("identifiant du foyer et adresse du relais", () => {
  assert.ok(householdOk("dupont") && householdOk("mon-foyer_2"));
  assert.ok(!householdOk("A") && !householdOk("Dupont") && !householdOk("a b") && !householdOk(""));
  assert.equal(relayAddress("https://relay.example.org/"), "https://relay.example.org");
  assert.equal(relayAddress(" https://relay.example.org:8443// "), "https://relay.example.org:8443");
  assert.equal(relayAddress("http://relay.example.org"), "");
  assert.equal(relayAddress("https://relay.example.org/?a=1"), "");
  assert.equal(relayAddress("n'importe quoi"), "");
});

test("seules les routes prévues passent par le relais", () => {
  for (const [m, p] of [["GET", "/api/v1/health"], ["GET", "/api/v1/sync/snapshot?types=list:shopping,config"], ["POST", "/api/v1/sync/push"], ["GET", "/api/v1/devices"], ["POST", "/api/v1/devices/revoke"],
    ["GET", "/api/v1/messages?since=12"], ["POST", "/api/v1/messages"], ["POST", "/api/v1/messages/delete"], ["POST", "/api/v1/messages/read"]])
    assert.ok(relayable(m, p), `${m} ${p}`);
  for (const [m, p] of [["POST", "/api/v1/pairing/claim"], ["POST", "/api/v1/pairing/request"], ["POST", "/api/v1/ota"], ["POST", "/api/v1/update"], ["GET", "/api/v1/remote"],
    ["POST", "/api/v1/remote"], ["POST", "/api/v1/devices/join"], ["GET", "/api/v1/sync/push"], ["POST", "/api/v1/sync/push?x=1"], ["GET", "/api/v1/sync/snapshot?a=b c"], ["GET", "/"], ["GET", "/api/v1/messages/read"], ["POST", "/api/v1/messages/x"]])
    assert.ok(!relayable(m, p), `${m} ${p}`);
});

test("adresse à travers le relais", () => {
  const remote = parseRemote({ url: "https://relay.example.org/", household: "dupont" });
  assert.deepEqual(remote, { url: "https://relay.example.org", household: "dupont" });
  assert.equal(relayUrl(remote, "GET", "/api/v1/sync/snapshot?types=config"), "https://relay.example.org/h/dupont/api/v1/sync/snapshot?types=config");
  assert.equal(relayUrl(remote, "POST", "/api/v1/pairing/claim"), null);
  assert.equal(relayUrl(null, "GET", "/api/v1/health"), null);
  assert.equal(parseRemote('{"url":"http://x.org","household":"dupont"}'), null);
  assert.equal(parseRemote("pas du json"), null);
  assert.deepEqual(parseRemote(JSON.stringify(remote)), remote);
});

test("ce qu'on garde de la réponse de la centrale", () => {
  assert.deepEqual(remoteToKeep({ supported: true, configured: true, url: "https://r.example.org", household: "dupont" }), { url: "https://r.example.org", household: "dupont" });
  assert.equal(remoteToKeep({ supported: true, configured: false }), "");
  assert.equal(remoteToKeep({ supported: false, configured: false }), null);
  assert.equal(remoteToKeep(null), null);
});

test("textes d'état", () => {
  assert.match(remoteStateText(null), /mettre à jour/);
  assert.match(remoteStateText({ supported: false }), /ne gère pas/);
  assert.match(remoteStateText({ supported: true, configured: false }), /Pas de relais/);
  assert.match(remoteStateText({ supported: true, configured: true, connected: true, last_ok_seconds: 12, served: 3 }), /12 s.*3 requête/);
  assert.match(remoteStateText({ supported: true, configured: true, connected: false }), /en cours/);
  assert.match(remoteStateText({ supported: true, configured: true, connected: false, error: "relay_http_401" }), /injoignable \(relay_http_401\)/);
  assert.match(relayStatusMessage(503), /hors ligne/);
  assert.equal(relayStatusMessage(200), "");
});
