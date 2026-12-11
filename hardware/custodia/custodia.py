"""
Custodia stampabile in 3D per la friendship matrix.

  davanti : matrice MAX7219 4 in 1 (132 x 32 mm) con i LED a filo della faccia davanti: si cala dall'alto in un
            incastro (gradino sotto, fermi ai lati, nervatura dietro) e la barra davanti del coperchio la chiude sopra
  sopra   : OLED 0,96" con le informazioni + cuore inciso sopra il sensore touch TTP223 (modulo piccolo 15 x 11),
            che entrano a scatto in due staffe; le staffe si avvitano sotto il coperchio (2 viti M3 x 6 ciascuna)
  dietro  : foro per la USB-C dell'ESP32-C3 Super Mini (appoggiato sul fondo)

Tre file, uniti da 4 viti M3 a testa svasata (autofilettanti, 8-10 mm) + 4 viti M3 x 6 per le staffe:
  corpo.stl     si stampa cosi' com'e' (fondo sul piatto), senza supporti
  coperchio.stl si stampa a faccia in giu' (gia' girato nel file), senza supporti
  staffe.stl    le due staffe (OLED e touch), piatte sul piatto, senza supporti

Uso:
  python3 -m venv .venv && .venv/bin/pip install manifold3d==3.3.2 numpy trimesh matplotlib
  .venv/bin/python custodia.py           # scrive corpo.stl, coperchio.stl e le anteprime PNG

Tutte le misure sono in mm. Quelle da controllare sui pezzi veri sono segnate con  <-- MISURA.
"""

import math
import sys
from pathlib import Path

import numpy as np
from manifold3d import CrossSection, JoinType, Manifold

# ---------------------------------------------------------------- misure dei componenti
MX_W, MX_H = 132.0, 32.0  # matrice: larghezza e altezza (LED e scheda uguali, misurata 9/12)
MX_D = 13.0               # matrice: dalla faccia dei LED al punto piu' dietro (misurata 9/12)
MX_PIN_OUT = 7.0          # pin a 90 gradi: sporgono 7 mm oltre la scheda, su UN solo lato corto (misurato)
MX_PIN_GAP = 14.0         # spazio ai lati: pin + saldatura e curva dei fili. 14 tiene la larghezza W del
                          # coperchio gia' stampato (164,8 mm)
MX_PCB_T = 1.6           # spessore della scheda della matrice
MX_SLOT_D = 3.0          # fessura tra il retro dei blocchi LED e la scheda, sui bordi lunghi (misurata 10/12)   <-- MISURA
MX_SLOT_H = 2.0          # quanto e' libera la fessura dal bordo verso l'interno, prima degli zoccoli (10/12)  <-- MISURA
TONGUE_G = 0.3           # gioco del dente nella fessura (davanti/dietro e in altezza)
TONGUE_X = 60.0          # i denti vanno da -60 a +60: le estremita' (pin d'ingresso) restano libere
MX_D_COPERCHIO = 16.0     # MX_D con cui e' stato stampato il coperchio: fissa la posizione dell'OLED

# OLED 0,96" (SSD1306): scheda 26 x 26 misurata, 4 pin in alto (GND VCC SCL SDA)
OLED_BOARD = (26.0, 26.0)   # scheda dell'OLED senza gioco (misurata)
OLED_GLASS = (26.9, 19.9)   # tasca per il vetro (26,7 x 19,26 tipico) con gioco          <-- MISURA
OLED_GLASS_THICK = 1.26     # spessore del vetro                                         <-- MISURA
OLED_GLASS_T = 1.4          # quanto entra il vetro nel coperchio
OLED_VA = (22.4, 11.6)      # finestra = area visibile (21,74 x 10,86) + un filo
OLED_VA_SHIFT = 1.6         # l'area visibile e' spostata verso i pin di questa quantita'
OLED_PCB_SHIFT = 2.37       # centro scheda rispetto al centro del vetro, verso i pin: vetro a ~1 mm dal bordo di sotto <-- MISURA
OLED_PIN_FROM_EDGE = 2.0    # file dei pin: distanza dal bordo di sopra della scheda

TOUCH_MOD = (14.0, 11.0)  # modulo TTP223 HW-763 (largo, profondo); 3 fori sul lato corto  <-- MISURA
TOUCH_MOD_T = 1.0         # spessore della scheda del TTP223 (1 mm)
TOUCH_PIN_FROM_EDGE = 1.5 # fila dei fori: distanza dal lato corto
TOUCH_SKIN = 1.6     # plastica sopra il sensore: il TTP223 sente il dito attraverso
HEART_W, HEART_DEPTH = 15.0, 0.5

# staffe a incastro: la scheda entra a scatto tra un ripiano (sotto) e un dentino (sopra),
# poi la staffa si avvita a due colonnine del coperchio e preme il componente contro il coperchio
STAFFA_T = 3.0        # spessore della base (era 2,5)
CLIP_H = 8.5          # dalla base al retro della scheda: e' anche la lunghezza che flette (era 5). Piu' lunga =
                      # si piega di piu' senza rompersi: e' la misura che conta di piu' (vedi snap_report)
CLIP_T = 1.2          # spessore della linguetta (era 1,0 e si e' rotta: troppo corta, non troppo sottile.
                      # Piu' spessa = piu' rigida = si rompe prima: 1,2 e' un compromesso con la robustezza)
CLIP_ROOT = 1.0       # rinforzo a 45 gradi alla radice della linguetta, dove si rompe
CLIP_GAP = 0.15       # gioco tra scheda e linguetta
CLIP_LIP = 0.4        # quanto il dentino copre il bordo della scheda
CLIP_LIP_T = 0.6      # spessore del dentino
CLIP_SHELF = 0.8      # quanto il ripiano entra sotto la scheda
POST_T = 2.0          # fermi laterali (non flettono)
# materiale delle staffe, per il calcolo delle linguette (vedi snap_report)
MATERIALE = "PLA"
# modulo elastico (MPa) e deformazione ammessa della linguetta. Stampata in piedi, la linguetta si piega tra uno strato
# e l'altro: la deformazione ammessa e' piu' bassa di quella del materiale pieno (per questo si e' rotta la prima)
MATERIALI = {"PLA": (3000.0, 0.010), "PETG": (1800.0, 0.020)}
ATTRITO = 0.3         # coefficiente d'attrito plastica su scheda
SPLAY = 1.2           # spazio nel coperchio oltre le linguette: con la scheda dentro si allargano
SCREW_SMALL = 2.5     # colonnine delle staffe: foro per M3 autofilettante (vite M3 x 6)

