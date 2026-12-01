// Appareils appairés et fenêtre d'appairage, sur ordinateur.
#include <assert.h>
#include <stdio.h>
#include "pairing.h"

using namespace hpair;

static int counter = 0;
static std::string makeRandom(size_t n) {
  std::string out;
  for (size_t i = 0; i < n; ++i) out += "ABCDEFGHJK"[(counter++ * 7 + i) % 10];
  out += std::to_string(counter);  // jamais deux fois pareil
  return out;
}

int main() {
  assert(Registry::cleanName("  Tel de Papa \n") == "Tel de Papa");
  assert(Registry::cleanName("\t\n") == "Appareil" && Registry::cleanName("") == "Appareil");
  assert(Registry::cleanName("a\tb") == "a b");
  const std::string long_name(40, 'x');
  assert(Registry::cleanName(long_name).size() == MAX_NAME);
  // coupe sur une limite de caractère : « é » = 2 octets, jamais coupé en deux
  assert(Registry::cleanName(std::string(23, 'a') + "\xC3\xA9\xC3\xA9") == std::string(23, 'a'));

  Registry r;
  Device d;
  // Par le bouton
  assert(r.claimButton("x", "Tel", 1000, makeRandom, d) == CLAIM_EXPIRED);  // pas de fenêtre
  r.open("req1", 1000);
  assert(r.windowOpen(1000) && r.windowOpen(1000 + WINDOW_MS - 1) && !r.windowOpen(1000 + WINDOW_MS));
  assert(r.claimButton("req1", "Tel", 2000, makeRandom, d) == CLAIM_WAITING);
  assert(r.claimButton("autre", "Tel", 2000, makeRandom, d) == CLAIM_EXPIRED);
  assert(r.approve(3000));
  assert(r.claimButton("req1", "Tel de Léa", 4000, makeRandom, d) == CLAIM_OK);
  assert(d.name == "Tel de Léa" && d.token.size() >= 16 && !d.id.empty());
  assert(!r.windowOpen(4000) && !r.approve(4001));  // la fenêtre se ferme, l'appui n'est plus consommé
  assert(r.claimButton("req1", "Tel", 4000, makeRandom, d) == CLAIM_EXPIRED);
  const std::string token = d.token, id = d.id;
  assert(r.authorize(token, 5000) && r.authorize(token, 5000)->seenKnown);
  assert(!r.authorize("", 5000) && !r.authorize("pas-un-jeton", 5000) && !r.authorize(token.substr(1), 5000));
  // fenêtre expirée avant l'appui
  r.open("req2", 10000);
  assert(!r.approve(10000 + WINDOW_MS));
  assert(r.claimButton("req2", "Tel", 10000 + WINDOW_MS, makeRandom, d) == CLAIM_EXPIRED);
  // une nouvelle demande remplace la précédente et annule l'appui déjà donné
  r.open("a", 20000);
  assert(r.approve(20001));
  r.open("b", 20002);
  assert(r.claimButton("a", "T", 20003, makeRandom, d) == CLAIM_EXPIRED && r.claimButton("b", "T", 20003, makeRandom, d) == CLAIM_WAITING);

  // Par le code de la maison
  Registry c;
  assert(c.claimCode("ABCD2345", "ABCD2345", "Tel", 0, makeRandom, d) == CLAIM_OK);
  for (int i = 0; i < MAX_BAD_CODES; ++i) assert(c.claimCode("FAUX", "ABCD2345", "T", 100 + i, makeRandom, d) == CLAIM_REFUSED);
  assert(c.claimCode("ABCD2345", "ABCD2345", "T", 200, makeRandom, d) == CLAIM_LOCKED);  // même le bon code, pendant le blocage
  assert(c.claimCode("ABCD2345", "ABCD2345", "T", 104 + LOCK_MS, makeRandom, d) == CLAIM_OK);
  assert(c.claimCode("", "", "T", 0, makeRandom, d) == CLAIM_REFUSED);  // pas de code défini : jamais accepté

  // Retrait
  assert(r.revoke(id) && !r.authorize(token, 6000) && !r.revoke(id));

  // Stockage
  Registry full;
  for (size_t i = 0; i < MAX_DEVICES; ++i) assert(full.claimCode("K", "K", "T" + std::to_string(i), i, makeRandom, d) == CLAIM_OK);
  assert(full.claimCode("K", "K", "T", 99, makeRandom, d) == CLAIM_FULL);
  Registry back;
  back.load(full.dump());
  assert(back.devices().size() == MAX_DEVICES && back.devices()[3].name == "T3" && back.devices()[3].token == full.devices()[3].token);
  assert(back.authorize(full.devices()[5].token, 0));
  back.load("sans tabulation\nid\tnom\tcourt\nid2\tnom\tjeton-assez-long\n");  // lignes abîmées ignorées
  assert(back.devices().size() == 1 && back.devices()[0].id == "id2");
  back.clear();
  assert(back.devices().empty() && back.dump().empty());
  // Rôles : le premier appareil est admin ; les autres choisissent qui ils sont et attendent une validation.
  Registry h;
  Device first, mom, kid, spare;
  assert(h.claimCode("K", "K", "Tel admin", 0, makeRandom, first) == CLAIM_OK && first.admin && first.ok);
  assert(h.claimCode("K", "K", "Tel maman", 1, makeRandom, mom) == CLAIM_OK && !mom.admin && !mom.ok && mom.kind == KIND_NONE);
  assert(h.claimCode("K", "K", "Tel Léa", 2, makeRandom, kid) == CLAIM_OK && !kid.admin);
  assert(!isAdult(mom) && h.pending() == 0);
  assert(h.identify(first.id, "papa", KIND_ADULT) == ACT_OK && h.find(first.id)->ok);          // admin : aucune validation
  assert(h.identify("inconnu", "x", KIND_ADULT) == ACT_UNKNOWN);
  assert(h.identify(mom.id, "", KIND_ADULT) == ACT_FORBIDDEN && h.identify(mom.id, "maman", 0) == ACT_FORBIDDEN);
  assert(h.identify(mom.id, "maman", KIND_ADULT) == ACT_OK && h.identify(kid.id, "lea", KIND_CHILD) == ACT_OK);
  assert(h.pending() == 2 && !isAdult(*h.find(mom.id)));                                       // sans droits tant que pas validée
  assert(h.validate(kid.id, mom.id, true) == ACT_FORBIDDEN);                                  // un enfant ne valide rien
  assert(h.validate(first.id, mom.id, true) == ACT_OK && isAdult(*h.find(mom.id)) && h.pending() == 1);
  assert(h.validate(mom.id, kid.id, true) == ACT_OK && h.find(kid.id)->ok && !isAdult(*h.find(kid.id)));  // un adulte validé valide
  assert(h.identify(mom.id, "maman", KIND_ADULT) == ACT_OK && !isAdult(*h.find(mom.id)));      // changer d'identité : à revalider
  assert(h.validate(first.id, mom.id, true) == ACT_OK);
  assert(h.validate(mom.id, first.id, false) == ACT_FORBIDDEN && h.find(first.id));            // un adulte ne retire pas un admin
  assert(h.claimCode("K", "K", "Nouveau", 3, makeRandom, spare) == CLAIM_OK);
  assert(h.validate(first.id, spare.id, true) == ACT_FORBIDDEN);                               // pas d'identité : rien à valider
  assert(h.validate(first.id, spare.id, false) == ACT_OK && !h.find(spare.id));                // refusé : l'appareil est retiré
  // Admins : on en nomme d'autres, il en reste un au moins
  assert(h.setAdmin(mom.id, kid.id, true) == ACT_FORBIDDEN);
  assert(h.setAdmin(first.id, mom.id, true) == ACT_OK && h.find(mom.id)->admin);
  assert(h.setAdmin(mom.id, first.id, false) == ACT_OK && h.setAdmin(mom.id, mom.id, false) == ACT_FORBIDDEN);
  assert(h.setAdmin(mom.id, first.id, true) == ACT_OK);
  // Déconnexion : soi-même, un admin tout, un adulte seulement les appareils sans droits d'adulte
  assert(h.revokeBy(kid.id, first.id) == ACT_FORBIDDEN && h.revokeBy("inconnu", kid.id) == ACT_FORBIDDEN);
  assert(h.setAdmin(first.id, mom.id, false) == ACT_OK);
  assert(h.revokeBy(mom.id, first.id) == ACT_FORBIDDEN);                                       // adulte validé : pas un admin
  assert(h.revokeBy(mom.id, kid.id) == ACT_OK && !h.find(kid.id));
  assert(h.revokeBy(mom.id, mom.id) == ACT_OK && !h.find(mom.id));                              // soi-même
  // Stockage des rôles, et ancien format : le plus ancien appareil devient admin
  Registry saved;
  Device a, b;
  assert(saved.claimCode("K", "K", "A", 0, makeRandom, a) == CLAIM_OK && saved.claimCode("K", "K", "B", 1, makeRandom, b) == CLAIM_OK);
  saved.identify(b.id, "lea", KIND_CHILD);
  Registry again;
  again.load(saved.dump());
  assert(again.find(a.id)->admin && again.find(b.id)->member == "lea" && again.find(b.id)->kind == KIND_CHILD && !again.find(b.id)->ok);
  Registry old;
  old.load("i1\tAncien\tjeton-assez-long-1\ni2\tAutre\tjeton-assez-long-2\n");
  assert(old.devices().size() == 2 && old.devices()[0].admin && !old.devices()[1].admin && !old.devices()[1].ok);
  // Récupération de l'admin par le bouton : nomme un admin sans passer par un adulte
  Registry lost;
  Device boss, extra;
  assert(lost.claimCode("K", "K", "Perdu", 0, makeRandom, boss) == CLAIM_OK);
  lost.revoke(boss.id);
  assert(lost.claimCode("K", "K", "Autre", 1, makeRandom, extra) == CLAIM_OK && extra.admin);   // plus d'admin : le suivant l'est
  Device rescuer;
  lost.open("rec", 5000, true);
  assert(lost.approve(5001) && lost.claimButton("rec", "Tel", 5002, makeRandom, rescuer) == CLAIM_OK && rescuer.admin);
  lost.open("norm", 6000);
  assert(lost.approve(6001) && lost.claimButton("norm", "Tel2", 6002, makeRandom, rescuer) == CLAIM_OK && !rescuer.admin);
  // Autre centrale de la maison (satellite)
  Registry hq;
  Device boss2, sat;
  assert(hq.claimCode("K", "K", "Tel admin", 0, makeRandom, boss2) == CLAIM_OK && boss2.admin);
  hq.open("sat1", 10000, true, true, "  Salon \n");  // « admin » ignoré pour une centrale
  assert(hq.windowOpen(10000 + WINDOW_MS) && !hq.windowOpen(10000 + PEER_WINDOW_MS));  // 5 min au lieu de 60 s
  assert(hq.joining(10001) == "Salon" && hq.joining(10000 + PEER_WINDOW_MS).empty());
  assert(hq.claimButton("sat1", "Salon", 10002, makeRandom, sat) == CLAIM_WAITING);
  assert(hq.approveBy("inconnu", 10003) == ACT_FORBIDDEN);
  assert(hq.approveBy(boss2.id, 10003) == ACT_OK && hq.joining(10004).empty());
  assert(hq.claimButton("sat1", "Salon", 10004, makeRandom, sat) == CLAIM_OK);
  assert(sat.peer && sat.ok && !sat.admin && !isAdult(sat) && hq.pending() == 0);
  assert(hq.authorize(sat.token, 10005)->peer);
  // une centrale n'a ni identité ni droits d'admin ; l'admin peut la déconnecter
  assert(hq.identify(sat.id, "m1", KIND_ADULT) == ACT_FORBIDDEN && hq.setAdmin(boss2.id, sat.id, true) == ACT_FORBIDDEN);
  assert(hq.validate(sat.id, boss2.id, true) == ACT_FORBIDDEN);
  // l'état survit à l'enregistrement
  Registry again2;
  again2.load(hq.dump());
  assert(again2.devices().size() == 2 && again2.devices()[1].peer && again2.devices()[1].ok && !again2.devices()[1].admin);
  assert(again2.devices()[0].admin && !again2.devices()[0].peer);
  // sans admin, une centrale ne devient pas admin ; un refus ferme la fenêtre ; un appui sur le bouton vaut accord
  Registry alone;
  alone.open("s", 0, false, true, "Cuisine");
  assert(alone.approve(1) && alone.claimButton("s", "Cuisine", 2, makeRandom, sat) == CLAIM_OK && !sat.admin && !alone.hasAdmin());
  hq.open("s2", 20000, false, true, "Chambre");
  assert(hq.refuseBy(boss2.id, 20001) == ACT_OK && !hq.windowOpen(20002) && hq.refuseBy(boss2.id, 20003) == ACT_UNKNOWN);
  assert(hq.refuseBy(sat.id, 20003) == ACT_FORBIDDEN);
  assert(hq.revokeBy(boss2.id, hq.devices()[1].id) == ACT_OK && hq.devices().size() == 1);
  // Dates de lecture des centrales : écrites au plus une fois par demi-heure, nettoyage après deux semaines.
  {
    Registry r;
    Device owner, p1, p2;
    r.setClock(1800000000);
    r.open("o", 1000);
    r.approve(1000);
    assert(r.claimButton("o", "Tel", 1000, makeRandom, owner) == CLAIM_OK);
    r.open("p1", 2000, false, true, "Cuisine");
    r.approve(2000);
    assert(r.claimButton("p1", "Cuisine", 2000, makeRandom, p1) == CLAIM_OK);
    r.open("p2", 3000, false, true, "Salon");
    r.approve(3000);
    assert(r.claimButton("p2", "Salon", 3000, makeRandom, p2) == CLAIM_OK);
    assert(r.takeDirty() == false);
    r.setClock(1800000000 + 600);
    assert(r.authorize(p1.token, 5000) && !r.takeDirty());                // moins de 30 min : pas d'écriture
    r.setClock(1800000000 + 2000);
    assert(r.authorize(p1.token, 6000) && r.takeDirty() && !r.takeDirty());
    r.setInfo(p1.token, "192.168.1.42", "0.12.1", "lilygo-t-hmi");
    r.setInfo(owner.token, "10.0.0.1", "x", "y");                         // un téléphone n'a pas d'infos de centrale
    for (const Device& d : r.devices()) {
      if (d.id == p1.id) assert(d.ip == "192.168.1.42" && d.fw == "0.12.1" && d.epoch == 1800002000);
      if (d.id == owner.id) assert(d.ip.empty());
    }
    Registry back;                                                          // la date survit à un redémarrage
    back.load(r.dump());
    for (const Device& d : back.devices()) if (d.id == p1.id) assert(d.epoch == 1800002000 && d.peer && d.ip.empty());
    // Quinze jours plus tard : les deux centrales partent, le téléphone reste.
    assert(back.prune(0, 14 * 86400) == 0);                                // horloge pas à l'heure : rien
    assert(back.prune(1800000000 + 13 * 86400, 14 * 86400) == 0);
    assert(back.prune(1800000000 + 15 * 86400, 14 * 86400) == 2 && back.devices().size() == 1);
    assert(back.takeDirty());
    Registry old;                                                           // ancien format, sans date : délai de grâce
    old.load("abc123\tCuisine\ttoken1234567890\t\t0\tpo\n");
    assert(old.devices()[0].epoch == 0 && old.prune(1900000000, 14 * 86400) == 0 && old.devices()[0].epoch == 1900000000);
    assert(old.prune(1900000000 + 15 * 86400, 14 * 86400) == 1 && old.devices().empty());
  }
  // Copie de secours sur la carte SD : la clé et les appareils survivent au remplacement de la centrale.
  {
    Registry old;
    Device phone, sat;
    old.open("a", 1000);
    old.approve(1000);
    assert(old.claimButton("a", "Tel", 1000, makeRandom, phone) == CLAIM_OK);
    old.open("b", 2000, false, true, "Cuisine");
    old.approve(2000);
    assert(old.claimButton("b", "Cuisine", 2000, makeRandom, sat) == CLAIM_OK);
    const std::string file = makeBackup("ABCD2345", old.dump());
    std::string key, devices;
    assert(splitBackup(file, key, devices) && key == "ABCD2345");
    Registry fresh;
    fresh.load(devices);
    assert(fresh.devices().size() == 2);
    assert(fresh.authorize(phone.token, 5) && fresh.authorize(sat.token, 5));  // les jetons des téléphones et du satellite restent valables
    std::string k2, d2;
    assert(!splitBackup("", k2, d2) && !splitBackup("pas une copie\n", k2, d2) && !splitBackup("key\tSANSFIN", k2, d2));
  }
  puts("pairing tests OK");
  return 0;
}
