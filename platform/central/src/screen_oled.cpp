// Écrans des centrales à OLED monochrome 128×64 (HP_SCREEN_OLED) : la mascotte en 64×64 à gauche, le texte à droite.
// Remplace screen.cpp, screen_wide.cpp, draw.cpp et fonts.cpp sur ces cartes (polices et dessin d'U8g2).
#include "board_config.h"
#if defined(HP_SCREEN_OLED) && HP_SCREEN_OLED
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include "gfx.h"
#include "oled.h"
#include "screen.h"
#include "images_oled.h"

namespace {
constexpr int RIGHT = 66, RIGHT_W = 128 - RIGHT;  // colonne du texte
const uint8_t* const FONT_SMALL = u8g2_font_5x8_tf;        // infos : 25 caractères par ligne
const uint8_t* const FONT_TEXT = u8g2_font_6x12_tf;        // texte courant (accents compris)
const uint8_t* const FONT_BOLD = u8g2_font_helvB08_tf;     // titres
const uint8_t* const FONT_BIG = u8g2_font_helvB12_tf;      // température, code
const uint8_t* const FONT_CLOCK = u8g2_font_logisoso18_tn; // heure

U8G2& d() { return hpOled(); }
void begin() { d().clearBuffer(); d().setFontMode(1); d().setDrawColor(1); }
void end() { d().sendBuffer(); }
void mascot(const uint8_t* bits) { if (bits) d().drawXBMP(0, 0, OLED_POSE_SIZE, OLED_POSE_SIZE, bits); }
const uint8_t* content(bool rabbit) { return oled_moods[rabbit][hpui::CONTENT]; }

// Texte coupé avec « ... » s'il dépasse (jamais au milieu d'un caractère UTF-8).
std::string fit(std::string text, int width) {
  if (d().getUTF8Width(text.c_str()) <= width) return text;
  while (text.size() > 1 && d().getUTF8Width((text + "...").c_str()) > width) {
    size_t cut = text.size() - 1;
    while (cut > 0 && (static_cast<unsigned char>(text[cut]) & 0xC0) == 0x80) cut--;
    text.erase(cut);
  }
  return text + "...";
}
// Une ligne dans la colonne de droite, centrée ; y : ligne de base.
void line(int y, const char* text, const uint8_t* font) {
  d().setFont(font);
  const std::string shown = fit(text, RIGHT_W);
  d().drawUTF8(RIGHT + (RIGHT_W - d().getUTF8Width(shown.c_str())) / 2, y, shown.c_str());
}
// Texte sur plusieurs lignes dans la colonne de droite, coupé aux espaces ; rend la ligne de base suivante.
int wrap(int y, const char* text, const uint8_t* font, int step, int maxLines) {
  d().setFont(font);
  std::string rest = text, current;
  int lines = 0;
  while (!rest.empty() && lines < maxLines) {
    size_t space = rest.find(' ');
    std::string word = rest.substr(0, space);
    // Mot plus large que la colonne : coupé là où il déborde (pas au milieu d'un caractère UTF-8).
    if (current.empty() && d().getUTF8Width(word.c_str()) > RIGHT_W) {
      size_t cut = word.size();
      while (cut > 1 && d().getUTF8Width(word.substr(0, cut).c_str()) > RIGHT_W) {
        cut--;
        while (cut > 0 && (static_cast<unsigned char>(word[cut]) & 0xC0) == 0x80) cut--;
      }
      word = word.substr(0, cut);
      space = cut - 1;  // la suite du mot reste à écrire
    }
    std::string trial = current.empty() ? word : current + " " + word;
    if (current.empty() || d().getUTF8Width(trial.c_str()) <= RIGHT_W) {
      current = trial;
      rest = space == std::string::npos ? "" : rest.substr(space + 1);
      if (!rest.empty()) continue;
    }
    if (lines == maxLines - 1 && !rest.empty()) current += " " + rest;  // dernière ligne : le reste, coupé
    line(y, current.c_str(), font);
    y += step;
    lines++;
    current.clear();
  }
  return y;
}
void clock(int y, int minute) {
  char text[8];
  snprintf(text, sizeof(text), "%02d:%02d", (minute / 60) % 24, minute % 60);
  line(y, text, FONT_CLOCK);
}
const char* skyName(hpui::Sky sky) {
  static const char* const names[] = {"Soleil", "Éclaircies", "Nuageux", "Brouillard", "Pluie", "Neige", "Orage"};
  return names[sky];
}
}  // namespace

void hpScreenMessage(const char* title, const char* detail) {
  if (!hpOledReady()) return;
  begin();
  mascot(content(false));
  int y = wrap(14, title, FONT_BOLD, 11, 2);
  if (detail && detail[0]) wrap(y + 4, detail, FONT_SMALL, 9, 3);
  end();
}

void hpScreenInfo(const HpStatus& s) {
  if (!hpOledReady()) return;
  begin();
  d().setFont(FONT_SMALL);
  char text[64];
  int y = 7;
  auto row = [&](const char* value) {
    d().drawUTF8(0, y, fit(value, 128).c_str());
    y += 8;
  };
  row(s.ap ? "Wi-Fi à configurer" : "Wi-Fi connecté");
  row(s.wifi);
  row(s.ip);
  if (!s.ap) {
    snprintf(text, sizeof(text), "%s.local", s.host);
    row(text);
  } else if (s.apPass) {
    if (s.apPass[0]) snprintf(text, sizeof(text), "MDP : %s", s.apPass);
    else snprintf(text, sizeof(text), "Réseau ouvert");
    row(text);
  }
  if (s.satellite) {
    snprintf(text, sizeof(text), "Satellite %s : %s", s.primaryOk ? "relié" : "attente", s.primary);
    row(text);
  } else {
    snprintf(text, sizeof(text), "SD %s, journal %s", s.sd ? "OK" : "absente", s.journal ? "OK" : "en panne");
    row(text);
  }
  if (s.ap) row("Ouvre 192.168.4.1");
  else if (!s.satellite) {
    snprintf(text, sizeof(text), "Code : %s", s.key);
    row(text);
  }
  if (s.sensor[0]) {
    snprintf(text, sizeof(text), "Capteur %s", s.sensor);
    row(text);
  }
  if (s.update[0]) snprintf(text, sizeof(text), "%s > %s dispo", s.version, s.update);
  else snprintf(text, sizeof(text), "Version %s", s.version);
  if (s.version[0] && y <= 64) row(text);
  end();
}

