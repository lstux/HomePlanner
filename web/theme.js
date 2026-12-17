// Apparence de l'interface : mascottes et couleurs principales, deux choix indépendants sur chaque appareil.
// Les choix restent sur l'appareil (ni synchronisés ni dans la sauvegarde). Les couleurs sont dans styles.css.
import { write } from "./store.js";

const KEY = "home.theme.v1", PALETTE_KEY = "home.palette.v1";
export const DEFAULT_THEME = "kids";
export const THEMES = {
  kids: { label: "Kids", hint: "Le renard et la hase, version enfants" },
  friends: { label: "Friends", hint: "Le renard et la hase, plus grands" },
  roadtrip: { label: "Roadtrip", hint: "Le renard et la hase adultes, en voiture" },
};
// Couleurs : `bar` est la couleur de la barre du navigateur (--ink de la palette, voir styles.css).
export const DEFAULT_PALETTE = "vert";
export const PALETTES = {
  vert: { label: "Vert", bar: "#243b35", dot: "#315d4a" },
  bleu: { label: "Bleu", bar: "#1c2a5c", dot: "#2d4aa8" },
  bordeaux: { label: "Bordeaux", bar: "#4a2630", dot: "#a23b3b" },
  violet: { label: "Violet", bar: "#2c213b", dot: "#4b346a" },
  turquoise: { label: "Turquoise", bar: "#21393b", dot: "#34656a" },
  rose: { label: "Rose", bar: "#3b212c", dot: "#6a344b" },
};
// Avant le choix séparé des couleurs, chaque série avait les siennes : on les garde pour les appareils déjà réglés.
const LEGACY_PALETTE = { kids: "vert", friends: "bleu", roadtrip: "bordeaux" };
export const MOODS = ["content", "bravo", "think", "comfort"];
export const WHO = ["fox", "rabbit"];

let current = DEFAULT_THEME, currentPal = DEFAULT_PALETTE;

export function loadTheme() {
  try {
    const id = JSON.parse(localStorage.getItem(KEY));
    return THEMES[id] ? id : DEFAULT_THEME;
  } catch { return DEFAULT_THEME; }
}
export function loadPalette() {
  try {
    const id = JSON.parse(localStorage.getItem(PALETTE_KEY));
    if (PALETTES[id]) return id;
  } catch { /* pas encore choisie */ }
  return LEGACY_PALETTE[loadTheme()] || DEFAULT_PALETTE;
}
export const currentTheme = () => current;
export const currentPalette = () => currentPal;
export const mascotUrl = (name, theme = current) => `./mascots/${theme}/${name}.webp`;
// Tous les fichiers d'image des thèmes (pour le cache hors-ligne).
export const allMascotFiles = () => Object.keys(THEMES).flatMap((t) => [...WHO.flatMap((who) => MOODS.map((m) => `${who}-${m}`)), "duo-walk"].map((n) => mascotUrl(n, t)));

// Applique les mascottes : attribut sur la page et images fixes du HTML. Les couleurs ne changent pas.
export function applyTheme(id, { save = false } = {}) {
  current = THEMES[id] ? id : DEFAULT_THEME;
  document.documentElement.dataset.theme = current;
  for (const img of document.querySelectorAll("img[data-mascot]")) img.src = mascotUrl(img.dataset.mascot);
  if (save) write(KEY, current);
  return current;
}
// Applique les couleurs : attribut sur la page et barre du navigateur. Les mascottes ne changent pas.
export function applyPalette(id, { save = false } = {}) {
  currentPal = PALETTES[id] ? id : DEFAULT_PALETTE;
  document.documentElement.dataset.palette = currentPal;
  document.querySelector('meta[name="theme-color"]')?.setAttribute("content", PALETTES[currentPal].bar);
  if (save) write(PALETTE_KEY, currentPal);
  return currentPal;
}

// Affiche une image de mascotte ; si cette pose n'existe pas encore (hors-ligne ou pas dessinée), reprend `fallback`.
export function setMascot(img, url, fallback) {
  if (img.dataset.want === url) return;
  img.dataset.want = url;
  img.onerror = () => { img.onerror = null; if (fallback && img.getAttribute("src") !== fallback) img.src = fallback; };
  img.src = url;
}
