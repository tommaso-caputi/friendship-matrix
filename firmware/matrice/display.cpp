#include "display.h"
#include "anim.h"
#include "icons.h"
#include "timer.h"
#include "night.h"
#include "game.h"
#include "reflex.h"
#include <Wire.h>
#include <WiFi.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

static Adafruit_SSD1306 oled(128, 64, &Wire, -1);
static bool ok = false;
static uint32_t lastDraw = 0, lastEvent = 0;
// Quanta luce fa l'OLED: normale, bassa (di notte), spento (dopo 15 min di calma, o di notte con i LED spenti)
enum class Light : uint8_t { Full, Dim, Off };
static Light light = Light::Full;
static const uint32_t NIGHT_OFF_MS = 15000;  // di notte: dopo quanto si rispegne

static void setLight(Light want) {
  if (want == light) return;
  if (light == Light::Off) oled.ssd1306_command(SSD1306_DISPLAYON);
  if (want == Light::Off) oled.ssd1306_command(SSD1306_DISPLAYOFF);
  else oled.dim(want == Light::Dim);
  light = want;
}

bool displayBegin() {
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);  // 400 kHz: un'immagine intera in ~25 ms, serve per l'animazione
  ok = oled.begin(SSD1306_SWITCHCAPVCC, 0x3C);
  if (!ok) {
    Serial.println("OLED non trovato (indirizzo 0x3C?)");
    return false;
  }
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextWrap(false);
  oled.cp437(true);  // tabella vera del font: serve per le lettere accentate dei messaggi
  oled.clearDisplay();
  oled.display();
  lastEvent = millis();
  return true;
}

bool displayIsOff() { return light == Light::Off; }

void displayWake() {
  lastEvent = millis();
  if (ok) setLight(nightActive() ? Light::Dim : Light::Full);
}

// ---------- piccoli disegni ----------

static void textCentered(const char *s, int y, uint8_t size) {
  int16_t x1, y1;
  uint16_t w, h;
  oled.setTextSize(size);
  oled.getTextBounds(s, 0, 0, &x1, &y1, &w, &h);
  oled.setCursor((128 - w) / 2, y);
  oled.print(s);
}

static void heart(int cx, int cy, int r) {
  oled.fillCircle(cx - r, cy, r, SSD1306_WHITE);
  oled.fillCircle(cx + r, cy, r, SSD1306_WHITE);
  oled.fillTriangle(cx - 2 * r, cy + 1, cx + 2 * r, cy + 1, cx, cy + 2 * r + 3, SSD1306_WHITE);
}

// Icone in alto a destra: Bluetooth (collegato all'app o no) e WiFi (segnale, o barrato).
// Mentre si connette al WiFi gli archi si accendono uno dopo l'altro.
static void statusIcons() {
  int level = 0;
  if (S.wifi == WifiState::Connected && WiFi.status() == WL_CONNECTED) {
    int rssi = WiFi.RSSI();
    level = rssi > -60 ? 3 : rssi > -72 ? 2 : 1;
  } else if (S.wifi == WifiState::Connecting) {
    level = (millis() / 400) % 3 + 1;
  }
  drawBtIcon(oled, 101, 0, S.bleClient);
  drawWifiIcon(oled, 128 - ICON_WIFI_W, 0, level);
}

static void timeAgo(time_t ts, char *out, size_t n) {
  if (!timeValid() || !ts) {
    strlcpy(out, "", n);
    return;
  }
  long s = time(nullptr) - ts;
  if (s < 60) strlcpy(out, "adesso", n);
  else if (s < 3600) snprintf(out, n, "%ld min fa", s / 60);
  else if (s < 86400) snprintf(out, n, "%ld %s fa", s / 3600, s / 3600 == 1 ? "ora" : "ore");
  else snprintf(out, n, "%ld %s fa", s / 86400, s / 86400 == 1 ? "giorno" : "giorni");
}

