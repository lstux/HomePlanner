// Ce que chaque carte fournit (boards/<carte>/board.cpp). L'affichage passe par lcdBlit (draw.h).
#pragma once
#include <Arduino.h>
#include "board_config.h"

// Accès à distance par le relais (remote.cpp) : par défaut sur les cartes tactiles ; une carte peut l'activer dans board_config.h.
#ifndef HP_HAS_RELAY
#define HP_HAS_RELAY HP_HAS_TOUCH
#endif

void boardPower();               // à appeler en premier : maintient l'alimentation si la carte le demande
bool boardInit();                // écran (et tactile) prêts, écran noir
void lcdBacklight(uint8_t percent);
bool sdMount();                  // monte la microSD sur SD_MOUNT, sans jamais la formater
bool sdMounted();
#ifdef HP_CAN_FLIP
void boardFlip(bool flipped);    // retourne l'écran de 180° (le toucher suit)
#endif
#ifdef HP_HAS_BATTERY
int boardBatteryPercent();  // niveau de la batterie (0 à 100), -1 sans batterie ou sans mesure
int boardBatteryMv();
#endif
#ifdef HP_PIN_CONFIG
void boardPinsCommand(const String& line);  // commande série « pins » : montre ou change les broches (cartes au câblage libre)
#endif
#ifdef HP_AUX_KEYS
int boardKeys();  // boutons retour (1), haut (2), bas (4) relâchés depuis l'appel précédent
#endif
#ifdef HP_EPAPER
bool boardTouchPresent();        // un panneau tactile répond sur le connecteur (cartes où il est optionnel)
#endif
#if HP_HAS_TOUCH
// true tant que l'écran est touché ; x, y en pixels de l'écran, raw* : valeurs brutes du contrôleur.
bool touchRead(int& x, int& y, int& rawA, int& rawB);
#endif
