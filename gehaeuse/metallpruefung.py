"""Prüfungen der Metallhaube: Regeln des Verfahrens und was sich im Zusammenbau ändert.

verfahren_pruefen()   Bauraum, Mindestwand, Stützen in Baulage (sichtbar oder innen),
                      Entpulverung, Gewicht und Preis je Werkstoff. Ersetzt für die
                      Metallhaube die Druckbarkeitsprüfung für FDM.
zusammenbau(...)      läuft in pruefen.py mit --haube metall nach den Prüfungen der
                      PETG-Haube: Antenne zum Metall, Fugen der Metallhaube, Reset mit
                      Resethalter, Außenhaut, Erdung und Abstand der Platinen zum Metall.
"""
import math

import cadquery as cq
import numpy as np

import metallhaube as MH
import pruefen as P
import teile as T
from geometrie import V, kasten, kasten_f
from masse import *  # noqa: F401,F403

MINDESTWAND_M = MH.MH["mindestwand"]
BAURAUM = MH.MH["bauraum"]
STUETZ_WINKEL = 45.0          # Flächen, die flacher als 45° nach unten zeigen, brauchen Stützen
ISOLIER_ABSTAND = 0.5         # darunter liegt Polyimidband zwischen Platine und Metall
SELBSTTESTS = ("reset", "metallkante")
# Die Zunge des Resethalters ist gewollt 1,0 mm dick (Feder wie in der PETG-Haube), _reset() prüft ihre Lage
DUENN_METALL = {"resethalter": [((RP["reset_x"], -127.5), 10.0)]}

# Bohrungen, die nach dem Druck gebohrt oder gefräst werden: ihre Dächer zählen nicht als Stützfläche
NACHARBEIT = [((RP["buchse_x"], -TIEFE / 2 + 2.0, T.RP_BUCHSE_Z), 7.0),
              ((RP["reset_x"], -TIEFE / 2 + 2.0, RP["reset_z"]), 2.5)]


def _gegen_nacharbeit(p):
    return any(math.dist(p, m) < r for m, r in NACHARBEIT)


def stuetzen(form, huelle):
    """Flächen in Baulage (Deck oben), die Stützen brauchen. sichtbar: liegt auf der Außenhaut."""
    grenze = math.cos(math.radians(STUETZ_WINKEL)) + 2e-3
    zmin = form.BoundingBox().zmin
    sichtbar, innen, nacharbeit = [], [], []
    for fl in form.Faces():
        p, d = fl.tessellate(0.1, 0.3)
        if not d:
            continue
        P_ = np.array([[q.x, q.y, q.z] for q in p])
        D = np.array(d)
        c = (P_[D[:, 0]] + P_[D[:, 1]] + P_[D[:, 2]]) / 3
        a = 0.5 * np.linalg.norm(np.cross(P_[D[:, 1]] - P_[D[:, 0]], P_[D[:, 2]] - P_[D[:, 0]]), axis=1)
        n = np.array([fl.normalAt(cq.Vector(*q)).toTuple() for q in c])
        unten = (n[:, 2] < -grenze) & (c[:, 2] > zmin + 0.05)
        if not unten.any():
            continue
        flaeche = float(a[unten].sum())
        if flaeche < P.KLEINST:
            continue
        mitte = c[unten][0]
        probe = mitte + 0.3 * n[unten][0]
        eintrag = {"flaeche_mm2": round(flaeche, 1), "z": round(float(mitte[2] - zmin), 1),
                   "ort": [round(float(v), 1) for v in mitte]}
        if _gegen_nacharbeit(mitte):
            nacharbeit.append(eintrag)
        elif not huelle.isInside(cq.Vector(*probe)):
            sichtbar.append(eintrag)
        else:
            innen.append(eintrag)
    return sichtbar, innen, nacharbeit


