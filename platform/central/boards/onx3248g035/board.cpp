// Open Nextion ONX3248G035 : écran ST7796 en SPI, tactile CST826 et expandeur PCF8574 sur I2C, microSD en SD/MMC un bit.
// Séquence d'initialisation et brochage repris des exemples du fabricant (OpenNextion/OpenNextion-SKU-ONX3248G035).
// L'écran est en paysage 480x320 ; le tronc commun dessine une vue de la même taille (VIEW_X, VIEW_Y nuls).
#include "board.h"
#include <Wire.h>
#include <string.h>
#include "draw.h"
#include "gfx.h"
#include "driver/sdmmc_host.h"
#include "driver/spi_master.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_vfs_fat.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdmmc_cmd.h"

namespace {
esp_lcd_panel_io_handle_t io = nullptr;
SemaphoreHandle_t sent = nullptr;
uint16_t* band = nullptr;
bool lcdOk = false;
sdmmc_card_t* card = nullptr;
uint8_t expander = 0xFF;  // l'expandeur n'écrit qu'un octet à la fois : on garde l'état pour ne pas toucher aux autres sorties

bool IRAM_ATTR colorDone(esp_lcd_panel_io_handle_t, esp_lcd_panel_io_event_data_t*, void*) {
  BaseType_t woken = pdFALSE;
  xSemaphoreGiveFromISR(sent, &woken);
  return woken == pdTRUE;
}

void expanderWrite(uint8_t bit, bool high) {
  if (high) expander |= (1 << bit);
  else expander &= ~(1 << bit);
  Wire.beginTransmission(PCF8574_ADDR);
  Wire.write(expander);
  if (Wire.endTransmission() != 0) Serial.println("[BOARD] PCF8574 not answering");
}

uint8_t madctl = LCD_MADCTL;  // orientation courante (LCD_MADCTL, ou retournée par boardFlip)

struct Command { uint8_t code, length, data[14]; uint16_t wait; };
const Command kInit[] = {
    {0x11, 0, {}, 120}, {0x36, 1, {LCD_MADCTL}, 0}, {0x3A, 1, {0x05}, 0},
    {0xF0, 1, {0xC3}, 0}, {0xF0, 1, {0x96}, 0}, {0xB4, 1, {0x01}, 0}, {0xB7, 1, {0xC6}, 0},
    {0xC0, 2, {0x80, 0x45}, 0}, {0xC1, 1, {0x13}, 0}, {0xC2, 1, {0xA7}, 0}, {0xC5, 1, {0x0A}, 0},
    {0xE8, 8, {0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33}, 0},
    {0xE0, 14, {0xD0, 0x08, 0x0F, 0x06, 0x06, 0x33, 0x30, 0x33, 0x47, 0x17, 0x13, 0x13, 0x2B, 0x31}, 0},
    {0xE1, 14, {0xD0, 0x0A, 0x11, 0x0B, 0x09, 0x07, 0x2F, 0x33, 0x47, 0x38, 0x15, 0x16, 0x2C, 0x32}, 0},
    {0xF0, 1, {0x3C}, 0}, {0xF0, 1, {0x69}, 120},
    {0x20, 0, {}, 0},  // couleurs non inversées (le fabricant envoie 0x21 puis 0x20)
    {0x29, 0, {}, 20}};

bool initLcd() {
  spi_bus_config_t bus = {};
  bus.sclk_io_num = PIN_LCD_SCLK;
  bus.mosi_io_num = PIN_LCD_MOSI;
  bus.miso_io_num = -1;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = PANEL_W * HP_SLICE * 2;
  if (spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO) != ESP_OK) return false;
  esp_lcd_panel_io_spi_config_t config = {};
  config.dc_gpio_num = static_cast<gpio_num_t>(PIN_LCD_DC);
  config.cs_gpio_num = static_cast<gpio_num_t>(PIN_LCD_CS);
  config.pclk_hz = LCD_SPI_HZ;
  config.lcd_cmd_bits = 8;
  config.lcd_param_bits = 8;
  config.spi_mode = 0;
  config.trans_queue_depth = 4;
  config.on_color_trans_done = colorDone;
  if (esp_lcd_new_panel_io_spi(static_cast<esp_lcd_spi_bus_handle_t>(SPI2_HOST), &config, &io) != ESP_OK) return false;
  // Reset par l'expandeur (le contrôleur de l'écran n'a pas de broche de reset sur l'ESP32).
  expanderWrite(PCF8574_LCD_RST, true);
  delay(20);
  expanderWrite(PCF8574_LCD_RST, false);
  delay(120);
  expanderWrite(PCF8574_LCD_RST, true);
  delay(120);
  for (const Command& c : kInit) {
    if (esp_lcd_panel_io_tx_param(io, c.code, c.data, c.length) != ESP_OK) return false;
    if (c.wait) delay(c.wait);
  }
  return true;
}

