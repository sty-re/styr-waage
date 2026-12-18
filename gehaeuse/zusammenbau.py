"""Zusammenbau der Styr-Waage: Druckteile, Zukaufteile und Platzhalter.

python zusammenbau.py [--variante blende|fenster|tasche|alle]

Schreibt je Druckteil eine STEP-Datei in Einbaulage und eine 3MF-Datei
in Drucklage nach ausgabe/, dazu ausgabe/zusammenbau-<variante>.step.
"""
import argparse
import math
import pathlib

import cadquery as cq

import teile as T
from geometrie import V, in_front, kasten, kasten_f, platte_xy, vereinige, walze, walze_f
from masse import *  # noqa: F401,F403

AUSGABE = pathlib.Path(__file__).resolve().parent / "ausgabe"

# Farben (sRGB 0..1)
FARBEN = {
    "graphit": (0.23, 0.23, 0.25), "weiss": (0.89, 0.89, 0.91), "schwarz": (0.07, 0.07, 0.08),
    "boden": (0.14, 0.14, 0.15), "alu": (0.73, 0.74, 0.76), "platine": (0.05, 0.35, 0.29),
    "bauteile": (0.45, 0.50, 0.48), "glas": (0.04, 0.04, 0.05), "akku": (0.35, 0.38, 0.44),
    "kabel": (0.80, 0.55, 0.20), "gummi": (0.10, 0.10, 0.10), "stahl": (0.55, 0.56, 0.58),
    "raum": (0.90, 0.30, 0.30),
}

# Stecker J1 für das Flachkabel zur Rückplatine an der Unterkante der Hauptplatine
# (Kinghelm KH-FPC1.0-H2.0SMT-24P, Pads u ±14,8, 2,0 mm hoch, Mund an der Kante)
KABEL_RUECK_U = PL["kabel_rueck_u"]
J1_BREITE, J1_TIEFE, J1_HOEHE = 31.0, 6.5, 2.0

# Druckteile: Name, Gruppe (fest oder bewegt), Farbrolle
DRUCKTEILE = ["gehaeuse", "boden", "front", "platte", "traeger", "drehknopf", "kragen", "klemmrahmen",
              "akkudeckel", "achsbund", "kappen"]
BEWEGT = {"platte", "traeger", "alu_last", "zelle_last", "m6_last", "fangbolzen", "magnete"}


def _kette(punkte, r):
    """Kabel als Kette aus Zylindern und Kugeln (robuster als ein Sweep)."""
    teile = [cq.Solid.makeSphere(r, V(*p)) for p in punkte]
    for a, b in zip(punkte, punkte[1:]):
        va, vb = V(*a), V(*b)
        teile.append(cq.Solid.makeCylinder(r, (vb - va).Length, pnt=va, dir=vb - va))
    return vereinige(teile)


