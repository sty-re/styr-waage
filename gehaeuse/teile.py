"""Die Druckteile der Styr-Waage, im Gerätesystem an ihrer Einbaulage."""
import math

import cadquery as cq

from geometrie import (V, abziehen, halbraum_f, in_front, kasten, kasten_f, koerper, platte_f,
                       platte_xy, polygon_yz, umriss, vereinige, walze, walze_f)
from masse import *  # noqa: F401,F403 (Maße und Bezugssysteme)

# Lage von Domen und Durchbrüchen, die mehrere Teile betreffen --------------

DOM_R = 4.5                    # Einsatz 4,6 mm, ringsum 2,2 mm Wand
_ecke = ECK - WAND - DOM_R
# Boden an Gehäuse: Einsätze in Domen des Gehäuses, die an Wand und Deck hängen
DOME_GEHAEUSE = ([(sx * (BREITE / 2 - ECK + _ecke / math.sqrt(2)), -(TIEFE / 2 - ECK + _ecke / math.sqrt(2)))
                  for sx in (-1, 1)]
                 + [(sx * 30.0, -(TIEFE / 2 - WAND - DOM_R)) for sx in (-1, 1)]
                 + [(sx * (BREITE / 2 - WAND - DOM_R), y) for sx in (-1, 1) for y in (-62.0, -5.0, 48.0)])
# Boden an Front: Dome der Front reichen senkrecht bis auf den Boden
DOME_FRONT = [(-94.5, 112.0), (94.5, 112.0), (28.0, 120.0), (80.0, 120.0)]
DOM_FRONT_R = 4.4

# Füße (3M Bumpon) und Abläufe im Boden
FUESSE = [(sx * 84.0, y) for sx in (-1, 1) for y in (-106.0, 55.0)]
ABLAEUFE = [(-10.0, 124.0), (52.0, 124.0)]

# Stützen des Bodens unter der Front (u, v), mit Schaumstoff auf dem Kopf
STUETZEN = [(-93.5, 20.0), (-93.5, 40.0), (88.0, 72.0), (85.0, 58.0)]
STUETZE_R = 3.0
STUETZE_N = FRONT_D + SCHAUM - 0.5

# Klemmrahmen: Dome in der Front (u, v)
RAHMEN_DOME = [(-93.0, 6.0), (-93.0, 56.0), (22.0, 4.6), (21.0, 68.0), (-25.0, 74.0)]
RAHMEN_ZENTRIER = RAHMEN_DOME[:2]     # Senkung über dem Dom: Passung 0,2 mm

# Wiegezelle und Aluplatten (x0, x1, y0, y1)
BLOCK = WZ["block_laenge"]
ZELLE_X0, ZELLE_X1 = Z_MITTE_X - WZ["laenge"] / 2, Z_MITTE_X + WZ["laenge"] / 2
ZELLE_Y0, ZELLE_Y1 = Z_MITTE_Y - WZ["breite"] / 2, Z_MITTE_Y + WZ["breite"] / 2
ALU_FEST = (ZELLE_X1 - BLOCK + 1.0, ZELLE_X1 + 10.0, Z_MITTE_Y - 25.0, Z_MITTE_Y + 25.0)
ALU_LAST = (ZELLE_X0 - 2.0, ZELLE_X0 + BLOCK - 1.0, Z_MITTE_Y - 20.0, Z_MITTE_Y + 20.0)
M3_ALU_FEST = [(X_FEST + 5.0, Z_MITTE_Y - 21.0), (X_FEST + 5.0, Z_MITTE_Y + 21.0)]
M3_TRAEGER = [(X_LAST - 7.0, Z_MITTE_Y), (X_LAST + 7.0, Z_MITTE_Y)]
ANSCHLAG_X, ANSCHLAG_Y = X_LAST, Z_MITTE_Y
RAND_ALU = 1.5                 # Rand um die Aluplatte am festen Ende, hält sie seitlich

# Fangbolzen: Anschläge nach unten, oben und zur Seite nahe den Plattenecken
FANG = [(-60.0, -90.0), (60.0, -90.0), (-60.0, 16.0), (60.0, 16.0)]
FANG_BRUECKE_U = Z_BODEN + 3.5            # Unterseite der Brücke im Fangbock
FANG_BRUECKE_D = 1.6
FANG_DOM_U = FANG_BRUECKE_U + FANG_BRUECKE_D + FANG_UNTEN   # Unterkante Dom der Spinne

# Platte: Passstifte (Kegel in Kegel, Kegel im Langloch) und Magnete
STIFT_1, STIFT_2 = (-55.0, -70.0), (60.0, -5.0)
STIFT_R, STIFT_LANG = 4.0, 4.0
MAGNETE = [(-30.0, -90.0), (30.0, 20.0)]
MAGNET_R, MAGNET_H = 5.0, 3.0
SCHEIBE_R, SCHEIBE_H = 6.0, 1.0

# Akkufach (Innenmaß), Mitte. Mittig vor der Zelle: Das Akkukabel (100 mm)
# reicht bis zur Buchse bei u = 66, und der Akku bleibt weit von der Antenne.
FACH_B, FACH_T = AK["laenge"] + 1.5, AK["breite"] + 1.5
FACH_X, FACH_Y = -5.0, 20.0
FACH_WAND = 1.6
FACH_DECKELLIPPE = 2.5
FACH_O = Z_BODEN + AK["fach_hoehe"] + FACH_DECKELLIPPE
FACH_DOME = [(FACH_X, FACH_Y - FACH_T / 2 - FACH_WAND - 2.8), (FACH_X, FACH_Y + FACH_T / 2 + FACH_WAND + 2.8)]
AKKU_SCHAUM = 2.0              # Schaumstoff unter dem Deckel, auf 1,2 mm gedrückt

