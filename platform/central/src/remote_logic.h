// Partie portable de l'accès à distance par le relais (testée sur PC) : adresse, requêtes reçues, réponse.
// Le relais n'est pas digne de confiance pour ce que la centrale exécute : elle revérifie le chemin elle-même.
#pragma once

#include <string>

struct HpRemoteRequest {
  std::string id, method, path, key, body;
};

// Adresse du relais : https:// obligatoire, sans espace ni requête ; rend l'adresse sans « / » final (vide si refusée).
std::string hpRemoteNormalizeUrl(const std::string& url);
// Identifiant du foyer : 2 à 32 caractères, minuscules, chiffres, - et _ (comme sur le relais).
bool hpRemoteHouseholdOk(const std::string& id);
// Seules ces requêtes sont exécutées pour un téléphone distant : jamais le jumelage, la mise à jour ni l'admission d'un satellite.
bool hpRemotePathAllowed(const std::string& method, const std::string& path);
// Lit une requête reçue du relais ; faux si elle est mal formée ou refusée.
bool hpRemoteParseRequest(const std::string& json, HpRemoteRequest& out);
// Réponse à renvoyer au relais.
std::string hpRemoteReplyJson(int status, const std::string& contentType, const std::string& body);
