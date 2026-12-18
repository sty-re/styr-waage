"""Die Druckteile der Styr-Waage, im Gerätesystem an ihrer Einbaulage."""
import math

import cadquery as cq

from geometrie import (V, abziehen, halbraum_f, in_front, kasten, kasten_f, koerper, platte_f,
                       platte_xy, polygon_yz, umdrehen, umriss, vereinige, walze, walze_f)
from masse import *  # noqa: F401,F403 (Maße und Bezugssysteme)

# Lage von Domen und Durchbrüchen, die mehrere Teile betreffen --------------

# Boden an Gehäuse: hinten in den Ecken, seitlich in der Mitte (Einsätze in
# Domen des Gehäuses). Vorn in Domen der Front, die bis zum Boden reichen.
_ecke = ECK - WAND - 4.5
DOME_GEHAEUSE = [(sx * (BREITE / 2 - ECK + _ecke / math.sqrt(2)), -(TIEFE / 2 - ECK + _ecke / math.sqrt(2)))
                 for sx in (-1, 1)] + [(sx * (BREITE / 2 - WAND - 4.5), -5.0) for sx in (-1, 1)]
DOME_FRONT = [(sx * 94.5, 112.0) for sx in (-1, 1)]
DOM_FRONT_R = 4.0
DOM_R = 4.5

# Füße (3M Bumpon) und Abläufe im Boden
FUESSE = [(sx * 78.0, sy * 103.0) for sx in (-1, 1) for sy in (-1, 1)]
ABLAEUFE = [(sx * 40.0, 121.0) for sx in (-1, 1)]

# Stützen des Bodens unter der Front (u, v), mit Schaumstoff auf dem Kopf
STUETZEN = [(-93.5, 20.0), (-93.5, 40.0), (52.0, 66.0), (80.0, 66.0)]
STUETZE_R = 3.0
STUETZE_N = FRONT_D + SCHAUM - 0.5

# Klemmrahmen: Dome in der Front (u, v)
RAHMEN_DOME = [(-93.0, 6.0), (-93.0, 56.0), (21.0, 4.5), (21.0, 68.0), (-25.0, 74.0)]

# Aluplatten der Wiegezelle (x0, x1, y0, y1)
BLOCK = WZ["block_laenge"]
ZELLE_X0, ZELLE_X1 = Z_MITTE_X - WZ["laenge"] / 2, Z_MITTE_X + WZ["laenge"] / 2
ZELLE_Y0, ZELLE_Y1 = Z_MITTE_Y - WZ["breite"] / 2, Z_MITTE_Y + WZ["breite"] / 2
ALU_FEST = (ZELLE_X1 - BLOCK + 1.0, ZELLE_X1 + 10.0, Z_MITTE_Y - 25.0, Z_MITTE_Y + 25.0)
ALU_LAST = (ZELLE_X0 - 2.0, ZELLE_X0 + BLOCK - 1.0, Z_MITTE_Y - 20.0, Z_MITTE_Y + 20.0)
M3_ALU_FEST = [(X_FEST + 5.0, Z_MITTE_Y - 21.0), (X_FEST + 5.0, Z_MITTE_Y + 21.0)]
M3_TRAEGER = [(X_LAST - 7.0, Z_MITTE_Y), (X_LAST + 7.0, Z_MITTE_Y)]
ANSCHLAG_X, ANSCHLAG_Y = X_LAST, Z_MITTE_Y

# Akkufach (Innenmaß), Mitte
FACH_B, FACH_T = AK["laenge"] + 1.5, AK["breite"] + 1.5
FACH_X, FACH_Y = -5.0, 20.0         # mittig vor der Zelle: Akkukabel (100 mm) reicht bis zur Buchse bei u = 66
FACH_WAND = 1.6
FACH_O = Z_BODEN + AK["fach_hoehe"]
FACH_DOME = [(FACH_X, FACH_Y - FACH_T / 2 - FACH_WAND - 2.4), (FACH_X, FACH_Y + FACH_T / 2 + FACH_WAND + 2.4)]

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


# Gehäuse -----------------------------------------------------------------

def aussenkoerper():
    return koerper(0, H, FASE, H, FASE, Z_UNTEN - 5).intersect(umriss(0, Z_UNTEN, 200))


