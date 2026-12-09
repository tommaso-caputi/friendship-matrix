#include "matrix.h"
#include <MD_Parola.h>
#include <MD_MAX72xx.h>
#include <Preferences.h>

static MD_Parola P(MX_HW_TYPE, MX_PIN_DIN, MX_PIN_CLK, MX_PIN_CS, MX_DEVICES);
static MD_MAX72XX *mx;
static Preferences prefs;
static const int COLS = MX_DEVICES * 8;
static const char HEART = '\x03';  // nel font della libreria il carattere 3 e' un cuore

// ---------- impostazioni (salvate) ----------
static MatrixMode mode = MatrixMode::Clock;
static MatrixMode lastOn = MatrixMode::Clock;  // per riaccendere con il tocco lungo
static char text[MX_TEXT_MAX + 1] = "";  // nessun testo di default
static uint8_t bright = 3;  // 0-15
static uint8_t speed = 3;   // 1 lento - 5 veloce
static uint8_t drawing[32];  // il mio disegno (modalita' Disegno), colonna 0 a sinistra, bit 0 in alto

// ---------- stato del disegno ----------
static char shown[MX_TEXT_MAX + 1];  // (Latin-1: mai piu' lungo dell'UTF-8)  // testo passato a Parola: deve restare in memoria
static bool dirty = true;            // la modalita' normale va ridisegnata
static bool scrolling = false;

enum class Fx : uint8_t { None, Incoming, Sent };
static const uint8_t MESSAGE_REPEATS = 3;  // quante volte scorre un messaggio in arrivo
static Fx fx = Fx::None;
static uint32_t fxStart = 0, lastFrame = 0;
static int lastFrameId = -1;
static char fxMsg[24 + 3 + MX_TEXT_MAX + 1];  // "nome ti pensa <3" oppure "nome: testo"
static bool fxScroll = false;
static uint8_t fxRepeats = 1;  // quante volte deve ancora scorrere fxMsg
static uint32_t fxMaxMs = 20000;
static uint8_t fxDraw[32];          // disegno arrivato da un'altra matrice
static bool fxHasDraw = false;      // dopo il nome mostro fxDraw
static uint32_t fxDrawStart = 0;    // 0 = non ancora mostrato
static const uint32_t DRAW_SHOW_MS = 10000;

static const char *modeName(MatrixMode m) {
  switch (m) {
    case MatrixMode::Text: return "text";
    case MatrixMode::Off: return "off";
    case MatrixMode::Draw: return "draw";
    default: return "clock";
  }
}

bool matrixParseDrawing(const char *hex, uint8_t cols[32]) {
  if (!hex || strlen(hex) != 64) return false;
  for (int i = 0; i < 32; i++) {
    char b[3] = {hex[2 * i], hex[2 * i + 1], 0};
    if (!isxdigit((uint8_t)b[0]) || !isxdigit((uint8_t)b[1])) return false;
    cols[i] = strtoul(b, nullptr, 16);
  }
  return true;
}

static void drawingToHex(const uint8_t cols[32], char out[65]) {
  for (int i = 0; i < 32; i++) snprintf(out + 2 * i, 3, "%02x", cols[i]);
}

static uint16_t scrollDelay() {
  static const uint16_t ms[] = {75, 55, 40, 28, 18};
  return ms[constrain(speed, 1, 5) - 1];
}

static void save() {
  prefs.putUChar("mode", (uint8_t)mode);
  prefs.putUChar("last", (uint8_t)lastOn);
  prefs.putString("text", text);
  prefs.putUChar("bright", bright);
  prefs.putUChar("speed", speed);
  prefs.putBytes("draw", drawing, sizeof(drawing));
}

