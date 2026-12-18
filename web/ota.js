// Mise à jour des centrales depuis l'app : le firmware vient du site (page de flash), l'envoi se fait en Wi-Fi.

// Dossier du firmware sur le site, selon la carte annoncée par la centrale.
const BOARD_DIRS = { "waveshare-c6": "c6", "lilygo-t-hmi": "thmi", "onx3248g035": "onx3248", "lilygo-t5": "t5", "c3-oled": "c3" };
export const boardDir = (board) => BOARD_DIRS[board] || "";

// « 0.13.0-prototype » → [0, 13, 0] ; null si le texte n'est pas une version.
export function parseVersion(text) {
  const m = /^(\d+)\.(\d+)\.(\d+)/.exec(String(text || ""));
  return m ? [Number(m[1]), Number(m[2]), Number(m[3])] : null;
}
// Le firmware du site est-il plus récent que celui de la centrale ? Faux si l'une des versions est illisible.
export function newerVersion(candidate, current) {
  const a = parseVersion(candidate), b = parseVersion(current);
  if (!a || !b) return false;
  for (let i = 0; i < 3; i++) if (a[i] !== b[i]) return a[i] > b[i];
  return false;
}
export const versionLabel = (text) => { const v = parseVersion(text); return v ? v.join(".") : String(text || ""); };

// Dernier firmware publié pour cette carte : { version, url }, ou null (pas de site de flash, carte inconnue).
export async function latestFirmware(board, base = globalThis.document?.baseURI) {
  const dir = boardDir(board);
  if (!dir) return null;
  try {
    const response = await fetch(new URL(`flash/${dir}/manifest.json`, base), { cache: "no-store" });
    if (!response.ok) return null;
    const manifest = await response.json();
    return parseVersion(manifest.version) ? { version: manifest.version, url: new URL(`flash/${dir}/firmware.bin`, base).href } : null;
  } catch { return null; }
}

// Chrome : autorise l'appel HTTP vers le réseau local depuis une page HTTPS (après accord de l'utilisateur).
export function lanOptions(url, protocol = globalThis.location?.protocol) {
  const local = ["localhost", "127.0.0.1"].includes(url.hostname);
  return protocol === "https:" && url.protocol === "http:" && !local ? { targetAddressSpace: "local" } : {};
}

// Demande à la centrale de télécharger elle-même le firmware du site (version 0.17 ou plus).
// Rend false si elle ne sait pas le faire (ancien firmware) : on lui envoie alors le fichier.
export async function startSelfUpdate(base, key, fetcher = fetch) {
  const url = new URL("/api/v1/update", base);
  let response;
  try {
    response = await fetcher(url, { ...lanOptions(url), method: "POST", headers: { "X-HomePlanner-Key": key }, signal: AbortSignal.timeout(8000) });
  } catch { throw new Error("La centrale ne répond pas."); }
  if (response.status === 404 || response.status === 405) return false;
  if (response.status === 401) throw new Error("Refusé : seul un admin peut mettre à jour une centrale.");
  if (response.status === 503) throw new Error("La centrale n'a pas accès à Internet.");
  if (!response.ok) throw new Error("La centrale a refusé la mise à jour (" + response.status + ").");
  return true;
}

// Réglage de la maison : installation automatique des mises à jour la nuit (config.updates.auto).
export const autoUpdates = (config) => config?.updates?.auto === true;
export const withAutoUpdates = (config, on) => ({ ...config, updates: { ...config?.updates, auto: !!on } });

// Envoie le firmware à la centrale (base : « http://adresse »). Lève une erreur claire si elle refuse.
export async function sendFirmware(base, key, blob) {
  const url = new URL("/api/v1/ota", base);
  const form = new FormData();
  form.append("firmware", blob, "firmware.bin");
  let response;
  try {
    response = await fetch(url, { ...lanOptions(url), method: "POST", headers: { "X-HomePlanner-Key": key }, body: form, signal: AbortSignal.timeout(180000) });
  } catch { throw new Error("Envoi interrompu : la centrale a pu redémarrer, vérifie sa version dans quelques secondes."); }
  if (response.status === 401) throw new Error("Refusé : seul un admin peut mettre à jour une centrale.");
  if (!response.ok) throw new Error("La centrale a refusé ce firmware (" + response.status + ").");
}

// Attend que la centrale revienne avec la version attendue (elle redémarre : ~20 à 40 s).
export async function waitForVersion(base, version, { timeoutMs = 120000, pause = 3000, fetcher = fetch, sleep = (ms) => new Promise((r) => setTimeout(r, ms)) } = {}) {
  const url = new URL("/api/v1/health", base);
  const until = Date.now() + timeoutMs;
  await sleep(pause);
  while (Date.now() < until) {
    try {
      const response = await fetcher(url, { ...lanOptions(url), signal: AbortSignal.timeout(4000) });
      const health = response.ok ? await response.json() : null;
      if (health?.firmware === version) return true;
    } catch { /* elle redémarre */ }
    await sleep(pause);
  }
  return false;
}