def innenraum(luft=0.0, unten=Z_UNTEN - 20):
    """Hohlraum des Gehäuses, um luft verkleinert."""
    k = 2 - math.sqrt(2)
    return koerper(WAND + luft, H_INNEN - luft, FASE_INNEN - luft * k,
                   H - SCHRAEGE_INNEN - luft / COS, FASE_INNEN_SCHRAEGE - luft * k, unten)


def frontoeffnung(einzug=FASE, y0=KNICK):
    return umriss(einzug, Z_UNTEN - 30, 200).intersect(kasten(-200, 200, y0, 300, -50, 300))


def gehaeuse():
    aussen = aussenkoerper()
    schale = aussen.cut(innenraum()).cut(frontoeffnung())

    teile = [schale]
    # Leiste unter dem Deck am Knick, 45°: hält die Oberkante der Front
    r = 4.0
    teile.append(polygon_yz([(KNICK, H_INNEN + 0.01), (KNICK - r, H_INNEN + 0.01), (KNICK - r, H_INNEN - r)],
                            -(BREITE / 2 - WAND / 2), BREITE / 2 - WAND / 2))
    # Anschlagring: seitlich und gegen Verdrehen 0,5 mm, nach oben 0,8 mm
    innen = PFOSTEN + 2 * ANSCHLAG_SEITE
    ring = platte_xy(36, 36, 4, TRAEGER_O + ANSCHLAG_OBEN, H_INNEN + 0.01, PLATTE_X, PLATTE_Y)
    ring = ring.cut(platte_xy(innen, innen, 2.5, TRAEGER_O, H_INNEN + 1, PLATTE_X, PLATTE_Y))
    teile.append(ring)
    # Dome für den Boden, mit Steg zur Wand
    for x, y in DOME_GEHAEUSE:
        lang = math.hypot(x, y)
        nach_aussen = (x / abs(x), 0) if abs(y) < 50 else (x / lang, y / lang)
        teile.append(walze(x, y, DOM_R, Z_BODEN, H_INNEN + 0.01))
        teile.append(walze(x + 2.5 * nach_aussen[0], y + 2.5 * nach_aussen[1], DOM_R - 1.0, Z_BODEN, H_INNEN + 0.01))
    form = vereinige(teile).intersect(aussen)

    loecher = [walze(PLATTE_X, PLATTE_Y, KRAGEN_RA + SPIEL, H_INNEN - 1, H + 1)]
    loecher += [einsatz_loch(x, y, Z_BODEN) for x, y in DOME_GEHAEUSE]
    # USB-C: runde Senkung, 45° durch die ganze Wand, Buchse um 30° gedreht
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
    """Kragen um den Durchbruch des Trägers, wird ins Deck geklebt."""
    rf, ri, ra = KRAGEN_FLANSCH, KRAGEN_RI, KRAGEN_RA
    profil = [(ri, H_INNEN), (ra, H_INNEN), (ra, H), (rf, H), (ra + 1.0, KRAGEN_O), (ri, KRAGEN_O)]
    return umdrehen(profil, (PLATTE_X, PLATTE_Y))


# Boden -------------------------------------------------------------------

def stuetze(u, v):
    x, y, _ = punkt(u, v, STUETZE_N)
    s = walze(x, y, STUETZE_R, Z_BODEN - 0.01, H)
    return s.cut(halbraum_f(STUETZE_N))


