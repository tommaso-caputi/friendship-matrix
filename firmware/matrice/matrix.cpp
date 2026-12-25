#include "matrix.h"
#include <MD_Parola.h>
#include <MD_MAX72xx.h>
#include <Preferences.h>
#include "weather.h"
#include "timer.h"
#include "night.h"
#include "dino.h"
#include "tower.h"
#include "flappy.h"
#include "reflex.h"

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
static bool alt = true;      // Meteo: alterna meteo e orologio
static const uint32_t ALT_MS = 8000;  // ogni quanto cambia (meteo <-> orologio)

// ---------- stato del disegno ----------
static char shown[MX_TEXT_MAX + 1];  // (Latin-1: mai piu' lungo dell'UTF-8)  // testo passato a Parola: deve restare in memoria
static bool dirty = true;            // la modalita' normale va ridisegnata
static bool scrolling = false;

enum class Fx : uint8_t { None, Incoming, Sent };
static Fx fx = Fx::None;
static uint32_t fxStart = 0, lastFrame = 0;
static int lastFrameId = -1;
static char fxMsg[24 + 3 + MX_TEXT_MAX + 1];  // "nome ti pensa <3" oppure "nome: testo"
static bool fxScroll = false;
static bool fxTogether = false;  // toccati insieme: due mani si battono il cinque
static uint8_t fxRepeats = 1;  // quante volte deve ancora scorrere fxMsg
static uint32_t fxMaxMs = 20000;
static uint8_t fxDraw[32];          // disegno arrivato da un'altra matrice
static bool fxHasDraw = false;      // dopo il nome mostro fxDraw
static uint32_t fxDrawStart = 0;    // 0 = non ancora mostrato
static const uint32_t DRAW_SHOW_MS = 10000;

// Luminosita' 0-15; di notte sempre al minimo, anche per segnali e avvisi.
static void setLevel(uint8_t v) { P.setIntensity(nightActive() ? 0 : v); }

