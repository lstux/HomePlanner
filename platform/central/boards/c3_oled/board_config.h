// ESP32-C3 super mini : écran OLED SH1106 128×64 en I2C, 4 boutons vers la masse, microSD en SPI,
// capteur BMP/BME 180/280/680 en option sur le même bus I2C. Broches par défaut de l'Arduino C3, à ajuster.
#pragma once
#define HP_BOARD_ID "c3-oled"
#define HP_UPDATE_DIR "c3oled"  // dossier du firmware sur le site (flash/c3oled)
#define HP_BOARD_NAME "ESP32-C3 super mini + OLED SH1106"
// Écran et fonctions : lus par le tronc commun.
#define LCD_W 128
#define LCD_H 64
#define HP_HAS_TOUCH 0
#define HP_SCREEN_OLED 1  // écran monochrome : screen_oled.cpp remplace les écrans couleur
#define HP_HAS_KEYS 1     // boutons haut, bas et retour en plus de OK (HP_PIN_BUTTON)
#define HP_HAS_ENV 1      // capteur BMP/BME (0x76 ou 0x77) sur le bus I2C de l'écran : env_bus.cpp
#define SD_MOUNT "/sd"
// OK : rôle du bouton BOOT des autres centrales (infos, appairage, 2 s écran, 5 s efface le Wi-Fi).
// Pas de GPIO 2, 8 et 9 pour les boutons : ils comptent au démarrage (8 et 9 servent à l'I2C, 8 porte aussi la LED).
#define HP_PIN_BUTTON 10
#define HP_PIN_KEY_BACK 3
#define HP_PIN_KEY_UP 0
#define HP_PIN_KEY_DOWN 1
// Brochage : utilisé par board.cpp seulement.
#define PIN_I2C_SDA 8
#define PIN_I2C_SCL 9
#define OLED_ADDR 0x3C  // adresse sur 7 bits (0x78 sur 8 bits)
#define PIN_SPI_SCLK 4
#define PIN_SPI_MISO 5
#define PIN_SPI_MOSI 6
#define PIN_SD_CS 7
