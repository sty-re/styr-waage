"""Metallhaube: die Haube (Teil gehaeuse) aus Metall, im Laserschmelzen (SLM) gedruckt.

python metallhaube.py            # STEP und STL der Metallhaube, Stirnteil und Resethalter nach ausgabe/
python metallhaube.py --pruefen  # nur die Regeln des Verfahrens (Bauraum, Wand, Stützen, Pulver, Gewicht)

Die PETG-Haube bleibt der Standard. Diese Variante ersetzt nur das Teil
gehaeuse und fügt drei Teile hinzu:

- gehaeuse (hier aus 316L): Rückwand, Seitenwände und Deck bis 19 mm vor
  dem Knick. Wand und Deck 2,5 mm, unten innen auf 2,4 mm gefräst wie
  die PETG-Haube (Passleiste), Dome mit geschnittenem M3.
- stirnteil (PETG): das vordere Stück der PETG-Haube mit Zungen, Leiste und
  Dichtband am Knick. Um die Antenne des Moduls bleibt so 15 mm kein Metall.
  Eine Zunge an jeder Seite greift innen in die Metallwand.
- resethalter (PETG): Zunge und Stege des Resets, die in Metall nicht
  federn würden, von innen an die Rückwand geklebt.
- erdung (Zukaufteil): Ringöse unter dem Dom hinten mittig, Litze zum
  Testpunkt TP4 (GND) der Rückplatine.

pruefen.py, regen.py und bilder.py nehmen die Variante mit --haube metall.
"""
import argparse
import json
import math
import pathlib

import cadquery as cq

import teile as T
import zusammenbau as Z
from geometrie import V, _mit_fase, abziehen, kasten, polygon_yz, vereinige, walze
from masse import *  # noqa: F401,F403

MH = M["metallhaube"]
HAUT = MH["haut"]
PASS_H = MH["passleiste_hoehe"]
RAND_OE = MH["rand_durchbruch"]
KRAGEN_MEHR = MH["kragen_spiel"] - LIPPE_LUFT   # so viel größer als der PETG-Durchbruch
Y_TRENN = MH["trennung_y"]
FUGE_M = MH["fuge"]
FASE_M = MH["fase"]
FALZ_L = MH["falz_laenge"]
AUFMASS = MH["aufmass"]
DOM_RM = MH["dom_r"]
RESET_MEHR = MH["reset_ruhe"] - T.RESET_RUHE        # Zunge so viel weiter hinten als in der PETG-Haube
ERDUNG = tuple(MH["erdung_dom"])
OESE_D = MH["oese_dicke"]
Y_INNEN_HINTEN = -(TIEFE / 2 - HAUT)                # Innenfläche der Rückwand aus Metall
WERKSTOFF = MH["werkstoff"]
DICHTE = MH["dichte"]

AUSGABE = pathlib.Path(__file__).resolve().parent / "ausgabe"


def y_metall(trennung=Y_TRENN):
    return trennung - FUGE_M / 2


def y_stirn(trennung=Y_TRENN):
    return trennung + FUGE_M / 2


def innen_metall(luft=0.0):
    """Hohlraum der Metallhaube (Wand HAUT), um luft verkleinert."""
    return T.gehaeuse_innen(luft - (WAND - HAUT))


def _fase_unten(k):
    """Ring an der Fuge zum Boden: äußere Kante um k unter 45° brechen (z = Z_BODEN)."""
    from geometrie import umriss
    s = cq.Sketch().rect(BREITE - 2 * k, TIEFE - 2 * k).vertices().fillet(ECK - k)
    kegel = cq.Workplane().workplane(offset=Z_BODEN).placeSketch(s).extrude(k + 0.01, taper=-45).val()
    return umriss(-1, Z_BODEN - 0.01, Z_BODEN + k).cut(kegel)


def _fase_trennung(y, k, nach_vorn):
    """Kanten der Trennfuge an Deck und Seitenwänden brechen (45°, k). nach_vorn: Fläche zeigt nach +y."""
    s = 1 if nach_vorn else -1
    teile = [polygon_yz([(y - s * k, H + 0.01), (y + s * 0.01, H + 0.01), (y + s * 0.01, H - k)], -300, 300)]
    for sx in (-1, 1):
        teile.append(_bruch(sx * BREITE / 2, y, Z_BODEN - 1, H + 1, sx, nach_vorn, k))
    return teile