// Riga "chi e' online" (21 caratteri): "Marco e' online", "online: Marco, Ale"
// oppure, se i nomi non ci stanno tutti, gruppi di nomi che si alternano ogni 3 secondi.
static void printOnlineNames(int n) {
  const size_t MAXC = 21;
  if (n == 1) {
    for (uint8_t i = 0; i < S.peerCount; i++) {
      if (!S.peers[i].online) continue;
      char b[40];
      snprintf(b, sizeof(b), "%s e' online", S.peers[i].name);
      oled.print(strlen(b) <= MAXC ? b : S.peers[i].name);
      return;
    }
  }
  char all[MAX_PEERS * 26] = "";
  for (uint8_t i = 0; i < S.peerCount; i++) {
    if (!S.peers[i].online) continue;
    if (all[0]) strlcat(all, ", ", sizeof(all));
    strlcat(all, S.peers[i].name, sizeof(all));
  }
  if (strlen(all) + 8 <= MAXC) {
    oled.print("online: ");
    oled.print(all);
    return;
  }
  // a gruppi: prima conto quanti gruppi servono, poi stampo quello di turno
  char page[MAXC + 1];
  int pages = 0, want = -1;
  for (int pass = 0; pass < 2; pass++) {
    int idx = 0;
    page[0] = 0;
    for (uint8_t i = 0; i <= S.peerCount; i++) {
      bool end = i == S.peerCount;
      if (!end && !S.peers[i].online) continue;
      const char *nm = end ? "" : S.peers[i].name;
      bool fits = !end && strlen(page) + (page[0] ? 2 : 0) + strlen(nm) <= MAXC;
      if (!end && (fits || !page[0])) {  // un nome troppo lungo da solo viene tagliato
        if (page[0]) strlcat(page, ", ", sizeof(page));
        strlcat(page, nm, sizeof(page));
        continue;
      }
      if (pass == 1 && idx == want) {
        oled.print(page);
        return;
      }
      idx++;
      page[0] = 0;
      if (!end) i--;  // il nome che non ci stava apre il gruppo dopo
    }
    pages = idx;
    want = pages ? (millis() / 3000) % pages : 0;
  }
}

// ---------- schermate ----------

static void screenSetup() {
  textCentered("Configura il WiFi", 0, 1);
  oled.drawFastHLine(0, 11, 128, SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 17);
  oled.print("Apri l'app (Bluefy)");
  oled.setCursor(0, 29);
  oled.print("e collega via BT:");
  char buf[24];
  snprintf(buf, sizeof(buf), "Display %s", S.id);
  textCentered(buf, 46, 1);
  if (S.bleClient) textCentered("[ app collegata ]", 56, 1);
}

