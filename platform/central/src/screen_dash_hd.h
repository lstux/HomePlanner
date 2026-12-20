// Tableau de bord en 960x540 (LilyGo T5, e-paper) : inclus dans l'espace anonyme de screen_dash.cpp, dont il reprend les
// outils (zone, textLeft, card, routineCard…). L'écran se regarde sans y toucher : l'accueil montre tout d'un coup d'œil
// (heure et mascotte, agenda, météo des jours suivants, courses et tâches avec leurs noms) ; les onglets, atteints avec
// les boutons, montrent plus de lignes que sur les autres cartes.
#pragma once

constexpr int HD_COL_A = 310;               // heure, date, mascotte, routine
constexpr int HD_COL_B = HD_COL_A, HD_B_W = 330;  // agenda
constexpr int HD_COL_C = HD_COL_B + HD_B_W + 8, HD_C_W = LCD_W - HD_COL_C - 8;  // météo, courses, à faire

const char* const kLongDays[] = {"dimanche", "lundi", "mardi", "mercredi", "jeudi", "vendredi", "samedi"};
const char* const kLongMonths[] = {"janvier", "février", "mars", "avril", "mai", "juin", "juillet", "août", "septembre", "octobre", "novembre", "décembre"};

// Un rendez-vous : bande de sa couleur, heure puis titre. Rend la hauteur occupée.
int hdEvent(int x, int y, int w, const dash::Event& e, uint16_t bg) {
  const int h = F_SMALL.height + 8;
  const uint16_t color = rgb(e.color);
  drawRound(x, y, w, h, 8, color, bg);
  int tx = x + 10;
  if (!e.when.empty()) {
    textLeft(tx, y + 4, 90, e.when, F_SMALL, INK, color);
    tx += 96;
  }
  textLeft(tx, y + 4, x + w - tx - 10, e.title, F_SMALL, INK, color);
  return h;
}

// Une carte de liste (courses, tâches) : titre avec le nombre, puis les noms, un par ligne ; « + N autres » si ça déborde.
void hdListCard(int x, int y, int w, int h, const HpImage& icon, const char* one, const char* many, const char* none,
                const std::vector<dash::Item>& list, dash::Tab tab) {
  card(x, y, w, h, P->card);
  accent(x, y, h, P->next);
  size_t open = 0;
  for (const dash::Item& i : list) open += !i.done;
  char title[48];
  if (open) snprintf(title, sizeof(title), open > 1 ? many : one, static_cast<unsigned>(open));
  else snprintf(title, sizeof(title), "%s", none);
  drawMask(x + 16, y + 6 + (F_SMALL.height - 20) / 2, icon, P->text, P->card);
  textLeft(x + 46, y + 6, w - 56, title, F_SMALL, P->text, P->card);
  // Les noms à la suite (« Lait, Pain, Œufs »), renvoyés à la ligne ; la dernière ligne finit par « + N » si tout ne tient pas.
  const int lineH = F_TINY.height + 2, top = y + 8 + F_SMALL.height, lines = (y + h - 6 - top) / lineH, tw = w - 36;
  std::vector<std::string> names;
  for (const dash::Item& i : list)
    if (!i.done) names.push_back(i.name);
  size_t next = 0;
  for (int line = 0; line < lines && next < names.size(); ++line) {
    std::string text;
    while (next < names.size()) {
      const std::string candidate = text.empty() ? names[next] : text + ", " + names[next];
      if (!text.empty() && textWidth(candidate.c_str(), F_TINY) > tw) break;
      text = candidate;
      ++next;
    }
    if (line == lines - 1 && next < names.size()) {
      char rest[16];
      snprintf(rest, sizeof(rest), " + %u", static_cast<unsigned>(names.size() - next));
      text = shorten(text + ",", F_TINY, tw - textWidth(rest, F_TINY)) + rest;
    }
    textLeft(x + 20, top + line * lineH, tw, text, F_TINY, P->text, P->card);
  }
  zone(x, y, w, h, ACT_TAB, tab);
}

