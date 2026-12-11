// ESP32-C3 super mini : SH1106 en I2C (U8g2, tampon complet de 1 Ko), microSD seule sur le bus SPI.
#include "board.h"
#include "oled.h"
#include <Wire.h>
#include "driver/spi_master.h"
#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdspi_host.h"

#define BUS_HOST SPI2_HOST
static U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE, PIN_I2C_SCL, PIN_I2C_SDA);
static bool oledOk = false, busOk = false;
static sdmmc_card_t* card = nullptr;

U8G2& hpOled() { return oled; }
bool hpOledReady() { return oledOk; }

void boardPower() {}

bool boardInit() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(400000);
  Wire.beginTransmission(OLED_ADDR);
  if (Wire.endTransmission() != 0) {
    Serial.printf("[BOARD] OLED not answering at 0x%02X\n", OLED_ADDR);
    return false;
  }
  oled.setI2CAddress(OLED_ADDR * 2);
  oled.setBusClock(400000);
  if (!oled.begin()) return false;
  oled.enableUTF8Print();
  oled.clearBuffer();
  oled.sendBuffer();
  oledOk = true;
  for (uint8_t pin : {HP_PIN_KEY_BACK, HP_PIN_KEY_UP, HP_PIN_KEY_DOWN}) pinMode(pin, INPUT_PULLUP);
  return true;
}

// Pas de rétroéclairage : 0 éteint l'écran, sinon le pourcentage règle le contraste (plus doux la nuit).
void lcdBacklight(uint8_t percent) {
  if (!oledOk) return;
  if (percent > 100) percent = 100;
  oled.setPowerSave(percent == 0);
  if (percent) oled.setContrast(static_cast<uint8_t>(percent * 255 / 100));
}

bool sdMounted() { return card != nullptr; }

bool sdMount() {
  if (card) return true;
  if (!busOk) {
    pinMode(PIN_SD_CS, OUTPUT);
    digitalWrite(PIN_SD_CS, HIGH);
    spi_bus_config_t bus = {};
    bus.mosi_io_num = PIN_SPI_MOSI;
    bus.miso_io_num = PIN_SPI_MISO;
    bus.sclk_io_num = PIN_SPI_SCLK;
    bus.quadwp_io_num = -1;
    bus.quadhd_io_num = -1;
    bus.max_transfer_sz = 4096;
    if (spi_bus_initialize(BUS_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) {
      Serial.println("[SD] SPI bus init failed");
      return false;
    }
    busOk = true;
  }
  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  host.slot = BUS_HOST;
  host.max_freq_khz = 20000;
  sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
  slot.gpio_cs = (gpio_num_t)PIN_SD_CS;
  slot.host_id = BUS_HOST;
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
