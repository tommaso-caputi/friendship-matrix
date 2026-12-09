// =====================================================================
//  Debug della matrice MAX7219 4 in 1 (friendship matrix)
//
//  Sketch a parte: niente WiFi, Bluetooth, OLED. Serve solo a capire se
//  matrice, fili e alimentazione funzionano, e quale MX_HW_TYPE usare.
//
//  Collegamenti (ESP32-C3 Super Mini), uguali al firmware vero:
//    VCC -> 5V    GND -> G    DIN -> 10    CS -> 3    CLK -> 4
//    + condensatore 220-470 uF tra VCC e GND vicino alla matrice
//
//  Librerie: MD_Parola, MD_MAX72XX
//  Arduino IDE: Tools -> USB CDC On Boot -> "Enabled" (altrimenti sul C3
//  il Monitor seriale resta vuoto). Monitor seriale a 115200.
//
//  Si comanda dal Monitor seriale: scrivi il numero (o il comando) e premi Invio.
//  Ogni comando fa una cosa sola e la matrice resta cosi' finche' non ne scegli un altro.
// =====================================================================

#include <MD_Parola.h>
#include <MD_MAX72xx.h>

#if CONFIG_IDF_TARGET_ESP32C3  // ESP32-C3 Super Mini
#define PIN_DIN 10
#define PIN_CLK 4
#define PIN_CS 3
#elif CONFIG_IDF_TARGET_ESP32S3
#define PIN_DIN 11
#define PIN_CLK 12
#define PIN_CS 10
#else  // ESP32 classico
#define PIN_DIN 23
#define PIN_CLK 18
#define PIN_CS 5
#endif
#define DEVICES 4
#define COLS (DEVICES * 8)

struct HwType {
  MD_MAX72XX::moduleType_t type;
  const char *name;
};
static const HwType TYPES[] = {
  { MD_MAX72XX::FC16_HW, "FC16_HW" },
  { MD_MAX72XX::GENERIC_HW, "GENERIC_HW" },
  { MD_MAX72XX::PAROLA_HW, "PAROLA_HW" },
  { MD_MAX72XX::ICSTATION_HW, "ICSTATION_HW" },
};
static const int N_TYPES = sizeof(TYPES) / sizeof(TYPES[0]);

static int typeIdx = 0;
static uint8_t bright = 3;
static MD_Parola *P = nullptr;
static MD_MAX72XX *mx = nullptr;

// ---------------------------------------------------------------- utilita'
// Aspetta ms millisecondi; true se nel frattempo hai scritto qualcosa (il test si ferma)
static bool pausa(uint32_t ms) {
  uint32_t t0 = millis();
  while (millis() - t0 < ms) {
    if (Serial.available()) return true;
    delay(5);
  }
  return false;
}

static void creaMatrice() {
  if (P) {
    P->displayClear();
    delete P;
  }
  P = new MD_Parola(TYPES[typeIdx].type, PIN_DIN, PIN_CLK, PIN_CS, DEVICES);
  P->begin();
  P->setIntensity(bright);
  P->displayClear();
  mx = P->getGraphicObject();
}

static void riempi(uint8_t v) {  // 0xFF = tutto acceso, 0x00 = tutto spento
  mx->control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
  for (uint8_t c = 0; c < COLS; c++) mx->setColumn(c, v);
  mx->control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON);
}

static void menu() {
  Serial.println();
  Serial.println(F("============ DEBUG MATRICE ============"));
  Serial.printf("Pin DIN %d  CLK %d  CS %d   tipo %s   luminosita' %u/15\n",
                PIN_DIN, PIN_CLK, PIN_CS, TYPES[typeIdx].name, bright);
  Serial.println(F(" 1  accendi tutti i LED"));
  Serial.println(F(" 2  spegni tutti i LED"));
  Serial.println(F(" 3  luminosita' da 0 a 15 (con tutto acceso)"));
  Serial.println(F(" 4  un modulo alla volta + numero dei moduli"));
  Serial.println(F(" 5  colonna e riga che scorrono"));
  Serial.println(F(" 6  testo \"1234\" e testo che scorre"));
  Serial.println(F(" 7  prova il tipo di modulo successivo"));
  Serial.println(F(" 8  stress (lampeggi veloci)"));
  Serial.println(F(" 9  reinizializza la matrice"));
  Serial.println(F(" +  /  -   luminosita' su / giu'"));
  Serial.println(F(" >testo    scrive un testo (es. >Ciao)"));
  Serial.println(F(" m  rivedi questo menu"));
  Serial.println(F("Scrivi il comando e premi Invio."));
}

// ---------------------------------------------------------------- test
static void accendiTutti() {
  riempi(0xFF);
  Serial.println(F("[1] Tutti accesi. Devono esserci TUTTI i 256 LED, uniformi."));
  Serial.println(F("    LED spenti -> premi a fondo il blocco nello zoccolo (o LED rotto)."));
}

static void spegniTutti() {
  riempi(0x00);
  Serial.println(F("[2] Tutti spenti. Se resta acceso qualcosa: disturbo -> comando 9."));
}

static void rampa() {
  Serial.println(F("[3] Luminosita' da 0 a 15. Se la scheda si riavvia o sfarfalla verso il 15 -> alimentazione."));
  riempi(0xFF);
  for (int b = 0; b <= 15; b++) {
    mx->control(MD_MAX72XX::INTENSITY, b);
    Serial.printf("    %d\n", b);
    if (pausa(500)) break;
  }
  mx->control(MD_MAX72XX::INTENSITY, bright);
  Serial.printf("    Torno alla luminosita' %u (resta tutto acceso).\n", bright);
}