static const char *modeName(MatrixMode m) {
  switch (m) {
    case MatrixMode::Text: return "text";
    case MatrixMode::Off: return "off";
    case MatrixMode::Draw: return "draw";
    case MatrixMode::Weather: return "weather";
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
  prefs.putBool("alt", alt);
  prefs.putUInt("night", nightPack());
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

// ---------- disegno diretto ----------
// Tutto quello che si vede passa da px(): animazioni, orologio, testo, meteo, disegni.
// x = 0 a sinistra, y = 0 in alto (come la vede chi guarda). La libreria numera le colonne da destra.
// Con MX_FLIP la matrice e' montata capovolta: ruoto di 180 gradi qui e basta.
// (Per questo il testo non usa le animazioni di MD_Parola: il suo ribaltamento sinistra-destra
// non funziona con lo scorrimento.)
static void px(int x, int y) {
  if (x < 0 || x >= COLS || y < 0 || y > 7) return;
#if MX_FLIP
  x = COLS - 1 - x;
  y = 7 - y;
#endif
  mx->setPoint(y, COLS - 1 - x, true);
}

static int drawText(int x, const char *s, bool draw);

// Testo che scorre da destra a sinistra: entra dal bordo destro ed esce tutto a sinistra.
static const char *scrollMsg = "";
static int scrollX = 0, scrollW = 0;
static uint32_t scrollLast = 0;
static void scrollStart(const char *s) {
  scrollMsg = s;
  scrollW = drawText(0, s, false);
  scrollX = COLS;
  scrollLast = millis() - 1000;  // il primo passo subito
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

// Batti cinque: mano sinistra (la destra e' allo specchio).
static const char *const HAND[] = {
  "..#.#.#",
  "..#.#.#",
  "#.#.#.#",
  ".######",
  "..#####",
  "..####.",
  "...###.",
};
static const int8_t SPARKS[][2] = {{15, 0}, {16, 2}, {15, 4}, {16, 6}, {6, 0}, {25, 0}, {4, 3}, {27, 3}, {6, 7}, {25, 7}};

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

// Un passo dello scorrimento; ritorna true quando il testo e' uscito tutto (come displayAnimate di Parola).
static bool scrollStep() {
  uint32_t now = millis();
  if (now - scrollLast < scrollDelay()) return false;
  scrollLast = now;
  frameBegin();
  drawText(scrollX, scrollMsg, true);
  frameEnd();
  return --scrollX < -scrollW;
}

// Testo fermo e centrato.
static void printStatic(const char *s) {
  frameBegin();
  drawText((COLS - drawText(0, s, false)) / 2, s, true);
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
  setLevel(bright);
  P.displayClear();
  dirty = true;
}

// Le due mani a gap colonne dal punto in cui si toccano.
static void drawFive(int gap, bool sparks) {
  for (int y = 0; y < 7; y++)
    for (int x = 0; x < 7; x++)
      if (HAND[y][x] == '#') px(8 - gap + x, y), px(COLS - 1 - (8 - gap + x), y);
  if (sparks)
    for (auto &s : SPARKS) px(s[0], s[1]);
}

// Ritorna false quando l'animazione e' finita.
static bool updateIncoming(uint32_t t) {
  const uint32_t FLASH_END = 900, BEAT_END = 3400;
  if (t > fxMaxMs) return false;

  if (t >= BEAT_END) {  // 3) scorre il nome
    if (!fxScroll) {
      fxScroll = true;
      setLevel(bright < 6 ? 6 : bright);
      P.displayClear();
      scrollStart(fxMsg);
    }
    if (fxDrawStart) {  // 4) il disegno arrivato, per qualche secondo
      return t - fxDrawStart < DRAW_SHOW_MS;
    }
    if (!scrollStep()) return true;
    if (--fxRepeats == 0) {
      if (!fxHasDraw) return false;
      fxDrawStart = t ? t : 1;
      setLevel(bright < 4 ? 4 : bright);
      showCols(fxDraw);
      return true;
    }
    scrollStart(fxMsg);  // un altro giro
    return true;
  }

  // 1) cornice che lampeggia (il "lampeggio" della vecchia matrice), 2) cuore che batte
  int id = t < FLASH_END ? (int)(t / (fxTogether ? 20 : 150)) : 100 + (int)((t - FLASH_END) / 20);
  if (id == lastFrameId) return true;
  lastFrameId = id;
  frameBegin();
  if (fxTogether) {  // le mani arrivano dai bordi accelerando, poi si battono il cinque tre volte
    if (t < FLASH_END) {
      drawFive(15 - (int)(15 * t * t / (FLASH_END * FLASH_END)), false);
      setLevel(bright < 4 ? 4 : bright);
    } else {
      uint32_t b = (t - FLASH_END) % 834;
      bool hit = b < 260;
      drawFive(hit ? 0 : b < 340 || b > 754 ? 1 : 3, hit && b / 65 % 2 == 0);
      setLevel(hit ? 10 : (bright < 4 ? 4 : bright));
    }
  } else if (t < FLASH_END) {
    if ((t / 150) % 2 == 0) {
      border();
      sprite(HEART_SMALL, 5, COLS / 2 - 2, 2);
    }
    setLevel(10);
  } else {
    uint32_t b = t - FLASH_END;
    bool big = beatBig(b);
    if (big) sprite(HEART_BIG, 7, COLS / 2 - 3, 0);
    else sprite(HEART_SMALL, 5, COLS / 2 - 2, 1);
    // due cuoricini ai lati che si accendono a turno
    bool left = (b / 500) % 2 == 0;
    sprite(HEART_SMALL, 5, left ? 3 : COLS - 8, 2);
    setLevel(big ? 12 : (bright < 4 ? 4 : bright));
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

static void updateClock(bool force) {
  static char clock[8];
  static int lastSecond = -1;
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
  if (force || second != lastSecond) {
    lastSecond = second;
    strlcpy(clock, buf, sizeof(clock));
    printStatic(clock);
  }
}

// ---------- meteo: icona 8x8 a sinistra, temperatura a destra ----------
// Le stesse icone sono nell'app (app/src/weatherIcons.ts): se ne cambi una, cambiala anche li'.
// Quelle con due fotogrammi si muovono (pioggia che cade, fulmine che lampeggia).

static const char *const WX_SUN[] = {
  "...#....", ".#...#..", "..###...", "#.###.#.", "..###...", ".#...#..", "...#....", "........",
};
static const char *const WX_MOON[] = {
  "..###...", ".##.....", "##......", "##......", "##......", ".##...#.", "..####..", "........",
};
static const char *const WX_PARTLY[] = {
  ".....#..", "...#...#", "....###.", "..##.##.", ".#####..", "#######.", ".#####..", "........",
};
static const char *const WX_PARTLY_NIGHT[] = {
  ".....##.", "......#.", "...##..#", "..####..", ".######.", "########", ".######.", "........",
};
static const char *const WX_CLOUD[] = {
  "........", "...##...", "..####..", ".######.", "########", "########", ".######.", "........",
};
static const char *const WX_FOG[] = {
  "........", "######..", "........", ".######.", "........", "..######", "........", "######..",
};
static const char *const WX_RAIN_A[] = {
  "...##...", ".######.", "########", ".######.", "........", ".#..#..#", "........", "#..#..#.",
};
static const char *const WX_RAIN_B[] = {
  "...##...", ".######.", "########", ".######.", "........", "#..#..#.", "........", ".#..#..#",
};
static const char *const WX_SNOW_A[] = {
  "#..#..#.", ".#.#.#..", "..###...", "#######.", "..###...", ".#.#.#..", "#..#..#.", "........",
};
static const char *const WX_SNOW_B[] = {
  "...#....", ".#.#.#..", "..###...", ".#####..", "..###...", ".#.#.#..", "...#....", "........",
};
static const char *const WX_STORM_A[] = {
  "...##...", ".######.", "########", ".######.", "....#...", "...##...", "....#...", "...#....",
};
static const char *const WX_STORM_B[] = {
  "...##...", ".######.", "########", ".######.", "........", "........", "........", "........",
};

// Codici WMO di Open-Meteo -> icona (due fotogrammi, uguali se l'icona e' ferma).
static void weatherIcon(int code, bool day, const char *const *&a, const char *const *&b) {
  if (code <= 1) a = b = day ? WX_SUN : WX_MOON;
  else if (code == 2) a = b = day ? WX_PARTLY : WX_PARTLY_NIGHT;
  else if (code == 3) a = b = WX_CLOUD;
  else if (code == 45 || code == 48) a = b = WX_FOG;
  else if ((code >= 71 && code <= 77) || code == 85 || code == 86) a = WX_SNOW_A, b = WX_SNOW_B;
  else if (code >= 95) a = WX_STORM_A, b = WX_STORM_B;
  else if (code >= 51) a = WX_RAIN_A, b = WX_RAIN_B;
  else a = b = WX_CLOUD;
}

// Testo con il font della matrice a partire dalla colonna x; ritorna la larghezza (o la misura soltanto).
static int drawText(int x, const char *s, bool draw) {
  uint8_t buf[8];
  int w = 0;
  for (size_t i = 0; s[i]; i++) {
    if (i) w++;  // una colonna vuota tra le lettere
    uint8_t n = mx->getChar((uint8_t)s[i], sizeof(buf), buf);
    if (draw)
      for (uint8_t c = 0; c < n; c++)
        for (int y = 0; y < 8; y++)
          if (buf[c] >> y & 1) px(x + w + c, y);
    w += n;
  }
  return w;
}

static const int WX_GAP = 4;  // colonne vuote tra icona e temperatura (uguale in app/src/weather.ts)

static void showWeather() {
  Weather w = weatherNow();
  const char *const *a, *const *b;
  weatherIcon(w.valid ? w.code : 3, w.valid ? w.day : true, a, b);
  bool second = (millis() / 500) % 2;
  char t[8];
  if (w.valid) snprintf(t, sizeof(t), "%d\xB0", w.temp);  // 0xB0 = simbolo dei gradi nel font
  else strlcpy(t, "--\xB0", sizeof(t));
  // icona e numero come un blocco unico centrato, con WX_GAP colonne vuote in mezzo;
  // conta la larghezza vera dell'icona (le colonne accese in almeno uno dei due fotogrammi)
  int left = 8, right = -1;
  for (const char *const *f : {a, b})
    for (int y = 0; y < 8; y++)
      for (int x = 0; x < 8; x++)
        if (f[y][x] == '#') left = min(left, x), right = max(right, x);
  int iconW = right - left + 1;
  int width = drawText(0, t, false);
  int x0 = (COLS - (iconW + WX_GAP + width)) / 2;
  frameBegin();
  sprite(second ? b : a, 8, x0 - left, 0);
  drawText(x0 + iconW + WX_GAP, t, true);
  frameEnd();
}

static void updateMode() {

  if (mode == MatrixMode::Off || nightBlank()) {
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
    updateClock(dirty);
    dirty = false;
    return;
  }

  if (mode == MatrixMode::Weather) {
    static bool wasClock = false;
    static uint32_t lastTick = 0;
    bool clockTurn = alt && (millis() / ALT_MS) % 2 == 1;
    if (clockTurn) {
      updateClock(dirty || !wasClock);
    } else if (dirty || wasClock || millis() - lastTick >= 250) {
      lastTick = millis();
      showWeather();  // disegna tutto da capo senza sfarfallio (frameBegin/frameEnd)
    }
    wasClock = clockTurn;
    dirty = false;
    return;
  }

  // testo: fisso e centrato se ci sta, altrimenti scorre all'infinito
  if (dirty) {
    dirty = false;
    prepare(text, shown, sizeof(shown));
    P.displayClear();
    scrolling = drawText(0, shown, false) > COLS;
    if (scrolling) scrollStart(shown);
    else printStatic(shown);
  }
  if (scrolling && scrollStep()) scrollStart(shown);
}

// ---------- timer: icona 5x5 e tempo in alto, sotto una barra che si svuota ----------
// Cifre 4x5 e icone uguali in app/src/timer.ts: se ne cambi una, cambiala anche li'.

static const char *const TIMER_DIGITS[10][5] = {
  {".##.", "#..#", "#..#", "#..#", ".##."}, {"..#.", ".##.", "..#.", "..#.", ".###"},
  {"###.", "...#", ".##.", "#...", "####"}, {"###.", "...#", ".##.", "...#", "###."},
  {"#..#", "#..#", "####", "...#", "...#"}, {"####", "#...", "###.", "...#", "###."},
  {".##.", "#...", "###.", "#..#", ".##."}, {"####", "...#", "..#.", ".#..", ".#.."},
  {".##.", "#..#", ".##.", "#..#", ".##."}, {".##.", "#..#", ".###", "...#", ".##."},
};
static const char *const TIMER_GLASS[] = {"#####", ".###.", "..#..", ".###.", "#####"};   // timer: clessidra
static const char *const TIMER_TOMATO[] = {"..#..", ".###.", "#####", "#####", ".###."};  // pomodoro: lavoro
static const char *const TIMER_CUP[] = {"####.", "#####", "#####", "####.", ".##.."};     // pomodoro: pausa

static void updateTimer(bool force) {
  static uint32_t lastKey = 0;
  uint32_t left = timerLeftMs(), total = timerTotalMs();
  uint32_t secs = (left + 999) / 1000;
  int bar = total ? ((uint64_t)left * COLS + total - 1) / total : 0;
  bool hide = timerState() == TimerState::Pause && (millis() / 500) % 2;  // in pausa il tempo lampeggia
  uint32_t key = secs << 8 | bar << 1 | hide;
  if (!force && key == lastKey) return;
  lastKey = key;

  char t[12];
  snprintf(t, sizeof(t), "%02u:%02u", (unsigned)(secs / 60), (unsigned)(secs % 60));
  int w = -1;
  for (const char *c = t; *c; c++) w += *c == ':' ? 2 : 5;
  bool icon = w + 5 + 2 <= COLS;  // da 100 minuti in su l'icona non ci sta
  int x = (COLS - w - (icon ? 7 : 0)) / 2;

  frameBegin();
  if (icon) {
    sprite(!timerIsPomodoro() ? TIMER_GLASS : timerIsRest() ? TIMER_CUP : TIMER_TOMATO, 5, x, 0);
    x += 7;
  }
  for (const char *c = t; *c && !hide; c++) {
    if (*c == ':') {
      px(x, 1), px(x, 3);
      x += 2;
    } else {
      sprite(TIMER_DIGITS[*c - '0'], 5, x, 0);
      x += 5;
    }
  }
  for (int i = 0; i < bar; i++) px(i, 6), px(i, 7);
  frameEnd();
}

// Tempo scaduto o cambio di fase: il testo si alterna con la cornice.
static void updateTimerAlert(bool force) {
  static int last = -1;
  int id = (millis() / 400) % 2;
  if (!force && id == last) return;
  last = id;
  if (id) {
    printStatic(timerAlert());
    return;
  }
  frameBegin();
  border();
  frameEnd();
}

// ---------- giochi ----------
// Le schermate di partenza sono anche nell'app (app/src/games.ts).
static const char *const DINO_A[] = {"..##", "#.##", "###.", ".#.#"};
static const char *const DINO_B[] = {"..##", "#.##", "###.", ".##."};

static void drawDino() {
  int h = dinoHeight();
  uint32_t dist = dinoDistance();
  bool legs = h == 0 && dist / 3 % 2;
  sprite(legs ? DINO_B : DINO_A, 4, DINO_X, DINO_GROUND - 4 - h);
  for (int x = 0; x < COLS; x++)
    if ((x + dist) % 8) px(x, DINO_GROUND);  // un buco ogni 8 colonne: si vede che il terreno scorre
  for (int i = 0; i < DINO_OBSTACLES; i++) {
    const DinoObstacle &o = dinoObstacles()[i];
    for (int x = 0; x < o.w; x++)
      for (int y = 1; y <= o.h; y++) px(lroundf(o.x) + x, DINO_GROUND - y);
  }
}

static void drawTower() {
  int n = min(towerCount(), TOWER_ROWS);
  int top = max(8 - towerCount(), 2);  // cresce dal basso; da 6 blocchi in su scorre
  for (int i = 0; i < n; i++)
    for (int x = 0; x < towerRow(i).w; x++) px(towerRow(i).x + x, top + i);
  TowerRow m = towerMoving();
  for (int x = 0; x < m.w; x++) px(m.x + x, top - 1);
}

static void drawFlappy() {
  for (int i = 0; i < FLAPPY_PIPES; i++) {
    const FlappyPipe &p = flappyPipes()[i];
    if (!p.gap) continue;
    for (int x = 0; x < FLAPPY_PIPE_W; x++)
      for (int y = 0; y < 8; y++)
        if (y < p.top || y >= p.top + p.gap) px(lroundf(p.x) + x, y);
  }
  for (int x = 0; x < FLAPPY_W; x++) px(FLAPPY_X + x, flappyRow());
}

static const char *const READY_TOWER[] = {"..........", "...####...", "..........", "...####...", "..######..", ".########.", "##########", "##########"};
static const char *const READY_BIRD[] = {"..........##", "..........##", ".###........", "##.##.......", "#######.....", ".####.......", "..........##", "..........##"};

static const char *const READY_BOLT[] = {"...##.", "..##..", ".##...", "#####.", "..##..", ".##...", "##....", "#....."};
static const char *const REFLEX_WON[] = {"..#..", ".###.", "#####", "..#..", "..#.."};
static const char *const REFLEX_LOST[] = {"..#..", "..#..", "#####", ".###.", "..#.."};
static const char *const REFLEX_BAD[] = {"#...#", ".#.#.", "..#..", ".#.#.", "#...#"};

static void drawReflex() {
  int mid = COLS / 2;
  switch (reflexPhase()) {
    case ReflexPhase::Sync:
      for (int i = 0; i <= (int)(millis() / 300 % 3); i++) px(mid - 4 + i * 3, 3), px(mid - 3 + i * 3, 3);
      return;
    case ReflexPhase::Wait:  // un puntino da fissare
      px(mid - 1, 3), px(mid, 3), px(mid - 1, 4), px(mid, 4);
      break;
    case ReflexPhase::Lit:  // non tutta accesa: con il 3V3 della scheda 256 LED insieme sono troppi
      for (int x = mid - 6; x < mid + 6; x++)
        for (int y = 0; y < 8; y++) px(x, y);
      return;
    case ReflexPhase::Result: {
      char n[6];
      uint16_t ms = reflexMs();
      int len = ms ? snprintf(n, sizeof(n), "%u", ms) : 0;
      int o = reflexOutcome(), x = (COLS - 5 * len - 5) / 2;
      if (!ms) sprite(REFLEX_BAD, 5, x, 0);
      else if (o) sprite(o > 0 ? REFLEX_WON : REFLEX_LOST, 5, x, 0);
      for (int i = 0; i < len; i++) sprite(TIMER_DIGITS[n[i] - '0'], 5, x + 6 + 5 * i, 0);
      break;
    }
  }
  if (!reflexDuel()) return;  // in basso i round vinti: i miei da sinistra, i suoi da destra
  for (int i = 0; i < reflexWins(true); i++) px(i * 3, 7), px(i * 3 + 1, 7);
  for (int i = 0; i < reflexWins(false); i++) px(COLS - 1 - i * 3, 7), px(COLS - 2 - i * 3, 7);
}

static void drawGame() {
  switch (gameId()) {
    case GameId::Reflex: drawReflex(); break;
    case GameId::Tower: drawTower(); break;
    case GameId::Flappy: drawFlappy(); break;
    default: drawDino();
  }
}

static void drawReady() {
  switch (gameId()) {
    case GameId::Reflex: sprite(READY_BOLT, 8, 4, 0); break;
    case GameId::Tower: sprite(READY_TOWER, 8, 2, 0); break;
    case GameId::Flappy: sprite(READY_BIRD, 8, 2, 0); break;
    default: drawDino();
  }
}

static void updateGame(bool force) {
  static char msg[48];
  static bool scroll = false;
  static uint8_t lastPhase = 255;
  static uint32_t lastDraw = 0;
  enum : uint8_t { READY, RUN, CRASH, SCORE, INVITED };
  bool reflex = gameId() == GameId::Reflex;
  uint32_t t = gameStateMs();
  uint8_t phase = gameState() == GameState::Ready ? READY : gameState() == GameState::Run ? RUN : t < 900 && !reflex ? CRASH : SCORE;
  if (phase == READY && reflex && *reflexInvitedBy()) phase = INVITED;
  if (phase != lastPhase) force = true;
  lastPhase = phase;

  if (phase == INVITED || (phase == SCORE && reflex)) {  // "Marco ti sfida!", oppure com'e' finita
    if (force) {
      char s[32];
      if (phase == INVITED) {
        prepare(reflexInvitedBy(), s, sizeof(s));
        snprintf(msg, sizeof(msg), "%s ti sfida! Tocca!", s);
      } else {
        reflexSummary(s, sizeof(s));
        if (gameNewRecord()) snprintf(msg, sizeof(msg), reflexDuel() ? "%s Record! %u ms %c" : "Record! %.0s%u ms %c", s, gameShown(gameId(), gameScore()), HEART);
        else strlcpy(msg, s, sizeof(msg));
      }
      P.displayClear();
      scroll = drawText(0, msg, false) > COLS;
      if (scroll) scrollStart(msg);
      else printStatic(msg);
    }
    if (scroll && scrollStep()) scrollStart(msg);
    return;
  }

  if (phase == SCORE) {  // il punteggio; se e' record scorre
    if (force) {
      if (gameNewRecord()) {
        snprintf(msg, sizeof(msg), "Record! %u %c", gameScore(), HEART);
        scrollStart(msg);
      } else {
        snprintf(msg, sizeof(msg), "%u", gameScore());
        printStatic(msg);
      }
    }
    if (gameNewRecord() && scrollStep()) scrollStart(msg);
    return;
  }
  if (!force && millis() - lastDraw < 20) return;
  lastDraw = millis();
  frameBegin();
  if (phase == READY) drawReady();
  else if (phase == RUN || (t / 150) % 2 == 0) drawGame();
  if (phase == READY) {  // a destra il record da battere
    char n[6];
    int len = snprintf(n, sizeof(n), "%u", gameShown(gameId(), groupBest(gameId())));
    if (n[0] != '0')
      for (int i = 0; i < len; i++) sprite(TIMER_DIGITS[n[i] - '0'], 5, COLS - 5 * (len - i), 0);
  }
  frameEnd();
  if (phase == RUN && reflex) reflexLit();  // da adesso la luce si vede: parte il cronometro
}

// Un giro del gioco; salva i miei record quando cambiano (mai durante la corsa: scrivere in flash rallenta).
static void tickGame() {
  static uint16_t saved[GAME_COUNT];
  static bool loaded = false;
  if (!loaded) {
    loaded = true;
    for (uint8_t i = 0; i < GAME_COUNT; i++) {
      saved[i] = prefs.getUShort(gameRules((GameId)i).key, 0);
      gameSetBest((GameId)i, saved[i]);
    }
  }
  reflexLoop();
  bool wasRunning = gameState() == GameState::Run;
  gameTick(wasRunning ? groupBest(gameId()) : 0);
  if (gameState() == GameState::Run) return;
  if (wasRunning)
    Serial.printf("%s: %u punti, pausa piu' lunga %u ms\n", gameRules(gameId()).title, gameScore(), (unsigned)gameMaxGap());
  for (uint8_t i = 0; i < GAME_COUNT; i++) {
    uint16_t b = gameBest((GameId)i);
    if (b == saved[i]) continue;
    saved[i] = b;
    prefs.putUShort(gameRules((GameId)i).key, b);
  }
}

// ---------- interfaccia ----------

void matrixBegin() {
  prefs.begin("matrix", false);
  mode = (MatrixMode)constrain(prefs.getUChar("mode", 0), 0, 4);
  lastOn = (MatrixMode)constrain(prefs.getUChar("last", 0), 0, 4);
  alt = prefs.getBool("alt", true);
  nightUnpack(prefs.getUInt("night", nightPack()));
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
  setLevel(bright);
  P.setCharSpacing(1);
  P.displayClear();
  dirty = true;
}

// Controlla l'ora una volta al secondo; quando la notte comincia o finisce ridisegna con la luce giusta.
static void updateNight() {
  static uint32_t last = 0;
  static uint8_t was = 0;
  if (millis() - last >= 1000 || !last) {
    last = millis() | 1;
    int m = -1;
    if (timeValid()) {
      time_t now = time(nullptr);
      struct tm tm;
      localtime_r(&now, &tm);
      m = tm.tm_hour * 60 + tm.tm_min;
    }
    nightTick(m);
  }
  uint8_t is = nightActive() | nightBlank() << 1;
  if (is == was || fx != Fx::None) return;  // durante un'animazione aspetto che finisca
  was = is;
  setLevel(bright);
  dirty = true;
}

void matrixUpdate() {
  uint32_t now = millis();
  timerTick();  // anche durante le animazioni: il tempo va avanti
  updateNight();
  tickGame();
  if (gameBusy()) {  // si sta giocando: segnali, messaggi e avvisi del timer partono appena finito
    fxStart = now;
    timerHoldAlert();
  } else if (fx != Fx::None) {
    if (now - lastFrame < 10) return;
    lastFrame = now;
    bool running = fx == Fx::Incoming ? updateIncoming(now - fxStart) : updateSent(now - fxStart);
    if (!running) endFx();
    return;
  }

  // dall'alto in basso: gioco in corso, avviso del timer, gioco fermo, timer, modalita' scelta
  enum : uint8_t { MODE, TIMER, ALERT, GAME };
  static uint8_t layer = MODE;
  uint8_t want = gameBusy() ? GAME : timerAlert() ? ALERT : gameActive() ? GAME : timerShown() ? TIMER : MODE;
  if (want != layer) {
    layer = want;
    setLevel(layer == ALERT && bright < 8 ? 8 : bright);
    dirty = true;
  }
  if (layer == MODE) {
    updateMode();
    return;
  }
  if (layer == GAME) updateGame(dirty);
  else if (layer == ALERT) updateTimerAlert(dirty);
  else updateTimer(dirty);
  dirty = false;
}

void matrixIncoming(const char *name, bool together) {
  char n[24];
  prepare(name, n, sizeof(n));
  if (together) snprintf(fxMsg, sizeof(fxMsg), "Cinque, %s!", n);
  else snprintf(fxMsg, sizeof(fxMsg), "%s ti pensa %c", n, HEART);
  fxTogether = together;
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

void matrixMessage(const char *name, const char *text, uint8_t repeats) {
  char n[24], m[MX_TEXT_MAX + 1];
  prepare(name, n, sizeof(n));
  prepare(text, m, sizeof(m));
  snprintf(fxMsg, sizeof(fxMsg), "%s: %s", n, m);
  fxTogether = false;
  fx = Fx::Incoming;  // stessa animazione del segnale, cambia solo quello che scorre
  fxStart = millis();
  fxScroll = false;
  fxRepeats = repeats;
  fxMaxMs = 3400 + 45000UL * repeats;  // limite di sicurezza: 60 caratteri lenti stanno in ~40 s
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
  fxTogether = false;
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
  // notte con i LED spenti: il tocco lungo li riaccende (o rispegne) solo per stanotte
  if (nightCanBlank() && mode != MatrixMode::Off) {
    bool show = !matrixIsOn();
    nightReveal(show);
    timerShow(show);
    dirty = true;
    return;
  }
  if (!matrixIsOn()) {
    mode = lastOn;
    timerShow(true);  // se c'e' un timer in corso torna lui
  } else {
    if (mode != MatrixMode::Off) lastOn = mode;
    mode = MatrixMode::Off;
    timerShow(false);  // continua di nascosto
  }
  dirty = true;
  save();
}

bool matrixIsOn() { return timerShown() || (mode != MatrixMode::Off && !nightBlank()); }

void matrixConfigure(JsonVariantConst c) {
  const char *m = c["mode"] | "";
  if (*m) {  // ha scelto una modalita': vuole vedere quella, anche di notte
    timerShow(false);
    nightReveal(true);
    gameStop();
  }
  if (!strcmp(m, "clock")) mode = MatrixMode::Clock;
  else if (!strcmp(m, "text")) mode = MatrixMode::Text;
  else if (!strcmp(m, "off")) mode = MatrixMode::Off;
  else if (!strcmp(m, "draw")) mode = MatrixMode::Draw;
  else if (!strcmp(m, "weather")) mode = MatrixMode::Weather;
  if (mode != MatrixMode::Off) lastOn = mode;

  if (c["text"].is<const char *>()) {
    // tengo il testo in UTF-8 (lo rimando cosi' all'app), solo con caratteri che il font sa disegnare
    matrixCleanText(c["text"], text, sizeof(text));
  }
  if (c["draw"].is<const char *>()) matrixParseDrawing(c["draw"], drawing);
  if (c["bright"].is<int>()) bright = constrain(c["bright"].as<int>(), 0, 15);
  if (c["speed"].is<int>()) speed = constrain(c["speed"].as<int>(), 1, 5);
  if (c["alt"].is<bool>()) alt = c["alt"];
  if (c["wx"].is<JsonObjectConst>()) weatherConfigure(c["wx"]);
  if (c["night"].is<JsonObjectConst>()) nightConfigure(c["night"]);

  if (fx == Fx::None) setLevel(bright);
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
  o["alt"] = alt;
  weatherToJson(o["wx"].to<JsonObject>());
  timerToJson(o["timer"].to<JsonObject>());
  nightToJson(o["night"].to<JsonObject>());
  JsonObject g = o["games"].to<JsonObject>();
  static const char *const STATES[] = {"idle", "ready", "run", "over"};
  g["id"] = gameRules(gameId()).key;
  g["state"] = STATES[(uint8_t)gameState()];
  g["score"] = gameState() == GameState::Run ? 0 : gameScore();
  if (gameId() == GameId::Reflex) {  // una riga pronta da mostrare
    char note[48] = "";
    if (gameState() == GameState::Ready && *reflexInvitedBy()) snprintf(note, sizeof(note), "%s ti sfida!", reflexInvitedBy());
    else if (gameState() == GameState::Over) {
      reflexSummary(note, sizeof(note));
      if (reflexDuel()) snprintf(note + strlen(note), sizeof(note) - strlen(note), " con %s", reflexRival());
    }
    if (*note) g["note"] = note;
  }
  JsonObject best = g["best"].to<JsonObject>();
  for (uint8_t k = 0; k < GAME_COUNT; k++) best[gameRules((GameId)k).key] = gameBest((GameId)k);
  JsonArray others = g["others"].to<JsonArray>();
  for (uint8_t i = 0; i < S.peerCount; i++) {
    JsonObject p;
    for (uint8_t k = 0; k < GAME_COUNT; k++) {
      if (!S.peers[i].best[k]) continue;
      if (p.isNull()) {
        p = others.add<JsonObject>();
        p["n"] = S.peers[i].name;
      }
      p[gameRules((GameId)k).key] = S.peers[i].best[k];
    }
  }
}