// Écrit une bande de l'écran physique (coordonnées de l'écran, pas de la vue).
void panelBlit(int x, int y, int w, int h, const uint16_t* pixels) {
  // Le contrôleur lit les couleurs octet de poids fort d'abord : on échange les octets en copiant.
  for (int i = 0; i < w * h; ++i) band[i] = __builtin_bswap16(pixels[i]);
  const int x1 = x + w - 1, y1 = y + h - 1;
  const uint8_t columns[4] = {uint8_t(x >> 8), uint8_t(x), uint8_t(x1 >> 8), uint8_t(x1)};
  const uint8_t rows[4] = {uint8_t(y >> 8), uint8_t(y), uint8_t(y1 >> 8), uint8_t(y1)};
  esp_lcd_panel_io_tx_param(io, 0x2A, columns, 4);
  esp_lcd_panel_io_tx_param(io, 0x2B, rows, 4);
  // Attendre la fin du transfert avant de réutiliser le tampon.
  if (esp_lcd_panel_io_tx_color(io, 0x2C, band, static_cast<size_t>(w) * h * 2) == ESP_OK) xSemaphoreTake(sent, pdMS_TO_TICKS(200));
}

void panelFill(uint16_t color) {
  static uint16_t row[PANEL_W * HP_SLICE];
  for (int i = 0; i < PANEL_W * HP_SLICE; ++i) row[i] = color;
  for (int y = 0; y < PANEL_H; y += HP_SLICE) panelBlit(0, y, PANEL_W, PANEL_H - y < HP_SLICE ? PANEL_H - y : HP_SLICE, row);
}

bool touchRegisters(uint8_t reg, uint8_t* out, uint8_t count) {
  Wire.beginTransmission(CST826_ADDR);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(static_cast<uint8_t>(CST826_ADDR), count) != count) return false;
  for (uint8_t i = 0; i < count; ++i) out[i] = Wire.read();
  return true;
}
}  // namespace

void boardPower() {}

void lcdBacklight(uint8_t percent) {
  if (percent > 100) percent = 100;
  ledcWrite(PIN_LCD_BL, static_cast<uint32_t>(percent) * 255 / 100);
}

void lcdBlit(int x, int y, int w, int h, const uint16_t* pixels) {
  if (!lcdOk || w < 1 || h < 1 || w > LCD_W || h > HP_SLICE) return;
  panelBlit(x + VIEW_X, y + VIEW_Y, w, h, pixels);
}

bool boardInit() {
  ledcAttach(PIN_LCD_BL, 5000, 8);
  lcdBacklight(0);
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);
  sent = xSemaphoreCreateBinary();
  band = static_cast<uint16_t*>(heap_caps_malloc(PANEL_W * HP_SLICE * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
  delay(100);
  if (!sent || !band || !initLcd()) return false;
  lcdOk = true;
  panelFill(0x0000);  // bordure noire autour de la vue
  drawFill(hpTheme().bg);
  lcdBacklight(70);
  uint8_t id = 0;
  if (touchRegisters(0xAA, &id, 1)) Serial.printf("[TOUCH] CST826 id=0x%02X\n", id);
  else Serial.println("[TOUCH] CST826 not answering");
  return true;
}

// Rotation de 180° : on inverse MX et MY ; le toucher lit la même variable. À faire avant de redessiner l'écran.
void boardFlip(bool flipped) {
  madctl = flipped ? (LCD_MADCTL ^ 0xC0) : LCD_MADCTL;
  if (io) esp_lcd_panel_io_tx_param(io, 0x36, &madctl, 1);
}

bool touchRead(int& x, int& y, int& rawA, int& rawB) {
  uint8_t data[5];
  if (!touchRegisters(0x02, data, 5) || (data[0] & 0x0F) == 0) return false;
  rawA = ((data[1] & 0x0F) << 8) | data[2];
  rawB = ((data[3] & 0x0F) << 8) | data[4];
  // Le tactile donne les coordonnées de l'écran portrait de référence (MADCTL 0x48) : on retrouve la colonne et la ligne du
  // contrôleur, puis la position dans l'écran réglé par madctl (mêmes bits MX 0x40, MY 0x80 et MV 0x20).
  int column = 319 - rawA, row = rawB;
  if (madctl & 0x40) column = 319 - column;
  if (madctl & 0x80) row = 479 - row;
  const int px = (madctl & 0x20) ? row : column;
  const int py = (madctl & 0x20) ? column : row;
  x = px - VIEW_X;
  y = py - VIEW_Y;
  return x >= 0 && x < LCD_W && y >= 0 && y < LCD_H;  // un toucher sur la bordure noire est ignoré
}

bool sdMounted() { return card != nullptr; }

bool sdMount() {
  if (card) return true;
  expanderWrite(PCF8574_SD_CS, true);  // la carte est en SD/MMC : sa broche CS reste haute
  sdmmc_host_t host = SDMMC_HOST_DEFAULT();
  host.max_freq_khz = SDMMC_FREQ_DEFAULT;
  sdmmc_slot_config_t slot = SDMMC_SLOT_CONFIG_DEFAULT();
  slot.width = 1;
  slot.clk = static_cast<gpio_num_t>(PIN_SD_CLK);
  slot.cmd = static_cast<gpio_num_t>(PIN_SD_CMD);
  slot.d0 = static_cast<gpio_num_t>(PIN_SD_D0);
  slot.flags |= SDMMC_SLOT_FLAG_INTERNAL_PULLUP;
  esp_vfs_fat_mount_config_t mount = {};
  mount.format_if_mount_failed = false;
  mount.max_files = 4;
  sdmmc_card_t* found = nullptr;
  const esp_err_t error = esp_vfs_fat_sdmmc_mount(SD_MOUNT, &host, &slot, &mount, &found);
  if (error != ESP_OK) {
    Serial.printf("[SD] mount failed: %s\n", esp_err_to_name(error));
    return false;
  }
  card = found;
  Serial.printf("[SD] mounted %s\n", found->cid.name);
  return true;
}