C3_W, C3_L, C3_T = 18.2, 22.8, 1.0  # ESP32-C3 Super Mini 18 x 22,52 (misurata) + gioco
C3_USB_OUT = 2.0                    # quanto la USB-C sporge oltre la scheda (misurato): entra nel foro
C3_LIFT = 1.5                       # appoggiato su due binari: sotto ha delle saldature
USB_HOLE = (13.5, 8.0)              # il foro lascia entrare anche la parte in gomma della spina

# ---------------------------------------------------------------- scatola
WALL = 2.4       # pareti (6 passate da 0,4)
FLOOR = 2.4
LID = 2.4
MX_G = 0.15      # gioco tra matrice e finestra (ai lati): stretto, la matrice si tiene anche per attrito
MX_TAPE = 0.3    # gioco tra il retro della matrice e le nervature dietro (la tengono i denti nelle fessure)
RADIUS = 5.0     # spigoli verticali arrotondati
INNER_H = 36.0   # altezza interna: la matrice sta al centro
INNER_D = 46.5   # profondita' interna: matrice davanti, OLED (staffa compresa) e C3 dietro
BOSS = 6.0       # colonnine delle viti
SCREW_PILOT = 2.5   # foro per vite M3 autofilettante nella plastica
SCREW_CLEAR = 3.3
SCREW_HEAD = 6.4    # testa svasata M3
LIP_T, LIP_H, LIP_GAP = 1.2, 1.6, 0.25  # bordino sotto il coperchio che lo centra

FN = 64

W = MX_W + 2 * MX_PIN_GAP + 2 * WALL
D = INNER_D + 2 * WALL
HB = FLOOR + INNER_H           # altezza del corpo
MZ0 = FLOOR + (INNER_H - MX_H) / 2  # quota del bordo inferiore della matrice
MF = 0.0                            # y della faccia dei LED: a filo della faccia davanti della custodia
SLOT_Y = (MF + MX_D - MX_PCB_T - MX_SLOT_D, MF + MX_D - MX_PCB_T)  # fessura: retro dei LED .. faccia della scheda

# posizioni sul coperchio (x: 0 = centro, y: 0 = davanti)
# l'OLED sta subito dietro la matrice (la sua staffa scende accanto alla matrice): y = centro del vetro
_OLED_PCB_Y = MF + MX_D_COPERCHIO + 1.0 + 1.7 + OLED_BOARD[1] / 2
OLED_C = (-40.0, _OLED_PCB_Y - OLED_PCB_SHIFT)
TOUCH_C = (40.0, OLED_C[1] + OLED_VA_SHIFT)  # allineato all'area visibile dell'OLED


# ---------------------------------------------------------------- utilita'
def box(x0, x1, y0, y1, z0, z1):
    return Manifold.cube([x1 - x0, y1 - y0, z1 - z0]).translate([x0, y0, z0])


def cbox(cx, cy, w, d, z0, z1):
    return box(cx - w / 2, cx + w / 2, cy - d / 2, cy + d / 2, z0, z1)


def rrect(w, d, r):
    """Rettangolo arrotondato centrato in (0, D/2)."""
    r = max(r, 0.01)
    sq = CrossSection.square([w - 2 * r, d - 2 * r], center=True)
    return sq.offset(r, JoinType.Round, circular_segments=FN).translate([0, D / 2])


def prism(cs, z0, z1):
    return Manifold.extrude(cs, z1 - z0).translate([0, 0, z0])


def cyl(cx, cy, z0, z1, r, r2=None):
    m = Manifold.cylinder(z1 - z0, r, r if r2 is None else r2, circular_segments=FN)
    return m.translate([cx, cy, z0])


def heart_cs(width):
    pts = []
    for i in range(96):
        t = 2 * math.pi * i / 96
        x = 16 * math.sin(t) ** 3
        y = 13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t)
        pts.append((x, y))
    k = width / 32.0
    return CrossSection([[(x * k, y * k) for x, y in reversed(pts)]])  # antiorario


def union(parts):
    out = parts[0]
    for p in parts[1:]:
        out = out + p
    return out


# colonnine: centro di ognuna
BX = W / 2 - WALL - BOSS / 2
BOSS_POS = {
    "fl": (-BX, WALL + BOSS / 2), "fr": (BX, WALL + BOSS / 2),
    "bl": (-BX, D - WALL - BOSS / 2), "br": (BX, D - WALL - BOSS / 2),
}