def boden():
    luft = WAND + 0.3
    teile = [umriss(luft, Z_UNTEN, Z_BODEN)]
    # Auflage des festen Endes
    x0, x1, y0, y1 = ALU_FEST
    teile.append(kasten(x0, x1, y0, y1, Z_BODEN - 0.01, Z_BODEN + PAD))
    # Dom für den Anschlag unter dem Lastende
    teile.append(walze(ANSCHLAG_X, ANSCHLAG_Y, 4.5, Z_BODEN - 0.01, Z_BODEN + 3.4))
    # Akkufach mit runden Innenecken und gebrochenen Kanten
    aussen = platte_xy(FACH_B + 2 * FACH_WAND, FACH_T + 2 * FACH_WAND, 3.6, Z_BODEN - 0.01, FACH_O, FACH_X, FACH_Y)
    fach = cq.Workplane().add(aussen).edges(">Z").chamfer(0.5).val()
    fach = fach.cut(cq.Workplane().add(platte_xy(FACH_B, FACH_T, 2.0, Z_BODEN, FACH_O + 1, FACH_X, FACH_Y))
                    .val())
    fach = fach.cut(platte_xy(FACH_B + 1.0, FACH_T + 1.0, 2.5, FACH_O - 0.5, FACH_O + 1, FACH_X, FACH_Y)
                    .cut(platte_xy(FACH_B, FACH_T, 2.0, FACH_O - 1, FACH_O + 2, FACH_X, FACH_Y)))
    teile.append(fach)
    for x, y in FACH_DOME:
        teile.append(walze(x, y, 4.0, Z_BODEN - 0.01, FACH_O))
    # Stützen unter der Front
    teile += [stuetze(u, v) for u, v in STUETZEN]
    # Brücken für Kabelbinder (Kabel der Wiegezelle)
    for (bx, by, laengs_x) in ((ZELLE_X1 + 14.0, ZELLE_Y1 - 6.0, True), (86.0, 40.0, False)):
        teile.append(kasten(bx - 3, bx + 3, by - 4, by + 4, Z_BODEN - 0.01, Z_BODEN + 3.5))
    form = vereinige(teile)

    loecher = []
    for x, y in FUESSE:
        loecher.append(walze(x, y, KT["fuss_durchmesser"] / 2 + 0.25, Z_UNTEN - 1, Z_UNTEN + KT["fuss_senkung"]))
    for y in ZELL_LOECHER_Y:      # Köpfe der M6 am festen Ende, von unten durchgesteckt
        loecher.append(walze(X_FEST, y, KT["m6_kopf_durchmesser"] / 2 + 0.5, Z_UNTEN - 1, Z_BODEN + PAD + 0.01))
    for x, y in M3_ALU_FEST + DOME_GEHAEUSE + DOME_FRONT:
        loecher.append(walze(x, y, KT["durchgang"] / 2, Z_UNTEN - 1, Z_BODEN + PAD + 1))
        loecher.append(walze(x, y, KT["schraube_kopf_durchmesser"] / 2 + 0.3, Z_UNTEN - 1, Z_UNTEN + 1.0))
    loecher.append(walze(ANSCHLAG_X, ANSCHLAG_Y, KT["einsatz_loch"] / 2, Z_UNTEN - 1, Z_BODEN + 3.5))
    for x, y in ABLAEUFE:
        loecher.append(walze(x, y, 1.5, Z_UNTEN - 1, Z_BODEN + 1))
    for x, y in FACH_DOME:
        loecher.append(einsatz_loch(x, y, FACH_O, nach_oben=False))
    # Kabelauslass des Akkufachs nach vorn, Tunnel der Kabelbinderbrücken
    loecher.append(kasten(FACH_X + 10, FACH_X + 18, FACH_Y + FACH_T / 2 - 1, FACH_Y + FACH_T / 2 + FACH_WAND + 1,
                          FACH_O - 5, FACH_O + 1))
    bx, by = ZELLE_X1 + 14.0, ZELLE_Y1 - 6.0
    loecher.append(kasten(bx - 1.5, bx + 1.5, by - 5, by + 5, Z_BODEN - 0.5, Z_BODEN + 1.5))
    loecher.append(kasten(86 - 5, 86 + 5, 40 - 1.5, 40 + 1.5, Z_BODEN - 0.5, Z_BODEN + 1.5))
    return abziehen(form, loecher)


def akkudeckel():
    x0 = FACH_X - FACH_B / 2 - FACH_WAND
    y0, y1 = FACH_DOME[0][1] - 4, FACH_DOME[1][1] + 4
    d = platte_xy(FACH_B + 2 * FACH_WAND, FACH_T + 2 * FACH_WAND, 3.6, FACH_O, FACH_O + 1.6, FACH_X, FACH_Y)
    d = d.fuse(platte_xy(12, y1 - y0, 4, FACH_O, FACH_O + 1.6, FACH_X, (y0 + y1) / 2))
    loecher = [walze(x, y, KT["durchgang"] / 2, FACH_O - 1, FACH_O + 3) for x, y in FACH_DOME]
    loecher.append(kasten(FACH_X + 10, FACH_X + 18, FACH_Y + FACH_T / 2 - 1, FACH_Y + FACH_T / 2 + FACH_WAND + 1,
                          FACH_O - 1, FACH_O + 3))
    return abziehen(d.clean(), loecher)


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


