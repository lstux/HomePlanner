// Tableau de bord (320x240 ou 480x320, tactile) aux couleurs de l'application : cartes sur fond clair le jour, bleu nuit le soir.
// Les positions sont celles du 320x240, mises à l'échelle de l'écran (X, Y) ; les textes prennent la police du cran au-dessus.
#include "board_config.h"
#if HP_HAS_TOUCH && LCD_W > LCD_H
#include <string.h>
#include <algorithm>
#include "screen_common.h"
#include "screen_dash.h"
#if LCD_W >= 400
#include "images_wide.h"
#endif

namespace {

constexpr int TABS_H = HD ? 62 : WIDE ? 56 : 44, TABS_Y = LCD_H - TABS_H;
constexpr int X(int v) { return SX(v); }
constexpr int Y(int v) { return v * TABS_Y / 196; }  // la partie au-dessus des onglets : 196 pixels sur 320x240
constexpr int BOX = HD ? 36 : WIDE ? 28 : 22;                   // case à cocher
constexpr int PAGER_H = HD ? 50 : WIDE ? 34 : 28, PAGER_Y = TABS_Y - PAGER_H - 3;

struct Palette {
  uint16_t bg, card, text, muted, nav, navText, good, goodBg, warn, warnBg, late, track, next;
};
const Palette DAY_COLORS = {RGB(243, 245, 239), RGB(255, 255, 255), RGB(36, 59, 53), RGB(95, 114, 106), RGB(36, 59, 53),
                            RGB(255, 255, 255), RGB(47, 107, 69), RGB(232, 243, 230), RGB(168, 108, 0), RGB(253, 238, 196),
                            RGB(178, 60, 28), RGB(214, 224, 212), RGB(242, 140, 40)};
const Palette NIGHT_COLORS = {RGB(32, 43, 79), RGB(48, 61, 104), RGB(240, 236, 246), RGB(180, 189, 224), RGB(120, 138, 200),
                              RGB(255, 255, 255), RGB(112, 228, 152), RGB(40, 82, 86), RGB(255, 216, 96), RGB(92, 76, 52),
                              RGB(255, 148, 116), RGB(76, 90, 138), RGB(255, 168, 80)};
// E-paper (16 gris) : tout le texte en noir sur blanc, cartes blanches cerclées de noir (card), un gris clair seulement pour
// ce qui est fait ou à faire tout de suite ; pas de nuit ni de fond qui suit l'heure.
[[maybe_unused]] const Palette PAPER_COLORS = {RGB(255, 255, 255), RGB(255, 255, 255), RGB(0, 0, 0), RGB(0, 0, 0), RGB(0, 0, 0),
                                               RGB(255, 255, 255), RGB(0, 0, 0), RGB(224, 224, 224), RGB(0, 0, 0), RGB(212, 212, 212),
                                               RGB(0, 0, 0), RGB(150, 150, 150), RGB(0, 0, 0)};
const Palette* P = &DAY_COLORS;
Palette live;           // palette du moment : celle du jour ou de la nuit, avec un fond qui suit l'heure et le ciel
bool nightNow = false;  // la palette de nuit est active
const uint16_t INK = RGB(36, 59, 53);  // texte sur les couleurs pastel de l'agenda


// ---------- Fond qui suit l'heure et le ciel ----------
struct Rgb {
  int r, g, b;
};
Rgb mixRgb(Rgb a, Rgb b, int percent) {  // percent % de b
  return {a.r + (b.r - a.r) * percent / 100, a.g + (b.g - a.g) * percent / 100, a.b + (b.b - a.b) * percent / 100};
}
// Couleur du fond pour cette minute (0 = minuit) : le jour va de l'aurore pêche au crépuscule rose en passant par un ciel clair,
// la nuit d'un indigo profond à l'aube violette ; la palette de nuit s'applique de 20 h à 7 h (gfx.h).
Rgb timeTint(int minute) {
  struct Key {
    int minute;
    Rgb color;
  };
  static const Key day[] = {{7 * 60, {250, 233, 221}}, {9 * 60, {240, 246, 236}}, {12 * 60, {226, 240, 250}},
                            {16 * 60, {244, 240, 226}}, {19 * 60, {250, 226, 212}}, {HP_NIGHT_FROM, {248, 214, 204}}};
  static const Key night[] = {{HP_NIGHT_FROM, {58, 52, 100}}, {22 * 60, {36, 44, 84}}, {24 * 60, {24, 32, 66}},
                              {24 * 60 + 4 * 60, {30, 38, 78}}, {24 * 60 + HP_NIGHT_TO, {74, 62, 104}}};
  const bool isNight = hpIsNight(minute);
  const Key* keys = isNight ? night : day;
  const size_t count = isNight ? sizeof(night) / sizeof(night[0]) : sizeof(day) / sizeof(day[0]);
  const int at = isNight && minute < HP_NIGHT_TO ? minute + 24 * 60 : minute;
  if (at <= keys[0].minute) return keys[0].color;
  for (size_t i = 1; i < count; ++i)
    if (at <= keys[i].minute) return mixRgb(keys[i - 1].color, keys[i].color, (at - keys[i - 1].minute) * 100 / (keys[i].minute - keys[i - 1].minute));
  return keys[count - 1].color;
}
// Le ciel ternit le fond : gris bleuté sous la pluie, sombre pendant l'orage, blanc bleuté pour la neige.
[[maybe_unused]] uint16_t liveBackground(int minute, bool skyKnown, hpui::Sky sky) {
  const Rgb base = minute < 0 ? Rgb{243, 245, 239} : timeTint(minute);
  if (!skyKnown) return RGB(base.r, base.g, base.b);
  static const int weight[] = {0, 20, 45, 55, 60, 50, 70};
  static const Rgb dayTone[] = {{255, 255, 255}, {236, 240, 244}, {218, 224, 230}, {222, 224, 226}, {196, 210, 226}, {238, 243, 250}, {188, 188, 208}};
  static const Rgb nightTone[] = {{32, 43, 79}, {36, 46, 82}, {40, 48, 78}, {42, 48, 74}, {30, 46, 82}, {54, 64, 100}, {30, 30, 58}};
  const Rgb mixed = mixRgb(base, (minute >= 0 && hpIsNight(minute) ? nightTone : dayTone)[sky], weight[sky]);
  return RGB(mixed.r, mixed.g, mixed.b);
}
// Résumé du fond pour la signature : l'écran est redessiné quand il change (toutes les 10 minutes au plus).
int backgroundKey(const HpDash& d) { return (d.minute < 0 ? -1 : d.minute / 10) * 8 + (d.weather.known ? static_cast<int>(d.weather.sky) : 7); }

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
void card(int x, int y, int w, int h, uint16_t color) {
#ifdef HP_EPAPER
  // Contour noir de 2 pixels : sans couleurs, c'est lui qui sépare les cartes du fond blanc.
  drawRound(x, y, w, h, 9, P->text, P->bg);
  drawRound(x + 2, y + 2, w - 4, h - 4, 7, color, P->text);
#else
  drawRound(x, y, w, h, 9, color, P->bg);
#endif
}
// Liseré de couleur sur le bord gauche d'une carte : un repère de ce qu'elle montre.
void accent(int x, int y, int h, uint16_t color) { drawRect(x, y + 7, HD ? 6 : X(4) > 3 ? X(4) : 3, h - 14, color); }
uint16_t skyTint(hpui::Sky sky);
uint16_t rainColor();
const char* skyWord(hpui::Sky sky);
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
  struct Entry {
    dash::Tab tab;
    const char* name;
    const HpImage* icon;
  };
  static const Entry entries[] = {{dash::HOME, "Accueil", &img_tab_home},   {dash::WEATHER, "Météo", &img_tab_weather},
                                  {dash::AGENDA, "Agenda", &img_tab_agenda}, {dash::ROUTINE, "Routine", &img_tab_check},
                                  {dash::SHOPPING, "Courses", &img_tab_cart}, {dash::TODO, "À faire", &img_tab_todo},
                                  {dash::MORE, "Plus", &img_tab_more}};
  constexpr int COUNT = 7;
  // Sept onglets : sur 320 pixels, seul le nom de l'onglet affiché tient sous son icône (il peut dépasser sur les côtés,
  // les voisins n'ont pas de texte).
  const int icon = HD ? 8 : WIDE ? 7 : 4, label = icon + (HD ? 26 : WIDE ? 24 : 21);
  drawRect(0, TABS_Y, LCD_W, TABS_H, P->card);
  drawRect(0, TABS_Y, LCD_W, 1, P->track);
  for (int i = 0; i < COUNT; ++i) {
    const int w = LCD_W / COUNT, x = i * w + (i == COUNT - 1 ? LCD_W - COUNT * w : 0), cell = i == COUNT - 1 ? LCD_W - x : w;
    const bool on = entries[i].tab == current;
    const uint16_t bg = on ? P->nav : P->card, fg = on ? P->navText : P->muted;
    if (on) drawRect(x, TABS_Y, cell, TABS_H, bg);
    drawMask(x + (cell - 20) / 2, TABS_Y + icon, *entries[i].icon, fg, bg);
    if (WIDE) textMid(x, TABS_Y + label, cell, entries[i].name, F_TINY, fg, bg);
    else if (on) {
      const int wide = std::min(LCD_W, textWidth(entries[i].name, F_TINY) + 8);
      const int left = std::max(0, std::min(LCD_W - wide, x + cell / 2 - wide / 2));
      drawTextIn(left, wide, TABS_Y + label, entries[i].name, F_TINY, fg, bg);
    }
    zone(x, TABS_Y - 3, cell, TABS_H + 3, ACT_TAB, entries[i].tab);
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

#if LCD_W >= 900
void homeHd(const HpDash& d);
size_t agendaHd(const HpDash& d);
size_t weatherHd(const HpDash& d);
#endif

const char* const kShortDays[] = {"dim.", "lun.", "mar.", "mer.", "jeu.", "ven.", "sam."};
const char* const kShortMonths[] = {"janv.", "févr.", "mars", "avr.", "mai", "juin", "juil.", "août", "sept.", "oct.", "nov.", "déc."};

void forecastHalf(int x, const char* label, hpui::Sky sky, int tmin, int tmax) {
  const int top = Y(4), height = Y(44);
  drawDisc(HpDisc{x + 8 + 16, top + height / 2, 19, skyTint(sky), P->card});
  drawImage(x + 8, top + (height - 32) / 2, *miniSky(sky), HpDisc{0, 0, 0, skyTint(sky), skyTint(sky)});
  textLeft(x + X(38), Y(10), X(58), label, F_TINY, P->muted, P->card);
  char text[20];
  snprintf(text, sizeof(text), "%d°/%d°", tmin, tmax);
  textLeft(x + X(38), Y(10) + F_TINY.height, X(58), text, F_SMALL, P->text, P->card);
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
    for (const dash::Column& c : d.routine.columns)
      for (const dash::Step& s : c.steps)
        if (s.next) return c.tone == 2 ? hpui::POSE_NONE : hpui::poseOfStep(s.id);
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

// La routine en cours : la première étape à faire (un enfant à la fois) et un gros bouton pour la valider.
bool activeStep(const HpDash& d, size_t& column, size_t& step) {
  if (!d.live) return false;
  for (size_t c = 0; c < d.routine.columns.size(); ++c)
    for (size_t i = 0; i < d.routine.columns[c].steps.size(); ++i)
      if (d.routine.columns[c].steps[i].next) {
        column = c;
        step = i;
        return true;
      }
  return false;
}
bool routineCard(const HpDash& d, int x, int y, int w, int h) {
  size_t ci = 0, si = 0;
  if (!activeStep(d, ci, si)) return false;
  const dash::Column& c = d.routine.columns[ci];
  const dash::Step& st = c.steps[si];
  const uint16_t tone = c.tone == 0 ? P->good : c.tone == 1 ? P->warn : P->late;
  const bool more = d.routine.columns.size() > 1;
  card(x, y, w, h, P->card);
  accent(x, y, h, tone);
  const int pad = X(14), head = F_SMALL.height + 6, label = F_MEDIUM.height + 4, link = more ? F_TINY.height + 4 : 0;
  const int gaugeW = std::min(textWidth(c.gauge.c_str(), F_TINY), w / 3);
  textLeft(x + pad, y + 4, w - 2 * pad - gaugeW - 4, c.name, F_SMALL, P->text, P->card);
  if (gaugeW > 0) textLeft(x + w - pad - gaugeW, y + 7, gaugeW, c.gauge, F_TINY, tone, P->card);
  textMid(x + 4, y + head, w - 8, st.label, F_MEDIUM, P->text, P->card);
  const int btnH = std::max(30, std::min(WIDE ? 62 : 52, h - head - label - link - 14));
  const int btnY = y + h - link - btnH - 6;
  drawRound(x + pad, btnY, w - 2 * pad, btnH, 12, P->good, P->card);
  textMid(x + pad, btnY + (btnH - F_MEDIUM.height) / 2, w - 2 * pad, "Fait !", F_MEDIUM, nightNow ? INK : RGB(255, 255, 255), P->good);
  zone(x, btnY - 6, w, btnH + 8, ACT_STEP, static_cast<int>(ci), static_cast<int>(si));
  if (more) {
    textMid(x, y + h - F_TINY.height - 4, w, "Tous les enfants ›", F_TINY, P->muted, P->card);
    zone(x, y + h - link - 6, w, link + 6, ACT_TAB, dash::ROUTINE);
  }
  return true;
}

#if LCD_W >= 400
const HpImage& sky64(hpui::Sky sky) {
  static const HpImage* const pictures[] = {&img_sky64_sun, &img_sky64_partly, &img_sky64_cloud, &img_sky64_fog,
                                            &img_sky64_rain, &img_sky64_snow, &img_sky64_storm};
  return *pictures[sky];
}
// Une carte du bas : icône, titre et détail.
void summaryCard(int x, int y, int w, int h, uint16_t bg, uint16_t edge, const HpImage* icon, uint16_t iconColor, const std::string& title,
                 const std::string& detail, uint16_t detailColor) {
  card(x, y, w, h, bg);
  accent(x, y, h, edge);
  if (icon) drawMask(x + 12, y + (h - 20) / 2, *icon, iconColor, bg);
  const int tx = x + 38, tw = w - 44;
  const HpFont& titleFont = textWidth(title.c_str(), F_SMALL) > tw ? F_TINY : F_SMALL;
  if (detail.empty()) {
    textLeft(tx, y + (h - titleFont.height) / 2, tw, title, titleFont, P->text, bg);
  } else {
    textLeft(tx, y + 3 + (F_SMALL.height - titleFont.height) / 2, tw, title, titleFont, P->text, bg);
    textLeft(tx, y + 3 + F_SMALL.height, tw, detail, F_TINY, detailColor, bg);
  }
}
std::string openNames(const std::vector<dash::Item>& list, size_t& open) {
  std::string names;
  open = 0;
  for (const dash::Item& i : list)
    if (!i.done) {
      ++open;
      names += (names.empty() ? "" : ", ") + i.name;
    }
  return names;
}
// Partie droite de l'accueil de l'ONX3248G035, dessinée en 480x320 (et non agrandie depuis 320x240) : météo du moment avec
// grande icône, demain ou la maison, agenda, puis deux cartes (poubelles ou courses, et à faire).
void homeRightWide(const HpDash& d) {
  const int x = X(120), w = LCD_W - x - 8;
  // Météo.
  const int top = 6, h = 88, gap = 6;
  card(x, top, w, h, P->card);
  if (d.weather.known) {
    const hpui::Sky sky = d.outlook.known ? d.outlook.sky : d.weather.sky;
    accent(x, top, h, skyTint(sky));
    const int cx = x + 48, cy = top + h / 2;
    drawDisc(HpDisc{cx, cy, 37, skyTint(sky), P->card});
    drawImage(cx - 32, cy - 32, sky64(sky), HpDisc{0, 0, 0, skyTint(sky), skyTint(sky)});
    const int tx = cx + 44;
    char text[32];
    snprintf(text, sizeof(text), "%d°", d.outlook.known ? d.outlook.temp : d.weather.tmax);
    drawTextIn(tx, textWidth(text, F_LARGE) + 2, top + 6, text, F_LARGE, P->text, P->card);
    const int px = x + w - 100, info = px - 6 - tx;
    snprintf(text, sizeof(text), "%d° / %d°", d.weather.tmin, d.weather.tmax);
    textLeft(tx, top + 6 + F_LARGE.height, info, text, F_SMALL, P->text, P->card);
    const int pop = d.outlook.known && !d.outlook.days.empty() ? d.outlook.days[0].pop : -1;
    if (pop >= 30) {
      snprintf(text, sizeof(text), "Pluie %d %%", pop);
      textLeft(tx, top + 6 + F_LARGE.height + F_SMALL.height, info, text, F_TINY, rainColor(), P->card);
    } else {
      textLeft(tx, top + 6 + F_LARGE.height + F_SMALL.height, info, skyWord(sky), F_TINY, P->muted, P->card);
    }
    // À droite : la maison si un capteur la mesure, sinon demain.
    drawRect(px - 6, top + 12, 1, h - 24, P->track);
    if (d.env.known) {
      textLeft(px, top + 8, 100, "Maison", F_TINY, P->muted, P->card);
      const HpEnv temperatureOnly = {true, d.env.tenths, -1, -1};
      envText(temperatureOnly, false, text, sizeof(text));
      textLeft(px, top + 8 + F_TINY.height, 96, text, F_SMALL, P->text, P->card);
      text[0] = 0;
      if (d.env.humidity >= 0) snprintf(text, sizeof(text), "Humidité %d %%", d.env.humidity);
      textLeft(px, top + 8 + F_TINY.height + F_SMALL.height, 98, text, F_TINY, P->muted, P->card);
    } else if (d.weather.next) {
      textLeft(px, top + 8, 100, "Demain", F_TINY, P->muted, P->card);
      drawImage(px, top + 8 + F_TINY.height, *miniSky(d.weather.next_sky), HpDisc{0, 0, 0, P->card, P->card});
      snprintf(text, sizeof(text), "%d°/%d°", d.weather.next_tmin, d.weather.next_tmax);
      textLeft(px + 38, top + 8 + F_TINY.height + 6, 58, text, F_TINY, P->text, P->card);
    }
    zone(x, top, w, h, ACT_TAB, dash::WEATHER);
  } else {
    if (d.env.known) {
      char text[40];
      envText(d.env, true, text, sizeof(text));
      textLeft(x + 14, top + 8, w - 28, "Maison", F_TINY, P->muted, P->card);
      textLeft(x + 14, top + 8 + F_TINY.height, w - 28, text, F_MEDIUM, P->text, P->card);
      zone(x, top, w, h, ACT_TAB, dash::WEATHER);
    } else {
      textMid(x, top + (h - F_SMALL.height) / 2, w, "Météo indisponible", F_SMALL, P->muted, P->card);
    }
  }

  // Agenda (ou, pendant une routine, l'étape à valider).
  const int ay = top + h + gap, ah = 102;
  if (routineCard(d, x, ay, w, TABS_Y - ay - 4)) return;
  card(x, ay, w, ah, P->card);
  accent(x, ay, ah, P->next);
  const int rowH = F_SMALL.height + 2, limit = ay + ah - 4;
  int y = ay + 4;
  for (const dash::Day& day : d.agenda) {
    if (y + F_TINY.height + rowH > limit) break;
    textLeft(x + 14, y, w - 28, day.label, F_TINY, P->muted, P->card);
    y += F_TINY.height;
    for (const dash::Event& e : day.events) {
      if (y + rowH > limit) break;
      drawRound(x + 12, y, w - 22, rowH, 6, rgb(e.color), P->card);
      textLeft(x + 18, y + 1, w - 34, e.when.empty() ? e.title : e.when + "  " + e.title, F_SMALL, INK, rgb(e.color));
      y += rowH + 2;
    }
  }
  if (d.agenda.empty()) textMid(x, ay + (ah - F_SMALL.height) / 2, w, "Rien de prévu", F_SMALL, P->muted, P->card);
  zone(x, ay, w, ah, ACT_TAB, dash::AGENDA);

  // Du bas : poubelles ou courses, puis les tâches.
  const int by = ay + ah + gap, bh = TABS_Y - by - 4, half = (w - 6) / 2;
  if (d.bins != BINS_NONE) {
    const bool done = d.bins == BINS_DONE;
    const uint16_t bg = done ? P->goodBg : P->warnBg, color = done ? P->good : P->warn;
    card(x, by, half, bh, bg);
    accent(x, by, bh, color);
    drawBin(x + 14, by + (bh - 24) / 2, color, bg);
    textLeft(x + 44, by + 3, half - 50, done ? "Sorties" : d.binsWhen, F_SMALL, P->text, bg);
    textLeft(x + 44, by + 3 + F_SMALL.height, half - 50, done ? "Toucher : annuler" : d.binsNames, F_TINY, color, bg);
    zone(x - 2, by - 2, half + 4, bh + 4, ACT_BINS);
  } else {
    size_t open;
    const std::string names = openNames(d.shopping, open);
    char title[32];
    snprintf(title, sizeof(title), open ? (open > 1 ? "%u articles" : "%u article") : "Courses : rien", static_cast<unsigned>(open));
    summaryCard(x, by, half, bh, P->card, P->good, &img_tab_cart, P->good, title, names, P->muted);
    zone(x, by, half, bh, ACT_TAB, dash::SHOPPING);
  }
  size_t open;
  const std::string names = openNames(d.todo, open);
  char title[32];
  snprintf(title, sizeof(title), open ? (open > 1 ? "%u à faire" : "%u à faire") : "Rien à faire", static_cast<unsigned>(open));
  summaryCard(x + half + 6, by, half, bh, P->card, P->next, &img_tab_todo, P->next, title, names, P->muted);
  zone(x + half + 6, by, half, bh, ACT_TAB, dash::TODO);
}
#endif

void home(const HpDash& d) {
#if LCD_W >= 900
  homeHd(d);
  return;
#endif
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
  // Renard et hase en alternance, à chaque minute (l'accueil se redessine alors), routine et étape en cours comprises.
  const bool rabbit = d.minute >= 0 && d.minute % 2 == 1;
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
#if LCD_W >= 400
  homeRightWide(d);
  return;
#endif

  // Météo d'aujourd'hui et de demain.
  const int right = X(120), cardW = X(196);
  card(right, Y(4), cardW, Y(44), P->card);
  if (d.weather.known) accent(right, Y(4), Y(44), skyTint(d.weather.sky));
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

  if (routineCard(d, right, Y(52), cardW, Y(192) - Y(52))) return;

  // Les prochains événements.
  card(right, Y(52), cardW, Y(90), P->card);
  accent(right, Y(52), Y(90), P->next);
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
    accent(right, low, lowH, color);
    drawBin(X(128), low + (lowH - 24) / 2, color, bg);
    textLeft(X(158), Y(149), X(154), done ? "Poubelles sorties" : d.binsWhen + " : " + d.binsNames, F_SMALL, P->text, bg);
    textLeft(X(158), Y(149) + F_SMALL.height + 2, X(154), done ? "Toucher pour annuler" : "Toucher quand c'est fait", F_TINY, color, bg);
    zone(right - 4, low - 3, cardW + 8, lowH + 4, ACT_BINS);
  } else {
    card(right, low, cardW, lowH, P->card);
    accent(right, low, lowH, P->good);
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

#if LCD_W >= 400
// 480x320 : le jour à gauche (une seule fois par groupe), les rendez-vous à droite avec l'heure en premier.
[[maybe_unused]] size_t agendaWide(const HpDash& d) {
  struct Row {
    const dash::Day* day;
    const dash::Event* event;
    bool label;  // première ligne du jour sur la page
  };
  const int rowH = F_SMALL.height + 8, step = rowH + 4;
  const int labelW = 104, cardX = 6 + labelW + 6, cardW = LCD_W - cardX - 6;
  std::vector<Row> all;
  for (const dash::Day& day : d.agenda)
    for (const dash::Event& e : day.events) all.push_back({&day, &e, false});
  if (all.empty()) {
    drawImage((LCD_W - 96) / 2, 40, img_fox_small, HpDisc{0, 0, 0, P->bg, P->bg});
    textMid(0, 160, LCD_W, "Rien de prévu ces jours-ci", F_SMALL, P->muted, P->bg);
    return 0;
  }
  const size_t fit = std::max(1, (TABS_Y - 6) / step), perPage = all.size() > fit ? std::max(1, (PAGER_Y - 7) / step) : fit;
  const size_t pages = (all.size() + perPage - 1) / perPage, page = std::min(d.page, pages - 1);
  int y = 4;
  const dash::Day* last = nullptr;
  for (size_t i = page * perPage; i < all.size() && i < (page + 1) * perPage; ++i) {
    const Row& row = all[i];
    const uint16_t color = rgb(row.event->color);
    if (row.day != last) {
      const bool today = row.day->label == "Aujourd'hui";
      textLeft(8, y + (rowH - F_TINY.height) / 2, labelW - 4, row.day->label, F_TINY, today ? P->text : P->muted, P->bg);
      last = row.day;
    }
    drawRound(cardX, y, cardW, rowH, 8, color, P->bg);
    const int timeW = 62;
    if (!row.event->when.empty()) textLeft(cardX + 8, y + 4, timeW, row.event->when, F_SMALL, INK, color);
    const int skip = row.event->when.empty() ? 0 : timeW;
    textLeft(cardX + 8 + skip, y + 4, cardW - skip - 14, row.event->title, F_SMALL, INK, color);
    y += step;
  }
  pager(page, pages);
  return page;
}
#endif

size_t agenda(const HpDash& d) {
#if LCD_W >= 900
  return agendaHd(d);
#elif LCD_W >= 400
  return agendaWide(d);
#endif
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
    textMid(0, Y(140), LCD_W, d.routine.paused ? "Routines en pause" : "Aucune routine pour l'instant", F_SMALL, P->muted, P->bg);
    return 0;
  }
  const size_t per = HD ? 3 : 2;  // enfants par page
  const size_t pages = (columns.size() + per - 1) / per, page = std::min(d.page, pages - 1);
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
  const size_t shown = std::min<size_t>(per, columns.size() - page * per);
  const int across = static_cast<int>(std::min<size_t>(per, columns.size()));
  const int width = HD ? (LCD_W - 16 - (across - 1) * 10) / across : columns.size() == 1 ? X(308) : X(151);
  const int gaugeY = top + F_SMALL.height + 2, firstRow = gaugeY + 10;
  const int stepsShown = HD ? (TABS_Y - firstRow - 2) / 62 : WIDE ? 4 : 3;  // 480x320 : une étape de plus par enfant ; 960x540 : six
  const int rowStep = WIDE ? (TABS_Y - firstRow - 2) / stepsShown : 47, rowH = rowStep - 3;
  for (size_t k = 0; k < shown; ++k) {
    const size_t index = page * per + k;
    const dash::Column& c = columns[index];
    const int x = HD ? 8 + static_cast<int>(k) * (width + 10) : X(6) + static_cast<int>(k) * X(157);
    const uint16_t tone = c.tone == 0 ? P->good : c.tone == 1 ? P->warn : P->late;
    const int gaugeW = HD ? 160 : X(76);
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
    for (size_t i = c.first; i < c.steps.size() && i < c.first + static_cast<size_t>(stepsShown); ++i) {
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

// cols : 2 pour les articles (noms courts), 1 pour les tâches (phrases).
size_t itemList(const HpDash& d, const std::vector<dash::Item>& list, const char* empty, int cols) {
  if (list.empty()) {
    drawImage((LCD_W - 96) / 2, Y(30), img_rabbit_small, HpDisc{0, 0, 0, P->bg, P->bg});
    textMid(0, Y(140), LCD_W, empty, F_SMALL, P->muted, P->bg);
    return 0;
  }
  // 480x320 : cartes plus hautes, cinq rangées (quatre avec les pages) ; sinon quatre (ou trois).
  const int rowStep = HD ? 58 : 46;  // 960x540 : trois colonnes d'articles, deux de tâches, huit rangées
  const int fullRows = WIDE ? (TABS_Y - 4) / rowStep : 4, pagedRows = WIDE ? (PAGER_Y - 6) / rowStep : 3;
  const size_t full = static_cast<size_t>(fullRows * cols);
  const bool paged = list.size() > full;
  const size_t per = paged ? static_cast<size_t>(pagedRows * cols) : full, pages = (list.size() + per - 1) / per, page = std::min(d.page, pages - 1);
  const int rows = paged ? pagedRows : fullRows, space = paged ? PAGER_Y - 2 : TABS_Y;
  const int height = HD ? 52 : WIDE ? 42 : (space - 4) / rows - 4;
  const int gap = HD ? 10 : WIDE ? 6 : X(157) - X(151);
  const int cardW = cols == 1 ? LCD_W - 2 * X(6) : (LCD_W - 2 * X(6) - (cols - 1) * gap) / cols;
  const int ystep = WIDE ? rowStep : height + 4;
  for (size_t k = 0; k < per && page * per + k < list.size(); ++k) {
    const size_t index = page * per + k;
    const dash::Item& item = list[index];
    const int x = X(6) + static_cast<int>(k % cols) * (cardW + gap), y = 4 + static_cast<int>(k / cols) * ystep;
    const uint16_t bg = item.done ? P->goodBg : P->card;
    card(x, y, cardW, height, bg);
    accent(x, y, height, item.done ? P->good : P->next);
    box(x + X(7), y + (height - BOX) / 2, item.done, bg);
    textLeft(x + BOX_TEXT, y + (height - F_SMALL.height) / 2, cardW - BOX_TEXT - 5, item.name, F_SMALL, item.done ? P->muted : P->text, bg);
    zone(x, y, cardW + 3, height + 3, ACT_ITEM, static_cast<int>(index));
  }
  pager(page, pages);
  return page;
}

size_t shopping(const HpDash& d) { return itemList(d, d.shopping, "La liste est vide", HD ? 3 : 2); }
size_t todo(const HpDash& d) { return itemList(d, d.todo, "Rien à faire !", HD ? 2 : 1); }

void more(const HpDash& d) {
  struct Choice {
    const char* label;
    HpAction action;
    int arg;
  };
  std::vector<Choice> choices = {{"Infos réseau", ACT_INFO, 0}};
  if (!d.satellite) choices.push_back({"Code d'appairage", ACT_PAIR, 0});
  choices.push_back({"Éteindre l'écran", ACT_OFF, 0});
  for (size_t i = 0; i < choices.size(); ++i) {
    const int x = X(8) + static_cast<int>(i % 2) * X(156), y = Y(10) + static_cast<int>(i / 2) * Y(92);
    card(x, y, X(148), Y(84), P->card);
    textMid(x + 4, y + (Y(84) - F_SMALL.height) / 2, X(140), choices[i].label, F_SMALL, P->text, P->card);
    zone(x, y, X(148), Y(84), choices[i].action, choices[i].arg);
  }
}

size_t weatherBasic(const HpDash& d) {
  // La maison, mesurée par la centrale, sous la météo (ou seule si la météo manque).
  char indoor[48] = "";
  if (d.env.known) {
    char reading[40];
    envText(d.env, true, reading, sizeof(reading));
    snprintf(indoor, sizeof(indoor), "Maison  %s", reading);
  }
  if (!d.weather.known) {
    textMid(0, Y(80), LCD_W, "Météo indisponible", F_MEDIUM, P->muted, P->bg);
    textMid(0, Y(112), LCD_W, d.place ? "Pas de réponse du service météo" : "Choisis la ville dans l'application", F_SMALL, P->muted, P->bg);
    if (indoor[0]) textMid(0, Y(160), LCD_W, indoor, F_MEDIUM, P->text, P->bg);
    return 0;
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
  return 0;
}

// --- Météo détaillée : page 1 « maintenant et prochaines heures », page 2 « jours et détails ». ---
const char* skyWord(hpui::Sky sky) {
  static const char* const words[] = {"Ensoleillé", "Éclaircies", "Nuageux", "Brouillard", "Pluie", "Neige", "Orage"};
  return words[sky];
}
// Disque derrière l'icône : jaune au soleil, bleu sous la pluie… (sombre la nuit).
uint16_t skyTint(hpui::Sky sky) {
  static const uint16_t day[] = {RGB(255, 226, 140), RGB(255, 236, 176), RGB(222, 230, 238), RGB(226, 229, 231),
                                 RGB(190, 214, 244), RGB(228, 238, 250), RGB(214, 200, 236)};
  static const uint16_t night[] = {RGB(96, 92, 120), RGB(84, 92, 128), RGB(70, 84, 124), RGB(72, 86, 124),
                                   RGB(62, 92, 150), RGB(86, 104, 150), RGB(86, 74, 140)};
  return (nightNow ? night : day)[sky];
}
uint16_t rainColor() { return nightNow ? RGB(130, 178, 255) : RGB(48, 110, 196); }
// Barre de probabilité de pluie sous une colonne, puis le pourcentage.
void rainBar(int x, int y, int w, int pop, uint16_t bg, bool percent = true) {
  if (pop < 0) return;
  const int bar = std::max(3, WIDE ? 5 : 4);
  drawRound(x, y, w, bar, bar / 2, P->track, bg);
  if (pop > 0) drawRound(x, y, std::max(bar, w * std::min(pop, 100) / 100), bar, bar / 2, rainColor(), bg);
  if (!percent || pop < 10) return;
  char text[8];
  snprintf(text, sizeof(text), "%d %%", pop);
  textMid(x - 4, y + bar, w + 8, text, F_TINY, pop >= 30 ? rainColor() : P->muted, bg);
}
const char* windName(int degrees) {
  static const char* const names[] = {"N", "NE", "E", "SE", "S", "SO", "O", "NO"};
  return degrees < 0 ? "" : names[((degrees + 22) / 45) % 8];
}
std::string tenthsText(int tenths) {  // « 3,2 »
  char text[24];
  snprintf(text, sizeof(text), "%d,%d", tenths / 10, tenths % 10);
  return text;
}

[[maybe_unused]] void weatherNow(const HpDash& d, int bottom) {
  const hpui::Outlook& o = d.outlook;
  const int x = X(6), w = LCD_W - 2 * X(6), top = 4, h = Y(62);
  card(x, top, w, h, P->card);
  const int radius = std::min(h / 2 - 3, X(33)), cx = x + X(8) + radius, cy = top + h / 2;
  drawDisc(HpDisc{cx, cy, radius, skyTint(o.sky), P->card});
  const HpImage& icon = *miniSky(o.sky);
  drawImage(cx - icon.w / 2, cy - icon.h / 2, icon, HpDisc{0, 0, 0, skyTint(o.sky), skyTint(o.sky)});
  const int tx = cx + radius + X(12), tw = x + w - tx - 6;
  char text[48];
  snprintf(text, sizeof(text), "%d°", o.temp);
  const int line = top + 3;
  drawTextIn(tx, textWidth(text, F_MEDIUM) + 2, line, text, F_MEDIUM, P->text, P->card);
  textLeft(tx + textWidth(text, F_MEDIUM) + X(10), line + (F_MEDIUM.height - F_SMALL.height) / 2 + 1, tw - textWidth(text, F_MEDIUM) - X(10), skyWord(o.sky), F_SMALL, P->muted, P->card);
  int y = line + F_MEDIUM.height + 1;
  int n = snprintf(text, sizeof(text), "Ressenti %d°", o.feels);
  if (o.humidity >= 0) snprintf(text + n, sizeof(text) - n, "   Humidité %d %%", o.humidity);
  textLeft(tx, y, tw, text, F_TINY, P->text, P->card);
  y += F_TINY.height;
  n = 0;
  text[0] = 0;
  if (o.wind >= 0) n = snprintf(text, sizeof(text), "Vent %d km/h %s", o.wind, windName(o.direction));
  if (o.pressure >= 0 && n >= 0 && static_cast<size_t>(n) < sizeof(text)) snprintf(text + n, sizeof(text) - n, "%s%d hPa", n ? "   " : "", o.pressure);
  textLeft(tx, y, tw, text, F_TINY, P->muted, P->card);

  // Prochaines heures, de deux en deux.
  const int cols = WIDE ? 8 : 6, top2 = top + h + 4, h2 = bottom - top2;
  card(x, top2, w, h2, P->card);
  const int cw = w / cols;
  for (int i = 0; i < cols && static_cast<size_t>(2 * i) < o.hours.size(); ++i) {
    const hpui::HourFc& hr = o.hours[2 * i];
    const int cx0 = x + i * cw;
    char label[8];
    snprintf(label, sizeof(label), "%dh", hr.hour);
    int yy = top2 + 3;
    textMid(cx0, yy, cw, label, F_TINY, P->muted, P->card);
    yy += F_TINY.height;
    drawImage(cx0 + (cw - 32) / 2, yy, *miniSky(hr.sky), HpDisc{0, 0, 0, P->card, P->card});
    yy += 33;
    snprintf(label, sizeof(label), "%d°", hr.temp);
    textMid(cx0, yy, cw, label, F_SMALL, P->text, P->card);
    yy += F_SMALL.height + 1;
    rainBar(cx0 + 7, yy, cw - 14, hr.pop, P->card);
  }
}

[[maybe_unused]] void weatherDays(const HpDash& d, int bottom) {
  const hpui::Outlook& o = d.outlook;
  const int gap = X(4), x0 = X(6), cw = (LCD_W - 2 * x0 - 4 * gap) / 5, h = Y(100);
  static const char* const names[] = {"dim.", "lun.", "mar.", "mer.", "jeu.", "ven.", "sam."};
  for (size_t i = 0; i < 5 && i < o.days.size(); ++i) {
    const hpui::DayFc& day = o.days[i];
    const int x = x0 + static_cast<int>(i) * (cw + gap);
    card(x, 4, cw, h, i ? P->card : P->goodBg);
    const uint16_t bg = i ? P->card : P->goodBg;
    int y = 5;
    textMid(x, y, cw, i ? (day.weekday >= 0 ? names[day.weekday] : "") : "auj.", F_SMALL, P->text, bg);
    y += F_SMALL.height;
    drawImage(x + (cw - 32) / 2, y, *miniSky(day.sky), HpDisc{0, 0, 0, bg, bg});
    y += 33;
    char text[12];
    snprintf(text, sizeof(text), "%d°", day.tmax);
    textMid(x, y, cw, text, F_SMALL, P->text, bg);
    y += F_SMALL.height;
    snprintf(text, sizeof(text), "%d°", day.tmin);
    textMid(x, y, cw, text, F_TINY, P->muted, bg);
    y += F_TINY.height + 2;
    rainBar(x + 7, y, cw - 14, day.pop, bg, false);
  }
  // Détails d'aujourd'hui, et la maison.
  const int top = 4 + h + 4;
  card(x0, top, LCD_W - 2 * x0, bottom - top, P->card);
  const hpui::DayFc empty;
  const hpui::DayFc& t = o.days.empty() ? empty : o.days[0];
  int y = top + 3;
  const int tx = x0 + X(8), tw = LCD_W - 2 * x0 - X(16);
  char a[24], b[24], text[80];
  text[0] = 0;
  if (t.sunrise >= 0 && t.sunset >= 0) {
    clockText(a, sizeof(a), t.sunrise);
    clockText(b, sizeof(b), t.sunset);
    snprintf(text, sizeof(text), "Soleil %s - %s", a, b);
  }
  if (t.uv >= 0) {
    const size_t n = strlen(text);
    snprintf(text + n, sizeof(text) - n, "%sUV %d", n ? "    " : "", t.uv);
  }
  textLeft(tx, y, tw, text, F_TINY, P->text, P->card);
  y += F_TINY.height + 1;
  text[0] = 0;
  if (t.wind >= 0) snprintf(text, sizeof(text), "Vent max %d km/h", t.wind);
  if (t.rain_tenths >= 0) {
    const size_t n = strlen(text);
    snprintf(text + n, sizeof(text) - n, "%sPluie %s mm", n ? "    " : "", tenthsText(t.rain_tenths).c_str());
  }
  textLeft(tx, y, tw, text, F_TINY, P->text, P->card);
  y += F_TINY.height + 1;
  if (d.env.known) {
    char reading[40];
    envText(d.env, true, reading, sizeof(reading));
    snprintf(text, sizeof(text), "Maison  %s", reading);
    textLeft(tx, y, tw, text, F_TINY, P->muted, P->card);
  }
}

#if LCD_W >= 400
// 480x320, page 1 : le ciel en grand (icône 64) avec les mesures, puis huit créneaux de deux heures.
void weatherNowWide(const HpDash& d, int bottom) {
  const hpui::Outlook& o = d.outlook;
  const int x = 6, w = LCD_W - 12, top = 4, h = 98;
  card(x, top, w, h, P->card);
  const int radius = 40, cx = x + 12 + radius, cy = top + h / 2;
  drawDisc(HpDisc{cx, cy, radius, skyTint(o.sky), P->card});
  drawImage(cx - 32, cy - 32, sky64(o.sky), HpDisc{0, 0, 0, skyTint(o.sky), skyTint(o.sky)});
  const int tx = cx + radius + 14, tw = x + w - tx - 8;
  char text[64];
  snprintf(text, sizeof(text), "%d°", o.temp);
  const int tempW = textWidth(text, F_DIGITS);
  drawTextIn(tx, tempW + 2, top + 4, text, F_DIGITS, P->text, P->card);
  textLeft(tx + tempW + 12, top + 4 + (F_DIGITS.height - F_SMALL.height) / 2, tw - tempW - 12, skyWord(o.sky), F_SMALL, P->muted, P->card);
  int y = top + 4 + F_DIGITS.height + 1;
  int n = snprintf(text, sizeof(text), "Ressenti %d°", o.feels);
  if (o.humidity >= 0) snprintf(text + n, sizeof(text) - n, "   Humidité %d %%", o.humidity);
  textLeft(tx, y, tw, text, F_TINY, P->text, P->card);
  y += F_TINY.height;
  n = 0;
  text[0] = 0;
  if (o.wind >= 0) n = snprintf(text, sizeof(text), "Vent %d km/h %s", o.wind, windName(o.direction));
  if (o.pressure >= 0 && n >= 0 && static_cast<size_t>(n) < sizeof(text)) snprintf(text + n, sizeof(text) - n, "%s%d hPa", n ? "   " : "", o.pressure);
  textLeft(tx, y, tw, text, F_TINY, P->muted, P->card);

  const int top2 = top + h + 4, h2 = bottom - top2, cols = 8, cw = w / cols;
  card(x, top2, w, h2, P->card);
  for (int i = 0; i < cols && static_cast<size_t>(2 * i) < o.hours.size(); ++i) {
    const hpui::HourFc& hr = o.hours[2 * i];
    const int cx0 = x + i * cw;
    char label[8];
    snprintf(label, sizeof(label), "%dh", hr.hour);
    int yy = top2 + 5;
    textMid(cx0, yy, cw, label, F_TINY, P->muted, P->card);
    yy += F_TINY.height + 2;
    drawImage(cx0 + (cw - 32) / 2, yy, *miniSky(hr.sky), HpDisc{0, 0, 0, P->card, P->card});
    yy += 36;
    snprintf(label, sizeof(label), "%d°", hr.temp);
    textMid(cx0, yy, cw, label, F_SMALL, P->text, P->card);
    yy += F_SMALL.height + 4;
    rainBar(cx0 + 7, yy, cw - 14, hr.pop, P->card);
  }
}

// Page 2 : une ligne par jour (ciel, températures, pluie, vent), puis le détail d'aujourd'hui et la maison.
void weatherDaysWide(const HpDash& d, int bottom) {
  const hpui::Outlook& o = d.outlook;
  static const char* const names[] = {"dim.", "lun.", "mar.", "mer.", "jeu.", "ven.", "sam."};
  const int x = 6, w = LCD_W - 12, rowH = 32, step = 34;
  int y = 4;
  for (size_t i = 0; i < 5 && i < o.days.size(); ++i, y += step) {
    const hpui::DayFc& day = o.days[i];
    const uint16_t bg = i ? P->card : P->goodBg;
    card(x, y, w, rowH, bg);
    textLeft(x + 10, y + (rowH - F_SMALL.height) / 2, 64, i ? (day.weekday >= 0 ? names[day.weekday] : "") : "auj.", F_SMALL, P->text, bg);
    drawImage(x + 78, y, *miniSky(day.sky), HpDisc{0, 0, 0, bg, bg});
    char text[32];
    snprintf(text, sizeof(text), "%d°", day.tmax);
    textLeft(x + 120, y + (rowH - F_SMALL.height) / 2, 50, text, F_SMALL, P->text, bg);
    snprintf(text, sizeof(text), "%d°", day.tmin);
    textLeft(x + 172, y + (rowH - F_TINY.height) / 2, 44, text, F_TINY, P->muted, bg);
    rainBar(x + 216, y + rowH / 2 - 3, 60, day.pop, bg, false);
    text[0] = 0;
    if (day.pop >= 0) snprintf(text, sizeof(text), "%d %%", day.pop);
    if (day.rain_tenths > 0) {
      const size_t n = strlen(text);
      snprintf(text + n, sizeof(text) - n, "%s%smm", n ? " " : "", tenthsText(day.rain_tenths).c_str());
    }
    textLeft(x + 284, y + (rowH - F_TINY.height) / 2, 112, text, F_TINY, day.pop >= 30 ? rainColor() : P->muted, bg);
    if (day.wind >= 0) {
      snprintf(text, sizeof(text), "%d km/h", day.wind);
      textLeft(x + 398, y + (rowH - F_TINY.height) / 2, 66, text, F_TINY, P->muted, bg);
    }
  }
  const int top = y + 1;
  card(x, top, w, bottom - top, P->card);
  const hpui::DayFc empty;
  const hpui::DayFc& t = o.days.empty() ? empty : o.days[0];
  char a[24], b[24], text[96];
  text[0] = 0;
  if (t.sunrise >= 0 && t.sunset >= 0) {
    clockText(a, sizeof(a), t.sunrise);
    clockText(b, sizeof(b), t.sunset);
    snprintf(text, sizeof(text), "Soleil %s - %s", a, b);
  }
  if (t.uv >= 0) {
    const size_t n = strlen(text);
    snprintf(text + n, sizeof(text) - n, "%sUV %d", n ? "    " : "", t.uv);
  }
  int ty = top + 3;
  textLeft(x + 10, ty, w - 20, text, F_TINY, P->text, P->card);
  ty += F_TINY.height;
  if (d.env.known) {
    char reading[40];
    envText(d.env, true, reading, sizeof(reading));
    snprintf(text, sizeof(text), "Maison  %s", reading);
    textLeft(x + 10, ty, w - 20, text, F_TINY, P->muted, P->card);
  }
}
#endif

size_t weather(const HpDash& d) {
  if (!d.outlook.known || d.outlook.hours.empty() || d.outlook.days.empty()) return weatherBasic(d);
#if LCD_W >= 900
  return weatherHd(d);
#endif
  const size_t page = std::min<size_t>(d.page, 1);
  const int bottom = PAGER_Y - 2;
#if LCD_W >= 400
  if (page == 0) weatherNowWide(d, bottom);
  else weatherDaysWide(d, bottom);
#else
  if (page == 0) weatherNow(d, bottom);
  else weatherDays(d, bottom);
#endif
  pager(page, 2);
  return page;
}

#if LCD_W >= 900
#include "screen_dash_hd.h"
#endif

}  // namespace

std::string hpDashSignature(const HpDash& d) {
  std::string s;
  const auto number = [&](long value) { s += std::to_string(value) + "/"; };
  const auto word = [&](const std::string& value) { s += value + "\x1f"; };
  number(d.tab);
  number(d.page);
  number(backgroundKey(d));
  number(d.battery);
  number(d.place);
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
  const auto items = [&](const std::vector<dash::Item>& list) {
    for (const dash::Item& i : list) {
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
  const auto outlook = [&] {
    const hpui::Outlook& o = d.outlook;
    number(o.known);
    if (!o.known) return;
    for (int v : {o.temp, o.feels, o.humidity, o.pressure, o.wind, o.gust, o.direction, static_cast<int>(o.sky)}) number(v);
    for (const hpui::HourFc& h : o.hours) for (int v : {h.hour, h.temp, h.pop, static_cast<int>(h.sky)}) number(v);
    for (const hpui::DayFc& day : o.days)
      for (int v : {day.weekday, day.tmin, day.tmax, day.pop, day.rain_tenths, day.wind, day.uv, day.sunrise, day.sunset, static_cast<int>(day.sky)}) number(v);
  };
  const auto routineState = [&] {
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
      routineState();
      env();
      forecast();
      agendaDays();
      items(d.shopping);
      items(d.todo);
      if (HD) outlook();  // 960x540 : les jours suivants sont sur l'accueil
      if (d.outlook.known) for (int v : {d.outlook.temp, static_cast<int>(d.outlook.sky), d.outlook.days.empty() ? -1 : d.outlook.days[0].pop}) number(v);
      break;
    case dash::AGENDA: agendaDays(); break;
    case dash::ROUTINE: routineState(); break;
    case dash::SHOPPING: items(d.shopping); break;
    case dash::TODO: items(d.todo); break;
    case dash::MORE: number(d.satellite); break;
    case dash::WEATHER: forecast(); outlook(); env(); break;
  }
  return s;
}

size_t hpDashDraw(const HpDash& d) {
  nightNow = hpIsNight(d.minute);
#ifdef HP_EPAPER
  nightNow = false;
  live = PAPER_COLORS;
#else
  live = nightNow ? NIGHT_COLORS : DAY_COLORS;
  live.bg = liveBackground(d.minute, d.weather.known, d.weather.sky);
#endif
  P = &live;
  zones.clear();
  drawRect(0, 0, LCD_W, TABS_Y, P->bg);
  size_t page = 0;
  switch (d.tab) {
    case dash::HOME: home(d); break;
    case dash::AGENDA: page = agenda(d); break;
    case dash::ROUTINE: page = routine(d); break;
    case dash::SHOPPING: page = shopping(d); break;
    case dash::TODO: page = todo(d); break;
    case dash::MORE: more(d); break;
    case dash::WEATHER: page = weather(d); break;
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
