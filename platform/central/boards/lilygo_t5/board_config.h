// LilyGo T5 4,7" e-paper (première version, ESP32-WROVER-E : 16 Mo de flash, 8 Mo de PSRAM), écran ED047TC1 960x540,
// 16 niveaux de gris, bus parallèle sur I2S (pilote epdiy). Brochage : photo de la carte et epdiy (epd_board_lilygo_t5_47).
// L'écran est dessiné à sa pleine résolution : mises en page propres au 960x540 (screen_dash_hd.h), polices de fonts_hd.cpp.
#pragma once
#define HP_BOARD_ID "lilygo-t5"
#define HP_UPDATE_DIR "t5"  // dossier du firmware sur le site (flash/t5)
#define HP_BOARD_NAME "LilyGo T5 4.7 e-paper"
#define LCD_W 960
#define LCD_H 540
#define HP_EPAPER 1       // rafraîchissement lent : lcdPresent() montre ce qui vient d'être dessiné (draw.h)
#define HP_HAS_TOUCH 1    // mise en page à onglets ; le tactile (optionnel sur cette carte) n'est pas encore lu : boutons seulement
#define SD_MOUNT "/sd"    // pas de microSD : la « carte » est une partition FAT de la flash (partition « storage »)
#define HP_CAN_FLIP 1     // boardFlip() : tourne l'image de 180°
#define HP_HAS_BATTERY 1  // boardBatteryPercent() : batterie sur GPIO 36
// Boutons du côté de la carte, entrées seules : reliés à la masse (pas de résistance interne). Onglet précédent / suivant.
// Pas de bouton BOOT utilisable : IO0 est la ligne STR de l'écran (elle bascule à chaque rafraîchissement). Le bouton IO35
// le remplace : appui court = page suivante (ou code d'appairage), appui long = oubli du Wi-Fi, comme BOOT ailleurs.
#define HP_KEY_PREV 39
#define HP_KEY_NEXT 34
#define HP_PIN_BUTTON 35
#define HP_BUTTON_NAME "IO35"
#define HP_BUTTON_PAGES 1  // appui court sur HP_PIN_BUTTON, sur le tableau de bord : page suivante
// Tactile (optionnel, alimenté avec l'écran) : cherché au démarrage sur ce bus I2C, pour le signaler.
#define PIN_TOUCH_SDA 15
#define PIN_TOUCH_SCL 14
