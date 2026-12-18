"""Flachkabel von der Rückplatine zur Hauptplatine als Band auf seinem Weg.

Molex Premo-Flex 15167 (0151670419): 24 Leiter im Raster 1,0 mm, 304,8 mm lang,
Typ A. Das Band ist 25 mm breit und wird mit 0,3 mm Dicke gerechnet.

Weg (Gerätesystem, y nach vorn):
- J3 an der Vorderkante der Rückplatine (x = kabel_x), Kontakte oben. Über die
  Anschlagrippe, in einer S-Biegung auf den Boden.
- Am Boden gerade nach vorn, Mitte x = kabel_x, unter der Aluplatte des festen
  Endes hindurch (dort liegen keine Schraubenköpfe), gehalten von Haken.
- Stehende Schlaufe über der vorderen Rippe. Sie nimmt die Überlänge auf.
- Zwei gegensinnige Falten vor der Rippe: die erste legt das Band um 90° nach
  rechts und obenauf, die zweite wieder nach vorn und nach unten. Danach liegt
  die Mitte bei x = kabel_rueck_u, Kontaktseite und Laufrichtung wie vorher.
- Bogen unter der Unterkante der Hauptplatine nach oben in J1 (u = kabel_rueck_u),
  Kontakte zur Platine.

Jede Biegung hat mindestens R_MIN. Molex prüft Premo-Flex mit 20-mal Falten um
180° über 4,00 mm Radius (Datenblatt der Reihe, Faltprüfung); die
Produktspezifikation PS-15167-001 war nicht abrufbar.
"""
import math

import cadquery as cq
from cadquery import Vector as V

import teile as T
from geometrie import polygon_yz, vereinige
from masse import *  # noqa: F401,F403

BREITE_B = 25.0                  # (24 + 1) x 1,0 mm
DICKE_B = 0.3
LAENGE_B = 304.8
EINSTECK = 3.5                   # je Ende im Stecker, gehört nicht zum Weg
R_MIN = 4.0
X_J3, X_J1 = RP["kabel_x"], PL["kabel_rueck_u"]
Z_B = Z_BODEN + 0.05 + DICKE_B / 2          # Mittellinie am Boden
Z_RAUS = Z_B + DICKE_B + 0.3                # nach der zweiten Falte: über dem ersten Lagenstück
Z_OBEN = Z_RAUS + 2 * R_MIN                 # Lage zwischen den Falten
R_FALTE1 = (Z_OBEN - Z_B) / 2
R_FALTE2 = (Z_OBEN - Z_RAUS) / 2
J3_Y, J3_Z = RP["y_max"], T.RP_O + 1.0      # Mund von J3 (Mitte der Kontaktreihe, 2,0 mm hoher Stecker)
J3_RIPPE_Y = RP["anschlag_y"] + 1.6         # Vorderseite der Anschlagrippe
S_WINKEL = 60.0
RIPPE_Y = 56.0                              # vordere Rippe des Bodens
RIPPE_KERBE_O = Z_BODEN + 6.0               # Rippe unter dem Band auf diese Höhe gekürzt
SCHLAUFE_Y = RIPPE_Y - 2 * R_MIN            # hier steigt die Schlaufe auf
FALTE_Y = RIPPE_Y + 2 * R_MIN + 0.5         # Beginn des Faltfelds (25 x 25 je Falte)
J1_N = PL["n_vorderseite"] - 1.0            # Mitte der Kontaktreihe von J1 (2,0 mm hoch)


class Weg:
    """Mittellinie in der y-z-Ebene: Geraden und Bögen, Richtung phi (0 = +y, positiv nach oben drehend)."""

    def __init__(self, y, z, phi=0.0):
        self.p = [(y, z)]
        self.y, self.z, self.phi = y, z, phi
        self.laenge = 0.0
        self.radien = []

    def gerade(self, l):
        if l < -1e-9:
            raise ValueError(f"negative Gerade {l:.2f}")
        self.y += l * math.cos(self.phi)
        self.z += l * math.sin(self.phi)
        self.p.append((self.y, self.z))
        self.laenge += max(l, 0.0)
        return self

    def bis_y(self, y):
        return self.gerade((y - self.y) / math.cos(self.phi))

    def bogen(self, r, winkel_grad):
        w = math.radians(winkel_grad)
        s = 1.0 if w > 0 else -1.0
        cy, cz = self.y - s * r * math.sin(self.phi), self.z + s * r * math.cos(self.phi)
        a0 = self.phi - s * math.pi / 2
        n = max(2, int(abs(winkel_grad) / 5))
        for k in range(1, n + 1):
            a = a0 + w * k / n
            self.p.append((cy + r * math.cos(a), cz + r * math.sin(a)))
        self.y, self.z = self.p[-1]
        self.phi += w
        self.laenge += r * abs(w)
        self.radien.append(r)
        return self

    def koerper(self, x0, x1):
        """Band mit DICKE_B um die Mittellinie, Breite von x0 bis x1."""
        pts = self.p
        links, rechts = [], []
        for i, (y, z) in enumerate(pts):
            a = pts[max(i - 1, 0)]
            b = pts[min(i + 1, len(pts) - 1)]
            ty, tz = b[0] - a[0], b[1] - a[1]
            l = math.hypot(ty, tz) or 1.0
            ny, nz = -tz / l, ty / l
            links.append((y + ny * DICKE_B / 2, z + nz * DICKE_B / 2))
            rechts.append((y - ny * DICKE_B / 2, z - nz * DICKE_B / 2))
        return polygon_yz(links + rechts[::-1], x0, x1)


