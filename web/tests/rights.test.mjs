import test from "node:test";
import assert from "node:assert/strict";
import { isAdultMe, canAct, choices, needsIdentity, roleText, deviceTitle, sortDevices, isStale, centralDetail } from "../rights.js";
import { syncOnce } from "../sync.js";
import { pair } from "../pairing.js";

const config = { members: [{ id: "m1", name: "Léa" }], adults: [{ id: "a1", name: "Maman" }], routines: [] };

test("droits : admin ou adulte validé seulement ; sans centrale tout est permis", () => {
  assert.equal(isAdultMe({ admin: true }), true);
  assert.equal(isAdultMe({ kind: 2, ok: true }), true);
  assert.equal(isAdultMe({ kind: 2, ok: false }), false);   // adulte pas encore validé
  assert.equal(isAdultMe({ kind: 1, ok: true }), false);    // un enfant validé reste enfant
  assert.equal(isAdultMe(null), false);
  assert.equal(canAct(false, null), true);
  assert.equal(canAct(true, null), false);
  assert.equal(canAct(true, { kind: 2, ok: true }), true);
});

test("qui je suis : choix, identité manquante, libellés", () => {
  assert.deepEqual(choices(config).map((p) => [p.id, p.kind]), [["a1", 2], ["m1", 1]]);
  assert.equal(needsIdentity(config, { member: "" }), true);
  assert.equal(needsIdentity(config, { member: "parti" }), true);   // membre retiré du foyer
  assert.equal(needsIdentity(config, { member: "m1" }), false);
  assert.equal(needsIdentity(config, null), false);                  // pas de centrale : rien à choisir
  assert.equal(roleText({ peer: true, validated: true }), "Centrale");
  assert.equal(deviceTitle({ peer: true, name: "Salon" }, { members: [] }), "🖥️ Salon");
  assert.equal(roleText({ admin: true }), "Admin");
  assert.equal(roleText({ kind: 0 }), "Pas encore choisi");
  assert.equal(roleText({ kind: 2, validated: false }), "En attente de validation");
  assert.equal(roleText({ kind: 1, validated: true }), "Enfant");
  assert.equal(deviceTitle({ member: "m1", name: "Tel" }, config), "Léa · Tel");
  assert.equal(deviceTitle({ member: "", name: "Tel" }, config), "Tel");
  assert.deepEqual(sortDevices([{ id: 1, kind: 2, validated: true }, { id: 2, kind: 1, validated: false }]).map((d) => d.id), [2, 1]);
});

// Centrale simulée : un instantané et un « push » qui refuse les réglages aux non-adultes.
function fakeCentral(me) {
  const calls = [];
  const request = async (path, body) => {
    if (path.endsWith("/snapshot")) return { central_id: "c", me, pending: 2, entities: [] };
    calls.push(body.commands.map((c) => `${c.entity_type}/${c.entity_id}`));
    return { results: body.commands.map((c) => ({ op_id: c.op_id, status: me.ok || me.admin ? "applied" : (c.entity_type === "config" || ["contacts", "places", "bins"].includes(c.entity_id)) ? "forbidden" : "applied", entity_revision: 1 })) };
  };
  return { request, calls };
}
const app = (dirty) => ({
  config: structuredClone({ ...config, version: 1, routines: [{ id: "r", steps: [], days: [] }] }),
  progress: { date: "2026-11-29", done: {} },
  lists: { shopping: { x: { id: "x", name: "Lait", t: 5 } }, contacts: { y: { id: "y", name: "Mamie", t: 5 } }, places: {}, bins: {}, events0: {}, events1: {}, events2: {}, events3: {}, events4: {}, events5: {}, events6: {}, events7: {} },
  meta: { dirty }, canApplyConfig: () => true, save() {},
});

test("synchro : un enfant n'envoie ni réglages ni contacts, mais ses courses", async () => {
  const { request, calls } = fakeCentral({ member: "m1", kind: 1, ok: true, admin: false });
  const result = await syncOnce(app(true), request);
  const sent = calls.flat();
  assert.ok(sent.includes("list/shopping"));
  assert.ok(!sent.includes("config/family") && !sent.includes("list/contacts"));
  assert.equal(result.me.member, "m1");
  assert.equal(result.requests, 2);
});

test("synchro : un adulte validé envoie tout", async () => {
  const { request, calls } = fakeCentral({ member: "a1", kind: 2, ok: true, admin: false });
  await syncOnce(app(true), request);
  const sent = calls.flat();
  assert.ok(sent.includes("config/family") && sent.includes("list/contacts") && sent.includes("list/shopping"));
});

test("synchro : droits retirés entre deux synchros, la maison l'emporte sans boucle", async () => {
  const me = { member: "a1", kind: 2, ok: true, admin: false };
  const snapshot = { central_id: "c", me, pending: 0, entities: [] };
  const request = async (path, body) => path.endsWith("/snapshot") ? snapshot
    : { results: body.commands.map((c) => ({ op_id: c.op_id, status: c.entity_type === "config" ? "forbidden" : "applied", entity_revision: 1 })) };
  const mine = app(true);
  const result = await syncOnce(mine, request);
  assert.equal(mine.meta.dirty, false);
  assert.equal(result.pending, true);   // un nouveau cycle reprendra la version de la maison
});

test("appairage : demande d'administration par le bouton", async () => {
  const seen = [];
  const request = async (path, body) => {
    seen.push([path, body]);
    return path.endsWith("/request") ? { request_id: "r1" } : { token: "T", admin: true };
  };
  const result = await pair(request, { name: "Tel", admin: true, wait: async () => {} });
  assert.deepEqual(seen[0], ["/api/v1/pairing/request", { name: "Tel", admin: true }]);
  assert.deepEqual(result, { token: "T", admin: true });
  seen.length = 0;
  await pair(request, { name: "Tel", wait: async () => {} });
  assert.deepEqual(seen[0], ["/api/v1/pairing/request", { name: "Tel" }]);
});

test("centrales : détails lisibles et alerte après 24 h", () => {
  assert.equal(centralDetail({ board: "lilygo-t-hmi", firmware: "0.12.1-prototype", ip: "192.168.1.42" }), "lilygo-t-hmi · v0.12.1 · 192.168.1.42");
  assert.equal(centralDetail({ board: "waveshare-c6" }), "waveshare-c6");
  assert.equal(centralDetail({ firmware: "", ip: "" }), "");
  assert.equal(isStale({ peer: true, seen_s_ago: 86401 }), true);
  assert.equal(isStale({ peer: true, seen_s_ago: 86400 }), false);
  assert.equal(isStale({ peer: true, seen_s_ago: null }), false);
  assert.equal(isStale({ peer: false, seen_s_ago: 999999 }), false);
});
