#pragma once
// =====================================================================
//  Configurazione della matrice. Le credenziali del broker vanno in
//  secrets.h (copia secrets.example.h), che non va condiviso.
// =====================================================================

// ---------- Pin, in base alla scheda scelta in Arduino IDE ----------
// Matrice MAX7219: VCC al 3V3 (non 5V, vedi hardware/matrice.md), GND, DIN/CLK/CS sui pin qui sotto.
#if CONFIG_IDF_TARGET_ESP32C3  // ESP32-C3 Super Mini (quella della custodia)
#define PIN_SDA 6
#define PIN_SCL 7
#define PIN_TOUCH 5
#define MX_PIN_DIN 10
#define MX_PIN_CLK 4
#define MX_PIN_CS 3
#elif CONFIG_IDF_TARGET_ESP32S3  // ESP32-S3 DevKit (N16R8)
#define PIN_SDA 8
#define PIN_SCL 9
#define PIN_TOUCH 4
#define MX_PIN_DIN 11
#define MX_PIN_CLK 12
#define MX_PIN_CS 10
#else  // ESP32 classico (DevKit WROOM-32)
#define PIN_SDA 21
#define PIN_SCL 22
#define PIN_TOUCH 4
#define MX_PIN_DIN 23
#define MX_PIN_CLK 18
#define MX_PIN_CS 5
#endif

// ---------- Matrice ----------
// Modulo "4 in 1" rosso: di solito e' FC16_HW. Se il testo esce a specchio, sottosopra o a pezzi,
// prova GENERIC_HW, PAROLA_HW o ICSTATION_HW.
#define MX_HW_TYPE MD_MAX72XX::FC16_HW
#define MX_DEVICES 4    // moduli 8x8 in fila
#define MX_FLIP 1       // 1 = matrice montata capovolta nella custodia: ruota tutto di 180 gradi
#define MX_TEXT_MAX 60  // lunghezza massima del testo scelto dall'app

// ---------- Comportamento ----------
#define TAP_MAX_MS 600                    // tocco breve  -> "ti penso" alle altre matrici
#define DESK_MAX_MS 3000                  // tocco lungo  -> spegne/riaccende la matrice
#define GAME_EXIT_MS 1500                 // tieni premuto mentre giochi -> esce dal gioco
#define OLED_OFF_MS (15UL * 60 * 1000)    // dopo 15 min senza eventi spegne l'OLED (tocco o segnale lo riaccendono)
#define RESET_MS 10000                    // tieni premuto 10 s -> cancella il WiFi

// ---------- Bluetooth (configurazione dall'app) ----------
#define BLE_SERVICE_UUID "c21f0001-1178-41ee-8f59-90e32e113b7e"
#define BLE_RX_UUID "c21f0002-1178-41ee-8f59-90e32e113b7e"  // app -> matrice (write)
#define BLE_TX_UUID "c21f0003-1178-41ee-8f59-90e32e113b7e"  // matrice -> app (notify)

// ---------- Rete ----------
#define TOPIC_ROOT "fl1"                       // prefisso di tutti i topic MQTT (versione protocollo 1)
#define GROUP "gruppo_di_prova"                // tutte le matrici stanno in questo gruppo
#define TIMEZONE "CET-1CEST,M3.5.0,M10.5.0/3"  // Italia, con ora legale
#define MAX_PEERS 16                           // matrici massime nello stesso gruppo
#define LOG_SIZE 20                            // segnali ricordati nel registro

#if __has_include("secrets.h")
#include "secrets.h"
#else
// Broker pubblico di prova: chiunque conosca il nome del gruppo vede i tocchi.
// Va bene per i test, poi passa a un broker privato con secrets.h.
#define MQTT_HOST "broker.hivemq.com"
#define MQTT_PORT 1883
#define MQTT_TLS 0
#define MQTT_USER ""
#define MQTT_PASS ""
#endif