// Poubelles à sortir (ou sorties) : carte de la colonne de gauche ou bande en haut de l'agenda.
void hdBins(const HpDash& d, int x, int y, int w, int h) {
  const bool done = d.bins == BINS_DONE;
  const uint16_t bg = done ? P->goodBg : P->warnBg, color = done ? P->good : P->warn;
  card(x, y, w, h, bg);
  accent(x, y, h, color);
  drawBin(x + 18, y + (h - 24) / 2, color, bg);
  const int tx = x + 54, tw = w - 64;
  if (h >= F_SMALL.height + F_TINY.height + 10) {
    const int ty = y + (h - F_SMALL.height - F_TINY.height) / 2;
    textLeft(tx, ty, tw, done ? "Poubelles sorties" : d.binsWhen, F_SMALL, P->text, bg);
    textLeft(tx, ty + F_SMALL.height, tw, done ? "Appuyer pour annuler" : d.binsNames, F_TINY, P->text, bg);
  } else {
    textLeft(tx, y + (h - F_TINY.height) / 2, tw, done ? "Poubelles sorties" : d.binsWhen + " : " + d.binsNames, F_TINY, P->text, bg);
  }
  zone(x, y, w, h, ACT_BINS);
}

void hdWeatherCard(const HpDash& d, int x, int y, int w, int h) {
  card(x, y, w, h, P->card);
  if (!d.weather.known && !d.outlook.known) {
    textMid(x, y + (h - F_SMALL.height) / 2, w, "Météo indisponible", F_SMALL, P->muted, P->card);
    return;
  }
  const hpui::Sky sky = d.outlook.known ? d.outlook.sky : d.weather.sky;
  accent(x, y, h, P->text);
  const int radius = 40, cx = x + 18 + radius, cy = y + 12 + radius;
  drawDisc(HpDisc{cx, cy, radius, skyTint(sky), P->card});
  drawImage(cx - 32, cy - 32, sky64(sky), HpDisc{0, 0, 0, skyTint(sky), skyTint(sky)});
  const int tx = cx + radius + 14, tw = x + w - tx - 8;
  char text[48];
  snprintf(text, sizeof(text), "%d°", d.outlook.known ? d.outlook.temp : d.weather.tmax);
  textLeft(tx, y + 2, tw, text, F_LARGE, P->text, P->card);
  int ty = y + 2 + F_LARGE.height;
  if (d.weather.known) {
    snprintf(text, sizeof(text), "%d° / %d°", d.weather.tmin, d.weather.tmax);
    textLeft(tx, ty, tw, text, F_TINY, P->text, P->card);
  }
  ty += F_TINY.height;
  if (d.env.known) {
    const HpEnv temperatureOnly = {true, d.env.tenths, -1, -1};
    char reading[32];
    envText(temperatureOnly, false, reading, sizeof(reading));
    snprintf(text, sizeof(text), "Maison %s", reading);
    textLeft(tx, ty, tw, text, F_TINY, P->muted, P->card);
  } else {
    textLeft(tx, ty, tw, skyWord(sky), F_TINY, P->muted, P->card);
  }
  // Les jours suivants : nom, ciel, températures (sinon demain seulement).
  const int top = y + 2 + F_LARGE.height + 2 * F_TINY.height + 10;
  drawRect(x + 14, top - 6, w - 28, 1, P->track);
  struct Next {
    const char* name;
    hpui::Sky sky;
    int tmin, tmax;
  };
  std::vector<Next> next;
  if (d.outlook.known) {
    for (size_t i = 1; i < d.outlook.days.size() && next.size() < 4; ++i) {
      const hpui::DayFc& day = d.outlook.days[i];
      next.push_back({day.weekday >= 0 ? kShortDays[day.weekday % 7] : "", day.sky, day.tmin, day.tmax});
    }
  } else if (d.weather.next) {
    next.push_back({"Demain", d.weather.next_sky, d.weather.next_tmin, d.weather.next_tmax});
  }
  const int cols = 4, cw = (w - 16) / cols;
  for (size_t i = 0; i < next.size(); ++i) {
    const int cx0 = x + 8 + static_cast<int>(i) * cw;
    textMid(cx0, top, cw, next[i].name, F_TINY, P->muted, P->card);
    drawImage(cx0 + (cw - 32) / 2, top + F_TINY.height + 2, *miniSky(next[i].sky), HpDisc{0, 0, 0, P->card, P->card});
    snprintf(text, sizeof(text), "%d°/%d°", next[i].tmin, next[i].tmax);
    textMid(cx0, top + F_TINY.height + 36, cw, text, F_TINY, P->text, P->card);
  }
  zone(x, y, w, h, ACT_TAB, dash::WEATHER);
}

