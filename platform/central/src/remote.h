// Accès à la centrale hors de la maison : la centrale principale se connecte en sortie au relais (server/, écoute longue
// HTTPS) et exécute sur sa propre API les requêtes qu'il lui transmet. Aucun port à ouvrir sur la box.
// Réservé aux cartes tactiles (T-HMI, ONX) : la petite carte n'a plus de place dans son firmware.
#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "board.h"

struct HpRemoteInfo {
  bool supported = false;
  bool configured = false;
  String url, household;
  bool connected = false;  // le relais a répondu récemment
  String error;            // dernière erreur (vide si tout va bien)
  uint32_t lastOkSeconds = 0;  // il y a combien de secondes
  uint32_t served = 0;         // requêtes de téléphones traitées depuis le démarrage
};

#if HP_HAS_RELAY
// Au démarrage : lit les réglages (NVS).
void hpRemoteBegin();
// Dans loop() : online = Wi-Fi connecté, serveur HTTP lancé, centrale principale. Lance la tâche au besoin.
void hpRemoteTick(bool online);
// Enregistre l'accès (le secret n'est jamais relu) ; url vide : oublie tout. Faux si l'adresse ou l'identifiant est refusé.
bool hpRemoteApply(const String& url, const String& household, const String& secret, bool keepSecret);
HpRemoteInfo hpRemoteInfo();
#else
inline void hpRemoteBegin() {}
inline void hpRemoteTick(bool) {}
inline bool hpRemoteApply(const String&, const String&, const String&, bool) { return false; }
inline HpRemoteInfo hpRemoteInfo() { return HpRemoteInfo(); }
#endif

void hpRemoteInfoJson(JsonObject out);
