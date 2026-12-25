/*
  Friendship lamp: matrice LED davanti, OLED e touch sopra, rete tra piu' matrici.

  Tocco breve          -> le altre matrici del gruppo ricevono il segnale
  (con l'OLED spento il primo tocco breve lo riaccende soltanto)
  Tocco lungo (~1 s)   -> spegne/riaccende la matrice (orologio o testo)
  Tieni premuto 10 s   -> cancella il WiFi (poi si riconfigura dall'app via Bluetooth)

  Durante un gioco (si lancia dall'app) il tocco fa la mossa; tenendo premuto 1,5 s si esce.
  Durante l'avviso del timer il tocco breve toglie l'avviso (e non manda il segnale).

  Quando arriva un segnale da un'altra matrice: la matrice lampeggia, il cuore batte e scorre
  "<nome> ti pensa"; l'OLED fa la sua animazione. Il resto del tempo la matrice mostra
  l'orologio o un testo scelto dall'app.

  Arduino IDE: core esp32 3.x, Tools > Partition Scheme > "Huge APP (3MB No OTA/1MB SPIFFS)".
  Librerie: Adafruit SSD1306, Adafruit GFX, MD_Parola, MD_MAX72XX, PubSubClient, ArduinoJson 7.
*/
#include "config.h"
#include "state.h"
#include "matrix.h"
#include "display.h"
#include "net.h"
#include "ble.h"
#include "weather.h"
#include "timer.h"
#include "game.h"

static bool wasDown = false;
static uint32_t pressStart = 0;
static uint32_t lastChange = 0;
static bool gamePress = false;  // tocco usato dal gioco: non manda segnali e non cancella il WiFi
static bool wakePress = false;  // tocco che ha riacceso l'OLED: se e' breve non fa altro
static bool resetDone = false;  // il reset scatta una volta sola per pressione

// L'istante esatto del tocco, anche se in quel momento il loop sta disegnando sull'OLED (serve ai riflessi).
static volatile uint32_t riseAt = 0;
static void IRAM_ATTR onTouchRise() { riseAt = millis(); }

static void handleTouch() {
  uint32_t now = millis();
  bool down = digitalRead(PIN_TOUCH) == HIGH;  // il TTP223 da' HIGH quando lo tocchi
  if (down != wasDown) {
    if (now - lastChange < 30) return;  // antirimbalzo
    lastChange = now;
    wasDown = down;
    if (down) {
      pressStart = now;
      resetDone = false;
      wakePress = displayIsOff();  // prima di riaccenderlo
      displayWake();
      gamePress = gameActive();
      if (gamePress) gameTouch(now - riseAt < 200 ? riseAt : now);  // subito, non al rilascio: nei giochi contano i millisecondi
      return;
    }
    if (gamePress) return;
    // rilasciato: decido in base a quanto e' durato
    uint32_t held = now - pressStart;
    if (held < TAP_MAX_MS && wakePress) {
      // l'OLED era spento: questo tocco lo ha solo riacceso, il prossimo manda il segnale
    } else if (held < TAP_MAX_MS && timerDismiss()) {
      // c'era l'avviso del timer: il tocco lo toglie e non manda il segnale
    } else if (held < TAP_MAX_MS) {
      if (netSendTouch()) {
        matrixSent();
        showOverlay(Overlay::Sent, 1800, nullptr, peersOnline());
      } else {
        showOverlay(Overlay::NotSent, 1800);
      }
    } else if (held < DESK_MAX_MS) {
      matrixToggle();
      showOverlay(Overlay::DeskToggle, 1200, nullptr, matrixIsOn());
    } else {
      S.overlay = Overlay::None;  // lasciato prima dei 10 s: niente reset
    }
    return;
  }

  // ancora premuto: dopo 3 s mostro il conto alla rovescia per il reset
  if (down) {
    uint32_t held = now - pressStart;
    if (gamePress) {
      if (held >= GAME_EXIT_MS && gameActive()) gameStop();
      return;
    }
    if (resetDone) return;
    if (held >= RESET_MS) {
      resetDone = true;
      netResetWifi();
      S.overlay = Overlay::None;
    } else if (held >= DESK_MAX_MS) {
      showOverlay(Overlay::ResetHint, 300, nullptr, (RESET_MS - held + 999) / 1000);
    }
  }
}

void setup() {
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT && ARDUINO_USB_MODE
  Serial.setTxTimeoutMs(0);  // attaccata a un computer senza Serial Monitor non deve restare ad aspettare
#endif
  delay(200);
  pinMode(PIN_TOUCH, INPUT_PULLDOWN);  // se il sensore non e' collegato, legge "non toccato"
  attachInterrupt(digitalPinToInterrupt(PIN_TOUCH), onTouchRise, RISING);
  matrixBegin();
  displayBegin();
  netBegin();
  weatherBegin();
  bleBegin();
}

void loop() {
  handleTouch();
  netLoop();
  bleLoop();
  matrixUpdate();
  displayUpdate();
  delay(2);
}
