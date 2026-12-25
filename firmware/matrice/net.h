#pragma once
#include "state.h"
#include <ArduinoJson.h>

void netBegin();                                   // identita', WiFi salvato, MQTT
void netLoop();                                    // nel loop: mantiene WiFi + MQTT
bool netSendTouch();                               // pubblica un tocco e lo conferma su matrice e OLED; false se non connessa
bool netSendMessage(const char *text, const char *draw = nullptr);  // testo o disegno (64 cifre hex) a tutte le altre matrici; false se non connessa
void netSendDuel(JsonDocument &doc);                // messaggio della sfida ai riflessi (reflex.h); aggiunge il mio nome
void netSaveWifi(const char *ssid, const char *pass); // salva le credenziali (si usano al prossimo avvio)
void netForgetWifi();                              // cancella le credenziali
void netResetWifi();                               // = netForgetWifi (tasto premuto 10 s)
void netSetName(const char *name);                 // nuovo nome della matrice
void netPauseWifi();                               // prima di una scansione
void netResumeWifi();                              // dopo la scansione
void netLogToJson(JsonArray items, uint8_t max);
