"""Prüfungen am Zusammenbau und an den Druckteilen.

python pruefen.py [--variante blende] [--selbsttest] [--ohne-druck]

Kollisionen:  Schnittvolumen jedes Teilepaars ist 0.
Luft:         bewegte Teile der Waage mindestens 1,5 mm von allem Festen,
              außer an den Anschlägen.
Überlast:     bei 120 % (Weg UEBERLAST_WEG nach unten) berührt nur der
              Anschlag.
Druckteile:   Überhänge über 45° in Drucklage, Brücken unter 20 mm,
              Mindestwand, Größe auf dem 300 x 300 mm Bett.
--selbsttest: verschiebt den Träger 3 mm nach oben; die Prüfung muss
              dann scheitern.
"""
import argparse
import itertools
import json
import math
import pathlib
import sys

import numpy as np
import trimesh
from OCP.BRepExtrema import BRepExtrema_DistShapeShape

import zusammenbau as Z
from geometrie import V, kasten_f
from masse import *  # noqa: F401,F403

BETT = 300.0
MINDESTWAND = 1.2
BRUECKE_MAX = 20.0
ZUSAMMEN = {  # Paare, die sich berühren dürfen und gemeinsam bewegt werden (keine Luftforderung)
    frozenset(p) for p in [("alu_last", "zelle_mitte"), ("zelle_last", "zelle_mitte"), ("zelle_fest", "zelle_mitte")]}
ANSCHLAG = {frozenset(("fangbolzen", "boden")): FANG_SEITE, frozenset(("traeger", "boden")): FANG_UNTEN,
            frozenset(("zelle_last", "anschlagschraube")): UEBERLAST_WEG}
STOPP_PAARE = {frozenset(("zelle_last", "anschlagschraube")), frozenset(("traeger", "boden"))}


def abstand(a, b):
    d = BRepExtrema_DistShapeShape(a.wrapped, b.wrapped)
    d.Perform()
    return d.Value()


def schnitt(a, b):
    ba, bb = a.BoundingBox(), b.BoundingBox()
    if (ba.xmax < bb.xmin or bb.xmax < ba.xmin or ba.ymax < bb.ymin or bb.ymax < ba.ymin
            or ba.zmax < bb.zmin or bb.zmax < ba.zmin):
        return 0.0
    try:
        return a.intersect(b).Volume()
    except Exception:  # noqa: BLE001
        return float("nan")


# Gewollte Überdeckung: Quetschrippen der D-Bohrung im Knopf auf der Achse (Presssitz)
PRESSSITZ = {frozenset(("drehknopf", "drehgeber")): 5.0,
             # jedes Kabel liegt im Bauraum seines eigenen Steckers
             frozenset(("stecker_akku", "kabel_akku")): 1e9, frozenset(("stecker_zelle", "kabel_zelle")): 1e9}


def kollisionen(alle):
    befunde = []
    for (na, (a, _)), (nb, (b, _)) in itertools.combinations(alle.items(), 2):
        v = schnitt(a, b)
        grenze = PRESSSITZ.get(frozenset((na, nb)), 1e-3)
        if not (v < grenze):
            befunde.append((na, nb, v))
    return befunde


def luft(alle, versatz=0.0):
    """Kleinster Abstand bewegter Teile zu festen Teilen; versatz in z (negativ = nach unten)."""
    erg = []
    bewegt = {n: f.translate(V(0, 0, versatz)) for n, (f, _) in alle.items() if n in Z.BEWEGT}
    fest = {n: f for n, (f, _) in alle.items() if n not in Z.BEWEGT}
    for nb, b in bewegt.items():
        for nf, f in fest.items():
            if frozenset((nb, nf)) in ZUSAMMEN:
                continue
            bb, bf = b.BoundingBox(), f.BoundingBox()
            if (bb.xmax + 6 < bf.xmin or bf.xmax + 6 < bb.xmin or bb.ymax + 6 < bf.ymin or bf.ymax + 6 < bb.ymin
                    or bb.zmax + 6 < bf.zmin or bf.zmax + 6 < bb.zmin):
                continue
            d = abstand(b, f)
            if d < 6:
                erg.append((nb, nf, d))
    return sorted(erg, key=lambda t: t[2])