// Legge un carattere UTF-8 da s[i], avanza i. Ritorna il codice (0xFFFD se non valido).
static uint32_t utf8Next(const char *s, size_t &i) {
  uint8_t c = s[i++];
  if (c < 0x80) return c;
  int extra = (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
  if (extra < 0) return 0xFFFD;
  uint32_t cp = c & (0x3F >> extra);
  for (int k = 0; k < extra; k++) {
    if ((s[i] & 0xC0) != 0x80) return 0xFFFD;
    cp = (cp << 6) | (s[i++] & 0x3F);
  }
  return cp;
}

// Il font della matrice ha ASCII e le lettere accentate (Latin-1, 0xA0-0xFF).
static bool drawable(uint32_t cp) { return (cp >= 0x20 && cp < 0x7f) || (cp >= 0xA0 && cp <= 0xFF); }

// Testo UTF-8 -> byte del font. "<3" diventa un cuore, il resto che non si sa disegnare sparisce.
static void prepare(const char *src, char *dst, size_t n) {
  size_t i = 0, j = 0;
  while (src[i] && j + 1 < n) {
    if (src[i] == '<' && src[i + 1] == '3') {
      dst[j++] = HEART;
      i += 2;
      continue;
    }
    uint32_t cp = utf8Next(src, i);
    if (drawable(cp)) dst[j++] = (char)cp;
  }
  dst[j] = 0;
}

// ---------- disegno diretto (animazioni) ----------
// x = 0 a sinistra, y = 0 in alto. La libreria numera le colonne da destra.
static void px(int x, int y) {
  if (x < 0 || x >= COLS || y < 0 || y > 7) return;
  mx->setPoint(y, COLS - 1 - x, true);
}

static void sprite(const char *const rows[], uint8_t h, int x0, int y0) {
  for (uint8_t y = 0; y < h; y++)
    for (uint8_t x = 0; rows[y][x]; x++)
      if (rows[y][x] == '#') px(x0 + x, y0 + y);
}

static const char *const HEART_BIG[] = {
  ".##.##.",
  "#######",
  "#######",
  "#######",
  ".#####.",
  "..###..",
  "...#...",
};
static const char *const HEART_SMALL[] = {
  ".#.#.",
  "#####",
  "#####",
  ".###.",
  "..#..",
};

static void frameBegin() {
  mx->control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
  mx->clear();
}
static void frameEnd() { mx->control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON); }

static void showCols(const uint8_t cols[32]) {
  frameBegin();
  for (int x = 0; x < COLS && x < 32; x++)
    for (int y = 0; y < 8; y++)
      if (cols[x] >> y & 1) px(x, y);
  frameEnd();
}

static void border() {
  for (int x = 0; x < COLS; x++) px(x, 0), px(x, 7);
  for (int y = 1; y < 7; y++) px(0, y), px(COLS - 1, y);
}

// Battito doppio "tu-tum" una volta al secondo, come sull'OLED.
static bool beatBig(uint32_t ms) {
  uint32_t p = ms % 1000;
  return p < 140 || (p > 240 && p < 360);
}

static void endFx() {
  fx = Fx::None;
  P.setIntensity(bright);
  P.displayClear();
  dirty = true;
}

// Ritorna false quando l'animazione e' finita.
static bool updateIncoming(uint32_t t) {
  const uint32_t FLASH_END = 900, BEAT_END = 3400;
  if (t > fxMaxMs) return false;

  if (t >= BEAT_END) {  // 3) scorre il nome
    if (!fxScroll) {
      fxScroll = true;
      P.setIntensity(bright < 6 ? 6 : bright);
      P.displayClear();
      P.displayText(fxMsg, PA_LEFT, scrollDelay(), 0, PA_SCROLL_LEFT, PA_SCROLL_LEFT);
    }
    if (fxDrawStart) {  // 4) il disegno arrivato, per qualche secondo
      return t - fxDrawStart < DRAW_SHOW_MS;
    }
    if (!P.displayAnimate()) return true;
    if (--fxRepeats == 0) {
      if (!fxHasDraw) return false;
      fxDrawStart = t ? t : 1;
      P.setIntensity(bright < 4 ? 4 : bright);
      showCols(fxDraw);
      return true;
    }
    P.displayReset();  // un altro giro
    return true;
  }

  // 1) cornice che lampeggia (il "lampeggio" della vecchia matrice), 2) cuore che batte
  int id = t < FLASH_END ? (int)(t / 150) : 100 + (int)((t - FLASH_END) / 20);
  if (id == lastFrameId) return true;
  lastFrameId = id;
  frameBegin();
  if (t < FLASH_END) {
    if ((t / 150) % 2 == 0) {
      border();
      sprite(HEART_SMALL, 5, COLS / 2 - 2, 2);
    }
    P.setIntensity(10);
  } else {
    uint32_t b = t - FLASH_END;
    bool big = beatBig(b);
    if (big) sprite(HEART_BIG, 7, COLS / 2 - 3, 0);
    else sprite(HEART_SMALL, 5, COLS / 2 - 2, 1);
    // due cuoricini ai lati che si accendono a turno
    bool left = (b / 500) % 2 == 0;
    sprite(HEART_SMALL, 5, left ? 3 : COLS - 8, 2);
    P.setIntensity(big ? 12 : (bright < 4 ? 4 : bright));
  }
  frameEnd();
  return true;
}

