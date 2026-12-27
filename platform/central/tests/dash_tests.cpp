// Logique du tableau de bord (écrans tactiles) sur ordinateur.
#include <assert.h>
#include <stdio.h>
#include <string>

#include <ArduinoJson.h>

#include "dash.h"

using namespace dash;

static void testSettings() {
  ScreenSettings s = screenSettings("", "primary");
  assert(s.delay_ms == 30000 && s.off.size() == 1 && s.off[0].from == 21 * 60 && s.off[0].to == 6 * 60 + 30);
  assert(inOffWindow(s, 22 * 60) && inOffWindow(s, 0) && inOffWindow(s, 6 * 60 + 29) && !inOffWindow(s, 6 * 60 + 30));
  assert(inOffWindow(s, 21 * 60) && !inOffWindow(s, 20 * 60 + 59) && !inOffWindow(s, -1));
  const char* json =
      "{\"screens\":{\"primary\":{\"delay\":60,\"off\":[{\"from\":\"09:00\",\"to\":\"11:30\"},{\"from\":\"x\",\"to\":\"12:00\"}]},"
      "\"Centrale 1a2b\":{\"delay\":1,\"off\":[]}}}";
  s = screenSettings(json, "primary");
  assert(s.delay_ms == 60000 && s.off.size() == 1 && inOffWindow(s, 600) && !inOffWindow(s, 700) && !inOffWindow(s, 22 * 60));
  s = screenSettings(json, "Centrale 1a2b");
  assert(s.delay_ms == 10000 && s.off.empty() && !inOffWindow(s, 23 * 60));
  assert(screenSettings(json, "Centrale ffff").off.size() == 1);
  assert(screenSettings("pas du json", "primary").delay_ms == 30000);
  // Écran retourné : seulement si « flip » vaut vrai (absent, faux ou autre chose : à l'endroit).
  assert(!screenSettings("", "primary").flip && !s.flip && !screenSettings(json, "primary").flip);
  const char* flipped = "{\"screens\":{\"primary\":{\"delay\":30,\"flip\":true},\"b\":{\"flip\":\"oui\"},\"c\":{\"flip\":false,\"off\":[]}}}";
  assert(screenSettings(flipped, "primary").flip && screenSettings(flipped, "primary").off.size() == 1);
  assert(!screenSettings(flipped, "b").flip && !screenSettings(flipped, "c").flip);
}

static void testAgenda() {
  const char* family =
      "{\"members\":[{\"id\":\"a\",\"name\":\"Léo\",\"birth\":\"2018-12-03\",\"color\":\"#102030\"}],"
      "\"adults\":[{\"id\":\"p\",\"name\":\"Sam\"}]}";
  const std::vector<std::string> lists = {
      "{\"items\":{\"1\":{\"title\":\"Piscine\",\"date\":\"2026-12-01\",\"time\":\"19:30\",\"who\":[\"a\"]},"
      "\"2\":{\"title\":\"Passé\",\"date\":\"2026-12-01\",\"time\":\"08:00\"},"
      "\"3\":{\"title\":\"Effacé\",\"date\":\"2026-12-02\",\"x\":1},"
      "\"4\":{\"title\":\"Vacances\",\"date\":\"2026-11-30\",\"end\":\"2026-12-02\",\"maybe\":true}}}",
      "{\"items\":{\"5\":{\"title\":\"Fête\",\"date\":\"2020-12-10\",\"yearly\":true},"
      "\"6\":{\"title\":\"Loin\",\"date\":\"2027-03-01\"}}}",
      ""};
  const auto days = agenda(family, lists, "2026-12-01", 18 * 60);
  assert(days.size() == 4);
  assert(days[0].label == "Aujourd'hui" && days[0].events.size() == 2);
  assert(days[0].events[0].title == "Vacances (?)" && days[0].events[0].when.empty());
  assert(days[0].events[1].title == "Piscine" && days[0].events[1].when == "19:30" && days[0].events[1].color == 0x102030);
  assert(days[1].label == "Demain" && days[1].events.size() == 1);
  assert(days[2].label == "jeu. 3 déc." && days[2].events[0].title == "Anniversaire de Léo");
  assert(days[3].events[0].title == "Fête");
  assert(agenda(family, lists, "pas une date", 0).empty());
}

