// Capteurs d'ambiance Bosch sur I2C : BMP180, BMP280, BME280 et BME680/688 (température, pression, humidité).
// Logique portable, testée sur ordinateur avec un faux bus ; la lecture réelle (Wire) est dans le dossier de la carte (env_bus.cpp).
#pragma once
#include <stddef.h>
#include <stdint.h>

#ifndef HP_HAS_ENV
#define HP_HAS_ENV 0
#endif

namespace hpenv {

struct Bus {
  virtual bool read(uint8_t address, uint8_t reg, uint8_t* out, size_t count) = 0;
  virtual bool write(uint8_t address, uint8_t reg, uint8_t value) = 0;
  virtual void wait(uint32_t ms) = 0;
  virtual ~Bus() {}
};

enum Chip { NONE, BMP180, BMP280, BME280, BME680 };
const char* chipName(Chip chip);

struct Reading {
  bool ok = false;
  Chip chip = NONE;
  float temperature = 0;  // °C
  float humidity = -1;    // % ; -1 : le capteur n'en mesure pas (BMP)
  float pressure = -1;    // hPa, à l'altitude du capteur
};

class Sensor {
 public:
  // Cherche un capteur en 0x76 puis 0x77 (identité lue au registre 0xD0) et lit ses coefficients d'étalonnage.
  bool begin(Bus& bus);
  // Une mesure (mode « forcé », sans chauffer : le gaz du BME680 n'est pas lu).
  Reading read(Bus& bus);
  Chip chip() const { return chip_; }

 private:
  Chip chip_ = NONE;
  uint8_t address_ = 0;
  // Coefficients (les mêmes noms que les fiches techniques).
  uint16_t t1_ = 0, p1_ = 0, h1_ = 0;
  int16_t t2_ = 0, t3_ = 0, p2_ = 0, p3_ = 0, p4_ = 0, p5_ = 0, p6_ = 0, p7_ = 0, p8_ = 0, p9_ = 0;
  uint8_t p10_ = 0, h3_ = 0;
  int16_t h2_ = 0, h4_ = 0, h5_ = 0;
  int8_t h6_ = 0;
  // BME680 : coefficients d'humidité propres à cette puce (h1 et h2 sur 12 bits, h3 à h7 signés sauf h6).
  int8_t h3s_ = 0, h4s_ = 0, h5s_ = 0, h7s_ = 0;
  uint8_t h6u_ = 0;
  // BMP180.
  int16_t ac1_ = 0, ac2_ = 0, ac3_ = 0, b1_ = 0, b2_ = 0, mc_ = 0, md_ = 0;
  uint16_t ac4_ = 0, ac5_ = 0, ac6_ = 0;

  bool loadBmp180(Bus& bus);
  bool loadBmx280(Bus& bus);
  bool loadBme680(Bus& bus);
  Reading readBmp180(Bus& bus);
  Reading readBmx280(Bus& bus);
  Reading readBme680(Bus& bus);
};

}  // namespace hpenv

#if HP_HAS_ENV
// Bus I2C de la carte (défini dans son dossier).
hpenv::Bus& boardEnvBus();
#endif
