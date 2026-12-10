#pragma once
#include <Arduino.h>
#define HP_MAX_NETS 5
struct HpNetwork { String ssid; String password; };
struct HpConfig { HpNetwork networks[HP_MAX_NETS]; uint8_t count=0; String apSsid; String apPassword; String hostname; bool apCustom=false; };
// Mot de passe du point d'accès : vide (réseau ouvert) tant qu'aucun Wi-Fi n'est enregistré et que personne n'en a choisi un.
String hpApPassword();
bool hpApOpen();
void hpApSetPassword(const String& password);  // moins de 8 caractères : retour au défaut
extern HpConfig hpConfig;
void hpConfigLoad(); void hpConfigSave(); void hpConfigClear(); void hpConfigAddNetwork(const String&,const String&);
