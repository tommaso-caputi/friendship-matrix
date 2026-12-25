#include "reflex.h"
#include "together.h"
#include "net.h"
#include "matrix.h"
#include "display.h"
#include "ble.h"
#include "anim.h"
#include "game.h"
#include <WiFi.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <esp_mac.h>

/*
  Protocollo MQTT (v1). <g> = gruppo, <id> = id della matrice (6 caratteri esadecimali).

  fl1/<g>/lamp/<id>/online  retained  "1" / "0"  (lo "0" lo pubblica il broker se la matrice sparisce)
  fl1/<g>/lamp/<id>/info    retained  {"name":"Tommaso"}
  fl1/<g>/lamp/<id>/status  retained  {"ssid":"Casa","rssi":-60,"ip":"192.168.1.20"}
  fl1/<g>/lamp/<id>/log     retained  {"items":[{"d":"in","n":"Marco","ts":1765100000}, ...]}  (piu' recente prima)
  fl1/<g>/touch/<id>        retained  {"name":"Tommaso","ts":1765100000}
  fl1/<g>/lamp/<id>/set               {"name":".."}  (comandi dall'app)
  fl1/<g>/msg/<id>                    {"name":"Tommaso","text":"Buon Natale <3","ts":1765100000}
                                      oppure {"name":"Tommaso","draw":"<64 cifre hex>","ts":..} per un disegno 32x8
                                      messaggio a tutte le matrici (non retained: chi e' offline non lo riceve;
                                      le lampade non sono iscritte e lo ignorano)

  fl1/<g>/game/<gioco>/<id> retained  {"name":"Tommaso","best":42}  <gioco> = dino, tower, flappy: ognuno pubblica
                                      il suo record, quello del gruppo e' il piu' alto

  In info le matrici aggiungono "kind":"matrix": cosi' si sa chi puo' mostrare i messaggi.

  Il gruppo e' fisso: GROUP in config.h.

  Il tocco e' retained per matrice: chi si accende legge subito l'ultimo tocco di ognuno.
*/

#if MQTT_TLS
#include <NetworkClientSecure.h>
static NetworkClientSecure netClient;
// Certificati radice accettati, uno dopo l'altro:
//   DigiCert Global Root G2, usato da EMQX Serverless. Scade nel 2038.
//   ISRG Root X1 (Let's Encrypt), usato da molti altri broker. Scade nel 2035.
static const char *ROOT_CA = R"(-----BEGIN CERTIFICATE-----
MIIDjjCCAnagAwIBAgIQAzrx5qcRqaC7KGSxHQn65TANBgkqhkiG9w0BAQsFADBh
MQswCQYDVQQGEwJVUzEVMBMGA1UEChMMRGlnaUNlcnQgSW5jMRkwFwYDVQQLExB3
d3cuZGlnaWNlcnQuY29tMSAwHgYDVQQDExdEaWdpQ2VydCBHbG9iYWwgUm9vdCBH
MjAeFw0xMzA4MDExMjAwMDBaFw0zODAxMTUxMjAwMDBaMGExCzAJBgNVBAYTAlVT
MRUwEwYDVQQKEwxEaWdpQ2VydCBJbmMxGTAXBgNVBAsTEHd3dy5kaWdpY2VydC5j
b20xIDAeBgNVBAMTF0RpZ2lDZXJ0IEdsb2JhbCBSb290IEcyMIIBIjANBgkqhkiG
9w0BAQEFAAOCAQ8AMIIBCgKCAQEAuzfNNNx7a8myaJCtSnX/RrohCgiN9RlUyfuI
2/Ou8jqJkTx65qsGGmvPrC3oXgkkRLpimn7Wo6h+4FR1IAWsULecYxpsMNzaHxmx
1x7e/dfgy5SDN67sH0NO3Xss0r0upS/kqbitOtSZpLYl6ZtrAGCSYP9PIUkY92eQ
q2EGnI/yuum06ZIya7XzV+hdG82MHauVBJVJ8zUtluNJbd134/tJS7SsVQepj5Wz
tCO7TG1F8PapspUwtP1MVYwnSlcUfIKdzXOS0xZKBgyMUNGPHgm+F6HmIcr9g+UQ
vIOlCsRnKPZzFBQ9RnbDhxSJITRNrw9FDKZJobq7nMWxM4MphQIDAQABo0IwQDAP
BgNVHRMBAf8EBTADAQH/MA4GA1UdDwEB/wQEAwIBhjAdBgNVHQ4EFgQUTiJUIBiV
5uNu5g/6+rkS7QYXjzkwDQYJKoZIhvcNAQELBQADggEBAGBnKJRvDkhj6zHd6mcY
1Yl9PMWLSn/pvtsrF9+wX3N3KjITOYFnQoQj8kVnNeyIv/iPsGEMNKSuIEyExtv4
NeF22d+mQrvHRAiGfzZ0JFrabA0UWTW98kndth/Jsw1HKj2ZL7tcu7XUIOGZX1NG
Fdtom/DzMNU+MeKNhJ7jitralj41E6Vf8PlwUHBHQRFXGU7Aj64GxJUTFy8bJZ91
8rGOmaFvE7FBcf6IKshPECBV1/MUReXgRPTqh5Uykw7+U0b6LJ3/iyK5S9kJRaTe
pLiaWN0bfVKfjllDiIGknibVb63dDcY3fe0Dkhvld1927jyNxF1WW6LZZm6zNTfl
MrY=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)";
#else
static NetworkClient netClient;
#endif