def verfahren_pruefen(trennung=MH.Y_TRENN):
    """Regeln des Laserschmelzens an der Metallhaube, im Druckmodell (mit Aufmaß) und fertig."""
    from geometrie import _mit_fase
    roh = MH.haube_metall(druck=True, trennung=trennung)
    fertig = MH.haube_metall(trennung=trennung)
    huelle = _mit_fase(0, H, FASE, Z_BODEN - 5, FASE_HOCH)
    bb = MH.baulage(roh).BoundingBox()
    groesse = [round(bb.xmax - bb.xmin, 1), round(bb.ymax - bb.ymin, 1), round(bb.zmax - bb.zmin, 1)]
    sichtbar, innen, nacharbeit = stuetzen(fertig, huelle)
    wand = P.wandstaerke(fertig, ausnahmen=P.DUENN_GEWOLLT["gehaeuse"])
    vol_roh, vol = roh.Volume() / 1000, fertig.Volume() / 1000
    werkstoffe = {}
    for name, (dichte, preis) in MH.MH["werkstoffe"].items():
        g = vol * dichte
        werkstoffe[name] = {"gramm": round(g), "gramm_roh": round(vol_roh * dichte),
                            "usd_je_g": preis, "usd_druck": round(vol_roh * dichte * preis)}
    erg = {"verfahren": MH.MH["verfahren"], "werkstoff": MH.WERKSTOFF,
           "groesse_baulage": groesse, "bauraum": BAURAUM,
           "volumen_cm3": round(vol, 1), "volumen_druck_cm3": round(vol_roh, 1),
           "haut": MH.HAUT, "haut_soll": MH.MH["wand_gross"], "wand": wand, "mindestwand": MINDESTWAND_M,
           "schalen": len(fertig.Shells()), "koerper": len(fertig.Solids()),
           "stuetzen_sichtbar": sichtbar,
           "stuetzen_innen_mm2": round(sum(e["flaeche_mm2"] for e in innen)),
           "stuetzen_innen": sorted(innen, key=lambda e: -e["flaeche_mm2"])[:8],
           "nacharbeit_bohrungen": nacharbeit, "werkstoffe": werkstoffe,
           "gewicht_g": round(vol * MH.DICHTE)}
    fehler = []
    if sorted(groesse) > sorted(BAURAUM) or max(groesse[:2]) > max(BAURAUM) or groesse[2] > min(BAURAUM):
        fehler.append(f"größer als der Bauraum {BAURAUM}")
    if max(groesse) >= 200 and MH.HAUT < MH.MH["wand_gross"]:
        fehler.append(f"Haut {MH.HAUT} mm, bei {max(groesse)} mm Größe verlangt JLC3DP {MH.MH['wand_gross']} mm")
    if wand and wand["p1"] < MINDESTWAND_M - 0.05:
        fehler.append(f"Wand {wand['p1']} mm unter {MINDESTWAND_M} mm")
    if sichtbar:
        fehler.append(f"{len(sichtbar)} sichtbare Flächen brauchen Stützen")
    if erg["schalen"] != 1 or erg["koerper"] != 1:
        fehler.append("geschlossener Hohlraum: Pulver bleibt drin")
    erg["fehler"] = fehler
    return erg


# Zusammenbau ----------------------------------------------------------------

def _antenne(alle, platte):
    a = kasten_f(*P.ANTENNE)
    metall = {"gehaeuse": alle["gehaeuse"][0]}
    if platte == "alu":
        metall["deckplatte"] = alle["deckplatte"][0]
    erg = {n: round(P.abstand(a, f), 1) for n, f in metall.items()}
    erg["stirnteil_petg"] = round(P.abstand(a, alle["stirnteil"][0]), 1)
    fehler = [f"Antenne {d} mm von {n} (Metall), soll {MH.MH['antenne_frei']}"
              for n, d in erg.items() if n in metall and d < MH.MH["antenne_frei"]]
    return erg, fehler


