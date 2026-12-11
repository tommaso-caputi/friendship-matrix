"""
Modelli 3D dei componenti della friendship matrix, con le misure di custodia.py (cosi' restano allineati):

  oled.stl     OLED 0,96" SSD1306: scheda 26 x 26, vetro, area visibile, flat piegato, pettine a 4 pin verso il retro
  touch.stl    TTP223 HW-763: scheda 14 x 11 x 1, piazzola del sensore, integrato, LED, 3 fori
  matrice.stl  MAX7219 4 in 1: scheda 132 x 32, 4 blocchi 1088AS (8 x 8 LED), zoccoli, MAX7219, pettine d'ingresso a 90 gradi
  componenti.glb  i tre a colori (si apre con Anteprima/Quick Look sul Mac, o in Blender, PrusaSlicer, ...)

Ogni modello ha l'origine al centro, con la faccia "utile" (vetro, piazzola, LED) verso +z.

Uso (stesso ambiente di custodia.py):
  ../custodia/.venv/bin/python componenti.py
"""

import math
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "custodia"))
import custodia as c  # noqa: E402
from custodia import box, cbox, cyl, union  # noqa: E402

PCB_T = 1.6
FN = 32


def pin_row(n, x0, y, pitch, z0, z1, side=0.64):
    """n pin quadrati in fila lungo x."""
    return union([cbox(x0 + i * pitch, y, side, side, z0, z1) for i in range(n)])


# ---------------------------------------------------------------- OLED 0,96"
def oled():
    """Origine al centro della scheda, faccia della scheda (lato vetro) a z = 0, pin verso +y."""
    w, d = c.OLED_BOARD
    gx, gy = 26.7, 19.26                       # vetro (misura tipica, la tasca nel coperchio ha il gioco)
    gt = c.OLED_GLASS_THICK
    gcy = -c.OLED_PCB_SHIFT                    # centro del vetro: spostato verso il bordo senza pin
    vax, vay = 21.74, 10.86
    vcy = gcy + c.OLED_VA_SHIFT
    parts = {}
    pcb = cbox(0, 0, w, d, -PCB_T, 0)
    for sx in (-1, 1):                          # 4 fori M2 agli angoli
        for sy in (-1, 1):
            pcb = pcb - cyl(sx * (w / 2 - 2.0), sy * (d / 2 - 2.0), -PCB_T - 1, 1, 1.0)
    pin_y = d / 2 - c.OLED_PIN_FROM_EDGE
    for i in range(4):                          # fori dei pin
        pcb = pcb - cyl((i - 1.5) * 2.54, pin_y, -PCB_T - 1, 1, 0.5)
    parts["scheda"] = (pcb, "#1d4fa8")
    parts["biadesivo"] = (cbox(0, gcy, gx - 2, gy - 3, 0, 0.2), "#d9d9d9")
    glass = cbox(0, gcy, gx, gy, 0.2, 0.2 + gt)
    parts["vetro"] = (glass - cbox(0, vcy, vax, vay, 0.2 + gt - 0.05, 0.2 + gt + 1), "#2a2a2a")
    parts["area_visibile"] = (cbox(0, vcy, vax, vay, 0.2 + gt - 0.05, 0.2 + gt - 0.01), "#0b0b14")
    # flat che esce dal vetro sul bordo senza pin e si piega sul retro della scheda
    fy = gcy - gy / 2
    flat = box(-6, 6, -d / 2, fy, 0, 0.15) \
        + box(-6, 6, -d / 2 - 0.15, -d / 2, -PCB_T - 0.15, 0.15) \
        + box(-6, 6, -d / 2 - 0.15, -d / 2 + 6, -PCB_T - 0.15, -PCB_T)
    parts["flat"] = (flat, "#c9822b")
    # pettine 4 pin: plastica sul retro, pin lunghi verso il basso, punte corte sul davanti
    parts["pettine"] = (cbox(0, pin_y, 4 * 2.54, 2.54, -PCB_T - 2.5, -PCB_T), "#151515")
    parts["pin"] = (pin_row(4, -1.5 * 2.54, pin_y, 2.54, -PCB_T - 2.5 - 6.0, 1.0), "#d4af37")
    # componenti sul retro (condensatori, regolatore)
    back = [cbox(x, y, 1.6, 0.8, -PCB_T - 0.5, -PCB_T) for x, y in ((-8, 2), (-5, 2), (5, 2), (8, 2), (-8, -4), (8, -4))]
    back.append(cbox(0, 3, 3.0, 1.6, -PCB_T - 1.1, -PCB_T))   # regolatore SOT-23
    parts["componenti"] = (union(back), "#3b3b3b")
    return parts


# ---------------------------------------------------------------- TTP223 HW-763
def touch():
    """Origine al centro della scheda, piazzola del sensore a z = 0 (verso +z), fori verso -x."""
    w, d = c.TOUCH_MOD
    t = c.TOUCH_MOD_T
    hx = -w / 2 + c.TOUCH_PIN_FROM_EDGE
    pcb = cbox(0, 0, w, d, -t, 0)
    for i in range(3):
        pcb = pcb - cyl(hx, (i - 1) * 2.54, -t - 1, 1, 0.5)
    parts = {"scheda": (pcb, "#c0392b")}
    # piazzola rotonda del sensore (rame stagnato) sul lato senza componenti
    parts["piazzola"] = (cyl(1.5, 0, 0, 0.05, 4.5), "#c9c9c9")
    parts["anelli"] = (union([cyl(hx, (i - 1) * 2.54, 0, 0.05, 0.85) - cyl(hx, (i - 1) * 2.54, -1, 1, 0.5)
                              for i in range(3)]), "#c9c9c9")
    # lato componenti (sotto): integrato TTP223 SOT-23-6, LED, resistenze e condensatore
    parts["integrato"] = (cbox(4.0, 2.0, 3.0, 1.6, -t - 1.1, -t), "#1b1b1b")
    parts["led"] = (cbox(4.5, -3.0, 1.6, 0.8, -t - 0.6, -t), "#f5f5dc")
    parts["passivi"] = (union([cbox(0.5, -3.2, 1.0, 0.5, -t - 0.4, -t), cbox(0.5, 3.2, 1.0, 0.5, -t - 0.4, -t),
                               cbox(-1.5, 0, 0.5, 1.0, -t - 0.4, -t)]), "#7a5c3a")
    return parts