static void moduli() {
  Serial.println(F("[4] Un modulo alla volta: devono accendersi in fila, da un lato all'altro."));
  Serial.println(F("    Se da un modulo in poi resta spento -> collegamento tra quei due moduli."));
  for (int m = 0; m < DEVICES; m++) {
    mx->clear();
    for (int c = 0; c < 8; c++) mx->setColumn(m * 8 + c, 0xFF);
    Serial.printf("    modulo %d\n", m);
    if (pausa(1000)) return;
  }
  mx->clear();
  for (int m = 0; m < DEVICES; m++) mx->setChar(m * 8 + 5, '0' + m);
  Serial.println(F("    Ora ogni modulo mostra il suo numero (0-3): dimmi da che lato c'e' lo 0."));
}

static void scansione() {
  Serial.println(F("[5] Colonna che scorre: liscia su tutti i 32 pixel, senza salti tra i moduli."));
  for (int c = 0; c < COLS; c++) {
    mx->clear();
    mx->setColumn(c, 0xFF);
    if (pausa(80)) return;
  }
  Serial.println(F("    Riga che scorre: tutti i moduli insieme e nello stesso verso."));
  for (int r = 0; r < 8; r++) {
    mx->clear();
    for (int c = 0; c < COLS; c++) mx->setPoint(r, c, true);
    if (pausa(300)) return;
  }
  mx->clear();
  Serial.println(F("    Fine (matrice spenta)."));
}

static void testo() {
  Serial.printf("[6] Tipo %s: \"1234\" deve leggersi dritto (non a specchio, capovolto o a pezzi).\n",
                TYPES[typeIdx].name);
  P->displayClear();
  P->setTextAlignment(PA_CENTER);
  P->print("1234");
  if (pausa(2500)) return;
  Serial.println(F("    Ora un testo che scorre verso sinistra."));
  P->displayText("Prova ABC xyz 0123456789", PA_LEFT, 35, 0, PA_SCROLL_LEFT, PA_SCROLL_LEFT);
  while (!P->displayAnimate()) {
    if (Serial.available()) return;
    delay(1);
  }
  P->print("1234");
  Serial.println(F("    Fine. Se non era giusto prova il 7 (tipo successivo)."));
}

static void tipoSuccessivo() {
  typeIdx = (typeIdx + 1) % N_TYPES;
  creaMatrice();
  Serial.printf("[7] Ora provo %s (se e' quello giusto, mettilo in config.h come MX_HW_TYPE).\n", TYPES[typeIdx].name);
  testo();
}

static void stress() {
  Serial.println(F("[8] Stress per 6 s. Alla fine deve esserci solo \"OK\", senza pixel strani."));
  mx->control(MD_MAX72XX::INTENSITY, 8);
  uint32_t t0 = millis();
  bool fase = false;
  while (millis() - t0 < 6000) {
    fase = !fase;
    mx->control(MD_MAX72XX::UPDATE, MD_MAX72XX::OFF);
    for (uint8_t c = 0; c < COLS; c++) {
      uint8_t v = ((millis() / 1000) % 2) ? (fase ? 0xFF : 0x00) : ((c + fase) % 2 ? 0xAA : 0x55);
      mx->setColumn(c, v);
    }
    mx->control(MD_MAX72XX::UPDATE, MD_MAX72XX::ON);
    if (pausa(40)) break;
  }
  mx->control(MD_MAX72XX::INTENSITY, bright);
  P->displayClear();
  P->setTextAlignment(PA_CENTER);
  P->print("OK");
  Serial.println(F("    Pixel in piu'? Prova il 9: se tornano a posto era un disturbo (condensatore, fili corti, diodo)."));
}

// ---------------------------------------------------------------- comandi
static void comando(String s) {
  s.trim();
  if (s.length() == 0) return;
  if (s[0] == '>') {
    static char buf[80];
    s.substring(1).toCharArray(buf, sizeof(buf));
    P->displayClear();
    P->setTextAlignment(PA_CENTER);
    P->print(buf);
    Serial.printf("Testo: \"%s\" (se e' lungo si vede solo l'inizio)\n", buf);
    return;
  }
  switch (s[0]) {
    case '1': accendiTutti(); break;
    case '2': spegniTutti(); break;
    case '3': rampa(); break;
    case '4': moduli(); break;
    case '5': scansione(); break;
    case '6': testo(); break;
    case '7': tipoSuccessivo(); break;
    case '8': stress(); break;
    case '9':
      creaMatrice();
      Serial.println(F("[9] Matrice reinizializzata (spenta)."));
      break;
    case '+':
    case '-':
      bright = constrain((int)bright + (s[0] == '+' ? 1 : -1), 0, 15);
      mx->control(MD_MAX72XX::INTENSITY, bright);
      Serial.printf("Luminosita' %u/15\n", bright);
      break;
    default: menu(); return;
  }
  Serial.println(F("-> scegli un altro comando (m = menu)"));
}

void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);  // funziona anche se il Monitor non manda "a capo"
  creaMatrice();
  uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);  // aspetta il Monitor seriale (max 3 s)
  menu();
}

void loop() {
  if (Serial.available()) {
    String s = Serial.readStringUntil('\n');
    while (Serial.available()) Serial.read();  // butta via "a capo" e resti
    comando(s);
  }
  delay(5);
}
