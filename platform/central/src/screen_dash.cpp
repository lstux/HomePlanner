// Tableau de bord (320x240 ou 480x320, tactile) aux couleurs de l'application : cartes sur fond clair le jour, bleu nuit le soir.
// Les positions sont celles du 320x240, mises à l'échelle de l'écran (X, Y) ; les textes prennent la police du cran au-dessus.
#include "board_config.h"
#if HP_HAS_TOUCH && LCD_W > LCD_H
#include <string.h>
#include <algorithm>
#include "screen_common.h"
#include "screen_dash.h"

namespace {

constexpr int TABS_H = WIDE ? 56 : 44, TABS_Y = LCD_H - TABS_H;
constexpr int X(int v) { return SX(v); }
constexpr int Y(int v) { return v * TABS_Y / 196; }  // la partie au-dessus des onglets : 196 pixels sur 320x240
constexpr int BOX = WIDE ? 28 : 22;                   // case à cocher
constexpr int PAGER_H = WIDE ? 34 : 28, PAGER_Y = TABS_Y - PAGER_H - 3;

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
// Case à cocher : bord vert, coche quand c'est fait. Dessinée pour 22 pixels, étirée à BOX.
int boxed(int v) { return v * BOX / 22; }
void box(int x, int y, bool done, uint16_t bg) {
  drawRound(x, y, BOX, BOX, boxed(6), P->good, bg);
  if (done) {
    for (int i = 0; i < 5; ++i) drawRect(x + boxed(5 + i), y + boxed(9 + i), boxed(3), boxed(3), bg);
    for (int i = 0; i < 8; ++i) drawRect(x + boxed(9 + i), y + boxed(13 - i), boxed(3), boxed(3), bg);
  } else {
    drawRound(x + boxed(2), y + boxed(2), BOX - 2 * boxed(2), BOX - 2 * boxed(2), boxed(4), bg, P->good);
  }
}
// Début du texte d'une ligne à case à cocher.
constexpr int BOX_TEXT = X(7) + BOX + 6;

void tabs(dash::Tab current) {
  static const char* const names[] = {"Accueil", "Agenda", "Routine", "Courses", "Plus"};
  const HpImage* const icons[] = {&img_tab_home, &img_tab_agenda, &img_tab_check, &img_tab_cart, &img_tab_more};
  const int selected = current == dash::WEATHER ? dash::MORE : current;
  const int icon = WIDE ? 7 : 5, label = icon + (WIDE ? 24 : 22);
  drawRect(0, TABS_Y, LCD_W, TABS_H, P->card);
  drawRect(0, TABS_Y, LCD_W, 1, P->track);
  for (int i = 0; i < 5; ++i) {
    const int w = LCD_W / 5, x = i * w;
    const bool on = i == selected;
    const uint16_t bg = on ? P->nav : P->card, fg = on ? P->navText : P->muted;
    if (on) drawRect(x, TABS_Y, w, TABS_H, bg);
    drawMask(x + (w - 20) / 2, TABS_Y + icon, *icons[i], fg, bg);
    textMid(x, TABS_Y + label, w, names[i], F_TINY, fg, bg);
    zone(x, TABS_Y - 3, w, TABS_H + 3, ACT_TAB, i);
  }
}

void pager(size_t page, size_t pages) {
  if (pages < 2) return;
  const int y = PAGER_Y, side = X(62), arrow = y + (PAGER_H - F_MEDIUM.height) / 2 + 1;
  card(X(6), y, side, PAGER_H, P->card);
  card(LCD_W - X(6) - side, y, side, PAGER_H, P->card);
  textMid(X(6) + X(11), arrow, side - X(22), "‹", F_MEDIUM, P->text, P->card);
  textMid(LCD_W - X(6) - side + X(11), arrow, side - X(22), "›", F_MEDIUM, P->text, P->card);
  char text[24];
  snprintf(text, sizeof(text), "Page %u / %u", static_cast<unsigned>(page + 1), static_cast<unsigned>(pages));
  textMid(X(80), y + (PAGER_H - F_TINY.height) / 2, LCD_W - 2 * X(80), text, F_TINY, P->muted, P->bg);
  zone(0, y - 3, X(90), PAGER_H + 6, ACT_PAGE, static_cast<int>(page ? page - 1 : pages - 1));
  zone(LCD_W - X(90), y - 3, X(90), PAGER_H + 6, ACT_PAGE, static_cast<int>((page + 1) % pages));
}

const char* const kShortDays[] = {"dim.", "lun.", "mar.", "mer.", "jeu.", "ven.", "sam."};
const char* const kShortMonths[] = {"janv.", "févr.", "mars", "avr.", "mai", "juin", "juil.", "août", "sept.", "oct.", "nov.", "déc."};

void forecastHalf(int x, const char* label, hpui::Sky sky, int tmin, int tmax) {
  const int top = Y(4), height = Y(44);
  drawImage(x + 2, top + (height - 32) / 2, *miniSky(sky), HpDisc{0, 0, 0, P->card, P->card});
  textLeft(x + X(35), Y(10), X(60), label, F_TINY, P->muted, P->card);
  char text[20];
  snprintf(text, sizeof(text), "%d°/%d°", tmin, tmax);
  textLeft(x + X(35), Y(10) + F_TINY.height, X(61), text, F_SMALL, P->text, P->card);
}

// « 21,3° » (virgule française, signe devant le chiffre), puis « 48 % » et « 1012 hPa » s'ils sont connus.
void envText(const HpEnv& env, bool pressure, char* out, size_t size) {
  const int t = env.tenths < 0 ? -env.tenths : env.tenths;
  int n = snprintf(out, size, "%s%d,%d°", env.tenths < 0 ? "-" : "", t / 10, t % 10);
  if (env.humidity >= 0 && n > 0 && static_cast<size_t>(n) < size) n += snprintf(out + n, size - n, "  %d %%", env.humidity);
  if (pressure && env.pressure >= 0 && n > 0 && static_cast<size_t>(n) < size) snprintf(out + n, size - n, "  %d hPa", env.pressure);
}

void indoorHalf(int x, const HpEnv& env) {
  textLeft(x + X(8), Y(10), X(90), "Maison", F_TINY, P->muted, P->card);
  char text[40];
  envText(env, false, text, sizeof(text));
  textLeft(x + X(8), Y(10) + F_TINY.height, X(137), text, F_SMALL, P->text, P->card);
}

// Pose de la mascotte de l'accueil : celle de l'étape à faire du premier enfant tant que sa routine est en cours et
// qu'il n'est pas en retard (comme la WebApp : seulement quand tout va bien), sinon celle qui dort la nuit.
hpui::Pose homePose(const HpDash& d, bool night) {
  if (d.live && !d.routine.columns.empty()) {
    const dash::Column& c = d.routine.columns[0];
    if (c.tone != 2)
      for (const dash::Step& s : c.steps)
        if (s.next) return hpui::poseOfStep(s.id);
    return hpui::POSE_NONE;
  }
  return night ? hpui::POSE_SLEEP : hpui::POSE_NONE;
}
bool isNight(const HpDash& d) { return d.minute >= 0 && (d.minute >= 21 * 60 || d.minute < 5 * 60); }
// 128 px (écrans larges) ou 96 px (colonne de 118 px de la T-HMI).
const HpImage& homePoseImage(bool rabbit, hpui::Pose pose, bool big) {
  static const HpImage* const pictures[2][2][6] = {
      {{&img_fox_wake_s, &img_fox_eat_s, &img_fox_teeth_s, &img_fox_bath_s, &img_fox_pyjama_s, &img_fox_sleep_s},
       {&img_fox_wake, &img_fox_eat, &img_fox_teeth, &img_fox_bath, &img_fox_pyjama, &img_fox_sleep}},
      {{&img_rabbit_wake_s, &img_rabbit_eat_s, &img_rabbit_teeth_s, &img_rabbit_bath_s, &img_rabbit_pyjama_s, &img_rabbit_sleep_s},
       {&img_rabbit_wake, &img_rabbit_eat, &img_rabbit_teeth, &img_rabbit_bath, &img_rabbit_pyjama, &img_rabbit_sleep}}};
  return *pictures[rabbit][big][pose - 1];
}

void home(const HpDash& d) {
  // Colonne de gauche : l'heure, la date et la mascotte du moment.
  const bool night = isNight(d);
  const bool afternoon = d.minute >= 11 * 60 && d.minute < 17 * 60;
  const int column = X(118);
  char text[40];
  if (d.minute >= 0) {
    clockText(text, sizeof(text), d.minute);
    textMid(0, Y(8), column, text, F_DIGITS, P->text, P->bg);
    snprintf(text, sizeof(text), "%s %d %s", kShortDays[d.weekday % 7], d.day, kShortMonths[(d.month + 11) % 12]);
    textMid(0, Y(42), column, text, F_SMALL, P->muted, P->bg);
  } else {
    textMid(0, Y(14), column, "Home", F_LARGE, P->text, P->bg);
  }
  const bool rabbit = night || afternoon;
  const int helloY = WIDE ? TABS_Y - F_TINY.height - 4 : 172;
  const hpui::Pose pose = homePose(d, night);
  if (pose != hpui::POSE_NONE) {
    const HpImage& image = homePoseImage(rabbit, pose, WIDE);
    if (WIDE) drawImage((column - image.w) / 2, helloY - 4 - image.h, image, HpDisc{0, 0, 0, P->bg, P->bg});
    else drawImage(11, 68, image, HpDisc{0, 0, 0, P->bg, P->bg});
  } else if (WIDE) {
    drawImage((column - 150) / 2, helloY - 154, mascot(rabbit, hpui::CONTENT), HpDisc{0, 0, 0, P->bg, P->bg});
  } else {
    drawImage(11, 68, rabbit ? img_rabbit_small : img_fox_small, HpDisc{0, 0, 0, P->bg, P->bg});
  }
  const char* hello = d.minute < 0 ? "Bonjour !" : night ? "Bonne nuit" : d.minute < 11 * 60 ? "Bonjour !" : afternoon ? "Bel après-midi !" : "Bonne soirée !";
  textMid(0, helloY, column, hello, F_TINY, P->text, P->bg);

  // Météo d'aujourd'hui et de demain.
  const int right = X(120), cardW = X(196);
  card(right, Y(4), cardW, Y(44), P->card);
  // Sur les grands écrans, la maison prend la place de « Demain » (qui reste dans l'onglet Météo).
  const bool indoor = WIDE && d.env.known;
  if (d.weather.known) {
    forecastHalf(right, "Auj.", d.weather.sky, d.weather.tmin, d.weather.tmax);
    if (indoor) indoorHalf(X(218), d.env);
    else if (d.weather.next) forecastHalf(X(218), "Demain", d.weather.next_sky, d.weather.next_tmin, d.weather.next_tmax);
    zone(right, Y(4), cardW, Y(44), ACT_TAB, dash::WEATHER);
  } else if (indoor) {
    indoorHalf(right, d.env);
    zone(right, Y(4), cardW, Y(44), ACT_TAB, dash::WEATHER);
  } else {
    textMid(X(124), Y(18), X(188), "Météo indisponible", F_TINY, P->muted, P->card);
  }

  // Les prochains événements.
  card(right, Y(52), cardW, Y(90), P->card);
  const int rowH = F_SMALL.height + 1, limit = Y(141);
  int y = Y(54);
  for (const dash::Day& day : d.agenda) {
    if (y + F_TINY.height + rowH + 1 > limit) break;
    textLeft(X(126), y, X(184), day.label, F_TINY, P->muted, P->card);
    y += F_TINY.height;
    for (const dash::Event& e : day.events) {
      if (y + rowH > limit) break;
      const uint16_t color = rgb(e.color);
      drawRound(X(124), y, X(188), rowH, 5, color, P->card);
      textLeft(X(129), y, X(179), e.when.empty() ? e.title : e.when + " " + e.title, F_SMALL, INK, color);
      y += rowH + 2;
    }
  }
  if (d.agenda.empty()) textMid(X(124), Y(88), X(188), "Rien de prévu", F_SMALL, P->muted, P->card);
  zone(right, Y(52), cardW, Y(90), ACT_TAB, dash::AGENDA);

  // En bas : les poubelles à sortir, sinon les courses.
  const int low = Y(146), lowH = Y(46);
  if (d.bins != BINS_NONE) {
    const bool done = d.bins == BINS_DONE;
    const uint16_t bg = done ? P->goodBg : P->warnBg, color = done ? P->good : P->warn;
    card(right, low, cardW, lowH, bg);
    drawBin(X(128), low + (lowH - 24) / 2, color, bg);
    textLeft(X(158), Y(149), X(154), done ? "Poubelles sorties" : d.binsWhen + " : " + d.binsNames, F_SMALL, P->text, bg);
    textLeft(X(158), Y(149) + F_SMALL.height + 2, X(154), done ? "Toucher pour annuler" : "Toucher quand c'est fait", F_TINY, color, bg);
    zone(right - 4, low - 3, cardW + 8, lowH + 4, ACT_BINS);
  } else {
    card(right, low, cardW, lowH, P->card);
    size_t left = 0;
    std::string names;
    for (const dash::Item& i : d.shopping)
      if (!i.done) {
        ++left;
        names += (names.empty() ? "" : ", ") + i.name;
      }
    drawMask(X(128), low + (lowH - 20) / 2, img_tab_cart, P->good, P->card);
    char count[40];
    if (left) snprintf(count, sizeof(count), left > 1 ? "%u articles à acheter" : "%u article à acheter", static_cast<unsigned>(left));
    else snprintf(count, sizeof(count), "Courses : rien");
    textLeft(X(156), left ? Y(149) : low + (lowH - F_SMALL.height) / 2, X(156), count, F_SMALL, P->text, P->card);
    if (left) textLeft(X(156), Y(149) + F_SMALL.height + 2, X(156), names, F_TINY, P->muted, P->card);
    zone(right, low, cardW, lowH, ACT_TAB, dash::SHOPPING);
  }
}

size_t agenda(const HpDash& d) {
  struct Row {
    const dash::Day* day;
    const dash::Event* event;  // nul : titre du jour
  };
  const int rowH = F_SMALL.height + 4, step = rowH + 3, titleH = F_TINY.height + 2;
  // Découpage en pages ; une page qui commence au milieu d'un jour répète son titre.
  const auto paginate = [&](int height) {
    std::vector<std::vector<Row>> pages(1);
    int y = 0;
    for (const dash::Day& day : d.agenda) {
      bool titled = false;
      for (const dash::Event& e : day.events) {
        const int need = step + (titled ? 0 : titleH);
        if (y + need > height) {
          pages.push_back({});
          y = 0;
          titled = false;
        }
        if (!titled) {
          pages.back().push_back({&day, nullptr});
          y += titleH;
          titled = true;
        }
        pages.back().push_back({&day, &e});
        y += step;
      }
    }
    return pages;
  };
  auto pages = paginate(TABS_Y - 6);
  if (pages.size() > 1) pages = paginate(PAGER_Y - 7);
  const size_t page = std::min(d.page, pages.size() - 1);
  if (d.agenda.empty()) {
    drawImage((LCD_W - 96) / 2, Y(30), img_fox_small, HpDisc{0, 0, 0, P->bg, P->bg});
    textMid(0, Y(140), LCD_W, "Rien de prévu ces jours-ci", F_SMALL, P->muted, P->bg);
    return 0;
  }
  int y = 3;
  for (const Row& row : pages[page]) {
    if (!row.event) {
      textLeft(X(8), y, X(300), row.day->label, F_TINY, P->muted, P->bg);
      y += titleH;
      continue;
    }
    const uint16_t color = rgb(row.event->color);
    drawRound(X(6), y, X(308), rowH, 7, color, P->bg);
    textLeft(X(13), y + 2, X(294), row.event->when.empty() ? row.event->title : row.event->when + "  " + row.event->title, F_SMALL, INK, color);
    y += step;
  }
  pager(page, pages.size());
  return page;
}

size_t routine(const HpDash& d) {
  const std::vector<dash::Column>& columns = d.routine.columns;
  if (columns.empty()) {
    drawImage((LCD_W - 96) / 2, Y(30), img_fox_small, HpDisc{0, 0, 0, P->bg, P->bg});
    textMid(0, Y(140), LCD_W, "Aucune routine pour l'instant", F_SMALL, P->muted, P->bg);
    return 0;
  }
  const size_t pages = (columns.size() + 1) / 2, page = std::min(d.page, pages - 1);
  // En-tête : les autres enfants à gauche, les poubelles à droite, le titre entre les deux.
  const int top = F_TINY.height + 6, pill = F_TINY.height + 3;
  const int left = pages > 1 ? X(80) : X(4), right = d.bins != BINS_NONE ? X(230) : X(316);
  if (pages > 1) {
    drawRound(X(4), 1, X(72), pill, 8, P->card, P->bg);
    textMid(X(12), 2, X(56), "Suite ›", F_TINY, P->text, P->card);
    zone(0, 0, X(80), pill + 10, ACT_PAGE, static_cast<int>((page + 1) % pages));
  }
  textMid(left, 2, right - left, d.routine.title, F_TINY, P->muted, P->bg);
  if (d.bins != BINS_NONE) {
    const bool done = d.bins == BINS_DONE;
    const uint16_t bg = done ? P->goodBg : P->warnBg;
    drawRound(X(234), 1, X(82), pill, 8, bg, P->bg);
    textMid(X(242), 2, X(66), done ? "Sorties" : "Poubelles", F_TINY, done ? P->good : P->warn, bg);
    zone(X(228), 0, X(92), pill + 10, ACT_BINS);
  }
  const size_t shown = std::min<size_t>(2, columns.size() - page * 2);
  const int width = columns.size() == 1 ? X(308) : X(151);
  const int gaugeY = top + F_SMALL.height + 2, firstRow = gaugeY + 10;
  const int rowStep = WIDE ? (TABS_Y - firstRow - 2) / 3 : 47, rowH = rowStep - 3;
  for (size_t k = 0; k < shown; ++k) {
    const size_t index = page * 2 + k;
    const dash::Column& c = columns[index];
    const int x = X(6) + static_cast<int>(k) * X(157);
    const uint16_t tone = c.tone == 0 ? P->good : c.tone == 1 ? P->warn : P->late;
    const int gaugeW = X(76);
    textLeft(x + 2, top, d.live ? width - gaugeW : width - 4, c.name, F_SMALL, P->text, P->bg);
    if (d.live) {
      const int w = std::min(textWidth(c.gauge.c_str(), F_TINY), gaugeW - 4);
      textLeft(x + width - w - 2, top + 3, w, c.gauge, F_TINY, tone, P->bg);
      drawRound(x, gaugeY, width, 6, 3, P->track, P->bg);
      const int middle = x + width / 2, length = c.percent * (width / 2) / 100;
      if (length) drawRect(length < 0 ? middle + length : middle, gaugeY, length < 0 ? -length : length, 6, tone);
      drawRect(middle - 1, gaugeY - 2, 2, 10, P->text);
    }
    int y = firstRow;
    for (size_t i = c.first; i < c.steps.size() && i < c.first + 3; ++i) {
      const dash::Step& s = c.steps[i];
      const uint16_t bg = s.done ? P->goodBg : P->card;
      if (s.next) {
        card(x, y, width, rowH, P->next);
        drawRound(x + 3, y + 3, width - 6, rowH - 6, 6, bg, P->next);
      } else {
        card(x, y, width, rowH, bg);
      }
      box(x + X(7), y + (rowH - BOX) / 2, s.done, bg);
      textLeft(x + BOX_TEXT, y + (rowH - F_SMALL.height) / 2, width - BOX_TEXT - 5, s.label, F_SMALL, s.done ? P->muted : P->text, bg);
      zone(x, y, width, rowH + 2, ACT_STEP, static_cast<int>(index), static_cast<int>(i));
      y += rowStep;
    }
  }
  return page;
}

size_t shopping(const HpDash& d) {
  if (d.shopping.empty()) {
    drawImage((LCD_W - 96) / 2, Y(30), img_rabbit_small, HpDisc{0, 0, 0, P->bg, P->bg});
    textMid(0, Y(140), LCD_W, "La liste est vide", F_SMALL, P->muted, P->bg);
    return 0;
  }
  const bool paged = d.shopping.size() > 8;
  const size_t per = paged ? 6 : 8, pages = (d.shopping.size() + per - 1) / per, page = std::min(d.page, pages - 1);
  const int rows = paged ? 3 : 4, space = paged ? PAGER_Y - 2 : TABS_Y;
  const int height = (space - 4) / rows - 4;
  for (size_t k = 0; k < per && page * per + k < d.shopping.size(); ++k) {
    const size_t index = page * per + k;
    const dash::Item& item = d.shopping[index];
    const int x = X(6) + static_cast<int>(k % 2) * X(157), y = 4 + static_cast<int>(k / 2) * (height + 4);
    const uint16_t bg = item.done ? P->goodBg : P->card;
    card(x, y, X(151), height, bg);
    box(x + X(7), y + (height - BOX) / 2, item.done, bg);
    textLeft(x + BOX_TEXT, y + (height - F_SMALL.height) / 2, X(151) - BOX_TEXT - 5, item.name, F_SMALL, item.done ? P->muted : P->text, bg);
    zone(x, y, X(154), height + 3, ACT_ITEM, static_cast<int>(index));
  }
  pager(page, pages);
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
    const int x = X(8) + static_cast<int>(i % 2) * X(156), y = Y(10) + static_cast<int>(i / 2) * Y(92);
    card(x, y, X(148), Y(84), P->card);
    textMid(x + 4, y + (Y(84) - F_SMALL.height) / 2, X(140), choices[i].label, F_SMALL, P->text, P->card);
    zone(x, y, X(148), Y(84), choices[i].action, choices[i].arg);
  }
}

