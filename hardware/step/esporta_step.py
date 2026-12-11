"""
File STEP della friendship matrix, per aprirli in un CAD (SolidWorks, Fusion, FreeCAD, Onshape, ...).

  montaggio.step   tutto montato, con nomi e colori: corpo, coperchio, staffe, matrice, OLED, touch, ESP32-C3 (semplificata)
  corpo.step, coperchio.step, staffa_oled.step, staffa_touch.step   i pezzi da stampare, nella posizione di montaggio
  provini.step     i provini, come si stampano
  matrice.step, oled.step, touch.step   i componenti da soli (origine al centro, faccia utile verso +z)

I pezzi nascono come mesh (custodia.py e componenti.py lavorano con manifold3d): qui ogni mesh diventa un solido
OpenCascade e i triangoli sullo stesso piano vengono uniti in un'unica faccia, quindi le facce piane sono vere facce.
Le superfici curve (fori, spigoli arrotondati) restano a faccette: vanno bene per controllare ingombri e incastri,
non per modificarle come feature.

Uso (stesso ambiente di custodia.py, piu' OpenCascade):
  ../custodia/.venv/bin/pip install cadquery-ocp
  ../custodia/.venv/bin/python esporta_step.py
"""

import sys
import time
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "custodia"))
sys.path.insert(0, str(HERE.parent / "componenti"))
import custodia as c  # noqa: E402
import componenti as comp  # noqa: E402

from OCP.BRep import BRep_Builder  # noqa: E402
from OCP.BRepBuilderAPI import (BRepBuilderAPI_MakeFace, BRepBuilderAPI_MakePolygon,  # noqa: E402
                                BRepBuilderAPI_MakeSolid, BRepBuilderAPI_Sewing)
from OCP.gp import gp_Pnt  # noqa: E402
from OCP.IFSelect import IFSelect_RetDone  # noqa: E402
from OCP.Quantity import Quantity_Color, Quantity_TOC_RGB  # noqa: E402
from OCP.ShapeFix import ShapeFix_Shape, ShapeFix_Solid  # noqa: E402
from OCP.ShapeUpgrade import ShapeUpgrade_UnifySameDomain  # noqa: E402
from OCP.STEPCAFControl import STEPCAFControl_Writer  # noqa: E402
from OCP.STEPControl import STEPControl_AsIs, STEPControl_Writer  # noqa: E402
from OCP.TCollection import TCollection_ExtendedString  # noqa: E402
from OCP.TDataStd import TDataStd_Name  # noqa: E402
from OCP.TDocStd import TDocStd_Document  # noqa: E402
from OCP.TopAbs import TopAbs_SHELL  # noqa: E402
from OCP.TopExp import TopExp_Explorer  # noqa: E402
from OCP.TopLoc import TopLoc_Location  # noqa: E402
from OCP.TopoDS import TopoDS, TopoDS_Compound  # noqa: E402
from OCP.XCAFDoc import XCAFDoc_ColorType, XCAFDoc_DocumentTool  # noqa: E402


def solid(manifold):
    """Mesh chiusa -> solido (uno per ogni pezzo staccato) con le facce complanari unite."""
    return solid_tm(c.to_trimesh(manifold))


def solid_tm(tm):
    V = tm.vertices
    sew = BRepBuilderAPI_Sewing(1e-4)
    for f in tm.faces:
        poly = BRepBuilderAPI_MakePolygon(gp_Pnt(*V[f[0]]), gp_Pnt(*V[f[1]]), gp_Pnt(*V[f[2]]), True)
        mf = BRepBuilderAPI_MakeFace(poly.Wire(), True)
        if mf.IsDone():
            sew.Add(mf.Face())
    sew.Perform()
    comp_ = TopoDS_Compound()
    bb = BRep_Builder()
    bb.MakeCompound(comp_)
    exp = TopExp_Explorer(sew.SewedShape(), TopAbs_SHELL)
    while exp.More():
        ms = BRepBuilderAPI_MakeSolid(TopoDS.Shell(exp.Current()))
        fix = ShapeFix_Solid(ms.Solid())
        fix.Perform()
        bb.Add(comp_, fix.Solid())
        exp.Next()
    u = ShapeUpgrade_UnifySameDomain(comp_, True, True, True)
    u.Build()
    fix = ShapeFix_Shape(u.Shape())  # ripara i bordi rimasti dopo l'unione delle facce
    fix.Perform()
    return fix.Shape()


