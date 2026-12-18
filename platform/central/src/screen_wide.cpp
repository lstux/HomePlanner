// Écrans en paysage (320x240) hors tableau de bord : démarrage, infos et appairage (mascotte à gauche, texte à droite ;
// boutons si l'écran est tactile). L'accueil et les onglets sont dans screen_dash.cpp.
#include "board_config.h"
#if LCD_W > LCD_H && !defined(HP_MONO)
#include "screen_common.h"
#include <string.h>

namespace {
constexpr int RIGHT = LCD_W / 2, HALF = LCD_W / 2;
constexpr int BUTTON_Y = SY(188), BUTTON_H = SY(46), BUTTON_W = SX(100), BUTTON_STEP = SX(105), BUTTON_X = SX(5);
constexpr int BADGE_R = WIDE ? 92 : 78;
void line(int y, const char* text, const HpFont& font, uint16_t fg) { drawText(y, text, font, fg, hpTheme().bg); }
void fit(int y, const char* text, uint16_t fg, const HpFont& largest = F_LARGE) { drawFitIn(0, LCD_W, y, text, fg, largest); }
void right(int y, const char* text, uint16_t fg, const HpFont& largest = F_LARGE) { drawFitIn(RIGHT, HALF, y, text, fg, largest); }
#if HP_HAS_TOUCH
void button(int index, const char* label) {
  const HpTheme& t = hpTheme();
  const int x = BUTTON_X + index * BUTTON_STEP;
  drawRound(x, BUTTON_Y, BUTTON_W, BUTTON_H, 14, t.button, t.bg);
  drawTextIn(x + 6, BUTTON_W - 12, BUTTON_Y + (BUTTON_H - F_MEDIUM.height) / 2, label, F_MEDIUM, t.text, t.button);
}
#endif
}  // namespace

void hpScreenMessage(const char* title, const char* detail) {
  const HpTheme& t = hpTheme();
  drawFill(t.bg);
  drawBadge(SX(80), SY(120), BADGE_R, t.mascotDisc, img_fox_content);
  right(SY(54), "HomePlanner", t.accent, F_MEDIUM);
  right(SY(104), title, t.text, F_MEDIUM);
  if (detail) right(SY(144), detail, t.muted, F_SMALL);
  lcdPresent();
}

void hpScreenInfo(const HpStatus& s) {
  const HpTheme& t = hpTheme();
  drawFill(t.bg);
  line(SY(2), "HomePlanner", F_MEDIUM, t.accent);
  line(SY(30), s.ap ? "Wi-Fi à configurer" : "Wi-Fi connecté", F_SMALL, s.ap ? t.warn : t.good);
  fit(SY(49), s.wifi, t.text, F_SMALL);
  fit(SY(68), s.ip, t.text, F_MEDIUM);
  if (!s.ap) {
    char address[40];
    snprintf(address, sizeof(address), "%s.local", s.host);
    char version[48];
    if (s.update[0]) snprintf(version, sizeof(version), "%s > %s dispo", s.version, s.update);
    else snprintf(version, sizeof(version), "Version %s", s.version);
    drawTextIn(0, HALF, SY(93), address, F_SMALL, t.muted, t.bg);
    drawTextIn(RIGHT, HALF, SY(93), version, F_SMALL, s.update[0] ? t.warn : t.muted, t.bg);
  } else if (s.apPass) {
    char pass[48];
    if (s.apPass[0]) snprintf(pass, sizeof(pass), "Mot de passe : %s", s.apPass);
    else snprintf(pass, sizeof(pass), "Réseau ouvert");
    fit(SY(93), pass, t.accent, F_SMALL);
  }
  if (s.satellite) {
    fit(SY(114), s.primaryOk ? "Satellite : relié" : "Satellite : en attente", s.primaryOk ? t.good : t.warn, F_SMALL);
  } else {
    drawTextIn(0, HALF, SY(114), s.sd ? "Carte SD : OK" : "Carte SD : absente", F_SMALL, s.sd ? t.good : t.late, t.bg);
    drawTextIn(RIGHT, HALF, SY(114), s.journal ? "Journal : OK" : "Journal : en panne", F_SMALL, s.journal ? t.good : t.late, t.bg);
  }
  if (s.ap) {
    line(SY(146), "Rejoins ce réseau, puis ouvre", F_SMALL, t.muted);
    fit(SY(172), "192.168.4.1", t.accent);
    return;
  }
  if (s.satellite) {
    line(SY(134), "Centrale principale", F_SMALL, t.muted);
    fit(SY(154), s.primary, t.accent, F_MEDIUM);
  } else {
    line(SY(134), "Code d'appairage", F_SMALL, t.muted);
    fit(SY(154), s.key, t.accent);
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
  line(SY(8), "Appairage", F_LARGE, t.accent);
  drawBadge(SX(80), SY(134), BADGE_R - 1, t.mascotDisc, img_fox_content);
  right(SY(84), "Tape ce code :", t.text, F_SMALL);
  right(SY(110), key, t.accent);
  right(SY(160), "ou appuie", t.muted, F_SMALL);
  right(SY(180), "sur " HP_BUTTON_NAME, t.muted, F_SMALL);
}

#endif
