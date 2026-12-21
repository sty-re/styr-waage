"""Regentest: Strahlen von oben auf das zusammengebaute Gerät.

Jeder Strahl kommt senkrecht oder bis 30° geneigt von oben. Er darf zuerst
nur eine Außenfläche treffen (Gehäuse, Haube, Platte, Knopf, Glas, Kragen,
Boden, Füße). Trifft er zuerst ein inneres Teil (Platine, Zelle, Träger,
Kabel ...), führt von oben ein offener Weg ins Gerät: Das ist ein Leck.

Trifft er ein Außenteil tiefer als TIEFE_LOCH unter der Hülle, steckt er in
einer Öffnung. Liegt dort innerhalb von FUGE_NAH ein zweites Außenteil oder
eine Dichtung, ist es eine Fuge, und deren Lippe oder Dichtung prüft
pruefen.py. Sonst ist es ein Loch in der Außenhaut und zählt als Leck.

python regen.py [--platte petg|alu|stein|alle] [--selbsttest] [--haube petg|metall]
(--selbsttest: Front mit den alten, durchgehenden Kernlöchern, muss scheitern)
"""
import argparse
import json
import math
import pathlib
import sys

import numpy as np
import trimesh

import zusammenbau as Z
from geometrie import kasten
from masse import *  # noqa: F401,F403

AUSSEN = {"gehaeuse", "front", "platte", "unterrahmen", "deckplatte", "kleber", "drehknopf", "achsbund", "display",
          "kragen", "boden", "fuesse", "stirnteil"}
ABSICHT = {"usb_buchse"}     # gewollte Öffnung: die Buchse selbst
DICHTUNG = {"dichtband", "knickdichtung", "kleber_stirn"}   # Dichtungen dürfen tief liegen, sie schließen die Fuge
RASTER = 1.5
TIEFE_LOCH = 1.0             # Treffer tiefer als das unter der Hülle: Loch oder Fuge
FUGE_NAH = 0.7               # so nah liegt in einer Fuge das Gegenstück (Fugen 0,2 bis 0,6 mm)
WINKEL = (0.0, 15.0, 30.0)
RICHTUNGEN_JE_KEGEL = 12


def netz(form, tol=0.08):
    p, d = form.tessellate(tol, 0.3)
    return np.array([[q.x, q.y, q.z] for q in p]), np.array(d)


def richtungen():
    erg = []
    for w in WINKEL:
        n = 1 if w == 0 else RICHTUNGEN_JE_KEGEL
        for k in range(n):
            a = 2 * math.pi * k / n
            s = math.sin(math.radians(w))
            erg.append((s * math.cos(a), s * math.sin(a), -math.cos(math.radians(w))))
    return np.array(erg)