def _fugen(alle):
    """Fugen, die es nur mit der Metallhaube gibt."""
    from fugen import _teil
    geh, stirn, boden = alle["gehaeuse"][0], alle["stirnteil"][0], alle["boden"][0]
    erg = []

    def mess(fuge, was, a, b, lo, hi):
        d = P.abstand(a, b) if a is not None and b is not None else float("nan")
        erg.append({"fuge": fuge, "messung": was, "gemessen": round(d, 3), "soll_min": lo, "soll_max": hi})
    ym = MH.y_metall()
    stirn_vorn = _teil(stirn, kasten(-300, 300, MH.y_stirn() - 0.01, MH.y_stirn() + 3, -100, 300))
    mess("Metall/Stirnteil", "Trennfuge (sichtbar, Stirnfläche gefräst)",
         _teil(geh, kasten(-300, 300, ym - 3, 300, -100, 300)), stirn_vorn, MH.FUGE_M - 0.05, MH.FUGE_M + 0.05)
    mess("Metall/Stirnteil", "Falz innen an der Seitenwand",
         _teil(stirn, kasten(-300, 300, -300, ym - 0.5, -100, 300)), geh, 0.15, 0.25)
    lippe = _teil(boden, kasten(-200, 200, -200, 200, Z_BODEN + 0.05, Z_BODEN + LIPPE_H))
    mess("Metall/Boden", "Lippe des Bodens zur Passleiste (gefräst)", lippe, geh, 0.15, 0.25)
    kz = _teil(alle["kragen"][0], kasten(-200, 200, -200, ym - 1, 0, H - 0.05))
    mess("Kragen/Metall", "Zapfen im Durchbruch, Kleber füllt", kz, geh, MH.MH["kragen_spiel"] - 0.05,
         MH.MH["kragen_spiel"] + 0.05)
    schuerze = "platte" if "platte" in alle else "unterrahmen"
    mess("Platte/Metall", "Schürze zum Deck", alle[schuerze][0], geh, LUFT - 0.02, 3.0)
    mess("Träger/Metall", "Spinne zur Metallhaube", alle["traeger"][0], geh, LUFT - 0.02, 30.0)
    fehler = [f"{e['fuge']}: {e['messung']} {e['gemessen']} mm, soll {e['soll_min']} bis {e['soll_max']}"
              for e in erg if not (e["soll_min"] - 1e-3 <= e["gemessen"] <= e["soll_max"] + 1e-3)]
    return erg, fehler


def _reset(alle):
    """Nadel frei durch das Loch im Metall bis zur Zunge, Ruheluft, Stege liegen nach Hub an."""
    x, z = RP["reset_x"], RP["reset_z"]
    y_aussen = -TIEFE / 2
    halter = alle["resethalter"][0]
    lichte = RP["reset_stoessel_d"] / 2 + 0.1
    zunge = halter.intersect(kasten(x - lichte + 0.02, x + lichte - 0.02, -300, 300, -300, 300))
    taster = alle["reset_taster"][0]
    zunge_hinten = T.RESET_ZUNGE_VORN - MH.RESET_MEHR - T.RESET_ZUNGE_D
    nadel = cq.Solid.makeCylinder(0.5, zunge_hinten - 0.02 - (y_aussen - 3), pnt=V(x, y_aussen - 3, z), dir=V(0, 1, 0))
    anschlag = MH.MH["reset_ruhe"] + RP["reset_hub"]
    gedrueckt = halter.translate(V(0, anschlag, 0))
    erg = {"nadel_im_metall_mm3": round(P.schnitt(nadel, alle["gehaeuse"][0]), 3),
           "nadel_im_halter_mm3": round(P.schnitt(nadel, halter), 3),
           "zunge_zum_stoessel": round(P.abstand(zunge, taster), 3),
           "stege_zum_stoessel_seitlich": round(P.abstand(halter, taster), 3),
           "anschlag_nach": round(anschlag, 2),
           "gedrueckt_zum_tastergehaeuse": round(P.abstand(gedrueckt, taster.intersect(
               kasten(-300, 300, T.RESET_GEHAEUSE_Y, 300, -300, 300))), 3),
           "nadeltiefe_ab_aussen": round(zunge_hinten + anschlag - y_aussen, 2),
           "halter_zur_wand": round(P.abstand(halter, alle["gehaeuse"][0]), 3)}
    soll = MH.MH["reset_ruhe"]
    fehler = []
    if erg["nadel_im_metall_mm3"] > 1e-3 or erg["nadel_im_halter_mm3"] > 1e-3:
        fehler.append("Reset: Nadel stößt im Loch an")
    if not soll - 0.05 <= erg["zunge_zum_stoessel"] <= soll + 0.05:
        fehler.append(f"Reset: Zunge {erg['zunge_zum_stoessel']} mm vom Stößel, soll {soll}")
    if erg["gedrueckt_zum_tastergehaeuse"] > 0.02:
        fehler.append("Reset: Stege liegen gedrückt nicht am Tastergehäuse an")
    if erg["halter_zur_wand"] > 0.1:
        fehler.append(f"Reset: Halter {erg['halter_zur_wand']} mm von der Rückwand, Klebefuge zu dick")
    return erg, fehler


