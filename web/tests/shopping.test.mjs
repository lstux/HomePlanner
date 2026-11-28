import test from "node:test";
import assert from "node:assert/strict";
import { sortItems, applyOrder, nextOrder } from "../shopping.js";
import { upsert, alive } from "../lists.js";
import { barBackground, darken, FAMILY_COLOR } from "../events.js";

test("courses : l'ordre choisi est respecté, les cochés à la fin", () => {
  const list = {};
  upsert(list, "a", { name: "Pain", done: false, order: 2 });
  upsert(list, "b", { name: "Lait", done: true, order: 0 });
  upsert(list, "c", { name: "Œufs", done: false, order: 1 });
  upsert(list, "d", { name: "Ail", done: false });
  assert.deepEqual(sortItems(alive(list)).map((i) => i.id), ["c", "a", "d", "b"]);
  assert.equal(nextOrder(alive(list)), 3);
  applyOrder(list, ["a", "c", "d", "b"].map((id) => ({ id })));
  assert.deepEqual(sortItems(alive(list)).map((i) => i.id), ["a", "c", "d", "b"]);
});

test("agenda : les traits sont plus soutenus que les fonds", () => {
  assert.equal(darken("#ffffff", 0.5), "#808080");
  const people = [{ id: "x", color: "#ffd3a8" }, { id: "y", color: "#b9e0ff" }];
  assert.notEqual(barBackground({}, people), FAMILY_COLOR);
  assert.equal(barBackground({ who: ["x"] }, people), darken("#ffd3a8"));
  assert.match(barBackground({ who: ["x", "y"] }, people), /^linear-gradient/);
});

import { layout, merged } from "../shopping.js";
test("courses : groupes, articles orphelins et vue « Tout »", () => {
  const list = {};
  upsert(list, "g1", { name: "Lasagnes", group: 1, order: 1 });
  upsert(list, "g2", { name: "Crémerie", group: 1, order: 3 });
  upsert(list, "a", { name: "Crème", done: false, order: 4, in: "g1" });
  upsert(list, "b", { name: "Crème", done: true, order: 5, in: "g2" });
  upsert(list, "c", { name: "Sel", done: false, order: 0 });
  upsert(list, "d", { name: "Orphelin", done: false, order: 6, in: "disparu" });
  const { loose, groups } = layout(alive(list));
  assert.deepEqual(loose.map((i) => i.id), ["c", "d"]);
  assert.deepEqual(groups.map((g) => g.group.id), ["g1", "g2"]);
  const rows = merged(alive(list));
  assert.equal(rows.find((r) => r.name === "Crème").ids.length, 2);
  assert.equal(rows.find((r) => r.name === "Crème").done, false);
  assert.deepEqual(rows.find((r) => r.name === "Crème").labels, ["Lasagnes", "Crémerie"]);
  applyOrder(list, [{ id: "g1" }, { id: "c", in: "g1" }, { id: "a", in: "g1" }]);
  assert.equal(list.c.in, "g1");
  assert.equal(list.g1.in, undefined);
});
