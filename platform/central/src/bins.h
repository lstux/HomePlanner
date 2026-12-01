// Poubelles : quels bacs sortir ce soir ou ce matin, et « c'est sorti ». Portable, testé sur ordinateur.
// Même règle que web/bins.js (rappel la veille à partir de 18 h, le jour même jusqu'à 16 h, jours fériés,
// ramassages repoussés, passés ou sautés). Configuration : config « family » → bins ; ajustements : liste « bins ».
#pragma once
#include <ArduinoJson.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <string>
#include <vector>

namespace hpbins {

constexpr int EVE_FROM = 18, DAY_UNTIL = 16;
enum When { WHEN_NONE, WHEN_EVE, WHEN_DAY };
struct Item {
  std::string key, name;
};
struct Reminder {
  When when = WHEN_NONE;
  std::vector<Item> items;
};

// Jours depuis le 1er janvier 1970 (calendrier grégorien).
inline long dayNumber(int y, int m, int d) {
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const long yoe = y - era * 400;
  const long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}
inline void civil(long z, int& y, int& m, int& d) {
  z += 719468;
  const long era = (z >= 0 ? z : z - 146096) / 146097;
  const long doe = z - era * 146097;
  const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long mp = (5 * doy + 2) / 153;
  d = static_cast<int>(doy - (153 * mp + 2) / 5 + 1);
  m = static_cast<int>(mp < 10 ? mp + 3 : mp - 9);
  y = static_cast<int>(yoe + era * 400 + (m <= 2));
}
inline int weekday(long day) { return static_cast<int>(((day + 4) % 7 + 7) % 7); }  // 0 : dimanche

// « AAAA-MM-JJ » → numéro de jour ; faux si le texte n'a pas cette forme.
inline bool parseDay(const char* text, long& out) {
  if (!text || strlen(text) != 10 || text[4] != '-' || text[7] != '-') return false;
  const int y = atoi(text), m = atoi(text + 5), d = atoi(text + 8);
  if (y < 2000 || y > 2100 || m < 1 || m > 12 || d < 1 || d > 31) return false;
  out = dayNumber(y, m, d);
  return true;
}
inline std::string isoDay(long day) {
  int y, m, d;
  civil(day, y, m, d);
  char text[16];
  snprintf(text, sizeof(text), "%04d-%02d-%02d", y, m, d);
  return text;
}

inline long easter(int year) {  // Meeus
  const int a = year % 19, b = year / 100, c = year % 100;
  const int h = (19 * a + b - b / 4 - (b - (b + 8) / 25 + 1) / 3 + 15) % 30;
  const int l = (32 + 2 * (b % 4) + 2 * (c / 4) - h - (c % 4)) % 7;
  const int m = (a + 11 * h + 22 * l) / 451;
  const int n = h + l - 7 * m + 114;
  return dayNumber(year, n / 31, n % 31 + 1);
}
inline bool isHoliday(long day) {
  int y, m, d;
  civil(day, y, m, d);
  static const int fixed[][2] = {{1, 1}, {5, 1}, {5, 8}, {7, 14}, {8, 15}, {11, 1}, {11, 11}, {12, 25}};
  for (const auto& f : fixed) if (m == f[0] && d == f[1]) return true;
  const long e = easter(y);
  return day == e + 1 || day == e + 39 || day == e + 50;
}
// Férié (du lundi au vendredi) entre le début de la semaine et le jour de ramassage.
inline bool holidayBefore(long planned) {
  for (int i = (weekday(planned) + 6) % 7; i >= 0; --i) {
    const long day = planned - i;
    const int w = weekday(day);
    if (isHoliday(day) && w != 0 && w != 6) return true;
  }
  return false;
}

struct Rule {
  std::string id, name;
  long from;
  int every;
  Rule() : from(0), every(1) {}
};
struct Config {
  bool shift = true;
  std::vector<Rule> rules;
};

// Réglage d'origine de l'application : tri un jeudi sur deux, ordures ménagères chaque mardi.
inline Config defaults() {
  Config c;
  Rule tri, reste;
  tri.id = "tri";
  tri.name = "Tri";
  tri.every = 2;
  reste.id = "reste";
  reste.name = "Ordures ménagères";
  parseDay("2026-11-26", tri.from);
  parseDay("2026-11-24", reste.from);
  c.rules.push_back(tri);
  c.rules.push_back(reste);
  return c;
}
// familyJson : réglages du foyer ; sans « bins », on prend le réglage d'origine.
inline Config parseConfig(const std::string& familyJson) {
  StaticJsonDocument<64> filter;
  filter["bins"] = true;
  DynamicJsonDocument doc(familyJson.size() / 2 + 1024);
  if (familyJson.empty() || deserializeJson(doc, familyJson, DeserializationOption::Filter(filter)) || !doc["bins"].is<JsonObject>())
    return defaults();
  Config c;
  c.shift = doc["bins"]["shift"] | false;
  for (JsonObject r : doc["bins"]["rules"].as<JsonArray>()) {
    Rule rule;
    rule.id = r["id"] | "";
    rule.name = r["name"] | "Poubelle";
    rule.every = std::max(1, static_cast<int>(r["every"] | 1));
    if (rule.id.empty() || !parseDay(r["from"] | "", rule.from) || c.rules.size() >= 8) continue;
    c.rules.push_back(rule);
  }
  return c;
}

struct Override {
  bool out, skip;
  long move;  // 0 : pas déplacé
  Override() : out(false), skip(false), move(0) {}
};
// Ajustements d'un ramassage dans la liste « bins » ({"items": {clé: {out, skip, move, x, t}}}).
inline Override overrideFor(const JsonDocument& list, const std::string& key) {
  Override o;
  JsonObjectConst item = list["items"][key.c_str()].as<JsonObjectConst>();
  if (item.isNull() || item["x"].as<int>() == 1) return o;
  o.out = item["out"] | false;
  o.skip = item["skip"] | false;
  const char* move = item["move"] | "";
  if (*move) parseDay(move, o.move);
  return o;
}

// Rappel à l'heure locale (y, m, d, hour) : les bacs à sortir, jamais ceux déjà sortis ou sautés.
inline Reminder reminder(const std::string& familyJson, const std::string& listJson, int y, int m, int d, int hour) {
  Reminder out;
  const Config config = parseConfig(familyJson);
  DynamicJsonDocument list(listJson.size() + 512);
  if (!listJson.empty()) deserializeJson(list, listJson);
  const long today = dayNumber(y, m, d);
  struct Due {
    long date;
    Item item;
  };
  std::vector<Due> due;
  for (const Rule& rule : config.rules) {
    const long step = 7L * rule.every;
    const long gap = today - 21 - rule.from;
    long day = rule.from + (gap >= 0 ? (gap + step - 1) / step : -((-gap) / step)) * step;  // plafond, comme Math.ceil
    for (; day <= today + 8; day += step) {
      const std::string key = rule.id + "." + isoDay(day);
      const Override o = overrideFor(list, key);
      const long date = o.move ? o.move : (config.shift && holidayBefore(day) ? day + 1 : day);
      if (date < today || o.skip || o.out) continue;
      Due entry;
      entry.date = date;
      entry.item.key = key;
      entry.item.name = rule.name;
      due.push_back(entry);
    }
  }
  std::stable_sort(due.begin(), due.end(), [](const Due& a, const Due& b) { return a.date != b.date ? a.date < b.date : a.item.name < b.item.name; });
  for (const Due& x : due) if (hour < DAY_UNTIL && x.date == today) out.items.push_back(x.item);
  if (!out.items.empty()) {
    out.when = WHEN_DAY;
    return out;
  }
  if (hour >= EVE_FROM)
    for (const Due& x : due) if (x.date == today + 1) out.items.push_back(x.item);
  if (!out.items.empty()) out.when = WHEN_EVE;
  return out;
}

// Nouvelle liste « bins » une fois les bacs marqués sortis (ou remis, out = false). nowMs : date de modification.
inline std::string mark(const std::string& listJson, const std::vector<std::string>& keys, bool out, uint64_t nowMs) {
  DynamicJsonDocument doc(listJson.size() + 2048);
  if (listJson.empty() || deserializeJson(doc, listJson) || !doc["items"].is<JsonObject>()) {
    doc.clear();
    doc.createNestedObject("items");
  }
  for (const std::string& key : keys) {
    JsonObject item = doc["items"][key.c_str()].as<JsonObject>();
    if (item.isNull()) item = doc["items"].createNestedObject(key.c_str());
    item.remove("x");
    item["out"] = out;
    const uint64_t before = item["t"] | 0ULL;
    item["t"] = nowMs > before ? nowMs : before + 1;
  }
  std::string text;
  serializeJson(doc, text);
  return text;
}

// Nombre d'articles de courses encore à acheter ({"items": {id: {name, done, group, x}}}) ; -1 si inconnu.
inline int shoppingCount(const std::string& listJson) {
  if (listJson.empty()) return -1;
  DynamicJsonDocument doc(listJson.size() + 512);
  if (deserializeJson(doc, listJson) || !doc["items"].is<JsonObject>()) return -1;
  int count = 0;
  for (JsonPair kv : doc["items"].as<JsonObject>()) {
    JsonObject item = kv.value().as<JsonObject>();
    if (item["x"].as<int>() == 1 || item["group"].as<int>() == 1 || item["done"].as<bool>()) continue;
    ++count;
  }
  return count;
}

}  // namespace hpbins
