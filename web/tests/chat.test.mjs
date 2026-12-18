import test from "node:test";
import assert from "node:assert/strict";
import { conversations, dmOf, canChat, emptyState, apply, purge, thread, unread, readers, queuePost, queueDelete, queueRead, exchange, textOk, KEEP_S, totalUnread } from "../chat.js";

const config = { members: [{ id: "m1", name: "Léo" }, { id: "m2", name: "Zoé" }], adults: [{ id: "p1", name: "Papa" }, { id: "p2", name: "Maman" }] };
const papa = { member: "p1", kind: 2, ok: true, admin: false };
const leo = { member: "m1", kind: 1, ok: true, admin: false };

test("conversations : foyer, adultes pour les adultes, une privée par personne", () => {
  assert.deepEqual(conversations(config, papa).map((c) => c.id), ["foyer", "adultes", "dm.p1.p2", "dm.m1.p1", "dm.m2.p1"]);
  assert.deepEqual(conversations(config, leo).map((c) => c.id), ["foyer", "dm.m1.p1", "dm.m1.p2", "dm.m1.m2"]);
  assert.deepEqual(conversations(config, { member: "m1", kind: 1, ok: false }), []);  // pas encore validé
  assert.ok(canChat({ member: "x", admin: true }) && !canChat({ admin: true }) && !canChat(null));
  assert.equal(dmOf("m2", "m1"), "dm.m1.m2");
});

test("textOk : ni vide ni plus de 1000 caractères", () => {
  assert.ok(textOk(" coucou ") && !textOk("   ") && textOk("é".repeat(1000)) && !textOk("é".repeat(1001)));
});

test("apply, non-lus, accusés de lecture et suppressions", () => {
  const s = emptyState();
  apply(s, { items: [
    { s: 1, t: "m", id: "a", c: "foyer", a: "m1", at: 100, x: "Salut" },
    { s: 2, t: "m", id: "b", c: "foyer", a: "p2", at: 101, x: "Coucou" },
    { s: 3, t: "r", c: "foyer", a: "p2", u: "a" },
  ], next: 3, more: false });
  assert.equal(s.since, 3);
  assert.deepEqual(thread(s, "foyer").map((m) => m.id), ["a", "b"]);
  assert.equal(unread(s, "foyer", "p1"), 2);
  assert.equal(unread(s, "foyer", "m1"), 1);  // ses propres messages ne comptent pas
  assert.deepEqual(readers(s, s.messages.a, config, "p1"), ["Maman"]);
  queueRead(s, "foyer", "p1", "b");
  assert.equal(unread(s, "foyer", "p1"), 0);
  assert.equal(totalUnread(s, conversations(config, papa), "p1"), 0);
  apply(s, { items: [{ s: 4, t: "d", id: "a", c: "foyer", a: "m1", at: 102 }], next: 4 });
  assert.deepEqual(thread(s, "foyer").map((m) => m.id), ["b"]);
  apply(s, { items: [{ s: 1, t: "m", id: "a", c: "foyer", a: "m1", at: 100, x: "Salut" }], next: 1 });  // rejoué : reste supprimé
  assert.ok(!s.messages.a && s.since === 4);
});

test("file d'envoi : en attente dans le fil, annulée si supprimée avant l'envoi", () => {
  const s = emptyState();
  const m = queuePost(s, "foyer", "p1", "  À table !  ", 200);
  assert.equal(m.text, "À table !");
  assert.ok(thread(s, "foyer")[0].pending);
  queueDelete(s, m.id);
  assert.equal(s.outbox.length, 0);
  assert.deepEqual(thread(s, "foyer"), []);
});

test("purge : 30 jours", () => {
  const s = emptyState();
  apply(s, { items: [{ s: 1, t: "m", id: "old", c: "foyer", a: "m1", at: 1000, x: "x" }, { s: 2, t: "m", id: "new", c: "foyer", a: "m1", at: 1000 + KEEP_S, x: "y" }] });
  purge(s, 1001 + KEEP_S);
  assert.deepEqual(Object.keys(s.messages), ["new"]);
});

test("exchange : envoie la file puis lit les pages ; garde la file sans réseau", async () => {
  const s = emptyState();
  queuePost(s, "foyer", "p1", "Bonjour", 300);
  const calls = [];
  const pages = [{ items: [{ s: 1, t: "m", id: s.outbox[0].id, c: "foyer", a: "p1", at: 300, x: "Bonjour" }], next: 1, more: true }, { items: [], next: 1, more: false }];
  const ok = async (path, body) => { calls.push([path, body]); return path.startsWith("/api/v1/messages?") ? pages.shift() : { ok: true }; };
  assert.deepEqual(await exchange(s, ok, 400), []);
  assert.equal(calls[0][0], "/api/v1/messages");
  assert.equal(calls.length, 3);
  assert.equal(s.outbox.length, 0);
  assert.equal(thread(s, "foyer").length, 1);
  assert.ok(!thread(s, "foyer")[0].pending);

  queuePost(s, "foyer", "p1", "Encore", 500);
  await assert.rejects(exchange(s, async () => { throw new Error("Centrale injoignable"); }, 500));
  assert.equal(s.outbox.length, 1);  // repartira plus tard
  const refused = await exchange(s, async (path) => {
    if (path === "/api/v1/messages") throw Object.assign(new Error("refus"), { status: 403 });
    return { items: [], next: 1, more: false };
  }, 500);
  assert.equal(refused.length, 1);
  assert.equal(s.outbox.length, 0);
});