# Rippen des Bodens
RIPPE = 2.4
RIPPE_UNTER_SPINNE = SPINNE_U - LUFT
RIPPE_SEITE_X = 90.0
RIPPE_SEITE_O = 34.0

# USB: Mitte der Buchse
USB_U = PL["u_max"] + PL["usb_ueberstand"]
USB_P = punkt(USB_U, PL["usb_v"], PL["usb_mitte_n"])
USB_R_INNEN = 6.6          # Stecker bis 12,5 x 7 mm mit Eckradius ab 2,1 mm passt in jeder Drehung
USB_SENKUNG = 1.6          # 45°-Senkung, der Rest der Wand gerade mit Spitze nach unten (druckt kopfüber)
USB_R_AUSSEN = USB_R_INNEN + USB_SENKUNG

# Knopf
KNOPF_U, KNOPF_V = DG["u"], DG["v"]
KNOPF_R = DG["knopf_durchmesser"] / 2
KNOPF_LUFT = 0.6
NUT_KNOPF_RI, NUT_KNOPF_RA, NUT_KNOPF_T = 5.0, 10.0, 2.5
ACHSLOCH_R = DG["achse_durchmesser"] / 2 + 0.5


def einsatz_loch(x, y, z_unten, nach_oben=True):
    """Bohrung für einen Gewindeeinsatz, von z_unten aus."""
    tiefe = KT["einsatz_laenge"] + 1.0
    z0, z1 = (z_unten, z_unten + tiefe) if nach_oben else (z_unten - tiefe, z_unten)
    return walze(x, y, KT["einsatz_loch"] / 2, z0, z1)


def oe(versatz, z0, z1):
    """Umriss des Durchbruchs im Deck, um versatz nach außen versetzt."""
    return platte_xy(OE_B + 2 * versatz, OE_T + 2 * versatz, max(OE_R + versatz, 0.5), z0, z1, PLATTE_X, PLATTE_Y)


def oe_schraeg(versatz, z0, hoehe, nach_innen=True):
    """Wie oe(), aber 45° verjüngt (Fase, Einführschräge)."""
    s = cq.Sketch().rect(OE_B + 2 * versatz, OE_T + 2 * versatz).vertices().fillet(max(OE_R + versatz, 0.5))
    w = cq.Workplane().workplane(offset=z0).placeSketch(s).extrude(hoehe, taper=45 if nach_innen else -45)
    return w.val().translate(V(PLATTE_X, PLATTE_Y, 0))


# Gehäuse -----------------------------------------------------------------

def aussenkoerper():
    return koerper(0, H, FASE, H, FASE, Z_UNTEN - 5).intersect(umriss(0, Z_BODEN, 200))


def innenraum(luft=0.0, unten=Z_UNTEN - 20):
    """Hohlraum des Gehäuses, um luft verkleinert."""
    k = 2 - math.sqrt(2)
    return koerper(WAND + luft, H_INNEN - luft, FASE_INNEN - luft * k,
                   H - SCHRAEGE_INNEN - luft / COS, FASE_INNEN_SCHRAEGE - luft * k, unten)


def frontoeffnung(einzug=FASE, y0=KNICK):
    return umriss(einzug, Z_UNTEN - 30, 200).intersect(kasten(-200, 200, y0, 300, -50, 300))


def knickleiste():
    """Leiste unter dem Deck am Knick, 45°: hält die Oberkante der Front."""
    r = 4.0
    return polygon_yz([(KNICK, H_INNEN), (KNICK, H_INNEN + 0.5), (KNICK - r, H_INNEN + 0.5), (KNICK - r, H_INNEN - r)],
                      -(BREITE / 2 - WAND / 2), BREITE / 2 - WAND / 2)


def gehaeuse():
    aussen = aussenkoerper()
    schale = aussen.cut(innenraum()).cut(frontoeffnung())
    teile = [schale, knickleiste()]
    # Dome für den Boden, mit Steg zur Wand
    for x, y in DOME_GEHAEUSE:
        if abs(y) < 100:
            richtung = (x / abs(x), 0.0)
        elif abs(x) < 60:
            richtung = (0.0, y / abs(y))
        else:
            lang = math.hypot(abs(x) - (BREITE / 2 - ECK), abs(y) - (TIEFE / 2 - ECK))
            richtung = ((abs(x) - (BREITE / 2 - ECK)) / lang * math.copysign(1, x),
                        (abs(y) - (TIEFE / 2 - ECK)) / lang * math.copysign(1, y))
        teile.append(walze(x, y, DOM_R, Z_BODEN, H_INNEN + 0.01))
        teile.append(walze(x + 2.5 * richtung[0], y + 2.5 * richtung[1], DOM_R - 1.0, Z_BODEN, H_INNEN + 0.01))
    form = vereinige(teile).intersect(aussen)

    loecher = [oe(0.0, H_INNEN - 1, H + 1)]
    loecher += [einsatz_loch(x, y, Z_BODEN) for x, y in DOME_GEHAEUSE]
    # USB-C: runde Senkung, Buchse um 30° gedreht
    x_wand = BREITE / 2
    loecher.append(cq.Solid.makeCone(USB_R_AUSSEN + 0.01, USB_R_INNEN - 0.01, USB_SENKUNG + 0.02,
                                     pnt=V(x_wand + 0.01, USB_P[1], USB_P[2]), dir=V(-1, 0, 0)))
    r = USB_R_INNEN
    tropfen = (cq.Workplane("YZ", origin=(x_wand - USB_SENKUNG + 0.01, 0, 0)).center(USB_P[1], USB_P[2])
               .circle(r).extrude(-(WAND - USB_SENKUNG + 4.0)).val())
    spitze = polygon_yz([(USB_P[1] - r / math.sqrt(2), USB_P[2] - r / math.sqrt(2)), (USB_P[1], USB_P[2] - r * math.sqrt(2)),
                         (USB_P[1] + r / math.sqrt(2), USB_P[2] - r / math.sqrt(2)), (USB_P[1], USB_P[2])],
                        x_wand - WAND - 4.0, x_wand - USB_SENKUNG + 0.01)
    loecher += [tropfen, spitze]
    return abziehen(form, loecher)