def _aussenhaut(alle):
    import fugen as F
    pruef = [("Deck", ((0, -60, H), (0, 0, 1)), 0, "Durchbruch reicht bis zur Trennfuge"),
             ("Rückwand", ((0, -TIEFE / 2, 20), (0, -1, 0)), 2, "USB-C, Nadelloch für den Reset"),
             ("Seitenwand rechts", ((BREITE / 2, 0, 20), (1, 0, 0)), 0, ""),
             ("Seitenwand links", ((-BREITE / 2, 0, 20), (-1, 0, 0)), 0, "")]
    erg, fehler = [], []
    for flaeche, ebene, soll, was in pruef:
        n = len(F._loecher_in(alle["gehaeuse"][0], ebene))
        erg.append({"teil": "gehaeuse (Metall)", "flaeche": flaeche, "oeffnungen": n, "soll": soll, "gewollt": was})
        if n != soll:
            fehler.append(f"Außenhaut Metall/{flaeche}: {n} Öffnungen, soll {soll}")
    return erg, fehler


def _erdung(alle):
    """Öse liegt am Dom an, Platinen halten Abstand zum Metall."""
    geh = alle["gehaeuse"][0]
    erg = {"oese_zum_dom": round(P.abstand(alle["erdung"][0], geh), 3)}
    for n in ("rueckplatine", "usb_buchse", "reset_taster", "platine", "bauteile", "akku", "kabel_akku",
              "kabel_rueck", "kabel_zelle"):
        if n in alle:
            erg[f"{n}_zum_metall"] = round(P.abstand(alle[n][0], geh), 2)
    fehler = []
    if erg["oese_zum_dom"] > 0.06:
        fehler.append(f"Erdung: Öse {erg['oese_zum_dom']} mm vom Dom")
    erg["isolierband_noetig"] = sorted(k.replace("_zum_metall", "") for k, v in erg.items()
                                      if k.endswith("_zum_metall") and v < ISOLIER_ABSTAND)
    return erg, fehler


def selbsttest(alle, art, variante, platte):
    """Gegentests der Metallhaube; beide müssen scheitern."""
    alle = dict(alle)
    if art == "reset":            # Resethalter 1 mm zur Seite: Stege treffen den Stößel
        f, r = alle["resethalter"]
        alle["resethalter"] = (f.translate(V(1.0, 0, 0)), r)
    elif art == "metallkante":    # Metall bis 6 mm vor den Knick: Antenne zu nah
        alle["gehaeuse"] = (MH.haube_metall(trennung=KNICK - 6.0), alle["gehaeuse"][1])
    return alle


# Kollisionen, die nur mit der Metallhaube vorkommen und gewollt sind
PRESSSITZ_METALL = {frozenset(("rp_bauraum", "erdung")): 1e9,      # Litze auf der Rückplatine zum Testpunkt
                    frozenset(("erdung", "boden")): 1e-3}


def zusammenbau(alle, erg, fehler, platte):
    """Ersetzt die Prüfungen, die mit der Metallhaube anders gelten, und ergänzt die neuen."""
    weg = ("Reset:", "Außenhaut gehaeuse/Deck")
    fehler[:] = [f for f in fehler if not f.startswith(weg)]
    erg["reset_petg_zunge"] = erg.pop("reset", None)
    for name, fn in (("reset", _reset), ("antenne_metall", lambda a: _antenne(a, platte)),
                     ("fugen_metall", _fugen), ("aussenhaut_metall", _aussenhaut), ("erdung", _erdung)):
        erg[name], f = fn(alle)
        fehler += f
    return erg, fehler
