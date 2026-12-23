# Friendship matrix: hardware

Una scatolina stampata in 3D con
- **davanti**: matrice MAX7219 "4 in 1" rossa (32x8 pixel, LED su zoccoli e MAX7219 sotto, 132 x 32 x 13 mm misurata, PCB da 1 mm, pin d'ingresso 7 mm su un lato) con i **LED a filo** della faccia davanti:
  si cala dall'alto in un incastro (dente nella fessura tra LED e scheda, gradino sotto, fermi ai lati) e la **barra davanti del coperchio** la chiude sopra;
- **sopra**: l'OLED 0,96" (SSD1306, scheda 26 x 26) con le informazioni
  e un **cuore inciso**: sotto c'è il TTP223 (modulo HW-763 da 14 x 11 x 1 mm), si tocca il cuore.
  Tutti e due entrano **a scatto** in una staffa (ripiani sotto la scheda, linguette con dentino sopra); la staffa poi si avvita
  sotto il coperchio (due colonnine, 2 viti M3 x 6 o x 8) e preme il componente contro la plastica;
- **dietro**: la USB-C dell'ESP32-C3 Super Mini (alimenta tutto).

Misure esterne: **164,8 x 51,3 x 40,8 mm**. STL definitivi in `custodia/`, render e video del montaggio in `render/`.

![montata](render/assemblato_fronte.png)
![retro](render/assemblato_retro.png)
![esploso](render/esploso.png)
![interno](render/interno.png)
![sotto il coperchio](render/coperchio_sotto.png)

## Cosa fa

| | |
|---|---|
| Uso normale | La matrice mostra l'**orologio** (preso da internet, i due punti lampeggiano), un **testo** scelto dall'app (fisso se ci sta, altrimenti scorre) oppure è **spenta**. Luminosità e velocità dall'app. |
| Arriva un segnale | Sempre, anche a matrice spenta: cornice che lampeggia, **cuore che batte**, poi scorre "**Tommaso ti pensa ♥**". L'OLED fa la sua animazione, l'app (se collegata) la sua. Poi si torna all'orologio o al testo. |
| Tocco breve sul cuore | Segnale a tutti gli amici del gruppo, matrici e lampade (sulla matrice: due battiti di conferma) |
| Tocco lungo (~1 s) | Spegne / riaccende la matrice |
| 10 s | Cancella il WiFi |

## Collegamenti (ESP32-C3 Super Mini)

| Componente | Pin | ESP32-C3 |
|---|---|---|
| Matrice | VCC | **3V3** (non 5V: vedi sotto) |
| | GND | GND |
| | DIN | 10 |
| | CS | 3 |
| | CLK | 4 |
| OLED | VCC / GND | 3V3 / GND |
| | SDA / SCL | 6 / 7 |
| TTP223 | VCC / GND | 3V3 / GND |
| | I/O | 5 |

- Un **condensatore elettrolitico da 220–470 µF** (li hai) tra VCC e GND della matrice, vicino al connettore: assorbe i picchi quando si accende tutta.
- **Matrice sul 3V3** (scelta definitiva): con VCC a 5 V il primo modulo funziona ma gli altri tre restano accesi
  a tutta luminosità e non rispondono, perché CLK e CS a 3,3 V non bastano al MAX7219 a 5 V (provato il 9/12/2026).
  A 3,3 V va tutto, nessun riavvio nelle prove. Il regolatore del C3 alimenta così matrice + WiFi: tieni la luminosità
  bassa/media; se il C3 si riavvia quando la matrice è molto accesa, abbassa la luminosità (oppure, in alternativa,
  diodo 1N4007/1N5408 in serie dal 5V, striscia verso la matrice, ~4,3 V).
- **Debug**: `firmware/debug_matrice/debug_matrice.ino` prova solo la matrice (LED, ordine dei moduli, orientamento, tipo di modulo, alimentazione): menu nel Monitor seriale (1 tutti accesi, 2 tutti spenti, 3–8 test, 9 reinizializza).
- Consumo: con luminosità bassa/media e testo, 100–300 mA. Va bene qualsiasi caricatore USB.
- **Matrice capovolta**: nella custodia la matrice è montata girata di 180°, e il firmware la ruota (`MX_FLIP 1` in
  `config.h`). Se la monti dritta (per esempio sul tavolo per le prove), metti `MX_FLIP 0`.
- Se il testo esce a specchio, sottosopra o mescolato tra i moduli (con `MX_FLIP` giusto): in `config.h` cambia `MX_HW_TYPE`
  (`FC16_HW` → `GENERIC_HW`, `PAROLA_HW` o `ICSTATION_HW`).

## Stampa

Gli STL in `custodia/` sono le **versioni definitive** (provate stampate, già orientati per la stampa). Si modificano
direttamente gli STL: lo script `custodia.py` non c'è più.

| Pezzo | Come | Note |
|---|---|---|
| `corpo.stl` | fondo sul piatto, **senza supporti** | colore libero. La finestra resta aperta in alto: la barra superiore è sul coperchio. Dentro: culla del C3 e foro USB-C sul retro, in basso. |
| `coperchio.stl` | già girato (faccia superiore sul piatto), **senza supporti** | colore libero. La faccia sul piatto è quella che si vede: su piatto liscio/testurizzato viene pulita. |
| `staffa_oled.stl`, `staffa_touch.stl` | base sul piatto, linguette in su, **senza supporti** | meglio **PETG** se ce l'hai (le linguette flettono meglio), va bene anche il PLA. |

Impostazioni: layer 0,2 mm, 3 perimetri, riempimento 15–20 %.
Viteria: **4 viti M3 x 8 a testa svasata** per il coperchio (fori davanti profondi 8,5 mm) + **4 viti M3 x 6 (o x 8) a testa bombata** per le staffe.
Opzionale: 4 gommini adesivi da 8 mm sotto (ci sono gli incavi).

Render dei pezzi e sezioni degli incastri: `render/pezzo_*.png`, `render/sezione_*.png`. Gli script che li rigenerano dagli STL
sono in `render/script` (vedi `LEGGIMI.md` lì dentro).

## Modelli 3D dei componenti

In `componenti/` ci sono i modelli di **OLED**, **TTP223** e **matrice** (`oled.stl`, `touch.stl`, `matrice.stl`), usati per i render.
Lo spessore misurato del **PCB della matrice è 1,00 mm**, senza saldature.
Nel modello, i blocchi LED sono profondi 7,00 mm e la faccia anteriore del PCB è a 11,00 mm dal piano dei LED.
Nello spazio di 4,00 mm fra blocchi e PCB ci sono gli zoccoli e i MAX7219: non è tutto disponibile per gli incastri.
Il pettine d'ingresso è a 90 gradi.

### Incastro della matrice — revisione per PCB da 1 mm

Quote nominali dell'assieme SolidCraft con i LED a filo. Le profondità si misurano dalla faccia anteriore
verso l'interno della custodia. Il corpo e il coperchio vanno usati **nella stessa revisione**.

| Elemento | Quota nel modello |
|---|---|
| Dente inferiore e dente superiore | 2,10 mm di spessore, da 8,70 a 10,80 mm di profondità; altezza 1,70 mm |
| PCB della matrice | da 11,00 a 12,00 mm di profondità |
| Fermi posteriori | coperchio: battuta a 12,20 mm; **corpo: 12,80 mm** (fessura allargata di 0,6 mm il 18/12 perché la matrice entrava a fatica), fra le saldature |
| Gioco in profondità | 0,40 mm complessivi: 0,20 mm davanti e 0,20 mm dietro con i LED a filo |
| Luce fra gradino e barra del coperchio | 32,20 mm per la matrice alta 32,00 mm; 0,20 mm liberi sopra |

In SolidCraft, `Spessore_PCB` è lo spessore della scheda, `Gioco_PCB` è il gioco **totale** e
`Gioco_verticale` regola lo spazio sopra i LED. `Rientro_LED` a 0 mm indica la posizione a filo
nell'assieme, non un bloccaggio fisico senza gioco.

Prima di stampare, verifica che gli STL siano quelli della revisione aggiornata: la versione precedente
ha denti da 2,40 mm e una luce verticale di 32,00 mm. Prova il montaggio senza forzare prima di serrare le viti.

![sezione matrice](render/sezione_matrice.png)

## Montaggio

1. **Fili alla matrice**: sul connettore d'ingresso (DIN) salda 5 fili da ~15 cm direttamente ai pin, piegati verso
   il retro: ai lati ci sono 14 mm (7 di pin + 7 per saldatura e curva del filo), i connettori Dupont non ci stanno.
   Per la prova sul tavolo invece i Dupont femmina vanno benissimo: si salda solo quando tutto funziona.
2. **Prova tutto sul tavolo** (firmware caricato, WiFi configurato) prima di chiudere.
3. **Matrice**: allinea bene i 4 blocchi LED negli zoccoli (devono stare in un piano: sono a filo della custodia) e togli la pellicola.
   **Cala la matrice dritta dall'alto** nella finestra: il **dente** sul fondo entra nella fessura tra i blocchi LED e la scheda
   (sul bordo lungo di sotto) e la matrice si appoggia sul gradino, tra i due fermi laterali. Chiudendo, il dente sotto la barra
   del coperchio entra nella fessura di sopra. Allinea i LED a filo del frontale: deve restare un piccolo gioco.
   Controlla che i fermi posteriori passino tra le saldature. Se il coperchio non appoggia sul corpo,
   non usare le viti per forzarlo: verifica la posizione dei blocchi LED, le saldature e le quote dell'incastro.
   Il video `render/montaggio.mp4` mostra tutto il montaggio, nell'ordine di questa guida.
4. **ESP32-C3**: va montato **a testa in giù**, con la **USB-C e i componenti verso il basso**: il connettore appoggia sul fondo
   e la scheda sta tra i due binari della culla, con il fermo davanti. Salda i due pettini con i **pin verso l'alto** (dalla parte
   senza componenti): i fili si saldano in cima ai pin (con guaina termorestringente). Cala la scheda leggermente inclinata,
   infila la USB-C nel foro in basso sul retro e abbassala nella culla. Prova a infilare il cavo prima di chiudere.