// Meta' bassa della schermata principale quando c'e' un timer: cosa sta contando e quanto manca.
static void screenTimer() {
  char b[24];
  if (timerState() == TimerState::Done) {
    textCentered(timerIsPomodoro() ? "Pomodoro finito" : "Tempo scaduto", 28, 1);
    textCentered("Fine!", 41, 3);
    return;
  }
  if (timerIsPomodoro()) snprintf(b, sizeof(b), "%s %u/%u", timerIsRest() ? "Pausa" : "Lavoro", timerRound(), timerRounds());
  else strlcpy(b, "Timer", sizeof(b));
  if (timerState() == TimerState::Pause) strlcat(b, " (fermo)", sizeof(b));
  textCentered(b, 28, 1);
  uint32_t s = (timerLeftMs() + 999) / 1000;
  snprintf(b, sizeof(b), "%02u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
  textCentered(b, 41, 3);
}

static void screenGame() {
  char b[32];
  const char *who;
  uint16_t record = groupBest(gameId(), &who);
  textCentered(gameRules(gameId()).title, 0, 1);
  oled.drawFastHLine(0, 11, 128, SSD1306_WHITE);
  if (gameState() == GameState::Ready) {
    textCentered("Tocca!", 20, 2);
  } else if (gameId() == GameId::Reflex) {
    if (gameState() == GameState::Over) reflexSummary(b, sizeof(b));
    else if (reflexDuel()) snprintf(b, sizeof(b), "%u - %u", reflexWins(true), reflexWins(false));
    else strlcpy(b, "Pronto?", sizeof(b));
    textCentered(b, 20, strlen(b) > 10 ? 1 : 2);
  } else {
    snprintf(b, sizeof(b), "%u", gameScore());
    textCentered(b, 16, 3);
  }
  if (gameId() == GameId::Reflex && gameState() == GameState::Ready) {
    if (*reflexInvitedBy()) snprintf(b, sizeof(b), "%.12s ti sfida", reflexInvitedBy());
    else strlcpy(b, "da solo, o aspetta", sizeof(b));
    textCentered(b, 43, 1);
  } else if (gameId() == GameId::Reflex && gameState() == GameState::Run && reflexDuel()) {
    snprintf(b, sizeof(b), "contro %.12s", reflexRival());
    textCentered(b, 43, 1);
  } else if (gameState() == GameState::Over && gameNewRecord()) textCentered("NUOVO RECORD!", 43, 1);
  else if (record) {
    snprintf(b, sizeof(b), gameId() == GameId::Reflex ? "Record %u ms %.7s" : "Record %u %s", gameShown(gameId(), record), who);
    textCentered(b, 43, 1);
  }
  textCentered(gameState() == GameState::Over ? "tocca per rigiocare" : "tieni premuto: esci", 56, 1);
}

static void screenMain() {
  // barra in alto: nome della matrice + stato rete
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  char title[16];  // 15 caratteri: oltre finirebbe sotto le icone
  strlcpy(title, S.name, sizeof(title));
  oled.print(title);
  statusIcons();
  oled.setCursor(0, 13);
  if (S.wifi == WifiState::Failed) oled.print("WiFi: password errata?");
  else if (S.wifi != WifiState::Connected) oled.print("connessione WiFi...");
  else if (!S.mqtt) oled.print("connessione server...");
  else {
    int n = peersOnline();
    if (n == 0) oled.print("nessun amico online");
    else printOnlineNames(n);
  }
  oled.drawFastHLine(0, 23, 128, SSD1306_WHITE);

  if (timerState() != TimerState::Idle) {
    screenTimer();
    return;
  }

  // ultimo tocco ricevuto
  const Peer *p = lastToucher();
  if (!p) {
    textCentered("Nessun tocco", 36, 1);
    textCentered("ancora", 47, 1);
    return;
  }
  char ago[20];
  timeAgo(p->lastTouch, ago, sizeof(ago));
  oled.setTextSize(1);
  oled.setCursor(0, 28);
  oled.print("Ultimo tocco:");
  char name[11];
  strlcpy(name, p->name, sizeof(name));  // in grande ci stanno 10 caratteri
  oled.setTextSize(2);
  oled.setCursor(0, 39);
  oled.print(name);
  textCentered(ago, 57, 1);
}

// Testo UTF-8 -> caratteri del font dell'OLED (CP437): le accentate minuscole ci sono,
// le altre perdono l'accento; "<3" diventa un cuore.
static void toOled(const char *in, char *out, size_t n) {
  static const char *const FROM[] = {"à", "è", "é", "ì", "ò", "ù", "ç", "ñ", "ä", "ö", "ü", "É", "Ç", "Ñ", "Ä", "Ö", "Ü",
                                     "À", "È", "Ì", "Ò", "Ù", "á", "í", "ó", "ú"};
  static const char TO[] = {'\x85', '\x8a', '\x82', '\x8d', '\x95', '\x97', '\x87', '\xa4', '\x84', '\x94', '\x81', '\x90', '\x80', '\xa5',
                            '\x8e', '\x99', '\x9a', 'A', 'E', 'I', 'O', 'U', '\xa0', '\xa1', '\xa2', '\xa3'};
  size_t j = 0;
  for (size_t i = 0; in[i] && j + 1 < n;) {
    if (in[i] == '<' && in[i + 1] == '3') {
      out[j++] = 3;
      i += 2;
      continue;
    }
    if ((uint8_t)in[i] < 0x80) {
      out[j++] = in[i++];
      continue;
    }
    char c = '?';
    size_t len = 1;
    for (size_t k = 0; k < sizeof(TO); k++) {
      size_t l = strlen(FROM[k]);
      if (!strncmp(in + i, FROM[k], l)) {
        c = TO[k];
        len = l;
        break;
      }
    }
    if (len == 1)  // carattere sconosciuto: salto tutti i suoi byte
      while ((uint8_t)in[i + len] >= 0x80 && ((uint8_t)in[i + len] & 0xC0) == 0x80) len++;
    out[j++] = c;
    i += len;
  }
  out[j] = 0;
}

// Messaggio in arrivo: prima l'animazione del segnale, poi "Da Marco:" e il testo a capo per parole.
static void screenMessage() {
  uint32_t t = millis() - S.overlayStart;
  if (t < ANIM_INCOMING_MS) {
    drawIncoming(oled, t, S.overlayName);
    return;
  }
  char buf[96];
  snprintf(buf, sizeof(buf), "Da %s:", S.overlayName);
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.print(buf);
  oled.drawFastHLine(0, 10, 128, SSD1306_WHITE);

  if (S.overlayHasDraw) {  // disegno 32x8 ingrandito 4 volte: tutta la larghezza dell'OLED
    for (int x = 0; x < 32; x++)
      for (int y = 0; y < 8; y++)
        if (S.overlayDraw[x] >> y & 1) oled.fillRect(x * 4, 20 + y * 4, 3, 3, SSD1306_WHITE);
    return;
  }
  toOled(S.overlayText, buf, sizeof(buf));
  const int COLS = 21, LINES = 5;  // 6 px a carattere
  const char *s = buf;
  for (int line = 0; line < LINES && *s; line++) {
    while (*s == ' ') s++;
    int len = strlen(s);
    if (len > COLS) {  // vado a capo all'ultimo spazio che ci sta
      len = COLS;
      for (int k = COLS; k > 0; k--)
        if (s[k] == ' ') {
          len = k;
          break;
        }
    }
    oled.setCursor(0, 14 + line * 10);
    oled.write((const uint8_t *)s, len);
    s += len;
  }
}

static void screenOverlay() {
  char buf[32];
  switch (S.overlay) {
    case Overlay::Incoming:
      drawIncoming(oled, millis() - S.overlayStart, S.overlayName, S.overlayValue ? "batti cinque!" : "ti pensa");
      break;
    case Overlay::Message:
      screenMessage();
      break;
    case Overlay::Sent:
      heart(64, 10, 6);
      textCentered("Inviato!", 30, 2);
      snprintf(buf, sizeof(buf), "a %d %s", S.overlayValue, S.overlayValue == 1 ? "amico" : "amici");
      textCentered(buf, 52, 1);
      break;
    case Overlay::NotSent:
      textCentered("Non connessa", 18, 1);
      textCentered("tocco non inviato", 34, 1);
      break;
    case Overlay::DeskToggle:
      textCentered(S.overlayValue ? "Display acceso" : "Display spento", 26, 1);
      break;
    case Overlay::ResetHint:
      textCentered("Tieni premuto per", 12, 1);
      textCentered("cancellare il WiFi", 24, 1);
      snprintf(buf, sizeof(buf), "%d", S.overlayValue);
      textCentered(buf, 40, 2);
      break;
    case Overlay::Restarting:
      textCentered("WiFi salvato", 18, 1);
      textCentered("riavvio...", 34, 2);
      break;
    default: break;
  }
}

void displayUpdate() {
  if (!ok) return;
  uint32_t now = millis();
  // durante l'animazione ~30 immagini al secondo, altrimenti 5 bastano
  bool anim = S.overlay == Overlay::Incoming ||
              (S.overlay == Overlay::Message && now - S.overlayStart < ANIM_INCOMING_MS);
  uint32_t interval = gameState() == GameState::Run ? 400 : anim ? 33 : 200;  // disegnare blocca ~25 ms: in partita il meno possibile
  if (now - lastDraw < interval) return;
  lastDraw = now;

  if (S.overlay != Overlay::None && (int32_t)(now - S.overlayUntil) >= 0) S.overlay = Overlay::None;

  // contro il burn-in: spento dopo un po' di calma (di notte con i LED spenti quasi subito), displayWake() lo riaccende
  uint32_t quiet = now - lastEvent;
  if (quiet > (nightBlank() ? NIGHT_OFF_MS : OLED_OFF_MS) && S.overlay == Overlay::None && timerState() == TimerState::Idle && !gameActive()) {
    setLight(Light::Off);
    return;  // spento: inutile disegnare
  }
  setLight(nightActive() ? Light::Dim : Light::Full);

  oled.clearDisplay();
  if (gameBusy()) screenGame();
  else if (S.overlay != Overlay::None) screenOverlay();
  else if (gameActive()) screenGame();
  else if (S.wifi == WifiState::NotConfigured) screenSetup();
  else screenMain();
  oled.display();
}
