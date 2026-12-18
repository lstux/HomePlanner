// Dessin portable (testé sur ordinateur) : texte, rectangles et images, envoyés par bandes.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "board_config.h"

// Fourni par la carte (ou par le test) : au plus HP_SLICE lignes à la fois, couleurs RGB565.
void lcdBlit(int x, int y, int w, int h, const uint16_t* pixels);

// Écrans à rafraîchissement lent (e-paper) : le dessin est fini, à montrer. Les autres écrans affichent au fil du dessin.
#if defined(HP_EPAPER) || defined(HP_MONO)
void lcdPresent();
#else
inline void lcdPresent() {}
#endif

constexpr int HP_SLICE = 8;

struct HpImage {
  uint16_t w, h;
  const uint16_t* palette;
  const uint8_t* alpha;   // transparence de chaque couleur
  const uint8_t* data;  // couples (longueur, indice)
  size_t size;
};

// Police lissée : 4 bits de couverture par pixel.
struct HpGlyph {
  uint16_t code;
  uint8_t w, h;
  int8_t x, y;
  uint8_t advance;
  uint32_t offset;
};
struct HpFont {
  const HpGlyph* glyphs;  // triés par code
  uint16_t count;
  const uint8_t* bits;
  uint8_t height;
};
extern const HpFont hp_font_tiny, hp_font_small, hp_font_medium, hp_font_large, hp_font_clock, hp_font_digits;
// La plus grande police de texte de la carte : la grande (21 Ko), sauf là où le firmware manque de place (HP_NO_LARGE_FONT,
// Waveshare C6) : la moyenne. Rien d'autre ne doit nommer hp_font_large, sinon elle revient dans le firmware.
#ifdef HP_NO_LARGE_FONT
#define HP_FONT_BIG hp_font_medium
#else
#define HP_FONT_BIG hp_font_large
#endif  // clock, digits : chiffres et « : »
#if LCD_W >= 900
extern const HpFont hp_font_xl, hp_font_xxl, hp_font_huge;  // écran 960x540 (fonts_hd.cpp) ; huge : chiffres et « : »
#endif

// Fond d'une image : un disque (bord lissé) sur la couleur de l'écran. radius 0 : pas de disque.
struct HpDisc {
  int cx, cy, radius;
  uint16_t color, bg;
};

void drawRect(int x, int y, int w, int h, uint16_t color);
void drawFill(uint16_t color);
// Pictogramme : la forme (transparence) d'une image, peinte d'une seule couleur.
void drawMask(int x, int y, const HpImage& image, uint16_t color, uint16_t bg);
void drawRound(int x, int y, int w, int h, int radius, uint16_t color, uint16_t bg);
void drawDisc(const HpDisc& disc);
// Texte centré (UTF-8) ; les caractères absents de la police sont ignorés, le trop long est coupé.
void drawText(int y, const char* text, const HpFont& font, uint16_t fg, uint16_t bg);
int textWidth(const char* text, const HpFont& font);
// Le même, centré dans la colonne [x, x + w).
void drawTextIn(int x, int w, int y, const char* text, const HpFont& font, uint16_t fg, uint16_t bg);
void drawImage(int x, int y, const HpImage& image, const HpDisc& back);