def zukaufteile(variante):
    """Zukaufteile und Platzhalter für Bauräume. Name -> (Form, Farbe)."""
    n_glas, n_rueck, n_ru, n_ro = T.display_lage(variante)
    n_rueck_max = n_rueck + (DI["dicke_toleranz"] if VARIANTEN[variante]["rand"] is not None else 0.0)
    nv, nr = PL["n_vorderseite"], PL["n_vorderseite"] + PL["dicke"]
    z = {}
    # Wiegezelle in drei Stücken: festes Ende, Messteil, Lastende
    y0, y1 = T.ZELLE_Y0, T.ZELLE_Y1
    b = T.BLOCK
    z["zelle_fest"] = (kasten(T.ZELLE_X1 - b, T.ZELLE_X1, y0, y1, Z_ZELLE_U, Z_ZELLE_O), "alu")
    z["zelle_mitte"] = (kasten(T.ZELLE_X0 + b, T.ZELLE_X1 - b, y0, y1, Z_ZELLE_U, Z_ZELLE_O), "alu")
    z["zelle_last"] = (kasten(T.ZELLE_X0, T.ZELLE_X0 + b, y0, y1, Z_ZELLE_U, Z_ZELLE_O), "alu")
    # Aluplatten mit 90°-Senkungen; die M6-Senkschrauben liegen bündig in ihrer Außenseite
    rk, hk = KT["m6_kopf_durchmesser"] / 2, KT["m6_kopf_hoehe"]

    def senkkopf(x, y, z, richtung):
        return cq.Solid.makeCone(rk, rk - hk, hk, pnt=V(x, y, z), dir=V(0, 0, richtung))
    fest = [senkkopf(X_FEST, y, Z_ZELLE_U - ALU, 1) for y in ZELL_LOECHER_Y]
    last = [senkkopf(X_LAST, y, Z_ZELLE_O + ALU, -1) for y in ZELL_LOECHER_Y]
    x0, x1, ya, yb = T.ALU_FEST
    z["alu_fest"] = (kasten(x0, x1, ya, yb, Z_ZELLE_U - ALU, Z_ZELLE_U).cut(*fest), "stahl")
    x0, x1, ya, yb = T.ALU_LAST
    z["alu_last"] = (kasten(x0, x1, ya, yb, Z_ZELLE_O, Z_ZELLE_O + ALU).cut(*last), "stahl")
    z["m6_fest"] = (vereinige(fest), "stahl")
    z["m6_last"] = (vereinige(last), "stahl")
    z["anschlagschraube"] = (walze(T.ANSCHLAG_X, T.ANSCHLAG_Y, 1.5, Z_ZELLE_U - UEBERLAST_WEG - 6.0,
                                   Z_ZELLE_U - UEBERLAST_WEG), "stahl")
    # Fangbolzen: M3x8 mit großer Scheibe, von unten in den Zapfen der Spinne
    kopf_o = T.FANG_ZAPFEN_U - T.FANG_SCHEIBE_H
    kr, kh = KT["schraube_kopf_durchmesser"] / 2, KT["schraube_kopf_hoehe"]
    z["fangbolzen"] = (vereinige([walze(x, y, kr, kopf_o - kh, kopf_o + 0.01)
                                  .fuse(walze(x, y, T.FANG_SCHEIBE_R, kopf_o, T.FANG_ZAPFEN_U))
                                  for x, y in T.FANG]), "stahl")
    z["magnete"] = (vereinige([walze(x, y, T.MAGNET_R, PLATTE_U - T.MAGNET_H, PLATTE_U) for x, y in T.MAGNETE]
                              + [walze(x, y, T.SCHEIBE_R, PLATTE_U, PLATTE_U + T.SCHEIBE_H) for x, y in T.MAGNETE]),
                    "stahl")
    z["akkupolster"] = (platte_xy(20.0, 30.0, 2.0, Z_BODEN + AK["dicke"], T.FACH_O - 2.0, T.FACH_X, T.FACH_Y),
                        "gummi")
    # Akku, neu, mittig im Fach
    z["akku"] = (kasten(T.FACH_X - AK["breite"] / 2, T.FACH_X + AK["breite"] / 2, T.FACH_Y - AK["laenge"] / 2,
                        T.FACH_Y + AK["laenge"] / 2, Z_BODEN, Z_BODEN + AK["dicke"]), "akku")
    # Füße
    z["fuesse"] = (vereinige([walze(x, y, KT["fuss_durchmesser"] / 2, Z_UNTEN + KT["fuss_senkung"] - KT["fuss_hoehe"],
                                    Z_UNTEN + KT["fuss_senkung"]) for x, y in T.FUESSE]), "gummi")
    # Dichtband um die Modulkante (bündiges Glas) und Dichtband unter der Leiste am Knick
    if VARIANTEN[variante]["rand"] is None:
        k = T.DICHT_SPALT
        aussen_ = kasten_f(D_U0 - k + 0.02, D_U1 + k - 0.02, D_V0 - k + 0.02, D_V1 + k - 0.02, T.DICHT_N0, T.DICHT_N1)
        z["dichtband"] = (aussen_.cut(kasten_f(D_U0, D_U1, D_V0, D_V1, 0, 10)), "gummi")
    t = 1.0
    zt = lambda y: y - T.Y_DECK + H_INNEN  # noqa: E731
    from geometrie import polygon_yz
    band = polygon_yz([(T.Y_DECK - 3.0, zt(T.Y_DECK - 3.0) - 0.02), (T.Y_DECK - 0.3, zt(T.Y_DECK - 0.3) - 0.02),
                       (T.Y_DECK - 0.3 - t / 2 ** 0.5, zt(T.Y_DECK - 0.3) - 0.02 - t / 2 ** 0.5 * 1.0 - 0.7),
                       (T.Y_DECK - 3.0 - t / 2 ** 0.5, zt(T.Y_DECK - 3.0) - 0.02 - t / 2 ** 0.5 - 0.7)], -90, 90)
    z["knickdichtung"] = (band, "gummi")
    # Display mit größter Dicke
    z["display"] = (kasten_f(D_U0, D_U1, D_V0, D_V1, n_glas, n_rueck_max), "glas")
    # 40-poliges Kabel: Umlenkung unter der Modulkante, Versteifung auf der Rückseite, Rest zum Stecker
    steif = DI["kabel40_steif"] - 3.23
    biege = DI["kabel_biegeraum"]
    kabel = [
        kasten_f(K40_U0, K40_U1, D_V1, D_V1 + biege, n_glas + 2.05, n_rueck_max + DI["kabel40_steif_dicke"] + 0.3),
        kasten_f(K40_U0, K40_U1, D_V1 - steif, D_V1, n_rueck_max, n_rueck_max + DI["kabel40_steif_dicke"]),
        kasten_f(K40_U0, K40_U1, PL["fpc40_v"], D_V1 - steif + 0.01, n_rueck_max, nv - 0.5),
        kasten_f(K6_U0, K6_U1, D_V1, D_V1 + biege, n_glas + 2.05, n_rueck_max + 1.0),
        kasten_f(K6_U0, K6_U1, PL["fpc6_v"], D_V1 + 0.01, n_rueck_max, nv - 0.5),
    ]
    z["displaykabel"] = (vereinige(kabel), "kabel")
    # Platine mit Bauteilräumen
    u0, u1, v0, v1 = PL["u_min"], PL["u_max"], PL["v_min"], PL["v_max"]
    z["platine"] = (kasten_f(u0, u1, v0, v1, nv, nr).cut(
        *[walze_f(u, v, PL["loch_durchmesser"] / 2, nv - 1, nr + 1) for u, v in PL["loecher"]]), "platine")
    frei = [kasten_f(K40_U0 - 0.5, K40_U1 + 0.5, PL["fpc40_v"] - 14, v1 + 1, nv - 6, nv + 0.01),
            kasten_f(K6_U0 - 0.5, K6_U1 + 0.5, PL["fpc6_v"] - 7, v1 + 1, nv - 6, nv + 0.01)]
    frei += [walze_f(u, v, 3.7, nv - 6, nv + 0.01) for u, v in PL["loecher"]]
    frei += [kasten_f(a, b_, c, d, nv - 6, nv + 0.01) for a, b_, c, d, _ in PL["sperr_vorderseite"]]
    knopf_u, knopf_v = DG["u"], DG["v"]
    frei.append(kasten_f(knopf_u - 7, knopf_u + 7, knopf_v - 7.5, knopf_v + 7.5, nv - 7, nv + 0.01))
    for u, b_ in ((PL["stecker_wiegezelle_u"], 12.0), (KABEL_RUECK_U, J1_BREITE)):
        frei.append(kasten_f(u - b_ / 2 - 0.5, u + b_ / 2 + 0.5, v1 - 7.0, v1 + 1, nv - 6, nv + 0.01))
    bau = kasten_f(u0, u1, v0, v1, nv - PL["hoehe_bauteile_max"], nv).cut(*frei)
    sperr = [kasten_f(a, b_, c, max(d, c + 0.1), nv - h, nv) for a, b_, c, d, h in PL["sperr_vorderseite"]]
    sperr = [s.cut(*frei) for s in sperr]
    z["bauteile"] = (vereinige([bau] + sperr), "bauteile")
    z["loetseite"] = (kasten_f(u0, u1, v0, v1, nr, nr + PL["hoehe_rueckseite_max"]), "bauteile")
    # Drehgeber (Gehäuse 6 mm hoch angenommen, am Teil messen) und Achse
    ach = DG["achse_ueber_platine"]
    ra = DG["achse_durchmesser"] / 2
    d_teil = walze_f(knopf_u, knopf_v, ra, nv - ach, nv - ach + 5.0).cut(
        kasten_f(knopf_u + 1.5, knopf_u + 5, knopf_v - 5, knopf_v + 5, nv - ach - 1, nv - ach + 5.01))
    z["drehgeber"] = (vereinige([kasten_f(knopf_u - 6.25, knopf_u + 6.25, knopf_v - 6.7, knopf_v + 6.7, nv - 6.0, nv),
                                 walze_f(knopf_u, knopf_v, ra, nv - ach + 4.99, nv - 5.99), d_teil]), "stahl")
    # JST-Buchsen mit gestecktem Stecker und Kabelbogen
    u = PL["stecker_wiegezelle_u"]
    z["stecker_zelle"] = (kasten_f(u - 6.0, u + 6.0, PL["v_max"] - 6.0, PL["v_max"] + 10.0, nv - PL["stecker_hoehe"],
                                   nv), "bauteile")
    u = KABEL_RUECK_U
    z["stecker_rueck"] = (kasten_f(u - J1_BREITE / 2, u + J1_BREITE / 2, PL["v_max"] - J1_TIEFE, PL["v_max"],
                                   nv - J1_HOEHE, nv), "bauteile")
    # Rückplatine mit Lasche, USB-Buchse, Freiraum darüber (Bauraum für Bauteile)
    rz0, rz1 = RP["unterseite_z"], T.RP_O
    platte_rp = kasten(RP["x_min"], RP["x_max"], RP["y_min"], RP["y_max"], rz0, rz1).fuse(
        kasten(RP["lasche_x"][0], RP["lasche_x"][1], RP["lasche_y_min"], RP["y_min"] + 0.01, rz0, rz1))
    platte_rp = platte_rp.cut(*[walze(x, y, RP["loch_durchmesser"] / 2, rz0 - 1, rz1 + 1) for x, y in RP["loecher"]])
    z["rueckplatine"] = (platte_rp.clean(), "platine")
    bx, yb = RP["buchse_x"], RP["buchse_vorderkante_y"]
    sk = cq.Sketch().slot(RP["buchse_breite"] - RP["buchse_hoehe"], RP["buchse_hoehe"])
    z["usb_buchse"] = (cq.Workplane("XZ", origin=(0, yb, 0)).center(bx, rz1 + RP["buchse_hoehe"] / 2).placeSketch(sk)
                       .extrude(-RP["buchse_laenge"]).val(), "stahl")
    z["rp_bauraum"] = (kasten(RP["x_min"] + 0.5, RP["x_max"] - 0.5, RP["y_min"] + 0.5, RP["y_max"] - 0.5, rz1,
                              T.RP_FREI_O).cut(kasten(bx - 6, bx + 6, -200, yb + RP["buchse_laenge"] + 0.5, 0, 100)),
                       "raum")
    # Kabel der Wiegezelle: an der festen Seite abgefangen, rechts vom Flachkabel nach vorn,
    # vor der Spinne über das Flachkabel nach links, durch die vordere Rippe zum Stecker
    by = T.ZELLE_Y1 - 6.0
    zk = Z_BODEN + 3.5 + 2.0
    xk, xv = T.ZELLKABEL_X, T.ZELLKABEL_X_VORN
    zb = Z_BODEN + 0.35 + 1.95 + 0.05          # liegt auf dem Flachkabel

    def buchse(u, r):
        a = punkt(u, PL["v_max"] + 10.0 + r + 0.1, nv - PL["stecker_hoehe"] / 2)
        b_ = punkt(u, PL["v_max"] + 15.0, nv - PL["stecker_hoehe"] / 2)
        return [b_, a]
    pfad = [(T.ZELLE_X1 + 2.1, by, Z_ZELLE_U + 11.0), (74.0, by, 18.5), (xk, by + 4, Z_ZELLE_U + 2.2),
            (xk, T.ALU_FEST[3] + 2.0, Z_ZELLE_U + 2.0), (xk, -3.0, zk), (xk, 25.0, zk), (xk, 31.0, zk),
            (72.0, 37.0, zb), (54.0, 38.5, zb), (49.5, 38.5, zk), (xv, 41.0, zk), (xv, 48.0, zk), (xv, 56.0, 10.0), (xv, 62.0, Z_BODEN + 2.5),
            (xv, 100.0, Z_BODEN + 2.5)] + buchse(PL["stecker_wiegezelle_u"], 2.0)
    z["kabel_zelle"] = (_kette(pfad, 1.95), "kabel")
    # Akku zur Rückplatine (kurz), Rückplatine zur Hauptplatine (rechts an Zelle und Spinne vorbei)
    ax = T.FACH_KABEL[1] + 1.5
    pfad = [(ax, T.FACH_Y - 16.0, T.FACH_O - 4.0), (-20.0, -110.0, 12.5), (RP["x_min"] + 4.0, -110.0, rz1 + 2.0)]
    z["kabel_akku"] = (_kette(pfad, 1.2), "kabel")
    import band as B
    z["kabel_rueck"] = (B.band()[0], "kabel")
    return z