def kragen():
    """Kragenrahmen um den Durchbruch, wird von oben ins Deck geklebt.

    Zapfen im Deck (Lippe, 0,2 mm Luft), Flansch auf dem Deck, Kragen 2,5 mm
    über dem Deck. Die Außenseite fällt mit 45° ab, Wasser läuft nach außen.
    """
    teile = [oe(-LIPPE_LUFT, H_INNEN + EINFUEHR, H + 0.01),
             oe_schraeg(-LIPPE_LUFT - EINFUEHR, H_INNEN, EINFUEHR, nach_innen=False),
             oe(FLANSCH, H, H + 0.6),
             oe_schraeg(FLANSCH, H + 0.6, KRAGEN_O - H - 0.6)]
    form = vereinige(teile)
    return form.cut(oe(KRAGEN_INNEN, H_INNEN - 1, KRAGEN_O + 1)).clean()


# Boden -------------------------------------------------------------------

def stuetze(u, v):
    x, y, _ = punkt(u, v, STUETZE_N)
    s = walze(x, y, STUETZE_R, Z_BODEN - 0.01, H)
    return s.cut(halbraum_f(STUETZE_N))


def boden_lippe(versatz=(0.0, 0.0)):
    """Umlaufende Lippe des Bodens innen an der Gehäusewand, mit Einführschräge."""
    innen = innenraum(LIPPE_LUFT + LIPPE)
    ring = innenraum(LIPPE_LUFT).cut(innen).intersect(kasten(-200, 200, -200, 200, Z_BODEN - 0.01,
                                                             Z_BODEN + LIPPE_H))
    b, t, r = BREITE - 2 * (WAND + LIPPE_LUFT), TIEFE - 2 * (WAND + LIPPE_LUFT), ECK - WAND - LIPPE_LUFT
    oben = Z_BODEN + LIPPE_H - EINFUEHR
    schraeg = (cq.Workplane().workplane(offset=oben).placeSketch(cq.Sketch().rect(b, t).vertices().fillet(r))
               .extrude(EINFUEHR + 0.01, taper=45).val())
    ring = ring.intersect(umriss(WAND + LIPPE_LUFT, Z_BODEN - 1, oben).fuse(schraeg))
    return ring.translate(V(versatz[0], versatz[1], 0)) if any(versatz) else ring


def fangbock(x, y):
    """Bock mit Brücke für einen Fangbolzen; der Schraubenkopf sitzt darunter."""
    bock = walze(x, y, 6.0, Z_BODEN - 0.01, FANG_BRUECKE_U + FANG_BRUECKE_D)
    return bock


def rippen():
    r2 = RIPPE / 2
    teile = []
    ys = (-54.5, -17.5)
    for y in ys:           # Längsträger beidseits der Zelle, an der Auflage unterbrochen
        teile.append(kasten(-RIPPE_SEITE_X, ALU_FEST[0] - RAND_ALU, y - r2, y + r2, Z_BODEN - 0.01, RIPPE_UNTER_SPINNE))
    teile.append(kasten(ALU_FEST[1] + RAND_ALU, RIPPE_SEITE_X, ys[0] - r2, ys[0] + r2, Z_BODEN - 0.01,
                        RIPPE_UNTER_SPINNE))
    teile.append(kasten(-71.0 - r2, -71.0 + r2, ys[0], ys[1], Z_BODEN - 0.01, RIPPE_UNTER_SPINNE))
    for x in (-RIPPE_SEITE_X, RIPPE_SEITE_X):   # Seitenträger über den Füßen
        teile.append(kasten(x - r2, x + r2, -106.0, 57.0, Z_BODEN - 0.01, RIPPE_SEITE_O))
    teile.append(kasten(-RIPPE_SEITE_X, RIPPE_SEITE_X, -106.0 - r2, -106.0 + r2, Z_BODEN - 0.01, RIPPE_UNTER_SPINNE))
    teile.append(kasten(-RIPPE_SEITE_X, RIPPE_SEITE_X, 56.0 - r2, 56.0 + r2, Z_BODEN - 0.01, RIPPE_UNTER_SPINNE))
    for x in (-RIPPE_SEITE_X, RIPPE_SEITE_X):   # Knoten über den Füßen
        for y in (-106.0, 56.0):
            teile.append(walze(x, y, 3.0, Z_BODEN - 0.01, RIPPE_UNTER_SPINNE))
    return teile


