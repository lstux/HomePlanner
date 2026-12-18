import test from "node:test";
import assert from "node:assert/strict";
import { parseVersion, newerVersion, versionLabel, boardDir, lanOptions, waitForVersion } from "../ota.js";

test("versions : lecture et comparaison", () => {
  assert.deepEqual(parseVersion("0.13.0-prototype"), [0, 13, 0]);
  assert.equal(parseVersion("dev"), null);
  assert.equal(newerVersion("0.13.1-prototype", "0.13.0-prototype"), true);
  assert.equal(newerVersion("0.13.0-prototype", "0.13.0-prototype"), false);
  assert.equal(newerVersion("0.9.0", "0.13.0"), false);  // 9 < 13 : comparaison numérique, pas alphabétique
  assert.equal(newerVersion("1.0.0", "0.99.99"), true);
  assert.equal(newerVersion("dev", "0.13.0"), false);
  assert.equal(newerVersion("0.13.0", ""), false);
  assert.equal(versionLabel("0.13.0-prototype"), "0.13.0");
});

test("cartes et réseau local", () => {
  assert.equal(boardDir("waveshare-c6"), "c6");
  assert.equal(boardDir("lilygo-t-hmi"), "thmi");
  assert.equal(boardDir("onx3248g035"), "onx3248");
  assert.equal(boardDir("lilygo-t5"), "t5");
  assert.equal(boardDir("c3-oled"), "c3");
  assert.equal(boardDir("autre"), "");
  assert.deepEqual(lanOptions(new URL("http://192.168.1.4/x"), "https:"), { targetAddressSpace: "local" });
  assert.deepEqual(lanOptions(new URL("http://localhost:8080/x"), "https:"), {});
  assert.deepEqual(lanOptions(new URL("http://192.168.1.4/x"), "http:"), {});
});

test("attente du redémarrage : revient avec la bonne version", async () => {
  let calls = 0;
  const fetcher = async () => {
    calls++;
    if (calls < 3) throw new Error("hors ligne");
    return { ok: true, json: async () => ({ firmware: calls < 4 ? "0.13.0-prototype" : "0.13.1-prototype" }) };
  };
  const sleep = async () => {};
  assert.equal(await waitForVersion("http://c.local", "0.13.1-prototype", { fetcher, sleep }), true);
  assert.equal(calls, 4);
  assert.equal(await waitForVersion("http://c.local", "9.9.9", { timeoutMs: 20, pause: 5, fetcher: async () => ({ ok: true, json: async () => ({ firmware: "0.1.0" }) }) }), false);
});

test("mise à jour par la centrale elle-même", async () => {
  const { startSelfUpdate, autoUpdates, withAutoUpdates } = await import("../ota.js");
  const answer = (status) => async () => ({ status, ok: status >= 200 && status < 300 });
  assert.equal(await startSelfUpdate("http://192.168.1.4", "k", answer(202)), true);
  assert.equal(await startSelfUpdate("http://192.168.1.4", "k", answer(404)), false);  // firmware d'avant 0.17
  await assert.rejects(startSelfUpdate("http://192.168.1.4", "k", answer(401)), /admin/);
  await assert.rejects(startSelfUpdate("http://192.168.1.4", "k", answer(503)), /Internet/);
  await assert.rejects(startSelfUpdate("http://192.168.1.4", "k", async () => { throw new Error("x"); }), /ne répond pas/);
  assert.equal(autoUpdates({}), false);
  const config = { name: "x", updates: { other: 1 } };
  const on = withAutoUpdates(config, true);
  assert.equal(autoUpdates(on), true);
  assert.equal(on.updates.other, 1);
  assert.equal(config.updates.auto, undefined);  // l'original n'est pas modifié
  assert.equal(autoUpdates(withAutoUpdates(on, false)), false);
});
