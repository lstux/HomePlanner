#include "update_logic.h"

#include <ArduinoJson.h>
#include <cstdio>

namespace {
bool parse(const char* text, int v[3]) {
  if (!text) return false;
  char rest = 0;
  return std::sscanf(text, "%d.%d.%d%c", &v[0], &v[1], &v[2], &rest) >= 3 && v[0] >= 0 && v[1] >= 0 && v[2] >= 0;
}
}  // namespace

bool hpNewerVersion(const char* candidate, const char* current) {
  int a[3], b[3];
  if (!parse(candidate, a) || !parse(current, b)) return false;
  for (int i = 0; i < 3; i++)
    if (a[i] != b[i]) return a[i] > b[i];
  return false;
}

bool hpUpdateAutoFrom(const std::string& familyJson) {
  if (familyJson.empty()) return false;
  StaticJsonDocument<64> filter;
  filter["updates"]["auto"] = true;
  DynamicJsonDocument doc(512);
  if (deserializeJson(doc, familyJson, DeserializationOption::Filter(filter))) return false;
  return doc["updates"]["auto"] == true;
}

int hpNightMinute(std::uint64_t mac) { return 3 * 60 + static_cast<int>(mac % 90); }  // 3 h 00 à 4 h 29

// Une demi-heure pour tenter sa chance (Wi-Fi coupé, heure approximative...).
bool hpInNightSlot(int minute, int slot) { return minute >= slot && minute < slot + 30; }