# ---------------------------------------------------------------- corpo
def make_body():
    outer = rrect(W, D, RADIUS)
    inner = rrect(W - 2 * WALL, D - 2 * WALL, RADIUS - WALL)
    body = prism(outer, 0, HB) - prism(inner, FLOOR, HB + 1)

    # finestra della matrice: tutta la parete davanti, aperta fino in cima. La parte sopra la matrice
    # e' la barra davanti del coperchio (prima era una striscia sottile del corpo)
    body = body - box(-MX_W / 2 - MX_G, MX_W / 2 + MX_G, -1, WALL + 0.01, MZ0, HB + 1)
    # incastro: gradino sotto (continua la parete davanti), fermi ai lati, nervatura dietro
    body = body + box(-60, 60, WALL - 0.01, MF + MX_D - 1, FLOOR - 0.01, MZ0)
    # dente che entra nella fessura sotto (tra LED e scheda) mentre la matrice scende: non va ne' avanti ne' indietro
    body = body + box(-TONGUE_X, TONGUE_X, SLOT_Y[0] + TONGUE_G, SLOT_Y[1] - TONGUE_G, MZ0 - 0.01,
                      MZ0 + MX_SLOT_H - TONGUE_G)
    yb = MF + MX_D + MX_TAPE
    body = body + box(-50, 50, yb, yb + 2.0, FLOOR - 0.01, MZ0 + 8)
    for sx in (-1, 1):  # i fermi stanno davanti ai pin (che sono in fondo, nel piano della scheda)
        x0 = sx * (MX_W / 2 + MX_G)
        body = body + box(min(x0, x0 + sx * 2.0), max(x0, x0 + sx * 2.0), WALL - 0.01, MF + 6,
                          FLOOR - 0.01, MZ0 + 10)

    # colonnine delle viti: dietro dal fondo, davanti appese alla parete con smusso a 45 gradi.
    # Entrano di 0,5 mm nelle due pareti dell'angolo: se le facce coincidessero con le pareti (che li' sono
    # arrotondate) verrebbero triangoli sottilissimi e il file STEP sarebbe difettoso
    for key, (cx, cy) in BOSS_POS.items():
        sx = 1 if cx > 0 else -1
        sy = 1 if key[0] == "b" else -1
        def cboss(z0, z1, y_in=None):
            x0, x1 = sorted((cx - sx * BOSS / 2, cx + sx * (BOSS / 2 + 0.5)))
            y0, y1 = sorted((cy - sy * BOSS / 2, cy + sy * (BOSS / 2 + 0.5)))
            return box(x0, x1, y0, y1, z0, z1)
        if key[0] == "b":
            col = cboss(FLOOR - 0.01, HB)
        else:
            top = cboss(HB - 9, HB)
            # sotto, rampa a 45 gradi appoggiata alla parete davanti per tutta la larghezza della colonnina
            x0, x1 = sorted((cx - sx * BOSS / 2, cx + sx * (BOSS / 2 + 0.5)))
            strip = box(x0, x1, WALL - 0.5, WALL, HB - 9 - BOSS, HB - 9)
            col = Manifold.batch_hull([top, strip])
        # foro della vite: in quelle davanti si ferma dentro la parte piena (piu' sotto bucherebbe lo smusso);
        # 8,5 mm bastano per le M3 x 10 (ne entrano 7,6)
        depth = 10 if key[0] == "b" else 8.5
        body = body + col - cyl(cx, cy, HB - depth, HB + 1, SCREW_PILOT / 2)

    # culla dell'ESP32-C3, con la USB-C contro la parete di dietro
    y1 = D - WALL
    y0 = y1 - C3_L
    rails = [
        # binari al centro, tra le due file di pin: le saldature sotto i pin restano libere
        # (si fermano 7 mm prima della USB: sotto ci sono i piedini saldati del connettore)
        box(-6.0, -4.5, y0, y1 - 7.0, FLOOR - 0.01, FLOOR + C3_LIFT),
        box(4.5, 6.0, y0, y1 - 7.0, FLOOR - 0.01, FLOOR + C3_LIFT),
        box(-C3_W / 2 - 1.2, -C3_W / 2, y0 - 1.2, y1, FLOOR - 0.01, FLOOR + C3_LIFT + 3),
        box(C3_W / 2, C3_W / 2 + 1.2, y0 - 1.2, y1, FLOOR - 0.01, FLOOR + C3_LIFT + 3),
        box(-C3_W / 2 - 1.2, -C3_W / 2 + 3, y0 - 1.2, y0, FLOOR - 0.01, FLOOR + C3_LIFT + 2),
        box(C3_W / 2 - 3, C3_W / 2 + 1.2, y0 - 1.2, y0, FLOOR - 0.01, FLOOR + C3_LIFT + 2),
    ]
    body = body + union(rails)

    # foro USB-C (centro del connettore ~1,6 mm sopra la scheda)
    uz = FLOOR + C3_LIFT + C3_T + 1.6
    usb = CrossSection.square([USB_HOLE[0] - 6, USB_HOLE[1] - 6], center=True).offset(3, JoinType.Round, circular_segments=FN)
    usb = Manifold.extrude(usb, WALL + 2).rotate([-90, 0, 0]).translate([0, D - WALL - 1, uz])
    body = body - usb

    # piedini: 4 incavi per gommini adesivi da 8 mm
    for sx in (-1, 1):
        for y in (9, D - 9):
            body = body - cyl(sx * (W / 2 - 12), y, -0.01, 0.6, 4.3)
    return body


