"""Regentest: Strahlen von oben auf das zusammengebaute Gerät.

Jeder Strahl kommt senkrecht oder bis 30° geneigt von oben. Er darf zuerst
nur eine Außenfläche treffen (Gehäuse, Haube, Platte, Knopf, Glas, Kragen,
Boden, Füße). Trifft er zuerst ein inneres Teil (Platine, Zelle, Träger,
Kabel ...), führt von oben ein offener Weg ins Gerät: Das ist ein Leck.

python regen.py [--selbsttest]   (--selbsttest: Decklippe entfernt, muss scheitern)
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

AUSSEN = {"gehaeuse", "front", "platte", "drehknopf", "achsbund", "display", "kragen", "boden", "fuesse"}
ABSICHT = {"usb_buchse"}     # gewollte Öffnung: die Buchse selbst
RASTER = 2.0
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
    xs = np.arange(-BREITE / 2 - 6, BREITE / 2 + 6, RASTER)
    ys = np.arange(-TIEFE / 2 - 6, TIEFE / 2 + 6, RASTER)
    gx, gy = np.meshgrid(xs, ys)
    ziel = np.column_stack([gx.ravel(), gy.ravel(), np.full(gx.size, 30.0)])
    lecks, absicht, gesamt = [], 0, 0
    treffer_je_teil = {}
    for r in richtungen():
        start = ziel - r * 200.0
        richt = np.repeat(r[None, :], len(start), axis=0)
        orte, strahl, dreieck = m.ray.intersects_location(start, richt, multiple_hits=False)
        gesamt += len(start)
        for o, s_, t in zip(orte, strahl, dreieck):
            n = namen[teil[t]]
            treffer_je_teil[n] = treffer_je_teil.get(n, 0) + 1
            if n in AUSSEN:
                continue
            if n in ABSICHT:
                absicht += 1
                continue
            lecks.append({"teil": n, "ort": [round(float(c), 1) for c in o], "richtung": [round(float(c), 2) for c in r]})
    return {"strahlen": gesamt, "raster_mm": RASTER, "winkel": list(WINKEL), "treffer_je_teil": treffer_je_teil,
            "lecks": len(lecks), "lecks_beispiele": lecks[:20], "buchse_getroffen": absicht}


def ohne_decklippe(gehaeuse):
    """Gegentest: Decklippe entfernt, die Fuge über der Haube liegt offen."""
    import teile as T
    return gehaeuse.cut(kasten(-300, 300, T.Y_HAUBE - SCHATTEN - 0.01, 300, H - 3, H + 1))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--variante", default=EMPFEHLUNG)
    ap.add_argument("--selbsttest", action="store_true")
    a = ap.parse_args()
    druck, zukauf = Z.baue(a.variante)
    alle = {**druck, **zukauf}
    if a.selbsttest:
        alle["gehaeuse"] = (ohne_decklippe(alle["gehaeuse"][0]), alle["gehaeuse"][1])
    erg = pruefen(alle)
    ziel = pathlib.Path(__file__).resolve().parent / "ausgabe" / (
        f"regen-{a.variante}{'-selbsttest' if a.selbsttest else ''}.json")
    ziel.write_text(json.dumps(erg, indent=1, ensure_ascii=False), encoding="utf-8")
    print(json.dumps({k: v for k, v in erg.items() if k != "lecks_beispiele"}, indent=1, ensure_ascii=False))
    for l in erg["lecks_beispiele"][:10]:
        print(" Leck:", l)
    print("\nKein Strahl erreicht das Innere." if erg["lecks"] == 0 else f"\nFEHLER: {erg['lecks']} Strahlen erreichen das Innere.")
    sys.exit(1 if erg["lecks"] else 0)