void weather(const HpDash& d) {
  // La maison, mesurée par la centrale, sous la météo (ou seule si la météo manque).
  char indoor[48] = "";
  if (d.env.known) {
    char reading[40];
    envText(d.env, true, reading, sizeof(reading));
    snprintf(indoor, sizeof(indoor), "Maison  %s", reading);
  }
  if (!d.weather.known) {
    textMid(0, Y(80), LCD_W, "Météo indisponible", F_MEDIUM, P->muted, P->bg);
    textMid(0, Y(112), LCD_W, "Choisis la ville dans l'application", F_SMALL, P->muted, P->bg);
    if (indoor[0]) textMid(0, Y(160), LCD_W, indoor, F_MEDIUM, P->text, P->bg);
    return;
  }
  const int halves = d.weather.next ? 2 : 1;
  for (int i = 0; i < halves; ++i) {
    const int w = LCD_W / halves, x = i * w;
    textMid(x, Y(12), w, i ? "Demain" : "Aujourd'hui", F_MEDIUM, P->text, P->bg);
    drawImage(x + (w - 120) / 2, Y(40), skyIcon(i ? d.weather.next_sky : d.weather.sky), HpDisc{0, 0, 0, P->bg, P->bg});
    char text[20];
    snprintf(text, sizeof(text), "%d° / %d°", i ? d.weather.next_tmin : d.weather.tmin, i ? d.weather.next_tmax : d.weather.tmax);
    textMid(x, Y(164 - (indoor[0] ? 18 : 0)), w, text, F_MEDIUM, P->text, P->bg);
  }
  if (indoor[0]) textMid(0, Y(173), LCD_W, indoor, F_SMALL, P->muted, P->bg);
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
  const auto env = [&] {
    number(d.env.known);
    if (d.env.known) for (int v : {d.env.tenths, d.env.humidity, d.env.pressure}) number(v);
  };
  switch (d.tab) {
    case dash::HOME:
      number(d.minute);
      number(d.day);
      number(homePose(d, isNight(d)));
      env();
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
    case dash::WEATHER: forecast(); env(); break;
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
