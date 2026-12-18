#include "messages_logic.h"

#if HP_HAS_MESSAGES

#include <ArduinoJson.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <vector>

namespace hpmsg {
namespace {

bool idChar(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-'; }

// Séquence d'une ligne sans la décoder : toutes commencent par {"s":N.
uint64_t seqOf(const char* line) {
  if (strncmp(line, "{\"s\":", 5) != 0) return 0;
  return strtoull(line + 5, nullptr, 10);
}

// Lit le fichier ligne par ligne ; visit(ligne, longueur) rend faux pour s'arrêter.
template <typename F>
bool eachLine(const std::string& path, F visit) {
  FILE* f = fopen(path.c_str(), "r");
  if (!f) return false;
  std::vector<char> buffer(kMaxLine + 2);
  while (fgets(buffer.data(), static_cast<int>(buffer.size()), f)) {
    size_t n = strlen(buffer.data());
    if (n && buffer[n - 1] != '\n' && !feof(f)) {  // ligne trop longue : ignorée en entier
      int c;
      while ((c = fgetc(f)) != EOF && c != '\n') {
      }
      continue;
    }
    while (n && (buffer[n - 1] == '\n' || buffer[n - 1] == '\r')) buffer[--n] = 0;
    if (!n) continue;
    if (!visit(buffer.data(), n)) break;
  }
  fclose(f);
  return true;
}

}  // namespace

bool idOk(const std::string& id) {
  if (id.empty() || id.size() > 40) return false;
  for (char c : id)
    if (!idChar(c)) return false;
  return true;
}

bool convOk(const std::string& conv) {
  if (conv == "foyer" || conv == "adultes") return true;
  if (conv.compare(0, 3, "dm.") != 0) return false;
  const size_t dot = conv.find('.', 3);
  if (dot == std::string::npos) return false;
  const std::string a = conv.substr(3, dot - 3), b = conv.substr(dot + 1);
  return idOk(a) && idOk(b) && a < b;
}

std::string dmOf(const std::string& a, const std::string& b) { return a < b ? "dm." + a + "." + b : "dm." + b + "." + a; }

bool canSee(const std::string& conv, const Who& who) {
  if (who.member.empty() || !convOk(conv)) return false;
  if (conv == "foyer") return true;
  if (conv == "adultes") return who.adult;
  const size_t dot = conv.find('.', 3);
  return conv.substr(3, dot - 3) == who.member || conv.substr(dot + 1) == who.member;
}

size_t utf8Length(const std::string& text) {
  size_t n = 0;
  for (unsigned char c : text) n += (c & 0xC0) != 0x80;
  return n;
}

const char* resultText(Result r) {
  switch (r) {
    case OK: return "ok";
    case DUPLICATE: return "duplicate";
    case INVALID: return "invalid";
    case FORBIDDEN: return "forbidden";
    case AHEAD: return "clock_ahead";
    case NOT_FOUND: return "not_found";
    case STORAGE: return "storage";
  }
  return "invalid";
}

bool Store::open() {
  last_ = 0;
  deleted_.clear();
  FILE* probe = fopen(path_.c_str(), "a");  // crée le fichier s'il n'existe pas
  if (!probe) return ready_ = false;
  fclose(probe);
  eachLine(path_, [&](const char* line, size_t) {
    const uint64_t s = seqOf(line);
    if (s > last_) last_ = s;
    if (strstr(line, "\"t\":\"d\"")) {
      StaticJsonDocument<256> doc;
      if (!deserializeJson(doc, line)) deleted_.insert(doc["id"] | "");
    }
    return true;
  });
  return ready_ = true;
}

bool Store::append(const std::string& line) {
  FILE* f = fopen(path_.c_str(), "a");
  if (!f) return false;
  const bool ok = fwrite(line.data(), 1, line.size(), f) == line.size() && fputc('\n', f) != EOF;
  return fclose(f) == 0 && ok;
}

bool Store::findMessage(const std::string& id, std::string* conv, std::string* author) const {
  const std::string needle = "\"id\":\"" + id + "\"";
  bool found = false;
  eachLine(path_, [&](const char* line, size_t) {
    if (!strstr(line, "\"t\":\"m\"") || !strstr(line, needle.c_str())) return true;
    DynamicJsonDocument doc(kMaxLine + 512);
    if (deserializeJson(doc, line) || id != (doc["id"] | "")) return true;
    if (conv) *conv = doc["c"] | "";
    if (author) *author = doc["a"] | "";
    found = true;
    return false;
  });
  return found;
}

Result Store::post(const Who& who, const std::string& id, const std::string& conv, int64_t at, const std::string& text, int64_t now) {
  if (!ready_) return STORAGE;
  if (!idOk(id) || !convOk(conv) || text.empty() || utf8Length(text) > kMaxChars || at <= 0) return INVALID;
  if (!canSee(conv, who)) return FORBIDDEN;
  if (now >= kClockKnown && at > now + kAheadSeconds) return AHEAD;
  std::string existing;
  if (findMessage(id, &existing, nullptr) || deleted_.count(id)) return DUPLICATE;
  DynamicJsonDocument doc(text.size() + 512);
  doc["s"] = last_ + 1;
  doc["t"] = "m";
  doc["id"] = id;
  doc["c"] = conv;
  doc["a"] = who.member;
  doc["at"] = at;
  doc["x"] = text;
  std::string line;
  serializeJson(doc, line);
  if (line.size() > kMaxLine || !append(line)) return STORAGE;
  ++last_;
  return OK;
}

Result Store::remove(const Who& who, const std::string& id, int64_t now) {
  if (!ready_) return STORAGE;
  if (!idOk(id) || who.member.empty()) return INVALID;
  if (deleted_.count(id)) return DUPLICATE;
  std::string conv, author;
  if (!findMessage(id, &conv, &author)) return NOT_FOUND;
  if (author != who.member) return FORBIDDEN;  // seulement ses propres messages
  StaticJsonDocument<384> doc;
  doc["s"] = last_ + 1;
  doc["t"] = "d";
  doc["id"] = id;
  doc["c"] = conv;
  doc["a"] = who.member;
  doc["at"] = now;
  std::string line;
  serializeJson(doc, line);
  if (!append(line)) return STORAGE;
  ++last_;
  deleted_.insert(id);
  return OK;
}

Result Store::read(const Who& who, const std::string& conv, const std::string& upto, int64_t now) {
  if (!ready_) return STORAGE;
  if (!convOk(conv) || !idOk(upto)) return INVALID;
  if (!canSee(conv, who)) return FORBIDDEN;
  StaticJsonDocument<384> doc;
  doc["s"] = last_ + 1;
  doc["t"] = "r";
  doc["c"] = conv;
  doc["a"] = who.member;
  doc["u"] = upto;
  doc["at"] = now;
  std::string line;
  serializeJson(doc, line);
  if (!append(line)) return STORAGE;
  ++last_;
  return OK;
}

std::string Store::since(const Who& who, uint64_t from, size_t maxBytes) const {
  std::string items;
  uint64_t next = from;
  bool more = false;
  if (ready_) {
    eachLine(path_, [&](const char* line, size_t n) {
      const uint64_t s = seqOf(line);
      if (s <= from) return true;
      StaticJsonDocument<256> head;  // seulement ce qu'il faut pour trier : le texte est filtré par ArduinoJson
      StaticJsonDocument<192> filter;
      filter["t"] = true;
      filter["c"] = true;
      filter["id"] = true;
      if (deserializeJson(head, line, DeserializationOption::Filter(filter))) return true;
      const std::string conv = head["c"] | "", type = head["t"] | "";
      const bool hidden = !canSee(conv, who) || (type == "m" && deleted_.count(head["id"] | ""));
      if (!hidden) {
        if (!items.empty() && items.size() + n + 1 > maxBytes) {
          more = true;
          return false;
        }
        if (!items.empty()) items += ',';
        items.append(line, n);
      }
      next = s;
      return true;
    });
  }
  char tail[96];
  snprintf(tail, sizeof(tail), "],\"next\":%llu,\"more\":%s,\"last\":%llu}", static_cast<unsigned long long>(next), more ? "true" : "false",
           static_cast<unsigned long long>(last_));
  return "{\"ok\":true,\"items\":[" + items + tail;
}

bool Store::purge(int64_t now) {
  if (!ready_ || now < kClockKnown) return false;
  const int64_t oldest = now - kKeepSeconds;
  // Premier passage : le dernier accusé de chaque membre et conversation, et s'il y a quelque chose à retirer.
  std::map<std::string, uint64_t> latestRead;
  bool needed = false;
  eachLine(path_, [&](const char* line, size_t) {
    StaticJsonDocument<256> head;
    StaticJsonDocument<192> filter;
    filter["t"] = true;
    filter["c"] = true;
    filter["a"] = true;
    filter["at"] = true;
    filter["id"] = true;
    if (deserializeJson(head, line, DeserializationOption::Filter(filter))) {
      needed = true;
      return true;
    }
    const std::string type = head["t"] | "";
    const int64_t at = head["at"] | static_cast<int64_t>(0);
    if (type == "r") {
      std::string key = std::string(head["a"] | "") + "|" + (head["c"] | "");
      uint64_t& seen = latestRead[key];
      if (seen) needed = true;
      seen = seqOf(line);
    } else if (at < oldest || (type == "m" && deleted_.count(head["id"] | ""))) {
      needed = true;
    }
    return true;
  });
  if (!needed) return false;
  const std::string temp = path_ + ".tmp";
  FILE* out = fopen(temp.c_str(), "w");
  if (!out) return false;
  bool ok = true;
  std::set<std::string> stillDeleted;
  eachLine(path_, [&](const char* line, size_t n) {
    StaticJsonDocument<256> head;
    StaticJsonDocument<192> filter;
    filter["t"] = true;
    filter["c"] = true;
    filter["a"] = true;
    filter["at"] = true;
    filter["id"] = true;
    if (deserializeJson(head, line, DeserializationOption::Filter(filter))) return true;
    const std::string type = head["t"] | "";
    const int64_t at = head["at"] | static_cast<int64_t>(0);
    bool keep;
    if (type == "r") {
      // Le dernier accusé est gardé même vieux : il dit jusqu'où chacun a lu.
      keep = latestRead[std::string(head["a"] | "") + "|" + (head["c"] | "")] == seqOf(line);
    } else if (type == "m") {
      keep = at >= oldest && !deleted_.count(head["id"] | "");  // un message supprimé n'a plus de texte à garder
    } else {
      keep = at >= oldest;  // la suppression reste 30 jours, pour les appareils qui avaient le message
      if (keep) stillDeleted.insert(head["id"] | "");
    }
    if (keep) ok = ok && fwrite(line, 1, n, out) == n && fputc('\n', out) != EOF;
    return true;
  });
  // La dernière séquence est gardée même si sa ligne est partie : les numéros ne reviennent jamais en arrière.
  ok = (fclose(out) == 0) && ok;
  if (!ok) {
    ::remove(temp.c_str());
    return false;
  }
  ::remove(path_.c_str());
  if (rename(temp.c_str(), path_.c_str()) != 0) return false;
  deleted_ = stillDeleted;
  if (last_ > 0) {
    // Une ligne vide ne compte pas ; on note la séquence atteinte pour la retrouver après un redémarrage.
    char marker[64];
    snprintf(marker, sizeof(marker), "{\"s\":%llu,\"t\":\"k\",\"at\":%lld}", static_cast<unsigned long long>(last_), static_cast<long long>(now));
    append(marker);
  }
  return true;
}

}  // namespace hpmsg

#endif  // HP_HAS_MESSAGES
