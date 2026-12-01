// Thème de l'interface : mascottes et couleurs principales, au choix sur chaque appareil.
// Le choix reste sur l'appareil (il n'est ni synchronisé ni dans la sauvegarde). Les couleurs sont dans styles.css.
import { write } from "./store.js";

const KEY = "home.theme.v1";
export const DEFAULT_THEME = "kids";
export const THEMES = {
  kids: { label: "Kids", hint: "Les Tatras, le renard et la hase enfants", bar: "#243b35" },
  friends: { label: "Friends", hint: "Le renard et la hase, plus grands", bar: "#1c2a5c" },
  "sk-fr": { label: "Roadtrip", hint: "Gab, Andrea et les enfants en voiture", bar: "#4a2630" },
};
export const MOODS = ["content", "bravo", "think", "comfort"];
export const WHO = ["fox", "rabbit"];

let current = DEFAULT_THEME;

export function loadTheme() {
  try {
    const id = JSON.parse(localStorage.getItem(KEY));
    return THEMES[id] ? id : DEFAULT_THEME;
  } catch { return DEFAULT_THEME; }
}
export const currentTheme = () => current;
export const mascotUrl = (name, theme = current) => `./mascots/${theme}/${name}.webp`;
// Tous les fichiers d'image des thèmes (pour le cache hors-ligne).
export const allMascotFiles = () => Object.keys(THEMES).flatMap((t) => [...WHO.flatMap((who) => MOODS.map((m) => `${who}-${m}`)), "duo-walk"].map((n) => mascotUrl(n, t)));

// Applique le thème : attribut sur la page, barre du navigateur et images fixes du HTML.
export function applyTheme(id, { save = false } = {}) {
  current = THEMES[id] ? id : DEFAULT_THEME;
  document.documentElement.dataset.theme = current;
  document.querySelector('meta[name="theme-color"]')?.setAttribute("content", THEMES[current].bar);
  for (const img of document.querySelectorAll("img[data-mascot]")) img.src = mascotUrl(img.dataset.mascot);
  if (save) write(KEY, current);
  return current;
}

// Affiche une image de mascotte ; si cette pose n'existe pas encore (hors-ligne ou pas dessinée), reprend `fallback`.
export function setMascot(img, url, fallback) {
  if (img.dataset.want === url) return;
  img.dataset.want = url;
  img.onerror = () => { img.onerror = null; if (fallback && img.getAttribute("src") !== fallback) img.src = fallback; };
  img.src = url;
}
