// Tableau de bord des centrales tactiles en paysage : cinq onglets en bas et des zones à toucher.
#pragma once
#include "dash.h"
#include "screen.h"

// Capteur d'ambiance de la centrale (BMP/BME) : dixièmes de °C, % d'humidité et hPa ; -1 : non mesuré.
struct HpEnv {
  bool known = false;
  int tenths = 0, humidity = -1, pressure = -1;
};

struct HpDash {
  dash::Tab tab = dash::HOME;
  size_t page = 0;
  int minute = -1, day = 0, month = 0, weekday = 0;  // weekday : 0 = dimanche ; minute -1 : heure inconnue
  hpui::Forecast weather;                             // known faux : pas de prévision pour aujourd'hui
  hpui::Outlook outlook;                              // météo détaillée (onglet Météo)
  HpEnv env;                                          // la maison, mesurée par la centrale
  std::vector<dash::Day> agenda;
  std::vector<dash::Item> shopping;                   // dans l'ordre à afficher
  std::vector<dash::Item> todo;                       // la liste « À faire », de même
  dash::Routine routine;
  bool live = false;                                  // une routine est en cours : jauges affichées
  HpBins bins = BINS_NONE;
  std::string binsWhen, binsNames;
  bool satellite = false;                             // pas d'appairage de téléphone sur un satellite
  bool place = false;                                 // un lieu est choisi pour la météo
  int battery = -1;                                   // batterie en % (par pas de 5), -1 : pas de batterie
};

enum HpAction { ACT_NONE, ACT_TAB, ACT_BINS, ACT_STEP, ACT_ITEM, ACT_PAGE, ACT_PAIR, ACT_INFO, ACT_OFF };
// arg : onglet (ACT_TAB), colonne (ACT_STEP), article (ACT_ITEM) ou page (ACT_PAGE) ; step : étape (ACT_STEP).
struct HpHit {
  HpAction action = ACT_NONE;
  int arg = 0, step = 0;
};

// Résumé de ce qui est visible : l'écran n'est redessiné que quand il change.
std::string hpDashSignature(const HpDash& dash);
// Dessine l'onglet ; rend le numéro de page réellement affiché (ramené dans les bornes).
size_t hpDashDraw(const HpDash& dash);
// Ce qui se trouve à cet endroit du dernier écran dessiné par hpDashDraw.
HpHit hpDashHit(int x, int y);
