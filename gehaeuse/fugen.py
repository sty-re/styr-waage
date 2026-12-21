"""Fugen der Styr-Waage: Lippe vorhanden, Luft gemessen, Sollbereich geprüft.

Jede Fuge wird am Modell gemessen (kleinster Abstand zwischen den Flächen,
die sich gegenüberstehen), nicht aus den Parametern abgeschrieben.
"""
import teile as T
from geometrie import kasten, kasten_f, umriss, walze, walze_f
from masse import *  # noqa: F401,F403


def _abstand(a, b):
    from OCP.BRepExtrema import BRepExtrema_DistShapeShape
    d = BRepExtrema_DistShapeShape(a.wrapped, b.wrapped)
    d.Perform()
    return d.Value()


def _teil(form, werkzeug):
    rest = form.intersect(werkzeug)
    return rest if rest.Volume() > 1e-4 else None


def fugen(alle):
    """Liste von (Fuge, Messung, gemessen, soll_min, soll_max, Lippe)."""
    erg = []

    def f(n):
        return alle[n][0]

    def mess(fuge, was, a, b, lo, hi, lippe=""):
        d = _abstand(a, b) if a is not None and b is not None else float("nan")
        erg.append((fuge, was, round(d, 3), lo, hi, lippe))

    boden, geh, front = f("boden"), f("gehaeuse"), f("front")
    lippe_txt = f"{LIPPE} x {LIPPE_H} mm, Einführschräge {EINFUEHR} mm"
    # Gehäuse und Front auf dem Boden: Lippe innen an der Wand
    lippe = _teil(boden, kasten(-200, 200, -200, 200, Z_BODEN + 0.05, Z_BODEN + LIPPE_H))
    mess("Gehäuse/Boden", "Lippe zur Wand des Gehäuses", lippe, geh, 0.15, 0.25, lippe_txt)
    mess("Front/Boden", "Lippe zur Schürze der Front", lippe, front, 0.15, 0.3, lippe_txt)
    ring = umriss(0.0, Z_UNTEN + 0.5, Z_BODEN - 0.5).cut(umriss(0.05, Z_UNTEN, Z_BODEN))
    erg.append(("Gehäuse/Boden", "Boden bündig: Material im äußersten 0,05-mm-Ring (mm³)",
                round(boden.intersect(ring).Volume(), 3), 1.0, None, "bündig"))
    # Gehäuse/Front: Decklippe über der Oberkante, Zungen in den Schürzen
    mess("Gehäuse/Front", "Fuge am Knick (sichtbar)",
         _teil(front, kasten(-90, 90, KNICK - 2, KNICK + 2, H - 2.0, 200)),
         _teil(geh, kasten(-90, 90, KNICK - 2, KNICK + 2, H - 2.0, 200)), SCHATTEN - 0.03, SCHATTEN + 0.03, "")
    mess("Gehäuse/Front", "Lippe unter der Leiste am Knick (Dichtband)",
         _teil(front, kasten(-90, 90, KNICK - 4, KNICK - 0.5, 40, H - 2.5)), geh,
         T.KNICK_DICHT - 0.05, T.KNICK_DICHT + 0.05, f"{LIPPE} mm, 45°, Dichtband 1,5 mm")
    for sx in (-1, 1):
        zunge = _teil(geh, kasten(-200, 200, T.Y_HAUBE, 200, -50, 200).intersect(
            kasten(sx * (BREITE / 2 - WAND - 0.6) if sx > 0 else -200, 200 if sx > 0 else -(BREITE / 2 - WAND - 0.6),
                   -200, 200, -50, 200)))
        mess("Gehäuse/Front", f"Zunge {'rechts' if sx > 0 else 'links'} in der Schürze", zunge, front, 0.15, 0.25,
             f"{LIPPE} mm, {T.ZUNGE_L} mm lang")
    seite = kasten(BREITE / 2 - 1.0, 200, -200, 200, Z_BODEN + 5, 40)
    mess("Gehäuse/Front", "Fuge an der Seitenwand (senkrecht)", _teil(front, seite), _teil(geh, seite),
         SCHATTEN - 0.03, SCHATTEN + 0.03, "")
    # Akkudeckel/Fach
    mess("Akkudeckel/Fach", "Lippe zur Fachwand",
         _teil(f("akkudeckel"), kasten(-200, 200, -200, 200, 0, T.FACH_O - 0.1)), boden, 0.15, 0.25,
         f"{LIPPE} x {T.FACH_DECKELLIPPE} mm")
    # Klemmrahmen/Front: Senkung über den Zentrierdomen
    _, _, n0, _ = T.display_lage(EMPFEHLUNG)
    for u, v in T.RAHMEN_ZENTRIER:
        ring = walze_f(u, v, 4.5, n0 - 0.1, n0 + 0.75).cut(walze_f(u, v, 3.0 + LIPPE_LUFT - 0.05, n0 - 1, n0 + 1))
        mess("Klemmrahmen/Front", f"Senkung am Zapfen u={u:.0f} v={v:.0f}", _teil(f("klemmrahmen"), ring),
             front, 0.15, 0.25, "Senkung 0,8 mm tief")
    # Kragen/Deck
    mess("Kragen/Deck", "Zapfen im Durchbruch", _teil(f("kragen"), kasten(-200, 200, -200, 200, 0, H - 0.05)), geh,
         0.15, 0.25, f"2,0 x {WAND} mm, Einführschräge {EINFUEHR} mm")
    # Platte/Träger: Kegel liegt an, Bohrung und Langloch, Labyrinth
    platte = f("platte") if "platte" in alle else f("unterrahmen")
    spinne = f("traeger")
    x, y = T.STIFT_1
    mess("Platte/Träger", "Stift 1 im Kegel (Anlage)", _teil(platte, walze(x, y, 6, 40, PLATTE_U - 0.01)), spinne,
         0.0, 0.05, "Kegel 45°")
    mess("Platte/Träger", "Stift 1 zylindrisch zur Bohrung",
         _teil(platte, walze(x, y, 6, PLATTE_U - T.STIFT_LANG + 2.3, PLATTE_U - 0.05)), spinne, 0.15, 0.25, "")
    x, y = T.STIFT_2
    mess("Platte/Träger", "Stift 2 im Langloch (Anlage an der V-Flanke)",
         _teil(platte, walze(x, y, 6, 40, PLATTE_U - 0.01)), spinne, 0.0, 0.05, "")
    schuerze = _teil(platte, kasten(-200, 200, -200, 200, 0, PLATTE_U - 0.05))
    mess("Platte/Kragen", "Schürze zum Kragen (seitlich und unten)", schuerze, f("kragen"), LUFT - 0.02, LUFT + 0.3,
         "Labyrinth")
    mess("Platte/Deck", "Schürze zum Deck (senkrecht)", schuerze, geh, LUFT - 0.02, LUFT + 0.3, "")
    mess("Träger/Kragen", "Spinne zum Kragen (seitlich)", spinne, f("kragen"), LUFT - 0.02, LUFT + 0.3, "")
    if "deckplatte" in alle:
        deck = f("deckplatte")
        mess("Deckplatte/Unterrahmen", "Kleberfuge (Fixierband)", deck, platte, KLEBERFUGE - 0.01,
             KLEBERFUGE + 0.01, "elastischer Kleber")
        bd, bu = deck.BoundingBox(), platte.BoundingBox()
        ueber = min(bd.xmax - bu.xmax, bu.xmin - bd.xmin, bd.ymax - bu.ymax, bu.ymin - bd.ymin)
        erg.append(("Deckplatte/Unterrahmen", "Überstand der Deckplatte ringsum (Tropfkante)", round(ueber, 3),
                    UR_EINZUG - 0.01, UR_EINZUG + 0.01, "Unterkante frei"))
    # Knopf/Bund: Schirm über Kragen
    mess("Knopf/Bund", "Schirm des Knopfs zum Bund", f("drehknopf"), f("achsbund"), 0.4, 0.8,
         f"Überdeckung {T.BUND_HOCH - T.KNOPF_LUFT:.1f} mm")
    # Wiegezelle: Aluplatten im Rand
    rand = _teil(boden, kasten(-200, 200, -200, 200, Z_BODEN + PAD + 0.05, Z_BODEN + PAD + 1.5))
    mess("Wiegezelle/Boden", "Aluplatte zum Rand", f("alu_fest"), rand, 0.15, 0.25, "Rand 1,5 mm")
    mess("Wiegezelle/Träger", "Aluplatte zum Rand des Fußes", f("alu_last"),
         _teil(spinne, kasten(-200, 200, -200, 200, 0, TRAEGER_U - 0.05)), 0.15, 0.25, "Rand 1,0 mm")
    return erg