def _bruch(x, y, z0, z1, sx, vorn, k):
    """Senkrechte Kante bei (x, y) um k brechen."""
    sy = 1 if vorn else -1
    pts = [(x + sx * 0.01, y - sy * k), (x + sx * 0.01, y + sy * 0.01), (x - sx * k, y + sy * 0.01)]
    return cq.Workplane().workplane(offset=z0).polyline(pts).close().extrude(z1 - z0).val()


def _fasen_metall(y_vorn):
    """Fasen der Metallhaube: unten zum Boden, vorn an der Trennfuge."""
    k = FASE_M
    teile = [_fase_unten(k),
             polygon_yz([(y_vorn - k, H + 0.01), (y_vorn + 0.01, H + 0.01), (y_vorn + 0.01, H - k)], -300, 300)]
    for sx in (-1, 1):
        teile.append(_bruch(sx * BREITE / 2, y_vorn, Z_BODEN - 1, H + 1, sx, True, k))
    return teile


def _dom_richtung(x, y):
    if abs(y) < 100:
        return (x / abs(x), 0.0)
    if abs(x) < 60:
        return (0.0, y / abs(y))
    lang = math.hypot(abs(x) - (BREITE / 2 - ECK), abs(y) - (TIEFE / 2 - ECK))
    return ((abs(x) - (BREITE / 2 - ECK)) / lang * math.copysign(1, x),
            (abs(y) - (TIEFE / 2 - ECK)) / lang * math.copysign(1, y))


def _dom_schatten(x, y, rand=1.0):
    """Streifen vom Dom zur Wand, quer zur Wand begrenzt: dort bleibt die Passleiste ungefräst."""
    rx, ry = _dom_richtung(x, y)
    b = DOM_RM + rand
    k = cq.Solid.makeBox(b + 20.0, 2 * b, PASS_H + 3, pnt=V(-b, -b, Z_BODEN - 2))
    return k.rotate(V(0, 0, 0), V(0, 0, 1), math.degrees(math.atan2(ry, rx))).translate(V(x, y, 0))


def dome_metall(trennung=Y_TRENN):
    """Dome der Metallhaube: alle des Gehäuses hinter der Trennfuge."""
    return [(x, y) for x, y in T.DOME_GEHAEUSE if y < y_metall(trennung) - DOM_RM - 1.0]


def dome_stirnteil(trennung=Y_TRENN):
    return [(x, y) for x, y in T.DOME_GEHAEUSE if (x, y) not in dome_metall(trennung)]


