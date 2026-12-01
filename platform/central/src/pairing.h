// Appareils appairés et fenêtre d'appairage. Portable (aucune dépendance Arduino) : testé sur ordinateur.
//
// Chaque appareil reçoit son propre jeton ; en retirer un coupe son accès sans toucher aux autres.
// Chaque appareil porte aussi une identité (membre du foyer choisi sur l'appareil) et des droits :
//  - le premier appareil appairé (ou, plus tard, un appairage par bouton « administrateur ») est admin ;
//  - un autre appareil choisit « qui je suis » (adulte ou enfant) et reste sans droits tant qu'un adulte
//    validé ou un admin n'a pas accepté ; seuls admin et adultes validés ont des droits d'adulte.
// Deux façons d'obtenir un jeton : saisir le code d'appairage de la maison (appareils avec écran),
// ou demander une fenêtre de 60 s et appuyer sur le bouton de la centrale.
// Une autre centrale de la maison (satellite) demande à rejoindre : fenêtre de 5 min, acceptée par le bouton de la centrale
// ou par un adulte validé depuis son téléphone ; elle devient un appareil « pair » qui lit les données.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <functional>
#include <string>
#include <vector>

namespace hpair {

constexpr size_t MAX_DEVICES = 12, MAX_NAME = 24, MAX_MEMBER = 32;
constexpr uint8_t KIND_NONE = 0, KIND_CHILD = 1, KIND_ADULT = 2;
constexpr uint32_t WINDOW_MS = 60000, PEER_WINDOW_MS = 5 * 60000, LOCK_MS = 5 * 60000;
constexpr int MAX_BAD_CODES = 5;

struct Device {
  std::string id, name, token;
  std::string member;          // identifiant du membre choisi dans l'application (vide : pas encore choisi)
  uint8_t kind = KIND_NONE;    // adulte ou enfant, tel que déclaré par l'appareil
  bool ok = false;             // identité validée par un adulte
  bool admin = false;          // administrateur (toujours validé)
  bool peer = false;           // autre centrale de la maison (satellite) : lit les données, n'écrit pas
  uint32_t seen = 0;  // millis() de la dernière requête, valable si seenKnown
  bool seenKnown = false;
  uint32_t epoch = 0, savedEpoch = 0;  // heure murale (s) de la dernière lecture d'une centrale ; 0 : inconnue
  std::string ip, fw, board;           // d'une centrale, tels qu'annoncés ; gardés en mémoire seulement
};

enum Claim { CLAIM_OK, CLAIM_WAITING, CLAIM_EXPIRED, CLAIM_REFUSED, CLAIM_LOCKED, CLAIM_FULL };
enum Act { ACT_OK, ACT_UNKNOWN, ACT_FORBIDDEN };

inline bool isAdult(const Device& d) { return d.admin || (d.ok && d.kind == KIND_ADULT); }

// Génère une chaîne aléatoire de la longueur demandée.
using Random = std::function<std::string(size_t)>;

class Registry {
 public:
  // Nom lisible : sans caractères de contrôle, 24 octets au plus (coupé sur une limite de caractère).
  static std::string cleanName(const std::string& raw) {
    std::string name;
    for (char c : raw) name += static_cast<unsigned char>(c) < 32 || c == 127 ? ' ' : c;
    size_t start = name.find_first_not_of(' ');
    if (start == std::string::npos) return "Appareil";
    name = name.substr(start, name.find_last_not_of(' ') - start + 1);
    if (name.size() > MAX_NAME) {
      size_t cut = MAX_NAME;
      while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0) == 0x80) --cut;
      name.resize(cut);
    }
    return name;
  }

  // Nom d'un membre : sans tabulation ni saut de ligne, 32 octets au plus.
  static std::string cleanMember(const std::string& raw) {
    std::string out;
    for (char c : raw) if (static_cast<unsigned char>(c) >= 32 && c != 127) out += c;
    if (out.size() > MAX_MEMBER) out.resize(MAX_MEMBER);
    return out;
  }

  // Stockage : une ligne « id<TAB>nom<TAB>jeton<TAB>membre<TAB>type<TAB>drapeaux » par appareil
  // (drapeaux : « a » admin, « o » validé). Les anciennes lignes à trois champs sont acceptées.
  std::string dump() const {
    std::string out;
    for (const Device& d : devices_)
      out += d.id + "\t" + d.name + "\t" + d.token + "\t" + d.member + "\t" + std::to_string(d.kind) + "\t" +
             (d.admin ? "a" : "") + (d.ok ? "o" : "") + (d.peer ? "p" : "") + "\t" + std::to_string(d.epoch) + "\n";
    return out;
  }
  void load(const std::string& text) {
    devices_.clear();
    bool legacy = false;
    size_t at = 0;
    while (at < text.size() && devices_.size() < MAX_DEVICES) {
      size_t end = text.find('\n', at);
      if (end == std::string::npos) end = text.size();
      const std::string line = text.substr(at, end - at);
      at = end + 1;
      std::vector<std::string> field;
      for (size_t from = 0;;) {
        const size_t tab = line.find('\t', from);
        field.push_back(line.substr(from, tab == std::string::npos ? std::string::npos : tab - from));
        if (tab == std::string::npos) break;
        from = tab + 1;
      }
      if (field.size() < 3) continue;
      Device d;
      d.id = field[0];
      d.name = cleanName(field[1]);
      d.token = field[2];
      if (field.size() >= 6) {
        d.member = cleanMember(field[3]);
        d.kind = field[4] == "2" ? KIND_ADULT : field[4] == "1" ? KIND_CHILD : KIND_NONE;
        d.admin = field[5].find('a') != std::string::npos;
        d.peer = field[5].find('p') != std::string::npos;
        d.ok = d.admin || d.peer || field[5].find('o') != std::string::npos;
        if (field.size() >= 7) d.epoch = d.savedEpoch = static_cast<uint32_t>(strtoul(field[6].c_str(), nullptr, 10));
      } else {
        legacy = true;
      }
      if (!d.id.empty() && d.token.size() >= 8) devices_.push_back(d);
    }
    // Maison créée avant les rôles : le plus ancien appareil devient admin, les autres choisissent qui ils sont.
    if (legacy && !hasAdmin() && !devices_.empty()) devices_[0].admin = devices_[0].ok = true;
  }

  const std::vector<Device>& devices() const { return devices_; }
  void clear() { devices_.clear(); }

  // Heure murale en secondes (0 tant que l'horloge n'est pas à l'heure) : sert à dater la dernière lecture des centrales.
  void setClock(uint32_t epoch) { clock_ = epoch; }
  // Une centrale annonce son adresse et son firmware (en mémoire seulement).
  void setInfo(const std::string& token, const std::string& ip, const std::string& fw, const std::string& board) {
    for (Device& d : devices_)
      if (d.token == token && d.peer) {
        d.ip = ip.substr(0, 40);
        d.fw = fw.substr(0, 32);
        d.board = board.substr(0, 24);
      }
  }
  // Vrai (une fois) quand des dates de centrales sont à écrire ; l'écriture est limitée à une par demi-heure et par centrale.
  bool takeDirty() {
    if (!dirty_) return false;
    dirty_ = false;
    for (Device& d : devices_) d.savedEpoch = d.epoch;
    return true;
  }
  // Retire les centrales non vues depuis maxAgeS secondes. Une centrale sans date reçoit celle d'aujourd'hui (délai de grâce).
  size_t prune(uint32_t epoch, uint32_t maxAgeS) {
    if (!epoch) return 0;
    size_t removed = 0;
    for (size_t i = 0; i < devices_.size();) {
      Device& d = devices_[i];
      if (!d.peer) { ++i; continue; }
      if (!d.epoch) { d.epoch = epoch; dirty_ = true; ++i; continue; }
      if (epoch > d.epoch && epoch - d.epoch > maxAgeS) { devices_.erase(devices_.begin() + i); ++removed; dirty_ = true; continue; }
      ++i;
    }
    return removed;
  }

  // Jeton valide ? Note l'heure de la requête.
  const Device* authorize(const std::string& token, uint32_t now) {
    if (token.size() < 8) return nullptr;
    for (Device& d : devices_)
      if (d.token == token) {
        d.seen = now;
        d.seenKnown = true;
        if (d.peer && clock_) {
          d.epoch = clock_;
          if (d.epoch - d.savedEpoch >= 1800 || d.epoch < d.savedEpoch) dirty_ = true;
        }
        return &d;
      }
    return nullptr;
  }
  bool revoke(const std::string& id) {
    for (size_t i = 0; i < devices_.size(); ++i)
      if (devices_[i].id == id) {
        devices_.erase(devices_.begin() + i);
        return true;
      }
    return false;
  }

  bool hasAdmin() const {
    for (const Device& d : devices_) if (d.admin) return true;
    return false;
  }
  // Demandes d'identité en attente de validation.
  size_t pending() const {
    size_t n = 0;
    for (const Device& d : devices_) if (d.kind != KIND_NONE && !d.ok) ++n;
    return n;
  }
  Device* find(const std::string& id) {
    for (Device& d : devices_) if (d.id == id) return &d;
    return nullptr;
  }

  // « Qui je suis » : un admin change d'identité librement ; un autre appareil repasse en attente de validation.
  Act identify(const std::string& id, const std::string& member, uint8_t kind) {
    Device* d = find(id);
    if (!d) return ACT_UNKNOWN;
    if (d->peer) return ACT_FORBIDDEN;
    const std::string clean = cleanMember(member);
    if (clean.empty() || (kind != KIND_ADULT && kind != KIND_CHILD)) return ACT_FORBIDDEN;
    d->member = clean;
    d->kind = kind;
    if (!d->admin) d->ok = false;
    return ACT_OK;
  }
  // Un adulte validé ou un admin accepte (approve) ou refuse (l'appareil est retiré) une demande.
  Act validate(const std::string& caller, const std::string& id, bool approve) {
    Device* by = find(caller);
    Device* d = find(id);
    if (!by || !isAdult(*by)) return ACT_FORBIDDEN;
    if (!d) return ACT_UNKNOWN;
    if (d->admin && !by->admin) return ACT_FORBIDDEN;
    if (!approve) { revoke(id); return ACT_OK; }
    if (d->kind == KIND_NONE) return ACT_FORBIDDEN;
    d->ok = true;
    return ACT_OK;
  }
  // Nomme ou retire un admin (par un admin) ; il en reste toujours au moins un.
  Act setAdmin(const std::string& caller, const std::string& id, bool on) {
    Device* by = find(caller);
    Device* d = find(id);
    if (!by || !by->admin) return ACT_FORBIDDEN;
    if (!d) return ACT_UNKNOWN;
    if (on) {
      if (!d->ok || d->peer) return ACT_FORBIDDEN;
      d->admin = true;
      return ACT_OK;
    }
    size_t admins = 0;
    for (const Device& x : devices_) admins += x.admin;
    if (d->admin && admins < 2) return ACT_FORBIDDEN;
    d->admin = false;
    return ACT_OK;
  }
  // Déconnexion : soi-même toujours ; un admin tout appareil ; un adulte validé seulement ceux qui n'ont pas de droits d'adulte.
  Act revokeBy(const std::string& caller, const std::string& id) {
    Device* by = find(caller);
    Device* d = find(id);
    if (!by) return ACT_FORBIDDEN;
    if (!d) return ACT_UNKNOWN;
    if (caller != id && !by->admin && !(isAdult(*by) && !isAdult(*d))) return ACT_FORBIDDEN;
    revoke(id);
    return ACT_OK;
  }

  // Fenêtre d'appairage par bouton : une seule à la fois, la dernière demande remplace la précédente.
  // asAdmin : récupération de l'administration (appareil perdu) ; l'appui sur le bouton prouve qu'on est devant la centrale.
  // peer : une autre centrale demande à rejoindre sous le nom name (fenêtre plus longue, jamais admin).
  void open(const std::string& request, uint32_t now, bool asAdmin = false, bool peer = false, const std::string& name = "") {
    request_ = request;
    asAdmin_ = asAdmin && !peer;
    peer_ = peer;
    peerName_ = peer ? cleanName(name) : "";
    windowMs_ = peer ? PEER_WINDOW_MS : WINDOW_MS;
    since_ = now;
    approved_ = false;
    open_ = true;
  }
  bool windowOpen(uint32_t now) const { return open_ && now - since_ < windowMs_; }
  // Appui sur le bouton de la centrale : vrai si une fenêtre était ouverte (l'appui est consommé).
  bool approve(uint32_t now) {
    if (!windowOpen(now)) return false;
    approved_ = true;
    return true;
  }

  // Nom de la centrale qui attend d'être acceptée ; vide s'il n'y en a pas.
  std::string joining(uint32_t now) const { return windowOpen(now) && peer_ && !approved_ ? peerName_ : ""; }
  // Un adulte validé (ou l'admin) accepte la demande en cours depuis son téléphone, comme un appui sur le bouton.
  Act approveBy(const std::string& caller, uint32_t now) {
    const Device* by = find(caller);
    if (!by || !isAdult(*by)) return ACT_FORBIDDEN;
    return approve(now) ? ACT_OK : ACT_UNKNOWN;
  }
  // Refus de la demande en cours : la fenêtre se ferme.
  Act refuseBy(const std::string& caller, uint32_t now) {
    const Device* by = find(caller);
    if (!by || !isAdult(*by)) return ACT_FORBIDDEN;
    if (!windowOpen(now)) return ACT_UNKNOWN;
    open_ = false;
    return ACT_OK;
  }

  Claim claimButton(const std::string& request, const std::string& name, uint32_t now, const Random& random, Device& out) {
    if (!open_ || request.empty() || request != request_) return CLAIM_EXPIRED;
    if (!windowOpen(now)) { open_ = false; return CLAIM_EXPIRED; }
    if (!approved_) return CLAIM_WAITING;
    return enroll(name, now, random, out, asAdmin_, peer_);
  }
  // Code d'appairage de la maison (affiché sur l'écran) : 5 essais ratés bloquent 5 minutes.
  Claim claimCode(const std::string& code, const std::string& expected, const std::string& name, uint32_t now, const Random& random, Device& out) {
    if (locked_ && now - lockedAt_ < LOCK_MS) return CLAIM_LOCKED;
    locked_ = false;
    if (expected.empty() || code != expected) {
      if (++bad_ >= MAX_BAD_CODES) { locked_ = true; lockedAt_ = now; bad_ = 0; }
      return CLAIM_REFUSED;
    }
    bad_ = 0;
    return enroll(name, now, random, out);
  }

 private:
  Claim enroll(const std::string& name, uint32_t now, const Random& random, Device& out, bool asAdmin = false, bool peer = false) {
    if (devices_.size() >= MAX_DEVICES) return CLAIM_FULL;
    Device d;
    do d.id = random(6); while (idTaken(d.id));
    d.name = cleanName(name);
    d.token = random(16);
    d.seen = now;
    d.seenKnown = true;
    d.epoch = d.savedEpoch = peer ? clock_ : 0;
    d.peer = peer;
    d.admin = d.ok = !peer && (asAdmin || !hasAdmin());  // le premier appareil de la maison est admin
    if (peer) d.ok = true;
    devices_.push_back(d);
    open_ = false;
    out = d;
    return CLAIM_OK;
  }
  bool idTaken(const std::string& id) const {
    for (const Device& d : devices_) if (d.id == id) return true;
    return false;
  }

  std::vector<Device> devices_;
  std::string request_;
  uint32_t since_ = 0, lockedAt_ = 0;
  std::string peerName_;
  uint32_t windowMs_ = WINDOW_MS;
  bool open_ = false, approved_ = false, locked_ = false, asAdmin_ = false, peer_ = false, dirty_ = false;
  uint32_t clock_ = 0;
  int bad_ = 0;
};

// Copie de secours sur la carte SD : la clé d'appairage puis la liste des appareils. Une centrale qui remplace la
// principale (carte SD déplacée) retrouve ainsi ses téléphones et sa montre sans réappairage.
inline std::string makeBackup(const std::string& key, const std::string& devices) { return "key\t" + key + "\n" + devices; }
inline bool splitBackup(const std::string& text, std::string& key, std::string& devices) {
  if (text.compare(0, 4, "key\t") != 0) return false;
  const size_t end = text.find('\n');
  if (end == std::string::npos) return false;
  key = text.substr(4, end - 4);
  devices = text.substr(end + 1);
  return true;
}

}  // namespace hpair