def bewerten(erg):
    fehler = []
    for fuge, was, d, lo, hi, _ in erg:
        if hi is None:          # Volumenprobe: muss Material zeigen
            if not d > 0.0:
                fehler.append(f"{fuge}: {was} leer")
            continue
        if not (lo - 1e-3 <= d <= hi + 1e-3):
            fehler.append(f"{fuge}: {was} {d} mm, soll {lo} bis {hi}")
    return fehler


# Lage von Display und Knopf auf der Front ------------------------------------

def lage_front():
    """Ränder um Glas und Knopf auf der sichtbaren Frontfläche.

    Glas oben und unten gleich weit vom Rand, Knopf auf derselben Mittellinie.
    Glas und Knopf stehen als Gruppe mittig: Rand links bis zum Glas gleich
    dem Abstand vom Knopf zur rechten Kante. Alles auf 0,1 mm.
    """
    v_oben, v_unten = 0.0, (TIEFE / 2 - KNICK) / COS - T.FRONT_UNTEN_FASE
    u_links, u_rechts = -(BREITE / 2 - FASE), BREITE / 2 - FASE
    knopf_rechts = u_rechts - DG["u"] - DG["knopf_durchmesser"] / 2
    rand = {"oben": D_V0 - v_oben, "unten": v_unten - D_V1, "links": D_U0 - u_links}
    knopf_soll_v = (v_oben + v_unten) / 2
    erg = {k: round(v, 2) for k, v in rand.items()}
    erg.update({"glas_zu_knopf": round(DG["u"] - DG["knopf_durchmesser"] / 2 - D_U1, 2),
                "knopf_zu_rechter_kante": round(knopf_rechts, 2),
                "gruppe_versatz_u": round((rand["links"] - knopf_rechts) / 2, 3),
                "knopf_versatz_v": round(DG["v"] - knopf_soll_v, 3),
                "knopf_zu_glashoehe": round(DG["knopf_durchmesser"] / D_H, 3),
                "aktive_flaeche_ueber_mitte": round(((D_V0 + D_V1) / 2) - (D_V0 + DI["rand_oben"]
                                                    + (DI["sicht_hoehe"] - DI["aktiv_hoehe"]) / 2 + DI["aktiv_hoehe"] / 2), 2)})
    fehler = []
    if abs(rand["oben"] - rand["unten"]) > 0.1:
        fehler.append(f"Glas oben und unten ungleich weit vom Rand: {erg}")
    if abs(rand["links"] - knopf_rechts) > 0.1:
        fehler.append(f"Glas und Knopf nicht als Gruppe mittig: {erg}")
    if abs(erg["knopf_versatz_v"]) > 0.1:
        fehler.append("Knopf nicht auf der Mittellinie")
    if erg["glas_zu_knopf"] < 0.5 * DG["knopf_durchmesser"] / 2:
        fehler.append("Knopf zu nah am Glas")
    if not 0.55 <= erg["knopf_zu_glashoehe"] <= 0.65:
        fehler.append("Knopfdurchmesser nicht 55 bis 65 % der Glashöhe")
    return erg, fehler