def haube_metall(druck=False, trennung=Y_TRENN):
    """Metallhaube im Gerätesystem. druck=True: mit Aufmaß auf den Frässflächen, kleinen Bohrungen und Opfersteg."""
    a = AUFMASS if druck else 0.0
    yv = y_metall(trennung)
    aussen = _mit_fase(0, H, FASE, Z_BODEN - 5, FASE_HOCH).intersect(
        kasten(-300, 300, -300, yv + a, Z_BODEN - a, 300))
    teile = [aussen.cut(innen_metall())]
    band = kasten(-300, 300, -300, 300, Z_BODEN - 1, Z_BODEN + PASS_H)
    # Passleiste unten: innen 2,4 mm wie die PETG-Haube (gefräst), die Lippe des Bodens hat 0,2 mm Luft
    teile.append(aussen.intersect(band).cut(T.gehaeuse_innen(a)))
    # Rand um den Durchbruch: mindestens 2,4 mm dick, Sitz des Kragens
    teile.append(T.oe(RAND_OE, H_INNEN, H - 0.01).intersect(kasten(-300, 300, -300, yv + a, 0, 300)))
    # Dome mit Steg zur Wand; am Erdungsdom endet der Dom um die Öse höher
    for x, y in dome_metall(trennung):
        rx, ry = _dom_richtung(x, y)
        z0 = Z_BODEN + OESE_D + 0.1 if (x, y) == ERDUNG and not druck else Z_BODEN - a
        teile.append(walze(x, y, DOM_RM, z0, H - HAUT + 0.01))
        teile.append(walze(x + 3.0 * rx, y + 3.0 * ry, DOM_RM - 1.0, z0, H - HAUT + 0.01))   # greift 0,4 mm in die Haut
    # Rippen neben der USB-Buchse (wie in der PETG-Haube, an die dünnere Wand angesetzt)
    for dx in (-7.5, 7.5):
        x = RP["buchse_x"] + dx
        teile.append(kasten(x - 0.8, x + 0.8, Y_INNEN_HINTEN - 0.01, Y_INNEN_HINTEN + 4.4, T.RP_FREI_O + 0.1,
                            H - HAUT + 0.01))
    if druck:
        # Opfersteg quer über die offene Vorderseite: hält die Seitenwände gegen Verzug, wird beim Fräsen entfernt
        teile.append(kasten(-(BREITE / 2 - 1.0), BREITE / 2 - 1.0, yv - 10.0, yv - 4.0, Z_BODEN - a, Z_BODEN + 3.0))
    form = vereinige(teile).intersect(aussen)

    loecher = [T.oe(KRAGEN_MEHR, H_INNEN - 1, H + 1)]
    if HAUT > WAND and not druck:
        # Ist die Haut dicker als die Wand der PETG-Haube, wird die Passleiste innen auf 2,4 mm gefräst;
        # die Dome bleiben stehen
        ring = T.gehaeuse_innen(0.0).intersect(band).cut(innen_metall())
        loecher.append(abziehen(ring, [_dom_schatten(x, y) for x, y in dome_metall(trennung)]))
    kern = MH["kernloch_druck"] if druck else KT["kernloch"]
    for x, y in dome_metall(trennung):
        z0 = Z_BODEN - a - 1
        loecher.append(walze(x, y, kern / 2, z0, Z_BODEN + 8.0))
    loecher += usb_loecher(druck)
    r_reset = (MH["reset_loch_druck"] if druck else T.RESET_LOCH) / 2
    loecher.append(cq.Solid.makeCylinder(r_reset, 6.0, pnt=V(RP["reset_x"], -TIEFE / 2 - 2, RP["reset_z"]),
                                         dir=V(0, 1, 0)))
    if not druck:
        loecher += _fasen_metall(yv)
    return abziehen(form, loecher)


USB_FREI = 0.2       # Lasche und Unterseite der Buchse halten so viel Abstand zum Metall


def usb_loecher(druck=False):
    """Langloch und Tasche wie in der PETG-Haube, Lasche und Buchse unten 0,2 mm frei vom Metall.

    Im Druckmodell ist das Langloch 0,3 mm kleiner, es wird gefräst.
    """
    x, z = RP["buchse_x"], T.RP_BUCHSE_Z
    sl, sh = RP["schlitz"]
    loecher = T.usb_rueckwand_loecher()
    if druck:
        loecher[0] = T._langloch_y(sl - 2 * AUFMASS, sh - 2 * AUFMASS, x, z, -TIEFE / 2 - 1,
                                   RP["buchse_vorderkante_y"] + 0.01)
    f = USB_FREI
    yb, bb = RP["buchse_vorderkante_y"], RP["buchse_breite"]
    lx0, lx1 = RP["lasche_x"]
    y_innen = Y_INNEN_HINTEN
    loecher.append(kasten(lx0 - f, lx1 + f, yb - 0.01, y_innen + 1, RP["unterseite_z"] - f, T.RP_O + f))
    loecher.append(kasten(x - bb / 2 - f, x + bb / 2 + f, yb - 0.01, y_innen + 1, T.RP_O - f, T.RP_O + 0.5))
    return loecher