static bool updateSent(uint32_t t) {
  if (t > 700) return false;
  int id = t / 150;
  if (id == lastFrameId) return true;
  lastFrameId = id;
  frameBegin();
  if (id % 2 == 0) sprite(HEART_BIG, 7, COLS / 2 - 3, 0);
  frameEnd();
  return true;
}

// ---------- modalita' normale ----------

static void printStatic(const char *s) {
  P.displayText((char *)s, PA_CENTER, 0, 0, PA_PRINT, PA_NO_EFFECT);
  for (int i = 0; i < 50 && !P.displayAnimate(); i++) {
  }
}

static void updateMode() {
  static char clock[8];
  static int lastSecond = -1;

  if (mode == MatrixMode::Off) {
    if (dirty) P.displayClear();
    dirty = false;
    return;
  }

  if (mode == MatrixMode::Draw) {
    if (dirty) {
      P.displayClear();
      showCols(drawing);
    }
    dirty = false;
    return;
  }

  if (mode == MatrixMode::Clock) {
    int second = -2;
    char buf[8] = "--:--";
    if (timeValid()) {
      time_t now = time(nullptr);
      struct tm tm;
      localtime_r(&now, &tm);
      second = tm.tm_sec;
      // i due punti lampeggiano: nel font ':' e ' ' sono larghi uguali, le cifre non si spostano
      snprintf(buf, sizeof(buf), second % 2 ? "%02d %02d" : "%02d:%02d", tm.tm_hour, tm.tm_min);
    }
    if (dirty || second != lastSecond) {
      lastSecond = second;
      strlcpy(clock, buf, sizeof(clock));
      printStatic(clock);
    }
    dirty = false;
    return;
  }

  // testo: fisso e centrato se ci sta, altrimenti scorre all'infinito
  if (dirty) {
    dirty = false;
    prepare(text, shown, sizeof(shown));
    P.displayClear();
    scrolling = P.getTextColumns(shown) > COLS;
    if (scrolling) P.displayText(shown, PA_LEFT, scrollDelay(), 0, PA_SCROLL_LEFT, PA_SCROLL_LEFT);
    else printStatic(shown);
  }
  if (scrolling && P.displayAnimate()) P.displayReset();
}

// ---------- interfaccia ----------

void matrixBegin() {
  prefs.begin("matrix", false);
  mode = (MatrixMode)constrain(prefs.getUChar("mode", 0), 0, 3);
  lastOn = (MatrixMode)constrain(prefs.getUChar("last", 0), 0, 3);
  if (lastOn == MatrixMode::Off) lastOn = MatrixMode::Clock;
  memset(drawing, 0, sizeof(drawing));
  if (prefs.getBytesLength("draw") == sizeof(drawing)) prefs.getBytes("draw", drawing, sizeof(drawing));
  strlcpy(text, prefs.getString("text", text).c_str(), sizeof(text));
  if (strcmp(text, "Ciao!") == 0) {  // vecchio testo di default dei primi firmware: lo tolgo
    text[0] = 0;
    prefs.putString("text", text);
  }
  bright = constrain(prefs.getUChar("bright", bright), 0, 15);
  speed = constrain(prefs.getUChar("speed", speed), 1, 5);

  P.begin();
  mx = P.getGraphicObject();
  P.setIntensity(bright);
  P.setCharSpacing(1);
  P.displayClear();
  dirty = true;
}

void matrixUpdate() {
  uint32_t now = millis();
  if (fx != Fx::None) {
    if (now - lastFrame < 10) return;
    lastFrame = now;
    bool running = fx == Fx::Incoming ? updateIncoming(now - fxStart) : updateSent(now - fxStart);
    if (!running) endFx();
    return;
  }
  updateMode();
}

