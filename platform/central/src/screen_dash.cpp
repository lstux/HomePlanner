// Tableau de bord (320x240, tactile) aux couleurs de l'application : cartes sur fond clair le jour, bleu nuit le soir.
#include "board_config.h"
#if HP_HAS_TOUCH && LCD_W > LCD_H
#include <string.h>
#include <algorithm>
#include "screen_common.h"
#include "screen_dash.h"

namespace {

constexpr int TABS_Y = 196, TABS_H = LCD_H - TABS_Y;

struct Palette {
  uint16_t bg, card, text, muted, nav, navText, good, goodBg, warn, warnBg, late, track, next;
};
const Palette DAY_COLORS = {RGB(243, 245, 239), RGB(255, 255, 255), RGB(36, 59, 53), RGB(95, 114, 106), RGB(36, 59, 53),
                            RGB(255, 255, 255), RGB(47, 107, 69), RGB(232, 243, 230), RGB(168, 108, 0), RGB(253, 238, 196),
                            RGB(178, 60, 28), RGB(214, 224, 212), RGB(242, 140, 40)};
const Palette NIGHT_COLORS = {RGB(32, 43, 79), RGB(48, 61, 104), RGB(240, 236, 246), RGB(180, 189, 224), RGB(120, 138, 200),
                              RGB(255, 255, 255), RGB(112, 228, 152), RGB(40, 82, 86), RGB(255, 216, 96), RGB(92, 76, 52),
                              RGB(255, 148, 116), RGB(76, 90, 138), RGB(255, 168, 80)};
const Palette* P = &DAY_COLORS;
const uint16_t INK = RGB(36, 59, 53);  // texte sur les couleurs pastel de l'agenda

struct Zone {
  int x, y, w, h;
  HpHit hit;
};
std::vector<Zone> zones;
void zone(int x, int y, int w, int h, HpAction action, int arg = 0, int step = 0) {
  Zone z = {x, y, w, h, {}};
  z.hit.action = action;
  z.hit.arg = arg;
  z.hit.step = step;
  zones.push_back(z);
}

// Texte raccourci avec « … » pour tenir dans la largeur.
std::string shorten(const std::string& text, const HpFont& font, int width) {
  if (textWidth(text.c_str(), font) <= width) return text;
  std::string cut = text;
  while (!cut.empty()) {
    do cut.erase(cut.size() - 1);
    while (!cut.empty() && (static_cast<unsigned char>(cut[cut.size() - 1]) & 0xC0) == 0x80);
    if (!cut.empty() && static_cast<unsigned char>(cut[cut.size() - 1]) >= 0xC0) cut.erase(cut.size() - 1);
    while (!cut.empty() && cut[cut.size() - 1] == ' ') cut.erase(cut.size() - 1);
    if (textWidth((cut + "…").c_str(), font) <= width) return cut + "…";
  }
  return "";
}
void textLeft(int x, int y, int width, const std::string& text, const HpFont& font, uint16_t fg, uint16_t bg) {
  const std::string s = shorten(text, font, width);
  const int w = textWidth(s.c_str(), font);
  if (w > 0) drawTextIn(x, std::min(w + 1, LCD_W - x), y, s.c_str(), font, fg, bg);
}
void textMid(int x, int y, int width, const std::string& text, const HpFont& font, uint16_t fg, uint16_t bg) {
  drawTextIn(x, width, y, shorten(text, font, width).c_str(), font, fg, bg);
}
void card(int x, int y, int w, int h, uint16_t color) { drawRound(x, y, w, h, 9, color, P->bg); }
uint16_t rgb(uint32_t c) { return RGB((c >> 16) & 255, (c >> 8) & 255, c & 255); }
// Case à cocher : bord vert, coche quand c'est fait.
void box(int x, int y, bool done, uint16_t bg) {
  drawRound(x, y, 22, 22, 6, P->good, bg);
  if (done) {
    for (int i = 0; i < 5; ++i) drawRect(x + 5 + i, y + 9 + i, 3, 3, bg);
    for (int i = 0; i < 8; ++i) drawRect(x + 9 + i, y + 13 - i, 3, 3, bg);
  } else {
    drawRound(x + 2, y + 2, 18, 18, 4, bg, P->good);
  }
}

void tabs(dash::Tab current) {
  static const char* const names[] = {"Accueil", "Agenda", "Routine", "Courses", "Plus"};
  const HpImage* const icons[] = {&img_tab_home, &img_tab_agenda, &img_tab_check, &img_tab_cart, &img_tab_more};
  const int selected = current == dash::WEATHER ? dash::MORE : current;
  drawRect(0, TABS_Y, LCD_W, TABS_H, P->card);
  drawRect(0, TABS_Y, LCD_W, 1, P->track);
  for (int i = 0; i < 5; ++i) {
    const int x = i * 64;
    const bool on = i == selected;
    const uint16_t bg = on ? P->nav : P->card, fg = on ? P->navText : P->muted;
    if (on) drawRect(x, TABS_Y, 64, TABS_H, bg);
    drawMask(x + 22, TABS_Y + 5, *icons[i], fg, bg);
    textMid(x, TABS_Y + 27, 64, names[i], hp_font_tiny, fg, bg);
    zone(x, TABS_Y - 3, 64, TABS_H + 3, ACT_TAB, i);
  }
}

void pager(size_t page, size_t pages, int y) {
  if (pages < 2) return;
  card(6, y, 62, 28, P->card);
  card(252, y, 62, 28, P->card);
  textMid(17, y + 2, 40, "‹", hp_font_medium, P->text, P->card);
  textMid(263, y + 2, 40, "›", hp_font_medium, P->text, P->card);
  char text[24];
  snprintf(text, sizeof(text), "Page %u / %u", static_cast<unsigned>(page + 1), static_cast<unsigned>(pages));
  textMid(80, y + 6, 160, text, hp_font_tiny, P->muted, P->bg);
  zone(0, y - 3, 90, 34, ACT_PAGE, static_cast<int>(page ? page - 1 : pages - 1));
  zone(230, y - 3, 90, 34, ACT_PAGE, static_cast<int>((page + 1) % pages));
}

const char* const kShortDays[] = {"dim.", "lun.", "mar.", "mer.", "jeu.", "ven.", "sam."};
const char* const kShortMonths[] = {"janv.", "févr.", "mars", "avr.", "mai", "juin", "juil.", "août", "sept.", "oct.", "nov.", "déc."};

void forecastHalf(int x, const char* label, hpui::Sky sky, int tmin, int tmax) {
  drawImage(x + 2, 10, *miniSky(sky), HpDisc{0, 0, 0, P->card, P->card});
  textLeft(x + 35, 10, 60, label, hp_font_tiny, P->muted, P->card);
  char text[20];
  snprintf(text, sizeof(text), "%d°/%d°", tmin, tmax);
  textLeft(x + 35, 25, 61, text, hp_font_small, P->text, P->card);
}

void home(const HpDash& d) {
  // Colonne de gauche : l'heure, la date et la mascotte du moment.
  const bool night = d.minute >= 0 && (d.minute >= 21 * 60 || d.minute < 5 * 60);
  const bool afternoon = d.minute >= 11 * 60 && d.minute < 17 * 60;
  char text[40];
  if (d.minute >= 0) {
    clockText(text, sizeof(text), d.minute);
    textMid(0, 8, 118, text, hp_font_digits, P->text, P->bg);
    snprintf(text, sizeof(text), "%s %d %s", kShortDays[d.weekday % 7], d.day, kShortMonths[(d.month + 11) % 12]);
    textMid(0, 42, 118, text, hp_font_small, P->muted, P->bg);
  } else {
    textMid(0, 14, 118, "Home", hp_font_large, P->text, P->bg);
  }
  drawImage(11, 68, night || afternoon ? img_rabbit_small : img_fox_small, HpDisc{0, 0, 0, P->bg, P->bg});
  const char* hello = d.minute < 0 ? "Bonjour !" : night ? "Bonne nuit" : d.minute < 11 * 60 ? "Bonjour !" : afternoon ? "Bel après-midi !" : "Bonne soirée !";
  textMid(0, 172, 118, hello, hp_font_tiny, P->text, P->bg);

  // Météo d'aujourd'hui et de demain.
  card(120, 4, 196, 44, P->card);
  if (d.weather.known) {
    forecastHalf(120, "Auj.", d.weather.sky, d.weather.tmin, d.weather.tmax);
    if (d.weather.next) forecastHalf(218, "Demain", d.weather.next_sky, d.weather.next_tmin, d.weather.next_tmax);
    zone(120, 4, 196, 44, ACT_TAB, dash::WEATHER);
  } else {
    textMid(124, 18, 188, "Météo indisponible", hp_font_tiny, P->muted, P->card);
  }

  // Les prochains événements.
  card(120, 52, 196, 90, P->card);
  int y = 54;
  for (const dash::Day& day : d.agenda) {
    if (y + 37 > 141) break;
    textLeft(126, y, 184, day.label, hp_font_tiny, P->muted, P->card);
    y += 15;
    for (const dash::Event& e : day.events) {
      if (y + 21 > 141) break;
      const uint16_t color = rgb(e.color);
      drawRound(124, y, 188, 21, 5, color, P->card);
      textLeft(129, y, 179, e.when.empty() ? e.title : e.when + " " + e.title, hp_font_small, INK, color);
      y += 23;
    }
  }
  if (d.agenda.empty()) textMid(124, 88, 188, "Rien de prévu", hp_font_small, P->muted, P->card);
  zone(120, 52, 196, 90, ACT_TAB, dash::AGENDA);

  // En bas : les poubelles à sortir, sinon les courses.
  if (d.bins != BINS_NONE) {
    const bool done = d.bins == BINS_DONE;
    const uint16_t bg = done ? P->goodBg : P->warnBg, color = done ? P->good : P->warn;
    card(120, 146, 196, 46, bg);
    drawBin(128, 157, color, bg);
    textLeft(158, 149, 154, done ? "Poubelles sorties" : d.binsWhen + " : " + d.binsNames, hp_font_small, P->text, bg);
    textLeft(158, 171, 154, done ? "Toucher pour annuler" : "Toucher quand c'est fait", hp_font_tiny, color, bg);
    zone(116, 143, 204, 50, ACT_BINS);
  } else {
    card(120, 146, 196, 46, P->card);
    size_t left = 0;
    std::string names;
    for (const dash::Item& i : d.shopping)
      if (!i.done) {
        ++left;
        names += (names.empty() ? "" : ", ") + i.name;
      }
    drawMask(128, 159, img_tab_cart, P->good, P->card);
    char count[40];
    if (left) snprintf(count, sizeof(count), left > 1 ? "%u articles à acheter" : "%u article à acheter", static_cast<unsigned>(left));
    else snprintf(count, sizeof(count), "Courses : rien");
    textLeft(156, left ? 149 : 159, 156, count, hp_font_small, P->text, P->card);
    if (left) textLeft(156, 171, 156, names, hp_font_tiny, P->muted, P->card);
    zone(120, 146, 196, 46, ACT_TAB, dash::SHOPPING);
  }
}

size_t agenda(const HpDash& d) {
  struct Row {
    const dash::Day* day;
    const dash::Event* event;  // nul : titre du jour
  };
  // Découpage en pages ; une page qui commence au milieu d'un jour répète son titre.
  const auto paginate = [&](int height) {
    std::vector<std::vector<Row>> pages(1);
    int y = 0;
    for (const dash::Day& day : d.agenda) {
      bool titled = false;
      for (const dash::Event& e : day.events) {
        const int need = 27 + (titled ? 0 : 17);
        if (y + need > height) {
          pages.push_back({});
          y = 0;
          titled = false;
        }
        if (!titled) {
          pages.back().push_back({&day, nullptr});
          y += 17;
          titled = true;
        }
        pages.back().push_back({&day, &e});
        y += 27;
      }
    }
    return pages;
  };
  auto pages = paginate(190);
  if (pages.size() > 1) pages = paginate(158);
  const size_t page = std::min(d.page, pages.size() - 1);
  if (d.agenda.empty()) {
    drawImage(112, 30, img_fox_small, HpDisc{0, 0, 0, P->bg, P->bg});
    textMid(0, 140, LCD_W, "Rien de prévu ces jours-ci", hp_font_small, P->muted, P->bg);
    return 0;
  }
  int y = 3;
  for (const Row& row : pages[page]) {
    if (!row.event) {
      textLeft(8, y, 300, row.day->label, hp_font_tiny, P->muted, P->bg);
      y += 17;
      continue;
    }
    const uint16_t color = rgb(row.event->color);
    drawRound(6, y, 308, 24, 7, color, P->bg);
    textLeft(13, y + 2, 294, row.event->when.empty() ? row.event->title : row.event->when + "  " + row.event->title, hp_font_small, INK, color);
    y += 27;
  }
  pager(page, pages.size(), 165);
  return page;
}

size_t routine(const HpDash& d) {
  const std::vector<dash::Column>& columns = d.routine.columns;
  if (columns.empty()) {
    drawImage(112, 30, img_fox_small, HpDisc{0, 0, 0, P->bg, P->bg});
    textMid(0, 140, LCD_W, "Aucune routine pour l'instant", hp_font_small, P->muted, P->bg);
    return 0;
  }
  const size_t pages = (columns.size() + 1) / 2, page = std::min(d.page, pages - 1);
  // En-tête : les autres enfants à gauche, les poubelles à droite, le titre entre les deux.
  const int left = pages > 1 ? 80 : 4, right = d.bins != BINS_NONE ? 230 : 316;
  if (pages > 1) {
    drawRound(4, 1, 72, 18, 8, P->card, P->bg);
    textMid(12, 2, 56, "Suite ›", hp_font_tiny, P->text, P->card);
    zone(0, 0, 80, 28, ACT_PAGE, static_cast<int>((page + 1) % pages));
  }
  textMid(left, 2, right - left, d.routine.title, hp_font_tiny, P->muted, P->bg);
  if (d.bins != BINS_NONE) {
    const bool done = d.bins == BINS_DONE;
    const uint16_t bg = done ? P->goodBg : P->warnBg;
    drawRound(234, 1, 82, 18, 8, bg, P->bg);
    textMid(242, 2, 66, done ? "Sorties" : "Poubelles", hp_font_tiny, done ? P->good : P->warn, bg);
    zone(228, 0, 92, 28, ACT_BINS);
  }
  const size_t shown = std::min<size_t>(2, columns.size() - page * 2);
  const int width = columns.size() == 1 ? 308 : 151;
  for (size_t k = 0; k < shown; ++k) {
    const size_t index = page * 2 + k;
    const dash::Column& c = columns[index];
    const int x = 6 + static_cast<int>(k) * 157;
    const uint16_t tone = c.tone == 0 ? P->good : c.tone == 1 ? P->warn : P->late;
    const int top = 21;
    textLeft(x + 2, top, d.live ? width - 76 : width - 4, c.name, hp_font_small, P->text, P->bg);
    if (d.live) {
      const int w = std::min(textWidth(c.gauge.c_str(), hp_font_tiny), 72);
      textLeft(x + width - w - 2, top + 3, w, c.gauge, hp_font_tiny, tone, P->bg);
      drawRound(x, 43, width, 6, 3, P->track, P->bg);
      const int middle = x + width / 2, length = c.percent * (width / 2) / 100;
      if (length) drawRect(length < 0 ? middle + length : middle, 43, length < 0 ? -length : length, 6, tone);
      drawRect(middle - 1, 41, 2, 10, P->text);
    }
    int y = 53;
    for (size_t i = c.first; i < c.steps.size() && i < c.first + 3; ++i) {
      const dash::Step& s = c.steps[i];
      const uint16_t bg = s.done ? P->goodBg : P->card;
      if (s.next) {
        card(x, y, width, 44, P->next);
        drawRound(x + 3, y + 3, width - 6, 38, 6, bg, P->next);
      } else {
        card(x, y, width, 44, bg);
      }
      box(x + 7, y + 11, s.done, bg);
      textLeft(x + 35, y + 12, width - 40, s.label, hp_font_small, s.done ? P->muted : P->text, bg);
      zone(x, y, width, 46, ACT_STEP, static_cast<int>(index), static_cast<int>(i));
      y += 47;
    }
  }
  return page;
}

size_t shopping(const HpDash& d) {
  if (d.shopping.empty()) {
    drawImage(112, 30, img_rabbit_small, HpDisc{0, 0, 0, P->bg, P->bg});
    textMid(0, 140, LCD_W, "La liste est vide", hp_font_small, P->muted, P->bg);
    return 0;
  }
  const bool paged = d.shopping.size() > 8;
  const size_t per = paged ? 6 : 8, pages = (d.shopping.size() + per - 1) / per, page = std::min(d.page, pages - 1);
  const int height = paged ? 49 : 44;
  for (size_t k = 0; k < per && page * per + k < d.shopping.size(); ++k) {
    const size_t index = page * per + k;
    const dash::Item& item = d.shopping[index];
    const int x = 6 + static_cast<int>(k % 2) * 157, y = 4 + static_cast<int>(k / 2) * (height + 4);
    const uint16_t bg = item.done ? P->goodBg : P->card;
    card(x, y, 151, height, bg);
    box(x + 7, y + (height - 22) / 2, item.done, bg);
    textLeft(x + 35, y + (height - 20) / 2, 111, item.name, hp_font_small, item.done ? P->muted : P->text, bg);
    zone(x, y, 154, height + 3, ACT_ITEM, static_cast<int>(index));
  }
  pager(page, pages, 165);
  return page;
}

void more(const HpDash& d) {
  struct Choice {
    const char* label;
    HpAction action;
    int arg;
  };
  std::vector<Choice> choices = {{"Météo", ACT_TAB, dash::WEATHER}, {"Infos réseau", ACT_INFO, 0}};
  if (!d.satellite) choices.push_back({"Code d'appairage", ACT_PAIR, 0});
  choices.push_back({"Éteindre l'écran", ACT_OFF, 0});
  for (size_t i = 0; i < choices.size(); ++i) {
    const int x = 8 + static_cast<int>(i % 2) * 156, y = 10 + static_cast<int>(i / 2) * 92;
    card(x, y, 148, 84, P->card);
    textMid(x + 4, y + 32, 140, choices[i].label, hp_font_small, P->text, P->card);
    zone(x, y, 148, 84, choices[i].action, choices[i].arg);
  }
}

void weather(const HpDash& d) {
  if (!d.weather.known) {
    textMid(0, 80, LCD_W, "Météo indisponible", hp_font_medium, P->muted, P->bg);
    textMid(0, 112, LCD_W, "Choisis la ville dans l'application", hp_font_small, P->muted, P->bg);
    return;
  }
  const int halves = d.weather.next ? 2 : 1;
  for (int i = 0; i < halves; ++i) {
    const int w = LCD_W / halves, x = i * w;
    textMid(x, 12, w, i ? "Demain" : "Aujourd'hui", hp_font_medium, P->text, P->bg);
    drawImage(x + (w - 120) / 2, 40, skyIcon(i ? d.weather.next_sky : d.weather.sky), HpDisc{0, 0, 0, P->bg, P->bg});
    char text[20];
    snprintf(text, sizeof(text), "%d° / %d°", i ? d.weather.next_tmin : d.weather.tmin, i ? d.weather.next_tmax : d.weather.tmax);
    textMid(x, 164, w, text, hp_font_medium, P->text, P->bg);
  }
}

}  // namespace

