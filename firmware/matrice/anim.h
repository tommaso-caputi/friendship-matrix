#pragma once
#include <Adafruit_GFX.h>

// Animazione "segnale ricevuto" sul display 128x64.
// t = millisecondi dall'arrivo del segnale, name = chi l'ha mandato.
void drawIncoming(Adafruit_GFX &g, uint32_t t, const char *name, const char *caption = "ti pensa");

#define ANIM_INCOMING_MS 5000  // durata totale (uguale al lampeggio della luce)
