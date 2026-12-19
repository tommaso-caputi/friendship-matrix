# Friendship matrix: hardware

Una scatolina stampata in 3D con
- **davanti**: matrice MAX7219 "4 in 1" rossa (32x8 pixel, LED su zoccoli e MAX7219 sotto, 132 x 32 x 13 mm misurata, PCB da 1 mm, pin d'ingresso 7 mm su un lato) con i **LED a filo** della faccia davanti:
  si cala dall'alto in un incastro (dente nella fessura tra LED e scheda, gradino sotto, fermi ai lati) e la **barra davanti del coperchio** la chiude sopra;
- **sopra**: l'OLED 0,96" (SSD1306, scheda 26 x 26) con le informazioni
  e un **cuore inciso**: sotto c'è il TTP223 (modulo HW-763 da 14 x 11 x 1 mm), si tocca il cuore.
  Tutti e due entrano **a scatto** in una staffa (ripiani sotto la scheda, linguette con dentino sopra); la staffa poi si avvita
  sotto il coperchio (due colonnine, 2 viti M3 x 6) e preme il componente contro la plastica;
- **dietro**: la USB-C dell'ESP32-C3 Super Mini (alimenta tutto).

Misure esterne: **164,8 x 51,3 x 40,8 mm**. File in `custodia/`.

![montata](custodia/anteprima_fronte.png)
In giallo nelle anteprime: lo spazio lasciato per i pin e i fili saldati.

![interno](custodia/anteprima_interno.png)
![staffe](custodia/anteprima_staffe.png)
![staffa OLED](custodia/anteprima_staffa_oled.png)
![staffa touch](custodia/anteprima_staffa_touch.png)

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
| Matrice | VCC | **5V** (non 3V3) |
| | GND | GND |
| | DIN | 10 |
| | CS | 3 |
| | CLK | 4 |
| OLED | VCC / GND | 3V3 / GND |
| | SDA / SCL | 6 / 7 |
| TTP223 | VCC / GND | 3V3 / GND |
| | I/O | 5 |

- Un **condensatore elettrolitico da 220–470 µF** (li hai) tra VCC e GND della matrice, vicino al connettore: assorbe i picchi quando si accende tutta.
- **Diodo obbligatorio** (provato il 9/12/2026): con VCC a 5 V il primo modulo funziona ma gli altri tre restano accesi
  a tutta luminosità e non rispondono, perché CLK e CS a 3,3 V non bastano al MAX7219 a 5 V. Con VCC a 3,3 V va tutto.
  Soluzione: diodo **1N4007 o 1N5408** (non Schottky) in serie sul VCC della matrice, striscia verso la matrice (~4,3 V);
  condensatore dopo il diodo, lato matrice. Non lasciare la matrice sul 3V3: il regolatore del C3 non regge anche il WiFi.
- **Debug**: `firmware/debug_matrice/debug_matrice.ino` prova solo la matrice (LED, ordine dei moduli, orientamento, tipo di modulo, alimentazione): menu nel Monitor seriale (1 tutti accesi, 2 tutti spenti, 3–8 test, 9 reinizializza).
- Consumo: con luminosità bassa/media e testo, 100–300 mA. Va bene qualsiasi caricatore USB.
- Se il testo esce a specchio, sottosopra o mescolato tra i moduli: in `config.h` cambia `MX_HW_TYPE`
  (`FC16_HW` → `GENERIC_HW`, `PAROLA_HW` o `ICSTATION_HW`).

## Stampa

`custodia/custodia.py` genera `corpo.stl`, `coperchio.stl` e `staffe.stl` (già orientati per la stampa) e le anteprime.

| Pezzo | Come | Note |
|---|---|---|
| `corpo.stl` | fondo sul piatto, **senza supporti** | colore libero (la finestra è aperta). La finestra resta aperta in alto: la barra superiore è sul coperchio. |
| `coperchio.stl` | già girato (faccia superiore sul piatto), **senza supporti** | colore libero. La faccia sul piatto è quella che si vede: su piatto liscio/testurizzato viene pulita. |
| `staffe.stl` | base sul piatto, linguette in su, **senza supporti** | le due staffe (OLED e touch). Meglio **PETG** se ce l'hai (le linguette flettono meglio), va bene anche il PLA. Stampale per prime: in 20 minuti provi l'incastro con i componenti veri. |

Impostazioni: layer 0,2 mm, 3 perimetri, riempimento 15–20 %. 
Viteria: **4 viti M3 x 8–10 mm a testa svasata** per il coperchio + **4 viti M3 x 6 a testa bombata/cilindrica** per le staffe
(autofilettanti per plastica, o normali M3: il foro da 2,5 mm si filetta da solo; non usare viti più lunghe di 6 mm nelle staffe, buchierebbero il coperchio).
Opzionale: 4 gommini adesivi da 8 mm sotto (ci sono gli incavi).

**Controlli automatici** (ogni volta che rigeneri): oltre a controllare che pezzi e componenti non si tocchino, lo script
- **calcola le linguette a scatto** (trave a sbalzo: deformazione, forza per inserire la scheda) e segnala quelle che si
  romperebbero con il materiale scelto (`MATERIALE = "PLA"` o `"PETG"`). La linguetta da 1 mm che si è rotta era all'1,7%,
  quasi il doppio di quanto regge il PLA stampato in piedi (~1%): conta soprattutto la lunghezza, non lo spessore;
- **simula il montaggio** nell'ordine della guida: C3 inclinata nella culla, matrice dall'alto, staffe sotto il coperchio,
  coperchio che si chiude (con i denti che entrano nella fessura della matrice), e segnala dove qualcosa urta.

**Consiglio**: quando arrivano i pezzi, misura e controlla in cima a `custodia.py` le righe segnate `<-- MISURA`
(spessore della matrice `MX_D`, vetro dell'OLED, scheda dell'OLED `OLED_BOARD`, modulo TTP223 `TOUCH_MOD`, dimensioni del C3), rigenera e stampa prima il **coperchio** (meno di un'ora):
è il pezzo con gli incastri più precisi.

```bash
cd hardware/custodia
python3 -m venv .venv && .venv/bin/pip install manifold3d numpy trimesh matplotlib
.venv/bin/python custodia.py     # controlla anche che i componenti non tocchino la plastica
```

## Modelli 3D dei componenti

In `componenti/` ci sono i modelli di **OLED**, **TTP223** e **matrice** (`oled.stl`, `touch.stl`, `matrice.stl`) e tutti e tre
a colori in `componenti.glb` (si apre con Quick Look sul Mac, o in Blender/PrusaSlicer). Li genera `componenti/componenti.py`
con le **stesse misure** di `custodia.py`: se cambi una misura lì, rigenera anche questi. Origine al centro, faccia utile
(vetro, piazzola, LED) verso l'alto. Lo spessore misurato del **PCB della matrice è 1,00 mm**, senza saldature.
Nel modello, i blocchi LED sono profondi 7,00 mm e la faccia anteriore del PCB è a 11,00 mm dal piano dei LED.
Nello spazio di 4,00 mm fra blocchi e PCB ci sono gli zoccoli e i MAX7219: non è tutto disponibile per gli incastri.
Il pettine d'ingresso è a 90 gradi. Dettagli minori (componenti SMD, flat dell'OLED) sono indicativi.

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

![matrice](componenti/anteprima_matrice.png)
![oled](componenti/anteprima_oled.png)
![touch](componenti/anteprima_touch.png)

## File STEP (per i programmi CAD)

In `step/` ci sono i file **STEP** da aprire in SolidWorks, Fusion, FreeCAD, Onshape...: `montaggio.step` (tutto montato,
con nomi e colori), i pezzi da stampare in posizione di montaggio (`corpo`, `coperchio`, `staffa_oled`, `staffa_touch`),
e i componenti da soli (`matrice`, `oled`, `touch`). Li genera `step/esporta_step.py` partendo dagli stessi
pezzi degli STL: le facce piane sono facce vere, le superfici curve (fori, angoli arrotondati) restano a faccette. Vanno bene
per misurare, controllare interferenze e incastri, non per modificare i pezzi come feature: le modifiche si fanno in
`custodia.py`. Servono `cadquery-ocp` oltre alle librerie di `custodia.py`.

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
   Il video `custodia/montaggio.mp4` (generato da `custodia/video.py`) mostra tutto il montaggio, nell'ordine di questa guida.
4. **ESP32-C3**: salda i due pettini con i **pin verso l'alto** (plastica sopra la scheda): sotto sporgono solo le saldature,
   che passano tra i binari della culla. I fili si saldano in cima ai pin (con guaina termorestringente): sopra ci sono 22 mm liberi.
   Metti la scheda nella culla sul fondo, USB-C verso il foro dietro. Prova a infilare il cavo prima di incollarlo.
5. **OLED**: i 4 pin restano sul retro (verso il basso): salda i fili in cima ai pin, con la guaina; sotto la tacca della staffa ci sono 25 mm liberi.
   Spingi la scheda nella sua staffa, vetro verso l'alto e pin verso la **tacca**, finché le 4 linguette
   agli angoli scattano sopra il bordo (le linguette ora sono più lunghe e rinforzate alla base). Poi appoggia il tutto sotto il coperchio (il vetro entra nella sua tasca) e avvita la staffa
   con 2 viti M3 x 6. Niente colla. Se l'incastro è troppo duro o troppo lasco, cambia `CLIP_GAP` o `CLIP_LIP` in `custodia.py`.
6. **TTP223**: il modulo ha solo 3 fori (GND, I/O, VCC): infila i fili **dalla parte dei componenti** e salda; sul lato della piazzola
   le saldature restano in un incavo del coperchio (tagliale corte). Sotto la tacca ci sono 25 mm liberi per i fili.
   Un pezzetto di biadesivo sottile sulla piazzola la tiene ben appoggiata alla plastica. Spingi il modulo nella sua staffa con la **piazzola del sensore verso l'alto**
   e i **pin verso l'OLED** (dalla parte senza fermo, sopra la tacca): le 2 linguette scattano sui lati lunghi. Avvita la staffa sotto il cuore.
   Sente il dito attraverso 1,6 mm di plastica; se è poco sensibile, sul modulo c'è il pad "A" per aumentare la sensibilità
   (oppure abbassa `TOUCH_SKIN` a 1.2).
7. Condensatore sulla matrice, chiudi con le 4 viti.

## Da comprare

- 2 matrici MAX7219 4 in 1 (meglio 3, una di scorta)
- 2 ESP32-C3 Super Mini (quelle che hai servono alle lampade) e almeno 1 OLED 0,96" (ne hai 3: 2 vanno alle lampade)
- viti M3 svasate (x 8–10 mm) e M3 x 6 a testa bombata, gommini (opzionali)
- filamento PLA
- opzionale: plexiglass fumé 2 mm (una lastrina 130 x 34 per scatola, si taglia da un foglio A5)

- **2 diodi 1N4007 o 1N5408** (uno per matrice, obbligatori: vedi Collegamenti)
