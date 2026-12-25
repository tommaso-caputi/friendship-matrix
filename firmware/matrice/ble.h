#pragma once
#include "state.h"

/*
  Bluetooth: l'app (Web Bluetooth, es. Bluefy su iPhone) parla con la matrice con righe JSON.

  app -> matrice (write su RX):
    {"cmd":"status"}                      chiede lo stato
    {"cmd":"scan"}                        cerca le reti WiFi
    {"cmd":"wifi","ssid":"..","pass":".."}  salva il WiFi e riavvia la matrice
    {"cmd":"config","name":".."}          cambia il nome
    {"cmd":"touch"}                       manda un segnale come se avessi toccato la matrice
    {"cmd":"log"}                         chiede il registro
    {"cmd":"msg","text":".."}             manda il testo a tutte le altre matrici (max 60 byte, "<3" = cuore)
    {"cmd":"msg","draw":"<64 hex>"}       ... oppure un disegno 32x8
    {"cmd":"matrix","mode":"clock|text|draw|off","text":"..","draw":"<64 hex>","bright":0-15,"speed":1-5}
                                          matrice: cambia solo i campi presenti ("<3" nel testo = cuore)
    {"cmd":"matrix","night":{"on":true,"from":1380,"to":420,"off":false}}
                                          modalita' notte: minuti da mezzanotte; off = LED spenti invece che al minimo
    {"cmd":"game","do":"start","id":"dino|tower|flappy"}   prepara un gioco
    {"cmd":"game","do":"jump|stop"}       jump = tocco sul cuore (parte, gioca, rigioca)
    {"cmd":"timer","do":"start","kind":"timer","min":10}                        timer (1-180 minuti)
    {"cmd":"timer","do":"start","kind":"pomo","work":25,"rest":5,"rounds":4}    pomodoro (1-8 cicli)
    {"cmd":"timer","do":"pause|resume|stop|show"}     show = rimostralo sulla matrice

  matrice -> app (notify su TX, ogni messaggio termina con '\n' e puo' arrivare a pezzi):
    {"t":"status","id","name","wifi":"none|connecting|ok|fail","ssid","rssi","ip","reason","mqtt","peers","clock",
     "matrices":2,                        altre matrici online (quelle che ricevono i messaggi)
     "online":["Marco","Giulia"],         nomi di chi e' online adesso (finche' non arriva il nome: l'id)
     "mx":{"mode":"clock|text|draw|off","text","draw","bright","speed",
           "timer":{"state":"idle|run|pause|done","kind":"timer|pomo","rest":false,"round":1,"rounds":4,
                    "total":1500000,"left":1432100,"shown":true},
           "night":{"on","from","to","off","now":true,"blank":false},
           "games":{"id":"dino","state":"idle|ready|run|over","score":12,
                    "best":{"dino":42,"tower":9,"flappy":0},"others":[{"n":"Marco","dino":57}]}}}
                                          durante la corsa lo stato non arriva, solo "run" alla partenza
                                             now = siamo nella fascia, blank = LED spenti
                                          total e left in ms; left solo con run/pause, vale nel momento dell'invio
    {"t":"run"}                           la partita e' iniziata
    {"t":"scan","nets":[{"s":"Casa","r":-52,"l":true}, ...]}
    {"t":"log","items":[{"d":"in|out","n":"Marco","ts":1765100000,"m":"testo"}, ...]}   "m" solo per i messaggi
    {"t":"sent","ok":true}
    {"t":"msgsent","ok":true}             risposta a "msg"
    {"t":"saved"}                         WiFi salvato: la matrice si riavvia tra un attimo
    {"t":"incoming","n":"Marco"}          la matrice ha appena ricevuto un segnale (l'app mostra l'animazione)
    {"t":"incoming","n":"Marco","m":".."}   ... o un messaggio
    {"t":"incoming","n":"Marco","d":"<64 hex>"}   ... o un disegno
    {"t":"incoming","n":"Marco","b":true}   ... o un batti cinque
*/

void bleBegin();
void bleLoop();
void bleNotifyIncoming(const char *name, const char *text = nullptr, const char *draw = nullptr, bool together = false);  // avvisa l'app: segnale, messaggio o disegno
