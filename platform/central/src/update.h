// Mise à jour du firmware depuis le site du projet (GitHub Pages), par la centrale elle-même.
// Le site publie pour chaque carte flash/<dossier>/manifest.json (version, md5 du firmware) et firmware.bin.
// Après une mise à jour, le nouveau firmware doit retrouver le Wi-Fi en moins de 3 min ; sinon (ou s'il plante
// avant), la puce revient au firmware précédent au redémarrage.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <string>

#ifndef HP_UPDATE_BASE
#define HP_UPDATE_BASE "https://lstux.github.io/HomePlanner/flash/"
#endif

struct HpUpdateInfo {
  String latest;        // dernière version publiée (vide : jamais lue)
  bool newer = false;   // plus récente que celle qui tourne
  uint32_t checkedAt = 0;  // millis() de la dernière lecture réussie
  String error;         // dernière erreur (lecture ou installation)
  String failed;        // version revenue en arrière : jamais réinstallée automatiquement
  bool autoNight = false;  // réglage de la maison : installation automatique la nuit
  bool pending = false;    // nouveau firmware pas encore validé
};

// Au démarrage : constate un retour arrière (tentative précédente) et lit l'état du firmware.
void hpUpdateBegin();
// Dans loop() : validation du nouveau firmware, lecture quotidienne, installation demandée ou de nuit.
// minute : minute locale de la journée (-1 si l'heure n'est pas connue).
void hpUpdateTick(bool online, int minute);
// Lit le manifest maintenant ; faux en cas d'erreur (voir hpUpdate().error).
bool hpUpdateCheck();
// Installe la dernière version au prochain tour de loop() (la réponse HTTP part d'abord).
void hpUpdateRequest();
bool hpUpdateRequested();
void hpUpdateSetAuto(bool on);
const HpUpdateInfo& hpUpdate();
void hpUpdateJson(JsonObject out);

#include "update_logic.h"