def stirnteil(trennung=Y_TRENN):
    """Vorderes Stück der PETG-Haube mit Zungen, Leiste und den beiden vorderen Domen, dazu der Falz."""
    ys = y_stirn(trennung)
    g = T.gehaeuse()
    form = g.intersect(kasten(-300, 300, ys, 300, -100, 300))
    # Falz: Zunge innen an der Seitenwand des Metalls, 0,2 mm Luft, oben 45° (druckt kopfüber ohne Stützen)
    z0 = Z_BODEN + PASS_H + 0.3
    z1 = H - HAUT - 3.2              # unter der Innenfase der Metallhaube, sonst läuft die Zunge oben spitz aus
    y0 = trennung - FALZ_L
    # Oberkante eine 45°-Ebene, die vorn unter das Deck des Stirnteils läuft
    y_dach = ys + H_INNEN - z1                    # dort erreicht die 45°-Kante das Deck des Stirnteils
    y_ende = max(ys + 3.0, y_dach + 1.0)
    keil = polygon_yz([(y0, z0), (y_ende, z0), (y_ende, H_INNEN + 0.01), (y_dach, H_INNEN + 0.01),
                       (y0, z1 - (ys - y0))], -300, 300)
    xa = BREITE / 2 - HAUT - LIPPE_LUFT           # die Seitenwände sind hier gerade
    xw = BREITE / 2 - WAND + 0.1                  # in die Seitenwand des Stirnteils
    falz = []
    for sx in (-1, 1):
        falz.append(kasten(min(sx * xa, sx * (xa - LIPPE)), max(sx * xa, sx * (xa - LIPPE)), -300, 300, -100, 300)
                    .intersect(keil))
        if xw > xa:                               # Haut dicker als die Wand des Stirnteils: Steg bis an dessen Wand
            falz.append(kasten(min(sx * xw, sx * (xa - LIPPE)), max(sx * xw, sx * (xa - LIPPE)), ys, 300, -100, 300)
                        .intersect(keil))
    falz = vereinige(falz)
    teile = [form, falz]
    form = vereinige(teile)
    return abziehen(form, _fase_trennung(ys, T.KANTENBRUCH, nach_vorn=False))


def resethalter():
    """Zunge und Stege des Resets aus PETG, mit einer Platte von innen an die Rückwand geklebt.

    Gegenüber der PETG-Haube sitzt die Zunge RESET_MEHR weiter hinten: Die Ruheluft zum Stößel ist
    0,4 statt 0,1 mm, weil die gedruckte Rückwand ±0,3 mm steht.
    """
    x = RP["reset_x"]
    b = T.RESET_ZUNGE_B / 2
    z0, z1 = T.RESET_ZUNGE_Z
    zunge = T.reset_zunge().translate(V(0, -RESET_MEHR, 0))
    zunge = zunge.intersect(kasten(-300, 300, Y_INNEN_HINTEN + 0.05, 300, -300, 300))
    platte = kasten(x - b, x + b, Y_INNEN_HINTEN + 0.05, Y_INNEN_HINTEN + 1.25, z1 - 0.3, z1 + 3.0)
    return vereinige([zunge, platte])


def erdung():
    """Ringöse M3 unter dem Erdungsdom und Litze zum Testpunkt TP4 (GND) auf der Rückplatine."""
    x, y = ERDUNG
    oese = walze(x, y, 3.0, Z_BODEN + 0.05, Z_BODEN + 0.05 + OESE_D).cut(
        walze(x, y, 1.6, Z_BODEN - 1, Z_BODEN + 2)).fuse(
        kasten(x + 2.4, x + 6.0, y - 1.5, y + 1.5, Z_BODEN + 0.05, Z_BODEN + 0.05 + OESE_D))
    tx, ty = MH["erdung_tp"]
    rp_o = T.RP_O
    weg = [(x + 5.0, y, Z_BODEN + 1.15), (x + 6.4, y + 3.0, Z_BODEN + 4.0), (6.4, -112.0, rp_o + 1.5),
           (tx - 6.0, ty - 3.0, rp_o + 1.6), (tx, ty, rp_o + 0.7)]
    return vereinige([oese, Z._kette(weg, 0.6)])


KLEBER_TIEF = 0.8          # so tief unter der Außenfläche endet der Kleber in der Trennfuge


def kleber_stirn(trennung=Y_TRENN):
    """Kleber in der Trennfuge: schließt sie unter der Oberfläche, wie die Kleberfuge der Platten.

    Auf dem Deck gibt es unter der Fuge keine Lippe (sie ließe sich am Stirnteil nicht ohne Stützen
    drucken). Der Kleber füllt die Fuge deshalb in der ganzen Wandstärke, nur die oberen 0,8 mm
    bleiben als sichtbare Schattenfuge offen.
    """
    innen = _mit_fase(KLEBER_TIEF, H - KLEBER_TIEF, FASE, Z_BODEN - 5, FASE_HOCH)
    spalt = kasten(-300, 300, y_metall(trennung) + 0.01, y_stirn(trennung) - 0.01, Z_BODEN + 0.6, 300)
    return innen.intersect(spalt).cut(innen_metall(-0.1)).cut(T.oe(KRAGEN_MEHR, H_INNEN - 1, H + 1))


# Zusammenbau -------------------------------------------------------------

