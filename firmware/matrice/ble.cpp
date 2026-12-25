#include "ble.h"
#include "net.h"
#include "matrix.h"
#include "timer.h"
#include "game.h"
#include "reflex.h"
#include "display.h"
#include <BLEDevice.h>
#include <BLEServer.h>
#if !defined(CONFIG_NIMBLE_ENABLED)
#include <BLE2902.h>
#endif
#include <WiFi.h>
#include <ArduinoJson.h>

static BLEServer *server;
static BLECharacteristic *tx;
static QueueHandle_t rxQueue;  // comandi ricevuti dal task Bluetooth, eseguiti nel loop
static const size_t CMD_MAX = 256;

static volatile bool connected = false, justConnected = false, justDisconnected = false;
static String lastStatus;
static uint8_t sentLogHead = 255, sentLogCount = 255;
static uint32_t lastStatusCheck = 0;
static bool scanning = false;
static uint32_t restartAt = 0;  // riavvio programmato dopo il salvataggio del WiFi

class ServerCb : public BLEServerCallbacks {
  void onConnect(BLEServer *) override {
    connected = true;
    justConnected = true;
  }
  void onDisconnect(BLEServer *) override {
    connected = false;
    justDisconnected = true;
  }
};

class RxCb : public BLECharacteristicCallbacks {
  void onWrite(BLECharacteristic *c) override {
    String v = c->getValue();
    char buf[CMD_MAX] = {0};
    strlcpy(buf, v.c_str(), sizeof(buf));
    xQueueSend(rxQueue, buf, 0);
  }
};

// Manda una riga JSON a pezzi grandi quanto l'MTU negoziato.
static void send(JsonDocument &doc) {
  if (!connected) return;
  String s;
  serializeJson(doc, s);
  s += '\n';
  uint16_t mtu = server->getPeerMTU(server->getConnId());
  size_t chunk = constrain((int)mtu - 3, 20, 180);
  for (size_t i = 0; i < s.length(); i += chunk) {
    String part = s.substring(i, i + chunk);
    tx->setValue((uint8_t *)part.c_str(), part.length());
    tx->notify();
    delay(8);  // lascia respirare lo stack Bluetooth
  }
}

static const char *wifiName(WifiState w) {
  switch (w) {
    case WifiState::Connected: return "ok";
    case WifiState::Connecting: return "connecting";
    case WifiState::Failed: return "fail";
    default: return "none";
  }
}

static void sendStatus(bool force) {
  // e' lungo e mandarlo blocca il loop anche per centinaia di ms: in corsa mai, basta l'avviso di bleLoop()
  if (gameState() == GameState::Run) return;
  JsonDocument doc;
  doc["t"] = "status";
  doc["id"] = S.id;
  doc["name"] = S.name;
  doc["wifi"] = wifiName(S.wifi);
  doc["ssid"] = S.ssid;
  if (S.wifi == WifiState::Connected) {
    doc["rssi"] = WiFi.RSSI() / 5 * 5;  // arrotondato: non rimanda lo stato a ogni minima variazione
    doc["ip"] = WiFi.localIP().toString();
  }
  doc["reason"] = S.wifiFailReason;
  doc["mqtt"] = S.mqtt;
  doc["peers"] = peersOnline();
  doc["matrices"] = matricesOnline();
  JsonArray online = doc["online"].to<JsonArray>();  // nomi di chi e' online (matrici e lampade)
  for (uint8_t i = 0; i < S.peerCount; i++)
    if (S.peers[i].online) online.add(S.peers[i].name);
  doc["clock"] = timeValid();
  matrixToJson(doc["mx"].to<JsonObject>());
  String s;
  serializeJson(doc, s);
  if (!force && s == lastStatus) return;
  lastStatus = s;
  // il tempo che manca cambia sempre: lo aggiungo dopo il confronto, l'app conta da sola
  if (timerActive()) doc["mx"]["timer"]["left"] = timerLeftMs();
  send(doc);
}

static void sendLog() {
  JsonDocument doc;
  doc["t"] = "log";
  netLogToJson(doc["items"].to<JsonArray>(), LOG_SIZE);
  send(doc);
  sentLogHead = S.logHead;
  sentLogCount = S.logCount;
}

static void startScan() {
  if (scanning) return;
  netPauseWifi();
  scanning = WiFi.scanNetworks(true) == WIFI_SCAN_RUNNING;
  if (!scanning) netResumeWifi();
}

static void checkScan() {
  if (!scanning) return;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return;
  scanning = false;
  JsonDocument doc;
  doc["t"] = "scan";
  JsonArray nets = doc["nets"].to<JsonArray>();
  // i risultati sono gia' ordinati per segnale; tolgo i doppioni e le reti nascoste
  for (int i = 0; i < n && nets.size() < 15; i++) {
    String ssid = WiFi.SSID(i);
    if (ssid.isEmpty()) continue;
    bool dup = false;
    for (JsonObject o : nets)
      if (ssid == (const char *)o["s"]) dup = true;
    if (dup) continue;
    JsonObject o = nets.add<JsonObject>();
    o["s"] = ssid;
    o["r"] = WiFi.RSSI(i);
    o["l"] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
  }
  WiFi.scanDelete();
  netResumeWifi();
  send(doc);
}