def boden():
    lippe = boden_lippe().cut(*[walze(x, y, DOM_R + 2.7, Z_BODEN - 1, Z_BODEN + 10) for x, y in DOME_GEHAEUSE])
    teile = [umriss(SCHATTEN, Z_UNTEN, Z_BODEN), lippe]
    # Auflage des festen Endes: Polster, Rand hält die Aluplatte
    x0, x1, y0, y1 = ALU_FEST
    teile.append(kasten(x0 - RAND_ALU - 0.2, x1 + RAND_ALU + 0.2, y0 - RAND_ALU - 0.2, y1 + RAND_ALU + 0.2,
                        Z_BODEN - 0.01, Z_BODEN + PAD + 1.5))
    # Dom für den Anschlag unter dem Lastende
    teile.append(walze(ANSCHLAG_X, ANSCHLAG_Y, 4.5, Z_BODEN - 0.01, Z_BODEN + 3.4))
    # Akkufach mit runden Innenecken und gebrochenen Kanten
    aussen = platte_xy(FACH_B + 2 * FACH_WAND, FACH_T + 2 * FACH_WAND, 3.6, Z_BODEN - 0.01, FACH_O, FACH_X, FACH_Y)
    fach = cq.Workplane().add(aussen).edges(">Z").chamfer(0.5).val()
    fach = fach.cut(platte_xy(FACH_B, FACH_T, 2.0, Z_BODEN, FACH_O + 1, FACH_X, FACH_Y))
    teile.append(fach)
    for x, y in FACH_DOME:
        teile.append(walze(x, y, 4.3, Z_BODEN - 0.01, FACH_O))
    teile += [stuetze(u, v) for u, v in STUETZEN]
    teile += [fangbock(x, y) for x, y in FANG]
    # Brücken für Kabelbinder (Kabel der Wiegezelle)
    for bx, by in ((ZELLE_X1 + 14.0, ZELLE_Y1 - 6.0), (82.0, 40.0)):
        teile.append(kasten(bx - 3, bx + 3, by - 4, by + 4, Z_BODEN - 0.01, Z_BODEN + 3.5))
    teile += rippen()
    form = vereinige(teile)

    loecher = [kasten(x0 - 0.2, x1 + 0.2, y0 - 0.2, y1 + 0.2, Z_BODEN + PAD, Z_BODEN + 5)]   # Tasche für die Aluplatte
    for x, y in FUESSE:
        loecher.append(walze(x, y, KT["fuss_durchmesser"] / 2 + 0.25, Z_UNTEN - 1, Z_UNTEN + KT["fuss_senkung"]))
    for y in ZELL_LOECHER_Y:      # Köpfe der M6 am festen Ende, von unten durchgesteckt
        loecher.append(walze(X_FEST, y, KT["m6_kopf_durchmesser"] / 2 + 0.5, Z_UNTEN - 1, Z_BODEN + PAD + 0.01))
    for x, y in M3_ALU_FEST + DOME_GEHAEUSE + DOME_FRONT:
        loecher.append(walze(x, y, KT["durchgang"] / 2, Z_UNTEN - 1, Z_BODEN + PAD + 1))
        loecher.append(walze(x, y, KT["schraube_kopf_durchmesser"] / 2 + 0.3, Z_UNTEN - 1, Z_UNTEN + 1.0))
    loecher.append(walze(ANSCHLAG_X, ANSCHLAG_Y, KT["einsatz_loch"] / 2, Z_UNTEN - 1, Z_BODEN + 3.5))
    for x, y in FANG:             # Kammer für den Schraubenkopf, Loch in der Brücke
        loecher.append(walze(x, y, 3.5, Z_UNTEN - 1, FANG_BRUECKE_U))
        loecher.append(walze(x, y, 1.5 + FANG_SEITE, FANG_BRUECKE_U - 1, FANG_BRUECKE_U + FANG_BRUECKE_D + 1))
    for x, y in ABLAEUFE:
        loecher.append(walze(x, y, 1.5, Z_UNTEN - 1, Z_BODEN + 1))
    for x, y in FACH_DOME:
        loecher.append(einsatz_loch(x, y, FACH_O, nach_oben=False))
    # Kabelauslass des Akkufachs nach vorn, Tunnel der Kabelbinderbrücken
    loecher.append(kasten(FACH_X + 10, FACH_X + 18, FACH_Y + FACH_T / 2 - 1, FACH_Y + FACH_T / 2 + FACH_WAND + 1,
                          FACH_O - 6, FACH_O + 1))
    bx, by = ZELLE_X1 + 14.0, ZELLE_Y1 - 6.0
    loecher.append(kasten(bx - 1.5, bx + 1.5, by - 5, by + 5, Z_BODEN - 0.5, Z_BODEN + 1.5))
    loecher.append(kasten(82 - 5, 82 + 5, 40 - 1.5, 40 + 1.5, Z_BODEN - 0.5, Z_BODEN + 1.5))
    # Durchgänge der Kabel durch die Rippen (Kabel liegen bis 14 mm hoch)
    for x0_, x1_, y0_, y1_ in ((76.0, 88.5, -20.0, -15.0), (78.0, 88.5, 53.0, 59.0), (0.0, 40.0, 53.0, 59.0)):
        loecher.append(kasten(x0_, x1_, y0_, y1_, Z_BODEN + 0.01, 40))
    return abziehen(form, loecher)


