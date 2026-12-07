import test from "node:test";
import assert from "node:assert/strict";
import { sortTodos, nextOrder, openCount, cleanNote, hasRoom, listSize, MAX_NOTE, MAX_BYTES } from "../todo.js";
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
