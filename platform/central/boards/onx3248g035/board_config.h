// Open Nextion ONX3248G035 (ITEAD, série Genius) : ESP32-S3R8 (16 Mo de flash, 8 Mo de PSRAM), écran ST7796 3,5" 320x480 en SPI,
// tactile capacitif CST826 sur I2C, microSD en SD/MMC un bit, bouton BOOT. Brochage : dépôt OpenNextion/OpenNextion-SKU-ONX3248G035.
// L'écran est utilisé en paysage, sur toute sa surface (480x320) : la mise en page est celle du 320x240, mise à l'échelle.
#pragma once
#define HP_BOARD_ID "onx3248g035"
#define HP_UPDATE_DIR "onx3248"  // dossier du firmware sur le site (flash/onx3248)
#define HP_BOARD_NAME "Open Nextion ONX3248G035"
// Vue logique lue par le tronc commun : tout l'écran physique.
#define LCD_W 480
#define LCD_H 320
#define HP_HAS_TOUCH 1
#define HP_PIN_BUTTON 0
#define SD_MOUNT "/sd"
// Écran physique (paysage) ; la vue le recouvre entièrement (décalage nul).
#define PANEL_W 480
#define PANEL_H 320
#define VIEW_X ((PANEL_W - LCD_W) / 2)
#define VIEW_Y ((PANEL_H - LCD_H) / 2)
// Brochage : utilisé par board.cpp seulement.
#define PIN_I2C_SDA 8
#define PIN_I2C_SCL 7
#define PIN_LCD_SCLK 5
#define PIN_LCD_MOSI 1
#define PIN_LCD_DC 3
#define PIN_LCD_CS 2
#define PIN_LCD_BL 6
#define LCD_SPI_HZ (40 * 1000 * 1000)  // 80 MHz dans les exemples ; 40 laisse de la marge pour les fils
// Ordre des couleurs BGR (0x08) ; MV (0x20) met l'écran en paysage. 0xE8 pour tourner de 180°.
#define LCD_MADCTL 0x28
#define HP_CAN_FLIP 1  // boardFlip() : le réglage « Écran retourné » de l'application inverse MX et MY (0xC0)
#define HP_HAS_ENV 1   // capteur BMP/BME sur le même bus I2C (SDA 8, SCL 7), en 0x76 ou 0x77
// Expandeur PCF8574 : reset de l'écran sur P6, chip select de la SD (à laisser haut) sur P7.
#define PCF8574_ADDR 0x38
#define PCF8574_LCD_RST 6
#define PCF8574_SD_CS 7
// Tactile CST826 : coordonnées de l'écran portrait de référence (MADCTL 0x48, comme dans les exemples du fabricant).
#define CST826_ADDR 0x15
#define PIN_SD_CLK 11
#define PIN_SD_CMD 10
#define PIN_SD_D0 9
