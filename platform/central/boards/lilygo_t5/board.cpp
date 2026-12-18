// LilyGo T5 4,7" e-paper : écran ED047TC1 (960x540, 16 gris) piloté par epdiy, boutons, journal sur une partition FAT de la flash.
// Le tronc commun dessine une vue de 480x270 (RGB565) ; chaque pixel devient un carré de 2x2 dans le tampon de l'écran
// (4 bits par pixel). lcdPresent() envoie ensuite à l'écran ce qui a changé : une mise à jour dure une à deux secondes.
#include "board.h"
#include <Wire.h>
#include <string.h>
#include "draw.h"
#include "gfx.h"
#include "epd_highlevel.h"
#include "epdiy.h"
#include "esp_heap_caps.h"
#include "esp_vfs_fat.h"
#include "wear_levelling.h"

namespace {
constexpr int kStride = PANEL_W / 2;            // octets par ligne du tampon : deux pixels par octet
constexpr size_t kBytes = static_cast<size_t>(kStride) * PANEL_H;
constexpr int kTemperature = 20;                // pas de capteur sur la carte : température de la pièce supposée
constexpr int kClearEvery = 60;                 // un effacement complet (qui clignote) toutes les 60 mises à jour : efface les images rémanentes
EpdiyHighlevelState hl;
uint8_t* fb = nullptr;
bool epdOk = false, dirty = false, flipped = false;
int updates = 0;
bool touchSeen = false;
wl_handle_t wear = WL_INVALID_HANDLE;
bool storageOk = false;

// Gris sur 4 bits (0 noir, 15 blanc) d'une couleur RGB565.
inline uint8_t grey(uint16_t c) {
  const uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  const uint32_t y = (r * 8 * 77 + g * 4 * 150 + b * 8 * 29) >> 8;  // 0..255 (poids 0,30 0,59 0,11)
  return static_cast<uint8_t>(y >> 4);
}

void probeTouch() {
  const int pins[2][2] = {{PIN_TOUCH_SDA, PIN_TOUCH_SCL}, {PIN_TOUCH_SCL, PIN_TOUCH_SDA}};
  const uint8_t addresses[2] = {0x5D, 0x14};  // GT911, selon le niveau de INT au reset
  for (const auto& pair : pins) {
    Wire.begin(pair[0], pair[1], 100000);
    for (const uint8_t address : addresses) {
      Wire.beginTransmission(address);
      if (Wire.endTransmission() == 0) {
        Serial.printf("[TOUCH] GT911 answering at 0x%02X (SDA %d, SCL %d) : touch panel present, not used yet\n", address, pair[0], pair[1]);
        touchSeen = true;
        Wire.end();
        return;
      }
    }
    Wire.end();
  }
  Serial.println("[TOUCH] nothing answering on the touch connector : no touch panel (buttons only)");
}
}  // namespace

void boardPower() {}

void lcdBacklight(uint8_t) {}  // pas d'éclairage

void lcdBlit(int x, int y, int w, int h, const uint16_t* pixels) {
  if (!fb || w < 1 || h < 1 || x < 0 || y < 0 || x + w > LCD_W || y + h > LCD_H) return;
  for (int row = 0; row < h; ++row) {
    const uint16_t* source = pixels + row * w;
    // Deux lignes de l'écran par ligne de la vue ; une colonne de la vue = un octet (deux pixels identiques).
    int top = 2 * (y + row);
    if (flipped) top = PANEL_H - 2 - top;
    uint8_t* a = fb + static_cast<size_t>(top) * kStride;
    uint8_t* b = a + kStride;
    for (int col = 0; col < w; ++col) {
      const uint8_t pair = static_cast<uint8_t>(grey(source[col]) * 0x11);
      const int index = flipped ? kStride - 1 - (x + col) : x + col;
      a[index] = pair;
      b[index] = pair;
    }
  }
  dirty = true;
}

bool boardInit() {
  epd_init(&epd_board_lilygo_t5_47, &ED047TC1, EPD_LUT_1K);
  hl = epd_hl_init(EPD_BUILTIN_WAVEFORM);
  fb = epd_hl_get_framebuffer(&hl);
  if (!fb) {
    Serial.println("[BOARD] e-paper framebuffer allocation failed (PSRAM ?)");
    return false;
  }
  epdOk = true;
  memset(fb, 0xFF, kBytes);
  epd_poweron();
  delay(150);
  probeTouch();
  epd_fullclear(&hl, kTemperature);  // l'écran garde l'image d'avant la coupure : on repart d'un blanc propre
  epd_poweroff();
  Serial.printf("[BOARD] e-paper %dx%d ready, free heap %u, PSRAM %u\n", epd_width(), epd_height(), static_cast<unsigned>(ESP.getFreeHeap()),
                static_cast<unsigned>(ESP.getFreePsram()));
  drawFill(hpTheme().bg);
  return true;
}

// Montre ce qui a été dessiné depuis la dernière fois ; rien à faire si rien n'a changé.
void lcdPresent() {
  if (!epdOk || !dirty) return;
  dirty = false;
  const uint32_t started = millis();
  epd_poweron();
  if (++updates % kClearEvery == 0) {
    // Effacement complet : le tampon est conservé, puis redessiné en entier.
    uint8_t* keep = static_cast<uint8_t*>(heap_caps_malloc(kBytes, MALLOC_CAP_SPIRAM));
    if (keep) memcpy(keep, fb, kBytes);
    epd_fullclear(&hl, kTemperature);
    if (keep) {
      memcpy(fb, keep, kBytes);
      heap_caps_free(keep);
    }
  }
  const EpdDrawError error = epd_hl_update_screen(&hl, MODE_GC16, kTemperature);
  epd_poweroff();
  Serial.printf("[EPD] update %d : %s, %u ms\n", updates, error == EPD_DRAW_SUCCESS ? "ok" : "ERROR", static_cast<unsigned>(millis() - started));
}

// Rotation de 180° : le prochain dessin sort à l'envers ; le tronc commun redessine tout après cet appel.
void boardFlip(bool value) { flipped = value; }

bool touchRead(int&, int&, int&, int&) { return false; }
bool boardTouchPresent() { return touchSeen; }

bool sdMounted() { return storageOk; }

// Pas de microSD : le journal va dans une partition FAT de la flash (usure répartie), montée au même endroit que l'aurait été la carte.
bool sdMount() {
  if (storageOk) return true;
  esp_vfs_fat_mount_config_t config = {};
  config.format_if_mount_failed = true;  // première fois : la partition est vide
  config.max_files = 4;
  config.allocation_unit_size = CONFIG_WL_SECTOR_SIZE;
  const esp_err_t error = esp_vfs_fat_spiflash_mount_rw_wl(SD_MOUNT, "storage", &config, &wear);
  if (error != ESP_OK) {
    Serial.printf("[STORAGE] flash FAT mount failed: %s\n", esp_err_to_name(error));
    return false;
  }
  storageOk = true;
  Serial.println("[STORAGE] flash FAT partition mounted");
  return true;
}
