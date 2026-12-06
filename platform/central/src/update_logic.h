// Partie portable de la mise à jour (testée sur PC) : versions, réglage de la maison, créneau de nuit.
#pragma once

#include <cstdint>
#include <string>

// « 0.17.0-prototype » est-il plus récent que « 0.16.0-prototype » ? Faux si l'une est illisible.
bool hpNewerVersion(const char* candidate, const char* current);
// Réglage « updates.auto » de la config « family » (faux par défaut).
bool hpUpdateAutoFrom(const std::string& familyJson);
// Minute de la nuit (entre 3 h et 5 h) où cette centrale s'installe : étalée selon son adresse MAC.
int hpNightMinute(std::uint64_t mac);
bool hpInNightSlot(int minute, int slot);
