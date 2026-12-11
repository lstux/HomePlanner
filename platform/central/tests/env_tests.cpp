// Capteurs BMP180, BMP280, BME280 et BME680 : un faux bus qui répond comme la puce.
// BMP180 et BMP280 : l'exemple chiffré de la fiche technique. BME280 (humidité) et BME680 : valeurs de régression
// (mêmes formules, calculées à part), le matériel reste à comparer à un thermomètre.
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <map>
#include <string>
#include <vector>

#include "env.h"

struct FakeBus : hpenv::Bus {
  std::map<int, std::map<int, uint8_t>> regs;  // adresse -> registre -> octet
  uint8_t mode = 0;                            // dernière commande écrite en 0xF4 (BMP180)
  std::vector<uint8_t> bmp180Temp, bmp180Press;
  int writes = 0, waited = 0;
  bool dead = false;

  void put(int address, int reg, std::vector<uint8_t> bytes) {
    for (size_t i = 0; i < bytes.size(); ++i) regs[address][reg + static_cast<int>(i)] = bytes[i];
  }
  bool read(uint8_t address, uint8_t reg, uint8_t* out, size_t count) override {
    if (dead || !regs.count(address)) return false;
    for (size_t i = 0; i < count; ++i) {
      const int r = reg + static_cast<int>(i);
      if (address == 0x77 && !bmp180Temp.empty() && r >= 0xF6 && r <= 0xF8) {
        const std::vector<uint8_t>& v = mode == 0x2E ? bmp180Temp : bmp180Press;
        out[i] = static_cast<size_t>(r - 0xF6) < v.size() ? v[r - 0xF6] : 0;
        continue;
      }
      auto it = regs[address].find(r);
      out[i] = it == regs[address].end() ? 0 : it->second;
    }
    return true;
  }
  bool write(uint8_t address, uint8_t reg, uint8_t value) override {
    if (dead || !regs.count(address)) return false;
    ++writes;
    if (reg == 0xF4 && address == 0x77) mode = value;
    return true;
  }
  void wait(uint32_t ms) override { waited += static_cast<int>(ms); }
};

static std::vector<uint8_t> le16(int v) { return {static_cast<uint8_t>(v & 0xFF), static_cast<uint8_t>((v >> 8) & 0xFF)}; }
static std::vector<uint8_t> be16(int v) { return {static_cast<uint8_t>((v >> 8) & 0xFF), static_cast<uint8_t>(v & 0xFF)}; }
static void append(std::vector<uint8_t>& to, const std::vector<uint8_t>& more) { to.insert(to.end(), more.begin(), more.end()); }
static std::vector<uint8_t> raw20(int v) { return {static_cast<uint8_t>(v >> 12), static_cast<uint8_t>((v >> 4) & 0xFF), static_cast<uint8_t>((v & 0xF) << 4)}; }
static bool near(double a, double b, double tolerance) { return fabs(a - b) <= tolerance; }

static void bmp180() {
  FakeBus bus;
  bus.put(0x77, 0xD0, {0x55});
  std::vector<uint8_t> cal;
  // Fiche technique : AC1 408, AC2 -72, AC3 -14383, AC4 32741, AC5 32757, AC6 23153, B1 6190, B2 4, MB -32768, MC -8711, MD 2868.
  for (int v : {408, -72, -14383, 32741, 32757, 23153, 6190, 4, -32768, -8711, 2868}) append(cal, be16(v & 0xFFFF));
  bus.put(0x77, 0xAA, cal);
  bus.bmp180Temp = {27898 >> 8, 27898 & 0xFF};
  bus.bmp180Press = {23843 >> 8, 23843 & 0xFF, 0};
  hpenv::Sensor sensor;
  assert(sensor.begin(bus) && sensor.chip() == hpenv::BMP180);
  const hpenv::Reading r = sensor.read(bus);
  assert(r.ok && near(r.temperature, 15.0, 0.05) && near(r.pressure, 699.64, 0.01) && r.humidity < 0);
}

