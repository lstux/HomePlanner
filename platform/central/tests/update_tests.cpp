// Tests de la partie portable de la mise à jour depuis le site.
#include <cassert>
#include <cstdio>

#include "update_logic.h"

int main() {
  assert(hpNewerVersion("0.17.0-prototype", "0.16.0-prototype"));
  assert(hpNewerVersion("1.0.0", "0.99.9"));
  assert(hpNewerVersion("0.16.1", "0.16.0-prototype"));
  assert(!hpNewerVersion("0.16.0", "0.16.0-prototype"));
  assert(!hpNewerVersion("0.15.9", "0.16.0"));
  assert(!hpNewerVersion("", "0.16.0"));
  assert(!hpNewerVersion("abc", "0.16.0"));
  assert(!hpNewerVersion(nullptr, "0.16.0"));
  assert(!hpNewerVersion("0.17.0", "n/a"));

  assert(!hpUpdateAutoFrom(""));
  assert(!hpUpdateAutoFrom("{\"name\":\"x\"}"));
  assert(!hpUpdateAutoFrom("not json"));
  assert(!hpUpdateAutoFrom("{\"updates\":{\"auto\":false}}"));
  assert(!hpUpdateAutoFrom("{\"updates\":{\"auto\":\"yes\"}}"));
  assert(hpUpdateAutoFrom("{\"members\":[{\"name\":\"a\"}],\"updates\":{\"auto\":true}}"));

  for (unsigned long long mac = 0; mac < 500; mac++) {
    const int slot = hpNightMinute(mac * 7919ULL);
    assert(slot >= 180 && slot < 270);
    assert(hpInNightSlot(slot, slot) && hpInNightSlot(slot + 29, slot));
    assert(!hpInNightSlot(slot - 1, slot) && !hpInNightSlot(slot + 30, slot) && !hpInNightSlot(-1, slot));
  }
  std::puts("update tests OK");
  return 0;
}