// Le code prend toute la largeur : huit caractères ne tiennent pas à côté de la mascotte.
void hpScreenPairing(const char* key) {
  if (!hpOledReady()) return;
  begin();
  auto centered = [](int y, const char* text, const uint8_t* font) {
    d().setFont(font);
    d().drawUTF8((128 - d().getUTF8Width(text)) / 2, y, text);
  };
  centered(11, "Appairage", FONT_BOLD);
  centered(25, "Tape ce code :", FONT_TEXT);
  centered(46, key, FONT_BIG);
  centered(61, "ou appuie sur OK", FONT_TEXT);
  end();
}

void hpScreenIdle(const HpHome& home) {
  if (!hpOledReady()) return;
  begin();
  const int minute = home.minute;
  // Le renard et le lapin se relaient chaque minute ; la nuit, ils dorment.
  const bool rabbit = minute >= 0 && minute % 2;
  mascot(minute >= 0 && hpIsNight(minute) ? oled_step_poses[rabbit][hpui::POSE_SLEEP] : content(rabbit));
  if (minute < 0) {
    line(38, "Home", FONT_BIG);
  } else {
    clock(32, minute);
    char date[8];
    snprintf(date, sizeof(date), "%02d/%02d", home.day, home.month);
    line(52, date, FONT_TEXT);
  }
  end();
}

void hpScreenRoutine(int minute, const hpui::RoutineView& view) {
  if (!hpOledReady()) return;
  begin();
  const bool rabbit = minute % 2;
  const uint8_t* pose = view.pose != hpui::POSE_NONE ? oled_step_poses[rabbit][view.pose] : nullptr;
  mascot(pose ? pose : oled_moods[rabbit][view.mood]);
  line(9, view.name.c_str(), FONT_BOLD);
  // Jauge : au milieu « pile poil », à droite l'avance, à gauche le retard (15 min au bord).
  constexpr int left = RIGHT + 2, width = RIGHT_W - 4, middle = left + width / 2, y = 14;
  d().drawFrame(left, y, width, 7);
  const int length = hp::gaugePercent(view.slack) * (width / 2 - 1) / 100;
  if (length > 0) d().drawBox(middle, y + 1, length, 5);
  else if (length < 0) d().drawBox(middle + length, y + 1, -length, 5);
  d().drawVLine(middle, y - 2, 11);
  const std::string label = view.done ? "Fini !" : view.passed ? "C'est l'heure" : hpui::gaugeShort(view.slack);
  line(32, label.c_str(), FONT_TEXT);
  // Dernière étape de la routine et son heure : « à 08h22 ».
  line(43, view.target.c_str(), FONT_SMALL);
  char text[16];
  snprintf(text, sizeof(text), "à %02dh%02d", (view.target_minute / 60) % 24, view.target_minute % 60);
  line(52, text, FONT_SMALL);
  snprintf(text, sizeof(text), "%02d:%02d", (minute / 60) % 24, minute % 60);
  line(63, text, FONT_SMALL);
  end();
}

void hpScreenWeather(int minute, const hpui::Forecast& forecast) {
  if (!hpOledReady()) return;
  begin();
  mascot(content(minute % 2));
  line(10, "Aujourd'hui", FONT_BOLD);
  line(26, skyName(forecast.sky), FONT_TEXT);
  char text[24];
  snprintf(text, sizeof(text), "%d° / %d°", forecast.tmin, forecast.tmax);
  line(44, text, FONT_BIG);
  snprintf(text, sizeof(text), "%02d:%02d", (minute / 60) % 24, minute % 60);
  line(60, text, FONT_SMALL);
  end();
}

// Sans printf de nombres à virgule : « 21,4 °C », « -0,5 °C ».
void hpScreenSensor(int minute, const hpenv::Reading& reading) {
  if (!hpOledReady()) return;
  begin();
  mascot(oled_moods[minute % 2][hpui::THINK]);
  char text[32];
  const long tenths = lroundf(reading.temperature * 10);
  snprintf(text, sizeof(text), "%s%ld,%ld °C", tenths < 0 ? "-" : "", labs(tenths) / 10, labs(tenths) % 10);
  line(16, text, FONT_BIG);
  const bool humidity = reading.humidity >= 0;
  if (humidity) {
    snprintf(text, sizeof(text), "%ld %%", lroundf(reading.humidity));
    line(32, text, FONT_TEXT);
  }
  if (reading.pressure >= 0) {
    snprintf(text, sizeof(text), "%ld hPa", lroundf(reading.pressure));
    line(humidity ? 46 : 36, text, FONT_TEXT);
  }
  snprintf(text, sizeof(text), "%02d:%02d", (minute / 60) % 24, minute % 60);
  line(60, text, FONT_SMALL);
  end();
}

hpui::Tap hpTapZone(hpui::Mode, bool, int, int) { return hpui::TAP_ELSEWHERE; }
#endif
