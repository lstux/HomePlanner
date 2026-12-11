// Bus I2C réel (Wire) pour les capteurs d'ambiance : le bus est déjà démarré par la carte (tactile, expandeur).
// Dans le dossier de la carte : PlatformIO ajoute les bibliothèques d'après les #include sans lire les #if, donc
// <Wire.h> ne doit pas apparaître dans le tronc commun (la C6 embarquerait Wire pour rien : +35 Ko).
#include <Arduino.h>
#include <Wire.h>
#include "board_config.h"
#include "env.h"

struct WireBus : hpenv::Bus {
  bool read(uint8_t address, uint8_t reg, uint8_t* out, size_t count) override {
    Wire.beginTransmission(address);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom(address, static_cast<uint8_t>(count)) != count) return false;
    for (size_t i = 0; i < count; ++i) out[i] = Wire.read();
    return true;
  }
  bool write(uint8_t address, uint8_t reg, uint8_t value) override {
    Wire.beginTransmission(address);
    Wire.write(reg);
    Wire.write(value);
    return Wire.endTransmission() == 0;
  }
  void wait(uint32_t ms) override { delay(ms); }
};

hpenv::Bus& boardEnvBus() {
  static WireBus bus;
  return bus;
}