static PubSubClient mqtt(netClient);
static Preferences prefs;

// eventi WiFi: arrivano da un altro task, qui solo variabili semplici
static volatile bool evGotIp = false, evDisconnected = false;
static volatile uint8_t evReason = 0;
static bool everConnected = false;  // connessa almeno una volta con le credenziali attuali

static uint32_t lastMqttTry = 0, lastStatusPub = 0;
static uint32_t subscribedAt = 0;
static uint16_t publishedBest[GAME_COUNT];  // ultimi record pubblicati (o riletti dal broker)
static uint8_t publishedLogHead = 255, publishedLogCount = 255;
static const uint32_t RETAINED_GRACE_MS = 3000;  // i messaggi appena dopo il subscribe sono "vecchi"

static char topicBase[64];  // "fl1/<gruppo>/"

// ---------- topic e pubblicazioni ----------

static void topic(char *out, size_t n, const char *fmt, const char *arg = nullptr) {
  int k = snprintf(out, n, "%s", topicBase);
  snprintf(out + k, n - k, fmt, arg);
}

static void publishJson(const char *fmt, JsonDocument &doc) {
  char t[96], payload[2048];
  serializeJson(doc, payload, sizeof(payload));
  topic(t, sizeof(t), fmt, S.id);
  mqtt.publish(t, payload, true);
}

static void publishInfo() {
  JsonDocument doc;
  doc["name"] = S.name;
  doc["kind"] = "matrix";
  publishJson("lamp/%s/info", doc);
}

static void publishStatus() {
  JsonDocument doc;
  doc["ssid"] = S.ssid;
  doc["rssi"] = WiFi.RSSI();
  doc["ip"] = WiFi.localIP().toString();
  publishJson("lamp/%s/status", doc);
  lastStatusPub = millis();
}

void netLogToJson(JsonArray items, uint8_t max) {
  for (uint8_t i = 0; i < S.logCount && i < max; i++) {
    const LogEntry &e = logGet(i);
    JsonObject o = items.add<JsonObject>();
    o["d"] = e.out ? "out" : "in";
    o["n"] = e.name;
    o["ts"] = (long)e.ts;
    if (e.msg[0]) o["m"] = e.msg;  // solo per i messaggi
  }
}

static void publishLog() {
  JsonDocument doc;
  netLogToJson(doc["items"].to<JsonArray>(), 10);
  publishJson("lamp/%s/log", doc);
  publishedLogHead = S.logHead;
  publishedLogCount = S.logCount;
}

// Un disconnect "pulito" non fa scattare il testamento (LWT): lo "0" lo mando io.
static void goOffline() {
  if (!mqtt.connected()) return;
  char t[96];
  topic(t, sizeof(t), "lamp/%s/online", S.id);
  mqtt.publish(t, "0", true);
  mqtt.disconnect();
}