# Außenhaut: nur gewollte Öffnungen -------------------------------------------

def _loecher_in(form, ebene):
    """Innere Ränder (Öffnungen) in Außenflächen einer Ebene. ebene: (Punkt, Normale)."""
    import cadquery as cq
    p0, n = cq.Vector(*ebene[0]), cq.Vector(*ebene[1]).normalized()
    mitten = []
    for fl in form.Faces():
        if fl.geomType() != "PLANE":
            continue
        c = fl.Center()
        if abs((c - p0).dot(n)) > 0.02 or fl.normalAt(c).dot(n) < 0.999:
            continue
        for w in fl.innerWires():
            mitten.append(w.Center())
    return mitten


def aussenhaut(alle):
    """Zählt Öffnungen in den Sichtflächen; jede muss zu einer gewollten Öffnung gehören."""
    o = (0.0, SIN, COS)
    pruef = [
        ("front", "Schräge", (punkt(0, 40, 0), o), 2, "Displayausschnitt, Achsbund"),
        ("gehaeuse", "Deck", ((0, -60, H), (0, 0, 1)), 1, "Durchbruch der Platte"),
        ("gehaeuse", "Rückwand", ((0, -TIEFE / 2, 20), (0, -1, 0)), 2, "USB-C, Nadelloch für den Reset"),
        ("gehaeuse", "Seitenwand rechts", ((BREITE / 2, 0, 20), (1, 0, 0)), 0, ""),
        ("gehaeuse", "Seitenwand links", ((-BREITE / 2, 0, 20), (-1, 0, 0)), 0, ""),
        ("front", "Schürze rechts", ((BREITE / 2, 100, 20), (1, 0, 0)), 0, ""),
        ("front", "Schürze links", ((-BREITE / 2, 100, 20), (-1, 0, 0)), 0, ""),
    ]
    if "platte" in alle:
        pruef.append(("platte", "Oberseite", ((0, -36, H_PLATTE_OBEN), (0, 0, 1)), 0, ""))
    else:
        oben = alle["deckplatte"][0].BoundingBox().zmax
        pruef.append(("deckplatte", "Oberseite", ((0, -36, oben), (0, 0, 1)), 0, ""))
    erg, fehler = [], []
    for teil, flaeche, ebene, soll, was in pruef:
        n = len(_loecher_in(alle[teil][0], ebene))
        erg.append({"teil": teil, "flaeche": flaeche, "oeffnungen": n, "soll": soll, "gewollt": was})
        if n != soll:
            fehler.append(f"Außenhaut {teil}/{flaeche}: {n} Öffnungen, soll {soll}")
    # Unterseite des Bodens: jede Öffnung an einer bekannten Stelle
    import teile as T2
    soll_orte = ([(x, y) for x, y in T2.FUESSE] + T2.DOME_GEHAEUSE + T2.DOME_FRONT + T2.DOME_FRONT_KURZ
                 + T2.M3_ALU_FEST + [(T2.ANSCHLAG_X, T2.ANSCHLAG_Y)] + T2.FANG
                 + [(x, T2.LS_Y) for x in T2.LS_SCHLITZE])
    unten = _loecher_in(alle["boden"][0], ((0, 0, Z_UNTEN), (0, 0, -1)))
    fremd = [(round(c.x, 1), round(c.y, 1)) for c in unten
             if min((c.x - x) ** 2 + (c.y - y) ** 2 for x, y in soll_orte) > 0.5 ** 2]
    erg.append({"teil": "boden", "flaeche": "Unterseite", "oeffnungen": len(unten), "soll": len(soll_orte),
                "gewollt": "Füße, Bodenschrauben, Zellenplatte, Anschlag, Kappen, Schallschlitze",
                "fremd": fremd})
    if fremd or len(unten) != len(soll_orte):
        fehler.append(f"Außenhaut Boden: {len(unten)} Öffnungen, soll {len(soll_orte)}, fremd {fremd}")
    return erg, fehler