def akkudeckel():
    """Deckel des Akkufachs mit Lippe ins Fach; Schaumstoff darunter hält den Akku."""
    y0, y1 = FACH_DOME[0][1] - 4.3, FACH_DOME[1][1] + 4.3
    d = platte_xy(FACH_B + 2 * FACH_WAND, FACH_T + 2 * FACH_WAND, 3.6, FACH_O, FACH_O + 1.6, FACH_X, FACH_Y)
    d = d.fuse(platte_xy(12, y1 - y0, 4.3, FACH_O, FACH_O + 1.6, FACH_X, (y0 + y1) / 2))
    bl, tl = FACH_B - 2 * LIPPE_LUFT, FACH_T - 2 * LIPPE_LUFT
    lippe = platte_xy(bl, tl, 1.8, FACH_O - FACH_DECKELLIPPE, FACH_O + 0.01, FACH_X, FACH_Y).cut(
        platte_xy(bl - 2 * LIPPE, tl - 2 * LIPPE, 0.5, FACH_O - 10, FACH_O + 1, FACH_X, FACH_Y))
    lippe = lippe.cut(kasten(FACH_X + 10, FACH_X + 18, FACH_Y, FACH_Y + 40, FACH_O - 10, FACH_O + 0.5))
    polster = platte_xy(30.0, 20.0, 2.0, FACH_O - 2.0, FACH_O + 0.01, FACH_X, FACH_Y)
    d = vereinige([d, lippe, polster])
    loecher = [walze(x, y, KT["durchgang"] / 2, FACH_O - 1, FACH_O + 3) for x, y in FACH_DOME]
    loecher.append(kasten(FACH_X + 10, FACH_X + 18, FACH_Y + FACH_T / 2 - 1, FACH_Y + FACH_T / 2 + FACH_WAND + 1,
                          FACH_O - 1, FACH_O + 3))
    return abziehen(d, loecher)


# Front -------------------------------------------------------------------

def display_lage(variante):
    """n der Glasfläche und der Rückseite des Moduls, Unterseite und Oberseite des Klemmrahmens."""
    n_glas = VARIANTEN[variante]["n_glas"]
    n_rueck = n_glas + DI["dicke"]
    if variante == "tasche":
        n_ru = n_rueck + 0.25            # starres Klebeband statt Schaum
    else:
        n_ru = n_rueck + SCHAUM - 0.5   # Schaum 1,5 mm auf 1,0 gedrückt
    return n_glas, n_rueck, n_ru, n_ru + 1.5


def aktive_flaeche(rand=0.0):
    u0 = D_U0 + (D_B - DI["aktiv_breite"]) / 2
    v0 = D_V0 + DI["rand_oben"] + (DI["sicht_hoehe"] - DI["aktiv_hoehe"]) / 2
    return u0 - rand, u0 + DI["aktiv_breite"] + rand, v0 - rand, v0 + DI["aktiv_hoehe"] + rand


def _rechteck_f(u0, u1, v0, v1, n0, n1, r=0.0):
    return platte_f(u1 - u0, v1 - v0, r, (u0 + u1) / 2, (v0 + v1) / 2, n0, n1)


# Lippen der Front: seitlich unter den Fasen, oben unter der Knickleiste, unten hinter der Fase
FRONT_KANTE = BREITE / 2 - FASE - FUGE          # u der sichtbaren Seitenkante


def _schraeg_n(u):
    """Tiefe n der Innenfase des Gehäuses in der Schräge an der Stelle u."""
    s = BREITE / 2 - u
    return (SCHRAEGE_INNEN + FASE_INNEN_SCHRAEGE - (s - WAND)) * COS


def front_seitenlippe(seite):
    """Lippe unter der seitlichen Fase: 0,2 mm Luft zur Wand, oben 45° (druckbar),
    berührt die Unterkante der Fase an einer Linie und hält die Front so bündig."""
    u_aussen = BREITE / 2 - WAND - LIPPE_LUFT
    u_kante = BREITE / 2 - FASE
    n0 = max(_schraeg_n(u) - (u - FRONT_KANTE) for u in (u_kante, u_aussen))
    pts = [(FRONT_KANTE - 0.5, -FRONT_RAND), (u_aussen, -FRONT_RAND), (u_aussen, -(n0 + u_aussen - FRONT_KANTE)),
           (FRONT_KANTE, -n0), (FRONT_KANTE - 0.5, -n0)]
    if seite < 0:
        pts = [(-u, z) for u, z in pts]
    prisma = cq.Workplane("XZ").polyline(pts).close().extrude(100, both=True).val()
    return in_front(prisma)


