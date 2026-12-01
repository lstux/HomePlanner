// Plusieurs centrales dans la même maison.
//
// La première centrale (la « principale ») garde tout : carte SD, appareils appairés, adresse homeplanner.local.
// Une centrale neuve qui en trouve une sur le réseau demande à la rejoindre (acceptée par BOOT ou par un adulte
// sur son téléphone) et devient un « satellite » : elle relit les données de la principale et les affiche,
// sans carte SD ni appairage de téléphone. Téléphones et montre restent liés à la principale.
#pragma once
#include <Arduino.h>
#include <functional>
#include "home/journal_rotation.h"
#include <map>
#include <string>

enum HpPeerState { PEER_NONE, PEER_SEARCH, PEER_WAITING, PEER_SATELLITE };

// Données relues sur la principale (satellite seulement).
struct HpMirror {
  std::string family;                          // réglages du foyer (JSON)
  std::map<std::string, std::string> progress;  // cases cochées par membre, routine et jour
  std::string bins, shopping;                   // listes « bins » (poubelles sorties) et « shopping » (courses), en JSON
  uint32_t binsRevision = 0;                   // révision de « bins » sur la centrale principale
  uint64_t sequence = 0;
  bool known = false;
  bool reachable = false;
};

// À l'allumage : lit la mémoire de la centrale. Vrai si elle est déjà un satellite.
bool hpPeerLoad();
bool hpIsSatellite();
// Un téléphone muni de cette clé est-il admin de la maison ? Demandé à la principale (pour la mise à jour d'un satellite).
bool hpPeerAdminCheck(const char* phoneKey);
// Ce satellite devient la principale (ancienne principale en panne ou remplacée) : il oublie l'ancienne, ne cherche pas
// de centrale au prochain démarrage et lit sa carte SD (journal et appareils). Redémarre.
void hpPeerPromote();
// Vrai une seule fois après hpPeerPromote() : pas de recherche de principale à ce démarrage.
bool hpPeerSkipSearch();
// Un satellite qui a une carte SD y garde une copie du journal de la principale : voir hpPeerTick().
void hpPeerReplicaStore(home::JournalStore* store);
uint64_t hpReplicaSequence();
// Modifie la liste « bins » sur la centrale principale (poubelle sortie) : change() reçoit le texte actuel et rend le nouveau.
// Une écriture refusée par un conflit est reprise une fois avec les données à jour. Vrai si la principale a accepté.
bool hpPeerListUpdate(const char* id, const std::function<std::string(const std::string&)>& change);
// Nom réseau de ce satellite (« home-xxxx »), identique d'un démarrage à l'autre.
String hpPeerHostname();
// Adresse de la principale (vide hors satellite).
const String& hpPrimaryAddress();
// Centrale neuve (rien d'enregistré) : cherche une principale sur le réseau, et si elle en trouve une, demande à la
// rejoindre. Vrai si une demande est en cours (cette centrale ne doit alors pas annoncer homeplanner.local).
bool hpPeerSearch();
// À appeler souvent depuis loop() ; wifi : connectée au réseau de la maison.
void hpPeerTick(bool wifi);
HpPeerState hpPeerState();
const HpMirror& hpMirror();
// Vrai une fois si la demande de rejoindre est restée sans réponse : la centrale reste seule (principale).
bool hpPeerGaveUp();
// Efface le lien avec la principale (la centrale redevient neuve au prochain démarrage).
void hpPeerForget();