def usb_stecker():
    """Hüllkörper eines USB-C-Steckers mit Griff 12,5 x 7 mm, um 30° mit der Platine gedreht."""
    from geometrie import in_front
    nu, vu = PL["usb_mitte_n"], PL["usb_v"]
    uu = PL["u_max"] + PL["usb_ueberstand"]
    import cadquery as cq
    form = (cq.Workplane("YZ", origin=(uu, 0, 0)).center(vu, -nu).sketch().rect(12.5, 7.0).vertices()
            .fillet(2.1).finalize().extrude(30).val())
    return in_front(form)


def zusammenbau_pruefen(variante, selbsttest=False):
    druck, zukauf = Z.baue(variante)
    alle = {**druck, **zukauf}
    if selbsttest:
        f, r = alle["traeger"]
        alle["traeger"] = (f.translate(V(0, 0, 3.0)), r)
    erg = {"variante": variante, "selbsttest": selbsttest}
    erg["kollisionen"] = [(a, b, round(v, 3)) for a, b, v in kollisionen(alle)]
    nah = luft(alle)
    erg["luft"] = [(a, b, round(d, 2)) for a, b, d in nah]
    fehler = []
    for a, b, d in nah:
        soll = ANSCHLAG.get(frozenset((a, b)), LUFT)
        if d < soll - 0.02:
            fehler.append(f"Luft {a}/{b} {d:.2f} mm < {soll:.2f} mm")
    weg = UEBERLAST_WEG
    unter_last = luft(alle, -weg)
    erg["ueberlast_weg"] = weg
    erg["ueberlast"] = [(a, b, round(d, 2)) for a, b, d in unter_last[:8]]
    for a, b, d in unter_last:
        if frozenset((a, b)) == frozenset(("zelle_last", "anschlagschraube")):
            if d > 0.02:
                fehler.append(f"Anschlag trägt bei 120 % nicht: {d:.2f} mm")
        elif frozenset((a, b)) in ANSCHLAG:
            continue
        elif d < 0.3:
            fehler.append(f"bei 120 % setzt {a} auf {b} auf ({d:.2f} mm)")
    # Raum unter dem Displaykabel, USB-Stecker
    erg["displaykabel_ueber_boden"] = round(abstand(alle["displaykabel"][0], alle["boden"][0]), 2)
    stecker = usb_stecker()
    erg["usb_stecker_luft"] = {n: round(abstand(stecker, alle[n][0]), 2) for n in ("gehaeuse", "front")}
    for n, d in erg["usb_stecker_luft"].items():
        if d < 0.1:
            fehler.append(f"USB-Stecker stößt an {n}")
    for a, b, v in erg["kollisionen"]:
        fehler.append(f"Kollision {a}/{b}: {v} mm³")
    erg["fehler"] = fehler
    return erg


# Druckteile -----------------------------------------------------------------

def netz(form, tol=0.05):
    p, d = form.tessellate(tol, 0.2)
    return trimesh.Trimesh(np.array([[q.x, q.y, q.z] for q in p]), np.array(d), process=True)


def ueberhang(name, form):
    """Überhänge und Brücken in Drucklage, je B-Rep-Fläche."""
    grenze = math.cos(math.radians(45)) + 1e-3
    zmin = form.BoundingBox().zmin
    zu_steil, bruecken = [], []
    for fl in form.Faces():
        p, d = fl.tessellate(0.05, 0.2)
        if not d:
            continue
        P = np.array([[q.x, q.y, q.z] for q in p])
        D = np.array(d)
        a, b, c = P[D[:, 0]], P[D[:, 1]], P[D[:, 2]]
        n = np.cross(b - a, c - a)
        flaeche = np.linalg.norm(n, axis=1)
        ok = flaeche > 1e-9
        n = n[ok] / flaeche[ok, None]
        flaeche = flaeche[ok] / 2
        zc = ((a + b + c) / 3)[ok][:, 2]
        unten = (n[:, 2] < -grenze) & (zc > zmin + 0.05)
        if not unten.any():
            continue
        waagrecht = n[:, 2] < -0.999
        if (unten & waagrecht).sum() == unten.sum():
            bb = fl.BoundingBox()
            spanne = min(bb.xmax - bb.xmin, bb.ymax - bb.ymin)
            bruecken.append({"z": round(bb.zmin - zmin, 2), "spanne": round(spanne, 2),
                             "mitte": [round((bb.xmin + bb.xmax) / 2, 1), round((bb.ymin + bb.ymax) / 2, 1)]})
        else:
            zu_steil.append({"flaeche_mm2": round(float(flaeche[unten].sum()), 2),
                             "winkel_zur_senkrechten": round(math.degrees(math.asin(
                                 min(1.0, float(-n[unten][:, 2].min())))), 1),
                             "z": round(float(zc[unten].min() - zmin), 2), "typ": fl.geomType()})
    return zu_steil, bruecken


