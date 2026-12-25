# Friendship matrix

Scatoline con una **matrice LED** 32x8 (MAX7219) davanti e, sopra, un **OLED** con le informazioni e un cuore da toccare (TTP223).
Tocchi il cuore sulla tua e sulle altre il cuore batte e scorre il tuo nome. Il resto del tempo fanno da orologio o mostrano un testo scelto dall'app.
Regalo di Natale 2026.

È il progetto **fratello di friendship-lamp** (le lampade): il firmware e l'app sono partiti dalla stessa base.
**Parla con le lampade**: stesso broker, stesso gruppo e stesso protocollo MQTT, quindi un tocco su una matrice arriva anche
alle lampade e viceversa. Il Bluetooth invece è separato (UUID diversi): l'app delle matrici vede solo le matrici.

Custodia stampata in 3D, collegamenti e montaggio: **[hardware/matrice.md](hardware/matrice.md)**.

| Gesto | Effetto |
|---|---|
| Tocco breve | Segnale a tutte le altre del gruppo (durante l'avviso del timer: toglie solo l'avviso) |
| Tocco lungo (~1 s) | Spegne/riaccende la matrice |
| Tieni premuto 10 s | Cancella il WiFi (poi si riconfigura dall'app) |

Quando arriva un segnale la **matrice** fa lampeggiare una cornice, fa battere un cuore e poi scorre "Tommaso ti pensa ♥";
l'**OLED** fa un'animazione (cuore che batte, poi il nome) e, se l'app è collegata, la fa anche l'app.
**Batti cinque**: se rispondi a un segnale entro 10 secondi, su tutti e due i display due mani si battono il cinque e scorre "Cinque, Tommaso!".
Il resto del tempo la matrice mostra l'**orologio**, il **meteo** (icona + temperatura della città scelta nell'app, da [Open-Meteo](https://open-meteo.com), aggiornato ogni 15 minuti, volendo alternato all'orologio), un **testo**, un **disegno** o resta spenta.
Il display mostra: nome della matrice, l'icona del **Bluetooth** (con una piccola x se l'app non è collegata) e quella del **WiFi** (archi = segnale, barrata = non connessa, archi che si accendono in sequenza = si sta connettendo), quante altre matrici sono online, chi ti ha toccato per ultimo e quanto tempo fa.
La matrice ricorda gli ultimi 20 segnali (inviati e ricevuti): l'app li legge via Bluetooth.

Dopo 15 minuti senza eventi l'OLED si spegne (`OLED_OFF_MS` in `config.h`); si riaccende al tocco o quando arriva qualcosa. La matrice resta accesa.
Con l'OLED spento il primo tocco breve lo riaccende soltanto; da acceso ne basta uno per mandare il segnale.

## Collegamenti

| | ESP32-C3 Super Mini |
|---|---|
| OLED SDA | 6 |
| OLED SCL | 7 |
| TTP223 I/O | 5 |
| Matrice DIN | 10 |
| Matrice CS | 3 |
| Matrice CLK | 4 |

OLED e TTP223: VCC → 3V3, GND → GND. Matrice: VCC → **3V3** (non 5V: i livelli logici del C3 sono a 3,3 V), GND → GND. Dettagli in `hardware/matrice.md`.

## Caricare il firmware (Arduino IDE)

1. Librerie: Adafruit SSD1306, Adafruit GFX, **MD_Parola**, **MD_MAX72XX**, PubSubClient, ArduinoJson.
2. Apri `firmware/matrice/matrice.ino`.
3. **Tools → Partition Scheme → "Huge APP (3MB No OTA/1MB SPIFFS)"** (Bluetooth + WiFi non stanno nella partizione standard).
4. Carica su ogni scheda.

## Configurare il WiFi (dall'app, via Bluetooth)

1. Al primo avvio il display mostra `Configura il WiFi` e il nome Bluetooth `Display xxxxxx`.
2. Apri l'app (su iPhone **dentro Bluefy**, su Mac/Android con Chrome) → scheda **Bluetooth** → *Collegati alla matrice*.
3. *Impostazioni WiFi* → rete e password → *Salva e riavvia la matrice*. La matrice si riavvia e l'app si ricollega da sola mostrando se il WiFi funziona.

L'app è pubblicata su **https://tommaso-caputi.github.io/friendship-matrix/** (su iPhone dentro **Bluefy**, su Mac/Android con Chrome).
Per provarla in locale: `cd app && npm run dev` e Chrome.
Il Web Bluetooth funziona solo su pagine **https** (o `localhost` sul Mac): un indirizzo `http://192.168…` dall'iPhone non va.
Dopo una modifica all'app: `cd app && npm run deploy` (compila e pubblica sul branch `gh-pages`, online in ~1 minuto).

## Provare con una sola scheda

Serve collegarsi allo **stesso broker** della scheda, con host, utente e password di `firmware/matrice/secrets.h`.

Il modo più semplice è la matrice finta (Invio = tocco, testo + Invio = messaggio, `/cuori` = disegno di prova;
mostra anche i messaggi e i disegni che le arrivano):

```bash
cd app
npm run fake-lamp -- --name Prova --broker wss://<MQTT_HOST>:8084/mqtt --user <MQTT_USER> --pass '<MQTT_PASS>'
```

Oppure un client MQTT come [MQTTX](https://mqttx.app): host `MQTT_HOST`, porta 8883 con TLS, utente e password. Poi:
- iscriviti a `fl1/gruppo_di_prova/#` per vedere tutto quello che succede;
- pubblica su `fl1/gruppo_di_prova/touch/abcdef` (non retained) il messaggio `{"name":"Prova","ts":0}` → parte l'animazione del segnale;
- pubblica su `fl1/gruppo_di_prova/msg/abcdef` (non retained) `{"name":"Prova","text":"Ciao <3","ts":0}` → arriva un messaggio.

Attenzione: il gruppo è quello dei display veri, quindi le prove arrivano a tutti quelli accesi.

Senza `secrets.h` il firmware usa il broker pubblico `broker.hivemq.com`, e in quel caso alla matrice finta basta `--name`.

## Web app (`app/`)

L'app parla con la matrice **solo via Bluetooth**:

1. **Collegati alla matrice**: in alto a destra l'icona del Bluetooth diventa blu quando è collegata; toccandola,
   dopo una conferma, l'app si scollega (se è scollegata, toccandola si ricollega).
   Accanto c'è l'icona del **WiFi** con il nome della rete (verde = connessa, gialla = si sta connettendo,
   rossa = errore, grigia barrata = non configurato). È solo un indicatore: dall'app non ci si può scollegare dal WiFi.
   La **rotellina** apre le impostazioni (nome della matrice e WiFi).
   Il **punto interrogativo** (sempre visibile, anche prima di collegarsi) apre la guida *Come si usa*:
   prima del collegamento spiega come collegarsi e quale browser usare, dopo spiega icone, cuore, modalità e gesti.
   Sotto: il **cuore** per mandare un segnale alle altre matrici (serve che la matrice sia online) e il
   **registro** degli ultimi segnali inviati e ricevuti.
   Quando la matrice collegata riceve un segnale, l'app mostra un'**animazione** di 5 s (si chiude anche toccandola).
   **Nome della matrice**: rotellina → *Impostazioni* → sezione *Nome della matrice* → *Salva*. Lo vedono il display
   e le altre matrici ("Tommaso ti pensa"); max 10 lettere, senza accenti (il font del display non li ha).
2. **Matrice**: anteprima dal vivo (stesso font della matrice vera) e scelta tra **Orologio**, **Testo**, **Disegno** e **Spenta**.
   **Disegno**: la griglia 32x8 diventa un editor; si tocca o si trascina il dito sui LED per accenderli (con la **Gomma** si spengono),
   la propria matrice si aggiorna mentre si disegna e il disegno resta salvato. *Cancella*, *Inverti* e
   **Invia alle altre matrici**: sulle altre parte il segnale, scorre "Tommaso:" e poi il disegno resta acceso 10 s
   (sull'OLED il disegno ingrandito).
   Nel testo si possono usare le lettere accentate e `<3` per un cuore; l'app dice se ci sta (resta fisso) o scorre.
   Cursori per luminosità e velocità di scorrimento. Le impostazioni restano salvate nella matrice.
   In **Testo**, oltre a *Mostra* (sulla propria matrice), **Invia alle altre matrici** manda il testo (max 60 caratteri,
   `<3` = cuore) a **tutte** le altre matrici online del gruppo: sulla loro matrice parte l'animazione del segnale, poi scorre "Tommaso: testo" 3 volte e tornano a
   quello che mostravano; l'OLED mostra "Da Tommaso:" e il testo, l'app collegata a quella matrice lo fa vedere a schermo intero.
   Le lampade non lo ricevono. Chi è spento in quel momento non lo riceve (non viene salvato). Resta nel registro.
   **Timer**: conto alla rovescia (1-180 minuti) o **pomodoro** (lavoro, pausa, cicli). Copre la modalità scelta e alla fine
   il display torna a quella; scegliendo un'altra modalità continua di nascosto. Lo tiene il display (`firmware/matrice/timer.cpp`):
   funziona anche senza internet e con l'app chiusa, ma si perde se si riavvia. L'avviso è solo visivo (30 s, 6 s tra lavoro e pausa).
   **Modalità notte**: in una fascia oraria i LED vanno al minimo oppure si spengono (`firmware/matrice/night.cpp`). Segnali, messaggi
   e timer si vedono lo stesso, al minimo. Anche l'OLED si abbassa; con "LED spenti" si spegne dopo 15 s e si riaccende al tocco o
   a un segnale. Con i LED spenti il tocco lungo li riaccende fino a fine notte. Serve l'ora da internet.
   **Gioca** (scheda a parte): **dinosauro**, **torre**, **flappy** e **riflessi** (regole in `firmware/matrice/dino.cpp`, `tower.cpp`, `flappy.cpp`, `reflex.cpp`, parte comune
   in `game.cpp`). Si lanciano dall'app, si gioca toccando il cuore o con il tasto grande dell'app, si esce tenendo premuto il cuore 1,5 s.
   Durante la partita il tocco non manda segnali; quelli in arrivo si vedono appena finita.
   Ogni display pubblica i propri record e chi batte quello di tutti viene annunciato sugli altri.
   **Riflessi** è una sfida tra due display: chi lo lancia invita tutti, il primo che tocca il cuore accetta (chi ha lanciato può toccare
   per giocare da solo). La matrice si accende a sorpresa, chi tocca prima vince il round; si arriva a 3. Toccare prima della luce = round perso.
   Ogni display misura il proprio tempo, quindi il ritardo di internet non conta. Il record è il tempo migliore.
3. Il riquadro WiFi dice se la matrice è connessa (rete, segnale, IP), si sta connettendo o non ci riesce (e perché).
4. **Impostazioni WiFi**: nome della rete (scritto o scelto con *Cerca le reti vicine alla matrice*) e password →
   **Salva e riavvia la matrice**. La matrice salva, si riavvia e si collega al WiFi; l'app si ricollega da sola
   e mostra il nuovo stato.
5. **Collegamento automatico**: l'app ricorda l'ultima matrice; alla riapertura la cerca da sola per ~8 s e,
   se non la trova, mostra il pulsante *Collegati alla matrice* (la finestra di scelta del browser si apre solo con un tocco).
   Serve `navigator.bluetooth.getDevices()`: in Chrome per Mac, se non si ricollega da solo, attiva
   `chrome://flags/#enable-web-bluetooth-new-permissions-backend` e riavvia Chrome. Se il browser non lo supporta,
   si torna semplicemente al pulsante.

```bash
cd app
npm install
npm run dev -- --host        # poi apri http://<ip-del-mac>:5173 dall'iPhone (stessa rete WiFi)
npm run fake-lamp -- --name Marco                     # matrice finta (broker privato: vedi "Provare con una sola scheda")
npm run build                # sito statico in app/dist
npm run deploy               # compila e pubblica su GitHub Pages
```

La matrice finta usa l'indirizzo **WebSocket** del broker: `wss://<deployment>.emqxsl.com:8084/mqtt` per EMQX Serverless,
`wss://broker.hivemq.com:8884/mqtt` (predefinito) per quello pubblico di prova.

## Da fare

Funzioni da aggiungere all'app:

- [x] **Inviare il testo alle altre matrici**: sezione *Scrivi alle altre matrici* dell'app (vedi sotto).
- [x] **Disegnare**: modalità *Disegno* della matrice (vedi sotto).

## Protocollo MQTT (v1)

`<g>` = gruppo, fisso a `gruppo_di_prova` (`GROUP` in `config.h`), `<id>` = ultimi 3 byte del MAC (es. `a1b2c3`).

| Topic | Retained | Contenuto |
|---|---|---|
| `fl1/<g>/lamp/<id>/online` | sì | `"1"` / `"0"` (lo `"0"` lo pubblica il broker se la matrice sparisce) |
| `fl1/<g>/lamp/<id>/info` | sì | `{"name":"Tommaso"}` |
| `fl1/<g>/lamp/<id>/status` | sì | `{"ssid":"Casa","rssi":-60,"ip":"192.168.1.20"}` |
| `fl1/<g>/lamp/<id>/log` | sì | `{"items":[{"d":"in","n":"Marco","ts":1765100000}, ...]}` (ultimi 10, più recente prima) |
| `fl1/<g>/touch/<id>` | sì | `{"name":"Tommaso","ts":1765100000}`; con `"both":"<id>"` è la risposta al tocco di quel display (batti cinque) |
| `fl1/<g>/game/<gioco>/<id>` | sì | `{"name":"Tommaso","best":42}`: record di ogni display a un gioco (`dino`, `tower`, `flappy`, `reflex` = 1000 - ms); quello del gruppo è il più alto |
| `fl1/<g>/duel/<id>` | no | sfida ai riflessi: `{"do":"invite","name":"Tommaso"}`, poi `join`, `go`, `time`, `bye`, `cancel` (dettagli in `reflex.h`) |
| `fl1/<g>/lamp/<id>/set` | no | `{"name":".."}`: cambia nome |
| `fl1/<g>/msg/<id>` | no | `{"name":"Tommaso","text":"Buon Natale <3","ts":1765100000}`: messaggio a tutte le matrici (le lampade non lo ascoltano); con `"draw":"<64 cifre hex>"` al posto di `text` è un disegno 32x8 (32 colonne da 8 bit, colonna 0 a sinistra, bit 0 in alto) |

In `info` le matrici aggiungono `"kind":"matrix"` (le lampade no): così si sa quante matrici possono ricevere i messaggi.
Nel `log` i messaggi hanno anche `"m":"testo"`.

Matrici e lampade stanno tutte nello stesso gruppo (si parlano); per cambiarlo si modifica `GROUP` nel firmware (e `group` in `app/tools/fake-lamp.mjs` per la matrice finta).

## Protocollo Bluetooth

Servizio `c21f0001-1178-41ee-8f59-90e32e113b7e`; l'app scrive comandi JSON su `…0002` e riceve righe JSON
(terminate da `\n`, anche a pezzi) come notifiche su `…0003`. Comandi: `status`, `scan`, `wifi`,
`config`, `touch`, `msg` (messaggio o disegno alle altre matrici), `log`, `game` (giochi), `timer` (timer e pomodoro), `matrix` (modalità, disegno, testo, luminosità, velocità: lo stato della matrice torna nel campo `mx` dello stato). Quando la matrice riceve un segnale manda all'app `{"t":"incoming","n":"Marco"}`
e l'app mostra un'animazione a schermo intero (cuore che batte, poi il nome). Dettagli in `firmware/matrice/ble.h`.

## Passare al broker privato (prima di regalarla)

1. Crea un deployment **Serverless** gratuito su [EMQX Cloud](https://cloud.emqx.com) (Spend Limit a 0) e un utente in *Authentication*.
   (HiveMQ Cloud Serverless, il piano gratuito di HiveMQ, chiude il 31/12/2026.)
2. Copia `secrets.example.h` in `secrets.h` e inserisci host, utente e password (`secrets.h` non va condiviso né messo su GitHub).
3. Ricompila: la connessione passa in TLS automaticamente.
