// Écrans de la centrale. Portable : dessine avec draw.h.
#pragma once
#include "life.h"
#include "screen_state.h"

struct HpStatus {
  bool sd = false, journal = false, ap = false;
  bool satellite = false, primaryOk = false;  // satellite : lit les données d'une autre centrale (primary : son adresse)
  const char* primary = "";
  const char* ip = "";
  const char* wifi = "";
  const char* host = "";
  const char* key = "";
};

void hpScreenMessage(const char* title, const char* detail = "");
void hpScreenInfo(const HpStatus& status);
void hpScreenPairing(const char* key);
// Poubelles à sortir : DUE (rappel en cours, un toucher les valide), DONE (sorties, un toucher annule pendant 1 minute).
enum HpBins { BINS_NONE, BINS_DUE, BINS_DONE };
// Ce que montre l'accueil. minute : minutes depuis minuit, -1 tant que l'heure est inconnue.
struct HpHome {
  int minute = -1, day = 0, month = 0, weekday = 0;  // weekday : 0 = dimanche
  bool weather = false;                              // prévision du jour connue
  hpui::Sky sky = hpui::CLOUD;
  int tmin = 0, tmax = 0;
  int shopping = -1;                                 // articles de courses à acheter ; -1 : inconnu
  HpBins bins = BINS_NONE;
  const char* binsWhen = "";                         // « Ce soir », « Ce matin »
  const char* binsNames = "";                        // « Tri · Ordures ménagères »
};
void hpScreenIdle(const HpHome& home);
void hpScreenRoutine(int minute, const hpui::RoutineView& view, HpBins bins = BINS_NONE);
// Le bouton des poubelles est-il à cet endroit de l'écran affiché ? (écrans tactiles en paysage seulement)
bool hpBinsHit(int x, int y);
void hpScreenWeather(int minute, const hpui::Forecast& forecast);
// Bouton touché sur l'écran des infos (écrans tactiles) ; mode : ce qui est affiché, ap : point d'accès.
hpui::Tap hpTapZone(hpui::Mode mode, bool ap, int x, int y);