// Batterie : pile dessinée (remplie selon le niveau) et pourcentage, centrés dans [x, x + w).
int hdBattery(int x, int w, int y, int percent) {
  char text[16];
  snprintf(text, sizeof(text), "%d %%", percent);
  const int iw = 40, ih = 20, gap = 8, tw = textWidth(text, F_TINY), left = x + (w - iw - 4 - gap - tw) / 2;
  const int top = y + (F_TINY.height - ih) / 2;
  drawRect(left, top, iw, ih, P->text);
  drawRect(left + 2, top + 2, iw - 4, ih - 4, P->bg);
  const int fill = (iw - 8) * percent / 100;
  if (fill > 0) drawRect(left + 4, top + 4, fill, ih - 8, P->text);
  drawRect(left + iw, top + ih / 2 - 4, 4, 8, P->text);
  textLeft(left + iw + 4 + gap, y, tw + 2, text, F_TINY, P->text, P->bg);
  return F_TINY.height + 4;
}

void homeHd(const HpDash& d) {
  const bool night = isNight(d);
  char text[64];
  int y = 6;
  if (d.minute >= 0) {
    clockText(text, sizeof(text), d.minute);
    textMid(0, y, HD_COL_A, text, F_DIGITS, P->text, P->bg);
    y += F_DIGITS.height + 6;
    snprintf(text, sizeof(text), "%s %d %s", kLongDays[d.weekday % 7], d.day, kLongMonths[(d.month + 11) % 12]);
    textMid(0, y, HD_COL_A, text, F_SMALL, P->muted, P->bg);
    y += F_SMALL.height;
    if (d.battery >= 0) y += 4 + hdBattery(0, HD_COL_A, y + 4, d.battery);
  } else {
    textMid(0, y + 20, HD_COL_A, "Home", F_LARGE, P->text, P->bg);
    y += 20 + F_LARGE.height;
  }
  // Bas de la colonne : l'étape de routine à valider, sinon les poubelles.
  size_t ci, si;
  const bool step = activeStep(d, ci, si);
  const bool bins = d.bins != BINS_NONE;
  const int lowH = step ? 200 : 110, lowY = TABS_Y - 6 - lowH;
  const bool low = step || bins;
  if (step) routineCard(d, 8, lowY, HD_COL_A - 16, lowH);
  else if (bins) hdBins(d, 8, lowY, HD_COL_A - 16, lowH);
  // La mascotte (renard et hase en alternance chaque minute) et le bonjour, dans la place qui reste.
  const bool rabbit = d.minute >= 0 && d.minute % 2 == 1;
  const hpui::Pose pose = homePose(d, night);
  const HpImage* image = pose != hpui::POSE_NONE ? &homePoseImage(rabbit, pose, true) : &mascot(rabbit, hpui::CONTENT);
  const int bottom = low ? lowY - 6 : TABS_Y - 6;
  const char* hello = d.minute < 0 ? "Bonjour !" : night ? "Bonne nuit" : d.minute < 11 * 60 ? "Bonjour !" : d.minute < 17 * 60 ? "Bel après-midi !" : "Bonne soirée !";
  const int helloH = low ? 0 : F_SMALL.height + 4;
  if (y + 4 + image->h + helloH > bottom) image = rabbit ? &img_rabbit_small : &img_fox_small;
  if (y + 4 + image->h + helloH <= bottom) {
    const int top = y + 4 + (bottom - y - 4 - image->h - helloH) / 2;
    drawImage((HD_COL_A - image->w) / 2, top, *image, HpDisc{0, 0, 0, P->bg, P->bg});
    if (!low) textMid(0, top + image->h + 4, HD_COL_A, hello, F_SMALL, P->text, P->bg);
  }

  // Agenda (avec les poubelles en haut si l'étape de routine a pris leur place).
  int ay = 6;
  if (step && bins) {
    const int h = F_TINY.height + 22;
    hdBins(d, HD_COL_B, ay, HD_B_W, h);
    ay += h + 8;
  }
  const int ah = TABS_Y - 6 - ay;
  card(HD_COL_B, ay, HD_B_W, ah, P->card);
  textLeft(HD_COL_B + 16, ay + 6, HD_B_W - 32, "Agenda", F_SMALL, P->text, P->card);
  const int limit = ay + ah - 8, rowH = F_SMALL.height + 8 + 6;
  int ey = ay + 10 + F_SMALL.height;
  size_t total = 0, shown = 0;
  for (const dash::Day& day : d.agenda) total += day.events.size();
  for (const dash::Day& day : d.agenda) {
    if (ey + F_TINY.height + rowH > limit) break;
    textLeft(HD_COL_B + 16, ey, HD_B_W - 32, day.label, F_TINY, P->muted, P->card);
    ey += F_TINY.height + 2;
    for (const dash::Event& e : day.events) {
      const bool last = ey + 2 * rowH > limit && total - shown > 1;
      if (last) {
        snprintf(text, sizeof(text), "+ %u autres", static_cast<unsigned>(total - shown));
        textLeft(HD_COL_B + 16, ey, HD_B_W - 32, text, F_TINY, P->muted, P->card);
        ey = limit;
        break;
      }
      ey += hdEvent(HD_COL_B + 12, ey, HD_B_W - 24, e, P->card) + 6;
      ++shown;
    }
    ey += 2;
  }
  if (d.agenda.empty()) textMid(HD_COL_B, ay + ah / 2 - F_SMALL.height / 2, HD_B_W, "Rien de prévu", F_SMALL, P->muted, P->card);
  zone(HD_COL_B, ay, HD_B_W, ah, ACT_TAB, dash::AGENDA);

  // Météo, puis courses et tâches.
  const int wh = 220;
  hdWeatherCard(d, HD_COL_C, 6, HD_C_W, wh);
  const int ly = 6 + wh + 8, lh = (TABS_Y - 6 - ly - 8) / 2;
  hdListCard(HD_COL_C, ly, HD_C_W, lh, img_tab_cart, "%u article", "%u articles", "Courses : rien", d.shopping, dash::SHOPPING);
  hdListCard(HD_COL_C, ly + lh + 8, HD_C_W, lh, img_tab_todo, "%u à faire", "%u à faire", "Rien à faire", d.todo, dash::TODO);
}