// I miei record, se sono piu' alti di quelli sul broker. Aspetto di averli riletti dopo il collegamento.
static void publishBests() {
  if (gameState() == GameState::Run || millis() - subscribedAt < RETAINED_GRACE_MS) return;
  for (uint8_t i = 0; i < GAME_COUNT; i++) {
    uint16_t b = gameBest((GameId)i);
    if (b <= publishedBest[i]) continue;
    JsonDocument doc;
    doc["name"] = S.name;
    doc["best"] = b;
    char fmt[24];
    snprintf(fmt, sizeof(fmt), "game/%s/%%s", gameRules((GameId)i).key);
    publishJson(fmt, doc);
    publishedBest[i] = b;
  }
}

// ---------- identita' e preferenze ----------

static void loadIdentity() {
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  snprintf(S.id, sizeof(S.id), "%02x%02x%02x", mac[3], mac[4], mac[5]);

  prefs.begin("lamp", false);
  strlcpy(S.name, prefs.getString("name", String("Display ") + S.id).c_str(), sizeof(S.name));
  snprintf(topicBase, sizeof(topicBase), "%s/%s/", TOPIC_ROOT, GROUP);
  strlcpy(S.ssid, prefs.getString("ssid", "").c_str(), sizeof(S.ssid));
}

// ---------- WiFi ----------

static void onWifiEvent(arduino_event_t *e) {
  switch (e->event_id) {
    case ARDUINO_EVENT_WIFI_STA_GOT_IP: evGotIp = true; break;
    case ARDUINO_EVENT_WIFI_STA_DISCONNECTED:
      evReason = e->event_info.wifi_sta_disconnected.reason;
      evDisconnected = true;
      break;
    default: break;
  }
}

static void wifiStart() {
  String pass = prefs.getString("pass", "");
  if (!S.ssid[0]) {
    S.wifi = WifiState::NotConfigured;
    return;
  }
  Serial.printf("WiFi: connessione a \"%s\"...\n", S.ssid);
  WiFi.setAutoReconnect(true);
  S.wifi = WifiState::Connecting;
  S.wifiFailReason = 0;
  WiFi.begin(S.ssid, pass.c_str());
}

static bool isAuthError(uint8_t r) {
  return r == WIFI_REASON_AUTH_FAIL || r == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || r == WIFI_REASON_HANDSHAKE_TIMEOUT ||
         r == WIFI_REASON_NO_AP_FOUND || r == WIFI_REASON_AUTH_EXPIRE;
}

static void wifiLoop() {
  if (evGotIp) {
    evGotIp = false;
    S.wifi = WifiState::Connected;
    S.wifiFailReason = 0;
    everConnected = true;
    Serial.printf("WiFi: connessa, IP %s\n", WiFi.localIP().toString().c_str());
  }
  if (evDisconnected) {
    evDisconnected = false;
    S.wifiFailReason = evReason;
    if (S.wifi == WifiState::NotConfigured) return;
    // credenziali nuove che non hanno mai funzionato + errore di password/rete: le segnalo come sbagliate
    if (!everConnected && isAuthError(evReason)) S.wifi = WifiState::Failed;
    else if (S.wifi != WifiState::Failed) S.wifi = WifiState::Connecting;
  }
}

// ---------- messaggi in arrivo ----------

// Ci siamo toccati quasi insieme: animazione speciale, uguale sui due display.
static void showTogether(const char *name) {
  matrixIncoming(name, true);
  showOverlay(Overlay::Incoming, ANIM_INCOMING_MS, name, 1);
  displayWake();
  bleNotifyIncoming(name, nullptr, nullptr, true);
  Serial.printf("Batti cinque con %s\n", name);
}

