#include "dash.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>

#include <ArduinoJson.h>

#include "bins.h"

namespace dash {
namespace {

const char* const kDays[] = {"dim.", "lun.", "mar.", "mer.", "jeu.", "ven.", "sam."};
const char* const kMonths[] = {"janv.", "févr.", "mars", "avr.", "mai", "juin", "juil.", "août", "sept.", "oct.", "nov.", "déc."};
// Même palette que l'application, pour les personnes sans couleur choisie.
const uint32_t kPalette[] = {0xffd3a8, 0xb9e0ff, 0xc9efc0, 0xf6c4e0, 0xddd0ff, 0xfff0a6, 0xffc4bc, 0xb8ece4, 0xe0d2c0, 0xd5dbe6};

std::string text(JsonVariantConst value) {
  const char* s = value.as<const char*>();
  return s ? s : "";
}

// « 21:05 » → minutes depuis minuit ; -1 si illisible.
int clockOf(const char* value) {
  int h = 0, m = 0;
  if (!value || sscanf(value, "%d:%d", &h, &m) != 2 || h < 0 || h > 23 || m < 0 || m > 59) return -1;
  return h * 60 + m;
}

struct Person {
  std::string id, name;
  uint32_t color;
  std::string birth;
};

std::vector<Person> persons(const std::string& familyJson) {
  std::vector<Person> out;
  StaticJsonDocument<96> filter;
  filter["members"] = true;
  filter["adults"] = true;
  DynamicJsonDocument doc(familyJson.size() * 2 + 1024);
  if (familyJson.empty() || deserializeJson(doc, familyJson, DeserializationOption::Filter(filter))) return out;
  for (const char* group : {"members", "adults"})
    for (JsonObjectConst p : doc[group].as<JsonArrayConst>()) {
      Person person;
      person.id = text(p["id"]);
      person.name = text(p["name"]);
      person.birth = text(p["birth"]);
      person.color = kPalette[out.size() % 10];
      const std::string color = text(p["color"]);
      if (color.size() == 7 && color[0] == '#') person.color = static_cast<uint32_t>(strtoul(color.c_str() + 1, nullptr, 16));
      out.push_back(person);
    }
  return out;
}

struct Source {
  std::string title, time;
  long start = 0, length = 0;  // jours
  bool yearly = false;
  uint32_t color = 0xb8c7bb;
};

// Même jour une autre année ; le 29 février retombe le 28.
long inYear(long date, int year) {
  int y, m, d;
  hpbins::civil(date, y, m, d);
  const long moved = hpbins::dayNumber(year, m, d);
  int my, mm, md;
  hpbins::civil(moved, my, mm, md);
  return mm == m ? moved : hpbins::dayNumber(year, 2, 28);
}

}  // namespace

ScreenSettings screenSettings(const std::string& familyJson, const std::string& key) {
  ScreenSettings s;
  s.off.push_back({21 * 60, 6 * 60 + 30});
  StaticJsonDocument<64> filter;
  filter["screens"] = true;
  DynamicJsonDocument doc(familyJson.size() + 1024);
  if (familyJson.empty() || deserializeJson(doc, familyJson, DeserializationOption::Filter(filter))) return s;
  JsonObjectConst mine = doc["screens"][key.c_str()].as<JsonObjectConst>();
  if (mine.isNull()) return s;
  const int delay = mine["delay"] | 30;
  s.delay_ms = static_cast<uint32_t>(std::min(600, std::max(10, delay))) * 1000;
  s.flip = mine["flip"] | false;
  if (!mine["off"].is<JsonArrayConst>()) return s;
  s.off.clear();
  for (JsonObjectConst w : mine["off"].as<JsonArrayConst>()) {
    Window window = {clockOf(w["from"] | ""), clockOf(w["to"] | "")};
    if (window.from >= 0 && window.to >= 0 && window.from != window.to && s.off.size() < 6) s.off.push_back(window);
  }
  return s;
}

bool inOffWindow(const ScreenSettings& settings, int minute) {
  if (minute < 0) return false;
  for (const Window& w : settings.off)
    if (w.from < w.to ? minute >= w.from && minute < w.to : minute >= w.from || minute < w.to) return true;
  return false;
}

std::vector<Day> agenda(const std::string& familyJson, const std::vector<std::string>& lists, const std::string& today,
                        int minute, int span) {
  std::vector<Day> days;
  long first = 0;
  if (!hpbins::parseDay(today.c_str(), first)) return days;
  const std::vector<Person> people = persons(familyJson);
  const long last = first + span - 1;

  std::vector<Source> sources;
  for (const std::string& list : lists) {
    if (list.empty()) continue;
    DynamicJsonDocument doc(list.size() * 2 + 1024);
    if (deserializeJson(doc, list)) continue;
    for (JsonPairConst pair : doc["items"].as<JsonObjectConst>()) {
      JsonObjectConst e = pair.value().as<JsonObjectConst>();
      Source s;
      if (e["x"].as<int>() == 1 || !hpbins::parseDay(e["date"] | "", s.start)) continue;
      long end = 0;
      if (hpbins::parseDay(e["end"] | "", end) && end > s.start) s.length = end - s.start;
      s.title = text(e["title"]);
      s.time = text(e["time"]);
      s.yearly = e["yearly"] | false;
      if (e["maybe"] | false) s.title += " (?)";
      const std::string who = text(e["who"][0]);
      for (const Person& p : people)
        if (p.id == who) s.color = p.color;
      // Rien à montrer avant ou après la période : écarté tout de suite pour économiser la mémoire.
      if (!s.yearly && (s.start > last || s.start + s.length < first)) continue;
      sources.push_back(s);
    }
  }
  for (const Person& p : people) {
    Source s;
    if (!hpbins::parseDay(p.birth.c_str(), s.start)) continue;
    s.title = "Anniversaire de " + p.name;
    s.yearly = true;
    s.color = p.color;
    sources.push_back(s);
  }

  int year, month, day;
  hpbins::civil(first, year, month, day);
  for (long date = first; date <= last; ++date) {
    std::vector<Event> events;
    for (const Source& s : sources) {
      bool here = false;
      if (!s.yearly) here = s.start <= date && s.start + s.length >= date;
      else {
        int y, m, d;
        hpbins::civil(date, y, m, d);
        for (int k = y - 1; k <= y && !here; ++k) {
          int sy, sm, sd;
          hpbins::civil(s.start, sy, sm, sd);
          if (k < sy) continue;
          const long start = inYear(s.start, k);
          here = start <= date && start + s.length >= date;
        }
      }
      if (!here) continue;
      const int at = clockOf(s.time.c_str());
      if (date == first && at >= 0 && !s.length && minute >= 0 && at < minute - 60) continue;
      Event e;
      e.title = s.title;
      e.when = at >= 0 ? s.time : "";
      e.color = s.color;
      events.push_back(e);
    }
    if (events.empty()) continue;
    std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) { return a.when != b.when ? a.when < b.when : a.title < b.title; });
    Day out;
    if (date == first) out.label = "Aujourd'hui";
    else if (date == first + 1) out.label = "Demain";
    else {
      int y, m, d;
      hpbins::civil(date, y, m, d);
      char label[32];
      snprintf(label, sizeof(label), "%s %d %s", kDays[hpbins::weekday(date)], d, kMonths[m - 1]);
      out.label = label;
    }
    out.events = events;
    days.push_back(out);
  }
  return days;
}