# ---------------------------------------------------------------- coperchio (in posizione di montaggio)
def make_lid():
    z0, z1 = HB, HB + LID
    lid = prism(rrect(W, D, RADIUS), z0, z1)

    # viti svasate
    for cx, cy in BOSS_POS.values():
        lid = lid - cyl(cx, cy, z0 - 1, z1 + 1, SCREW_CLEAR / 2)
        lid = lid - cyl(cx, cy, z1 - SCREW_HEAD / 2 + 0.2, z1 + 0.01, SCREW_CLEAR / 2 - 0.2, SCREW_HEAD / 2 + 0.01)

    # bordino che centra il coperchio dentro il corpo (interrotto alle colonnine)
    a = rrect(W - 2 * WALL - 2 * LIP_GAP, D - 2 * WALL - 2 * LIP_GAP, RADIUS - WALL)
    b = rrect(W - 2 * WALL - 2 * LIP_GAP - 2 * LIP_T, D - 2 * WALL - 2 * LIP_GAP - 2 * LIP_T, RADIUS - WALL - LIP_T)
    lip = prism(a - b, z0 - LIP_H, z0 + 0.01)
    for cx, cy in BOSS_POS.values():
        lip = lip - cbox(cx, cy, BOSS + 1.2, BOSS + 1.2, z0 - LIP_H - 1, z0 + 1)
    lid = lid + lip

    # barra davanti: chiude la finestra sopra la matrice (a filo della faccia davanti) e la tiene giu';
    # dietro, piena fino a 2 mm dal retro della matrice. Piu' una nervatura dietro la scheda, in alto
    mz1 = MZ0 + MX_H
    gx = MX_W / 2 + MX_G - 0.15
    lid = lid + box(-gx, gx, 0, WALL + 0.01, mz1, z0 + 0.01)
    lid = lid + box(-60, 60, WALL - 0.01, MF + MX_D - 2, mz1, z0 + 0.01)
    # dente che entra nella fessura sopra quando si chiude il coperchio
    lid = lid + box(-TONGUE_X, TONGUE_X, SLOT_Y[0] + TONGUE_G, SLOT_Y[1] - TONGUE_G, mz1 - MX_SLOT_H + TONGUE_G,
                    mz1 + 0.01)
    yb = MF + MX_D + MX_TAPE
    lid = lid + box(-50, 50, yb, yb + 1.6, mz1 - 5, z0 + 0.01)

    # OLED: tasca per il vetro, finestra con smusso, cornice per la scheda
    ox, oy = OLED_C
    lid = lid - cbox(ox, oy, OLED_GLASS[0], OLED_GLASS[1], z0 - 1, z0 + OLED_GLASS_T)
    vy = oy + OLED_VA_SHIFT
    va = CrossSection.square(list(OLED_VA), center=True).translate([ox, vy])
    lid = lid - prism(va, z0, z1 + 1)
    # smusso a 45 gradi sulla finestra: si legge meglio anche di lato
    ch = 1.0
    lid = lid - Manifold.batch_hull([
        prism(va, z1 - ch, z1 - ch + 0.01),
        prism(va.offset(ch + 0.01, JoinType.Miter), z1 + 0.01, z1 + 0.02),
    ])
    # touch: tasca sotto (resta TOUCH_SKIN di plastica sopra il sensore) + cuore inciso sopra
    tx, ty = TOUCH_C
    st = {s["name"]: s for s in staffe_info()}["touch"]
    mw, md = TOUCH_MOD
    m = CLIP_GAP + max(CLIP_T, POST_T) + SPLAY
    lid = lid - cbox(tx, ty, mw + 2 * m, md + 2 * m, z0 - 1, st["front"])
    heart = heart_cs(HEART_W).translate([tx, ty + 0.8])
    lid = lid - prism(heart, z1 - HEART_DEPTH, z1 + 1)

    # incavi per le saldature dei pin, che sporgono sul davanti delle schede (~1 mm)
    so = {s["name"]: s for s in staffe_info()}["oled"]
    pin_y = so["y"] + OLED_BOARD[1] / 2 - OLED_PIN_FROM_EDGE
    lid = lid - cbox(ox, pin_y, 13.0, 3.2, z0 - 1, so["front"] + 1.2)
    lid = lid - cbox(tx - mw / 2 + TOUCH_PIN_FROM_EDGE, ty, 3.2, 9.0, z0 - 1, st["front"] + 0.6)

    # incavi per i dentini delle staffe (si stampano sotto il coperchio, non si vedono)
    for s in staffe_info():
        for cx, side, cw in s["clips"]:
            e = s["y"] + side * s["size"][1] / 2
            ya, yb = e - side * (CLIP_LIP + 0.3), e + side * (CLIP_GAP + CLIP_T + SPLAY)
            lid = lid - box(cx - cw / 2 - 0.8, cx + cw / 2 + 0.8, min(ya, yb), max(ya, yb),
                            z0 - 1, s["front"] + 0.1 + CLIP_LIP_T + 0.2)

    # colonnine delle staffe: il foro si ferma 1,2 mm sotto la faccia di sopra (non si vede)
    for s in staffe_info():
        for bx in s["boss_x"]:
            zt = staffa_levels(s)[1]
            lid = lid + cyl(bx, s["y"], zt, z0 + 0.01, 3.0)
            lid = lid - cyl(bx, s["y"], zt - 1, z1 - 1.2, SCREW_SMALL / 2)
    return lid


# ---------------------------------------------------------------- staffe (in posizione di montaggio)
def staffe_info():
    """Una staffa per componente. clips: (x, lato y +1/-1, larghezza) = linguette a scatto sui bordi;
    posts: (lato x +1/-1, larghezza) = fermi fissi; notch: zone della base lasciate libere per pin e fili."""
    z0 = HB
    ox, oy = OLED_C
    py = oy + OLED_PCB_SHIFT
    ow, od = OLED_BOARD
    oled_front = z0 + OLED_GLASS_T - OLED_GLASS_THICK - 0.2   # faccia della scheda OLED (vetro + 0,2 di biadesivo)
    tx, ty = TOUCH_C
    tw, td = TOUCH_MOD
    touch_front = z0 + LID - TOUCH_SKIN         # piazzola del TTP223 contro la plastica
    side_room = CLIP_GAP + POST_T + 0.5 + 3.0   # dal bordo della scheda al centro della colonnina
    cx_o = ow / 2 - 3.0                         # linguette dell'OLED agli angoli: al centro ci sono pin e flat
    tp = tx - tw / 2                            # lato corto con i fori del TTP223 (verso l'OLED)
    return [
        {"name": "oled", "x": ox, "y": py, "size": (ow, od), "front": oled_front,
         "boss_x": (ox - ow / 2 - side_room, ox + ow / 2 + side_room),
         "clips": [(ox - cx_o, 1, 5.0), (ox + cx_o, 1, 5.0), (ox - cx_o, -1, 5.0), (ox + cx_o, -1, 5.0)],
         "posts": [(-1, 6.0), (1, 6.0)],
         "shelf": CLIP_SHELF,
         "notch": [(ox - 7.0, ox + 7.0, py + od / 2 - 4.0, py + od / 2 + 5.0)]},  # pin dell'OLED (in alto)
        {"name": "touch", "x": tx, "y": ty, "size": (tw, td), "front": touch_front,
         "boss_x": (tx - tw / 2 - side_room, tx + tw / 2 + side_room),
         # linguette vicino ai fori: a meta' dei lati lunghi ci sono condensatore e resistenza
         "clips": [(tp + 3.0, 1, 4.0), (tp + 3.0, -1, 4.0)],
         "posts": [(1, 5.0, False)],              # fermo senza ripiano: su quel lato c'e' l'integrato
         "shelf": 0.5,
         "notch": [(tp - 1.5, tp + 4.0, ty - 4.8, ty + 4.8)]},  # fori del TTP223
    ]


def staffa_levels(s):
    t = TOUCH_MOD_T if s["name"] == "touch" else 1.6  # OLED: scheda da 1,6
    back = s["front"] - t
    return back, back - CLIP_H  # retro della scheda, faccia di sopra della base