static void onMessage(char *topicIn, byte *payload, unsigned int len) {
  size_t baseLen = strlen(topicBase);
  if (strncmp(topicIn, topicBase, baseLen) != 0) return;
  const char *rest = topicIn + baseLen;  // es. "touch/a1b2c3" o "lamp/a1b2c3/info"

  char buf[256];
  len = min<unsigned>(len, sizeof(buf) - 1);
  memcpy(buf, payload, len);
  buf[len] = 0;

  char pid[7] = "";
  char kind[12] = "";
  bool fresh = millis() - subscribedAt > RETAINED_GRACE_MS;

  if (sscanf(rest, "touch/%6[0-9a-f]", pid) == 1) {
    if (strcmp(pid, S.id) == 0 || len == 0) return;  // il mio tocco, o messaggio cancellato
    JsonDocument doc;
    if (deserializeJson(doc, buf)) return;
    Peer *p = peerFind(pid, true);
    if (!p) return;
    if (doc["name"].is<const char *>()) strlcpy(p->name, doc["name"], sizeof(p->name));
    time_t ts = doc["ts"] | 0;
    if (fresh) {
      // tocco in diretta: lo segno con il mio orologio e lampeggio
      p->lastTouch = timeValid() ? time(nullptr) : ts;
      logAdd(false, p->name, p->lastTouch);
      if (togetherReceived(pid, !strcmp(doc["both"] | "", S.id))) {
        showTogether(p->name);
        return;
      }
      matrixIncoming(p->name);
      showOverlay(Overlay::Incoming, ANIM_INCOMING_MS, p->name);
      displayWake();
      bleNotifyIncoming(p->name);  // se l'app e' collegata, fa partire la sua animazione
      Serial.printf("Tocco da %s (%s)\n", p->name, pid);
    } else {
      p->lastTouch = ts;  // tocco vecchio, letto dal retained
    }
    return;
  }

  if (sscanf(rest, "msg/%6[0-9a-f]", pid) == 1) {
    if (strcmp(pid, S.id) == 0 || len == 0 || !fresh) return;  // il mio, cancellato o vecchio
    JsonDocument doc;
    if (deserializeJson(doc, buf)) return;
    char text[MX_TEXT_MAX + 1];  // solo caratteri che il font sa disegnare, max 60 byte
    uint8_t cols[32];
    const char *draw = doc["draw"] | "";
    bool isDraw = matrixParseDrawing(draw, cols);
    if (!matrixCleanText(doc["text"] | "", text, sizeof(text)) && !isDraw) return;
    if (isDraw) strlcpy(text, "(disegno)", sizeof(text));
    Peer *p = peerFind(pid, true);
    const char *fallback = p ? p->name : pid;
    const char *name = doc["name"] | fallback;
    if (p && name != p->name) strlcpy(p->name, name, sizeof(p->name));
    time_t ts = timeValid() ? time(nullptr) : (time_t)(doc["ts"] | 0);
    logAdd(false, name, ts, text);
    if (isDraw) matrixDrawing(name, draw);
    else matrixMessage(name, text);
    showOverlay(Overlay::Message, ANIM_INCOMING_MS + 15000, name, 0, isDraw ? "" : text);
    S.overlayHasDraw = isDraw;
    if (isDraw) memcpy(S.overlayDraw, cols, sizeof(cols));
    displayWake();
    bleNotifyIncoming(name, isDraw ? nullptr : text, isDraw ? draw : nullptr);
    Serial.printf("Messaggio da %s (%s): %s\n", name, pid, text);
    return;
  }

  if (sscanf(rest, "duel/%6[0-9a-f]", pid) == 1) {
    JsonDocument doc;
    if (strcmp(pid, S.id) == 0 || len == 0 || deserializeJson(doc, buf)) return;
    reflexMessage(pid, doc.as<JsonVariantConst>());
    return;
  }

  char gameKey[8] = "";
  if (sscanf(rest, "game/%7[a-z]/%6[0-9a-f]", gameKey, pid) == 2) {
    GameId g;
    if (!gameByKey(gameKey, g)) return;  // un gioco di un firmware piu' nuovo
    JsonDocument doc;
    if (len == 0 || deserializeJson(doc, buf)) return;
    uint16_t best = constrain(doc["best"] | 0, 0, 9999);
    if (strcmp(pid, S.id) == 0) {  // il mio, salvato sul broker: lo ritrovo anche dopo aver cancellato la flash
      publishedBest[(uint8_t)g] = best;
      gameSetBest(g, best);
      return;
    }
    uint16_t before = groupBest(g);
    Peer *p = peerFind(pid, true);
    if (!p) return;
    if (doc["name"].is<const char *>()) strlcpy(p->name, doc["name"], sizeof(p->name));
    p->best[(uint8_t)g] = best;
    if (!fresh || best <= before) return;
    char text[48];  // qualcuno ha appena battuto il record di tutti
    snprintf(text, sizeof(text), g == GameId::Reflex ? "record %s, %u ms!" : "record %s, %u!", gameRules(g).where, gameShown(g, best));
    logAdd(false, p->name, timeValid() ? time(nullptr) : 0, text);
    matrixMessage(p->name, text, 1);
    showOverlay(Overlay::Message, ANIM_INCOMING_MS + 8000, p->name, 0, text);
    S.overlayHasDraw = false;
    displayWake();
    bleNotifyIncoming(p->name, text);
    return;
  }

  if (sscanf(rest, "lamp/%6[0-9a-f]/%11s", pid, kind) == 2) {
    if (strcmp(pid, S.id) == 0) {
      if (strcmp(kind, "set") != 0) return;
      JsonDocument doc;
      if (deserializeJson(doc, buf)) return;
      netSetName(doc["name"] | "");
      return;
    }
    if (strcmp(kind, "online") == 0) {
      Peer *p = peerFind(pid, len > 0);
      if (p) p->online = (len == 1 && buf[0] == '1');
    } else if (strcmp(kind, "info") == 0) {
      JsonDocument doc;
      if (len == 0 || deserializeJson(doc, buf)) return;
      Peer *p = peerFind(pid, true);
      if (p && doc["name"].is<const char *>()) strlcpy(p->name, doc["name"], sizeof(p->name));
      if (p) p->matrix = !strcmp(doc["kind"] | "", "matrix");
    }
  }
}

