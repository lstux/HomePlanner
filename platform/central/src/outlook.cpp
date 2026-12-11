#include "board_config.h"
#if HP_HAS_TOUCH
#include <ArduinoJson.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "life.h"

namespace hpui {
namespace {

// « 2026-12-11T10:15 » -> jour de la semaine de la date (0 = dimanche) ; -1 si le texte n'est pas une date.
int weekdayOf(const char* iso) {
  int y, m, d;
  if (!iso || sscanf(iso, "%d-%d-%d", &y, &m, &d) != 3 || m < 1 || m > 12) return -1;
  static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 3) --y;
  return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}
// Heure et minute du « T » : « 2026-12-11T08:12 » -> 492 ; -1 si absente.
int minuteOf(const char* iso) {
  const char* t = iso ? strchr(iso, 'T') : nullptr;
  int h, m;
  return t && sscanf(t + 1, "%d:%d", &h, &m) == 2 ? h * 60 + m : -1;
}
const char* text(JsonVariantConst v) { return v.as<const char*>(); }
int rounded(JsonVariantConst v, int fallback) { return v.is<double>() || v.is<int>() ? static_cast<int>(lround(v.as<double>())) : fallback; }

}  // namespace

std::string outlookUrl(double lat, double lon) {
  char place[64];
  snprintf(place, sizeof(place), "&latitude=%.2f&longitude=%.2f", lat, lon);
  return std::string("https://api.open-meteo.com/v1/forecast?") + (place + 1) +
         "&current=temperature_2m,apparent_temperature,weather_code,relative_humidity_2m,pressure_msl,wind_speed_10m,"
         "wind_gusts_10m,wind_direction_10m,is_day"
         "&hourly=temperature_2m,weather_code,precipitation_probability,is_day"
         "&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,precipitation_sum,"
         "wind_speed_10m_max,uv_index_max,sunrise,sunset"
         "&timezone=auto&forecast_days=5&forecast_hours=16";
}

bool parseOutlook(const char* json, Forecast& forecast, Outlook& outlook) {
  DynamicJsonDocument doc(24576);
  if (!json || deserializeJson(doc, json) || doc.overflowed()) return false;
  const JsonVariantConst daily = doc["daily"];
  const char* date = daily["time"][0];
  if (!date || !daily["weather_code"][0].is<int>() || !daily["temperature_2m_max"][0].is<double>() ||
      !daily["temperature_2m_min"][0].is<double>())
    return false;

  Forecast f;
  f.date = date;
  f.sky = skyOf(daily["weather_code"][0].as<int>());
  f.tmax = rounded(daily["temperature_2m_max"][0], 0);
  f.tmin = rounded(daily["temperature_2m_min"][0], 0);
  f.known = true;
  f.next = daily["weather_code"][1].is<int>() && daily["temperature_2m_max"][1].is<double>() && daily["temperature_2m_min"][1].is<double>();
  if (f.next) {
    f.next_sky = skyOf(daily["weather_code"][1].as<int>());
    f.next_tmax = rounded(daily["temperature_2m_max"][1], 0);
    f.next_tmin = rounded(daily["temperature_2m_min"][1], 0);
  }

  Outlook o;
  const JsonVariantConst now = doc["current"];
  if (now["temperature_2m"].is<double>() || now["temperature_2m"].is<int>()) {
    o.known = true;
    o.temp = rounded(now["temperature_2m"], 0);
    o.feels = rounded(now["apparent_temperature"], o.temp);
    o.sky = now["weather_code"].is<int>() ? skyOf(now["weather_code"].as<int>()) : f.sky;
    o.humidity = rounded(now["relative_humidity_2m"], -1);
    o.pressure = rounded(now["pressure_msl"], -1);
    o.wind = rounded(now["wind_speed_10m"], -1);
    o.gust = rounded(now["wind_gusts_10m"], -1);
    o.direction = rounded(now["wind_direction_10m"], -1);
    o.day = !now["is_day"].is<int>() || now["is_day"].as<int>() != 0;
  }

  // Heures : à partir de celle de la mesure courante (la réponse peut commencer à minuit).
  const JsonVariantConst hourly = doc["hourly"];
  const JsonArrayConst times = hourly["time"].as<JsonArrayConst>();
  const char* nowTime = now["time"];
  size_t first = 0;
  if (nowTime) while (first < times.size() && strncmp(text(times[first]) ? text(times[first]) : "", nowTime, 13) < 0) ++first;
  for (size_t i = first; i < times.size() && o.hours.size() < 16; ++i) {
    const int minute = minuteOf(text(times[i]));
    if (minute < 0 || !hourly["temperature_2m"][i].is<double>()) continue;
    HourFc h;
    h.hour = minute / 60;
    h.temp = rounded(hourly["temperature_2m"][i], 0);
    h.sky = hourly["weather_code"][i].is<int>() ? skyOf(hourly["weather_code"][i].as<int>()) : CLOUD;
    h.pop = rounded(hourly["precipitation_probability"][i], -1);
    h.day = !hourly["is_day"][i].is<int>() || hourly["is_day"][i].as<int>() != 0;
    o.hours.push_back(h);
  }

  const JsonArrayConst dates = daily["time"].as<JsonArrayConst>();
  for (size_t i = 0; i < dates.size() && o.days.size() < 5; ++i) {
    if (!daily["weather_code"][i].is<int>() || !daily["temperature_2m_max"][i].is<double>() || !daily["temperature_2m_min"][i].is<double>()) continue;
    DayFc d;
    d.weekday = weekdayOf(text(dates[i]));
    d.sky = skyOf(daily["weather_code"][i].as<int>());
    d.tmax = rounded(daily["temperature_2m_max"][i], 0);
    d.tmin = rounded(daily["temperature_2m_min"][i], 0);
    d.pop = rounded(daily["precipitation_probability_max"][i], -1);
    d.rain_tenths = daily["precipitation_sum"][i].is<double>() ? static_cast<int>(lround(daily["precipitation_sum"][i].as<double>() * 10)) : -1;
    d.wind = rounded(daily["wind_speed_10m_max"][i], -1);
    d.uv = rounded(daily["uv_index_max"][i], -1);
    d.sunrise = minuteOf(text(daily["sunrise"][i]));
    d.sunset = minuteOf(text(daily["sunset"][i]));
    o.days.push_back(d);
  }

  forecast = f;
  outlook = o;
  return true;
}

}  // namespace hpui
#endif