std::vector<Item> shopping(const std::string& listJson) {
  struct Row {
    Item item;
    double order;
  };
  std::vector<Row> rows;
  std::vector<Item> out;
  if (listJson.empty()) return out;
  DynamicJsonDocument doc(listJson.size() * 2 + 1024);
  if (deserializeJson(doc, listJson)) return out;
  for (JsonPairConst pair : doc["items"].as<JsonObjectConst>()) {
    JsonObjectConst i = pair.value().as<JsonObjectConst>();
    if (i["x"].as<int>() == 1 || i["group"].as<int>() == 1) continue;
    Row row;
    row.item.id = pair.key().c_str();
    row.item.name = text(i["name"]);
    row.item.done = i["done"] | false;
    row.order = i["order"].is<double>() ? i["order"].as<double>() : 1e12;
    rows.push_back(row);
  }
  std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
    if (a.item.done != b.item.done) return !a.item.done;
    return a.order != b.order ? a.order < b.order : a.item.name < b.item.name;
  });
  for (const Row& r : rows) out.push_back(r.item);
  return out;
}

void keepOrder(std::vector<Item>& items, const std::vector<Item>& previous) {
  const auto rank = [&](const Item& item) {
    size_t i = 0;
    while (i < previous.size() && previous[i].id != item.id) ++i;
    return i;
  };
  std::stable_sort(items.begin(), items.end(), [&](const Item& a, const Item& b) { return rank(a) < rank(b); });
}