// ---------- connessione MQTT ----------

static void mqttConnect() {
  char clientId[24], willTopic[96], t[96];
  snprintf(clientId, sizeof(clientId), "lamp-%s", S.id);
  topic(willTopic, sizeof(willTopic), "lamp/%s/online", S.id);

  Serial.printf("MQTT: connessione a %s:%d...\n", MQTT_HOST, MQTT_PORT);
  bool ok = strlen(MQTT_USER)
              ? mqtt.connect(clientId, MQTT_USER, MQTT_PASS, willTopic, 1, true, "0")
              : mqtt.connect(clientId, willTopic, 1, true, "0");
  if (!ok) {
    Serial.printf("MQTT: fallita (stato %d)\n", mqtt.state());
    return;
  }
  Serial.printf("MQTT: connessa, gruppo \"%s\"\n", GROUP);
  mqtt.publish(willTopic, "1", true);
  publishInfo();
  publishStatus();
  publishLog();

  // le altre matrici le ricostruisco dai retained
  S.peerCount = 0;
  topic(t, sizeof(t), "lamp/+/online");
  mqtt.subscribe(t, 1);
  topic(t, sizeof(t), "lamp/+/info");
  mqtt.subscribe(t, 1);
  topic(t, sizeof(t), "touch/+");
  mqtt.subscribe(t, 1);
  topic(t, sizeof(t), "lamp/%s/set", S.id);
  mqtt.subscribe(t, 1);
  topic(t, sizeof(t), "msg/+");
  mqtt.subscribe(t, 1);
  topic(t, sizeof(t), "game/+/+");
  mqtt.subscribe(t, 1);
  topic(t, sizeof(t), "duel/+");
  mqtt.subscribe(t, 1);
  subscribedAt = millis();
}

// ---------- API ----------

void netBegin() {
  loadIdentity();
  Serial.printf("Display %s \"%s\", gruppo \"%s\"\n", S.id, S.name, GROUP);

  mqtt.setServer(MQTT_HOST, MQTT_PORT);
  mqtt.setCallback(onMessage);
  mqtt.setBufferSize(2048);  // il registro con i testi dei messaggi
  mqtt.setKeepAlive(30);
  mqtt.setSocketTimeout(5);
#if MQTT_TLS
  netClient.setCACert(ROOT_CA);
#endif

  WiFi.onEvent(onWifiEvent);
  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);  // le credenziali le salvo io in Preferences
  WiFi.setAutoReconnect(true);
  configTzTime(TIMEZONE, "pool.ntp.org", "time.google.com");
  wifiStart();
}

