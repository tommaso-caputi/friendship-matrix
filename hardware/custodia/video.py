"""
Video del montaggio della friendship matrix (pezzi veri presi da custodia.py + componenti semplificati).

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
def matrice():
    x0, y0, z0 = -c.MX_W / 2, c.MF, c.MZ0
    blk = c.MX_W / 4
    bodies, dots_off, dots_on, sockets = [], [], [], []
    heart = [".##..##.", "########", "########", "########", ".######.", "..####..", "...##...", "........"]
    for b in range(4):
        bx0 = x0 + b * blk + 0.3
        bodies.append(c.box(bx0, bx0 + blk - 0.6, y0 + 0.4, y0 + 7.5, z0, z0 + c.MX_H))
        cx = bx0 + (blk - 0.6) / 2
        for r in range(8):
            for col in range(8):
                x = cx - 14 + col * 4
                z = z0 + c.MX_H / 2 + 14 - r * 4
                dot = c.cyl(0, 0, 0, 0.6, 1.5).rotate([90, 0, 0]).translate([x, y0 + 0.5, z])
                (dots_on if heart[r][col] == "#" else dots_off).append(dot)
        for zz in (z0 + 2, z0 + c.MX_H - 4.5):  # zoccoli neri
            sockets.append(c.box(bx0 + 3, bx0 + blk - 3.6, y0 + 7.5, y0 + 10.4, zz, zz + 2.5))
    pcb = c.box(x0, -x0, y0 + 10.4, y0 + 12.0, z0, z0 + c.MX_H)
    pins = [c.box(c.MX_W / 2 - 1, c.MX_W / 2 + c.MX_PIN_OUT, y0 + 11.0, y0 + 11.64,
                  z0 + c.MX_H / 2 + k * 2.54 - 0.32, z0 + c.MX_H / 2 + k * 2.54 + 0.32) for k in range(-2, 3)]
    header = c.box(c.MX_W / 2 - 2.5, c.MX_W / 2, y0 + 12.0, y0 + 13.0, z0 + c.MX_H / 2 - 6.5, z0 + c.MX_H / 2 + 6.5)
    return {
        "blocchi": (pv_mesh(c.union(bodies)), "#efece4"),
        "led_spenti": (pv_mesh(c.union(dots_off)), "#d8d4cb"),
        "led_cuore": (pv_mesh(c.union(dots_on)), "#d8d4cb"),
        "zoccoli": (pv_mesh(c.union(sockets) + header), "#202020"),
        "pcb": (pv_mesh(pcb), "#1f5fae"),
        "pin": (pv_mesh(c.union(pins)), "#d4af37"),
    }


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
    dm = c.dummies()
    ox, oy = c.OLED_C
    front = c.HB + c.OLED_GLASS_T - c.OLED_GLASS_THICK - 0.2
    pin_y = oy + c.OLED_PCB_SHIFT + c.OLED_BOARD[1] / 2 - c.OLED_PIN_FROM_EDGE
    pins = [c.box(ox + k * 2.54 - 0.32, ox + k * 2.54 + 0.32, pin_y - 0.32, pin_y + 0.32, front - 1.6 - 8, front - 1.6)
            for k in (-1.5, -0.5, 0.5, 1.5)]
    tx, ty = c.TOUCH_C
    tz = c.HB + c.LID - c.TOUCH_SKIN - c.TOUCH_MOD_T
    tpins = [c.box(tx - c.TOUCH_MOD[0] / 2 + c.TOUCH_PIN_FROM_EDGE - 0.32, tx - c.TOUCH_MOD[0] / 2 + c.TOUCH_PIN_FROM_EDGE + 0.32,
                   ty + k * 2.54 - 0.32, ty + k * 2.54 + 0.32, tz - 8, tz) for k in (-1, 0, 1)]
    return {
        "oled": {"pcb": (pv_mesh(dm["oled_scheda"]), "#1f5fae"), "vetro": (pv_mesh(dm["oled_vetro"]), "#0c0c10"),
                 "pin": (pv_mesh(c.union(pins)), "#d4af37")},
        "touch": {"pcb": (pv_mesh(dm["ttp223"]), "#b8322a"), "pin": (pv_mesh(c.union(tpins)), "#d4af37")},
    }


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
    "matrice": (2.0, 5.0),
    "c3": (5.2, 7.6),
    "cam_sotto": (7.6, 10.0),
    "oled_touch": (10.0, 12.2),
    "staffe": (12.2, 14.4),
    "viti_staffe": (14.4, 16.0),
    "cam_sopra": (16.0, 18.0),
    "coperchio": (18.0, 20.5),
    "viti": (20.5, 22.3),
    "accesa": (23.0, 23.6),
    "fine": 30.0,
}
LID_UP = 105.0  # quota del coperchio durante il montaggio delle staffe

CAPTIONS = [
    (0.0, "Friendship matrix - montaggio"),
    (2.0, "1. La matrice si cala dall'alto: LED contro la cornice, appoggiata sul gradino"),
    (5.2, "2. L'ESP32-C3 entra nella culla dietro, con la USB-C nel foro"),
    (7.6, "3. Il coperchio, visto da sotto"),
    (10.0, "4. OLED e sensore touch nelle loro sedi"),
    (12.2, "5. Le staffe li fermano a scatto"),
    (14.4, "6. Staffe avvitate al coperchio (viti M3 x 6)"),
    (18.0, "7. Il coperchio chiude la matrice: niente viti ne' colla sulla matrice"),
    (20.5, "8. Quattro viti M3 svasate"),
    (23.0, "Fatto!"),
]


def camera(t):
    """Azimut, elevazione, distanza e punto guardato in funzione del tempo."""
    center_box = np.array([0.0, c.D / 2, c.HB / 2])
    center_lid = np.array([0.0, c.D / 2, c.HB + LID_UP - 4])
    az, el, dist, fp = -62.0, 28.0, 330.0, center_box.copy()
    az += 14 * seg(t, 0, T["cam_sotto"][0])                      # piccola rotazione iniziale
    k = seg(t, *T["cam_sotto"]) - seg(t, *T["cam_sopra"])        # 0 sopra, 1 sotto
    el = el + (-38 - el) * k
    az = az + 10 * k
    dist = dist - 60 * k
    fp = fp + (center_lid - fp) * k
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
    mv(c3, 90 * (1 - seg(t, *T["c3"])))
    # coperchio: arriva dall'alto, resta sollevato durante il montaggio delle staffe, poi scende
    come = seg(t, T["c3"][1], T["cam_sotto"][1])
    lid_z = (LID_UP + 150 * (1 - come)) * (1 - seg(t, *T["coperchio"]))
    mv(["coperchio"], lid_z)
    mv(oled + touch, lid_z - 45 * (1 - seg(t, *T["oled_touch"])))
    mv(staffe, lid_z - 45 * (1 - seg(t, *T["staffe"])))
    mv(["viti_staffe"], lid_z - 35 * (1 - seg(t, *T["viti_staffe"])))
    mv(["viti_coperchio"], 60 * (1 - seg(t, *T["viti"])) + (0 if t > T["coperchio"][0] else 400))

    for k in mx:
        actors[k].SetVisibility(t > T["matrice"][0] - 0.01)
    for k in c3:
        actors[k].SetVisibility(t > T["c3"][0] - 0.01)
    actors["viti_staffe"].SetVisibility(t > T["viti_staffe"][0] - 0.01)
    actors["viti_coperchio"].SetVisibility(t > T["viti"][0] - 0.01)
    actors["coperchio"].SetVisibility(t > T["c3"][1])
    for k in oled + touch + staffe:
        actors[k].SetVisibility(t > T["oled_touch"][0] - 0.01 if not k.startswith("staffa") else t > T["staffe"][0] - 0.01)

    # accensione: il cuore diventa rosso e brilla
    on = seg(t, *T["accesa"])
    prop = actors["mx_led_cuore"].GetProperty()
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
    times = [1.0, 3.5, 6.5, 9.0, 11.0, 13.5, 15.5, 19.0, 21.5, 25.0] if prova else \
        [i / FPS for i in range(int(T["fine"] * FPS))]
    if not prova:
        p.open_movie(str(OUT / "montaggio.mp4"), framerate=FPS, quality=8)
    last = None
    for i, t in enumerate(times):
        pose(actors, t)
        pos, fp = camera(t)
        p.camera.position, p.camera.focal_point, p.camera.up = tuple(pos), tuple(fp), (0, 0, 1)
        p.camera.view_angle = 30
        txt = caption(t)
        if txt != last:
            p.add_text(txt, position="upper_left", font_size=17, color="#2b2b2b", name="cap")
            last = txt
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