def front(variante):
    var = VARIANTEN[variante]
    n_glas, n_rueck, n_ru, _ = display_lage(variante)
    oeffnung = frontoeffnung(FASE + FUGE, KNICK + FUGE)
    teile = [kasten_f(-150, 150, -20, 120, 0, FRONT_D).intersect(oeffnung)]
    # Rand und Seitenlippen: im Hohlraum mit 0,2 mm Luft, oben 45° unter der Fase
    seiten = kasten(-200, -(BREITE / 2 - 7), KNICK + FUGE, 103, -50, 200).fuse(
        kasten(BREITE / 2 - 7, 200, KNICK + FUGE, 103, -50, 200))
    rand = kasten_f(-150, 150, -20, 120, 0, FRONT_RAND).intersect(oeffnung).intersect(seiten)
    teile.append(rand)
    for seite in (-1, 1):
        lippe = front_seitenlippe(seite).intersect(innenraum(LIPPE_LUFT)).intersect(seiten)
        teile.append(lippe)
    # Lippe unter der Leiste am Knick (45°, liegt an)
    def zt(y):
        return y - KNICK + H_INNEN - 0.05 * math.sqrt(2)     # 0,05 mm: liegt an
    t = LIPPE * math.sqrt(2)
    lippe = [(KNICK - 3.5, zt(KNICK - 3.5)), (KNICK + FUGE, zt(KNICK + FUGE)), (KNICK + FUGE, H_INNEN + 0.9),
             (KNICK + 2.0, punkt(0, 2.0 / COS, FRONT_D)[2] + 0.3), (KNICK + 2.0, zt(KNICK + 2.0) - t),
             (KNICK - 3.5, zt(KNICK - 3.5) - t)]
    breit = BREITE / 2 - WAND - FASE_INNEN - 0.5
    for u0, u1 in ((-87.0, 14.5), (25.5, breit)):
        teile.append(polygon_yz(lippe, u0, u1))
    # Lippe an der Unterkante: Wand senkrecht zur Front hinter der vorderen Fase
    v_kante = (TIEFE / 2 - FASE - FUGE - KNICK) / COS
    teile.append(_rechteck_f(-80.0, 80.0, v_kante - LIPPE - 0.07, v_kante - 0.07, FRONT_D - 0.01, FRONT_D + 2.6))
    # Dome für die Platine (nicht hinter dem Display)
    nv = PL["n_vorderseite"]
    for u, v in PL["loecher"]:
        if not (D_U0 - 2 < u < D_U1 + 2 and D_V0 - 2 < v < D_V1 + 2):
            teile.append(walze_f(u, v, 3.2, FRONT_D - 0.01, nv))
    # Dome für den Klemmrahmen, mit Zentrierzapfen
    for u, v in RAHMEN_DOME:
        teile.append(walze_f(u, v, 3.0, FRONT_D - 0.01, n_ru))
    # Verstärkung um die Achse des Drehgebers (für die Nut gegen Wasser)
    teile.append(walze_f(KNOPF_U, KNOPF_V, 12.0, FRONT_D - 0.01, NUT_KNOPF_T + 2.0))
    # Display: Kragen hinter der Tasche (Variante tasche)
    if variante == "tasche":
        s = var["schatten"]
        teile.append(_rechteck_f(D_U0 - s - 2, D_U1 + s + 2, D_V0 - s - 2, D_V1 + s + 2, FRONT_D - 0.01, n_rueck - 0.3))
    # Dome für den Boden, senkrecht bis auf den Boden
    for x, y in DOME_FRONT:
        teile.append(walze(x, y, DOM_FRONT_R, Z_BODEN, H).cut(halbraum_f(FRONT_D - 0.5)))
    # nichts von der Front ragt in das Gehäuse: alles liegt in der Öffnung oder im Hohlraum
    form = vereinige(teile).intersect(innenraum().fuse(oeffnung))

    loecher = []
    if variante == "tasche":
        s = var["schatten"]
        loecher.append(_rechteck_f(D_U0 - s, D_U1 + s, D_V0 - s, D_V1 + s, -1, 20))
    else:
        rand_ = var["rand"]
        loecher.append(_rechteck_f(D_U0 - 0.4, D_U1 + 0.4, D_V0 - 0.4, D_V1 + 0.4, rand_, 20))
        u0, u1, v0, v1 = aktive_flaeche(0.6)
        loecher.append(_rechteck_f(u0, u1, v0, v1, -1, rand_ + 0.1))
        f = var["fase"]
        fase = (cq.Workplane().workplane(offset=0.01).rect(u1 - u0 + 2 * f + 0.02, v1 - v0 + 2 * f + 0.02)
                .workplane(offset=-(f + 0.01)).rect(u1 - u0, v1 - v0).loft().val()
                .translate(V((u0 + u1) / 2, (v0 + v1) / 2, 0)))
        loecher.append(in_front(fase))
    # Achse, Ringnut mit Kragen innen, Ablauf nach unten (Pyramide: Flanken unter 45°)
    loecher.append(walze_f(KNOPF_U, KNOPF_V, ACHSLOCH_R, -1, 20))
    ri, ra, t = NUT_KNOPF_RI, NUT_KNOPF_RA, NUT_KNOPF_T
    rm = (ri + ra) / 2
    nut = cq.Workplane("XZ").polyline([(ri - 0.01, 0.01), (ra + 0.01, 0.01), (rm, -t)]).close() \
        .revolve(360, (0, 0, 0), (0, 1, 0)).val().translate(V(KNOPF_U, KNOPF_V, 0))
    loecher.append(in_front(nut))
    lang = KNOPF_R - 1.5 - rm
    ablauf = cq.Solid.makeLoft([
        cq.Wire.makePolygon([V(-t, 0, 0.01), V(t, 0, 0.01), V(0, 0, -t)], close=True),
        cq.Wire.makePolygon([V(-0.05, lang, 0.01), V(0.05, lang, 0.01), V(0, lang, -0.05)], close=True)], True)
    loecher.append(in_front(ablauf.translate(V(KNOPF_U, KNOPF_V + rm, 0))))
    for u, v in PL["loecher"]:
        if not (D_U0 - 2 < u < D_U1 + 2 and D_V0 - 2 < v < D_V1 + 2):
            loecher.append(walze_f(u, v, KT["kernloch"] / 2, nv - 8.0, nv + 1))
    for u, v in RAHMEN_DOME:
        loecher.append(walze_f(u, v, KT["kernloch"] / 2, n_ru - 6.0, n_ru + 1))
    for x, y in DOME_FRONT:
        loecher.append(einsatz_loch(x, y, Z_BODEN))
    return abziehen(form, loecher)


