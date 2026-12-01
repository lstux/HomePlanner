import test from "node:test";
import assert from "node:assert/strict";
import { existsSync, readFileSync } from "node:fs";
import { pickLine, STEP_POSES } from "../mascots.js";
import { greeting } from "../moments.js";
import { defaultConfig } from "../data.js";
import { THEMES } from "../theme.js";

const values = { name: "Léa", next: "se brosser les dents", step: "x" };

test("situation calme : la pose de l'étape remplace l'humeur, qui reste en repli", () => {
  const line = pickLine("ontime", values, 0, "dents");
  assert.equal(line.pose, "teeth");
  assert.match(line.image, new RegExp(`/mascots/kids/${line.who}-teeth\\.webp$`));
  assert.match(line.fallback, new RegExp(`/${line.who}-${line.mood}\\.webp$`));
});

test("en retard, à la fin ou sans pose connue : l'humeur seule", () => {
  for (const [situation, step] of [["late", "dents"], ["tight", "dents"], ["done", "dents"], ["ontime", "cartable"], ["welcome", undefined]]) {
    const line = pickLine(situation, values, 0, step);
    assert.equal(line.pose, undefined, `${situation}/${step}`);
    assert.equal(line.image, line.fallback);
  }
});

test("les étapes par défaut qui ont une pose existent bien dans les routines", () => {
  const ids = new Set(defaultConfig().routines.flatMap((r) => r.steps.map((s) => s.id)));
  for (const id of Object.keys(STEP_POSES)) assert.ok(ids.has(id), id);
});

test("la nuit : pose « dort »", () => {
  const night = greeting(defaultConfig(), new Date(2026, 10, 27, 23, 0));
  assert.equal(night.pose, "sleep");
  assert.equal(greeting(defaultConfig(), new Date(2026, 10, 27, 8, 0)).pose, undefined);
});

test("poses.json : chaque thème est listé et chaque image listée existe", () => {
  const poses = JSON.parse(readFileSync(new URL("../mascots/poses.json", import.meta.url)));
  assert.deepEqual(Object.keys(poses).sort(), Object.keys(THEMES).sort());
  for (const [theme, names] of Object.entries(poses))
    for (const name of names) assert.ok(existsSync(new URL(`../mascots/${theme}/${name}.webp`, import.meta.url)), `${theme}/${name}`);
});
