"""
Video del montaggio della friendship matrix: pezzi veri presi da custodia.py, matrice, OLED e touch dai modelli di
../componenti/componenti.py, ESP32-C3 semplificata. Segue l'ordine della guida (hardware/matrice.md).

Uso (stesso ambiente di custodia.py, piu' pyvista e imageio-ffmpeg):
  .venv/bin/pip install pyvista imageio imageio-ffmpeg
  .venv/bin/python video.py            # scrive montaggio.mp4
  .venv/bin/python video.py --prova    # pochi fotogrammi PNG per controllare inquadrature
"""

import math
import sys
from pathlib import Path

import numpy as np
import pyvista as pv

import custodia as c

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "componenti"))
import componenti as comp  # noqa: E402

OUT = Path(__file__).resolve().parent
FPS = 30
SIZE = (1280, 720)


# ---------------------------------------------------------------- utilita'
def pv_mesh(m):
    mesh = m.to_mesh()
    v = np.asarray(mesh.vert_properties)[:, :3]
    f = np.asarray(mesh.tri_verts)
    faces = np.hstack([np.full((len(f), 1), 3), f]).ravel()
    return pv.PolyData(v, faces)


def boxes(lst):
    return pv_mesh(c.union(lst))


def ease(t):
    t = min(max(t, 0.0), 1.0)
    return t * t * (3 - 2 * t)


def seg(t, t0, t1):
    return ease((t - t0) / (t1 - t0))


# ---------------------------------------------------------------- componenti semplificati
HEART = [".##..##.", "########", "########", "########", ".######.", "..####..", "...##...", "........"]


def matrice():
    """Modello di componenti.py girato in posizione: LED verso -y a filo della faccia davanti, righe verso l'alto."""
    parts = comp.matrice(accesi=lambda b, col, row: HEART[row][col] == "#")
    colors = {"led": "#d8d4cb", "led_acceso": "#d8d4cb"}  # spenti: si accendono alla fine
    out = {}
    for k, (m, col) in parts.items():
        m = m.rotate([90, 0, 0]).translate([0, c.MF, c.MZ0 + c.MX_H / 2])
        out[k] = (pv_mesh(m), colors.get(k, col))
    return out


def esp32c3():
    z0 = c.FLOOR + c.C3_LIFT
    y1 = c.D - c.WALL
    y0 = y1 - 22.52
    zt = z0 + c.C3_T
    pcb = c.box(-9, 9, y0, y1, z0, zt)
    usb = c.box(-4.5, 4.5, y1 - 7.3, y1 + c.C3_USB_OUT, zt, zt + 3.2)
    chip = c.box(-2.5, 2.5, y0 + 6, y0 + 11, zt, zt + 0.9)
    headers, pins = [], []
    for sx in (-1, 1):
        x = sx * 7.62
        headers.append(c.box(x - 1.27, x + 1.27, y0 + 0.5, y0 + 0.5 + 8 * 2.54, zt, zt + 2.5))
        for k in range(8):
            y = y0 + 0.5 + 1.27 + k * 2.54
            pins.append(c.box(x - 0.32, x + 0.32, y - 0.32, y + 0.32, zt + 2.5, zt + 8.5))
    return {
        "c3_pcb": (pv_mesh(pcb), "#26304a"),
        "c3_usb": (pv_mesh(usb), "#c9ccd1"),
        "c3_neri": (pv_mesh(chip + c.union(headers)), "#1a1a1a"),
        "c3_pin": (pv_mesh(c.union(pins)), "#d4af37"),
    }


def oled_touch():
    """OLED e TTP223 di componenti.py nella loro posizione finale sotto il coperchio."""
    ox, oy = c.OLED_C
    oled_front = c.HB + c.OLED_GLASS_T - c.OLED_GLASS_THICK - 0.2
    tx, ty = c.TOUCH_C
    place = {"oled": (comp.oled(), (ox, oy + c.OLED_PCB_SHIFT, oled_front)),
             "touch": (comp.touch(), (tx, ty, c.HB + c.LID - c.TOUCH_SKIN))}
    return {g: {k: (pv_mesh(m.translate(list(t))), col) for k, (m, col) in parts.items()}
            for g, (parts, t) in place.items()}


def viti_coperchio():
    z1 = c.HB + c.LID
    out = []
    for cx, cy in c.BOSS_POS.values():
        head = c.cyl(cx, cy, z1 - c.SCREW_HEAD / 2 + 0.25, z1 - 0.05, 1.5, c.SCREW_HEAD / 2 - 0.1)
        out.append(head + c.cyl(cx, cy, z1 - 10, z1 - 1, 1.45))
    return pv_mesh(c.union(out))


def viti_staffe():
    out = []
    for s in c.staffe_info():
        zt = c.staffa_levels(s)[1]
        zb = zt - c.STAFFA_T
        for bx in s["boss_x"]:
            out.append(c.cyl(bx, s["y"], zb - 2.0, zb - 0.05, 2.75) + c.cyl(bx, s["y"], zb - 0.1, zb + 6 - 2.0, 1.45))
    return pv_mesh(c.union(out))


