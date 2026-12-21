"""Prüfungen am Zusammenbau und an den Druckteilen.

python pruefen.py [--variante blende] [--platte petg|alu|stein|alle] [--selbsttest ...] [--ohne-druck]
                  [--haube petg|metall]

Kollisionen:  Schnittvolumen jedes Teilepaars ist 0.
Luft:         bewegte Teile der Waage mindestens 1,5 mm von allem Festen,
              außer an den Anschlägen.
Stellungen:   je Platte leer (0 %), mit 5000 g (100 %) und am Anschlag nach
              unten (UEBERLAST_WEG, 95 % der Nennlast) und oben
              (FANG_OBEN_BUEGEL): Am Anschlag berührt nur der Anschlag, sonst
              nichts; überall sonst bleiben 0,3 mm.
Zugang:       Inbus von unten an die Madenschrauben und die Schrauben des
              Anschlags oben, ohne ein Teil zu streifen.
Platten:      PETG, Alu und Stein; Alu und Stein auf dem Unterrahmen mit
              Kleberfuge, Abstand der Antenne zur Platte, Höhe, Gewichte.
Druckteile:   Überhänge über 45° in Drucklage, Brücken unter 20 mm,
              Mindestwand, Größe auf dem 300 x 300 mm Bett.
--selbsttest: verstellt absichtlich ein Teil; die Prüfung muss dann
              scheitern (anschlag: Madenschrauben 0,3 mm tiefer, zugang: Boden
              unter dem Lastende geschlossen).
--haube metall: Haube aus Metall mit Stirnteil (metallhaube.py). Statt der
              Druckbarkeit für FDM gelten für sie die Regeln des Verfahrens
              (metallpruefung.py).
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
from geometrie import V, kasten, kasten_f, walze
from masse import *  # noqa: F401,F403

BETT = 300.0
MINDESTWAND = 1.2
BRUECKE_MAX = 20.0
KLEINST = 1.0          # Überhänge unter 1 mm² (Rundung am Ende des USB-Langlochs in 0,3 mm Haut) zählen nicht
# Gewollt dünn: die Haut vor der USB-Buchse (0,3 mm laut Vorgabe), im Gehäuse um das Langloch
DUENN_GEWOLLT = {"gehaeuse": [((64.0, -130.0), 9.0)]}
ZUSAMMEN = {  # Paare, die sich berühren dürfen und gemeinsam bewegt werden (keine Luftforderung)
    frozenset(p) for p in [("alu_last", "zelle_mitte"), ("zelle_last", "zelle_mitte"), ("zelle_fest", "zelle_mitte"),
                           ("fangschraube", "zelle_mitte")]}
# Gewollt kleinere Luft als LUFT, gemessen in Ruhe an der unbelasteten Zelle
SEITE = {frozenset(("fangbolzen", "boden")), frozenset(("traeger", "boden"))}     # seitliche Anschläge
ANSCHLAG_UNTEN = frozenset(("zelle_last", "anschlagschraube"))
ANSCHLAG_OBEN = frozenset(("fangschraube", "buegel"))
ANSCHLAG = {**{p: FANG_SEITE for p in SEITE}, ANSCHLAG_UNTEN: UEBERLAST_WEG, ANSCHLAG_OBEN: FANG_OBEN_BUEGEL,
            frozenset(("zelle_last", "buegel")): 1.0}   # Kante des Lastblocks zum Biegeradius des Stegs
INBUS_ANSCHLAG, INBUS_FANG = 3.0, 4.0     # Schlüsselweite: Madenschraube M6, Linsenkopf M6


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
             frozenset(("stecker_zelle", "kabel_zelle")): 1e9,
             # das Flachkabel endet im Mund von J1 (Rundung der Bandkante an der Steckerkante)
             frozenset(("stecker_rueck", "kabel_rueck")): 0.05,
             # die Litze kommt aus dem Stecker in J6
             frozenset(("stecker_lautsprecher", "litze")): 1e9,
             # Klemmrippen der Pfosten drücken 0,15 mm in den Lautsprecher (6 Rippen)
             frozenset(("boden", "lautsprecher")): 6.0,
             # das Akkukabel steckt in seiner Buchse auf der Rückplatine (im Bauraum über ihr)
             frozenset(("rp_bauraum", "kabel_akku")): 1e9,
             # die FPC-Kabel laufen durch das Dichtband, der Schaum legt sich um sie
             frozenset(("dichtband", "displaykabel")): 1e9}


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


# USB-C-Stecker (Spezifikation USB Type-C: Steckergehäuse 8,25 x 2,4 mm, 6,65 mm lang;
# die Buchse rastet ab etwa 6,2 mm Einstecktiefe). Griff hier 12,5 x 6,5 mm.
STECKER_LANG, STECKER_RAST = 6.65, 6.2


def usb_stecker():
    """Stecker steckt ganz: Griff liegt an der Rückwand an, Steckergehäuse in der Buchse."""
    import cadquery as cq
    import teile as T
    x, z = RP["buchse_x"], T.RP_BUCHSE_Z
    y_aussen = -TIEFE / 2

    def langloch(b, h, r, y0, y1):
        sk = cq.Sketch().rect(b, h).vertices().fillet(r)
        return cq.Workplane("XZ", origin=(0, y1, 0)).center(x, z).placeSketch(sk).extrude(y1 - y0).val()
    griff = langloch(12.5, 6.5, 2.0, y_aussen - 25.0, y_aussen - 0.001)
    huelse = langloch(8.25, 2.4, 1.19, y_aussen - 0.5, y_aussen + STECKER_LANG)
    tiefe = STECKER_LANG - (RP["buchse_vorderkante_y"] - y_aussen)
    return griff, huelse, tiefe


def T_RP_O():
    import teile as T
    return T.RP_O


# Flachkabel, Knopf, Stegreste -------------------------------------------------

BAND_RESERVE_MIN = 10.0        # so viel Kabel muss über den kürzesten Weg hinaus übrig sein
BAND_SCHLAUFE_MAX_Z = 33.0     # darüber begänne die Oberkante der Hauptplatine mit der Antenne
BEWEGT_ZELLE = ("zelle_mitte", "zelle_last", "zelle_fest")


def band_pruefen(alle):
    import band as B
    _, k = B.band()
    f = alle["kabel_rueck"][0]
    erg = dict(k)
    erg["reserve"] = round(k["laenge_nutzbar"] - k["laenge_weg_ohne_schlaufe"], 1)
    erg["luft_bewegt"] = {n: round(abstand(f, alle[n][0]), 2) for n in sorted(Z.BEWEGT) if n in alle}
    erg["luft_zelle"] = {n: round(abstand(f, alle[n][0]), 2) for n in BEWEGT_ZELLE}
    fehler = []
    if erg["reserve"] < BAND_RESERVE_MIN:
        fehler.append(f"Band: nur {erg['reserve']} mm Reserve")
    if k["schlaufe_oben_z"] > BAND_SCHLAUFE_MAX_Z:
        fehler.append(f"Band: Schlaufe {k['schlaufe_oben_z']} mm hoch")
    if min(k["radien"]) < B.R_MIN - 1e-6:
        fehler.append(f"Band: Biegeradius {min(k['radien'])} mm < {B.R_MIN}")
    for n, d in erg["luft_bewegt"].items():
        if d < LUFT - 0.02:
            fehler.append(f"Band: {d} mm zu {n}")
    for n, d in erg["luft_zelle"].items():
        if d < 0.3:
            fehler.append(f"Band berührt {n} ({d} mm)")
    return erg, fehler


def knopf_pruefen(alle):
    """Knopf ganz gedrückt: nur der Achsbund darf ihn aufhalten, die Front nicht."""
    import teile as T
    weg = T.KNOPF_ANSCHLAG
    n = V(0, -SIN, -COS)                       # in die Front hinein (+n)
    k = alle["drehknopf"][0].translate(n * weg)
    erg = {"taster_hub": T.TASTER_HUB, "weg_bis_anschlag": weg,
           "gedrueckt_zum_bund": round(abstand(k, alle["achsbund"][0]), 3),
           "gedrueckt_zur_front": round(abstand(k, alle["front"][0]), 2),
           "ruhe_zur_front": round(abstand(alle["drehknopf"][0], alle["front"][0]), 2)}
    fehler = []
    if weg < T.TASTER_HUB + 0.1:
        fehler.append("Knopf: Anschlag vor dem Ende des Tasterhubs")
    if erg["gedrueckt_zum_bund"] > 0.02:
        fehler.append(f"Knopf: liegt gedrückt nicht am Bund an ({erg['gedrueckt_zum_bund']} mm)")
    if erg["gedrueckt_zur_front"] < 0.2:
        fehler.append(f"Knopf: berührt gedrückt die Front ({erg['gedrueckt_zur_front']} mm)")
    return erg, fehler


# Stege des Nutzens der Hauptplatine (platine/README.md, Bestelldateien): Reste bis 0,5 mm
STEGE_OBEN = [(-75.0, -70.0), (-2.5, 2.5), (93.0, 98.0)]
STEGE_UNTEN = [(-75.0, -70.0), (-42.5, -37.5), (-12.5, -7.5), (57.5, 62.5), (95.5, 98.0)]


def reset_pruefen(alle):
    """Nadelloch: Nadel kommt frei bis zur Zunge, Zunge trifft den Stößel, Anschlag am Tastergehäuse."""
    import cadquery as cq
    import teile as T
    x, z = RP["reset_x"], RP["reset_z"]
    y_aussen = -TIEFE / 2
    zunge_hinten = T.RESET_ZUNGE_VORN - T.RESET_ZUNGE_D
    nadel = cq.Solid.makeCylinder(0.5, zunge_hinten - 0.02 - (y_aussen - 3), pnt=V(x, y_aussen - 3, z), dir=V(0, 1, 0))
    geh = alle["gehaeuse"][0]
    taster = alle["reset_taster"][0]
    gedrueckt = geh.intersect(kasten(x - 5, x + 5, -TIEFE / 2 + WAND - 1.5, -110, T.RESET_ZUNGE_Z[0] - 0.01, 30))
    gedrueckt = gedrueckt.translate(V(0, T.RESET_ANSCHLAG, 0))
    bb_usb = RP["buchse_x"] - RP["schlitz"][0] / 2
    erg = {"nadel_im_loch_mm3": round(schnitt(nadel, geh), 3),
           "zunge_zum_stoessel": round(abstand(geh, taster), 3),
           "hub": RP["reset_hub"], "anschlag_nach": round(T.RESET_ANSCHLAG, 2),
           "gedrueckt_zum_tastergehaeuse": round(abstand(gedrueckt, taster.intersect(
               kasten(-300, 300, T.RESET_GEHAEUSE_Y, 300, -300, 300))), 3),
           "nadeltiefe_ab_aussen": round(zunge_hinten + T.RESET_ANSCHLAG - y_aussen, 2),
           "abstand_zur_usb_oeffnung": round(bb_usb - (x + T.RESET_LOCH / 2), 2),
           "achse_x_z": [x, z]}
    fehler = []
    if erg["nadel_im_loch_mm3"] > 1e-3:
        fehler.append("Reset: Nadel stößt im Loch an")
    if not 0.05 <= erg["zunge_zum_stoessel"] <= 0.15:
        fehler.append(f"Reset: Zunge {erg['zunge_zum_stoessel']} mm vom Stößel")
    if erg["gedrueckt_zum_tastergehaeuse"] > 0.02:
        fehler.append("Reset: Stege liegen gedrückt nicht am Tastergehäuse an")
    if erg["abstand_zur_usb_oeffnung"] < 12.0:
        fehler.append(f"Reset: nur {erg['abstand_zur_usb_oeffnung']} mm zur USB-Öffnung")
    return erg, fehler


def lautsprecher_pruefen(alle):
    import math as _m
    import teile as T
    import zusammenbau as Z2
    w = Z2.litze_weg()
    laenge = sum(_m.dist(a, b) for a, b in zip(w, w[1:]))
    ls = alle["lautsprecher"][0]
    erg = {"ort_mitte": [T.LS_X, T.LS_Y], "litze_weg": round(laenge, 1), "litze_teil": LS["kabel_laenge"],
           "litze_zum_zellkabel": round(abstand(alle["litze"][0], alle["kabel_zelle"][0]), 1),
           "lautsprecher_zum_zellkabel": round(abstand(ls, alle["kabel_zelle"][0]), 1),
           "schlitze_ueber_tisch": round(Z_UNTEN, 1),
           "schlitzflaeche_mm2": round(len(T.LS_SCHLITZE) * (T.LS_SCHLITZ[0] * (T.LS_SCHLITZ[1] - T.LS_SCHLITZ[0])
                                                             + _m.pi * T.LS_SCHLITZ[0] ** 2 / 4), 1),
           "ntc_zum_akku": round(abstand(alle["ntc"][0], alle["akku"][0]), 1)}
    fehler = []
    if abs(laenge - LS["kabel_laenge"]) > 2.0:
        fehler.append(f"Litze: Weg {laenge:.1f} mm, Teil {LS['kabel_laenge']} mm")
    if erg["litze_zum_zellkabel"] < 8.0:
        fehler.append(f"Litze nur {erg['litze_zum_zellkabel']} mm vom Kabel der Wiegezelle")
    if erg["ntc_zum_akku"] > 15.0:
        fehler.append(f"NTC {erg['ntc_zum_akku']} mm vom Akku")
    return erg, fehler


def stegreste_pruefen(alle):
    from geometrie import kasten_f
    nv, nr = PL["n_vorderseite"], PL["n_vorderseite"] + PL["dicke"]
    reste = [kasten_f(a, b, PL["v_min"] - 0.5, PL["v_min"], nv, nr) for a, b in STEGE_OBEN]
    reste += [kasten_f(a, b, PL["v_max"], PL["v_max"] + 0.5, nv, nr) for a, b in STEGE_UNTEN]
    erg, fehler = {}, []
    for name in list(Z.DRUCKTEILE) + ["displaykabel", "kabel_rueck", "kabel_zelle", "litze"]:
        if name not in alle:
            continue
        d = min(abstand(r, alle[name][0]) for r in reste)
        erg[name] = round(d, 2)
        if d < 0.2:
            fehler.append(f"Stegrest der Hauptplatine an {name} ({d:.2f} mm)")
    return erg, fehler


def T_RP_SCHLITZ_UNTEN():
    import teile as T
    return T.RP_BUCHSE_Z - RP["schlitz"][1] / 2


# Antenne des Moduls: die oberen 6 mm über der Kante v_min (docs/modul.md, platine/README.md), volle
# Breite 22 mm um modul_u. In n liegt das Modul auf der Bestückungsseite, 3,2 mm hoch angenommen.
ANTENNE = (PL["modul_u"] - 11.0, PL["modul_u"] + 11.0, PL["v_min"] - 5.95, PL["v_min"], PL["n_vorderseite"] - 3.2,
           PL["n_vorderseite"])
ANTENNE_FREI = 15.0            # Espressif: mindestens 15 mm Freiraum in alle Richtungen im Gehäuse


def antenne_pruefen(alle, platte):
    a = kasten_f(*ANTENNE)
    erg = {"zur_platte": round(abstand(a, alle["deckplatte" if platte != "petg" else "platte"][0]), 1),
           "platte_metall": platte == "alu"}
    if platte != "petg":
        erg["zum_unterrahmen"] = round(abstand(a, alle["unterrahmen"][0]), 1)
    bb = a.BoundingBox()
    erg["antenne_xyz"] = [[round(bb.xmin, 1), round(bb.xmax, 1)], [round(bb.ymin, 1), round(bb.ymax, 1)],
                          [round(bb.zmin, 1), round(bb.zmax, 1)]]
    fehler = []
    if platte == "alu" and erg["zur_platte"] < ANTENNE_FREI:
        fehler.append(f"Antenne {erg['zur_platte']} mm von der Aluplatte, soll {ANTENNE_FREI}")
    return erg, fehler


def gewichte(alle, platte):
    """Gewichte der bewegten Teile: Druckteile aus dem Slicer, Deckplatte aus Volumen und Dichte."""
    slicer = AUSGABE_SLICER
    gramm = {}
    if slicer.exists():
        gramm = {e["teil"]: e["gramm"] for e in json.loads(slicer.read_text(encoding="utf-8")) if e.get("gramm")}
    erg = {"traeger": gramm.get("traeger")}
    if platte == "petg":
        erg["platte"] = gramm.get("platte")
    else:
        erg["unterrahmen"] = gramm.get("unterrahmen")
        erg["deckplatte"] = round(alle["deckplatte"][0].Volume() / 1000 * PLATTEN[platte]["dichte"], 0)
        # Kleber: halbe Fläche bedeckt (Raupen, gepresst), MS-Polymer etwa 1,6 g/cm³
        erg["kleber"] = round(alle["kleber"][0].Volume() / 1000 * 0.5 * 1.6, 0)
    if None in erg.values():
        return erg | {"hinweis": "slicen.py zuerst laufen lassen"}, []
    erg["platte_gesamt"] = round(sum(v for k, v in erg.items() if k != "traeger"), 0)
    erg["auf_der_zelle"] = round(erg["platte_gesamt"] + erg["traeger"], 0)
    erg["zelle_bei_5100_g_prozent"] = round((erg["auf_der_zelle"] + 5100) / (WZ["nennlast_kg"] * 10), 1)
    fehler = []
    if erg["zelle_bei_5100_g_prozent"] >= WZ["ueberlast_anschlag_prozent"]:
        fehler.append("Anschlag berührt schon im Messbereich")
    return erg, fehler


AUSGABE_SLICER = pathlib.Path(__file__).resolve().parent / "ausgabe" / "slicer.json"


def last_auf_zelle(alle, platte):
    """Gramm auf der Zelle ohne Gegenstand: Platte und Träger aus den Gewichten, sonst aus stoss.py."""
    g, _ = gewichte(alle, platte)
    if g.get("auf_der_zelle"):
        return g["auf_der_zelle"]
    import stoss
    return round((stoss.M_PLATTE[platte] + 0.219) * 1000)


def stellungen_pruefen(alle, platte):
    """Luft in vier Stellungen: leer, 5000 g, Anschlag unten, Anschlag oben (Weg ab der unbelasteten Zelle)."""
    je_g = WZ["durchbiegung_nennlast"] / (WZ["nennlast_kg"] * 1000)
    leer = last_auf_zelle(alle, platte)
    stellungen = [("leer", leer * je_g, None), ("5000_g", (leer + 5000) * je_g, None),
                  ("anschlag_unten", UEBERLAST_WEG, ANSCHLAG_UNTEN), ("anschlag_oben", -FANG_OBEN_BUEGEL, ANSCHLAG_OBEN)]
    erg, fehler = {}, []
    for name, weg, soll_beruehrt in stellungen:
        nah = luft(alle, -weg)
        erg[name] = {"weg_mm": round(weg, 3), "naechste": [(a, b, round(d, 2)) for a, b, d in nah[:6]]}
        for a, b, d in nah:
            paar = frozenset((a, b))
            if paar in SEITE:
                continue
            if paar == soll_beruehrt:
                if d > 0.02:
                    fehler.append(f"{name}: Anschlag {a}/{b} trägt nicht ({d:.2f} mm)")
            elif paar in (ANSCHLAG_UNTEN, ANSCHLAG_OBEN):
                if d < 0.05:
                    fehler.append(f"{name}: Anschlag {a}/{b} berührt schon ({d:.2f} mm)")
            elif d < 0.3:
                fehler.append(f"{name}: {a} kommt {b} auf {d:.2f} mm nahe")
    return erg, fehler


def zugang_pruefen(alle):
    """Inbus von unten: ein Zylinder von unterhalb des Geräts bis in die Schraube darf nichts schneiden."""
    import teile as T
    wege = [("anschlagschraube", x, y, INBUS_ANSCHLAG, T.Z_ANSCHLAG_SPITZE - BG["anschlag_laenge"])
            for x, y in T.ANSCHLAEGE]
    wege += [("fangschraube", x, y, INBUS_FANG, T.Z_FANGKOPF_U) for x, y in T.FANG_STIFTE]
    erg, fehler = [], []
    for ziel, x, y, sw, z_oben in wege:
        schluessel = walze(x, y, sw / 2 + 0.25, -20.0, z_oben - 0.01)
        hindernis = [(n, round(schnitt(schluessel, f), 3)) for n, (f, _) in alle.items() if n != ziel]
        hindernis = [(n, v) for n, v in hindernis if not v < 1e-3]
        erg.append({"schraube": ziel, "x": x, "y": round(y, 1), "inbus": sw, "frei": not hindernis,
                    "hindernis": hindernis})
        if hindernis:
            fehler.append(f"Zugang zu {ziel} bei ({x:.1f}, {y:.1f}) versperrt: {hindernis}")
    return erg, fehler


def zusammenbau_pruefen(variante, selbsttest=False, platte="petg", haube="petg"):
    if haube == "metall":
        import metallhaube as MH
        import metallpruefung as MP
        druck, zukauf = MH.baue(variante, platte)
        PRESSSITZ.update(MP.PRESSSITZ_METALL)
    else:
        druck, zukauf = Z.baue(variante, platte)
    alle = {**druck, **zukauf}
    metall = alle
    if haube == "metall":
        if selbsttest in MP.SELBSTTESTS:
            metall = MP.selbsttest(alle, selbsttest, variante, platte)
        alle = MH.sicht(metall)
    if haube == "metall" and selbsttest in MP.SELBSTTESTS:
        pass                      # schon oben an der Metallhaube verstellt
    elif selbsttest == "traeger":
        f, r = alle["traeger"]
        alle["traeger"] = (f.translate(V(0, 0, 3.0)), r)
    elif selbsttest == "bohrung":
        import teile as T
        alle["front"] = (T.front(variante, alte_bohrung=True), alle["front"][1])
    elif selbsttest == "lippe":
        import teile as T
        alle["boden"] = (T.boden(lippe_versatz=(0.5, 0.0)), alle["boden"][1])
    elif selbsttest == "reset":
        import teile as T
        alle["gehaeuse"] = (T.gehaeuse(reset_versatz=1.0), alle["gehaeuse"][1])
    elif selbsttest == "deckplatte":
        f, r = alle["deckplatte"]
        alle["deckplatte"] = (f.translate(V(0, 0, -0.5)), r)
    elif selbsttest == "band":
        f, r = alle["kabel_rueck"]
        alle["kabel_rueck"] = (f.translate(V(-8.0, 0, 0)), r)
    elif selbsttest == "anschlag":
        f, r = alle["anschlagschraube"]
        alle["anschlagschraube"] = (f.translate(V(0, 0, -0.3)), r)
    elif selbsttest == "zugang":
        import teile as T
        f, r = alle["boden"]
        alle["boden"] = (f.fuse(T.oeffnung_anschlag(Z_UNTEN, Z_BODEN)), r)
    if haube == "metall" and selbsttest not in MP.SELBSTTESTS:
        metall = {**metall, **{n: alle[n] for n in alle if n != "gehaeuse"}}
    erg = {"variante": variante, "platte": platte, "haube": haube, "selbsttest": selbsttest,
           "hoehe_geraet": round(platte_oben(platte), 2)}
    erg["kollisionen"] = [(a, b, round(v, 3)) for a, b, v in kollisionen(alle)]
    nah = luft(alle)
    erg["luft"] = [(a, b, round(d, 2)) for a, b, d in nah]
    fehler = []
    for a, b, d in nah:
        soll = ANSCHLAG.get(frozenset((a, b)), LUFT)
        if d < soll - 0.02:
            fehler.append(f"Luft {a}/{b} {d:.2f} mm < {soll:.2f} mm")
    erg["stellungen"], f_st = stellungen_pruefen(alle, platte)
    fehler += f_st
    erg["zugang"], f_zu = zugang_pruefen(alle)
    fehler += f_zu
    # Raum unter dem Displaykabel, USB-Stecker
    erg["displaykabel_ueber_boden"] = round(abstand(alle["displaykabel"][0], alle["boden"][0]), 2)
    griff, huelse, tiefe = usb_stecker()
    erg["usb"] = {"griff_zur_rueckwand": round(abstand(griff, alle["gehaeuse"][0]), 3),
                  "huelse_im_gehaeuse_mm3": round(schnitt(huelse, alle["gehaeuse"][0]), 3),
                  "einstecktiefe": round(tiefe, 2), "rastet_ab": STECKER_RAST,
                  "kragen_zur_wand": round(abstand(alle["usb_buchse"][0].intersect(
                      kasten(-300, 300, -300, 300, T_RP_O() + 0.3, 300)), alle["gehaeuse"][0]), 3),
                  "schlitz_ueber_tisch": round(T_RP_SCHLITZ_UNTEN(), 2)}
    if erg["usb"]["huelse_im_gehaeuse_mm3"] > 1e-3:
        fehler.append("USB: Steckergehäuse stößt an die Rückwand")
    if tiefe < STECKER_RAST:
        fehler.append(f"USB: Stecker steckt nur {tiefe:.2f} mm tief")
    if not 0.1 <= erg["usb"]["kragen_zur_wand"] <= 0.2 + 1e-3:
        fehler.append(f"USB: Spalt Kragen/Wand {erg['usb']['kragen_zur_wand']} mm, soll 0,1 bis 0,2")
    if erg["usb"]["schlitz_ueber_tisch"] < 6.0:
        fehler.append("USB: Schlitz zu tief über der Arbeitsplatte")
    for a, b, v in erg["kollisionen"]:
        fehler.append(f"Kollision {a}/{b}: {v} mm³")
    import fugen as F
    gemessen = F.fugen(alle)
    erg["fugen"] = [{"fuge": a, "messung": b, "gemessen": c, "soll_min": d, "soll_max": e, "lippe": g}
                    for a, b, c, d, e, g in gemessen]
    fehler += F.bewerten(gemessen)
    erg["lage_front"], f2 = F.lage_front()
    fehler += f2
    erg["aussenhaut"], f3 = F.aussenhaut(alle)
    fehler += f3
    erg["band"], f4 = band_pruefen(alle)
    fehler += f4
    erg["knopf"], f5 = knopf_pruefen(alle)
    fehler += f5
    erg["stegreste"], f6 = stegreste_pruefen(alle)
    fehler += f6
    erg["reset"], f7 = reset_pruefen(alle)
    fehler += f7
    erg["lautsprecher"], f8 = lautsprecher_pruefen(alle)
    fehler += f8
    erg["antenne"], f9 = antenne_pruefen(alle, platte)
    fehler += f9
    erg["gewichte"], f10 = gewichte(alle, platte)
    fehler += f10
    if haube == "metall":
        erg, fehler = MP.zusammenbau(metall, erg, fehler, platte)
    erg["fehler"] = fehler
    return erg


# Druckteile -----------------------------------------------------------------

def netz(form, tol=0.05):
    p, d = form.tessellate(tol, 0.2)
    return trimesh.Trimesh(np.array([[q.x, q.y, q.z] for q in p]), np.array(d), process=True)


def ueberhang(name, form):
    """Überhänge und Brücken in Drucklage, je B-Rep-Fläche, mit den exakten Flächennormalen."""
    import cadquery as cq
    grenze = math.cos(math.radians(45)) + 2e-3
    zmin = form.BoundingBox().zmin
    zu_steil, bruecken = [], []
    for fl in form.Faces():
        p, d = fl.tessellate(0.05, 0.2)
        if not d:
            continue
        P = np.array([[q.x, q.y, q.z] for q in p])
        D = np.array(d)
        c = (P[D[:, 0]] + P[D[:, 1]] + P[D[:, 2]]) / 3
        flaeche = 0.5 * np.linalg.norm(np.cross(P[D[:, 1]] - P[D[:, 0]], P[D[:, 2]] - P[D[:, 0]]), axis=1)
        if len(c) > 300:
            wahl = np.random.default_rng(0).choice(len(c), 300, replace=False)
            c, flaeche = c[wahl], flaeche[wahl] * len(D) / 300
        nz = np.array([fl.normalAt(cq.Vector(*q)).z for q in c])
        unten = (nz < -grenze) & (c[:, 2] > zmin + 0.05)
        if not unten.any() or float(flaeche[unten].sum()) < KLEINST:
            continue
        if (nz[unten] < -0.999).all():
            bb = fl.BoundingBox()
            spanne = min(bb.xmax - bb.xmin, bb.ymax - bb.ymin)
            bruecken.append({"z": round(bb.zmin - zmin, 2), "spanne": round(spanne, 2),
                             "mitte": [round((bb.xmin + bb.xmax) / 2, 1), round((bb.ymin + bb.ymax) / 2, 1)]})
        else:
            zu_steil.append({"flaeche_mm2": round(float(flaeche[unten].sum()), 2),
                             "winkel_zur_senkrechten": round(math.degrees(math.asin(min(1.0, float(-nz[unten].min())))), 1),
                             "z": round(float(c[unten][:, 2].min() - zmin), 2), "typ": fl.geomType(),
                             "ort": [round(float(v), 1) for v in c[unten][0]]})
    return zu_steil, bruecken


def wandstaerke(form, proben=12000, ausnahmen=()):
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
    ok = np.ones(len(d), bool)
    for (ax, ay), r in ausnahmen:
        ok &= np.hypot(start[strahl][:, 0] - ax, start[strahl][:, 1] - ay) > r
    d = d[gegen & (d > 0.05) & ok]
    return {"min": round(float(d.min()), 2), "p1": round(float(np.percentile(d, 1)), 2)} if len(d) else None


def druckteile_pruefen(variante, platte="petg", haube="petg"):
    if haube == "metall":
        import metallhaube as MH
        import metallpruefung as MP
        DUENN_GEWOLLT.update(MP.DUENN_METALL)
        druck, _ = MH.baue(variante, platte)
        druck.pop("gehaeuse")     # aus Metall: Regeln des Verfahrens in metallpruefung.py
        lage_von = MH.drucklage
    else:
        druck, _ = Z.baue(variante, platte)
        lage_von = Z.drucklage
    erg = {}
    for name, (form, _) in druck.items():
        if platte != "petg" and name != "unterrahmen":
            continue              # die übrigen Druckteile prüft der Lauf mit der PETG-Platte
        lage = lage_von(name, form)
        bb = lage.BoundingBox()
        steil, bruecken = ueberhang(name, lage)
        wand = wandstaerke(form, ausnahmen=DUENN_GEWOLLT.get(name, ()))
        groesse = [round(bb.xmax - bb.xmin, 1), round(bb.ymax - bb.ymin, 1), round(bb.zmax - bb.zmin, 1)]
        fehler = []
        if max(groesse[:2]) > BETT:
            fehler.append("zu groß für das Bett")
        if steil:
            fehler.append(f"{len(steil)} Flächen über 45°")
        for br in bruecken:
            if br["spanne"] >= BRUECKE_MAX:
                fehler.append(f"Brücke {br['spanne']} mm")
        # bewertet wird das 1-%-Quantil: Einzelstellen an Lippenenden und Fasen melden wir nur
        if wand and wand["p1"] < MINDESTWAND - 0.05:
            fehler.append(f"Wand {wand['p1']} mm")
        erg[name] = {"groesse": groesse, "volumen_cm3": round(form.Volume() / 1000, 1), "ueberhaenge": steil,
                     "bruecken": bruecken, "wand": wand, "fehler": fehler}
    return erg


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--variante", default=EMPFEHLUNG)
    ap.add_argument("--platte", default="alle", choices=list(PLATTE_ARTEN) + ["alle"])
    ap.add_argument("--selbsttest", choices=["traeger", "lippe", "bohrung", "band", "reset", "deckplatte", "anschlag",
                                             "zugang", "metallkante"],
                    default=None, help="verstellt absichtlich ein Teil; die Prüfung muss dann scheitern")
    ap.add_argument("--ohne-druck", action="store_true")
    ap.add_argument("--haube", default="petg", choices=["petg", "metall"])
    a = ap.parse_args()
    if a.selbsttest == "metallkante" and a.haube != "metall":
        ap.error("--selbsttest metallkante gilt nur mit --haube metall")
    arten = PLATTE_ARTEN if a.platte == "alle" else [a.platte]
    if a.selbsttest == "deckplatte" and a.platte == "alle":
        arten = ["stein"]
    alle_fehler = []
    for art in arten:
        bericht = {"zusammenbau": zusammenbau_pruefen(a.variante, a.selbsttest, art, a.haube)}
        if not a.ohne_druck and not a.selbsttest:
            bericht["druckteile"] = druckteile_pruefen(a.variante, art, a.haube)
        if a.haube == "metall" and not a.selbsttest and art == arten[0]:
            import metallpruefung as MP
            bericht["metallhaube"] = MP.verfahren_pruefen()
        zusatz = ("" if art == "petg" else f"-{art}") + ("-metall" if a.haube == "metall" else "")
        ziel = pathlib.Path(__file__).resolve().parent / "ausgabe" / (
            f"pruefung-{a.variante}{zusatz}{'-selbsttest-' + a.selbsttest if a.selbsttest else ''}.json")
        ziel.parent.mkdir(exist_ok=True)
        ziel.write_text(json.dumps(bericht, indent=1, ensure_ascii=False), encoding="utf-8")
        print(json.dumps(bericht, indent=1, ensure_ascii=False))
        fehler = list(bericht["zusammenbau"]["fehler"])
        for n, e in bericht.get("druckteile", {}).items():
            fehler += [f"{n}: {f}" for f in e["fehler"]]
        fehler += [f"Metallhaube: {f}" for f in bericht.get("metallhaube", {}).get("fehler", [])]
        alle_fehler += [f"{art}: {f}" for f in fehler]
    print("\nFEHLER:" if alle_fehler else f"\nAlle Prüfungen bestanden ({', '.join(arten)}).")
    for f in alle_fehler:
        print(" -", f)
    sys.exit(1 if alle_fehler else 0)