// Agenda : deux colonnes, le jour en titre ; un jour coupé entre deux colonnes répète son titre.
size_t agendaHd(const HpDash& d) {
  struct Row {
    const dash::Day* day;
    const dash::Event* event;  // nul : titre du jour
  };
  std::vector<Row> rows;
  for (const dash::Day& day : d.agenda) {
    if (day.events.empty()) continue;
    rows.push_back({&day, nullptr});
    for (const dash::Event& e : day.events) rows.push_back({&day, &e});
  }
  if (rows.empty()) {
    drawImage((LCD_W - 150) / 2, 60, mascot(false, hpui::CONTENT), HpDisc{0, 0, 0, P->bg, P->bg});
    textMid(0, 230, LCD_W, "Rien de prévu ces jours-ci", F_SMALL, P->muted, P->bg);
    return 0;
  }
  const int colW = (LCD_W - 24) / 2, titleH = F_TINY.height + 6, eventH = F_SMALL.height + 8 + 6;
  // Remplit les deux colonnes à partir de la ligne i ; dessine si draw. Rend la première ligne non placée.
  const auto place = [&](size_t i, int bottom, bool draw) {
    for (int col = 0; col < 2 && i < rows.size(); ++col) {
      const int x = 8 + col * (colW + 8);
      int y = 6;
      bool first = true;
      while (i < rows.size()) {
        const Row& r = rows[i];
        if (!r.event) {
          // Un titre ne reste pas seul en bas de colonne.
          if (!first && y + titleH + eventH > bottom) break;
          if (draw) textLeft(x + 4, y + 3, colW - 8, r.day->label, F_TINY, r.day->label == "Aujourd'hui" ? P->text : P->muted, P->bg);
          y += titleH;
        } else {
          const int need = (first ? titleH : 0) + eventH;
          if (!first && y + need > bottom) break;
          if (first) {  // suite d'un jour commencé dans la colonne précédente
            if (draw) textLeft(x + 4, y + 3, colW - 8, r.day->label + " (suite)", F_TINY, P->muted, P->bg);
            y += titleH;
          }
          if (draw) hdEvent(x, y, colW, *r.event, P->bg);
          y += eventH;
        }
        first = false;
        ++i;
      }
    }
    return i;
  };
  std::vector<size_t> starts = {0};
  if (place(0, TABS_Y - 4, false) < rows.size()) {
    for (size_t i = 0; (i = place(i, PAGER_Y - 4, false)) < rows.size();) starts.push_back(i);
  }
  const size_t pages = starts.size(), page = std::min(d.page, pages - 1);
  place(starts[page], pages > 1 ? PAGER_Y - 4 : TABS_Y - 4, true);
  pager(page, pages);
  return page;
}