def klemmrahmen(variante):
    """Klemmrahmen hinter dem Display, in zwei Teilen; Ohren mit Senkung über den Domen."""
    _, _, n0, n1 = display_lage(variante)
    stuecke = [
        (D_U0, D_U1, D_V0, D_V0 + 4.0),                                # oben
        (D_U0, D_U0 + 4.5, D_V0, D_V1),                                # links
        (D_U0, K40_U0 - 1.5, D_V1 - 4.5, D_V1),                        # unten links
        (K6_U1 + 1.5, D_U1, D_V1 - 4.5, D_V1),                         # unten rechts
        (D_U1 - 4.5, D_U1, D_V0, PL["v_min"] - 0.5),                   # rechts oben
        (D_U1 - 4.5, D_U1, PL["v_max"] + 0.5, D_V1),                   # rechts unten
        (-47.0, -41.0, D_V0, 55.0),                                    # Leiste zum Loch u = -44
        (-74.0, -68.0, D_V0, 15.0),                                    # Lasche zum Loch u = -71
        (-97.4, D_U0 + 1, 1.6, 10.4), (-97.4, D_U0 + 1, 51.6, 60.4),   # Ohren zu den Domen
        (D_U1 - 1, 24.5, 0.5, 7.5), (D_U1 - 1, 24.5, 64.5, 71.5), (-28.5, -21.5, D_V1 - 1, 77.0),
    ]
    teile = [_rechteck_f(u0, u1, v0, v1, n0, n1) for u0, u1, v0, v1 in stuecke]
    teile += [walze_f(u, v, 4.4 if (u, v) in RAHMEN_ZENTRIER else 3.3, n0, n1) for u, v in RAHMEN_DOME]
    stuetzen = [(u, v) for u, v in PL["loecher"] if D_U0 - 2 < u < D_U1 + 2 and D_V0 - 2 < v < D_V1 + 2]
    teile += [walze_f(u, v, 3.0, n1 - 0.01, PL["n_vorderseite"]) for u, v in stuetzen]
    form = vereinige(teile)
    loecher = [walze_f(u, v, KT["durchgang"] / 2, n0 - 1, n1 + 1) for u, v in RAHMEN_DOME]
    # Senkung über dem Kopf des Doms: zentriert den Rahmen (0,2 mm Luft)
    loecher += [walze_f(u, v, 3.0 + LIPPE_LUFT, n0 - 1, n0 + 0.8) for u, v in RAHMEN_ZENTRIER]
    loecher += [walze_f(u, v, KT["kernloch"] / 2, PL["n_vorderseite"] - 6, PL["n_vorderseite"] + 1)
                for u, v in stuetzen]
    return abziehen(form, loecher)


def drehknopf():
    """Knopf im Frontsystem gebaut: lokal z = -n, Unterseite KNOPF_LUFT über der Front."""
    z0, z1 = KNOPF_LUFT, KNOPF_LUFT + DG["knopf_hoehe"]
    w = (cq.Workplane().circle(KNOPF_R).extrude(0.6, taper=45).translate((0, 0, z1 - 0.6))
         .union(cq.Workplane().workplane(offset=z0).circle(KNOPF_R).extrude(z1 - z0 - 0.6)))
    knopf = w.val()
    rillen = []
    for i in range(30):
        a = 360 / 30 * i
        rillen.append(cq.Solid.makeBox(1.6, 2.0, z1 - z0 + 2, pnt=V(KNOPF_R - 0.9, -1.0, z0 - 1))
                      .rotate(V(0, 0, 0), V(0, 0, 1), a))
    mulde = cq.Solid.makeCylinder(KNOPF_R - 2.0, 2.4 + 0.01, pnt=V(0, 0, z0 - 0.01)).cut(
        cq.Solid.makeCylinder(9.0, 3, pnt=V(0, 0, z0 - 0.5)))
    knopf = abziehen(knopf, rillen + [mulde])
    ring = cq.Solid.makeCylinder(8.15, z0 + 1.0, pnt=V(0, 0, -1.0)).cut(
        cq.Solid.makeCylinder(6.85, 3, pnt=V(0, 0, -1.5)))
    knopf = knopf.fuse(ring).clean()
    # D-Bohrung ohne Spiel: Nennmaß der Achse, drei Quetschrippen 0,15 mm
    ra = DG["achse_durchmesser"] / 2 + 0.15
    tief = DG["achse_ueber_platine"] - PL["n_vorderseite"] + 0.3
    d_lang = 5.0
    bohrung = cq.Solid.makeCylinder(ra, tief + 1.5, pnt=V(0, 0, -1.5)).cut(
        cq.Solid.makeBox(10, 10, d_lang + 1, pnt=V(1.5, -5, tief - d_lang)))
    rippen_ = [cq.Solid.makeCylinder(0.45, tief + 1.5, pnt=V(ra * math.cos(math.radians(a)),
                                                               ra * math.sin(math.radians(a)), -1.5))
               for a in (90, 180, 270)]
    for r_ in rippen_:
        bohrung = bohrung.cut(r_)
    knopf = knopf.cut(bohrung).clean()
    return in_front(knopf.translate(V(KNOPF_U, KNOPF_V, 0)))


# Träger (Spinne) und Platte ------------------------------------------------

def stift(zentrum, spiel=0.0):
    """Passstift der Platte: Zylinder und 45°-Kegel nach unten."""
    x, y = zentrum
    zyl = walze(x, y, STIFT_R + spiel, PLATTE_U - STIFT_LANG + 2.0, PLATTE_U + 0.01)
    kegel = cq.Solid.makeCone(STIFT_R - 2.0 + spiel, STIFT_R + spiel, 2.0,
                              pnt=V(x, y, PLATTE_U - STIFT_LANG))
    return zyl.fuse(kegel)


