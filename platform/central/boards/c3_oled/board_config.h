// ESP32-C3 super mini + écran OLED SH1106 128x64 (I2C), 4 boutons vers la masse, carte microSD en SPI, capteur BMP/BME en option.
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
#define HP_CAN_FLIP 1      // écran retourné de 180° (dans lcdBlit)
#define HP_AUX_KEYS 1      // boutons retour, haut, bas : boardKeys()
#define SD_MOUNT "/sd"
#define HP_PIN_CONFIG 1    // broches réglables à l'exécution (commande série « pins »)
// Le bouton OK joue le rôle de BOOT (appui court : infos ou code d'appairage ; long : écran éteint ; très long : oubli du Wi-Fi).
#define HP_PIN_BUTTON (hpPins().ok)
#define HP_BUTTON_NAME "OK"

// Broches par défaut (GPIO de l'ESP32-C3). Éviter 18 et 19 (USB) ; 2, 8 et 9 sont lues au démarrage (rester au repos à 1).
#define HP_DEFAULT_SDA 20
#define HP_DEFAULT_SCL 21
#define HP_DEFAULT_OLED_ADDR 0x3C
#define HP_DEFAULT_SD_SCK 4
#define HP_DEFAULT_SD_MISO 5
#define HP_DEFAULT_SD_MOSI 6
#define HP_DEFAULT_SD_CS 7
#define HP_DEFAULT_KEY_OK 9     // le bouton BOOT de la carte
#define HP_DEFAULT_KEY_BACK 10
#define HP_DEFAULT_KEY_UP 0
#define HP_DEFAULT_KEY_DOWN 1

#ifdef __cplusplus
#include <stdint.h>
struct HpPins {
  int8_t sda, scl, sck, miso, mosi, cs, ok, back, up, down;
  uint8_t addr;  // adresse I2C de l'écran
};
const HpPins& hpPins();
#endif
