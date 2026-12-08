import test from "node:test";
import assert from "node:assert/strict";
import { sortTodos, nextOrder, openCount, cleanNote, hasRoom, listSize, planMove, MAX_NOTE, MAX_BYTES } from "../todo.js";
import { LISTS, upsert, remove, mergeItems, alive } from "../lists.js";

test("la liste « todo » est une collection partagée", () => assert.ok(LISTS.includes("todo")));

test("à faire d'abord dans l'ordre d'ajout, terminées à la fin", () => {
  const items = [
    { id: "a", name: "Appeler le plombier", done: true, order: 0 },
    { id: "b", name: "Rendez-vous dentiste", done: false, order: 2 },
    { id: "c", name: "Acheter un cadeau", done: false, order: 1 },
  ];
  assert.deepEqual(sortTodos(items).map((i) => i.id), ["c", "b", "a"]);
  assert.equal(nextOrder(items), 3);
  assert.equal(nextOrder([]), 0);
});

test("notes : nettoyées et limitées", () => {
  assert.equal(cleanNote("  a\r\nb  "), "a\nb");
  assert.equal(cleanNote(undefined), "");
  assert.equal(cleanNote("x".repeat(MAX_NOTE + 50)).length, MAX_NOTE);
});

test("cocher, noter, retirer et fusionner entre appareils", () => {
  const phone = {};
  upsert(phone, "t1", { name: "Passer à la poste", done: false, order: 0 }, 100);
  const tablet = structuredClone(phone);
  upsert(phone, "t1", { note: "Colis pour Mamie, ouvert jusqu'à 18 h" }, 200);
  upsert(tablet, "t1", { done: true }, 300);
  const merged = mergeItems(phone, tablet);
  assert.equal(merged.t1.done, true);  // la dernière modification gagne, élément par élément
  remove(merged, "t1", 400);
  assert.deepEqual(alive(merged), []);
  assert.equal(openCount({ a: { name: "x", done: false, t: 1 }, b: { name: "y", done: true, t: 1 }, c: { x: 1, t: 2 } }), 1);
});

test("la liste s'arrête avant la taille maximale d'une entité de la centrale", () => {
  const list = {};
  let n = 0;
  while (hasRoom(list)) upsert(list, "id" + n, { name: "Tâche " + n, done: false, note: "n".repeat(100), order: n++ }, n);
  assert.ok(listSize(list) >= MAX_BYTES && listSize(list) < 12288);
});

test("déplacer une tâche : un seul ordre écrit, entre ses deux voisines", () => {
  const items = [
    { id: "a", name: "A", done: false, order: 0 },
    { id: "b", name: "B", done: false, order: 1 },
    { id: "c", name: "C", done: false, order: 2 },
    { id: "d", name: "D", done: true, order: 3 },
  ];
  assert.deepEqual(planMove(items, "c", 1), [{ id: "c", order: 0.5 }]);   // entre A et B
  assert.deepEqual(planMove(items, "c", 0), [{ id: "c", order: -1 }]);    // tout en haut
  assert.deepEqual(planMove(items, "a", 2), [{ id: "a", order: 3 }]);     // tout en bas des tâches ouvertes
  assert.deepEqual(planMove(items, "b", 1), []);                          // même place
  assert.deepEqual(planMove(items, "d", 0), []);                          // une tâche faite ne se déplace pas
  assert.deepEqual(planMove(items, "zz", 0), []);
  assert.deepEqual(planMove(items, "b", 99), [{ id: "b", order: 3 }]);    // trop loin : en bas
});

test("déplacer : renumérote si les voisines n'ont pas d'ordre ou sont trop proches", () => {
  const close = [
    { id: "a", name: "A", done: false, order: 1 },
    { id: "b", name: "B", done: false, order: 1 + 1e-9 },
    { id: "c", name: "C", done: false, order: 5 },
  ];
  const plan = planMove(close, "c", 1);
  const result = close.map((i) => ({ ...i, order: plan.find((c) => c.id === i.id)?.order ?? i.order }));
  assert.deepEqual(sortTodos(result).map((i) => i.id), ["a", "c", "b"]);
  const old = [{ id: "a", name: "A", done: false }, { id: "b", name: "B", done: false }, { id: "c", name: "C", done: false }];
  const plan2 = planMove(old, "c", 0);
  const after = old.map((i) => ({ ...i, order: plan2.find((c) => c.id === i.id)?.order ?? i.order }));
  assert.deepEqual(sortTodos(after).map((i) => i.id), ["c", "a", "b"]);
});

test("déplacer deux fois de suite au même endroit ne se bloque jamais", () => {
  let items = [{ id: "a", name: "A", done: false, order: 0 }, { id: "b", name: "B", done: false, order: 1 }, { id: "c", name: "C", done: false, order: 2 }];
  for (let k = 0; k < 60; k++) {  // c et b s'échangent entre a et la suite : l'ordre se resserre
    const move = k % 2 ? "b" : "c";
    const plan = planMove(items, move, 1);
    items = items.map((i) => ({ ...i, order: plan.find((c) => c.id === i.id)?.order ?? i.order }));
    assert.equal(sortTodos(items)[1].id, move);
  }
});
