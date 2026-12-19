// ESP32-C3 super mini : OLED 128x64 en I2C (SSD1306 ou SH1106) (image en mémoire, 1 Ko, envoyée par lcdPresent), microSD en SPI, boutons.
// Les broches viennent de la NVS (commande série « pins ») ou, à défaut, de board_config.h.
#include "board.h"
#include <Preferences.h>
#include <Wire.h>
#include <string.h>
#include "draw.h"
#include "driver/sdspi_host.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"

namespace {
HpPins pins = {HP_DEFAULT_SDA, HP_DEFAULT_SCL, HP_DEFAULT_SD_SCK, HP_DEFAULT_SD_MISO, HP_DEFAULT_SD_MOSI, HP_DEFAULT_SD_CS,
               HP_DEFAULT_KEY_OK, HP_DEFAULT_KEY_BACK, HP_DEFAULT_KEY_UP, HP_DEFAULT_KEY_DOWN, HP_DEFAULT_OLED_ADDR, HP_DEFAULT_OLED_CHIP};
bool pinsLoaded = false;
uint8_t fb[LCD_W * LCD_H / 8];  // une page = 8 lignes ; un octet = une colonne de 8 pixels (bit 0 en haut)
bool oledOk = false, dirty = false, asleep = false;
sdmmc_card_t* card = nullptr;

struct Field {
  const char* name;
  int8_t* pin;
};
const Field kFields[] = {{"sda", &pins.sda}, {"scl", &pins.scl}, {"sck", &pins.sck}, {"miso", &pins.miso}, {"mosi", &pins.mosi},
                         {"cs", &pins.cs},   {"ok", &pins.ok},   {"back", &pins.back}, {"up", &pins.up},   {"down", &pins.down}};

void loadPins() {
  if (pinsLoaded) return;
  pinsLoaded = true;
  Preferences p;
  if (!p.begin("hp_pins", true)) return;
  for (const Field& f : kFields) *f.pin = static_cast<int8_t>(p.getChar(f.name, *f.pin));
  pins.addr = p.getUChar("addr", pins.addr);
  pins.chip = p.getUShort("chip", pins.chip);
  if (pins.chip != 1106) pins.chip = 1306;
  p.end();
}

void command(uint8_t c) {
  Wire.beginTransmission(pins.addr);
  Wire.write(0x00);
  Wire.write(c);
  Wire.endTransmission();
}
}  // namespace

const HpPins& hpPins() {
  loadPins();
  return pins;
}

// « pins » : montre les broches ; « pins sda=8 scl=9 ok=3 addr=0x3d chip=1106 » : les change puis redémarre ; « pins reset » : défaut.
void boardPinsCommand(const String& line) {
  loadPins();
  String args = line.substring(4);
  args.trim();
  if (args.length()) {
    Preferences p;
    if (!p.begin("hp_pins", false)) {
      Serial.println("[PINS] NVS unavailable");
      return;
    }
    if (args == "reset") {
      p.clear();
    } else {
      int start = 0;
      while (start < static_cast<int>(args.length())) {
        int end = args.indexOf(' ', start);
        if (end < 0) end = args.length();
        const String pair = args.substring(start, end);
        start = end + 1;
        const int eq = pair.indexOf('=');
        if (eq <= 0) continue;
        const String name = pair.substring(0, eq);
        const long value = strtol(pair.substring(eq + 1).c_str(), nullptr, 0);
        bool known = false;
        if (name == "chip" && (value == 1306 || value == 1106)) {
          p.putUShort("chip", static_cast<uint16_t>(value));
          known = true;
        }
        if (name == "addr" && value > 0 && value < 0x80) {
          p.putUChar("addr", static_cast<uint8_t>(value));
          known = true;
        }
        for (const Field& f : kFields) {
          if (name == f.name && value >= -1 && value <= 21) {
            p.putChar(f.name, static_cast<int8_t>(value));
            known = true;
          }
        }
        if (!known) Serial.printf("[PINS] ignored: %s\n", pair.c_str());
      }
    }
    p.end();
    Serial.println("[PINS] saved, restarting");
    delay(200);
    ESP.restart();
  }
  Serial.printf("[PINS] chip=%u sda=%d scl=%d addr=0x%02X sck=%d miso=%d mosi=%d cs=%d ok=%d back=%d up=%d down=%d (-1 : absent)\n", pins.chip, pins.sda, pins.scl,
                pins.addr, pins.sck, pins.miso, pins.mosi, pins.cs, pins.ok, pins.back, pins.up, pins.down);
  Serial.println("[PINS] change : pins sda=20 scl=21 ok=9 ... (puis redémarrage) ; pins reset : valeurs par défaut");
}

void boardPower() { loadPins(); }

void lcdBlit(int x, int y, int w, int h, const uint16_t* pixels) {
  if (w < 1 || h < 1 || x < 0 || y < 0 || x + w > LCD_W || y + h > LCD_H) return;
  for (int row = 0; row < h; ++row) {
    for (int col = 0; col < w; ++col) {
      const uint16_t c = pixels[row * w + col];
      // Allumé si assez clair (texte lissé compris) : luminance sur 0..63.
      const int luma = (((c >> 11) & 31) * 2 * 30 + ((c >> 5) & 63) * 59 + (c & 31) * 2 * 11) / 100;
      const int px = x + col, py = y + row;
      uint8_t& cell = fb[(py >> 3) * LCD_W + px];
      const uint8_t bit = static_cast<uint8_t>(1 << (py & 7));
      if (luma >= 24) cell |= bit;
      else cell &= static_cast<uint8_t>(~bit);
    }
  }
  dirty = true;
}