def j1_mund():
    """Mund von J1 an der Unterkante der Hauptplatine und Richtung in J1 hinein (y, z)."""
    y, z = punkt(X_J1, PL["v_max"], J1_N)[1:]
    return y, z, (-COS, SIN)


def weg_hinten(hub):
    """Von J3 bis zum Beginn des Faltfelds. hub: Höhe der geraden Stücke der Schlaufe."""
    w = Weg(J3_Y, J3_Z)
    w.bis_y(J3_RIPPE_Y + 0.3)
    s = math.radians(S_WINKEL)
    w.bogen(R_MIN, -S_WINKEL)
    w.gerade((J3_Z - Z_B - 2 * R_MIN * (1 - math.cos(s))) / math.sin(s))
    w.bogen(R_MIN, S_WINKEL)
    w.bis_y(SCHLAUFE_Y)
    w.bogen(R_MIN, 90).gerade(hub).bogen(R_MIN, -180).gerade(hub).bogen(R_MIN, 90)
    w.bis_y(FALTE_Y)
    return w


def weg_vorn():
    """Vom Ende des Faltfelds bis J1: gerade, dann Bogen nach oben in J1."""
    yj, zj, _ = j1_mund()
    winkel = 180.0 - math.degrees(math.atan2(SIN, COS))      # von +y bis Richtung -v
    r = (zj - Z_RAUS) / (1 - math.cos(math.radians(winkel)))
    y_t = yj - r * math.sin(math.radians(winkel))
    w = Weg(FALTE_Y + BREITE_B, Z_RAUS)
    w.bis_y(y_t)
    w.bogen(r, winkel)
    return w


def faltfeld_laenge():
    """Länge der Mittellinie im Faltfeld: Einlauf, Falte, Querstück, Falte, Auslauf."""
    s45 = math.sin(math.radians(45))
    return (BREITE_B / 2 + math.pi * R_FALTE1 / s45 + (X_J1 - X_J3) + math.pi * R_FALTE2 / s45 + BREITE_B / 2)


def weglaenge(hub):
    return weg_hinten(hub).laenge + faltfeld_laenge() + weg_vorn().laenge


def hub_soll():
    """Höhe der Schlaufe, bei der das Kabel genau aufgeht, und die kleinste Höhe über der gekürzten Rippe."""
    nutzbar = LAENGE_B - 2 * EINSTECK
    hub = (nutzbar - weglaenge(0.0)) / 2
    return hub, nutzbar


def _falte(a, laenge, r, z_achse, seite):
    """Halbe Zylinderschale um die Faltlinie ab Punkt a (x, y) in Richtung (1, 1); seite +1 links oben, -1 rechts unten."""
    schale = (cq.Solid.makeCylinder(r + DICKE_B / 2, laenge, pnt=V(0, 0, 0), dir=V(1, 0, 0))
              .cut(cq.Solid.makeCylinder(r - DICKE_B / 2, laenge + 2, pnt=V(-1, 0, 0), dir=V(1, 0, 0))))
    halb = cq.Solid.makeBox(laenge, 20, 40, pnt=V(0, 0 if seite > 0 else -20, -20))
    return schale.intersect(halb).rotate(V(0, 0, 0), V(0, 0, 1), 45).translate(V(a[0], a[1], z_achse))


def _flach(punkte, z):
    return (cq.Workplane().workplane(offset=z - DICKE_B / 2).polyline(punkte).close().extrude(DICKE_B).val())