def baue(variante):
    """Alle Teile eines Zusammenbaus. Name -> (Form, Farbrolle)."""
    druck = {
        "gehaeuse": (T.gehaeuse(), "koerper"), "boden": (T.boden(), "boden"),
        "front": (T.front(variante), "front"), "platte": (T.platte(), "platte"),
        "traeger": (T.traeger(), "boden"), "drehknopf": (T.drehknopf(), "knopf"),
        "kragen": (T.kragen(), "boden"), "klemmrahmen": (T.klemmrahmen(variante), "boden"),
        "akkudeckel": (T.akkudeckel(), "boden"), "achsbund": (T.achsbund(), "boden"),
        "kappen": (T.kappen(), "boden"),
    }
    return druck, zukaufteile(variante)


def farbe(rolle, schema, variante):
    """Farbe einer Rolle im Farbschema graphit oder weiss."""
    dunkel = VARIANTEN[variante]["front_dunkel"]
    if rolle == "koerper":
        return FARBEN[schema]
    if rolle == "platte":
        return FARBEN[schema]
    if rolle in ("front", "knopf"):
        return FARBEN["schwarz"] if dunkel else FARBEN[schema]
    return FARBEN.get(rolle, FARBEN["boden"])


# Drucklage und Spiegelung ------------------------------------------------

