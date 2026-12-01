// Poubelles : rappel, jours fériés, « sortie », courses. Compilé sur ordinateur avec ArduinoJson.
#include <assert.h>
#include <stdio.h>
#include "bins.h"

using namespace hpbins;

int main() {
  const std::string none;  // réglage d'origine : tri un jeudi sur deux, ordures chaque mardi
  assert(dayNumber(1970, 1, 1) == 0 && weekday(dayNumber(2026, 12, 1)) == 2 && isoDay(dayNumber(2027, 3, 29)) == "2027-03-29");
  assert(isHoliday(dayNumber(2027, 3, 29)) && isHoliday(dayNumber(2026, 12, 25)) && !isHoliday(dayNumber(2026, 12, 24)));

  // Lundi 30/11/2026 : rien avant 18 h, puis le rappel de la veille pour mardi.
  Reminder r = reminder(none, "", 2026, 11, 30, 12);
  assert(r.when == WHEN_NONE && r.items.empty());
  r = reminder(none, "", 2026, 11, 30, 18);
  assert(r.when == WHEN_EVE && r.items.size() == 1 && r.items[0].name == "Ordures ménagères" && r.items[0].key == "reste.2026-12-01");
  // Le jour même, jusqu'à 16 h seulement.
  r = reminder(none, "", 2026, 12, 1, 7);
  assert(r.when == WHEN_DAY && r.items.size() == 1);
  assert(reminder(none, "", 2026, 12, 1, 16).when == WHEN_NONE);
  assert(reminder(none, "", 2026, 12, 1, 19).when == WHEN_NONE);  // mardi soir : rien (le tri est jeudi 10)
  // La veille du jeudi 10/12 : le tri.
  r = reminder(none, "", 2026, 12, 9, 20);
  assert(r.when == WHEN_EVE && r.items.size() == 1 && r.items[0].name == "Tri" && r.items[0].key == "tri.2026-12-10");
  assert(reminder(none, "", 2026, 12, 2, 20).when == WHEN_NONE);  // pas de tri le jeudi 3

  // Sorti : le rappel disparaît ; remis, il revient.
  const std::string out = mark("", {"reste.2026-12-01"}, true, 1000);
  assert(reminder(none, out, 2026, 11, 30, 19).when == WHEN_NONE);
  assert(reminder(none, out, 2026, 12, 1, 7).when == WHEN_NONE);
  const std::string back = mark(out, {"reste.2026-12-01"}, false, 2000);
  assert(reminder(none, back, 2026, 12, 1, 7).when == WHEN_DAY);
  assert(back.find("\"t\":2000") != std::string::npos);
  assert(mark(back, {"reste.2026-12-01"}, true, 10).find("\"t\":2001") != std::string::npos);  // t ne recule jamais

  // Lundi de Pâques 2027 : le mardi 30/03 est repoussé au mercredi 31/03 (si « shift » est activé).
  const std::string shifted = R"({"bins":{"shift":true,"rules":[{"id":"reste","name":"Ordures","from":"2026-11-24","every":1}]}})";
  r = reminder(shifted, "", 2027, 3, 30, 8);
  assert(r.when == WHEN_NONE);
  r = reminder(shifted, "", 2027, 3, 30, 19);
  assert(r.when == WHEN_EVE && r.items.size() == 1 && r.items[0].key == "reste.2027-03-30");
  r = reminder(shifted, "", 2027, 3, 31, 7);
  assert(r.when == WHEN_DAY);
  const std::string fixedDay = R"({"bins":{"shift":false,"rules":[{"id":"reste","name":"Ordures","from":"2026-11-24","every":1}]}})";
  assert(reminder(fixedDay, "", 2027, 3, 30, 8).when == WHEN_DAY);
  // Ramassage sauté ou déplacé dans la liste.
  const std::string skip = R"({"items":{"reste.2026-12-01":{"skip":true,"t":5}}})";
  assert(reminder(none, skip, 2026, 12, 1, 7).when == WHEN_NONE);
  const std::string moved = R"({"items":{"reste.2026-12-01":{"move":"2026-12-02","t":5}}})";
  assert(reminder(none, moved, 2026, 12, 1, 7).when == WHEN_NONE && reminder(none, moved, 2026, 12, 2, 7).when == WHEN_DAY);
  // Réglage illisible : réglage d'origine.
  assert(reminder("pas du json", "", 2026, 12, 1, 7).when == WHEN_DAY);

  // Courses : ni groupes, ni articles cochés ou supprimés.
  const std::string shop = R"({"items":{"a":{"name":"Lait","t":1},"b":{"name":"Pain","done":true,"t":1},"c":{"name":"Rayon","group":1,"t":1},"d":{"t":2,"x":1},"e":{"name":"Oeufs","t":3}}})";
  assert(shoppingCount(shop) == 2 && shoppingCount("") == -1 && shoppingCount("{") == -1);
  puts("bins tests OK");
  return 0;
}
