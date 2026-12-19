// Écrans 128x64 en 1 bit (OLED SSD1306 ou SH1106 de l'ESP32-C3 super mini) : blanc sur noir, mascottes en 48 px (images_mono.h).
// Mêmes fonctions que screen.cpp (portrait) et screen_wide.cpp (paysage) ; la carte choisit avec HP_MONO.
#include "board_config.h"
#ifdef HP_MONO
#include <stdio.h>
#include <string>
#include "draw.h"
#include "gfx.h"
#include "images_mono.h"
#include "screen.h"

namespace {
constexpr int RIGHT = 52, RIGHT_W = LCD_W - RIGHT;  // colonne à droite de la mascotte

const HpImage& monoMascot(bool rabbit, hpui::Mood mood, hpui::Pose pose = hpui::POSE_NONE) {
  static const HpImage* const poses[2][7] = {
      {nullptr, &img_mono_fox_wake, &img_mono_fox_eat, &img_mono_fox_teeth, &img_mono_fox_bath, &img_mono_fox_pyjama, &img_mono_fox_sleep},
      {nullptr, &img_mono_rabbit_wake, &img_mono_rabbit_eat, &img_mono_rabbit_teeth, &img_mono_rabbit_bath, &img_mono_rabbit_pyjama, &img_mono_rabbit_sleep}};
  if (poses[rabbit][pose]) return *poses[rabbit][pose];
  static const HpImage* const moods[2][4] = {
      {&img_mono_fox_bravo, &img_mono_fox_content, &img_mono_fox_think, &img_mono_fox_comfort},
      {&img_mono_rabbit_bravo, &img_mono_rabbit_content, &img_mono_rabbit_think, &img_mono_rabbit_comfort}};
  return *moods[rabbit][mood];
}

const HpImage& monoSky(hpui::Sky sky) {
  static const HpImage* const skies[] = {&img_mono_sky_sun, &img_mono_sky_partly, &img_mono_sky_cloud, &img_mono_sky_fog,
                                         &img_mono_sky_rain, &img_mono_sky_snow, &img_mono_sky_storm};
  return *skies[sky];
}

void image(int x, int y, const HpImage& picture) {
  const uint16_t bg = hpTheme().bg;
  drawImage(x, y, picture, HpDisc{0, 0, 0, bg, bg});
}

// Le texte dans [x, x + w), centré : la plus grande police (jusqu'à « largest ») qui tient, sinon coupé avec « ... ».
void put(int x, int w, int y, std::string text, const HpFont& largest = hp_font_small) {
  const HpFont* chain[] = {&hp_font_digits, &hp_font_medium, &hp_font_small, &hp_font_tiny};
  const HpFont* font = &hp_font_tiny;
  bool started = false;
  for (const HpFont* f : chain) {
    if (f == &largest) started = true;
    if (!started) continue;
    font = f;
    if (textWidth(text.c_str(), *f) <= w) break;
  }
  if (textWidth(text.c_str(), *font) > w) {
    while (text.size() > 1 && textWidth((text + "...").c_str(), *font) > w) {
      size_t cut = text.size() - 1;
      while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) cut--;
      text.erase(cut);
    }
    text += "...";
  }
  const HpTheme& t = hpTheme();
  drawTextIn(x, w, y + (largest.height - font->height) / 2, text.c_str(), *font, t.text, t.bg);
}

void frame(int x, int y, int w, int h) {
  const uint16_t c = hpTheme().text;
  drawRect(x, y, w, 1, c);
  drawRect(x, y + h - 1, w, 1, c);
  drawRect(x, y, 1, h, c);
  drawRect(x + w - 1, y, 1, h, c);
}
}  // namespace

void hpScreenMessage(const char* title, const char* detail) {
  drawFill(hpTheme().bg);
  image(0, 8, img_mono_fox_content);
  put(RIGHT, RIGHT_W, 12, title, hp_font_small);
  if (detail && detail[0]) put(RIGHT, RIGHT_W, 36, detail, hp_font_tiny);
  lcdPresent();
}