# ---------------------------------------------------------------- matrice MAX7219 4 in 1
def matrice(accesi=None):
    """accesi: funzione (blocco, colonna, riga dall'alto) -> True per i LED da mettere a parte in "led_acceso"
    (per il video). Origine al centro, faccia dei LED a z = 0 (verso +z), retro della scheda a z = -MX_D.
    Strati misurati: blocchi LED, fessura (MX_SLOT_D) con zoccoli e MAX7219, scheda (MX_PCB_T).
    Pettine d'ingresso a +x, pin nel piano della scheda che sporgono di MX_PIN_OUT."""
    W, H, Dm = c.MX_W, c.MX_H, c.MX_D
    pcb_t, slot_d = c.MX_PCB_T, c.MX_SLOT_D
    z_pcb = -Dm + pcb_t                 # faccia davanti della scheda
    z_led = z_pcb + slot_d              # retro dei blocchi LED
    blk = W / 4
    parts = {}
    parts["scheda"] = (box(-W / 2, W / 2, -H / 2, H / 2, -Dm, z_pcb), "#1d4fa8")
    blocks, dots, lit, sockets, chips = [], [], [], [], []
    for i in range(4):
        cx = -W / 2 + blk * (i + 0.5)
        b = cbox(cx, 0, blk - 0.2, H, z_led, 0)
        for j in range(8):              # 8 x 8 LED da 3 mm, passo blk/8, leggermente incassati
            for k in range(8):
                x = cx + (j - 3.5) * blk / 8
                y = (k - 3.5) * H / 8
                b = b - cyl(x, y, -0.3, 1, 1.5)
                (lit if accesi and accesi(i, j, 7 - k) else dots).append(cyl(x, y, -0.3, -0.2, 1.5))
        blocks.append(b)
        # zoccoli: 2 file da 8 lungo i bordi lunghi, a MX_SLOT_H dal bordo (la fessura resta libera)
        for sy in (-1, 1):
            y = sy * (H / 2 - c.MX_SLOT_H - 1.3)
            sockets.append(cbox(cx, y, 8 * 2.54, 2.5, z_pcb, z_led))
        chips.append(cbox(cx, 0, 15.4, 7.5, z_pcb, z_pcb + 2.5))   # MAX7219 SOIC-24
    parts["blocchi_led"] = (union(blocks), "#f2efe6")
    parts["led"] = (union(dots), "#b3001b")
    if lit:
        parts["led_acceso"] = (union(lit), "#b3001b")
    parts["zoccoli"] = (union(sockets), "#151515")
    parts["max7219"] = (union(chips), "#2b2b2b")
    # pettine d'ingresso (VCC GND DIN CS CLK) a 90 gradi: plastica sulla scheda, pin fuori dal lato corto
    zc = z_pcb + 1.25
    parts["pettine"] = (box(W / 2 - 2.5, W / 2, -2.5 * 2.54, 2.5 * 2.54, z_pcb, z_pcb + 2.5), "#151515")
    pins = union([box(W / 2 - 2.0, W / 2 + c.MX_PIN_OUT, (i - 2) * 2.54 - 0.32, (i - 2) * 2.54 + 0.32,
                      zc - 0.32, zc + 0.32) for i in range(5)])
    parts["pin"] = (pins, "#d4af37")
    return parts


# ---------------------------------------------------------------- esportazione
def main():
    import trimesh
    out = Path(__file__).resolve().parent
    # ogni pezzo diventa subito una mesh: riusare un Manifold dopo un'altra operazione fa andare in crash manifold3d 3.3.2
    models = {name: {p: (c.to_trimesh(m), col) for p, (m, col) in f().items()}
              for name, f in (("oled", oled), ("touch", touch), ("matrice", matrice))}
    offsets = {"matrice": (0, 0, 0), "oled": (-40, 45, 0), "touch": (0, 45, 0)}
    scene = trimesh.Scene()
    for name, parts in models.items():
        trimesh.util.concatenate([tm for tm, _ in parts.values()]).export(out / f"{name}.stl")
        for pname, (tm, col) in parts.items():
            t2 = tm.copy()
            t2.apply_translation(offsets[name])
            rgba = np.array([int(col[i:i + 2], 16) for i in (1, 3, 5)] + [255], dtype=np.uint8)
            t2.visual = trimesh.visual.TextureVisuals(material=trimesh.visual.material.PBRMaterial(
                baseColorFactor=rgba, metallicFactor=0.9 if pname == "pin" else 0.0, roughnessFactor=0.6))
            scene.add_geometry(t2, node_name=f"{name}_{pname}")
        mesh = list(parts.values())
        c.render(mesh, out / f"anteprima_{name}.png", 35, -60, f"{name}: davanti")
        c.render(mesh, out / f"anteprima_{name}_retro.png", -35, -60, f"{name}: retro")
    scene.export(out / "componenti.glb")
    print("Scritti oled.stl, touch.stl, matrice.stl, componenti.glb e le anteprime")


if __name__ == "__main__":
    main()
