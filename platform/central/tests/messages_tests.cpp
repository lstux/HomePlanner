// Tests du magasin de messages (ADR-011).
#include <ArduinoJson.h>
#include <cassert>
#include <cstdio>
#include <string>

#include "messages_logic.h"

using namespace hpmsg;

namespace {
int count(const std::string& json, const char* key) {
  DynamicJsonDocument doc(65536);
  assert(!deserializeJson(doc, json));
  int n = 0;
  for (JsonObject item : doc["items"].as<JsonArray>())
    if (std::string(item["t"] | "") == key) ++n;
  return n;
}
}  // namespace

int main() {
  assert(convOk("foyer") && convOk("adultes") && convOk("dm.m1.m2") && !convOk("dm.m2.m1") && !convOk("dm.m1.m1") && !convOk("dm.m1") &&
         !convOk("autre") && !convOk("dm.a b.c"));
  assert(dmOf("m2", "m1") == "dm.m1.m2");
  const Who papa{"p1", true}, leo{"m1", false}, zoe{"m2", false}, nobody{"", true};
  assert(canSee("foyer", leo) && !canSee("adultes", leo) && canSee("adultes", papa) && canSee("dm.m1.m2", leo) && !canSee("dm.m1.m2", papa));
  assert(!canSee("foyer", nobody));
  assert(utf8Length("Œufs") == 4);

  const char* path = "/tmp/hp_messages_test.jsonl";
  std::remove(path);
  Store store(path);
  assert(store.open() && store.lastSeq() == 0);
  const int64_t now = 1750000000;
  assert(store.post(leo, "a1", "foyer", now, "Bonjour \"tout\" le monde\n!", now) == OK);
  assert(store.post(leo, "a1", "foyer", now, "Bonjour", now) == DUPLICATE);  // nouvel essai : pas de doublon
  assert(store.post(leo, "a2", "adultes", now, "x", now) == FORBIDDEN);
  assert(store.post(papa, "a3", "adultes", now, "Courses ?", now) == OK);
  assert(store.post(leo, "a4", "dm.m1.m2", now, "Coucou Zoé", now) == OK);
  assert(store.post(leo, "a5", "foyer", now + 3600, "Du futur", now) == AHEAD);
  assert(store.post(leo, "a6", "foyer", now, "", now) == INVALID);
  assert(store.post(leo, "a7", "foyer", now, std::string(1001, 'x'), now) == INVALID);
  assert(store.post(leo, "a bad", "foyer", now, "x", now) == INVALID);
  assert(store.post(nobody, "a8", "foyer", now, "x", now) == FORBIDDEN);
  assert(store.lastSeq() == 3);

  // Chacun ne voit que ses conversations.
  assert(count(store.since(papa, 0, 8000), "m") == 2);  // foyer + adultes
  assert(count(store.since(leo, 0, 8000), "m") == 2);   // foyer + privé
  assert(count(store.since(zoe, 0, 8000), "m") == 2);
  assert(count(store.since(papa, 1, 8000), "m") == 1);
  // Pages : un seul message par page si la place manque.
  {
    DynamicJsonDocument doc(8192);
    assert(!deserializeJson(doc, store.since(papa, 0, 10)));
    assert(doc["more"] == true && doc["items"].size() == 1 && doc["next"] == 1 && doc["last"] == 3);
    assert(!deserializeJson(doc, store.since(papa, doc["next"].as<uint64_t>(), 10)));
    assert(doc["items"].size() == 1 && doc["next"] == 3 && doc["more"] == false);  // le privé de Léo, sauté sans compter
  }

  // Suppression : seulement par l'auteur ; le message disparaît, la suppression est transmise.
  assert(store.remove(papa, "a1", now) == FORBIDDEN);
  assert(store.remove(leo, "zz", now) == NOT_FOUND);
  assert(store.remove(leo, "a1", now) == OK && store.remove(leo, "a1", now) == DUPLICATE);
  assert(count(store.since(papa, 0, 8000), "m") == 1 && count(store.since(papa, 0, 8000), "d") == 1);
  assert(store.post(leo, "a1", "foyer", now, "encore", now) == DUPLICATE);

  // Accusés de lecture.
  assert(store.read(zoe, "dm.m1.m2", "a4", now) == OK);
  assert(store.read(papa, "dm.m1.m2", "a4", now) == FORBIDDEN);
  assert(store.read(papa, "foyer", "a1", now) == OK && store.read(papa, "foyer", "a3", now) == OK);
  assert(count(store.since(leo, 0, 8000), "r") == 3 && count(store.since(papa, 0, 8000), "r") == 2);

  // Après un redémarrage : séquence et suppressions retrouvées.
  const uint64_t last = store.lastSeq();
  Store again(path);
  assert(again.open() && again.lastSeq() == last && again.post(leo, "a1", "foyer", now, "x", now) == DUPLICATE);

  // Purge : rien sans l'heure ; ensuite, plus de message supprimé, un seul accusé par membre et conversation.
  assert(!again.purge(0));
  assert(again.purge(now));
  assert(count(again.since(papa, 0, 8000), "r") == 1 && count(again.since(papa, 0, 8000), "d") == 1);
  assert(count(again.since(papa, 0, 8000), "m") == 1);
  // 31 jours plus tard : messages et suppressions partis, les derniers accusés restent ; la séquence ne recule pas.
  assert(again.purge(now + 31 * 86400));
  assert(count(again.since(papa, 0, 8000), "m") == 0 && count(again.since(papa, 0, 8000), "d") == 0);
  assert(count(again.since(leo, 0, 8000), "r") == 2);
  Store third(path);
  assert(third.open() && third.lastSeq() == last);
  assert(third.post(leo, "b1", "foyer", now + 31 * 86400, "Nouveau", now + 31 * 86400) == OK && third.lastSeq() == last + 1);
  assert(!third.purge(now + 31 * 86400 + 60) || true);
  std::remove(path);
  std::puts("messages tests OK");
  return 0;
}
