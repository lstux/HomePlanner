// Partagé par les dispositions portrait (screen.cpp) et paysage (screen_wide.cpp).
#pragma once
#include <stdio.h>
#include "board_config.h"
#include "draw.h"
#include "gfx.h"
#include "images.h"
#include "images_poses.h"
#include "screen.h"

#ifndef HP_BUTTON_NAME
#define HP_BUTTON_NAME "BOOT"  // nom du bouton HP_PIN_BUTTON, affiché à l'écran
#endif

namespace {
// Dispositions en paysage : dessinées pour 320x240, elles s'étendent à une plus grande dimension (480x320) par proportion
// (SX, SY), avec une police plus grande d'un cran. Sur 320x240 tout reste exactement à sa place.
constexpr bool WIDE = LCD_W >= 400;
constexpr bool HD = LCD_W >= 900;  // 960x540 (LilyGo T5) : mises en page propres, polices plus grandes (fonts_hd.cpp)
constexpr int SX(int v) { return v * LCD_W / 320; }
constexpr int SY(int v) { return v * LCD_H / 240; }
#if LCD_W >= 900
const HpFont& F_TINY = hp_font_medium;
const HpFont& F_SMALL = hp_font_large;
const HpFont& F_MEDIUM = hp_font_xl;
const HpFont& F_LARGE = hp_font_xxl;
const HpFont& F_DIGITS = hp_font_huge;
#else
const HpFont& F_TINY = WIDE ? hp_font_small : hp_font_tiny;
const HpFont& F_SMALL = WIDE ? hp_font_medium : hp_font_small;
const HpFont& F_MEDIUM = WIDE ? hp_font_large : hp_font_medium;
const HpFont& F_LARGE = hp_font_large;
const HpFont& F_DIGITS = WIDE ? hp_font_clock : hp_font_digits;
#endif

// Pose de l'étape en cours si elle existe, sinon l'humeur.
inline const HpImage& mascot(bool rabbit, hpui::Mood mood, hpui::Pose pose = hpui::POSE_NONE) {
  static const HpImage* const poses[2][7] = {
      {nullptr, &img_fox_wake, &img_fox_eat, &img_fox_teeth, &img_fox_bath, &img_fox_pyjama, nullptr},
      {nullptr, &img_rabbit_wake, &img_rabbit_eat, &img_rabbit_teeth, &img_rabbit_bath, &img_rabbit_pyjama, nullptr}};
  if (poses[rabbit][pose]) return *poses[rabbit][pose];
  static const HpImage* const pictures[2][4] = {
      {&img_fox_bravo, &img_fox_content, &img_fox_think, &img_fox_comfort},
      {&img_rabbit_bravo, &img_rabbit_content, &img_rabbit_think, &img_rabbit_comfort}};
  return *pictures[rabbit][mood];
}
inline const HpImage& skyIcon(hpui::Sky sky) {
  static const HpImage* const pictures[] = {&img_sky_sun, &img_sky_partly, &img_sky_cloud, &img_sky_fog,
                                            &img_sky_rain, &img_sky_snow, &img_sky_storm};
  return *pictures[sky];
}
// Écran vidé, puis une image sur son disque de couleur.
inline void drawBadge(int cx, int cy, int radius, uint16_t color, const HpImage& image) {
  const HpDisc disc = {cx, cy, radius, color, hpTheme().bg};
  drawDisc(disc);
  drawImage(cx - image.w / 2, cy - image.h / 2, image, disc);
}
// La plus grande police (grande, moyenne, petite) qui tient dans la colonne.
inline void drawFitIn(int x, int w, int y, const char* text, uint16_t fg, const HpFont& largest = hp_font_large) {
  const HpFont* font = &largest;
  if (font == &hp_font_large && textWidth(text, *font) > w - 4) font = &hp_font_medium;
  if (font == &hp_font_medium && textWidth(text, *font) > w - 4) font = &hp_font_small;
  // Une police plus petite reste centrée sur la même ligne.
  drawTextIn(x, w, y + (largest.height - font->height) / 2, text, *font, fg, hpTheme().bg);
}
inline void clockText(char* out, size_t size, int minute) { snprintf(out, size, "%02d:%02d", (minute / 60) % 24, minute % 60); }
#if HP_HAS_TOUCH
inline const HpImage* miniSky(hpui::Sky sky) {
  static const HpImage* const pictures[] = {&img_mini_sun, &img_mini_partly, &img_mini_cloud, &img_mini_fog,
                                            &img_mini_rain, &img_mini_snow, &img_mini_storm};
  return pictures[sky];
}
inline void drawBin(int x, int y, uint16_t color, uint16_t bg) {  // poubelle 22x24
  drawRect(x, y + 2, 22, 3, color);
  drawRect(x + 7, y, 8, 3, color);
  drawRound(x + 3, y + 6, 16, 18, 3, color, bg);
  drawRect(x + 7, y + 10, 2, 10, bg);
  drawRect(x + 13, y + 10, 2, 10, bg);
}
#endif
}  // namespace