std::string hpDashSignature(const HpDash& d) {
  std::string s;
  const auto number = [&](long value) { s += std::to_string(value) + "/"; };
  const auto word = [&](const std::string& value) { s += value + "\x1f"; };
  number(d.tab);
  number(d.page);
  number(d.bins);
  if (d.bins != BINS_NONE) word(d.binsWhen + d.binsNames);
  const auto agendaDays = [&] {
    for (const dash::Day& day : d.agenda) {
      word(day.label);
      for (const dash::Event& e : day.events) {
        word(e.when + e.title);
        number(e.color);
      }
    }
  };
  const auto items = [&] {
    for (const dash::Item& i : d.shopping) {
      word(i.name);
      number(i.done);
    }
  };
  const auto forecast = [&] {
    const hpui::Forecast& f = d.weather;
    number(f.known);
    if (!f.known) return;
    for (int v : {static_cast<int>(f.sky), f.tmin, f.tmax, static_cast<int>(f.next), static_cast<int>(f.next_sky), f.next_tmin, f.next_tmax}) number(v);
  };
  switch (d.tab) {
    case dash::HOME:
      number(d.minute);
      number(d.day);
      forecast();
      agendaDays();
      items();
      break;
    case dash::AGENDA: agendaDays(); break;
    case dash::ROUTINE:
      word(d.routine.title);
      number(d.live);
      for (const dash::Column& c : d.routine.columns) {
        word(c.name);
        if (d.live) {
          word(c.gauge);
          number(c.percent);
          number(c.tone);
        }
        number(c.first);
        for (const dash::Step& step : c.steps) {
          word(step.label);
          number(step.done + 2 * step.next);
        }
      }
      break;
    case dash::SHOPPING: items(); break;
    case dash::MORE: number(d.satellite); break;
    case dash::WEATHER: forecast(); break;
  }
  return s;
}

size_t hpDashDraw(const HpDash& d) {
  P = hpIsNight(d.minute) ? &NIGHT_COLORS : &DAY_COLORS;
  zones.clear();
  drawRect(0, 0, LCD_W, TABS_Y, P->bg);
  size_t page = 0;
  switch (d.tab) {
    case dash::HOME: home(d); break;
    case dash::AGENDA: page = agenda(d); break;
    case dash::ROUTINE: page = routine(d); break;
    case dash::SHOPPING: page = shopping(d); break;
    case dash::MORE: more(d); break;
    case dash::WEATHER: weather(d); break;
  }
  tabs(d.tab);
  return page;
}

HpHit hpDashHit(int x, int y) {
  // La dernière zone déclarée l'emporte.
  for (size_t i = zones.size(); i-- > 0;) {
    const Zone& z = zones[i];
    if (x >= z.x && x < z.x + z.w && y >= z.y && y < z.y + z.h) return z.hit;
  }
  return HpHit();
}
#endif