# ---------------------------------------------------------------- scena
def build():
    p = pv.Plotter(off_screen=True, window_size=SIZE)
    p.set_background("#f7f6f2", top="#dfe6ee")
    p.enable_anti_aliasing("ssaa")
    p.enable_lightkit()
    P = "#efeae0"  # PLA
    actors = {}

    def add(key, mesh_color, **kw):
        mesh, color = mesh_color
        actors[key] = p.add_mesh(mesh, color=color, smooth_shading=False, specular=0.25, **kw)

    add("corpo", (pv_mesh(c.make_body()), P))
    add("coperchio", (pv_mesh(c.make_lid()), P))
    for s in c.staffe_info():
        add("staffa_" + s["name"], (pv_mesh(c.make_staffa(s)), "#3aa76d"))
    for k, v in matrice().items():
        add("mx_" + k, v)
    for k, v in esp32c3().items():
        add(k, v)
    ot = oled_touch()
    for grp in ("oled", "touch"):
        for k, v in ot[grp].items():
            add(f"{grp}_{k}", v)
    add("viti_coperchio", (viti_coperchio(), "#9ea3aa"))
    add("viti_staffe", (viti_staffe(), "#9ea3aa"))
    return p, actors


# ---------------------------------------------------------------- tempi (secondi)
T = {
    "intro": (0.0, 2.0),
    "matrice": (2.0, 5.5),
    "c3_giu": (5.8, 7.6),      # la C3 scende inclinata, avanti
    "c3_dietro": (7.6, 8.4),   # va indietro: la USB-C entra nel foro
    "c3_piatta": (8.4, 9.2),   # si abbassa il davanti oltre i fermi
    "cam_sotto": (9.2, 11.4),
    "staffe": (11.4, 12.6),    # le staffe arrivano sotto il coperchio, lontane
    "snap": (12.6, 14.6),      # OLED e touch entrano a scatto nelle staffe
    "su": (14.6, 16.4),        # staffa + componente contro il coperchio
    "viti_staffe": (16.4, 18.0),
    "cam_sopra": (18.0, 20.0),
    "coperchio": (20.0, 22.6),
    "viti": (22.6, 24.4),
    "accesa": (25.0, 25.6),
    "fine": 32.0,
}
LID_UP = 170.0   # quota del coperchio durante il montaggio delle staffe
STAFFA_GIU = 55  # quanto stanno sotto il coperchio le staffe mentre ci entrano OLED e touch
SNAP_DA = 30     # da quanto sopra la staffa parte il componente

CAPTIONS = [
    (0.0, "Friendship matrix - montaggio"),
    (2.0, "1. La matrice si cala dall'alto: il dente entra nella fessura tra LED e scheda, LED a filo"),
    (5.8, "2. L'ESP32-C3 entra inclinata: prima la USB-C nel foro..."),
    (8.4, "   ...poi si abbassa il davanti oltre i fermi della culla"),
    (9.2, "3. Il coperchio, visto da sotto"),
    (11.4, "4. OLED e touch entrano a scatto nelle loro staffe"),
    (14.6, "5. Staffa e componente contro il coperchio: vetro nella sua tasca, piazzola sotto il cuore"),
    (16.4, "6. Due viti M3 x 6 per staffa"),
    (20.0, "7. Il coperchio si chiude: la sua barra e il secondo dente fermano la matrice sopra"),
    (22.6, "8. Quattro viti M3 svasate"),
    (25.0, "Fatto!"),
]


def camera(t):
    """Azimut, elevazione, distanza e punto guardato in funzione del tempo."""
    center_box = np.array([0.0, c.D / 2, c.HB / 2])
    center_lid = np.array([0.0, c.D / 2, c.HB + LID_UP - 22])
    az, el, dist, fp = -62.0, 28.0, 330.0, center_box.copy()
    az += 14 * seg(t, 0, T["cam_sotto"][0])                      # piccola rotazione iniziale
    k = seg(t, *T["cam_sotto"]) - seg(t, *T["cam_sopra"])        # 0 sopra, 1 sotto
    el = el + (-38 - el) * k
    az = az + 10 * k
    dist = dist - 60 * k
    fp = fp + (center_lid - fp) * k
    # mentre entra la C3 la camera sale per guardare dentro la scatola, oltre la matrice
    k3 = seg(t, T["c3_giu"][0] - 0.6, T["c3_giu"][0] + 0.4) - seg(t, T["c3_piatta"][1], T["c3_piatta"][1] + 1.0)
    el = el + (64 - el) * k3
    dist = dist - 45 * k3
    fp = fp + np.array([0, 10, -4]) * k3
    # mentre OLED e touch entrano nelle staffe la camera scende quasi di lato (da sotto la base delle staffe li nasconde)
    k2 = seg(t, *T["staffe"]) - seg(t, *T["su"])
    el = el + (-20 - el) * k2
    dist = dist + 20 * k2
    fp = fp + np.array([0, 0, -STAFFA_GIU / 2]) * k2
    # giro finale intorno alla custodia
    g = seg(t, T["viti"][1], T["fine"] - 0.5)
    az = az - 300 * g
    el = el - 12 * g * (1 - g) * 4 * 0.5
    a, e = math.radians(az), math.radians(el)
    pos = fp + dist * np.array([math.cos(e) * math.cos(a), math.cos(e) * math.sin(a), math.sin(e)])
    return pos, fp


