// Ce que raconte la veille : où en sont les routines, la météo du jour, et quoi montrer quand.
// Logique portable, testée sur ordinateur.
#pragma once
#include <stdint.h>
#include <map>
#include <string>
#include <vector>

#include "../../twatch/homeplanner/hp_core.h"

namespace hpui {

constexpr int BEFORE_MIN = 60, AFTER_MIN = 15;
constexpr uint32_t MEMBER_MS = 10000, CLOCK_MS = 20000, WEATHER_MS = 5000;
// Heure française, règle POSIX : été du dernier dimanche de mars au dernier dimanche
// d'octobre (la « semaine 5 » veut dire la dernière).
constexpr const char* TZ_FRANCE = "CET-1CEST,M3.5.0,M10.5.0/3";

enum Mood { BRAVO, CONTENT, THINK, COMFORT };
// Pose liée à l'étape en cours (comme dans la WebApp : STEP_POSES) ; seulement quand tout va bien.
// POSE_SLEEP n'est liée à aucune étape : c'est la mascotte qui dort, à l'accueil la nuit (cartes tactiles).
enum Pose { POSE_NONE, POSE_WAKE, POSE_EAT, POSE_TEETH, POSE_BATH, POSE_PYJAMA, POSE_SLEEP };
Pose poseOfStep(const std::string& stepId);

struct RoutineView {
  std::string name;    // prénom
  std::string target;  // dernière étape de la routine : « Chaussures et manteau », « Départ »...
  int target_minute = 0;  // son heure (l'échéance de la routine)
  int slack = 0;  // secondes d'avance
  Mood mood = CONTENT;
  Pose pose = POSE_NONE;
  bool done = false;
  bool passed = false;
};

struct Moment {
  std::string date;  // YYYY-MM-DD
  int weekday = 0;   // 0 = dimanche
  int minute = 0;
  int64_t ms = 0;  // depuis 1970
};

// progress : « membre/routine » -> contenu de l'entité de progression.
std::vector<RoutineView> routineViews(const hp::Config& config, const std::map<std::string, std::string>& progress,
                                      const Moment& now);

// Texte court de la jauge : « PILE POIL », « +5 MIN », « -1 H 05 ».
std::string gaugeShort(int slack_seconds);

enum Sky { SUN, PARTLY, CLOUD, FOG, RAIN, SNOW, STORM };
Sky skyOf(int weather_code);

struct Forecast {
  bool known = false;
  std::string date;
  Sky sky = CLOUD;
  int tmin = 0, tmax = 0;
  bool next = false;  // prévision du lendemain connue
  Sky next_sky = CLOUD;
  int next_tmin = 0, next_tmax = 0;
};
// Météo détaillée des centrales tactiles (maintenant, prochaines heures, jours à venir) : Open-Meteo, même requête.
struct HourFc {
  int hour = 0, temp = 0, pop = -1;  // heure locale 0-23, °C, probabilité de pluie en % (-1 : inconnue)
  Sky sky = CLOUD;
  bool day = true;
};
struct DayFc {
  int weekday = 0, tmin = 0, tmax = 0, pop = -1, rain_tenths = -1, wind = -1, uv = -1;  // 0 = dimanche ; mm x 10 ; km/h ; indice UV
  int sunrise = -1, sunset = -1;                                                        // minutes depuis minuit
  Sky sky = CLOUD;
};
struct Outlook {
  bool known = false;
  int temp = 0, feels = 0, humidity = -1, pressure = -1, wind = -1, gust = -1, direction = -1;  // °C, %, hPa, km/h, degrés
  Sky sky = CLOUD;
  bool day = true;
  std::vector<HourFc> hours;  // à partir de l'heure courante
  std::vector<DayFc> days;    // aujourd'hui en premier
};
std::string outlookUrl(double lat, double lon);
// Remplit la prévision simple (aujourd'hui, demain) et la météo détaillée à partir de la même réponse.
bool parseOutlook(const char* json, Forecast& forecast, Outlook& outlook);

// Ville choisie dans l'application (réglages partagés) ; false si aucune.
bool weatherPlace(const char* config_json, double& lat, double& lon);
std::string forecastUrl(double lat, double lon);
bool parseForecast(const char* json, Forecast& out);

enum Page { PAGE_CLOCK, PAGE_WEATHER, PAGE_ROUTINE };
// Routines en cours : les prénoms se relaient. Sinon l'heure, et la météo plus brièvement.
Page idlePage(uint32_t now_ms, size_t routines, bool weather, size_t& index);

}  // namespace hpui