void lcdPresent() {
  if (!oledOk || !dirty) return;
  dirty = false;
  for (int page = 0; page < LCD_H / 8; ++page) {
    command(static_cast<uint8_t>(0xB0 + page));
    command(pins.chip == 1106 ? 0x02 : 0x00);  // SH1106 : 132 colonnes, l'écran commence à la colonne 2
    command(0x10);
    for (int col = 0; col < LCD_W; col += 16) {
      Wire.beginTransmission(pins.addr);
      Wire.write(0x40);
      Wire.write(&fb[page * LCD_W + col], 16);
      Wire.endTransmission();
    }
  }
}

void lcdBacklight(uint8_t percent) {
  if (!oledOk) return;
  if (percent == 0) {
    if (!asleep) command(0xAE);  // écran éteint
    asleep = true;
    return;
  }
  if (asleep) command(0xAF);
  asleep = false;
  command(0x81);
  command(static_cast<uint8_t>(percent >= 100 ? 0xCF : percent * 2));
}

bool boardInit() {
  loadPins();
  if (pins.sda < 0 || pins.scl < 0) {
    Serial.println("[OLED] no I2C pins configured");
    return false;
  }
  Wire.begin(pins.sda, pins.scl, 400000);
  Wire.beginTransmission(pins.addr);
  if (Wire.endTransmission() != 0) {
    Serial.printf("[OLED] nothing at 0x%02X on SDA %d / SCL %d : check the wiring or « pins »\n", pins.addr, pins.sda, pins.scl);
    return false;
  }
  // Séquences d'allumage : la grande différence est l'alimentation de l'écran. Le SSD1306 a besoin de sa pompe de charge
  // (0x8D 0x14), sans quoi il reste noir ; le SH1106 a son convertisseur (0xAD 0x8B).
  static const uint8_t ssd1306[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0x8D, 0x14, 0x20, 0x02, 0xA1, 0xC8,
                                    0xDA, 0x12, 0x81, 0xCF, 0xD9, 0xF1, 0xDB, 0x40, 0xA4, 0xA6, 0x2E, 0xAF};
  static const uint8_t sh1106[] = {0xAE, 0xD5, 0x80, 0xA8, 0x3F, 0xD3, 0x00, 0x40, 0xAD, 0x8B, 0xA1, 0xC8, 0xDA, 0x12,
                                   0x81, 0xCF, 0xD9, 0x22, 0xDB, 0x40, 0xA4, 0xA6, 0xAF};
  if (pins.chip == 1106)
    for (uint8_t c : sh1106) command(c);
  else
    for (uint8_t c : ssd1306) command(c);
  oledOk = true;
  memset(fb, 0, sizeof(fb));
  dirty = true;
  lcdPresent();
  Serial.printf("[OLED] %s ready at 0x%02X (SDA %d, SCL %d) ; black screen ? try « pins chip=%d »\n", pins.chip == 1106 ? "SH1106" : "SSD1306",
                pins.addr, pins.sda, pins.scl, pins.chip == 1106 ? 1306 : 1106);
  return true;
}

// Boutons retour, haut, bas : ceux relâchés depuis l'appel précédent (bits 1, 2, 4). Un bouton ne compte qu'après avoir été vu
// au repos, et seulement s'il a été tenu au moins 40 ms (rebonds).
int boardKeys() {
  static bool begun = false, armed[3] = {false, false, false}, down[3] = {false, false, false};
  static uint32_t since[3] = {0, 0, 0};
  const int8_t which[3] = {pins.back, pins.up, pins.down};
  if (!begun) {
    begun = true;
    for (int8_t pin : which)
      if (pin >= 0) pinMode(pin, INPUT_PULLUP);
  }
  int released = 0;
  const uint32_t now = millis();
  for (int i = 0; i < 3; ++i) {
    if (which[i] < 0) continue;
    const bool low = digitalRead(which[i]) == LOW;
    if (!low) {
      if (down[i] && now - since[i] >= 40) released |= 1 << i;
      armed[i] = true;
      down[i] = false;
    } else if (armed[i] && !down[i]) {
      down[i] = true;
      since[i] = now;
    }
  }
  return released;
}

bool sdMounted() { return card != nullptr; }

bool sdMount() {
  if (card) return true;
  if (pins.sck < 0 || pins.miso < 0 || pins.mosi < 0 || pins.cs < 0) return false;
  spi_bus_config_t bus = {};
  bus.mosi_io_num = pins.mosi;
  bus.miso_io_num = pins.miso;
  bus.sclk_io_num = pins.sck;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = 4096;
  static bool busReady = false;
  if (!busReady) {
    const esp_err_t e = spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);
    if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) {
      Serial.printf("[SD] SPI bus failed: %s\n", esp_err_to_name(e));
      return false;
    }
    busReady = true;
  }
  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  host.slot = SPI2_HOST;
  host.max_freq_khz = 20000;
  sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
  slot.gpio_cs = static_cast<gpio_num_t>(pins.cs);
  slot.host_id = SPI2_HOST;
  esp_vfs_fat_mount_config_t mc = {};
  mc.format_if_mount_failed = false;
  mc.max_files = 4;
  sdmmc_card_t* c = nullptr;
  const esp_err_t e = esp_vfs_fat_sdspi_mount(SD_MOUNT, &host, &slot, &mc, &c);
  if (e != ESP_OK) {
    Serial.printf("[SD] mount failed: %s\n", esp_err_to_name(e));
    return false;
  }
  card = c;
  Serial.printf("[SD] mounted %s\n", c->cid.name);
  return true;
}