void matrixIncoming(const char *name) {
  char n[24];
  prepare(name, n, sizeof(n));
  snprintf(fxMsg, sizeof(fxMsg), "%s ti pensa %c", n, HEART);
  fx = Fx::Incoming;
  fxStart = millis();
  fxScroll = false;
  fxRepeats = 1;
  fxMaxMs = 20000;
  fxHasDraw = false;
  fxDrawStart = 0;
  lastFrameId = -1;
  P.displayClear();
}

void matrixMessage(const char *name, const char *text) {
  char n[24], m[MX_TEXT_MAX + 1];
  prepare(name, n, sizeof(n));
  prepare(text, m, sizeof(m));
  snprintf(fxMsg, sizeof(fxMsg), "%s: %s", n, m);
  fx = Fx::Incoming;  // stessa animazione del segnale, cambia solo quello che scorre
  fxStart = millis();
  fxScroll = false;
  fxRepeats = MESSAGE_REPEATS;
  fxMaxMs = 3400 + 45000UL * MESSAGE_REPEATS;  // limite di sicurezza: 60 caratteri lenti stanno in ~40 s
  fxHasDraw = false;
  fxDrawStart = 0;
  lastFrameId = -1;
  P.displayClear();
}

void matrixDrawing(const char *name, const char *hex) {
  if (!matrixParseDrawing(hex, fxDraw)) return;
  char n[24];
  prepare(name, n, sizeof(n));
  snprintf(fxMsg, sizeof(fxMsg), "%s:", n);
  fx = Fx::Incoming;  // segnale, poi "nome:" una volta, poi il disegno
  fxStart = millis();
  fxScroll = false;
  fxRepeats = 1;
  fxHasDraw = true;
  fxDrawStart = 0;
  fxMaxMs = 3400 + 20000 + DRAW_SHOW_MS;
  lastFrameId = -1;
  P.displayClear();
}

int matrixCleanText(const char *in, char *out, size_t n) {
  size_t i = 0, j = 0;
  while (in[i]) {
    size_t from = i;
    uint32_t cp = utf8Next(in, i);
    if (!drawable(cp)) continue;
    if (j + (i - from) > n - 1) break;
    memcpy(out + j, in + from, i - from);
    j += i - from;
  }
  out[j] = 0;
  return j;
}

void matrixSent() {
  if (fx == Fx::Incoming) return;  // non interrompo un segnale in arrivo
  fx = Fx::Sent;
  fxStart = millis();
  lastFrameId = -1;
  P.displayClear();
}

void matrixToggle() {
  if (mode == MatrixMode::Off) mode = lastOn;
  else {
    lastOn = mode;
    mode = MatrixMode::Off;
  }
  dirty = true;
  save();
}

bool matrixIsOn() { return mode != MatrixMode::Off; }

void matrixConfigure(JsonVariantConst c) {
  const char *m = c["mode"] | "";
  if (!strcmp(m, "clock")) mode = MatrixMode::Clock;
  else if (!strcmp(m, "text")) mode = MatrixMode::Text;
  else if (!strcmp(m, "off")) mode = MatrixMode::Off;
  else if (!strcmp(m, "draw")) mode = MatrixMode::Draw;
  if (mode != MatrixMode::Off) lastOn = mode;

  if (c["text"].is<const char *>()) {
    // tengo il testo in UTF-8 (lo rimando cosi' all'app), solo con caratteri che il font sa disegnare
    matrixCleanText(c["text"], text, sizeof(text));
  }
  if (c["draw"].is<const char *>()) matrixParseDrawing(c["draw"], drawing);
  if (c["bright"].is<int>()) bright = constrain(c["bright"].as<int>(), 0, 15);
  if (c["speed"].is<int>()) speed = constrain(c["speed"].as<int>(), 1, 5);

  if (fx == Fx::None) P.setIntensity(bright);
  dirty = true;
  save();
}

void matrixToJson(JsonObject o) {
  o["mode"] = modeName(mode);
  o["text"] = text;
  o["bright"] = bright;
  o["speed"] = speed;
  char hex[65];
  drawingToHex(drawing, hex);
  o["draw"] = hex;
}