def traeger():
    """Rippenträger (Spinne) unter der Platte, sitzt auf der Aluplatte am Lastende."""
    e = SPINNE_EINZUG
    b, t = OE_B - 2 * e, OE_T - 2 * e
    x0, x1 = PLATTE_X - b / 2, PLATTE_X + b / 2
    y0, y1 = PLATTE_Y - t / 2, PLATTE_Y + t / 2
    r2 = SPINNE_RIPPE / 2
    haut = oe(-e, PLATTE_U - SPINNE_HAUT, PLATTE_U)
    rand = oe(-e, SPINNE_U, PLATTE_U).cut(oe(-e - SPINNE_RIPPE, SPINNE_U - 1, PLATTE_U))
    teile = [haut, rand]
    for x in (-60.0, -30.0, 0.0, 30.0, 60.0):
        teile.append(kasten(x - r2, x + r2, y0 + 1, y1 - 1, SPINNE_U, PLATTE_U - 1))
    for y in (-90.0, -66.0, -6.0, 16.0):
        teile.append(kasten(x0 + 1, x1 - 1, y - r2, y + r2, SPINNE_U, PLATTE_U - 1))
    # Fuß auf der Aluplatte am Lastende
    a0, a1, b0, b1 = ALU_LAST
    teile.append(kasten(a0, a1, b0, b1, TRAEGER_U, PLATTE_U - 1))
    # Dome für Fangbolzen, Sitze der Passstifte, Magnete
    for x, y in FANG:
        teile.append(walze(x, y, 4.0, FANG_DOM_U, SPINNE_U + 0.5))
    for x, y in (STIFT_1, STIFT_2) + tuple(MAGNETE):
        teile.append(walze(x, y, 7.0, PLATTE_U - 10.0, PLATTE_U - 1))
    form = vereinige(teile)

    frei = [kasten(ZELLE_X0 - LUFT, ZELLE_X1 + LUFT, ZELLE_Y0 - LUFT, ZELLE_Y1 + LUFT, 0, Z_ZELLE_O + LUFT),
            kasten(a0 - 0.01, a1 + 0.01, b0 - 0.01, b1 + 0.01, 0, TRAEGER_U)]
    for y in ZELL_LOECHER_Y:
        frei.append(walze(X_LAST, y, KT["m6_kopf_durchmesser"] / 2 + 0.5, TRAEGER_U - 1,
                          TRAEGER_U + KT["m6_kopf_hoehe"] + 0.5))
    for x, y in M3_TRAEGER:
        frei.append(walze(x, y, KT["durchgang"] / 2, TRAEGER_U - 1, PLATTE_U + 1))
        frei.append(walze(x, y, KT["schraube_kopf_durchmesser"] / 2 + 0.3, TRAEGER_U + 4.5, PLATTE_U + 1))
    for x, y in FANG:
        frei.append(walze(x, y, KT["kernloch"] / 2, FANG_DOM_U - 1, FANG_DOM_U + 6.5))
    # Sitz 1: Kegel und Bohrung; Sitz 2: Langloch in Richtung Sitz 1 (nur eine Lage der Platte passt)
    frei.append(stift(STIFT_1, spiel=0.0).fuse(walze(*STIFT_1, STIFT_R + LIPPE_LUFT, PLATTE_U - STIFT_LANG + 2.0,
                                                     PLATTE_U + 1)))
    dx, dy = STIFT_2[0] - STIFT_1[0], STIFT_2[1] - STIFT_1[1]
    winkel = math.degrees(math.atan2(dy, dx))
    def langloch(breite, z0, hoehe, taper=0.0):
        sk = cq.Sketch().slot(6.0, breite, angle=winkel)
        w = cq.Workplane().workplane(offset=z0).placeSketch(sk).extrude(hoehe, taper=taper)
        return w.val().translate(V(STIFT_2[0], STIFT_2[1], 0))
    k0 = PLATTE_U - STIFT_LANG
    lang = langloch(2 * (STIFT_R - 2.0), k0 - 0.01, 2.0 + 0.01, taper=-45).fuse(
        langloch(2 * (STIFT_R + LIPPE_LUFT), k0 + 2.0, STIFT_LANG - 2.0 + 1.0))
    frei.append(lang)
    for x, y in MAGNETE:
        frei.append(walze(x, y, MAGNET_R + 0.1, PLATTE_U - MAGNET_H, PLATTE_U + 1))
    return abziehen(form, frei)


def platte():
    b, t, r = PT["breite"], PT["tiefe"], PT["eckradius"]
    f_o = 0.6
    mitte = cq.Workplane().workplane(offset=PLATTE_U).placeSketch(
        cq.Sketch().rect(b, t).vertices().fillet(r)).extrude(PLATTE_D - f_o)
    oben = cq.Workplane().workplane(offset=H_PLATTE_OBEN - f_o).placeSketch(
        cq.Sketch().rect(b, t).vertices().fillet(r)).extrude(f_o, taper=45)
    form = mitte.union(oben).val().translate(V(PLATTE_X, PLATTE_Y, 0))
    schuerze = oe(OE_EINZUG, SCHUERZE_U, PLATTE_U + 0.01).cut(oe(SCHUERZE_INNEN, SCHUERZE_U - 1, PLATTE_U + 1))
    schuerze = schuerze.cut(oe(OE_EINZUG + 1, SCHUERZE_U - 0.01, SCHUERZE_U + 0.8).cut(
        oe_schraeg(OE_EINZUG - 0.8, SCHUERZE_U - 0.01, 0.81, nach_innen=False)))
    form = vereinige([form, schuerze, stift(STIFT_1), stift(STIFT_2)])
    loecher = [walze(x, y, SCHEIBE_R + 0.1, PLATTE_U - 0.01, PLATTE_U + SCHEIBE_H) for x, y in MAGNETE]
    return abziehen(form, loecher)