void netLoop() {
  wifiLoop();
  S.mqtt = mqtt.connected();
  if (S.wifi != WifiState::Connected) return;
  if (!S.mqtt) {
    if (gameBusy()) return;  // il collegamento blocca il loop: aspetto che finisca la partita
    if (millis() - lastMqttTry > 5000 || lastMqttTry == 0) {
      lastMqttTry = millis();
      mqttConnect();
    }
    return;
  }
  mqtt.loop();
  publishBests();
  if (S.logHead != publishedLogHead || S.logCount != publishedLogCount) publishLog();
  if (millis() - lastStatusPub > 5UL * 60 * 1000) publishStatus();
}

bool netSendTouch() {
  if (!mqtt.connected()) return false;
  char t[96], payload[128];
  JsonDocument doc;
  time_t now = timeValid() ? time(nullptr) : 0;
  doc["name"] = S.name;
  doc["ts"] = (long)now;
  char both[7];
  strlcpy(both, togetherWith(), sizeof(both));
  if (both[0]) doc["both"] = both;
  serializeJson(doc, payload, sizeof(payload));
  topic(t, sizeof(t), "touch/%s", S.id);
  if (!mqtt.publish(t, payload, true)) return false;
  logAdd(true, S.name, now);
  togetherSent();
  Peer *p = both[0] ? peerFind(both, false) : nullptr;
  if (p) {
    showTogether(p->name);
  } else {
    matrixSent();
    showOverlay(Overlay::Sent, 1800, nullptr, peersOnline());
    displayWake();
  }
  return true;
}

bool netSendMessage(const char *text, const char *draw) {
  uint8_t cols[32];
  bool isDraw = draw && matrixParseDrawing(draw, cols);
  if (!mqtt.connected() || (!isDraw && (!text || !*text))) return false;
  char t[96], payload[256];
  JsonDocument doc;
  time_t now = timeValid() ? time(nullptr) : 0;
  doc["name"] = S.name;
  if (isDraw) doc["draw"] = draw;
  else doc["text"] = text;
  doc["ts"] = (long)now;
  serializeJson(doc, payload, sizeof(payload));
  topic(t, sizeof(t), "msg/%s", S.id);
  if (!mqtt.publish(t, payload, false)) return false;
  logAdd(true, S.name, now, isDraw ? "(disegno)" : text);
  return true;
}

void netSendDuel(JsonDocument &doc) {
  if (!mqtt.connected()) return;
  char t[96], payload[160];
  doc["name"] = S.name;
  serializeJson(doc, payload, sizeof(payload));
  topic(t, sizeof(t), "duel/%s", S.id);
  mqtt.publish(t, payload, false);
}

void netSaveWifi(const char *ssid, const char *pass) {
  Serial.printf("WiFi: salvate le credenziali per \"%s\"\n", ssid);
  goOffline();
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass ? pass : "");
  strlcpy(S.ssid, ssid, sizeof(S.ssid));
}

void netForgetWifi() {
  Serial.println("WiFi: credenziali cancellate");
  goOffline();
  WiFi.disconnect(false, true);
  prefs.remove("ssid");
  prefs.remove("pass");
  S.ssid[0] = 0;
  S.wifi = WifiState::NotConfigured;
}

void netSetName(const char *name) {
  if (!name || !*name || strcmp(name, S.name) == 0) return;
  strlcpy(S.name, name, sizeof(S.name));
  prefs.putString("name", S.name);
  if (mqtt.connected()) publishInfo();
}

void netResetWifi() { netForgetWifi(); }

// La scansione delle reti non funziona mentre il WiFi sta tentando di collegarsi:
// la fermo prima e la riprendo dopo.
void netPauseWifi() {
  if (S.wifi == WifiState::Connecting || S.wifi == WifiState::Failed) WiFi.disconnect(false, false);
}
void netResumeWifi() {
  if ((S.wifi == WifiState::Connecting || S.wifi == WifiState::Failed) && S.ssid[0]) wifiStart();
}