def make_staffa(s):
    back, zt = staffa_levels(s)
    w, d = s["size"]
    cx, cy = s["x"], s["y"]
    x0, x1 = s["boss_x"]
    half_y = d / 2 + CLIP_GAP + CLIP_T + CLIP_ROOT + 0.3
    base = box(x0, x1, cy - half_y, cy + half_y, zt - STAFFA_T, zt)
    base = base + Manifold.batch_hull([cyl(x0, cy, zt - STAFFA_T, zt, 3.0), cyl(x1, cy, zt - STAFFA_T, zt, 3.0)])
    # finestra al centro (componenti sul retro, fili) e tacche per i pin
    base = base - cbox(cx, cy, w - 4, d - 4, zt - STAFFA_T - 1, zt + 1)
    for nx0, nx1, ny0, ny1 in s["notch"]:
        base = base - box(nx0, nx1, ny0, ny1, zt - STAFFA_T - 1, zt + 1)
    for bx in (x0, x1):
        base = base - cyl(bx, cy, zt - STAFFA_T - 1, zt + 1, SCREW_CLEAR / 2)

    parts = [base]
    for x, side, cw in s["clips"]:
        e = cy + side * d / 2                       # bordo della scheda
        yi, yo = e + side * CLIP_GAP, e + side * (CLIP_GAP + CLIP_T)
        lip_z = s["front"] + 0.1                    # sotto del dentino, appena sopra la scheda
        beam = box(x - cw / 2, x + cw / 2, min(yi, yo), max(yi, yo), zt - 0.01, lip_z + CLIP_LIP_T)
        ys = e - side * s["shelf"]                  # ripiano su cui appoggia la scheda
        shelf = box(x - cw / 2, x + cw / 2, min(ys, yi), max(ys, yi) + 0.01 * side, back - 1.0, back)
        yl = e - side * CLIP_LIP
        lip = Manifold.batch_hull([                 # dentino con rampa sopra: la scheda entra a scatto
            box(x - cw / 2, x + cw / 2, min(yl, yi), max(yl, yi), lip_z, lip_z + 0.01),
            box(x - cw / 2, x + cw / 2, min(yi, yo), max(yi, yo), lip_z + CLIP_LIP_T - 0.01, lip_z + CLIP_LIP_T),
        ])
        yr = yo + side * CLIP_ROOT                  # rinforzo alla radice, a 45 gradi, sul lato di fuori
        root = Manifold.batch_hull([
            box(x - cw / 2, x + cw / 2, min(yi, yr), max(yi, yr), zt - 0.01, zt),
            box(x - cw / 2, x + cw / 2, min(yi, yo), max(yi, yo), zt + CLIP_ROOT, zt + CLIP_ROOT + 0.01),
        ])
        parts += [beam, shelf, lip, root]
    for post in s["posts"]:
        side, pw = post[0], post[1]
        e = cx + side * w / 2
        xa, xb = e + side * CLIP_GAP, e + side * (CLIP_GAP + POST_T)
        parts.append(box(min(xa, xb), max(xa, xb), cy - pw / 2, cy + pw / 2, zt - 0.01, s["front"] - 0.1))
        if len(post) > 2 and not post[2]:
            continue
        xs = e - side * s["shelf"]
        parts.append(box(min(xs, xa), max(xs, xa), cy - pw / 2, cy + pw / 2, back - 1.0, back))
    return union(parts)


# ---------------------------------------------------------------- componenti finti, per il controllo
def dummies():
    ox, oy = OLED_C
    tx, ty = TOUCH_C
    _OLED_FRONT = HB + OLED_GLASS_T - OLED_GLASS_THICK - 0.2
    _OLED_PIN_Y = oy + OLED_PCB_SHIFT + OLED_BOARD[1] / 2 - OLED_PIN_FROM_EDGE
    return {
        "matrice": box(-MX_W / 2, MX_W / 2, MF, MF + MX_D, MZ0, MZ0 + MX_H)
                   - box(-MX_W / 2 - 1, MX_W / 2 + 1, SLOT_Y[0], SLOT_Y[1], MZ0 - 1, MZ0 + MX_SLOT_H)
                   - box(-MX_W / 2 - 1, MX_W / 2 + 1, SLOT_Y[0], SLOT_Y[1], MZ0 + MX_H - MX_SLOT_H, MZ0 + MX_H + 1),
        # vetro 1,26 mm + 0,2 di biadesivo sopra la scheda
        "oled_vetro": cbox(ox, oy, OLED_GLASS[0] - 0.6, OLED_GLASS[1] - 0.6, HB + OLED_GLASS_T - OLED_GLASS_THICK, HB + OLED_GLASS_T),
        "oled_scheda": cbox(ox, oy + OLED_PCB_SHIFT, OLED_BOARD[0], OLED_BOARD[1], _OLED_FRONT - 1.6, _OLED_FRONT),
        "oled_saldature": cbox(ox, _OLED_PIN_Y, 10.4, 1.6, _OLED_FRONT, _OLED_FRONT + 1.0),
        "ttp223_saldature": cbox(tx - TOUCH_MOD[0] / 2 + TOUCH_PIN_FROM_EDGE, ty, 1.6, 7.0, HB + LID - TOUCH_SKIN, HB + LID - TOUCH_SKIN + 0.4),
        "c3_usb_sotto": box(-6.0, 6.0, D - WALL - 6.0, D - WALL, FLOOR + C3_LIFT - 1.0, FLOOR + C3_LIFT),
        "ttp223": cbox(tx, ty, TOUCH_MOD[0], TOUCH_MOD[1], HB + LID - TOUCH_SKIN - TOUCH_MOD_T, HB + LID - TOUCH_SKIN),
        "c3": box(-18 / 2, 18 / 2, D - WALL - 22.52, D - WALL, FLOOR + C3_LIFT, FLOOR + C3_LIFT + C3_T),
        "c3_usb": box(-4.5, 4.5, D - WALL - 7.3, D - WALL + C3_USB_OUT, FLOOR + C3_LIFT + C3_T, FLOOR + C3_LIFT + C3_T + 3.2),
        # spazio per i pin + fili saldati sopra (con guaina termorestringente) + curva del filo: 25 mm dal retro della scheda
        "oled_pin_fili": cbox(ox, _OLED_PIN_Y, 10.6, 3.0, _OLED_FRONT - 1.6 - 25, _OLED_FRONT - 1.6),
        "ttp223_pin_fili": cbox(tx - TOUCH_MOD[0] / 2 + TOUCH_PIN_FROM_EDGE, ty, 3.0, 8.4, HB + LID - TOUCH_SKIN - TOUCH_MOD_T - 25,
                                HB + LID - TOUCH_SKIN - TOUCH_MOD_T),
        # matrice: pin d'ingresso su un lato corto (5 pin, fili saldati e piegati), controllati sui due lati
        # (la matrice si puo' montare in tutti e due i versi): pin 7 mm + saldatura e curva del filo 5 mm;
        # in profondita' scheda 1,6 + pettine 2,5 sopra la scheda
        "matrice_pin": union([box(min(sx * MX_W / 2, sx * (MX_W / 2 + MX_PIN_OUT + 5)),
                                  max(sx * MX_W / 2, sx * (MX_W / 2 + MX_PIN_OUT + 5)),
                                  MF + MX_D - 4.2, MF + MX_D, MZ0 + 4, MZ0 + MX_H - 4) for sx in (-1, 1)]),
        # C3: due file di pin (passo 15,24 mm) con i pin verso l'ALTO: sotto sporgono solo le saldature,
        # sopra pin + fili saldati per 22 mm
        "c3_pin_sotto": union([box(sx * 7.62 - 1.4, sx * 7.62 + 1.4, D - WALL - 22.0, D - WALL - 1.5,
                                   FLOOR + C3_LIFT - 1.2, FLOOR + C3_LIFT) for sx in (-1, 1)]),
        "c3_pin_fili": union([box(sx * 7.62 - 1.4, sx * 7.62 + 1.4, D - WALL - 22.0, D - WALL - 1.5,
                                  FLOOR + C3_LIFT + C3_T, FLOOR + C3_LIFT + C3_T + 22) for sx in (-1, 1)]),
    }