def spiegeln(form):
    """masse.toml ist linkshändig (y zum Benutzer). Für STEP, 3MF und Bilder
    wird y gespiegelt, damit das Display links und der Knopf rechts sitzen."""
    return form.mirror("XZ")


def aus_front(form):
    return form.translate(V(0, -KNICK, -H)).rotate(V(0, 0, 0), V(1, 0, 0), math.degrees(WINKEL))


def drucklage(name, form):
    """Dreht ein Teil in seine Drucklage und legt es mittig auf z = 0."""
    if name in ("gehaeuse", "platte", "kragen", "traeger", "akkudeckel"):
        form = form.rotate(V(0, 0, 0), V(1, 0, 0), 180)       # Sichtseite nach unten
    elif name in ("front", "klemmrahmen", "drehknopf"):
        form = aus_front(form).rotate(V(0, 0, 0), V(1, 0, 0), 180)   # Außenseite nach unten
    elif name == "achsbund":
        form = aus_front(form)                                         # Flansch nach unten
    bb = form.BoundingBox()
    return form.translate(V(-(bb.xmin + bb.xmax) / 2, -(bb.ymin + bb.ymax) / 2, -bb.zmin))


def exportiere(variante, druck, zukauf, mit_teilen=True):
    AUSGABE.mkdir(exist_ok=True)
    zusatz = "" if variante == EMPFEHLUNG else f"-{variante}"
    if mit_teilen:
        for name, (form, _) in druck.items():
            if name not in ("front", "klemmrahmen") and variante != EMPFEHLUNG:
                continue
            cq.exporters.export(spiegeln(form), str(AUSGABE / f"{name}{zusatz}.step"))
            cq.exporters.export(spiegeln(drucklage(name, form)), str(AUSGABE / f"{name}{zusatz}.3mf"),
                                tolerance=0.02, angularTolerance=0.1)
    asm = cq.Assembly(name=f"styr-waage-{variante}")
    for name, (form, rolle) in list(druck.items()) + list(zukauf.items()):
        asm.add(spiegeln(form), name=name, color=cq.Color(*farbe(rolle, "graphit", variante)))
    asm.export(str(AUSGABE / f"zusammenbau-{variante}.step"))


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--variante", default="alle")
    a = ap.parse_args()
    for v in (VARIANTEN if a.variante == "alle" else [a.variante]):
        d, z = baue(v)
        exportiere(v, d, z)
        print("geschrieben:", v)
