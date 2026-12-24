#include "weather.h"
#include "state.h"
#include <HTTPClient.h>
#include <WiFi.h>
#include <Preferences.h>

static const uint32_t REFRESH_MS = 15UL * 60 * 1000;  // ogni 15 minuti
static const uint32_t RETRY_MS = 60UL * 1000;         // se la richiesta fallisce, riprovo dopo 1 minuto
static const uint32_t STALE_MS = 3UL * 3600 * 1000;   // dopo 3 ore senza aggiornamenti il dato non vale piu'

static Preferences prefs;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;  // dati condivisi tra il task e il loop

static float lat = 0, lon = 0;
static char place[32] = "";
static bool hasPlace = false;
static volatile bool refreshNow = true;

static Weather data = {};
static uint32_t dataMillis = 0;  // millis() dell'ultima lettura

static bool fetch(float la, float lo, Weather &out) {
  char url[200];
  snprintf(url, sizeof(url),
           "http://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f&current=temperature_2m,weather_code,is_day",
           la, lo);
  HTTPClient http;
  http.setTimeout(8000);
  if (!http.begin(url)) return false;
  int status = http.GET();
  if (status != 200) {
    Serial.printf("Meteo: HTTP %d\n", status);
    http.end();
    return false;
  }
  JsonDocument filter;
  filter["current"]["temperature_2m"] = true;
  filter["current"]["weather_code"] = true;
  filter["current"]["is_day"] = true;
  JsonDocument doc;
  // getString() e non getStream(): la risposta arriva "chunked" e il flusso grezzo contiene anche le lunghezze dei pezzi
  DeserializationError err = deserializeJson(doc, http.getString(), DeserializationOption::Filter(filter));
  http.end();
  if (err || !doc["current"]["temperature_2m"].is<float>()) {
    Serial.printf("Meteo: risposta non valida (%s)\n", err.c_str());
    return false;
  }
  out.temp = lroundf(doc["current"]["temperature_2m"].as<float>());
  out.code = doc["current"]["weather_code"] | 0;
  out.day = (doc["current"]["is_day"] | 1) == 1;
  out.at = timeValid() ? time(nullptr) : 0;
  out.valid = true;
  return true;
}

static void task(void *) {
  uint32_t last = 0;
  bool ok = false;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(1000));
    if (!hasPlace || WiFi.status() != WL_CONNECTED) continue;
    uint32_t wait = ok ? REFRESH_MS : RETRY_MS;
    if (!refreshNow && last && millis() - last < wait) continue;
    refreshNow = false;
    last = millis();

    portENTER_CRITICAL(&lock);
    float la = lat, lo = lon;
    portEXIT_CRITICAL(&lock);
    Weather w = {};
    ok = fetch(la, lo, w);
    if (!ok) continue;
    if (refreshNow) continue;  // la localita' e' cambiata durante la richiesta: il dato e' vecchio
    portENTER_CRITICAL(&lock);
    data = w;
    dataMillis = millis();
    portEXIT_CRITICAL(&lock);
    Serial.printf("Meteo %s: %d gradi, codice %d, %s\n", place, w.temp, w.code, w.day ? "giorno" : "notte");
  }
}

void weatherBegin() {
  prefs.begin("weather", false);
  hasPlace = prefs.isKey("lat");
  lat = prefs.getFloat("lat", 0);
  lon = prefs.getFloat("lon", 0);
  strlcpy(place, prefs.getString("place", "").c_str(), sizeof(place));
  xTaskCreate(task, "meteo", 8192, nullptr, 1, nullptr);
}

Weather weatherNow() {
  portENTER_CRITICAL(&lock);
  Weather w = data;
  uint32_t at = dataMillis;
  portEXIT_CRITICAL(&lock);
  if (w.valid && millis() - at > STALE_MS) w.valid = false;
  return w;
}

bool weatherHasPlace() { return hasPlace; }

void weatherConfigure(JsonVariantConst c) {
  if (!c["lat"].is<float>() || !c["lon"].is<float>()) return;
  float la = constrain(c["lat"].as<float>(), -90.0f, 90.0f);
  float lo = constrain(c["lon"].as<float>(), -180.0f, 180.0f);
  portENTER_CRITICAL(&lock);
  lat = la;
  lon = lo;
  data.valid = false;  // il dato della citta' di prima non vale piu'
  portEXIT_CRITICAL(&lock);
  strlcpy(place, c["place"] | "", sizeof(place));
  hasPlace = true;
  refreshNow = true;
  prefs.putFloat("lat", lat);
  prefs.putFloat("lon", lon);
  prefs.putString("place", place);
}

void weatherToJson(JsonObject o) {
  if (!hasPlace) return;
  o["place"] = place;
  o["lat"] = serialized(String(lat, 4));
  o["lon"] = serialized(String(lon, 4));
  Weather w = weatherNow();
  if (!w.valid) return;
  o["t"] = w.temp;
  o["c"] = w.code;
  o["day"] = w.day;
  if (w.at) o["ts"] = (long)w.at;
}
