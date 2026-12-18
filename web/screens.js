// Réglages de l'écran d'une centrale tactile : délai, plages d'extinction et retournement (config.screens[clé]).
// Mêmes valeurs par défaut et mêmes limites que la centrale (platform/central/src/dash.cpp).
export const DELAYS = [10, 30, 60, 120];
export const MAX_WINDOWS = 6;
export const DEFAULT_DELAY = 30;
export const defaultWindow = () => ({ from: "21:00", to: "06:30" });

export const hasDashboard = (board) => board === "lilygo-t-hmi" || board === "onx3248g035" || board === "lilygo-t5";
// Cartes dont l'écran peut être retourné (rotation 180°) : l'orientation est réglée à l'exécution.
export const canFlip = (board) => board === "onx3248g035" || board === "lilygo-t5";
// La principale a la clé « primary » ; un satellite, son nom dans la liste des appareils.
export const screenKey = (device) => (device ? device.name : "primary");

export function screenSettings(config, key) {
  const mine = config?.screens?.[key];
  const delay = Number.isFinite(mine?.delay) ? Math.min(600, Math.max(10, Math.round(mine.delay))) : DEFAULT_DELAY;
  const off = Array.isArray(mine?.off) ? mine.off.slice(0, MAX_WINDOWS).map((w) => ({ from: String(w?.from || ""), to: String(w?.to || "") })) : [defaultWindow()];
  const settings = { delay, off };
  if (mine?.flip === true) settings.flip = true;  // absent : écran à l'endroit
  return settings;
}

export const delayLabel = (seconds) => (seconds < 60 || seconds % 60 ? `${seconds} s` : `${seconds / 60} min`);

// Ce qui ne va pas dans une plage ; vide si elle est bonne.
export function windowProblem({ from, to }) {
  if (!from || !to) return "Indique le début et la fin.";
  return from === to ? "Début et fin identiques : plage ignorée." : "";
}

// Nouveaux réglages (la configuration d'origine n'est pas modifiée).
export const withScreen = (config, key, settings) => ({ ...config, screens: { ...config.screens, [key]: settings } });
