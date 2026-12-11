// Lecture de la réponse Open-Meteo détaillée (cartes tactiles) : maintenant, heures, jours.
#include <assert.h>
#include <stdio.h>
#include <string>

#include "board_config.h"
#include "life.h"

static std::string sample(bool fromMidnight) {
  std::string hours = "[", temps = "[", codes = "[", pops = "[", days = "[";
  const int first = fromMidnight ? 0 : 10;
  for (int h = first; h < 24; ++h) {
    char t[32];
    snprintf(t, sizeof(t), "\"2026-12-11T%02d:00\"", h);
    const char* sep = h == first ? "" : ",";
    hours += sep + std::string(t);
    temps += sep + std::to_string(h / 2) + ".4";
    codes += sep + std::string(h < 14 ? "61" : "3");
    pops += sep + std::to_string(h * 3);
    days += sep + std::string("1");
  }
  hours += "]"; temps += "]"; codes += "]"; pops += "]"; days += "]";
  return std::string("{\"current\":{\"time\":\"2026-12-11T10:15\",\"temperature_2m\":11.6,\"apparent_temperature\":8.7,\"weather_code\":61,"
                     "\"relative_humidity_2m\":82,\"pressure_msl\":1011.8,\"wind_speed_10m\":17.6,\"wind_gusts_10m\":39.5,"
                     "\"wind_direction_10m\":230,\"is_day\":1},"
                     "\"hourly\":{\"time\":") + hours + ",\"temperature_2m\":" + temps + ",\"weather_code\":" + codes +
         ",\"precipitation_probability\":" + pops + ",\"is_day\":" + days + "}," +
         "\"daily\":{\"time\":[\"2026-12-11\",\"2026-12-12\",\"2026-12-13\",\"2026-12-14\",\"2026-12-15\"],"
         "\"weather_code\":[61,3,0,95,71],\"temperature_2m_max\":[12.4,9.6,8.1,10.0,2.2],\"temperature_2m_min\":[6.5,4.4,1.2,3.9,-1.6],"
         "\"precipitation_probability_max\":[85,40,5,70,60],\"precipitation_sum\":[3.24,0.0,0.0,6.5,1.0],"
         "\"wind_speed_10m_max\":[25.1,18,12,40,22],\"uv_index_max\":[0.9,1.2,1.5,0.7,0.5],"
         "\"sunrise\":[\"2026-12-11T08:12\",\"2026-12-12T08:13\",\"2026-12-13T08:14\",\"2026-12-14T08:15\",\"2026-12-15T08:16\"],"
         "\"sunset\":[\"2026-12-11T17:03\",\"2026-12-12T17:03\",\"2026-12-13T17:03\",\"2026-12-14T17:03\",\"2026-12-15T17:04\"]}}";
}

int main() {
  for (bool fromMidnight : {false, true}) {
    hpui::Forecast f;
    hpui::Outlook o;
    assert(hpui::parseOutlook(sample(fromMidnight).c_str(), f, o));
    // prévision simple, comme avant
    assert(f.known && f.date == "2026-12-11" && f.sky == hpui::RAIN && f.tmax == 12 && f.tmin == 7 /* 6,5 arrondi */);
    assert(f.next && f.next_sky == hpui::CLOUD && f.next_tmax == 10 && f.next_tmin == 4);
    // maintenant
    assert(o.known && o.temp == 12 && o.feels == 9 && o.humidity == 82 && o.pressure == 1012 && o.wind == 18 && o.gust == 40);
    assert(o.direction == 230 && o.sky == hpui::RAIN && o.day);
    // heures : la première est celle de la mesure, même si la réponse commence à minuit
    fprintf(stderr, "hours=%zu first=%d\n", o.hours.size(), o.hours.empty() ? -1 : o.hours[0].hour);
    assert(o.hours.size() == 14u);
    assert(o.hours[0].hour == 10 && o.hours[0].temp == 5 && o.hours[0].pop == 30 && o.hours[0].sky == hpui::RAIN);
    assert(o.hours[13].hour == 23 && o.hours[13].sky == hpui::CLOUD);
    // jours
    assert(o.days.size() == 5);
    assert(o.days[0].weekday == 5);  // vendredi 11 décembre 2026
    assert(o.days[1].weekday == 6 && o.days[2].weekday == 0);
    assert(o.days[0].pop == 85 && o.days[0].rain_tenths == 32 && o.days[0].wind == 25 && o.days[0].uv == 1);
    assert(o.days[0].sunrise == 8 * 60 + 12 && o.days[0].sunset == 17 * 60 + 3);
    assert(o.days[3].sky == hpui::STORM && o.days[4].sky == hpui::SNOW && o.days[4].tmin == -2);
  }
  // Réponses inutilisables : rien n'est modifié.
  hpui::Forecast f;
  hpui::Outlook o;
  o.temp = 99;
  assert(!hpui::parseOutlook("", f, o) && !hpui::parseOutlook("{}", f, o) && !hpui::parseOutlook("{\"daily\":{}}", f, o));
  assert(!f.known && o.temp == 99);
  // Sans mesure courante : la prévision reste utilisable, sans détail.
  std::string noCurrent = sample(false);
  noCurrent.replace(noCurrent.find("\"temperature_2m\":11.6"), 20, "\"temperature_2x\":11.6");
  assert(hpui::parseOutlook(noCurrent.c_str(), f, o) && f.known && !o.known);
  const std::string url = hpui::outlookUrl(48.8566, 2.3522);
  assert(url.find("latitude=48.86&longitude=2.35") != std::string::npos && url.find("?&") == std::string::npos);
  assert(url.find("forecast_days=5") != std::string::npos && url.find("sunrise") != std::string::npos);
  printf("outlook tests OK\n");
  return 0;
}
