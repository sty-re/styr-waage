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

# Druckteile: Name, Gruppe (fest oder bewegt), Farbrolle
DRUCKTEILE = ["gehaeuse", "boden", "front", "platte", "traeger", "drehknopf", "kragen", "klemmrahmen",
              "akkudeckel"]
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
    n_rueck_max = n_rueck + DI["dicke_toleranz"]
    nv, nr = PL["n_vorderseite"], PL["n_vorderseite"] + PL["dicke"]
    z = {}
    # Wiegezelle in drei Stücken: festes Ende, Messteil, Lastende
    y0, y1 = T.ZELLE_Y0, T.ZELLE_Y1
    b = T.BLOCK
    z["zelle_fest"] = (kasten(T.ZELLE_X1 - b, T.ZELLE_X1, y0, y1, Z_ZELLE_U, Z_ZELLE_O), "alu")
    z["zelle_mitte"] = (kasten(T.ZELLE_X0 + b, T.ZELLE_X1 - b, y0, y1, Z_ZELLE_U, Z_ZELLE_O), "alu")
    z["zelle_last"] = (kasten(T.ZELLE_X0, T.ZELLE_X0 + b, y0, y1, Z_ZELLE_U, Z_ZELLE_O), "alu")
    x0, x1, ya, yb = T.ALU_FEST
    z["alu_fest"] = (kasten(x0, x1, ya, yb, Z_ZELLE_U - ALU, Z_ZELLE_U), "stahl")
    x0, x1, ya, yb = T.ALU_LAST
    z["alu_last"] = (kasten(x0, x1, ya, yb, Z_ZELLE_O, Z_ZELLE_O + ALU), "stahl")
    rk, hk = KT["m6_kopf_durchmesser"] / 2, KT["m6_kopf_hoehe"]
    z["m6_fest"] = (vereinige([walze(X_FEST, y, rk, Z_ZELLE_U - ALU - hk, Z_ZELLE_U - ALU) for y in ZELL_LOECHER_Y]),
                    "stahl")
    z["m6_last"] = (vereinige([walze(X_LAST, y, rk, Z_ZELLE_O + ALU, Z_ZELLE_O + ALU + hk) for y in ZELL_LOECHER_Y]),
                    "stahl")
    z["anschlagschraube"] = (walze(T.ANSCHLAG_X, T.ANSCHLAG_Y, 1.5, Z_ZELLE_U - UEBERLAST_WEG - 6.0,
                                   Z_ZELLE_U - UEBERLAST_WEG), "stahl")
    # Fangbolzen: M3x8, von unten durch die Brücke im Boden in den Dom der Spinne
    kopf_o = T.FANG_BRUECKE_U - FANG_OBEN
    kr, kh = KT["schraube_kopf_durchmesser"] / 2, KT["schraube_kopf_hoehe"]
    z["fangbolzen"] = (vereinige([walze(x, y, kr, kopf_o - kh, kopf_o).fuse(walze(x, y, KT["kernloch"] / 2, kopf_o - 0.01,
                                                                                    kopf_o + 8.0))
                                  for x, y in T.FANG]), "stahl")
    z["magnete"] = (vereinige([walze(x, y, T.MAGNET_R, PLATTE_U - T.MAGNET_H, PLATTE_U) for x, y in T.MAGNETE]
                              + [walze(x, y, T.SCHEIBE_R, PLATTE_U, PLATTE_U + T.SCHEIBE_H) for x, y in T.MAGNETE]),
                    "stahl")
    z["akkupolster"] = (platte_xy(30.0, 20.0, 2.0, Z_BODEN + AK["dicke"], T.FACH_O - 2.0, T.FACH_X, T.FACH_Y),
                        "gummi")
    # Akku, neu, mittig im Fach
    z["akku"] = (kasten(T.FACH_X - AK["laenge"] / 2, T.FACH_X + AK["laenge"] / 2, T.FACH_Y - AK["breite"] / 2,
                        T.FACH_Y + AK["breite"] / 2, Z_BODEN, Z_BODEN + AK["dicke"]), "akku")
    # Füße
    z["fuesse"] = (vereinige([walze(x, y, KT["fuss_durchmesser"] / 2, Z_UNTEN + KT["fuss_senkung"] - KT["fuss_hoehe"],
                                    Z_UNTEN + KT["fuss_senkung"]) for x, y in T.FUESSE]), "gummi")
    # Display mit größter Dicke
    z["display"] = (kasten_f(D_U0, D_U1, D_V0, D_V1, n_glas, n_rueck_max), "glas")
    # 40-poliges Kabel: Umlenkung unter der Modulkante, Versteifung auf der Rückseite, Rest zum Stecker
    steif = DI["kabel40_steif"] - 3.23
    biege = DI["kabel_biegeraum"]
    kabel = [
        kasten_f(K40_U0, K40_U1, D_V1, D_V1 + biege, n_glas + 1.5, n_rueck_max + DI["kabel40_steif_dicke"] + 0.3),
        kasten_f(K40_U0, K40_U1, D_V1 - steif, D_V1, n_rueck_max, n_rueck_max + DI["kabel40_steif_dicke"]),
        kasten_f(K40_U0, K40_U1, PL["fpc40_v"], D_V1 - steif + 0.01, n_rueck_max, nv - 0.5),
        kasten_f(K6_U0, K6_U1, D_V1, D_V1 + biege, n_glas + 1.5, n_rueck_max + 1.0),
        kasten_f(K6_U0, K6_U1, PL["fpc6_v"], D_V1 + 0.01, n_rueck_max, nv - 0.5),
    ]
    z["displaykabel"] = (vereinige(kabel), "kabel")
    # Platine mit Bauteilräumen
    u0, u1, v0, v1 = PL["u_min"], PL["u_max"], PL["v_min"], PL["v_max"]
    z["platine"] = (kasten_f(u0, u1, v0, v1, nv, nr).cut(
        kasten_f(PL["u_max"] - 5.8, u1 + 1, PL["usb_v"] - 4.65, PL["usb_v"] + 4.65, nv - 1, nr + 1)), "platine")
    frei = [kasten_f(K40_U0 - 0.5, K40_U1 + 0.5, PL["fpc40_v"] - 14, v1 + 1, nv - 6, nv + 0.01),
            kasten_f(K6_U0 - 0.5, K6_U1 + 0.5, PL["fpc6_v"] - 7, v1 + 1, nv - 6, nv + 0.01)]
    frei += [walze_f(u, v, 3.7, nv - 6, nv + 0.01) for u, v in PL["loecher"]]
    frei += [kasten_f(a, b_, c, d, nv - 6, nv + 0.01) for a, b_, c, d, _ in PL["sperr_vorderseite"]]
    knopf_u, knopf_v = DG["u"], DG["v"]
    frei.append(kasten_f(knopf_u - 7, knopf_u + 7, knopf_v - 7.5, knopf_v + 7.5, nv - 7, nv + 0.01))
    uu, nu, vu = PL["u_max"] + PL["usb_ueberstand"], PL["usb_mitte_n"], PL["usb_v"]
    usb_ausschnitt = kasten_f(uu - 7.4, u1 + 1, vu - 4.65, vu + 4.65, nv - 6, nr + 0.01)
    frei.append(usb_ausschnitt)
    for u, b_ in ((PL["stecker_wiegezelle_u"], 12.0), (PL["stecker_akku_u"], 8.0)):
        frei.append(kasten_f(u - b_ / 2 - 0.5, u + b_ / 2 + 0.5, v1 - 7.0, v1 + 1, nv - 6, nv + 0.01))
    bau = kasten_f(u0, u1, v0, v1, nv - PL["hoehe_bauteile_max"], nv).cut(*frei)
    sperr = [kasten_f(a, b_, c, max(d, c + 0.1), nv - h, nv) for a, b_, c, d, h in PL["sperr_vorderseite"]]
    sperr = [s.cut(*frei) for s in sperr]
    z["bauteile"] = (vereinige([bau] + sperr), "bauteile")
    z["loetseite"] = (kasten_f(u0, u1, v0, v1, nr, nr + PL["hoehe_rueckseite_max"]).cut(
        kasten_f(PL["u_max"] - 5.8, u1 + 1, PL["usb_v"] - 4.65, PL["usb_v"] + 4.65, nr - 1, nr + 5)), "bauteile")
    # Drehgeber (Gehäuse 6 mm hoch angenommen, am Teil messen) und Achse
    ach = DG["achse_ueber_platine"]
    ra = DG["achse_durchmesser"] / 2
    d_teil = walze_f(knopf_u, knopf_v, ra, nv - ach, nv - ach + 5.0).cut(
        kasten_f(knopf_u + 1.5, knopf_u + 5, knopf_v - 5, knopf_v + 5, nv - ach - 1, nv - ach + 5.01))
    z["drehgeber"] = (vereinige([kasten_f(knopf_u - 6.25, knopf_u + 6.25, knopf_v - 6.7, knopf_v + 6.7, nv - 6.0, nv),
                                 walze_f(knopf_u, knopf_v, ra, nv - ach + 4.99, nv - 5.99), d_teil]), "stahl")
    # USB-C, Mitte in der Platinenebene
    uu = PL["u_max"] + PL["usb_ueberstand"]
    nu = PL["usb_mitte_n"]
    z["usb"] = (kasten_f(PL["u_max"] - 5.8, uu, PL["usb_v"] - 4.47, PL["usb_v"] + 4.47, nu - 1.63, nu + 1.63), "stahl")
    # JST-Buchsen mit gestecktem Stecker und Kabelbogen
    for name, u, b_ in (("stecker_zelle", PL["stecker_wiegezelle_u"], 12.0), ("stecker_akku", PL["stecker_akku_u"], 8.0)):
        z[name] = (kasten_f(u - b_ / 2, u + b_ / 2, PL["v_max"] - 6.0, PL["v_max"] + 10.0, nv - PL["stecker_hoehe"], nv),
                   "bauteile")
    # Kabel der Wiegezelle: an der festen Seite abgefangen, lose Schlaufe, vorn
    # am Boden entlang (vor der Akkubuchse vorbei) und von unten in die Buchse
    bx, by = T.ZELLE_X1 + 14.0, T.ZELLE_Y1 - 6.0
    zk = Z_BODEN + 3.5 + 2.0

    def buchse(u, r):
        a = punkt(u, PL["v_max"] + 10.0 + r + 0.1, nv - PL["stecker_hoehe"] / 2)
        b_ = punkt(u, PL["v_max"] + 15.0, nv - PL["stecker_hoehe"] / 2)
        return [b_, a]
    pfad = [(T.ZELLE_X1 + 2.1, by, 22.0), (bx - 6, by, 14.0), (bx, by, zk), (84.0, by + 6, zk), (84.0, 20.0, 12.0),
            (82.0, 40.0, zk), (82.0, 46.0, zk), (84.0, 100.0, Z_BODEN + 2.5), (72.0, 115.0, Z_BODEN + 2.5),
            (48.0, 116.0, Z_BODEN + 2.5)] + buchse(PL["stecker_wiegezelle_u"], 2.0)
    z["kabel_zelle"] = (_kette(pfad, 1.95), "kabel")
    ende = punkt(PL["stecker_akku_u"], PL["v_max"] + 10.0 + 1.3, nv - PL["stecker_hoehe"] / 2)
    pfad = [(T.FACH_X + 14.0, T.FACH_Y + T.FACH_T / 2 + T.FACH_WAND + 1.3, T.FACH_O - 4.0), (30.0, 85.0, 9.0),
            (48.0, 103.0, 9.0), (58.0, 108.0, 13.0), (63.0, 112.5, 12.0), ende]
    z["kabel_akku"] = (_kette(pfad, 1.2), "kabel")
    return z


def baue(variante):
    """Alle Teile eines Zusammenbaus. Name -> (Form, Farbrolle)."""
    druck = {
        "gehaeuse": (T.gehaeuse(), "koerper"), "boden": (T.boden(), "boden"),
        "front": (T.front(variante), "front"), "platte": (T.platte(), "platte"),
        "traeger": (T.traeger(), "boden"), "drehknopf": (T.drehknopf(), "knopf"),
        "kragen": (T.kragen(), "boden"), "klemmrahmen": (T.klemmrahmen(variante), "boden"),
        "akkudeckel": (T.akkudeckel(), "boden"),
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
    bb = form.BoundingBox()
    return form.translate(V(-(bb.xmin + bb.xmax) / 2, -(bb.ymin + bb.ymax) / 2, -bb.zmin))


def exportiere(variante, druck, zukauf, mit_teilen=True):
    AUSGABE.mkdir(exist_ok=True)
    zusatz = "" if variante == EMPFEHLUNG else f"-{variante}"
    if mit_teilen:
        for name, (form, _) in druck.items():
            if name not in ("front", "klemmrahmen", "drehknopf") and variante != EMPFEHLUNG:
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