static void bmx280(bool humid) {
  FakeBus bus;
  const int address = humid ? 0x76 : 0x77;
  bus.put(address, 0xD0, {static_cast<uint8_t>(humid ? 0x60 : 0x58)});
  std::vector<uint8_t> cal;
  // Fiche technique du BMP280.
  for (int v : {27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000}) append(cal, le16(v & 0xFFFF));
  bus.put(address, 0x88, cal);
  std::vector<uint8_t> data = raw20(415148);  // pression
  append(data, raw20(519888));                // température
  if (humid) {
    bus.put(address, 0xA1, {75});
    // H2 362, H3 0, H4 316 (0x13C), H5 50 (0x032), H6 30.
    bus.put(address, 0xE1, {0x6A, 0x01, 0x00, 0x13, static_cast<uint8_t>(0xC | (0x2 << 4)), 0x03, 30});
    append(data, {static_cast<uint8_t>(30000 >> 8), static_cast<uint8_t>(30000 & 0xFF)});
  }
  bus.put(address, 0xF7, data);
  hpenv::Sensor sensor;
  assert(sensor.begin(bus) && sensor.chip() == (humid ? hpenv::BME280 : hpenv::BMP280));
  const hpenv::Reading r = sensor.read(bus);
  assert(r.ok && near(r.temperature, 25.08, 0.01) && near(r.pressure, 1006.5327, 0.01));
  if (humid) assert(near(r.humidity, 53.93, 0.1));
  else assert(r.humidity < 0);
}

static void bme680() {
  FakeBus bus;
  bus.put(0x76, 0xD0, {0x61});
  std::vector<uint8_t> c1(25, 0), c2(16, 0);
  auto set16 = [](std::vector<uint8_t>& c, int at, int v) { c[at] = v & 0xFF; c[at + 1] = (v >> 8) & 0xFF; };
  set16(c1, 1, 26500); c1[3] = 3;
  set16(c1, 5, 36000); set16(c1, 7, -10500 & 0xFFFF); c1[9] = 88;
  set16(c1, 11, 7000); set16(c1, 13, -100 & 0xFFFF); c1[15] = 40; c1[16] = 30;
  set16(c1, 19, -3000 & 0xFFFF); set16(c1, 21, -2500 & 0xFFFF); c1[23] = 30;
  // H1 700 et H2 1000 sur 12 bits, H3 0, H4 45, H5 20, H6 120, H7 -100, T1 26000.
  c2[0] = 1000 >> 4; c2[1] = ((1000 & 0xF) << 4) | (700 & 0xF); c2[2] = 700 >> 4;
  c2[3] = 0; c2[4] = 45; c2[5] = 20; c2[6] = 120; c2[7] = static_cast<uint8_t>(-100);
  set16(c2, 8, 26000);
  bus.put(0x76, 0x89, c1);
  bus.put(0x76, 0xE1, c2);
  bus.put(0x76, 0x1D, {0x80});
  std::vector<uint8_t> data = raw20(400000);
  append(data, raw20(500000));
  append(data, {static_cast<uint8_t>(22000 >> 8), static_cast<uint8_t>(22000 & 0xFF)});
  bus.put(0x76, 0x1F, data);
  hpenv::Sensor sensor;
  assert(sensor.begin(bus) && sensor.chip() == hpenv::BME680);
  const hpenv::Reading r = sensor.read(bus);
  assert(r.ok && near(r.temperature, 26.54, 0.02) && near(r.pressure, 932.34, 0.2) && near(r.humidity, 56.9, 0.3));
}

static void failures() {
  FakeBus none;  // personne aux adresses 0x76 et 0x77
  hpenv::Sensor sensor;
  assert(!sensor.begin(none) && sensor.chip() == hpenv::NONE && !sensor.read(none).ok);
  FakeBus unknown;
  unknown.put(0x76, 0xD0, {0x42});  // autre puce sur le bus : ignorée
  assert(!sensor.begin(unknown));
  FakeBus blank;  // identité correcte mais coefficients vides (puce qui ne répond pas vraiment)
  blank.put(0x76, 0xD0, {0x58});
  assert(!sensor.begin(blank));
  // Le bus tombe après la détection : pas de mesure, pas de plantage.
  FakeBus bus;
  bus.put(0x76, 0xD0, {0x58});
  std::vector<uint8_t> cal;
  for (int v : {27504, 26435, -1000, 36477, -10685, 3024, 2855, 140, -7, 15500, -14600, 6000}) append(cal, le16(v & 0xFFFF));
  bus.put(0x76, 0x88, cal);
  assert(sensor.begin(bus));
  bus.dead = true;
  assert(!sensor.read(bus).ok);
  assert(std::string(hpenv::chipName(hpenv::BME680)) == "BME680" && std::string(hpenv::chipName(hpenv::NONE)).empty());
}

int main() {
  bmp180();
  bmx280(false);
  bmx280(true);
  bme680();
  failures();
  puts("env tests OK");
}