def band(hub=None):
    """Das Band als Körper und seine Kennwerte."""
    if hub is None:
        hub, _ = hub_soll()
    h = weg_hinten(hub)
    v = weg_vorn()
    a0, a1 = X_J3 - BREITE_B / 2, X_J3 + BREITE_B / 2
    b0, b1 = X_J1 - BREITE_B / 2, X_J1 + BREITE_B / 2
    y0, y1 = FALTE_Y, FALTE_Y + BREITE_B
    diag = BREITE_B * math.sqrt(2)
    teile = [
        h.koerper(a0, a1),
        _flach([(a0, y0), (a1, y0), (a1, y1)], Z_B),                    # Einlauf bis zur ersten Faltlinie
        _falte((a0, y0), diag, R_FALTE1, Z_B + R_FALTE1, +1),
        _flach([(a0, y0), (b0, y0), (b1, y1), (a1, y1)], Z_OBEN),       # Querstück obenauf
        _falte((b0, y0), diag, R_FALTE2, Z_RAUS + R_FALTE2, -1),
        _flach([(b0, y0), (b0, y1), (b1, y1)], Z_RAUS),                 # Auslauf nach der zweiten Faltlinie
        v.koerper(b0, b1),
    ]
    kennwerte = {
        "laenge_weg": round(h.laenge + faltfeld_laenge() + v.laenge, 1),
        "laenge_weg_ohne_schlaufe": round(weglaenge(0.0), 1),
        "laenge_nutzbar": round(LAENGE_B - 2 * EINSTECK, 1),
        "schlaufe_hub": round(hub, 1),
        "schlaufe_oben_z": round(Z_B + 2 * R_MIN + hub + DICKE_B / 2, 1),
        "radien": sorted({round(r, 2) for r in h.radien + v.radien + [R_FALTE1, R_FALTE2]}),
        "falten_ab_j1": falten_ab_j1(),
    }
    return vereinige(teile), kennwerte


def falten_ab_j1():
    """Lage der beiden Faltlinien auf der Mittellinie, gemessen vom Mund von J1 aus (für den Zusammenbau)."""
    s45 = math.sin(math.radians(45))
    vorn = weg_vorn().laenge + BREITE_B / 2
    f2 = vorn + math.pi * R_FALTE2 / s45 / 2
    f1 = vorn + math.pi * R_FALTE2 / s45 + (X_J1 - X_J3) + math.pi * R_FALTE1 / s45 / 2
    return [round(f2 + EINSTECK, 0), round(f1 + EINSTECK, 0)]


def haken(x_kante, seite, y, z_oben):
    """Haken am Rand des Bands: Pfosten außen, Nase 1,5 mm über den Rand, Unterseite 45°.

    seite -1: Haken links vom Band (Nase zeigt nach +x), +1: rechts (Nase nach -x).
    z_oben: Oberseite des Bands. Am Rand bleiben 0,3 mm, an der Nasenspitze 1,8 mm.
    """
    s = seite
    xp, xo, xt = x_kante + s * 0.3, x_kante + s * 2.3, x_kante - s * 1.5
    pts = [(xo, Z_BODEN - 0.01), (xp, Z_BODEN - 0.01), (xp, z_oben), (xt, z_oben + 1.8),
           (xt, z_oben + 2.4), (xo, z_oben + 2.4)]
    w = cq.Workplane("XZ", origin=(0, y + 2.0, 0)).polyline(pts).close().extrude(4.0)
    return w.val()


HAKEN_Y_HINTEN = (-80.0, -2.0, 22.0)
HAKEN_Y_VORN = (95.0,)


def alle_haken():
    oben_h = Z_B + DICKE_B / 2
    oben_v = Z_RAUS + DICKE_B / 2
    a0, a1 = X_J3 - BREITE_B / 2, X_J3 + BREITE_B / 2
    b0, b1 = X_J1 - BREITE_B / 2, X_J1 + BREITE_B / 2
    erg = []
    for y in HAKEN_Y_HINTEN:
        erg += [haken(a0, -1, y, oben_h), haken(a1, +1, y, oben_h)]
    for y in HAKEN_Y_VORN:
        erg += [haken(b0, -1, y, oben_v), haken(b1, +1, y, oben_v)]
    return erg


if __name__ == "__main__":
    import json
    hub, nutzbar = hub_soll()
    print(json.dumps({"hub": round(hub, 2), "nutzbar": nutzbar, "weg_ohne_schlaufe": round(weglaenge(0.0), 1),
                      "j1": [round(c, 2) for c in j1_mund()[:2]], "vorn_r": None}, ensure_ascii=False))
    form, k = band()
    print(k, round(form.Volume(), 1))