def front(variante):
    var = VARIANTEN[variante]
    n_glas, n_rueck, n_ru, _ = display_lage(variante)
    oeffnung = frontoeffnung(FASE + FUGE, KNICK + FUGE)
    teile = [kasten_f(-150, 150, -20, 120, 0, FRONT_D).intersect(oeffnung)]
    # Rand: unter den seitlichen Fasen ein Flansch mit 1 mm Luft für den Schaum
    rand = kasten_f(-150, 150, -20, 120, 0, FRONT_RAND).intersect(innenraum(luft=1.0).fuse(oeffnung))
    seiten = kasten(-200, -(BREITE / 2 - 7), KNICK + FUGE, 103, -50, 200).fuse(
        kasten(BREITE / 2 - 7, 200, KNICK + FUGE, 103, -50, 200))
    teile.append(rand.intersect(seiten))
    # Lippe unter der Leiste am Knick (45°, 1 mm Luft für den Schaum)
    def zt(y):
        return y - KNICK + H_INNEN - math.sqrt(2)
    # dünne Lippe parallel zur Leiste; ausgespart, wo die Ohren des Klemmrahmens sitzen
    t = 1.6 * math.sqrt(2)
    lippe = [(KNICK - 3.5, zt(KNICK - 3.5)), (KNICK + FUGE, zt(KNICK + FUGE)), (KNICK + FUGE, H_INNEN + 0.4),
             (KNICK + 2.0, punkt(0, 2.0 / COS, FRONT_D)[2] + 0.3), (KNICK + 2.0, zt(KNICK + 2.0) - t),
             (KNICK - 3.5, zt(KNICK - 3.5) - t)]
    breit = BREITE / 2 - WAND - FASE_INNEN - 0.5
    for u0, u1 in ((-87.0, 14.5), (25.5, breit)):
        teile.append(polygon_yz(lippe, u0, u1))
    # Dome für die Platine (nicht hinter dem Display)
    nv = PL["n_vorderseite"]
    for u, v in PL["loecher"]:
        if not (D_U0 - 2 < u < D_U1 + 2 and D_V0 - 2 < v < D_V1 + 2):
            teile.append(walze_f(u, v, 3.2, FRONT_D - 0.01, nv))
    # Dome für den Klemmrahmen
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
    form = vereinige(teile)

    loecher = []
    # Display
    if variante == "tasche":
        s = var["schatten"]
        loecher.append(_rechteck_f(D_U0 - s, D_U1 + s, D_V0 - s, D_V1 + s, -1, 20))
    else:
        rand = var["rand"]
        loecher.append(_rechteck_f(D_U0 - 0.4, D_U1 + 0.4, D_V0 - 0.4, D_V1 + 0.4, rand, 20))
        u0, u1, v0, v1 = aktive_flaeche(0.6)
        loecher.append(_rechteck_f(u0, u1, v0, v1, -1, rand + 0.1))
        f = var["fase"]
        fase = (cq.Workplane().workplane(offset=0.01).rect(u1 - u0 + 2 * f + 0.02, v1 - v0 + 2 * f + 0.02)
                .workplane(offset=-(f + 0.01)).rect(u1 - u0, v1 - v0).loft().val()
                .translate(V((u0 + u1) / 2, (v0 + v1) / 2, 0)))
        loecher.append(in_front(fase))
    # Achse, Ringnut mit Kragen innen, Ablauf nach unten
    loecher.append(walze_f(KNOPF_U, KNOPF_V, ACHSLOCH_R, -1, 20))
    ri, ra, t = NUT_KNOPF_RI, NUT_KNOPF_RA, NUT_KNOPF_T
    rm = (ri + ra) / 2
    nut = cq.Workplane("XZ").polyline([(ri - 0.01, 0.01), (ra + 0.01, 0.01), (rm, -t)]).close() \
        .revolve(360, (0, 0, 0), (0, 1, 0)).val().translate(V(KNOPF_U, KNOPF_V, 0))
    loecher.append(in_front(nut))
    ablauf = (cq.Workplane("XZ").polyline([(-t, 0.01), (t, 0.01), (0, -t)]).close()
              .extrude(-(KNOPF_R - 1.5 - rm)).val())
    ablauf = ablauf.translate(V(KNOPF_U, KNOPF_V + rm, 0))
    keil = kasten(KNOPF_U - 10, KNOPF_U + 10, KNOPF_V + rm, KNOPF_V + KNOPF_R, -20, 0.5)
    schraeg = cq.Workplane("YZ").polyline([(KNOPF_V + rm, -t - 0.01), (KNOPF_V + KNOPF_R - 1.5, 0.0),
                                          (KNOPF_V + KNOPF_R, 0.0), (KNOPF_V + KNOPF_R, -t - 1),
                                          (KNOPF_V + rm, -t - 1)]).close().extrude(20).val() \
        .translate(V(KNOPF_U - 10, 0, 0))
    loecher.append(in_front(ablauf.cut(schraeg).intersect(keil)))
    # Kernlöcher
    for u, v in PL["loecher"]:
        if not (D_U0 - 2 < u < D_U1 + 2 and D_V0 - 2 < v < D_V1 + 2):
            loecher.append(walze_f(u, v, KT["kernloch"] / 2, nv - 8.0, nv + 1))
    for u, v in RAHMEN_DOME:
        loecher.append(walze_f(u, v, KT["kernloch"] / 2, n_ru - 6.0, n_ru + 1))
    for x, y in DOME_FRONT:
        loecher.append(einsatz_loch(x, y, Z_BODEN))
    return abziehen(form, loecher)