def baue(variante, platte="petg", trennung=Y_TRENN):
    """Wie zusammenbau.baue, die Haube aus Metall mit Stirnteil, Resethalter und Erdung."""
    druck, zukauf = Z.baue(variante, platte)
    druck["gehaeuse"] = (haube_metall(trennung=trennung), "metall")
    druck["stirnteil"] = (stirnteil(trennung), "stirn")
    druck["resethalter"] = (resethalter(), "boden")
    zukauf["erdung"] = (erdung(), "kabel")
    zukauf["kleber_stirn"] = (kleber_stirn(trennung), "kleber")
    return druck, zukauf


def sicht(alle):
    """Gehäuse, Stirnteil und Resethalter als ein Teil gehaeuse, für die Prüfungen der PETG-Haube."""
    s = dict(alle)
    g = alle["gehaeuse"][0].fuse(alle["stirnteil"][0], alle["resethalter"][0])
    s["gehaeuse"] = (g, alle["gehaeuse"][1])
    del s["stirnteil"], s["resethalter"]
    return s


def drucklage(name, form):
    if name in ("stirnteil", "resethalter"):
        form = form.rotate(V(0, 0, 0), V(1, 0, 0), 180)       # Deck oder Platte auf dem Bett
        bb = form.BoundingBox()
        return form.translate(V(-(bb.xmin + bb.xmax) / 2, -(bb.ymin + bb.ymax) / 2, -bb.zmin))
    if name == "gehaeuse":
        return baulage(form)
    return Z.drucklage(name, form)


def baulage(form):
    """Baulage im Laserschmelzen: wie eingebaut, Unterkante der Wände auf der Bauplatte, Deck oben."""
    bb = form.BoundingBox()
    return form.translate(V(-(bb.xmin + bb.xmax) / 2, -(bb.ymin + bb.ymax) / 2, -bb.zmin))


FARBE_EDELSTAHL = (0.62, 0.62, 0.63)


def farbe_metall(rolle, schema, variante):
    """Farben wie zusammenbau.farbe, dazu Edelstahl gestrahlt und das Stirnteil im Ton der Front."""
    if rolle == "metall":
        return FARBE_EDELSTAHL
    if rolle == "stirn":
        return Z.farbe("front", schema, variante)
    return Z.farbe(rolle, schema, variante)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--pruefen", action="store_true")
    a = ap.parse_args()
    import metallpruefung as MP
    erg = MP.verfahren_pruefen()
    (AUSGABE / "pruefung-metallhaube-verfahren.json").write_text(json.dumps(erg, indent=1, ensure_ascii=False),
                                                                encoding="utf-8")
    print(json.dumps(erg, indent=1, ensure_ascii=False))
    if not a.pruefen:
        AUSGABE.mkdir(exist_ok=True)
        fertig = haube_metall()
        roh = haube_metall(druck=True)
        cq.exporters.export(Z.spiegeln(fertig), str(AUSGABE / "haube-metall.step"))
        cq.exporters.export(Z.spiegeln(baulage(roh)), str(AUSGABE / "haube-metall-druck.stl"),
                            tolerance=0.02, angularTolerance=0.1)
        cq.exporters.export(Z.spiegeln(roh), str(AUSGABE / "haube-metall-druck.step"))
        for name, form in (("stirnteil", stirnteil()), ("resethalter", resethalter())):
            cq.exporters.export(Z.spiegeln(form), str(AUSGABE / f"{name}.step"))
            cq.exporters.export(Z.spiegeln(drucklage(name, form)), str(AUSGABE / f"{name}.3mf"),
                                tolerance=0.02, angularTolerance=0.1)
        for art in PLATTE_ARTEN:
            druck, zukauf = baue(EMPFEHLUNG, art)
            asm = cq.Assembly(name=f"styr-waage-{EMPFEHLUNG}-metall")
            for name, (form, rolle) in list(druck.items()) + list(zukauf.items()):
                asm.add(Z.spiegeln(form), name=name, color=cq.Color(*farbe_metall(rolle, "graphit", EMPFEHLUNG)))
            zusatz = "" if art == "petg" else f"-{art}"
            asm.export(str(AUSGABE / f"zusammenbau-{EMPFEHLUNG}{zusatz}-metall.step"))
            print("geschrieben:", art)
        print("geschrieben: haube-metall.step, haube-metall-druck.stl/.step, stirnteil, resethalter")

