// Tableau de bord des centrales tactiles : réglages de l'écran, agenda, courses et étapes des routines.
// Logique portable, testée sur ordinateur. Mêmes règles que l'application (web/events.js, web/lists.js, web/routine.js).
#pragma once
#include <stdint.h>
#include <map>
#include <string>
#include <vector>

#include "life.h"

namespace dash {

// ---------- Réglages de l'écran (config « family » → screens → nom de la centrale) ----------
struct Window {
  int from = 0, to = 0;  // minutes depuis minuit ; from > to : la plage passe minuit
};
struct ScreenSettings {
  uint32_t delay_ms = 30000;  // sans toucher : retour à l'écran attendu, ou extinction pendant une plage
  std::vector<Window> off;    // plages d'extinction
  bool flip = false;          // écran retourné de 180° (cartes qui savent le faire : HP_CAN_FLIP)
};
// key : « primary » pour la principale, le nom de la centrale pour un satellite.
// Sans réglage : 30 s et extinction de 21 h à 6 h 30 ; une liste « off » vide veut dire jamais.
ScreenSettings screenSettings(const std::string& familyJson, const std::string& key);
// minute < 0 (heure inconnue) : jamais.
bool inOffWindow(const ScreenSettings& settings, int minute);

// ---------- Agenda ----------
struct Event {
  std::string title, when;  // when : « 19:30 » ou vide
  uint32_t color = 0xb8c7bb;  // 0xRRGGBB, couleur de la première personne concernée
};
struct Day {
  std::string label;  // « Aujourd'hui », « Demain », « jeu. 3 déc. »
  std::vector<Event> events;
};
// Les jours (aujourd'hui compris, sur « span » jours) qui ont quelque chose, anniversaires compris. Un rendez-vous
// d'aujourd'hui disparaît une heure après son début. lists : contenu des listes events0 à events7.
std::vector<Day> agenda(const std::string& familyJson, const std::vector<std::string>& lists, const std::string& today,
                        int minute, int span = 14);

// ---------- Courses ----------
struct Item {
  std::string id, name;
  bool done = false;
};
// Articles (sans les groupes) : à acheter d'abord, dans l'ordre choisi puis alphabétique.
std::vector<Item> shopping(const std::string& listJson);
// Garde l'ordre précédent des articles (les nouveaux à la fin).
void keepOrder(std::vector<Item>& items, const std::vector<Item>& previous);
// Nouveau contenu de la liste après avoir coché ou décoché un article ; nowMs : date de modification.
std::string markItem(const std::string& listJson, const std::string& id, bool done, uint64_t nowMs);

// ---------- Routines ----------
struct Step {
  std::string id, label;
  bool done = false, next = false;
};
struct Column {
  std::string name, entity;  // entity : « membre/routine », identifiant de la progression
  std::string gauge;         // « +6 min », « Fini ! »
  int percent = 0;           // jauge : -100 (retard) à 100 (avance)
  int tone = 0;              // 0 bien, 1 juste, 2 retard
  std::vector<Step> steps;   // toutes les étapes
  size_t first = 0;          // première étape à montrer (la précédente de l'étape en cours)
};
struct Routine {
  std::string title;  // « Soir d'école · Au lit 20:30 »
  bool paused = false;  // routines en pause : aucune colonne
  std::vector<Column> columns;
};
// La routine du moment pour chaque enfant ; progress : « membre/routine » → contenu de l'entité.
Routine routine(const std::string& familyJson, const std::map<std::string, std::string>& progress,
                const hpui::Moment& now, size_t shown = 3);
// Nouveau contenu de la progression du jour après avoir coché ou décoché une étape.
std::string markStep(const std::string& payload, const std::string& date, const std::string& step, bool done, int64_t nowMs);

// ---------- Navigation ----------
enum Tab { HOME, AGENDA, ROUTINE, SHOPPING, MORE, WEATHER, TODO };

class Navigation {
 public:
  Tab tab = HOME;
  size_t page = 0;  // page affichée de l'onglet
  void open(Tab next, uint32_t now) {
    tab = next;
    page = 0;
    touched_ = now;
  }
  void touch(uint32_t now) { touched_ = now; }
  // routine : une routine est en cours ; elle s'affiche quand elle commence et revient après le délai sans toucher.
  // Sans routine, on revient à l'accueil après le même délai. Vrai si l'écran a changé.
  bool update(bool routine, uint32_t now, uint32_t delay_ms) {
    const Tab rest = HOME;  // pendant une routine, l'accueil montre l'étape à valider (l'onglet Routine reste la liste)
    const bool started = routine && !routine_, ended = !routine && routine_;
    routine_ = routine;
    const bool idle = now - touched_ >= delay_ms;
    if (!started && !(ended && tab == ROUTINE) && !(idle && (tab != rest || page))) return false;
    tab = rest;
    page = 0;
    return true;
  }

 private:
  bool routine_ = false;
  uint32_t touched_ = 0;
};

}  // namespace dash
