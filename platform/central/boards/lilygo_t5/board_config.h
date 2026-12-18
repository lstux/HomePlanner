// LilyGo T5 4,7" e-paper (première version, ESP32-WROVER-E : 16 Mo de flash, 8 Mo de PSRAM), écran ED047TC1 960x540,
// 16 niveaux de gris, bus parallèle sur I2S (pilote epdiy). Brochage : photo de la carte et epdiy (epd_board_lilygo_t5_47).
// L'écran est dessiné comme un 480x270 puis doublé en 960x540 : le tronc commun voit un écran large de 480 pixels.
#pragma once
#define HP_BOARD_ID "lilygo-t5"
#define HP_UPDATE_DIR "t5"  // dossier du firmware sur le site (flash/t5)
#define HP_BOARD_NAME "LilyGo T5 4.7 e-paper"
#define LCD_W 480
#define LCD_H 270
#define PANEL_W 960
#define PANEL_H 540
#define HP_EPAPER 1       // rafraîchissement lent : lcdPresent() montre ce qui vient d'être dessiné (draw.h)
#define HP_HAS_TOUCH 1    // mise en page à onglets ; le tactile (optionnel sur cette carte) n'est pas encore lu : boutons seulement
#define HP_PIN_BUTTON 0   // BOOT
#define SD_MOUNT "/sd"    // pas de microSD : la « carte » est une partition FAT de la flash (partition « storage »)
#define HP_CAN_FLIP 1     // boardFlip() : tourne l'image de 180°
// Boutons du côté de la carte, entrées seules : reliés à la masse (pas de résistance interne). Onglet précédent / suivant, page suivante.
#define HP_KEY_PREV 39
#define HP_KEY_NEXT 34
#define HP_KEY_PAGE 35
// Tactile (optionnel, alimenté avec l'écran) : cherché au démarrage sur ce bus I2C, pour le signaler.
#define PIN_TOUCH_SDA 15
#define PIN_TOUCH_SCL 14
