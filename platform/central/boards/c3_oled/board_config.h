// ESP32-C3 super mini + écran OLED 128x64 en I2C (SSD1306, le plus courant en 0,96″, ou SH1106 : « pins chip=1106 »), 4 boutons vers la masse, carte microSD en SPI, capteur BMP/BME en option.
// Le câblage est libre sur cette carte : les broches ci-dessous sont celles par défaut, et chacune se change sans recompiler
// (commande série « pins », gardée en NVS ; voir board.cpp et le README).
#pragma once
#define HP_BOARD_ID "c3-oled"
#define HP_UPDATE_DIR "c3"  // dossier du firmware sur le site (flash/c3)
#define HP_BOARD_NAME "ESP32-C3 super mini OLED"
#define LCD_W 128
#define LCD_H 64
#define HP_MONO 1          // écran 1 bit : screen_mono.cpp, lcdPresent() envoie l'image à l'écran
#define HP_HAS_TOUCH 0
#define HP_NO_LARGE_FONT 1 // 4 Mo de flash comme la C6 : pas la grande police
#define HP_HAS_RELAY 1     // accès à distance par le relais
#define HP_AUX_KEYS 1      // boutons retour, haut, bas : boardKeys()
#define SD_MOUNT "/sd"
#define HP_PIN_CONFIG 1    // broches réglables à l'exécution (commande série « pins »)
// Le bouton OK joue le rôle de BOOT (appui court : infos ou code d'appairage ; long : écran éteint ; très long : oubli du Wi-Fi).
#define HP_PIN_BUTTON (hpPins().ok)
#define HP_BUTTON_NAME "OK"

// Broches par défaut (GPIO de l'ESP32-C3) : le câblage de la première carte montée. Éviter 18 et 19 (USB) ; 2, 8 et 9 sont
// lues au démarrage (rester au repos à 1) : ne pas tenir le bouton de GPIO 2 ni BOOT pendant un reset. La carte SD utilise 8
// (la LED bleue de la carte clignote pendant les accès) et 9 (partagée avec le bouton BOOT : ne pas l'appuyer en marche).
#define HP_DEFAULT_SDA 21
#define HP_DEFAULT_SCL 20
#define HP_DEFAULT_OLED_ADDR 0x3C
#define HP_DEFAULT_OLED_CHIP 1306  // contrôleur de l'écran : 1306 (SSD1306) ou 1106 (SH1106)
#define HP_DEFAULT_SD_SCK 8
#define HP_DEFAULT_SD_MISO 7
#define HP_DEFAULT_SD_MOSI 9
#define HP_DEFAULT_SD_CS 10
#define HP_DEFAULT_KEY_OK 0
#define HP_DEFAULT_KEY_BACK 1
#define HP_DEFAULT_KEY_UP 2
#define HP_DEFAULT_KEY_DOWN 3

#ifdef __cplusplus
#include <stdint.h>
struct HpPins {
  int8_t sda, scl, sck, miso, mosi, cs, ok, back, up, down;
  uint8_t addr;   // adresse I2C de l'écran
  uint16_t chip;  // 1306 ou 1106
};
const HpPins& hpPins();
#endif
