// Écran OLED de la carte, pour screen_oled.cpp.
#pragma once
#include <U8g2lib.h>

U8G2& hpOled();
bool hpOledReady();  // faux si l'écran n'a pas répondu au démarrage