def pruefen(alle):
    punkte, flaechen, teil = [], [], []
    namen = []
    versatz = 0
    for i, (name, (form, _)) in enumerate(alle.items()):
        p, d = netz(form)
        punkte.append(p)
        flaechen.append(d + versatz)
        teil.append(np.full(len(d), i))
        namen.append(name)
        versatz += len(p)
    m = trimesh.Trimesh(np.vstack(punkte), np.vstack(flaechen), process=False)
    teil = np.concatenate(teil)
    einzeln = {n: trimesh.Trimesh(p_, f_ - sum(len(q) for q in punkte[:i]), process=False)
               for i, (n, p_, f_) in enumerate(zip(namen, punkte, flaechen))}
    gegenstuecke = [n for n in namen if n in AUSSEN or n in DICHTUNG]

    def in_fuge(o, n):
        for g in gegenstuecke:
            if g == n:
                continue
            _, d, _ = trimesh.proximity.closest_point(einzeln[g], o[None, :])
            if d[0] <= FUGE_NAH:
                return True
        return False
    xs = np.arange(-BREITE / 2 - 6, BREITE / 2 + 6, RASTER)
    ys = np.arange(-TIEFE / 2 - 6, TIEFE / 2 + 6, RASTER)
    gx, gy = np.meshgrid(xs, ys)
    ziel = np.column_stack([gx.ravel(), gy.ravel(), np.full(gx.size, 30.0)])
    from geometrie import koerper
    import math as _m
    k = 2 - _m.sqrt(2)
    t = TIEFE_LOCH
    huelle = koerper(t, H - t, FASE - t * k, H - t / COS, FASE - t * k, Z_UNTEN + t)
    p_h, d_h = netz(huelle, 0.1)
    huelle_netz = trimesh.Trimesh(p_h, d_h, process=True)
    lecks, absicht, gesamt, fuge = [], 0, 0, 0
    treffer_je_teil = {}
    for r in richtungen():
        start = ziel - r * 200.0
        richt = np.repeat(r[None, :], len(start), axis=0)
        orte, strahl, dreieck = m.ray.intersects_location(start, richt, multiple_hits=False)
        gesamt += len(start)
        tief = huelle_netz.contains(orte) if len(orte) else []
        for o, s_, t_, ti in zip(orte, strahl, dreieck, tief):
            n = namen[teil[t_]]
            treffer_je_teil[n] = treffer_je_teil.get(n, 0) + 1
            if (n in AUSSEN and not ti) or n in DICHTUNG:
                continue
            if n in AUSSEN and in_fuge(o, n):
                fuge += 1
                continue
            if n in ABSICHT or (n == "gehaeuse" and abs(o[0] - RP["reset_x"]) < 3.5
                                and abs(o[2] - RP["reset_z"]) < 3.5 and o[1] < -TIEFE / 2 + WAND + 0.5):
                absicht += 1          # Buchse und Nadelloch: waagerecht in der Rückwand, gewollt
                continue
            lecks.append({"teil": n, "ort": [round(float(c), 1) for c in o], "richtung": [round(float(c), 2) for c in r]})
    return {"strahlen": gesamt, "raster_mm": RASTER, "winkel": list(WINKEL), "treffer_je_teil": treffer_je_teil,
            "in_fugen_vor_lippe_oder_dichtung": fuge,
            "lecks": len(lecks), "lecks_beispiele": lecks[:20], "buchse_getroffen": absicht}


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--variante", default=EMPFEHLUNG)
    ap.add_argument("--platte", default="alle", choices=list(PLATTE_ARTEN) + ["alle"])
    ap.add_argument("--selbsttest", action="store_true")
    ap.add_argument("--haube", default="petg", choices=["petg", "metall"])
    a = ap.parse_args()
    arten = ["petg"] if a.selbsttest and a.platte == "alle" else (PLATTE_ARTEN if a.platte == "alle" else [a.platte])
    lecks = 0
    for art in arten:
        if a.haube == "metall":
            import metallhaube as MH
            druck, zukauf = MH.baue(a.variante, art)
        else:
            druck, zukauf = Z.baue(a.variante, art)
        alle = {**druck, **zukauf}
        if a.selbsttest:
            import teile as T
            alle["front"] = (T.front(a.variante, alte_bohrung=True), alle["front"][1])
        erg = pruefen(alle)
        zusatz = ("" if art == "petg" else f"-{art}") + ("-metall" if a.haube == "metall" else "")
        ziel = pathlib.Path(__file__).resolve().parent / "ausgabe" / (
            f"regen-{a.variante}{zusatz}{'-selbsttest' if a.selbsttest else ''}.json")
        ziel.write_text(json.dumps(erg, indent=1, ensure_ascii=False), encoding="utf-8")
        print(art, json.dumps({k: v for k, v in erg.items() if k != "lecks_beispiele"}, ensure_ascii=False))
        for l in erg["lecks_beispiele"][:10]:
            print(" Leck:", l)
        lecks += erg["lecks"]
    print("\nKein Strahl erreicht das Innere." if lecks == 0 else f"\nFEHLER: {lecks} Strahlen erreichen das Innere.")
    sys.exit(1 if lecks else 0)