def wandstaerke(form, proben=12000):
    m = netz(form, 0.05)
    rng = np.random.default_rng(1)
    idx = rng.choice(len(m.faces), size=min(proben, len(m.faces)), replace=False)
    start = m.triangles_center[idx] - m.face_normals[idx] * 1e-3
    richtung = -m.face_normals[idx]
    orte, strahl, dreieck = m.ray.intersects_location(start, richtung, multiple_hits=False)
    if len(strahl) == 0:
        return None
    d = np.linalg.norm(orte - start[strahl], axis=1)
    gegen = (m.face_normals[dreieck] * richtung[strahl]).sum(axis=1) > 0.7
    d = d[gegen & (d > 0.05)]
    return {"min": round(float(d.min()), 2), "p1": round(float(np.percentile(d, 1)), 2)} if len(d) else None


def druckteile_pruefen(variante):
    druck, _ = Z.baue(variante)
    erg = {}
    for name, (form, _) in druck.items():
        lage = Z.drucklage(name, form)
        bb = lage.BoundingBox()
        steil, bruecken = ueberhang(name, lage)
        wand = wandstaerke(lage)
        groesse = [round(bb.xmax - bb.xmin, 1), round(bb.ymax - bb.ymin, 1), round(bb.zmax - bb.zmin, 1)]
        fehler = []
        if max(groesse[:2]) > BETT:
            fehler.append("zu groß für das Bett")
        if steil:
            fehler.append(f"{len(steil)} Flächen über 45°")
        for br in bruecken:
            if br["spanne"] >= BRUECKE_MAX:
                fehler.append(f"Brücke {br['spanne']} mm")
        if wand and wand["min"] < MINDESTWAND - 0.05:
            fehler.append(f"Wand {wand['min']} mm")
        erg[name] = {"groesse": groesse, "volumen_cm3": round(form.Volume() / 1000, 1), "ueberhaenge": steil,
                     "bruecken": bruecken, "wand": wand, "fehler": fehler}
    return erg


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--variante", default=EMPFEHLUNG)
    ap.add_argument("--selbsttest", action="store_true")
    ap.add_argument("--ohne-druck", action="store_true")
    a = ap.parse_args()
    bericht = {"zusammenbau": zusammenbau_pruefen(a.variante, a.selbsttest)}
    if not a.ohne_druck and not a.selbsttest:
        bericht["druckteile"] = druckteile_pruefen(a.variante)
    ziel = pathlib.Path(__file__).resolve().parent / "ausgabe" / (
        f"pruefung-{a.variante}{'-selbsttest' if a.selbsttest else ''}.json")
    ziel.parent.mkdir(exist_ok=True)
    ziel.write_text(json.dumps(bericht, indent=1, ensure_ascii=False), encoding="utf-8")
    print(json.dumps(bericht, indent=1, ensure_ascii=False))
    fehler = list(bericht["zusammenbau"]["fehler"])
    for n, e in bericht.get("druckteile", {}).items():
        fehler += [f"{n}: {f}" for f in e["fehler"]]
    print("\nFEHLER:" if fehler else "\nAlle Prüfungen bestanden.")
    for f in fehler:
        print(" -", f)
    sys.exit(1 if fehler else 0)
