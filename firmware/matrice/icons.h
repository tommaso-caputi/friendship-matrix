#pragma once
#include <Adafruit_GFX.h>

// Icone della barra in alto del display (solo Adafruit_GFX: si possono provare sul computer).
#define ICON_BT_W 5
#define ICON_WIFI_W 11
#define ICON_H 9

// Bluetooth: il simbolo, con una piccola "x" accanto se l'app non e' collegata.
// Occupa ICON_BT_W pixel, piu' 6 per la x.
void drawBtIcon(Adafruit_GFX &g, int x, int y, bool connected);

// WiFi: level 1..3 = archi accesi secondo il segnale, 0 = non connesso (barrato).
void drawWifiIcon(Adafruit_GFX &g, int x, int y, int level);