def write_step(shape, path):
    w = STEPControl_Writer()
    w.Transfer(shape, STEPControl_AsIs)
    assert w.Write(str(path)) == IFSelect_RetDone, path


def write_assembly(items, path, name):
    """items: lista di (nome, shape, colore '#rrggbb'). Un assieme STEP con nomi e colori."""
    doc = TDocStd_Document(TCollection_ExtendedString("XmlOcaf"))
    st = XCAFDoc_DocumentTool.ShapeTool_s(doc.Main())
    ct = XCAFDoc_DocumentTool.ColorTool_s(doc.Main())
    asm = st.NewShape()
    TDataStd_Name.Set_s(asm, TCollection_ExtendedString(name))
    for nm, shape, col in items:
        lab = st.AddShape(shape, False)
        TDataStd_Name.Set_s(lab, TCollection_ExtendedString(nm))
        r, g, b = (int(col[i:i + 2], 16) / 255 for i in (1, 3, 5))
        ct.SetColor(lab, Quantity_Color(r, g, b, Quantity_TOC_RGB), XCAFDoc_ColorType.XCAFDoc_ColorSurf)
        cl = st.AddComponent(asm, lab, TopLoc_Location())
        TDataStd_Name.Set_s(cl, TCollection_ExtendedString(nm))
    st.UpdateAssemblies()
    w = STEPCAFControl_Writer()
    w.SetColorMode(True)
    w.SetNameMode(True)
    w.Transfer(doc, STEPControl_AsIs)
    assert w.Write(str(path)) == IFSelect_RetDone, path


def main():
    t0 = time.time()
    PLA, STAFFA = "#efeae0", "#3aa76d"
    # pezzi stampati (ognuno rigenerato da zero: manifold3d 3.3.2 va in crash se si riusa un pezzo)
    pezzi = {
        "corpo": (c.make_body(), PLA),
        "coperchio": (c.make_lid(), PLA),
    }
    for s in c.staffe_info():
        pezzi["staffa_" + s["name"]] = (c.make_staffa(s), STAFFA)
    shapes = {}
    for nm, (m, col) in pezzi.items():
        shapes[nm] = solid(m)
        write_step(shapes[nm], HERE / f"{nm}.step")
        print(f"  {nm}.step  ({time.time() - t0:.0f} s)")
    write_step(solid(c.make_provini()), HERE / "provini.step")
    print(f"  provini.step  ({time.time() - t0:.0f} s)")

    # componenti: meno segmenti sui cerchi (256 LED) per tenere leggero il file
    c.FN = 16
    ox, oy = c.OLED_C
    tx, ty = c.TOUCH_C
    place = {
        "matrice": (comp.matrice, lambda m: m.rotate([90, 0, 0]).translate([0, c.MF, c.MZ0 + c.MX_H / 2])),
        "oled": (comp.oled, lambda m: m.translate([ox, oy + c.OLED_PCB_SHIFT, c.HB + c.OLED_GLASS_T - c.OLED_GLASS_THICK - 0.2])),
        "touch": (comp.touch, lambda m: m.translate([tx, ty, c.HB + c.LID - c.TOUCH_SKIN])),
    }
    items = [(nm, shapes[nm], col) for nm, (_, col) in pezzi.items()]
    for nm, (factory, to_place) in place.items():
        # da soli, nel loro sistema di riferimento: un file per componente
        parts = factory()
        bb, whole = BRep_Builder(), TopoDS_Compound()
        bb.MakeCompound(whole)
        for _, (m, _) in parts.items():
            bb.Add(whole, solid(m))
        write_step(whole, HERE / f"{nm}.step")
        # nel montaggio: ogni parte (scheda, vetro, LED, ...) con il suo colore
        for pn, (m, col) in factory().items():
            items.append((f"{nm}_{pn}", solid(to_place(m)), col))
        print(f"  {nm}.step  ({time.time() - t0:.0f} s)")
    dm = c.dummies()
    items.append(("esp32c3_semplificata", solid(dm["c3"] + dm["c3_usb"]), "#26304a"))
    write_assembly(items, HERE / "montaggio.step", "friendship-matrix")
    print(f"  montaggio.step  ({time.time() - t0:.0f} s)")


if __name__ == "__main__":
    main()
