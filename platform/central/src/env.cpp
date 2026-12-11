#include "env.h"

// Seules les cartes avec capteur (HP_HAS_ENV) embarquent ce pilote.
#if HP_HAS_ENV

#include <initializer_list>
#include <math.h>

namespace hpenv {
namespace {

uint16_t u16le(const uint8_t* b) { return static_cast<uint16_t>(b[0] | (b[1] << 8)); }
int16_t s16le(const uint8_t* b) { return static_cast<int16_t>(u16le(b)); }
uint16_t u16be(const uint8_t* b) { return static_cast<uint16_t>((b[0] << 8) | b[1]); }
int16_t s16be(const uint8_t* b) { return static_cast<int16_t>(u16be(b)); }
int32_t raw20(const uint8_t* b) { return (static_cast<int32_t>(b[0]) << 12) | (static_cast<int32_t>(b[1]) << 4) | (b[2] >> 4); }

constexpr uint8_t kId = 0xD0;

}  // namespace

const char* chipName(Chip chip) {
  switch (chip) {
    case BMP180: return "BMP180";
    case BMP280: return "BMP280";
    case BME280: return "BME280";
    case BME680: return "BME680";
    default: return "";
  }
}

bool Sensor::begin(Bus& bus) {
  chip_ = NONE;
  for (const uint8_t address : {0x76, 0x77}) {
    uint8_t id = 0;
    if (!bus.read(address, kId, &id, 1)) continue;
    address_ = address;
    if (id == 0x55) chip_ = BMP180;
    else if (id == 0x56 || id == 0x57 || id == 0x58) chip_ = BMP280;
    else if (id == 0x60) chip_ = BME280;
    else if (id == 0x61) chip_ = BME680;
    else continue;
    const bool loaded = chip_ == BMP180 ? loadBmp180(bus) : chip_ == BME680 ? loadBme680(bus) : loadBmx280(bus);
    if (loaded) return true;
    chip_ = NONE;
  }
  return false;
}

Reading Sensor::read(Bus& bus) {
  switch (chip_) {
    case BMP180: return readBmp180(bus);
    case BMP280:
    case BME280: return readBmx280(bus);
    case BME680: return readBme680(bus);
    default: return Reading();
  }
}

// ---------- BMP180 (fiche technique, algorithme en entiers, suréchantillonnage 0) ----------

bool Sensor::loadBmp180(Bus& bus) {
  uint8_t c[22];
  if (!bus.read(address_, 0xAA, c, sizeof(c))) return false;
  ac1_ = s16be(c); ac2_ = s16be(c + 2); ac3_ = s16be(c + 4);
  ac4_ = u16be(c + 6); ac5_ = u16be(c + 8); ac6_ = u16be(c + 10);
  b1_ = s16be(c + 12); b2_ = s16be(c + 14);
  mc_ = s16be(c + 18); md_ = s16be(c + 20);
  // Un coefficient à 0 ou 0xFFFF veut dire que la puce n'a pas répondu.
  for (int i = 0; i < 22; i += 2)
    if (u16be(c + i) == 0 || u16be(c + i) == 0xFFFF) return false;
  return true;
}

Reading Sensor::readBmp180(Bus& bus) {
  Reading r;
  uint8_t b[3];
  if (!bus.write(address_, 0xF4, 0x2E)) return r;
  bus.wait(5);
  if (!bus.read(address_, 0xF6, b, 2)) return r;
  const int32_t ut = u16be(b);
  if (!bus.write(address_, 0xF4, 0x34)) return r;
  bus.wait(5);
  if (!bus.read(address_, 0xF6, b, 3)) return r;
  const int32_t up = ((static_cast<int32_t>(b[0]) << 16) | (b[1] << 8) | b[2]) >> 8;

  int32_t x1 = ((ut - ac6_) * ac5_) >> 15;
  if (x1 + md_ == 0) return r;
  int32_t x2 = (static_cast<int32_t>(mc_) * 2048) / (x1 + md_);
  const int32_t b5 = x1 + x2;
  const int32_t tenths = (b5 + 8) >> 4;

  const int32_t b6 = b5 - 4000;
  x1 = (b2_ * ((b6 * b6) >> 12)) >> 11;
  x2 = (ac2_ * b6) >> 11;
  int32_t x3 = x1 + x2;
  const int32_t b3 = (((static_cast<int32_t>(ac1_) * 4 + x3)) + 2) / 4;
  x1 = (ac3_ * b6) >> 13;
  x2 = (b1_ * ((b6 * b6) >> 12)) >> 16;
  x3 = ((x1 + x2) + 2) >> 2;
  const uint32_t b4 = (static_cast<uint32_t>(ac4_) * static_cast<uint32_t>(x3 + 32768)) >> 15;
  if (b4 == 0) return r;
  const uint32_t b7 = (static_cast<uint32_t>(up) - b3) * 50000u;
  int32_t p = b7 < 0x80000000u ? static_cast<int32_t>((b7 * 2) / b4) : static_cast<int32_t>((b7 / b4) * 2);
  x1 = (p >> 8) * (p >> 8);
  x1 = (x1 * 3038) >> 16;
  x2 = (-7357 * p) >> 16;
  p = p + ((x1 + x2 + 3791) >> 4);

  r.ok = true;
  r.chip = BMP180;
  r.temperature = tenths / 10.0f;
  r.pressure = p / 100.0f;
  return r;
}

// ---------- BMP280 et BME280 (fiche technique, version en virgule flottante) ----------

bool Sensor::loadBmx280(Bus& bus) {
  uint8_t c[24];
  if (!bus.read(address_, 0x88, c, sizeof(c))) return false;
  t1_ = u16le(c); t2_ = s16le(c + 2); t3_ = s16le(c + 4);
  p1_ = u16le(c + 6); p2_ = s16le(c + 8); p3_ = s16le(c + 10); p4_ = s16le(c + 12); p5_ = s16le(c + 14);
  p6_ = s16le(c + 16); p7_ = s16le(c + 18); p8_ = s16le(c + 20); p9_ = s16le(c + 22);
  if (t1_ == 0 || p1_ == 0) return false;
  if (chip_ == BME280) {
    uint8_t h[7];
    if (!bus.read(address_, 0xA1, h, 1)) return false;
    h1_ = h[0];
    if (!bus.read(address_, 0xE1, h, 7)) return false;
    h2_ = s16le(h);
    h3_ = h[2];
    h4_ = static_cast<int16_t>((static_cast<int8_t>(h[3]) * 16) | (h[4] & 0x0F));
    h5_ = static_cast<int16_t>((static_cast<int8_t>(h[5]) * 16) | (h[4] >> 4));
    h6_ = static_cast<int8_t>(h[6]);
  }
  return true;
}

Reading Sensor::readBmx280(Bus& bus) {
  Reading r;
  if (chip_ == BME280 && !bus.write(address_, 0xF2, 0x01)) return r;  // humidité x1 (avant ctrl_meas)
  if (!bus.write(address_, 0xF4, 0x25)) return r;                      // température x1, pression x1, mode forcé
  bus.wait(10);
  for (int i = 0; i < 6; ++i) {  // « measuring » (bit 3 de l'état) : on attend la fin
    uint8_t status = 0;
    if (!bus.read(address_, 0xF3, &status, 1) || !(status & 0x08)) break;
    bus.wait(5);
  }
  uint8_t b[8] = {0};
  if (!bus.read(address_, 0xF7, b, chip_ == BME280 ? 8 : 6)) return r;
  const int32_t adcP = raw20(b), adcT = raw20(b + 3);
  if (adcT == 0x80000) return r;  // mesure sautée

  double v1 = (adcT / 16384.0 - t1_ / 1024.0) * t2_;
  double v2 = adcT / 131072.0 - t1_ / 8192.0;
  v2 = v2 * v2 * t3_;
  const double tFine = v1 + v2;
  r.temperature = static_cast<float>(tFine / 5120.0);

  if (adcP != 0x80000) {
    v1 = tFine / 2.0 - 64000.0;
    v2 = v1 * v1 * p6_ / 32768.0;
    v2 = v2 + v1 * p5_ * 2.0;
    v2 = v2 / 4.0 + p4_ * 65536.0;
    v1 = (p3_ * v1 * v1 / 524288.0 + p2_ * v1) / 524288.0;
    v1 = (1.0 + v1 / 32768.0) * p1_;
    if (v1 != 0.0) {
      double p = 1048576.0 - adcP;
      p = (p - v2 / 4096.0) * 6250.0 / v1;
      v1 = p9_ * p * p / 2147483648.0;
      v2 = p * p8_ / 32768.0;
      p = p + (v1 + v2 + p7_) / 16.0;
      r.pressure = static_cast<float>(p / 100.0);
    }
  }
  if (chip_ == BME280) {
    const int32_t adcH = (b[6] << 8) | b[7];
    if (adcH != 0x8000) {
      double h = tFine - 76800.0;
      h = (adcH - (h4_ * 64.0 + h5_ / 16384.0 * h)) * (h2_ / 65536.0 * (1.0 + h6_ / 67108864.0 * h * (1.0 + h3_ / 67108864.0 * h)));
      h = h * (1.0 - h1_ * h / 524288.0);
      r.humidity = static_cast<float>(fmin(100.0, fmax(0.0, h)));
    }
  }
  r.ok = true;
  r.chip = chip_;
  return r;
}

// ---------- BME680 et BME688 (pilote du fabricant, version en virgule flottante ; sans la mesure du gaz) ----------

bool Sensor::loadBme680(Bus& bus) {
  uint8_t c1[25], c2[16];
  if (!bus.read(address_, 0x89, c1, sizeof(c1)) || !bus.read(address_, 0xE1, c2, sizeof(c2))) return false;
  t2_ = s16le(c1 + 1); t3_ = static_cast<int8_t>(c1[3]);
  p1_ = u16le(c1 + 5); p2_ = s16le(c1 + 7); p3_ = static_cast<int8_t>(c1[9]);
  p4_ = s16le(c1 + 11); p5_ = s16le(c1 + 13); p7_ = static_cast<int8_t>(c1[15]); p6_ = static_cast<int8_t>(c1[16]);
  p8_ = s16le(c1 + 19); p9_ = s16le(c1 + 21); p10_ = c1[23];
  h2_ = static_cast<int16_t>((c2[0] << 4) | (c2[1] >> 4));
  h1_ = static_cast<uint16_t>((c2[2] << 4) | (c2[1] & 0x0F));
  h3s_ = static_cast<int8_t>(c2[3]); h4s_ = static_cast<int8_t>(c2[4]); h5s_ = static_cast<int8_t>(c2[5]);
  h6u_ = c2[6]; h7s_ = static_cast<int8_t>(c2[7]);
  t1_ = u16le(c2 + 8);
  return t1_ != 0 && p1_ != 0;
}

Reading Sensor::readBme680(Bus& bus) {
  Reading r;
  if (!bus.write(address_, 0x72, 0x01)) return r;  // humidité x1
  if (!bus.write(address_, 0x74, 0x25)) return r;  // température x1, pression x1, mode forcé ; gaz éteint : pas de chauffe
  bus.wait(30);
  for (int i = 0; i < 10; ++i) {  // bit 7 de 0x1D : nouvelle mesure prête
    uint8_t status = 0;
    if (bus.read(address_, 0x1D, &status, 1) && (status & 0x80)) break;
    bus.wait(10);
  }
  uint8_t b[8];
  if (!bus.read(address_, 0x1F, b, sizeof(b))) return r;
  const float adcP = static_cast<float>(raw20(b)), adcT = static_cast<float>(raw20(b + 3)), adcH = static_cast<float>((b[6] << 8) | b[7]);
  if (adcT == 0x80000) return r;

  float v1 = (adcT / 16384.0f - t1_ / 1024.0f) * t2_;
  float v2 = (adcT / 131072.0f - t1_ / 8192.0f) * (adcT / 131072.0f - t1_ / 8192.0f) * (t3_ * 16.0f);
  const float tFine = v1 + v2;
  const float temp = tFine / 5120.0f;
  r.temperature = temp;

  v1 = tFine / 2.0f - 64000.0f;
  v2 = v1 * v1 * (p6_ / 131072.0f);
  v2 = v2 + v1 * p5_ * 2.0f;
  v2 = v2 / 4.0f + p4_ * 65536.0f;
  v1 = (p3_ * v1 * v1 / 16384.0f + p2_ * v1) / 524288.0f;
  v1 = (1.0f + v1 / 32768.0f) * p1_;
  if (adcP != 0x80000 && v1 != 0.0f) {
    float p = 1048576.0f - adcP;
    p = ((p - v2 / 4096.0f) * 6250.0f) / v1;
    v1 = p9_ * p * p / 2147483648.0f;
    v2 = p * (p8_ / 32768.0f);
    const float v3 = (p / 256.0f) * (p / 256.0f) * (p / 256.0f) * (p10_ / 131072.0f);
    p = p + (v1 + v2 + v3 + p7_ * 128.0f) / 16.0f;
    r.pressure = p / 100.0f;
  }
  if (adcH != 0x8000) {
    const float h1 = adcH - (h1_ * 16.0f + (h3s_ / 2.0f) * temp);
    const float h2 = h1 * ((h2_ / 262144.0f) * (1.0f + (h4s_ / 16384.0f) * temp + (h5s_ / 1048576.0f) * temp * temp));
    const float h3 = h6u_ / 16384.0f, h4 = h7s_ / 2097152.0f;
    const float h = h2 + (h3 + h4 * temp) * h2 * h2;
    r.humidity = h < 0.0f ? 0.0f : h > 100.0f ? 100.0f : h;
  }
  r.ok = true;
  r.chip = BME680;
  return r;
}

}  // namespace hpenv

#endif  // HP_HAS_ENV