def klemmrahmen(variante):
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
        (-96.0, D_U0 + 1, 3.0, 9.0), (-96.0, D_U0 + 1, 53.0, 59.0),    # Ohren zu den Domen
        (D_U1 - 1, 24.0, 1.5, 7.5), (D_U1 - 1, 24.0, 65.0, 71.0), (-28.0, -22.0, D_V1 - 1, 77.0),
    ]
    teile = [_rechteck_f(u0, u1, v0, v1, n0, n1) for u0, u1, v0, v1 in stuecke]
    teile += [walze_f(u, v, 3.0, n0, n1) for u, v in RAHMEN_DOME]
    stuetzen = [(u, v) for u, v in PL["loecher"] if D_U0 - 2 < u < D_U1 + 2 and D_V0 - 2 < v < D_V1 + 2]
    teile += [walze_f(u, v, 3.0, n1 - 0.01, PL["n_vorderseite"]) for u, v in stuetzen]
    form = vereinige(teile)
    loecher = [walze_f(u, v, KT["durchgang"] / 2, n0 - 1, n1 + 1) for u, v in RAHMEN_DOME]
    loecher += [walze_f(u, v, KT["kernloch"] / 2, PL["n_vorderseite"] - 6, PL["n_vorderseite"] + 1)
                for u, v in stuetzen]
    return abziehen(form, loecher)


def drehknopf():
    """Knopf im Frontsystem gebaut: lokal z = -n, Unterseite KNOPF_LUFT über der Front."""
    z0, z1 = KNOPF_LUFT, KNOPF_LUFT + DG["knopf_hoehe"]
    w = (cq.Workplane().circle(KNOPF_R).extrude(0.6, taper=45).translate((0, 0, z1 - 0.6))
         .union(cq.Workplane().workplane(offset=z0).circle(KNOPF_R).extrude(z1 - z0 - 0.6)))
    knopf = w.val()
    # Griffrillen
    rillen = []
    for i in range(30):
        a = 360 / 30 * i
        rillen.append(cq.Solid.makeBox(1.6, 2.0, z1 - z0 + 2, pnt=V(KNOPF_R - 0.9, -1.0, z0 - 1))
                      .rotate(V(0, 0, 0), V(0, 0, 1), a))
    # Unterseite: Mulde, Nabe, Ring in die Nut der Front
    mulde = cq.Solid.makeCylinder(KNOPF_R - 2.0, 2.4 + 0.01, pnt=V(0, 0, z0 - 0.01)).cut(
        cq.Solid.makeCylinder(9.0, 3, pnt=V(0, 0, z0 - 0.5)))
    knopf = abziehen(knopf, rillen + [mulde])
    ring = cq.Solid.makeCylinder(8.1, z0 + 1.0, pnt=V(0, 0, -1.0)).cut(cq.Solid.makeCylinder(6.9, 3, pnt=V(0, 0, -1.5)))
    knopf = knopf.fuse(ring).clean()
    # D-Bohrung: Achse 6 mm, Abflachung 1,5 mm von der Mitte, 0,1 mm Spiel
    ra = DG["achse_durchmesser"] / 2 + 0.1
    tief = DG["achse_ueber_platine"] - PL["n_vorderseite"] + 0.3
    # Abflachung nur auf den oberen 5 mm der Achse, darunter rund
    d_lang = 5.0
    bohrung = cq.Solid.makeCylinder(ra, tief + 1.5, pnt=V(0, 0, -1.5)).cut(
        cq.Solid.makeBox(10, 10, d_lang + 1, pnt=V(1.6, -5, tief - d_lang)))
    knopf = knopf.cut(bohrung).clean()
    return in_front(knopf.translate(V(KNOPF_U, KNOPF_V, 0)))


