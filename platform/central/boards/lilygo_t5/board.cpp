// LilyGo T5 4,7" e-paper : écran ED047TC1 (960x540, 16 gris) piloté par epdiy, boutons, journal sur une partition FAT de la flash.
// Le tronc commun dessine en RGB565 ; chaque pixel devient un gris de 4 bits dans le tampon de l'écran (deux pixels par octet,
// le pixel impair dans les 4 bits de poids fort, comme epd_draw_pixel). lcdPresent() envoie ensuite à l'écran ce qui a changé : une mise à jour dure une à deux secondes.
#include "board.h"
#include <Wire.h>
#include <math.h>
#include <string.h>
#include "draw.h"
#include "gfx.h"
#include "epd_highlevel.h"
#include "epdiy.h"
extern "C" {
#include "render.h"  // epd_renderer_init / epd_renderer_deinit : allumer et éteindre le pilote sans redéclarer la carte
}
#include "esp_heap_caps.h"
#include "esp_vfs_fat.h"
#include "wear_levelling.h"

namespace {
constexpr int kStride = LCD_W / 2;              // octets par ligne du tampon : deux pixels par octet
constexpr size_t kBytes = static_cast<size_t>(kStride) * LCD_H;
constexpr size_t kDriverBlock = 66 * 1024;     // bloc contigu pour allumer le pilote (table de 64 Ko)
constexpr int kTemperature = 20;                // pas de capteur sur la carte : température de la pièce supposée
constexpr int kClearEvery = 30;                 // un effacement complet (qui clignote) toutes les 30 mises à jour partielles : efface les images rémanentes
constexpr size_t kPageChange = kBytes / 5;      // plus d'un cinquième de l'écran modifié : autre page, effacement complet d'abord
EpdiyHighlevelState hl;
uint8_t* fb = nullptr;
uint8_t* shown = nullptr;  // copie de ce que l'écran montre (en mémoire PSRAM) : permet de savoir combien l'image a changé
int sinceClear = 0;
bool epdOk = false, dirty = false, flipped = false;
// Le pilote (table de 64 Ko, tâches et tampons DMA, ~100 Ko de mémoire interne) n'est allumé que pendant un rafraîchissement :
// le reste du temps, cette mémoire sert au Wi-Fi et aux connexions HTTPS (météo, mises à jour), qui échouaient faute de place.
bool rendererOn = false;
int batteryMv = -1;  // tension de la batterie (mV), lue pendant que l'écran est alimenté ; -1 : pas de mesure

void rendererStart() {
  if (rendererOn) return;
  epd_renderer_init(EPD_LUT_64K, nullptr);
  rendererOn = true;
}

void rendererStop() {
  if (!rendererOn) return;
  epd_renderer_deinit();
  rendererOn = false;
}

void logMemory(const char* when) {
  Serial.printf("[MEM] %s : internal free %u, largest block %u, PSRAM free %u\n", when,
                static_cast<unsigned>(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                static_cast<unsigned>(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
                static_cast<unsigned>(ESP.getFreePsram()));
}

// La batterie est sur GPIO 36 derrière un pont diviseur par 2, alimenté seulement avec l'écran (epd_poweron).
void readBattery() {
  uint32_t total = 0;
  for (int i = 0; i < 8; ++i) total += analogReadMilliVolts(36);
  const int mv = static_cast<int>(total / 8) * 2;
  batteryMv = mv > 2500 ? mv : -1;  // en dessous : pas de batterie branchée (ou alimentation USB seule)
}
int updates = 0;
bool touchSeen = false;
wl_handle_t wear = WL_INVALID_HANDLE;
bool storageOk = false;

// Gris sur 4 bits (0 noir, 15 blanc) d'une couleur RGB565. Les tons moyens sont nettement assombris (gamma 2,6) : sur l'écran
// réel, les mascottes et les icônes en couleurs pâles sortaient délavées ; le blanc reste blanc.
uint8_t levels[256];
void buildLevels() {
  for (int v = 0; v < 256; ++v) levels[v] = static_cast<uint8_t>(powf(v / 255.0f, 2.6f) * 15.0f + 0.5f);
}
inline uint8_t grey(uint16_t c) {
  // 5 et 6 bits étendus à 8 (31 -> 255, et non 248) : le blanc donne bien le niveau 15, le fond n'est plus gris clair.
  const uint32_t r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
  const uint32_t r8 = (r << 3) | (r >> 2), g8 = (g << 2) | (g >> 4), b8 = (b << 3) | (b >> 2);
  const uint32_t y = (r8 * 77 + g8 * 150 + b8 * 29) >> 8;  // 0..255 (poids 0,30 0,59 0,11)
  return levels[y > 255 ? 255 : y];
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
    const int py = flipped ? LCD_H - 1 - (y + row) : y + row;
    uint8_t* line = fb + static_cast<size_t>(py) * kStride;
    for (int col = 0; col < w; ++col) {
      const int px = flipped ? LCD_W - 1 - (x + col) : x + col;
      uint8_t& cell = line[px >> 1];
      const uint8_t level = grey(source[col]);
      cell = (px & 1) ? static_cast<uint8_t>((cell & 0x0F) | (level << 4)) : static_cast<uint8_t>((cell & 0xF0) | level);
    }
  }
  dirty = true;
}

bool boardInit() {
  buildLevels();
  // Table de 64 Ko : sur un ESP32 (sortie I2S), la mise à jour par différence (epd_hl_update_screen) n'a pas de version 1 Ko.
  epd_init(&epd_board_lilygo_t5_47, &ED047TC1, EPD_LUT_64K);
  rendererOn = true;
  hl = epd_hl_init(EPD_BUILTIN_WAVEFORM);
  fb = epd_hl_get_framebuffer(&hl);
  if (!fb) {
    Serial.println("[BOARD] e-paper framebuffer allocation failed (PSRAM ?)");
    return false;
  }
  epdOk = true;
  memset(fb, 0xFF, kBytes);
  shown = static_cast<uint8_t*>(heap_caps_malloc(kBytes, MALLOC_CAP_SPIRAM));
  if (shown) memset(shown, 0xFF, kBytes);
  epd_poweron();
  delay(150);
  probeTouch();
  epd_fullclear(&hl, kTemperature);  // l'écran garde l'image d'avant la coupure : on repart d'un blanc propre
  readBattery();
  epd_poweroff();
  logMemory("display on");
  rendererStop();
  logMemory("display off");
  Serial.printf("[BOARD] e-paper %dx%d ready, free heap %u, PSRAM %u\n", epd_width(), epd_height(), static_cast<unsigned>(ESP.getFreeHeap()),
                static_cast<unsigned>(ESP.getFreePsram()));
  drawFill(hpTheme().bg);
  return true;
}

// Montre ce qui a été dessiné depuis la dernière fois ; rien à faire si rien n'a changé.
void lcdPresent() {
  if (!epdOk || !dirty) return;
  // Le pilote a besoin d'un bloc de 64 Ko de mémoire interne (table) et d'une centaine de Ko en tout. Pendant un téléchargement HTTPS
  // (mise à jour, météo) ils ne sont pas libres : allumer le pilote ferait alors un abort(). On saute ce rafraîchissement ; l'image
  // est montrée au prochain changement.
  if (!rendererOn) {
    // On essaie vraiment d'obtenir le bloc de la table : s'il est libre, le pilote l'obtiendra aussi juste après.
    void* probe = heap_caps_malloc(kDriverBlock, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!probe) {
      static uint32_t lastLog = 0;
      if (!lastLog || millis() - lastLog > 30000) {
        lastLog = millis();
        logMemory("refresh postponed");
      }
      return;  // dirty reste vrai : le prochain passage de la boucle réessaie
    }
    heap_caps_free(probe);
  }
  dirty = false;
  size_t changed = kBytes;
  int top = LCD_H, bottom = -1, left = kStride, right = -1;  // rectangle englobant ce qui a changé (colonnes en octets : deux pixels)
  if (shown) {
    changed = 0;
    for (int row = 0; row < LCD_H; ++row) {
      const size_t base = static_cast<size_t>(row) * kStride;
      for (int col = 0; col < kStride; ++col)
        if (fb[base + col] != shown[base + col]) {
          ++changed;
          if (row < top) top = row;
          bottom = row;
          if (col < left) left = col;
          if (col > right) right = col;
        }
    }
    if (changed == 0) return;  // redessiné à l'identique : inutile de rafraîchir (et de fatiguer l'écran)
  }
  const uint32_t started = millis();
  rendererStart();
  epd_poweron();
  ++updates;
  if (changed > kPageChange || ++sinceClear >= kClearEvery) {
    sinceClear = 0;
    // Effacement complet : le tampon est conservé, puis redessiné en entier.
    uint8_t* keep = static_cast<uint8_t*>(heap_caps_malloc(kBytes, MALLOC_CAP_SPIRAM));
    if (keep) memcpy(keep, fb, kBytes);
    epd_fullclear(&hl, kTemperature);
    if (keep) {
      memcpy(fb, keep, kBytes);
      heap_caps_free(keep);
    }
  }
  EpdDrawError error;
  const int margin = 6;  // pixels autour de ce qui a changé
  const int x0 = (left * 2 - margin) < 0 ? 0 : (left * 2 - margin) & ~1, y0 = top - margin < 0 ? 0 : top - margin;
  const int x1 = (right * 2 + 2 + margin) > LCD_W ? LCD_W : (right * 2 + 2 + margin + 1) & ~1, y1 = bottom + 1 + margin > LCD_H ? LCD_H : bottom + 1 + margin;
  const bool local = shown && changed <= kPageChange && static_cast<long>(x1 - x0) * (y1 - y0) < static_cast<long>(LCD_W) * LCD_H * 2 / 5;
  if (local && sinceClear > 0) {
    // Petite zone qui change (l'heure, une case cochée) : elle est blanchie puis redessinée seule. Sans cela, les images des minutes
    // précédentes s'empilent en traces grises ; seule cette zone clignote, pas tout l'écran.
    const EpdRect area = {x0, y0, x1 - x0, y1 - y0};
    epd_clear_area(area);
    for (int row = y0; row < y1; ++row) memset(hl.back_fb + static_cast<size_t>(row) * kStride + x0 / 2, 0xFF, (x1 - x0) / 2);
    error = epd_hl_update_area(&hl, MODE_GC16, kTemperature, area);
  } else {
    error = epd_hl_update_screen(&hl, MODE_GC16, kTemperature);
  }
  if (shown) memcpy(shown, fb, kBytes);
  readBattery();
  epd_poweroff();
  rendererStop();
  if (updates % 10 == 1) logMemory("after update");
  Serial.printf("[EPD] update %d : %s, %u ms%s\n", updates, error == EPD_DRAW_SUCCESS ? "ok" : "ERROR", static_cast<unsigned>(millis() - started), local && sinceClear > 0 ? " (zone)" : "");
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

// Batterie : pourcentage approché d'après la tension d'un Li-ion (3,3 V vide, 4,15 V pleine) ; -1 sans mesure.
int boardBatteryPercent() {
  if (batteryMv < 0) return -1;
  const int percent = (batteryMv - 3300) * 100 / (4150 - 3300);
  return percent < 0 ? 0 : percent > 100 ? 100 : percent;
}
int boardBatteryMv() { return batteryMv; }
