#include "icons.h"

static const uint16_t ON = 1, OFF = 0;

// Disegni in "pixel art": '.' = spento, cifra = acceso se <= livello.
static const char *const BT[ICON_H] = {
    "..X..",
    "..XX.",
    "X.X.X",
    ".XXX.",
    "..X..",
    ".XXX.",
    "X.X.X",
    "..XX.",
    "..X..",
};

static const char *const WIFI[ICON_H] = {
    "..3333333..",
    ".3.......3.",
    "3..22222..3",
    "..2.....2..",
    "....111....",
    "...1...1...",
    "...........",
    ".....0.....",
    "....000....",
};

static void art(Adafruit_GFX &g, int x, int y, const char *const *rows, int w, int level) {
  for (int r = 0; r < ICON_H; r++)
    for (int c = 0; c < w; c++) {
      char ch = rows[r][c];
      if (ch == '.') continue;
      if (ch == 'X' || ch - '0' <= level) g.drawPixel(x + c, y + r, ON);
    }
}

// Barra obliqua con un bordo nero a destra, cosi' si stacca dal disegno.
static void slash(Adafruit_GFX &g, int x0, int y0, int x1, int y1) {
  g.drawLine(x0 + 1, y0, x1 + 1, y1, OFF);
  g.drawLine(x0, y0, x1, y1, ON);
}

void drawBtIcon(Adafruit_GFX &g, int x, int y, bool connected) {
  art(g, x, y, BT, ICON_BT_W, 9);
  if (!connected) {  // piccola x a destra, all'altezza del centro
    g.drawLine(x + 6, y + 2, x + 10, y + 6, ON);
    g.drawLine(x + 6, y + 6, x + 10, y + 2, ON);
  }
}

void drawWifiIcon(Adafruit_GFX &g, int x, int y, int level) {
  bool off = level <= 0;
  art(g, x, y, WIFI, ICON_WIFI_W, off ? 3 : level);
  if (off) slash(g, x, y, x + 9, y + 8);
}
