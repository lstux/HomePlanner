// Messagerie du foyer (ADR-011) : stockage des messages dans un fichier à part, hors du cœur de synchro (qui garde toutes
// ses entités en mémoire vive). Portable (stdio + ArduinoJson) : testé sur PC (tests/messages_tests.cpp).
//
// Une ligne JSON par enregistrement, numérotée par une séquence croissante « s » :
//   {"s":12,"t":"m","id":"…","c":"foyer","a":"m1","at":1734500000,"x":"texte"}  message
//   {"s":13,"t":"d","id":"…","c":"foyer","a":"m1","at":…}                       suppression par son auteur
//   {"s":14,"t":"r","c":"foyer","a":"m1","u":"<id du dernier message lu>","at":…} accusé de lecture
// En mémoire : la dernière séquence et les messages supprimés (peu nombreux). Le reste est relu dans le fichier à la demande.
#pragma once
#ifdef ARDUINO
#include "board_config.h"
#endif
// Messagerie présente sur la carte ? La Waveshare C6 n'a pas la place dans son emplacement de firmware (HP_HAS_MESSAGES 0).
#ifndef HP_HAS_MESSAGES
#define HP_HAS_MESSAGES 1
#endif
#include <stdint.h>
#include <set>
#include <string>

namespace hpmsg {

constexpr int64_t kKeepSeconds = 30 * 86400;  // conservation : 30 jours
constexpr int64_t kAheadSeconds = 300;        // heure d'un message : au plus 5 minutes d'avance sur la centrale
constexpr size_t kMaxChars = 1000;            // caractères (UTF-8) d'un message
constexpr size_t kMaxLine = 4096;             // une ligne du fichier, échappements compris
constexpr int64_t kClockKnown = 1700000000;   // en dessous : l'heure de la centrale n'est pas encore réglée

// Qui appelle : le membre de l'appareil et s'il est adulte (validé ou admin).
struct Who {
  std::string member;
  bool adult = false;
};

bool idOk(const std::string& id);          // identifiant d'un message ou d'un membre : [A-Za-z0-9_-], 1 à 40
bool convOk(const std::string& conv);      // « foyer », « adultes », « dm.<a>.<b> » (a < b)
bool canSee(const std::string& conv, const Who& who);
std::string dmOf(const std::string& a, const std::string& b);  // conversation privée de deux membres
size_t utf8Length(const std::string& text);

enum Result { OK, DUPLICATE, INVALID, FORBIDDEN, AHEAD, NOT_FOUND, STORAGE };
const char* resultText(Result r);

class Store {
 public:
  explicit Store(std::string path) : path_(std::move(path)) {}
  // Relit le fichier (s'il existe) : dernière séquence et suppressions. Faux si le fichier est illisible.
  bool open();
  bool ready() const { return ready_; }
  uint64_t lastSeq() const { return last_; }

  Result post(const Who& who, const std::string& id, const std::string& conv, int64_t at, const std::string& text, int64_t now);
  Result remove(const Who& who, const std::string& id, int64_t now);
  Result read(const Who& who, const std::string& conv, const std::string& upto, int64_t now);
  // Les enregistrements après « since » que « who » a le droit de voir, en JSON :
  // {"ok":true,"items":[…],"next":<séquence où reprendre>,"more":<il en reste>,"last":<dernière séquence>}.
  // « items » s'arrête avant de dépasser maxBytes.
  std::string since(const Who& who, uint64_t since, size_t maxBytes) const;
  // Récrit le fichier sans ce qui a plus de 30 jours (messages, suppressions) et avec un seul accusé par membre et conversation.
  // Ne fait rien tant que l'heure n'est pas connue. Vrai si le fichier a été récrit.
  bool purge(int64_t now);

 private:
  bool append(const std::string& line);
  bool findMessage(const std::string& id, std::string* conv, std::string* author) const;
  std::string path_;
  bool ready_ = false;
  uint64_t last_ = 0;
  std::set<std::string> deleted_;
};

}  // namespace hpmsg