void hpScreenInfo(const HpStatus& s) {
  drawFill(hpTheme().bg);
  char text[64];
  // Quatre lignes : réseau, adresse, code (ou mot de passe du point d'accès), état et version.
  if (s.ap) snprintf(text, sizeof(text), "Wi-Fi : %s", s.wifi);
  else snprintf(text, sizeof(text), "%s", s.wifi);
  put(0, LCD_W, 0, text, hp_font_tiny);
  put(0, LCD_W, 16, s.ip, hp_font_tiny);
  if (s.ap) {
    if (s.apPass && s.apPass[0]) snprintf(text, sizeof(text), "MDP %s", s.apPass);
    else snprintf(text, sizeof(text), "%s", s.apPass ? "Réseau ouvert" : "");
  } else if (s.satellite) {
    snprintf(text, sizeof(text), "%s %s", s.primaryOk ? "Satellite de" : "Attente de", s.primary);
  } else {
    snprintf(text, sizeof(text), "Code %s", s.key);
  }
  put(0, LCD_W, 32, text, hp_font_tiny);
  const char* storage = s.satellite ? "" : !s.sd ? "SD absente · " : !s.journal ? "Journal en panne · " : "SD OK · ";
  snprintf(text, sizeof(text), "%sv%s%s", storage, s.version, s.update[0] ? " (maj)" : "");
  put(0, LCD_W, 48, text, hp_font_tiny);
}

void hpScreenPairing(const char* key) {
  drawFill(hpTheme().bg);
  put(0, LCD_W, 0, "Appairage", hp_font_tiny);
  put(0, LCD_W, 17, key, hp_font_medium);
  put(0, LCD_W, 48, "ou appuie sur " HP_BUTTON_NAME, hp_font_tiny);
}

void hpScreenIdle(const HpHome& home) {
  drawFill(hpTheme().bg);
  const bool rabbit = home.minute >= 0 && home.minute % 2;  // le renard et la hase se relaient chaque minute
  image(0, 8, monoMascot(rabbit, hpui::CONTENT));
  if (home.minute < 0) {
    put(RIGHT, RIGHT_W, 20, "Home", hp_font_medium);
    return;
  }
  char text[16];
  snprintf(text, sizeof(text), "%02d:%02d", (home.minute / 60) % 24, home.minute % 60);
  put(RIGHT, RIGHT_W, 8, text, hp_font_digits);
  snprintf(text, sizeof(text), "%02d/%02d", home.day, home.month);
  put(RIGHT, RIGHT_W, 42, text, hp_font_tiny);
}

void hpScreenRoutine(int minute, const hpui::RoutineView& view) {
  drawFill(hpTheme().bg);
  image(0, 0, monoMascot(minute % 2, view.mood, view.pose));
  put(RIGHT, RIGHT_W, 0, view.name, hp_font_tiny);
  const std::string label = view.done ? "Fini !" : view.passed ? "C'est l'heure" : hpui::gaugeShort(view.slack);
  put(RIGHT, RIGHT_W, 15, label, hp_font_small);
  char text[24];
  snprintf(text, sizeof(text), "\xC3\xA0 %02dh%02d", (view.target_minute / 60) % 24, view.target_minute % 60);  // « à 08h10 »
  put(RIGHT, RIGHT_W, 36, text, hp_font_tiny);
  // Jauge en bas : le milieu est « pile poil », l'avance à droite, le retard à gauche (15 min au bord).
  constexpr int x = 0, y = 54, w = LCD_W, h = 9, middle = x + w / 2;
  frame(x, y, w, h);
  const int length = hp::gaugePercent(view.slack) * (w / 2 - 2) / 100;
  if (length) drawRect(length < 0 ? middle + length : middle, y + 2, length < 0 ? -length : length, h - 4, hpTheme().text);
  drawRect(middle - 1, y - 2, 2, h + 2, hpTheme().text);
}

void hpScreenWeather(int minute, const hpui::Forecast& forecast) {
  drawFill(hpTheme().bg);
  image(12, 4, monoSky(forecast.sky));
  char text[24];
  snprintf(text, sizeof(text), "%02d:%02d", (minute / 60) % 24, minute % 60);
  put(0, 48, 34, text, hp_font_tiny);
  put(RIGHT, RIGHT_W, 0, "Aujourd'hui", hp_font_tiny);
  snprintf(text, sizeof(text), "%d° / %d°", forecast.tmin, forecast.tmax);
  put(RIGHT, RIGHT_W, 17, text, hp_font_small);
  if (forecast.next) {
    snprintf(text, sizeof(text), "Demain %d°/%d°", forecast.next_tmin, forecast.next_tmax);
    put(RIGHT, RIGHT_W, 44, text, hp_font_tiny);
  }
}

hpui::Tap hpTapZone(hpui::Mode, bool, int, int) { return hpui::TAP_ELSEWHERE; }
#endif