# Träger und Platte ---------------------------------------------------------

def _pfosten(spiel=0.0, kegel_spiel=0.0):
    r = PFOSTEN_R
    kegel = cq.Solid.makeCone(r + kegel_spiel, r - (KEGEL_OBEN - KEGEL_UNTEN) + kegel_spiel,
                              KEGEL_OBEN - KEGEL_UNTEN, pnt=V(PLATTE_X, PLATTE_Y, KEGEL_UNTEN))
    rund = walze(PLATTE_X, PLATTE_Y, r + spiel, PFOSTEN_OBEN, KEGEL_UNTEN + 0.01)
    form = rund.fuse(kegel)
    # zwei Flächen gegen Verdrehen der Platte
    flach = 8.0 + spiel
    return form.intersect(kasten(PLATTE_X - flach, PLATTE_X + flach, -300, 300, -10, 100))


def traeger():
    x0 = ALU_LAST[0]
    teile = [kasten(x0, PLATTE_X + 14, Z_MITTE_Y - 25, Z_MITTE_Y + 25, TRAEGER_U, TRAEGER_O),
             platte_xy(PFOSTEN, PFOSTEN, 2.0, TRAEGER_O - 0.01, PFOSTEN_OBEN + 0.01, PLATTE_X, PLATTE_Y),
             _pfosten()]
    form = vereinige(teile)
    loecher = []
    for y in ZELL_LOECHER_Y:
        loecher.append(walze(X_LAST, y, KT["m6_kopf_durchmesser"] / 2 + 0.5, TRAEGER_U - 1,
                             TRAEGER_U + KT["m6_kopf_hoehe"] + 0.5))
    for x, y in M3_TRAEGER:
        loecher.append(walze(x, y, KT["durchgang"] / 2, TRAEGER_U - 1, TRAEGER_O + 1))
        loecher.append(walze(x, y, KT["schraube_kopf_durchmesser"] / 2 + 0.3, TRAEGER_U + 4.5, TRAEGER_O + 1))
    return abziehen(form, loecher)


def platte():
    b, t, r = PT["breite"], PT["tiefe"], PT["eckradius"]
    f_u, f_o = 3.0, 0.6
    unten = cq.Workplane().workplane(offset=PLATTE_U).placeSketch(
        cq.Sketch().rect(b - 2 * f_u, t - 2 * f_u).vertices().fillet(r - f_u)).extrude(f_u, taper=-45)
    mitte = cq.Workplane().workplane(offset=PLATTE_U + f_u).placeSketch(
        cq.Sketch().rect(b, t).vertices().fillet(r)).extrude(PLATTE_D - f_u - f_o)
    oben = cq.Workplane().workplane(offset=H_PLATTE_OBEN - f_o).placeSketch(
        cq.Sketch().rect(b, t).vertices().fillet(r)).extrude(f_o, taper=45)
    form = unten.union(mitte).union(oben).val().translate(V(PLATTE_X, PLATTE_Y, 0))
    nut = walze(PLATTE_X, PLATTE_Y, NUT_RA, PLATTE_U - 1, NUT_O).cut(
        walze(PLATTE_X, PLATTE_Y, NUT_RI, PLATTE_U - 2, NUT_O + 1))
    # Sitz: Kegel genau, Zylinder und Flächen mit Spiel, oben 0,5 mm frei
    hoch = KEGEL_OBEN - KEGEL_UNTEN + 0.5
    sitz = walze(PLATTE_X, PLATTE_Y, PFOSTEN_R + 0.3, PLATTE_U - 1, KEGEL_UNTEN + 0.01).fuse(
        cq.Solid.makeCone(PFOSTEN_R, PFOSTEN_R - hoch, hoch, pnt=V(PLATTE_X, PLATTE_Y, KEGEL_UNTEN)))
    sitz = sitz.intersect(kasten(PLATTE_X - 8.2, PLATTE_X + 8.2, -300, 300, -10, 100))
    return abziehen(form, [nut, sitz])