static void testShopping() {
  const std::string list =
      "{\"items\":{\"a\":{\"name\":\"Pain\",\"order\":2,\"t\":5},\"b\":{\"name\":\"Lait\",\"order\":1},"
      "\"c\":{\"name\":\"Riz\",\"done\":true},\"d\":{\"name\":\"Vieux\",\"x\":1},\"g\":{\"name\":\"Rayon\",\"group\":1}}}";
  std::vector<Item> items = shopping(list);
  assert(items.size() == 3 && items[0].id == "b" && items[1].id == "a" && items[2].id == "c" && items[2].done);
  const std::string marked = markItem(list, "b", true, 100);
  std::vector<Item> next = shopping(marked);
  assert(next[0].id == "a" && next[1].done);
  keepOrder(next, items);
  assert(next[0].id == "b" && next[0].done && next[1].id == "a" && next[2].id == "c");
  DynamicJsonDocument doc(2048);
  assert(!deserializeJson(doc, markItem(list, "a", true, 3)));
  assert(doc["items"]["a"]["t"] == 6 && doc["items"]["a"]["done"] == true);  // toujours plus récent
  assert(markItem(list, "d", true, 9) == list && markItem(list, "zz", true, 9) == list);
  assert(shopping("").empty());
}

static void testRoutine() {
  const char* family =
      "{\"version\":1,\"holidays\":false,\"members\":[{\"id\":\"a\",\"name\":\"Léo\"}],"
      "\"routines\":[{\"id\":\"m\",\"name\":\"Matin\",\"period\":\"morning\",\"days\":[2],\"deadline\":\"08:10\",\"deadlineLabel\":\"Départ\","
      "\"steps\":[{\"id\":\"w\",\"label\":\"Lever\",\"minutes\":5},{\"id\":\"x\",\"label\":\"Manger\",\"minutes\":10},"
      "{\"id\":\"y\",\"label\":\"Dents\",\"minutes\":5},{\"id\":\"z\",\"label\":\"Sac\",\"minutes\":2}]}]}";
  hpui::Moment now;
  now.date = "2026-12-01";
  now.weekday = 2;
  now.minute = 7 * 60 + 30;
  now.ms = 1796106600000LL;
  std::map<std::string, std::string> progress;
  Routine r = routine(family, progress, now);
  assert(r.title == "Matin · Départ 08:10" && r.columns.size() == 1);
  assert(r.columns[0].entity == "a/m" && r.columns[0].first == 0 && r.columns[0].steps[0].next && !r.columns[0].steps[0].done);
  std::string day = markStep("", now.date, "w", true, now.ms);
  day = markStep(day, now.date, "x", true, now.ms);
  progress["a/m"] = day;
  r = routine(family, progress, now);
  assert(r.columns[0].steps[1].done && r.columns[0].steps[2].next && r.columns[0].first == 1);
  progress["a/m"] = markStep(day, now.date, "x", false, now.ms + 1);
  r = routine(family, progress, now);
  assert(!r.columns[0].steps[1].done && r.columns[0].steps[1].next);
  // La progression d'un autre jour est remplacée.
  const std::string fresh = markStep(day, "2026-12-02", "y", true, now.ms);
  assert(fresh.find("2026-12-02") != std::string::npos && fresh.find("\"w\"") == std::string::npos);
  assert(routine("", progress, now).columns.empty());
  // Routines en pause : aucune colonne, jusqu'au jour indiqué (inclus).
  std::string pausedFamily = family;
  pausedFamily.replace(pausedFamily.find("\"holidays\":false"), 16, "\"pause\":true,\"pauseUntil\":\"2026-12-01\"");
  r = routine(pausedFamily, progress, now);
  assert(r.paused && r.columns.empty());
  now.date = "2026-12-08";
  assert(!routine(pausedFamily, progress, now).paused && routine(pausedFamily, progress, now).columns.size() == 1);
}

static void testNavigation() {
  Navigation n;
  assert(!n.update(false, 100000, 30000) && n.tab == HOME);
  n.open(SHOPPING, 100000);
  assert(!n.update(false, 129999, 30000) && n.update(false, 130000, 30000) && n.tab == HOME);
  n.open(AGENDA, 200000);
  assert(n.update(true, 200001, 30000) && n.tab == HOME);  // la routine commence : retour à l'accueil, qui montre l'étape
  n.open(SHOPPING, 210000);
  assert(!n.update(true, 220000, 30000) && n.tab == SHOPPING);  // on peut aller ailleurs
  n.touch(230000);
  assert(!n.update(true, 259999, 30000) && n.update(true, 260000, 30000) && n.tab == HOME);
  n.page = 1;
  assert(n.update(true, 300000, 30000) && n.page == 0);
  assert(!n.update(false, 300001, 30000) && n.tab == HOME);  // finie : on est déjà à l'accueil
}

int main() {
  testSettings();
  testAgenda();
  testShopping();
  testRoutine();
  testNavigation();
  puts("dash tests OK");
  return 0;
}
