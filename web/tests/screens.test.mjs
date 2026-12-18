import test from "node:test";
import assert from "node:assert/strict";
import { screenSettings, withScreen, screenKey, hasDashboard, canFlip, delayLabel, windowProblem } from "../screens.js";

test("sans réglage : 30 s et extinction de 21 h à 6 h 30", () => {
  assert.deepEqual(screenSettings({}, "primary"), { delay: 30, off: [{ from: "21:00", to: "06:30" }] });
});

test("réglages propres à chaque centrale, liste vide : jamais éteint", () => {
  const config = withScreen({ version: 1 }, "Centrale 1a2b", { delay: 60, off: [] });
  assert.deepEqual(screenSettings(config, "Centrale 1a2b"), { delay: 60, off: [] });
  assert.equal(screenSettings(config, "primary").off.length, 1);
  const both = withScreen(config, "primary", { delay: 5000, off: [{ from: "09:00", to: "11:00" }] });
  assert.equal(screenSettings(both, "primary").delay, 600);
  assert.equal(screenSettings(both, "Centrale 1a2b").delay, 60);
  assert.equal(config.screens.primary, undefined);
});

test("clés, cartes et libellés", () => {
  assert.equal(screenKey(null), "primary");
  assert.equal(screenKey({ name: "Centrale 1a2b" }), "Centrale 1a2b");
  assert.ok(hasDashboard("lilygo-t-hmi") && hasDashboard("onx3248g035") && hasDashboard("lilygo-t5") && !hasDashboard("waveshare-c6"));
  assert.deepEqual([10, 30, 60, 120].map(delayLabel), ["10 s", "30 s", "1 min", "2 min"]);
  assert.equal(windowProblem({ from: "21:00", to: "06:30" }), "");
  assert.ok(windowProblem({ from: "", to: "06:30" }) && windowProblem({ from: "08:00", to: "08:00" }));
});

test("écran retourné : seulement s'il est demandé, et seulement pour les cartes qui savent le faire", () => {
  assert.equal("flip" in screenSettings({}, "primary"), false);
  const config = withScreen({ version: 1 }, "primary", { delay: 30, off: [], flip: true });
  assert.equal(screenSettings(config, "primary").flip, true);
  assert.equal(screenSettings(withScreen(config, "primary", { delay: 30, off: [], flip: "oui" }), "primary").flip, undefined);
  assert.ok(canFlip("onx3248g035") && canFlip("lilygo-t5") && !canFlip("lilygo-t-hmi") && !canFlip("waveshare-c6"));
});
