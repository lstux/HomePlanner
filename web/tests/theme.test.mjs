import test from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const memory = new Map();
globalThis.localStorage = { getItem: (k) => (memory.has(k) ? memory.get(k) : null), setItem: (k, v) => memory.set(k, String(v)), removeItem: (k) => memory.delete(k) };
const { THEMES, PALETTES, DEFAULT_PALETTE, loadPalette } = await import("../theme.js");

test("les couleurs se choisissent sans les mascottes : une palette par défaut, six au choix", () => {
  assert.equal(DEFAULT_PALETTE, "vert");
  assert.deepEqual(Object.keys(PALETTES), ["vert", "bleu", "bordeaux", "violet", "turquoise", "rose"]);
  for (const t of Object.values(THEMES)) assert.equal(t.bar, undefined);
});

test("un appareil déjà réglé garde ses couleurs d'avant, un choix de couleurs prime", () => {
  memory.clear();
  assert.equal(loadPalette(), "vert");
  memory.set("home.theme.v1", JSON.stringify("friends"));
  assert.equal(loadPalette(), "bleu");
  memory.set("home.theme.v1", JSON.stringify("roadtrip"));
  assert.equal(loadPalette(), "bordeaux");
  memory.set("home.palette.v1", JSON.stringify("rose"));
  assert.equal(loadPalette(), "rose");  // indépendant des mascottes
  memory.set("home.palette.v1", JSON.stringify("inconnue"));
  assert.equal(loadPalette(), "bordeaux");
});

test("chaque palette a ses variables CSS et sa couleur de barre", () => {
  const css = readFileSync(new URL("../styles.css", import.meta.url), "utf8");
  for (const [id, p] of Object.entries(PALETTES)) {
    const rule = css.split("\n").find((l) => l.includes(`data-palette=${id}]`));
    assert.ok(rule, id);
    assert.ok(rule.includes(`--ink: ${p.bar};`), `${id} : barre = --ink`);
    assert.ok(rule.includes(`--primary: ${p.dot};`), `${id} : pastille = --primary`);
  }
  assert.ok(!css.includes("data-theme="));
});