5. **OLED**: i 4 pin restano sul retro (verso il basso): salda i fili in cima ai pin, con la guaina; sotto la tacca della staffa ci sono 25 mm liberi.
   Spingi la scheda nella sua staffa, vetro verso l'alto e pin verso la **tacca**, finché le 4 linguette
   agli angoli scattano sopra il bordo (le linguette ora sono più lunghe e rinforzate alla base). Poi appoggia il tutto sotto il coperchio (il vetro entra nella sua tasca) e avvita la staffa
   con 2 viti M3 x 6. Niente colla.
6. **TTP223**: il modulo ha solo 3 fori (GND, I/O, VCC): infila i fili **dalla parte dei componenti** e salda; sul lato della piazzola
   le saldature restano in un incavo del coperchio (tagliale corte). Sotto la tacca ci sono 25 mm liberi per i fili.
   Un pezzetto di biadesivo sottile sulla piazzola la tiene ben appoggiata alla plastica. Spingi il modulo nella sua staffa con la **piazzola del sensore verso l'alto**
   e i **pin verso l'OLED** (dalla parte senza fermo, sopra la tacca): le 2 linguette scattano sui lati lunghi. Avvita la staffa sotto il cuore.
   Sente il dito attraverso 1,6 mm di plastica (provato); se è poco sensibile, sul modulo c'è il pad "A" per aumentare la sensibilità.
7. Condensatore sulla matrice, chiudi con le 4 viti M3 x 8 svasate.

## Da comprare

- 2 matrici MAX7219 4 in 1 (meglio 3, una di scorta)
- 2 ESP32-C3 Super Mini (quelle che hai servono alle lampade) e almeno 1 OLED 0,96" (ne hai 3: 2 vanno alle lampade)
- viti M3 x 8 svasate e M3 x 6 a testa bombata, gommini (opzionali)
- filamento PLA
- opzionale: plexiglass fumé 2 mm (una lastrina 130 x 34 per scatola, si taglia da un foglio A5)

