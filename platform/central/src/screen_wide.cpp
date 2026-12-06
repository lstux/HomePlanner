// Écrans en paysage (320x240) hors tableau de bord : démarrage, infos et appairage (mascotte à gauche, texte à droite ;
// boutons si l'écran est tactile). L'accueil et les onglets sont dans screen_dash.cpp.
#include "board_config.h"
#if LCD_W > LCD_H
#include "screen_common.h"
#include <string.h>

namespace {
constexpr int RIGHT = LCD_W / 2, HALF = LCD_W / 2;
constexpr int BUTTON_Y = 188, BUTTON_H = 46, BUTTON_W = 100, BUTTON_STEP = 105, BUTTON_X = 5;
void line(int y, const char* text, const HpFont& font, uint16_t fg) { drawText(y, text, font, fg, hpTheme().bg); }
void fit(int y, const char* text, uint16_t fg, const HpFont& largest = hp_font_large) { drawFitIn(0, LCD_W, y, text, fg, largest); }
void right(int y, const char* text, uint16_t fg, const HpFont& largest = hp_font_large) { drawFitIn(RIGHT, HALF, y, text, fg, largest); }
#if HP_HAS_TOUCH
void button(int index, const char* label) {
  const HpTheme& t = hpTheme();
  const int x = BUTTON_X + index * BUTTON_STEP;
  drawRound(x, BUTTON_Y, BUTTON_W, BUTTON_H, 14, t.button, t.bg);
  drawTextIn(x + 6, BUTTON_W - 12, BUTTON_Y + (BUTTON_H - hp_font_medium.height) / 2, label, hp_font_medium, t.text, t.button);
}
#endif
}  // namespace

void hpScreenMessage(const char* title, const char* detail) {
  const HpTheme& t = hpTheme();
  drawFill(t.bg);
  drawBadge(80, 120, 78, t.mascotDisc, img_fox_content);
  right(54, "HomePlanner", t.accent, hp_font_medium);
  right(104, title, t.text, hp_font_medium);
  if (detail) right(144, detail, t.muted, hp_font_small);
}

void hpScreenInfo(const HpStatus& s) {
  const HpTheme& t = hpTheme();
  drawFill(t.bg);
  line(2, "HomePlanner", hp_font_medium, t.accent);
  line(30, s.ap ? "Wi-Fi à configurer" : "Wi-Fi connecté", hp_font_small, s.ap ? t.warn : t.good);
  fit(49, s.wifi, t.text, hp_font_small);
  fit(68, s.ip, t.text, hp_font_medium);
  if (!s.ap) {
    char address[40];
    snprintf(address, sizeof(address), "%s.local", s.host);
    char version[48];
    if (s.update[0]) snprintf(version, sizeof(version), "%s > %s dispo", s.version, s.update);
    else snprintf(version, sizeof(version), "Version %s", s.version);
    drawTextIn(0, HALF, 93, address, hp_font_small, t.muted, t.bg);
    drawTextIn(RIGHT, HALF, 93, version, hp_font_small, s.update[0] ? t.warn : t.muted, t.bg);
  }
  if (s.satellite) {
    fit(114, s.primaryOk ? "Satellite : relié" : "Satellite : en attente", s.primaryOk ? t.good : t.warn, hp_font_small);
  } else {
    drawTextIn(0, HALF, 114, s.sd ? "Carte SD : OK" : "Carte SD : absente", hp_font_small, s.sd ? t.good : t.late, t.bg);
    drawTextIn(RIGHT, HALF, 114, s.journal ? "Journal : OK" : "Journal : en panne", hp_font_small, s.journal ? t.good : t.late, t.bg);
  }
  if (s.ap) {
    line(146, "Rejoins ce réseau, puis ouvre", hp_font_small, t.muted);
    fit(172, "192.168.4.1", t.accent);
    return;
  }
  if (s.satellite) {
    line(134, "Centrale principale", hp_font_small, t.muted);
    fit(154, s.primary, t.accent, hp_font_medium);
  } else {
    line(134, "Code d'appairage", hp_font_small, t.muted);
    fit(154, s.key, t.accent);
  }
#if HP_HAS_TOUCH
  button(0, "Code");
  button(1, "Éteindre");
  button(2, "Retour");
#endif
}

hpui::Tap hpTapZone(hpui::Mode mode, bool ap, int x, int y) {
  // Les boutons n'existent que sur l'écran des infos, hors point d'accès ; marge autour pour les doigts.
  if (ap || (mode != hpui::INFO && mode != hpui::FAULT) || y < BUTTON_Y - 8) return hpui::TAP_ELSEWHERE;
  if (x < BUTTON_X + BUTTON_STEP) return hpui::TAP_CODE;
  if (x < BUTTON_X + 2 * BUTTON_STEP) return hpui::TAP_SCREEN_OFF;
  return hpui::TAP_ELSEWHERE;
}

void hpScreenPairing(const char* key) {
  const HpTheme& t = hpTheme();
  drawFill(t.bg);
  line(8, "Appairage", hp_font_large, t.accent);
  drawBadge(80, 134, 77, t.mascotDisc, img_fox_content);
  right(84, "Tape ce code :", t.text, hp_font_small);
  right(110, key, t.accent);
  right(160, "ou appuie", t.muted, hp_font_small);
  right(180, "sur BOOT", t.muted, hp_font_small);
}

#endif