static void handle(const char *line) {
  JsonDocument in;
  if (deserializeJson(in, line)) return;
  const char *cmd = in["cmd"] | "";
  if (!strcmp(cmd, "game") && !strcmp(in["do"] | "", "jump")) {  // il piu' in fretta possibile: niente seriale, OLED o stato
    // ai riflessi conta solo il cuore: dal telefono il tocco arriverebbe in ritardo
    if (gameId() != GameId::Reflex || gameState() != GameState::Run) gameTouch();
    return;
  }
  Serial.printf("BLE: comando \"%s\"\n", cmd);

  if (!strcmp(cmd, "status")) sendStatus(true);
  else if (!strcmp(cmd, "log")) sendLog();
  else if (!strcmp(cmd, "scan")) startScan();
  else if (!strcmp(cmd, "wifi")) {
    const char *ssid = in["ssid"] | "";
    if (*ssid) {
      netSaveWifi(ssid, in["pass"] | "");
      JsonDocument out;
      out["t"] = "saved";
      send(out);
      showOverlay(Overlay::Restarting, 5000);
      displayWake();
      restartAt = millis() + 1000;  // il tempo di far arrivare la risposta all'app
    }
    return;
  }
  else if (!strcmp(cmd, "config")) netSetName(in["name"] | "");
  else if (!strcmp(cmd, "matrix")) matrixConfigure(in.as<JsonVariantConst>());
  else if (!strcmp(cmd, "game")) {
    GameId g;
    if (!strcmp(in["do"] | "", "start") && gameByKey(in["id"] | "dino", g)) {
      if (g == GameId::Reflex) reflexOpen();
      else gameStart(g);
    } else gameStop();
    displayWake();
  }
  else if (!strcmp(cmd, "timer")) {
    timerCommand(in.as<JsonVariantConst>());
    displayWake();
  }
  else if (!strcmp(cmd, "msg")) {
    char text[MX_TEXT_MAX + 1];
    matrixCleanText(in["text"] | "", text, sizeof(text));
    const char *draw = in["draw"] | "";
    bool ok = *draw ? netSendMessage(nullptr, draw) : (text[0] && netSendMessage(text));
    if (ok) {
      matrixSent();
      showOverlay(Overlay::Sent, 1800, nullptr, matricesOnline());
      displayWake();
    }
    JsonDocument out;
    out["t"] = "msgsent";
    out["ok"] = ok;
    send(out);
  }
  else if (!strcmp(cmd, "touch")) {
    bool ok = netSendTouch();
    if (ok) {
      matrixSent();
      showOverlay(Overlay::Sent, 1800, nullptr, peersOnline());
      displayWake();
    }
    JsonDocument out;
    out["t"] = "sent";
    out["ok"] = ok;
    send(out);
  }
  sendStatus(false);
}

void bleNotifyIncoming(const char *name, const char *text, const char *draw) {
  JsonDocument doc;
  doc["t"] = "incoming";
  doc["n"] = name;
  if (text && *text) doc["m"] = text;
  if (draw && *draw) doc["d"] = draw;
  send(doc);  // se nessun telefono e' collegato non fa niente
}

void bleBegin() {
  rxQueue = xQueueCreate(6, CMD_MAX);
  char name[24];
  snprintf(name, sizeof(name), "Display %s", S.id);
  BLEDevice::init(name);
  BLEDevice::setMTU(185);
  server = BLEDevice::createServer();
  server->setCallbacks(new ServerCb());

  BLEService *svc = server->createService(BLE_SERVICE_UUID);
  tx = svc->createCharacteristic(BLE_TX_UUID, BLECharacteristic::PROPERTY_NOTIFY);
#if !defined(CONFIG_NIMBLE_ENABLED)
  tx->addDescriptor(new BLE2902());  // con NimBLE (C3, S3) lo aggiunge da solo
#endif
  BLECharacteristic *rx = svc->createCharacteristic(BLE_RX_UUID, BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);  // NR = senza conferma, per i salti
  rx->setCallbacks(new RxCb());
  svc->start();

  // pubblicita': UUID del servizio nel pacchetto principale, nome nella risposta alla scansione
  // (insieme non ci stanno nei 31 byte)
  BLEAdvertising *adv = BLEDevice::getAdvertising();
  BLEAdvertisementData data, resp;
  data.setFlags(0x06);
  data.setCompleteServices(BLEUUID(BLE_SERVICE_UUID));
  resp.setName(name);
  adv->setAdvertisementData(data);
  adv->setScanResponseData(resp);
  adv->start();
  Serial.printf("BLE: visibile come \"%s\"\n", name);
}

void bleLoop() {
  if (justConnected) {
    justConnected = false;
    S.bleClient = true;
    displayWake();
    Serial.println("BLE: telefono collegato");
    lastStatus = "";
    sentLogHead = sentLogCount = 255;  // al primo giro mando stato e registro
  }
  if (justDisconnected) {
    justDisconnected = false;
    S.bleClient = false;
    Serial.println("BLE: telefono scollegato");
    delay(100);
    BLEDevice::startAdvertising();
  }

  if (restartAt && (int32_t)(millis() - restartAt) >= 0) {
    Serial.println("Riavvio per usare il nuovo WiFi");
    displayUpdate();
    ESP.restart();
  }

  char buf[CMD_MAX];
  while (xQueueReceive(rxQueue, buf, 0) == pdTRUE) handle(buf);

  checkScan();
  if (!connected) return;
  static bool wasRunning = false;
  bool running = gameState() == GameState::Run;
  if (running && !wasRunning) {  // partita iniziata (anche dal cuore): una riga corta al posto dello stato
    JsonDocument doc;
    doc["t"] = "run";
    send(doc);
  }
  if (!running && wasRunning) lastStatus = "";  // finita: lo stato va rimandato anche se il punteggio e' lo stesso
  wasRunning = running;
  if (millis() - lastStatusCheck > 1000) {
    lastStatusCheck = millis();
    sendStatus(false);
  }
  if (!running && (S.logHead != sentLogHead || S.logCount != sentLogCount)) sendLog();
}