def pose(actors, t):
    def mv(keys, dz=0.0, dx=0.0, dy=0.0):
        for k in keys:
            actors[k].SetPosition(dx, dy, dz)

    mx = [k for k in actors if k.startswith("mx_")]
    c3 = [k for k in actors if k.startswith("c3_")]
    oled = [k for k in actors if k.startswith("oled_")]
    touch = [k for k in actors if k.startswith("touch_")]
    staffe = ["staffa_oled", "staffa_touch"]

    mv(mx, 90 * (1 - seg(t, *T["matrice"])))
    # C3: inclinata di 8 gradi (davanti in alto, perno sul bordo di sotto dietro), avanti di 2,5 mm, poi giu',
    # indietro nel foro e infine piatta: lo stesso percorso controllato da custodia.assembly_check
    pivot = (0.0, c.D - c.WALL - 0.25, c.FLOOR + c.C3_LIFT)
    ang = -8.0 * (1 - seg(t, *T["c3_piatta"]))
    dy = -0.25 - (c.C3_USB_OUT + 0.5) * (1 - seg(t, *T["c3_dietro"]))
    dz = 70 * (1 - seg(t, *T["c3_giu"]))
    for k in c3:
        actors[k].SetOrigin(*pivot)
        actors[k].SetOrientation(ang, 0, 0)
        actors[k].SetPosition(0, dy + 0.25, dz)
    # coperchio: arriva dall'alto, resta sollevato durante il montaggio delle staffe, poi scende
    come = seg(t, T["c3_piatta"][1], T["cam_sotto"][1])
    lid_z = (LID_UP + 150 * (1 - come)) * (1 - seg(t, *T["coperchio"]))
    mv(["coperchio"], lid_z)
    st_z = lid_z - STAFFA_GIU * (1 - seg(t, *T["su"])) - 40 * (1 - seg(t, *T["staffe"]))
    mv(staffe, st_z)
    mv(oled + touch, st_z + SNAP_DA * (1 - seg(t, *T["snap"])))
    mv(["viti_staffe"], lid_z - 35 * (1 - seg(t, *T["viti_staffe"])))
    mv(["viti_coperchio"], 60 * (1 - seg(t, *T["viti"])) + (0 if t > T["coperchio"][0] else 400))

    for k in mx:
        actors[k].SetVisibility(t > T["matrice"][0] - 0.01)
    for k in c3:
        actors[k].SetVisibility(t > T["c3_giu"][0] - 0.01)
    actors["viti_staffe"].SetVisibility(t > T["viti_staffe"][0] - 0.01)
    actors["viti_coperchio"].SetVisibility(t > T["viti"][0] - 0.01)
    actors["coperchio"].SetVisibility(t > T["c3_piatta"][1])
    for k in staffe:
        actors[k].SetVisibility(t > T["staffe"][0] - 0.01)
    for k in oled + touch:
        actors[k].SetVisibility(t > T["snap"][0] - 0.01)

    # accensione: il cuore diventa rosso e brilla
    on = seg(t, *T["accesa"])
    prop = actors["mx_led_acceso"].GetProperty()
    col = np.array([0.85, 0.83, 0.80]) * (1 - on) + np.array([1.0, 0.12, 0.08]) * on
    prop.SetColor(*col)
    prop.SetAmbient(0.1 + 0.9 * on)
    prop.SetDiffuse(1.0 - 0.7 * on)


def caption(t):
    txt = CAPTIONS[0][1]
    for t0, s in CAPTIONS:
        if t >= t0:
            txt = s
    return txt


def main():
    p, actors = build()
    prova = "--prova" in sys.argv
    times = [1.0, 4.0, 7.0, 8.2, 9.0, 12.0, 13.6, 15.5, 17.5, 21.0, 23.5, 27.0] if prova else \
        [i / FPS for i in range(int(T["fine"] * FPS))]
    if not prova:
        p.open_movie(str(OUT / "montaggio.mp4"), framerate=FPS, quality=8)
    last = None
    for i, t in enumerate(times):
        pose(actors, t)
        pos, fp = camera(t)
        p.camera.position, p.camera.focal_point, p.camera.up = tuple(pos), tuple(fp), (0, 0, 1)
        p.camera.view_angle = 30
        p.renderer.ResetCameraClippingRange()  # se no taglia gli oggetti vicini dopo che la camera si e' mossa
        txt = caption(t)
        if txt != last:
            p.add_text(txt, position="upper_left", font_size=17, color="#2b2b2b", name="cap")
            last = txt
        p.render()
        if prova:
            p.screenshot(str(OUT / f"_prova_{i:02d}.png"))
        else:
            p.write_frame()
            if i % 90 == 0:
                print(f"{t:5.1f} s")
    p.close()
    print("Fatto:", "PNG di prova" if prova else OUT / "montaggio.mp4")


if __name__ == "__main__":
    main()