// Météo sur une seule page : le moment présent avec le détail, douze heures, puis sept jours.
size_t weatherHd(const HpDash& d) {
  const hpui::Outlook& o = d.outlook;
  const int x = 8, w = LCD_W - 16;
  char text[96];
  // Le moment présent.
  const int top = 6, h = 196;
  card(x, top, w, h, P->card);
  const int radius = 52, cx = x + 20 + radius, cy = top + h / 2;
  drawDisc(HpDisc{cx, cy, radius, skyTint(o.sky), P->card});
  drawImage(cx - 32, cy - 32, sky64(o.sky), HpDisc{0, 0, 0, skyTint(o.sky), skyTint(o.sky)});
  const int tx = cx + radius + 20;
  snprintf(text, sizeof(text), "%d°", o.temp);
  textLeft(tx, top + 14, 260, text, F_LARGE, P->text, P->card);
  textLeft(tx, top + 14 + F_LARGE.height, 260, skyWord(o.sky), F_SMALL, P->muted, P->card);
  const hpui::DayFc empty;
  const hpui::DayFc& t = o.days.empty() ? empty : o.days[0];
  snprintf(text, sizeof(text), "%d° / %d°", t.tmin, t.tmax);
  textLeft(tx, top + 14 + F_LARGE.height + F_SMALL.height, 260, text, F_SMALL, P->text, P->card);
  // Le détail, à droite.
  std::vector<std::string> lines;
  snprintf(text, sizeof(text), "Ressenti %d°", o.feels);
  if (o.humidity >= 0) snprintf(text + strlen(text), sizeof(text) - strlen(text), "    Humidité %d %%", o.humidity);
  lines.push_back(text);
  text[0] = 0;
  if (o.wind >= 0) snprintf(text, sizeof(text), "Vent %d km/h %s", o.wind, windName(o.direction));
  if (o.wind >= 0 && o.gust > o.wind) snprintf(text + strlen(text), sizeof(text) - strlen(text), ", rafales %d", o.gust);
  if (text[0]) lines.push_back(text);
  text[0] = 0;
  if (o.pressure >= 0) snprintf(text, sizeof(text), "Pression %d hPa", o.pressure);
  if (t.uv >= 0) snprintf(text + strlen(text), sizeof(text) - strlen(text), "%sUV %d", text[0] ? "    " : "", t.uv);
  if (text[0]) lines.push_back(text);
  if (t.sunrise >= 0 && t.sunset >= 0) {
    char a[16], b[16];
    clockText(a, sizeof(a), t.sunrise);
    clockText(b, sizeof(b), t.sunset);
    snprintf(text, sizeof(text), "Soleil %s - %s", a, b);
    lines.push_back(text);
  }
  if (d.env.known) {
    char reading[40];
    envText(d.env, true, reading, sizeof(reading));
    lines.push_back(std::string("Maison  ") + reading);
  }
  const int dx = x + 470, dw = x + w - dx - 14;
  drawRect(dx - 16, top + 16, 1, h - 32, P->track);
  const int lineH = std::min(F_SMALL.height + 4, (h - 12) / std::max<int>(1, static_cast<int>(lines.size())));
  int ly = top + (h - static_cast<int>(lines.size()) * lineH) / 2;
  for (const std::string& line : lines) {
    textLeft(dx, ly, dw, line, F_SMALL, P->text, P->card);
    ly += lineH;
  }

  // Douze heures.
  const int top2 = top + h + 8, h2 = 136, cols = 12, cw = w / cols;
  card(x, top2, w, h2, P->card);
  for (int i = 0; i < cols && static_cast<size_t>(i) < o.hours.size(); ++i) {
    const hpui::HourFc& hr = o.hours[i];
    const int cx0 = x + i * cw;
    int yy = top2 + 8;
    snprintf(text, sizeof(text), "%dh", hr.hour);
    textMid(cx0, yy, cw, text, F_TINY, P->muted, P->card);
    yy += F_TINY.height + 2;
    drawImage(cx0 + (cw - 32) / 2, yy, *miniSky(hr.sky), HpDisc{0, 0, 0, P->card, P->card});
    yy += 36;
    snprintf(text, sizeof(text), "%d°", hr.temp);
    textMid(cx0, yy, cw, text, F_SMALL, P->text, P->card);
    yy += F_SMALL.height + 4;
    rainBar(cx0 + 10, yy, cw - 20, hr.pop, P->card, false);
  }

  // Sept jours.
  const int top3 = top2 + h2 + 8, h3 = TABS_Y - 6 - top3, days = 7, dwc = w / days;
  card(x, top3, w, h3, P->card);
  for (int i = 0; i < days && static_cast<size_t>(i) < o.days.size(); ++i) {
    const hpui::DayFc& day = o.days[i];
    const int cx0 = x + i * dwc;
    int yy = top3 + 6;
    textMid(cx0, yy, dwc, i ? (day.weekday >= 0 ? kShortDays[day.weekday % 7] : "") : "auj.", F_TINY, i ? P->muted : P->text, P->card);
    yy += F_TINY.height;
    drawImage(cx0 + 10, yy + 2, *miniSky(day.sky), HpDisc{0, 0, 0, P->card, P->card});
    snprintf(text, sizeof(text), "%d°/%d°", day.tmax, day.tmin);
    textLeft(cx0 + 46, yy + (36 - F_TINY.height) / 2, dwc - 50, text, F_TINY, P->text, P->card);
    yy += 38;
    text[0] = 0;
    if (day.pop >= 0) snprintf(text, sizeof(text), "%d %%", day.pop);
    if (day.rain_tenths > 0) snprintf(text + strlen(text), sizeof(text) - strlen(text), "%s%smm", text[0] ? " " : "", tenthsText(day.rain_tenths).c_str());
    textMid(cx0, yy, dwc, text, F_TINY, day.pop >= 30 ? P->text : P->muted, P->card);
  }
  return 0;
}