std::string markItem(const std::string& listJson, const std::string& id, bool done, uint64_t nowMs) {
  DynamicJsonDocument doc(listJson.size() * 2 + 1024);
  if (listJson.empty() || deserializeJson(doc, listJson)) return listJson;
  JsonObject item = doc["items"][id.c_str()].as<JsonObject>();
  if (item.isNull() || item["x"].as<int>() == 1) return listJson;  // retiré entre-temps
  item["done"] = done;
  const uint64_t before = item["t"] | 0ULL;
  item["t"] = nowMs > before ? nowMs : before + 1;
  std::string out;
  serializeJson(doc, out);
  return out;
}

Routine routine(const std::string& familyJson, const std::map<std::string, std::string>& progress,
                const hpui::Moment& now, size_t shown) {
  Routine out;
  hp::Config config;
  if (!hp::parseConfig(familyJson.c_str(), config)) return out;
  if (hp::routinesPaused(config, now.date)) {
    out.paused = true;
    out.title = "Routines en pause";
    return out;
  }
  const hp::Routine& r = config.routines[hp::suggestRoutine(config, now.weekday, now.minute)];
  char title[96];
  snprintf(title, sizeof(title), "%s · %s %02d:%02d", r.name.c_str(), r.deadline_label.c_str(), r.deadline / 60, r.deadline % 60);
  out.title = title;
  for (const hp::Member& member : config.members) {
    Column column;
    column.name = member.name;
    column.entity = member.id + "/" + r.id;
    hp::Marks marks;
    const auto found = progress.find(column.entity);
    if (found != progress.end()) {
      DynamicJsonDocument doc(found->second.size() * 3 + 1024);
      if (!deserializeJson(doc, found->second) && now.date == (doc["date"] | ""))
        for (JsonPairConst pair : doc["steps"].as<JsonObjectConst>()) marks[pair.key().c_str()] = pair.value().as<long long>();
    }
    const hp::Evaluation e = hp::evaluate(r, marks, now.minute, now.ms);
    for (size_t i = 0; i < r.steps.size(); ++i) {
      Step step;
      step.id = r.steps[i].id;
      step.label = r.steps[i].label;
      step.done = hp::isDone(marks, step.id);
      step.next = static_cast<int>(i) == e.next;
      column.steps.push_back(step);
    }
    // Fenêtre autour de l'étape en cours, avec la précédente pour pouvoir la décocher.
    size_t focus = e.next >= 0 ? static_cast<size_t>(e.next) : column.steps.size();
    column.first = focus ? focus - 1 : 0;
    if (column.first + shown > column.steps.size()) column.first = column.steps.size() > shown ? column.steps.size() - shown : 0;
    const bool done = e.state == hp::STATE_DONE;
    column.percent = hp::gaugePercent(e.slack);
    column.tone = done || e.slack >= 0 ? 0 : e.slack > -5 * 60 ? 1 : 2;
    column.gauge = done ? "Fini !" : e.state == hp::STATE_PASSED ? "C'est l'heure" : hpui::gaugeShort(e.slack);
    out.columns.push_back(column);
  }
  return out;
}

std::string markStep(const std::string& payload, const std::string& date, const std::string& step, bool done, int64_t nowMs) {
  DynamicJsonDocument old(payload.size() * 3 + 1024);
  const bool same = !payload.empty() && !deserializeJson(old, payload) && date == (old["date"] | "");
  DynamicJsonDocument doc(payload.size() * 3 + 2048);
  doc["date"] = date.c_str();
  JsonObject steps = doc.createNestedObject("steps");
  if (same)
    for (JsonPairConst pair : old["steps"].as<JsonObjectConst>()) steps[pair.key()] = pair.value().as<long long>();
  const int64_t previous = steps[step.c_str()] | 0LL;
  steps[step.c_str()] = static_cast<long long>(hp::nextMark(previous, done, nowMs));
  std::string out;
  serializeJson(doc, out);
  return out;
}

}  // namespace dash