# ---------------------------------------------------------------- calcolo delle linguette a scatto
def snap_report(verbose=True):
    """Linguetta = trave a sbalzo a sezione costante (formule classiche degli snap-fit):
    deformazione  eps = 1,5 * t * y / L^2      (y = quanto deve piegarsi per far passare la scheda = CLIP_LIP)
    forza in punta P = b * t^2 * E * eps / (6 L)
    forza per far entrare la scheda W = P * (mu + tan a) / (1 - mu * tan a), a = inclinazione della rampa del dentino.
    L e' la parte che flette davvero: dalla cima del rinforzo alla meta' del dentino. Ritorna False se una linguetta
    supera la deformazione ammessa per MATERIALE."""
    E, eps_max = MATERIALI[MATERIALE]
    ok = True
    ta = CLIP_LIP / CLIP_LIP_T  # rampa: si sposta di CLIP_LIP mentre la scheda scende di CLIP_LIP_T
    if verbose:
        print(f"Linguette ({MATERIALE}, deformazione ammessa {eps_max * 100:.1f}%):")
    for s in staffe_info():
        back, zt = staffa_levels(s)
        L = (s["front"] + 0.1 + CLIP_LIP_T / 2) - (zt + CLIP_ROOT)
        eps = 1.5 * CLIP_T * CLIP_LIP / L ** 2
        for b in sorted({c[2] for c in s["clips"]}):
            P = b * CLIP_T ** 2 * E * eps / (6 * L)
            Wn = P * (ATTRITO + ta) / (1 - ATTRITO * ta)
            n = len(s["clips"])
            tot = Wn * n
            bad = eps > eps_max
            ok &= not bad
            if verbose:
                print(f"  {s['name']:5s}: L {L:4.1f} mm, t {CLIP_T} mm, largh. {b} mm -> deformazione {eps * 100:.2f}%"
                      f"{'  <-- TROPPO: si rompe' if bad else ''}, forza per inserire la scheda ~{tot:.0f} N"
                      f" ({tot / 9.81:.1f} kg) con {n} linguette")
    return ok


def assembly_check(body, lid, staffe_m):
    """Simula i movimenti del montaggio, nell'ordine della guida, e controlla che niente urti."""
    dm = dummies()
    ok = True
    comp = {"oled": dm["oled_scheda"] + dm["oled_vetro"] + dm["oled_saldature"],
            "touch": dm["ttp223"] + dm["ttp223_saldature"]}
    c3 = dm["c3"] + dm["c3_usb"]
    # la C3 si monta inclinata: la USB-C entra nel foro, poi si abbassa il davanti oltre i fermi della culla.
    # Qui al contrario, dalla posizione finale: alza il davanti di 8 gradi (perno sul bordo di sotto, dietro),
    # tira fuori la USB in avanti, poi su
    pz = FLOOR + C3_LIFT
    def c3_pose(ang, dy, dz):  # dy -0,25: prima la scheda va avanti nel gioco della culla, poi si inclina
        return c3.translate([0, -(D - WALL), -pz]).rotate([-ang, 0, 0]).translate([0, D - WALL - 0.25 + dy, pz + dz])
    c3_poses = [c3_pose(a, 0, 0) for a in np.linspace(0, 8, 17)] + \
               [c3_pose(8, -dy, 0) for dy in np.linspace(0.5, C3_USB_OUT + 0.5, 6)] + \
               [c3_pose(8, -C3_USB_OUT - 0.5, dz) for dz in np.linspace(0.5, 30, 60)]
    steps = [("ESP32-C3 nella culla (inclinata)", c3_poses, body)]
    def lift(m, dz_max):
        return [m.translate([0, 0, dz]) for dz in np.arange(0.5, abs(dz_max) + 0.01, 0.5) * np.sign(dz_max)]
    for s, m in zip(staffe_info(), staffe_m):  # staffa con il componente dentro, avvicinata da sotto al coperchio
        steps.append((f"staffa {s['name']} sotto il coperchio", lift(m + comp[s["name"]], -30), lid))
    # coperchio con staffe e componenti che scende sul corpo con matrice e C3 gia' montate
    moving = union([lid] + list(staffe_m) + list(comp.values()))
    static = union([body, dm["matrice"], c3])
    steps.append(("coperchio che si chiude", lift(moving, 30), static))
    for name, poses, st in steps:
        hit = next(((i, v) for i, mv in enumerate(poses) if (v := (mv ^ st).volume()) > 0.01), None)
        if hit:
            print(f"ERRORE montaggio: {name}: urta al passo {hit[0] + 1} di {len(poses)} ({hit[1]:.2f} mm3)")
            ok = False
        else:
            print(f"Montaggio ok: {name}")
    return ok


# ---------------------------------------------------------------- provini da stampare prima
def make_provini():
    """Pezzetti da stampare in pochi minuti prima della custodia:
    - 3 provini del dente della matrice (gioco 0,2 / 0,3 / 0,4 mm, 1 / 2 / 3 tacche sul fianco): si infila il bordo
      di sotto della matrice e si sceglie il gioco giusto (TONGUE_G). Stesso profilo del corpo: gradino, dente, nervatura;
    - la linguetta dell'OLED con il suo pezzo di base, per provare lo scatto sul bordo della scheda vera."""
    parts = []
    yb = MF + MX_D + MX_TAPE
    for i, g in enumerate((0.2, 0.3, 0.4)):
        x0 = i * 20.0
        p = box(x0, x0 + 15, 0, yb + 2.0, 0, 2.0)                                  # base
        p = p + box(x0, x0 + 15, 0, MF + MX_D - 1, 2.0 - 0.01, 3.0)                # gradino (alto 1 mm)
        p = p + box(x0, x0 + 15, SLOT_Y[0] + g, SLOT_Y[1] - g, 3.0 - 0.01, 3.0 + MX_SLOT_H - g)  # dente
        p = p + box(x0, x0 + 15, yb, yb + 2.0, 2.0 - 0.01, 3.0 + 6)                # nervatura dietro
        for k in range(i + 1):                                                     # tacche: 1, 2, 3
            p = p - box(x0 + 2 + k * 2.5, x0 + 3.2 + k * 2.5, -1, 1.0, 1.0, 3.5)
        parts.append(p)
    s = {s_["name"]: s_ for s_ in staffe_info()}["oled"]
    m = make_staffa(s)
    zt = staffa_levels(s)[1]
    # solo l'angolo con una linguetta e il ripiano del fermo: ritaglio della staffa vera
    x, side, cw = s["clips"][0]
    e = s["y"] + side * s["size"][1] / 2
    cut = box(x - cw / 2 - 3, x + cw / 2 + 3, min(e - 6, e + 6), max(e - 6, e + 6), zt - STAFFA_T - 1, s["front"] + 5)
    clip = (m ^ cut).translate([-x, -e, -(zt - STAFFA_T)]).translate([75, 8, 0])
    parts.append(clip)
    return union(parts)


def check(body, lid, staffe):
    ok = True
    pairs = [("corpo", body, "coperchio", lid), ("staffe", staffe, "coperchio", lid), ("staffe", staffe, "corpo", body)]
    for an, a, bn, b in pairs:
        v = (a ^ b).volume()
        if v > 0.01:
            print(f"ERRORE: {an} e {bn} si compenetrano di {v:.2f} mm3")
            ok = False
    for name, d in dummies().items():
        for pname, part in (("corpo", body), ("coperchio", lid), ("staffe", staffe)):
            v = (d ^ part).volume()
            if v > 0.01:
                print(f"ERRORE: {name} tocca il {pname} ({v:.2f} mm3)")
                ok = False
    # montaggio: la matrice deve poter scendere dritta dall'alto fino al suo posto senza toccare il corpo
    sweep = box(-MX_W / 2, MX_W / 2, MF, MF + MX_D, MZ0, HB + 40) \
        - box(-MX_W / 2 - 1, MX_W / 2 + 1, SLOT_Y[0], SLOT_Y[1], MZ0 - 1, MZ0 + MX_SLOT_H)  # la fessura sotto e' aperta
    v = (sweep ^ body).volume()
    if v > 0.01:
        print(f"ERRORE: la matrice non si riesce a calare nel corpo ({v:.2f} mm3)")
        ok = False
    for name, m in (("corpo", body), ("coperchio", lid), ("staffe", staffe)):
        if m.status().name != "NoError" or m.genus() < 0:
            print("ERRORE: mesh non valida:", name)
            ok = False
    return ok


# ---------------------------------------------------------------- esportazione
def to_trimesh(m):
    import trimesh
    mesh = m.to_mesh()
    return trimesh.Trimesh(vertices=np.asarray(mesh.vert_properties)[:, :3], faces=np.asarray(mesh.tri_verts), process=True)


def render(meshes, path, elev, azim, title, size=(1200, 760)):
    """Piccolo renderer con z-buffer (proiezione ortogonale) + contorni: niente dipendenze grafiche."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    e, a = math.radians(elev), math.radians(azim)
    cam = np.array([math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)])
    right = np.cross(-cam, [0, 0, 1.0])
    right /= np.linalg.norm(right)
    up = np.cross(right, -cam)
    light = cam + 0.6 * up + 0.3 * right
    light /= np.linalg.norm(light)

    tris, cols, norms = [], [], []
    for tm, color in meshes:
        t = tm.vertices[tm.faces]
        n = tm.face_normals
        tris.append(t)
        norms.append(n)
        cols.append(np.tile(matplotlib.colors.to_rgb(color), (len(t), 1)))
    tris, cols, norms = np.concatenate(tris), np.concatenate(cols), np.concatenate(norms)
    keep = norms @ cam > -1e-6  # le facce girate dall'altra parte non si vedono
    tris, cols, norms = tris[keep], cols[keep], norms[keep]

    sx, sy, sz = tris @ right, tris @ up, tris @ cam
    w, h = size
    pad = 40
    x0, x1, y0, y1 = sx.min(), sx.max(), sy.min(), sy.max()
    k = min((w - 2 * pad) / (x1 - x0), (h - 2 * pad) / (y1 - y0))
    px = (sx - (x0 + x1) / 2) * k + w / 2
    py = h / 2 - (sy - (y0 + y1) / 2) * k

    zbuf = np.full((h, w), -np.inf)
    img = np.ones((h, w, 3))
    nbuf = np.zeros((h, w, 3))
    shade = 0.38 + 0.62 * np.clip(norms @ light, 0, 1)
    for i in range(len(tris)):
        xs, ys, zs = px[i], py[i], sz[i]
        bx0, bx1 = max(int(xs.min()), 0), min(int(xs.max()) + 2, w)
        by0, by1 = max(int(ys.min()), 0), min(int(ys.max()) + 2, h)
        if bx0 >= bx1 or by0 >= by1:
            continue
        gx, gy = np.meshgrid(np.arange(bx0, bx1) + 0.5, np.arange(by0, by1) + 0.5)
        (ax_, bx_, cx_), (ay_, by_, cy_) = xs, ys
        den = (by_ - cy_) * (ax_ - cx_) + (cx_ - bx_) * (ay_ - cy_)
        if abs(den) < 1e-9:
            continue
        l1 = ((by_ - cy_) * (gx - cx_) + (cx_ - bx_) * (gy - cy_)) / den
        l2 = ((cy_ - ay_) * (gx - cx_) + (ax_ - cx_) * (gy - cy_)) / den
        l3 = 1 - l1 - l2
        inside = (l1 >= -1e-4) & (l2 >= -1e-4) & (l3 >= -1e-4)
        z = l1 * zs[0] + l2 * zs[1] + l3 * zs[2]
        sub = zbuf[by0:by1, bx0:bx1]
        upd = inside & (z > sub)
        sub[upd] = z[upd]
        img[by0:by1, bx0:bx1][upd] = cols[i] * shade[i]
        nbuf[by0:by1, bx0:bx1][upd] = norms[i]

    # contorni: dove cambia la normale o la profondita'
    filled = np.isfinite(zbuf)
    zf = np.where(filled, zbuf, zbuf[filled].min() - 50)
    edge = np.zeros((h, w), bool)
    for dy, dx in ((0, 1), (1, 0)):
        n1, n2 = nbuf[: h - dy, : w - dx], nbuf[dy:, dx:]
        z1, z2 = zf[: h - dy, : w - dx], zf[dy:, dx:]
        e_ = ((n1 * n2).sum(-1) < 0.85) | (np.abs(z1 - z2) > 1.2 / k * 3)
        edge[: h - dy, : w - dx] |= e_
    img[edge & filled] *= 0.35

    fig = plt.figure(figsize=(w / 100, h / 100), dpi=100)
    fig.figimage(img)
    fig.text(0.5, 0.96, title, ha="center", fontsize=16)
    fig.savefig(path)
    plt.close(fig)


def main():
    out = Path(__file__).resolve().parent
    body, lid = make_body(), make_lid()
    staffe_m = [make_staffa(s) for s in staffe_info()]
    staffe = union(staffe_m)
    print(f"Misure esterne: {W:.1f} x {D:.1f} x {HB + LID:.1f} mm (largo x profondo x alto)")
    ok = check(body, lid, staffe)
    ok &= snap_report()
    if "--veloce" not in sys.argv:
        ok &= assembly_check(body, lid, staffe_m)
    to_trimesh(make_provini()).export(out / "provini.stl")

    lid_print = lid.rotate([180, 0, 0]).translate([0, D, HB + LID])  # faccia in su -> sul piatto
    to_trimesh(body).export(out / "corpo.stl")
    to_trimesh(lid_print).export(out / "coperchio.stl")
    # staffe: piedini in su, barretta sul piatto, una accanto all'altra
    flat = []
    # (staffe ricostruite: riusare quelle passate per assembly_check fa andare in crash manifold3d 3.3.2)
    for i, s in enumerate(staffe_info()):
        m = make_staffa(s)
        zt = staffa_levels(s)[1]
        flat.append(m.translate([-s["x"], -s["y"] + i * 45, -(zt - STAFFA_T)]))
    to_trimesh(union(flat)).export(out / "staffe.stl")
    print("Scritti corpo.stl, coperchio.stl, staffe.stl e provini.stl")

    if "--no-png" not in sys.argv:
        dm = dummies()
        parts = [(to_trimesh(dm["matrice"]), "#c0392b"), (to_trimesh(dm["c3"] + dm["c3_usb"]), "#1f6feb"),
                 (to_trimesh(dm["oled_scheda"] + dm["oled_vetro"]), "#2c3e50"), (to_trimesh(dm["ttp223"]), "#e67e22")]
        b, l = to_trimesh(body), to_trimesh(lid)
        render([(b, "#ecebe6"), (l, "#8d8d8d"), parts[0]], out / "anteprima_fronte.png", 22, -62, "Montata (matrice in rosso, LED a filo della faccia davanti)")
        render([(b, "#ecebe6"), (l, "#8d8d8d")], out / "anteprima_dietro.png", 25, 125, "Da dietro (USB-C)")
        pin = to_trimesh(dm["c3_pin_fili"] + dm["c3_pin_sotto"] + dm["matrice_pin"])
        render([(b, "#ecebe6")] + parts[:2] + [(pin, "#f1c40f")], out / "anteprima_interno.png", 48, -60,
               "Corpo: matrice, ESP32-C3 e in giallo lo spazio per pin e fili")
        st = to_trimesh(staffe)
        render([(l, "#8d8d8d")] + parts[2:], out / "anteprima_coperchio_sotto.png", -50, -60, "Coperchio visto da sotto (senza staffe)")
        pin2 = to_trimesh(dm["oled_pin_fili"] + dm["ttp223_pin_fili"])
        render([(l, "#8d8d8d"), (st, "#27ae60")] + parts[2:] + [(pin2, "#f1c40f")], out / "anteprima_staffe.png", -50, -60,
               "Coperchio da sotto: staffe (verdi), in giallo lo spazio per pin e fili")
        for s_ in staffe_info():
            comp = dm["oled_scheda"] + dm["oled_vetro"] if s_["name"] == "oled" else dm["ttp223"]
            render([(to_trimesh(make_staffa(s_)), "#27ae60"), (to_trimesh(comp), "#2c3e50")],
                   out / f"anteprima_staffa_{s_['name']}.png", 40, -60,
                   f"Staffa {'OLED' if s_['name'] == 'oled' else 'touch'}: la scheda entra a scatto tra ripiani e dentini")
        print("Scritte le anteprime PNG")
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
