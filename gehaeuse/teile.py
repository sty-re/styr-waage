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
                 + [(x, -(TIEFE / 2 - WAND - DOM_R)) for x in (-40.0, 0.0)]
                 + [(sx * (BREITE / 2 - WAND - DOM_R), y) for sx in (-1, 1) for y in (-62.0, -5.0, 48.0)])
# Haube (Front) auf dem Boden: Einsätze in Domen an den Schürzen der Haube.
# Vorn ist die Haube nur 11 mm hoch: dort kurze Einsätze (RX-M3Sx4.0).
DOME_FRONT = [(sx * (BREITE / 2 - ECK + _ecke / math.sqrt(2)), TIEFE / 2 - ECK + _ecke / math.sqrt(2))
              for sx in (-1, 1)]
DOME_FRONT_KURZ = [(-10.0, TIEFE / 2 - WAND - DOM_R), (40.0, TIEFE / 2 - WAND - DOM_R)]
EINSATZ_KURZ_L = 4.0

# Füße (3M Bumpon) und Abläufe im Boden
FUESSE = [(sx * 84.0, y) for sx in (-1, 1) for y in (-106.0, 55.0)]
ABLAEUFE = []

# Haube: Front mit Schürzen über die Seitenwände und bis auf den Boden. Am
# Knick stößt sie bündig mit 0,2 mm Fuge an das Deck; dahinter liegen Leiste,
# Lippe und Dichtband.
HAUBE_FASE = FASE                    # 45° zur Schräge, 4 mm breit wie das Deck
Y_DECK = KNICK - SCHATTEN / 2         # Vorderkante des Decks
Y_HAUBE = KNICK + SCHATTEN / 2        # Oberkante der Haube: Fuge 0,2 mm genau im Knick
V_HAUBE = (Y_HAUBE - KNICK) / COS
KNICK_DICHT = 1.0                     # Spalt Leiste/Lippe am Knick, Dichtband 1,5 mm darin
ZUNGE_L = 4.0                        # Zunge der Seitenwand, greift in die Schürze
FRONT_UNTEN_FASE = 2.0               # vordere Kante, 45° zur Schräge
V_FRONT_UNTEN = (TIEFE / 2 - KNICK) / COS - FRONT_UNTEN_FASE

# Klemmrahmen: nicht geschraubt. Er sitzt mit zwei Stiften in den Platinenlöchern
# neben dem Display, die Platine klemmt ihn gegen das Display.
RAHMEN_ZENTRIER = []                  # nur noch für den Gegentest der alten Bohrungen
RAHMEN_DICKE = 2.0
RESTWAND_SICHT = 1.6                  # Bohrung bis höchstens so nah an eine Sichtfläche

# Wiegezelle und Aluplatten (x0, x1, y0, y1)
BLOCK = WZ["block_laenge"]
ZELLE_X0, ZELLE_X1 = Z_MITTE_X - WZ["laenge"] / 2, Z_MITTE_X + WZ["laenge"] / 2
ZELLE_Y0, ZELLE_Y1 = Z_MITTE_Y - WZ["breite"] / 2, Z_MITTE_Y + WZ["breite"] / 2
# Aluplatte am Lastende, so schmal wie die Zelle plus 0,5 mm: Neben ihr stehen die Schenkel des Bügels.
ALU_LAST = (ZELLE_X0 - 2.0, ZELLE_X0 + BLOCK - 1.0, Z_MITTE_Y - 15.5, Z_MITTE_Y + 15.5)
KANAL_X0, KANAL_X1 = RP["kabel_x"] - 12.5 - 0.5, RP["kabel_x"] + 12.5 + 0.5   # Band 25 mm und Luft
M3_TRAEGER = [(X_LAST - 7.0, Z_MITTE_Y), (X_LAST + 7.0, Z_MITTE_Y)]

# Überlastbügel ([buegel] in masse.toml): U-Profil aus Stahl, Steg auf Auflagen des Bodens. Am festen
# Ende sitzt die Zelle mit Zwischenlage auf dem Steg (zwei M6-Senkschrauben von unten). Unter dem
# Lastblock trägt der Steg zwei Madenschrauben (Anschlag nach unten) und zwei Löcher für die
# Linsenkopfschrauben, deren Köpfe von unten anschlagen (Anschlag nach oben). Vier M3 von unten durch
# den Boden in den Steg, je zwei vor und hinter der Zelle; dazwischen läuft das Flachkabel unter dem Steg.
BUEGEL_B, BUEGEL_H = BG["breite"], BG["schenkel"]
BUEGEL_Y0, BUEGEL_Y1 = Z_MITTE_Y - BUEGEL_B / 2, Z_MITTE_Y + BUEGEL_B / 2
BUEGEL_X0, BUEGEL_X1 = BG["x_min"], BG["x_max"]
BUEGEL_STUFE, BUEGEL_SCHENKEL_X1 = BG["stufe_x"], BG["schenkel_x_max"]
BUEGEL_LAST_H = BG["schenkel_last"]
M3_BUEGEL = [(x, Z_MITTE_Y + dy) for x in (BUEGEL_X0 + 3.0, BUEGEL_X1 - 3.5) for dy in (-12.0, 12.0)]
ANSCHLAEGE = [(BG["anschlag_x"], Z_MITTE_Y + dy) for dy in BG["anschlag_y"]]
FANG_STIFTE = [(X_LAST, y) for y in ZELL_LOECHER_Y]
ZWISCHEN = (ZELLE_X1 - BLOCK, ZELLE_X1, Z_MITTE_Y - 13.5, Z_MITTE_Y + 13.5)   # schmaler als der flache Steg
Z_ANSCHLAG_SPITZE = Z_ZELLE_U - UEBERLAST_WEG
Z_FANGKOPF_O = Z_BUEGEL_U - FANG_OBEN_BUEGEL        # Oberseite der Schraubenköpfe unter dem Steg
Z_FANGKOPF_U = Z_FANGKOPF_O - BG["fang_kopf_hoehe"]
# Öffnungen im Boden unter dem Lastende: ein Langloch um die Schraubenköpfe (1,5 mm Luft, Inbus 4 mm),
# zwei Löcher für den Inbus 3 mm der Madenschrauben.
OEFFNUNG = (X_LAST - BG["fang_kopf"] / 2 - LUFT, X_LAST + BG["fang_kopf"] / 2 + LUFT,
            ZELL_LOECHER_Y[0] - BG["fang_kopf"] / 2 - LUFT, ZELL_LOECHER_Y[1] + BG["fang_kopf"] / 2 + LUFT)
OEFFNUNG_R = BG["fang_kopf"] / 2 + LUFT
INBUS_LOCH = 3.5          # die Madenschraube ragt bis in den Boden

# Kabel der Wiegezelle: am festen Ende abgefangen, rechts vom Band nach vorn, vor der
# Spinne über das Band nach links und bei x = 45 durch die vordere Rippe.
ZELLKABEL_X = 83.0
ZELLKABEL_X_VORN = 45.0
BRUECKEN = [(ZELLKABEL_X, -3.0), (ZELLKABEL_X, 25.0), (ZELLKABEL_X_VORN, 44.0)]

# Fangbolzen: Anschläge nach unten, oben und zur Seite nahe den Plattenecken
# Die beiden rechten sitzen links vom Kanal des Flachkabels (x 51 bis 77).
FANG = [(-45.0, -90.0), (40.0, -89.0), (-60.0, 16.0), (40.0, 16.0)]
# Ein Zapfen am Dom der Spinne reicht durch das Loch der Brücke, darunter
# klemmt die M3x8 eine große Scheibe gegen das Zapfenende. Alle drei Wege
# legt der Druck fest: unten Dom auf Brücke, oben Scheibe an Brücke, seitlich
# Zapfen im Loch. Das Gewinde greift 7,2 mm in Zapfen und Dom.
FANG_BRUECKE_U = Z_BODEN + 4.5            # Unterseite der Brücke im Fangbock
FANG_BRUECKE_D = 1.6
FANG_DOM_U = FANG_BRUECKE_U + FANG_BRUECKE_D + FANG_UNTEN   # Unterkante Dom der Spinne
FANG_ZAPFEN_R = 2.6                       # Wand 1,35 mm um das Kernloch
FANG_SCHEIBE_R, FANG_SCHEIBE_H = 4.5, 0.8  # ISO 7093-1 M3 (9 x 0,8), deckt das Loch auch verschoben 0,9 mm
FANG_ZAPFEN_U = FANG_BRUECKE_U - FANG_OBEN  # Zapfenende = Oberseite der Scheibe
FANG_KAMMER_R = FANG_SCHEIBE_R + FANG_SEITE + 0.3

# Platte: Passstifte (Kegel in Kegel, Kegel im Langloch) und Magnete
STIFT_1, STIFT_2 = (-55.0, -70.0), (60.0, -5.0)
STIFT_R, STIFT_LANG = 4.0, 4.0
MAGNETE = [(-30.0, -90.0), (30.0, 20.0)]
MAGNET_R, MAGNET_H = 5.0, 3.0
SCHEIBE_R, SCHEIBE_H = 6.0, 1.0

# Akkufach (Innenmaß), Mitte. Links neben der Rückplatine: Der Temperaturfühler
# des Laders (TH1) sitzt an ihrem linken Rand und misst die Luft neben der Zelle.
FACH_B, FACH_T = AK["breite"] + 1.5, AK["laenge"] + 1.5     # Akku längs y
FACH_X, FACH_Y = -14.0, -86.0
FACH_WAND = 1.6
FACH_DECKELLIPPE = 2.5
FACH_O = Z_BODEN + AK["fach_hoehe"] + FACH_DECKELLIPPE
FACH_DOME = [(FACH_X + FACH_B / 2 + FACH_WAND + 2.8, FACH_Y), (FACH_X, FACH_Y - FACH_T / 2 - FACH_WAND - 2.8)]
FACH_KABEL = (FACH_X + FACH_B / 2 - 1.0, FACH_X + FACH_B / 2 + FACH_WAND + 1.0, FACH_Y - 20.0, FACH_Y - 12.0)

# Rückplatine an der Rückwand (Lage in masse.toml, [rueckplatine])
RP_O = RP["unterseite_z"] + RP["dicke"]          # Oberseite der Rückplatine
RP_BUCHSE_Z = RP_O + RP["buchse_hoehe"] / 2      # Achse der USB-Buchse
RP_FREI_O = RP_O + RP["freiraum_oben"]           # bis hier frei über der Platine
RP_DOM_R = 3.5

# Reset-Taster SW1 (Alps SKRTLAE010) hinter einem Nadelloch in der Rückwand, Lage aus
# [rueckplatine] reset_*. Hinter dem Loch hängt in einer Tasche der Wand eine Zunge, mit dem
# Gehäuse gedruckt. Die Nadel drückt die Zunge, die Zunge den Stößel; die Nadel muss den
# Stößel also nicht selbst treffen. Nach Ruheluft und Hub liegen zwei Stege der Zunge links
# und rechts des Stößels am Gehäuse des Tasters an: Mehr Kraft geht dorthin, nicht in den Stößel.
RESET_LOCH = 2.0
SKRT_STOESSEL = 0.83          # Stößel steht so weit vor dem Tastergehäuse (Ersatzmodell der Platine, Datenblatt)
SKRT_B, SKRT_H = 4.5, 3.3     # Gehäuse des Tasters, Breite und Höhe über der Platine
RESET_GEHAEUSE_Y = RP["reset_spitze_y"] + SKRT_STOESSEL
RESET_RUHE = 0.1              # Luft zwischen Zunge und Stößel in Ruhe
RESET_ANSCHLAG = RESET_RUHE + RP["reset_hub"]          # Weg der Zunge, bis die Stege anliegen
RESET_ZUNGE_VORN = RP["reset_spitze_y"] - RESET_RUHE   # Fläche der Zunge vor dem Stößel
RESET_ZUNGE_D = 1.0                                     # Dicke: rund 2 N für den Anschlagweg
RESET_ZUNGE_B = 4.8                                     # Breite in x
RESET_ZUNGE_Z = (RP["reset_z"] - 1.4, RP["reset_z"] + 5.5)   # frei hängend unten, oben an der Wand
RESET_TASCHE_GRUND = -(TIEFE / 2) + 1.27                # Haut vor der Tasche: 1,27 mm
RESET_STEG_Z1 = RP["unterseite_z"] + RP["dicke"] + SKRT_H - 0.4   # Stege bis knapp unter die Oberkante des Tasters

# Lautsprecher: Membran nach unten in einer Tasche des Bodens vorn rechts, darunter
# Schlitze. Die Litze von J6 (u = 52) führt nach rechts, weg vom Kabel der Wiegezelle.
LS_X, LS_Y = 71.8, 114.2       # Mitte, lange Seite längs x
LS_TASCHE = 1.0                # so tief sitzt die Membranseite im Boden
LS_SPIEL = 0.2
LS_SCHLITZE = [LS_X + 4.0 * k for k in (-2, -1, 0, 1, 2)]
LS_SCHLITZ = (1.6, 12.0)
LS_PFOSTEN = 1.0               # Pfosten mit Klemmrippen links und rechts
LS_HAKEN_Y = (105.0, 112.0)    # hintere Pfosten mit Haken für die Litze
AKKU_SCHAUM = 2.0              # Schaumstoff unter dem Deckel, auf 1,2 mm gedrückt

# Rippen des Bodens
RIPPE = 2.4
RIPPE_UNTER_SPINNE = SPINNE_U - LUFT
RIPPE_SEITE_X = 90.0
RIPPE_SEITE_O = 34.0
RIPPE_LAENGS_Y = (Z_MITTE_Y - BUEGEL_B / 2 - 2.7, Z_MITTE_Y + BUEGEL_B / 2 + 2.7)   # 1,5 mm neben dem Bügel

# Knopf
KNOPF_U, KNOPF_V = DG["u"], DG["v"]
KNOPF_R = DG["knopf_durchmesser"] / 2
# Taster im Drehgeber: 0,5 mm Hub, 3 N (Alps EC12D1524403, Katalog S. 288). Der Knopf
# schlägt 0,2 mm danach mit seiner Decke auf den Achsbund: Mehr Kraft geht in die Front,
# nicht über Achse und Platine. Sein Rand bleibt dabei 0,3 mm vor der Front.
TASTER_HUB = 0.5
KNOPF_ANSCHLAG = TASTER_HUB + 0.2   # Decke des Knopfs bis zur Stirn des Achsbunds
KNOPF_LUFT = KNOPF_ANSCHLAG + 0.3   # Rand und Schirm des Knopfs bis zur Front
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


# Gehäuse und Haube ---------------------------------------------------------

from geometrie import _mit_fase  # noqa: E402


def _schraeg_weg(a, seite):
    """Prisma im Frontsystem: entfernt alles mit n < |u| - a (Fase 45° zur Schräge)."""
    pts = [(a - 1.0, 1.0), (a + 300.0, 1.0), (a + 300.0, -300.0)]
    if seite < 0:
        pts = [(-u, z) for u, z in pts]
    return in_front(cq.Workplane("XZ").polyline(pts).close().extrude(400, both=True).val())


def _front_weg(v0):
    """Prisma längs u: entfernt alles mit n < v - v0 (vordere Fase, 45° zur Schräge)."""
    pts = [(v0 - 1.0, 1.0), (v0 + 300.0, 1.0), (v0 + 300.0, -300.0)]
    return in_front(cq.Workplane("YZ").polyline(pts).close().extrude(400, both=True).val())


def haube_aussen():
    """Außenform der Haube: Schräge, Fasen 45° zur Schräge, Schürzen bis auf den Boden."""
    b = BREITE / 2
    form = kasten_f(-b, b, V_HAUBE, 200, 0, 200).intersect(umriss(0, Z_BODEN, 200))
    form = form.intersect(kasten(-300, 300, Y_HAUBE, 400, -50, 300))
    for sx in (-1, 1):
        form = form.cut(_schraeg_weg(b - HAUBE_FASE, sx))
    return form.cut(_front_weg(V_FRONT_UNTEN))


def haube_innen(luft=0.0):
    """Hohlraum der Haube (Wand 2,4 mm, Deckel FRONT_D), um luft verkleinert; nach hinten offen."""
    b = BREITE / 2
    w = WAND + luft
    form = kasten_f(-(b - w), b - w, V_HAUBE - 40, 200, FRONT_D + luft, 200).intersect(
        umriss(w, Z_BODEN - 30, 200))
    for sx in (-1, 1):
        form = form.cut(_schraeg_weg(b - HAUBE_FASE - w * math.sqrt(2), sx))
    return form.cut(_front_weg(V_FRONT_UNTEN - w * math.sqrt(2)))


def gehaeuse_innen(luft=0.0):
    return _mit_fase(WAND + luft, H_INNEN - luft, FASE_INNEN - luft * (2 - math.sqrt(2)), Z_BODEN - 30)


def innenraum(luft=0.0):
    """Hohlraum von Gehäuse und Haube zusammen, um luft verkleinert."""
    return gehaeuse_innen(luft).intersect(kasten(-300, 300, -300, Y_HAUBE + 0.01, -100, 300)).fuse(
        haube_innen(luft).intersect(kasten(-300, 300, Y_HAUBE - 0.01, 300, -100, 300)))


def zungen():
    """Zungen am vorderen Ende der Seitenwände, greifen 4 mm in die Schürzen der Haube."""
    b = BREITE / 2 - WAND - LIPPE_LUFT
    teile = []
    for sx in (-1, 1):
        x0, x1 = sorted((sx * b, sx * (b - LIPPE)))
        w0, w1 = sorted((sx * (b - LIPPE), sx * (BREITE / 2 - WAND + 0.3)))      # Steg zur Wand
        teile.append(kasten(w0, w1, Y_DECK - 1.5, Y_DECK - 0.01, Z_BODEN + LIPPE_H + LIPPE_LUFT, H_INNEN - 3.5))
        teile.append(kasten(x0, x1, Y_DECK - 1.0, Y_HAUBE + ZUNGE_L, Z_BODEN + LIPPE_H + LIPPE_LUFT,
                            H_INNEN - 3.5))
    return vereinige(teile).intersect(haube_innen(LIPPE_LUFT).fuse(kasten(-300, 300, -300, Y_HAUBE, -100, 300)))


def gehaeuse(reset_versatz=0.0):
    aussen = _mit_fase(0, H, FASE, Z_BODEN - 5, FASE_HOCH).intersect(
        kasten(-300, 300, -300, Y_DECK, Z_BODEN, 300))
    schale = aussen.cut(gehaeuse_innen())
    r = 4.0                                   # Leiste unter dem Deck am Knick, 45°
    leiste = polygon_yz([(Y_DECK, H_INNEN - 0.01), (Y_DECK, H_INNEN + 0.5), (Y_DECK - r, H_INNEN + 0.5),
                         (Y_DECK - r, H_INNEN - r)], -(BREITE / 2 - WAND / 2), BREITE / 2 - WAND / 2)
    teile = [schale, zungen(), leiste]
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
    teile += usb_rueckwand()
    form = vereinige(teile).intersect(aussen.fuse(zungen()))
    loecher = [oe(0.0, H_INNEN - 1, H + 1)]
    loecher += [einsatz_loch(x, y, Z_BODEN) for x, y in DOME_GEHAEUSE]
    loecher += usb_rueckwand_loecher()
    loecher += reset_loecher(reset_versatz)
    loecher += kantenbruch_gehaeuse()
    return vereinige([abziehen(form, loecher), reset_zunge(reset_versatz)])


def _bruch_xz(x, y, z0, z1, aussen_x, vorn):
    """Senkrechte Kante bei (x, y) brechen: Prisma längs z, 45°, KANTENBRUCH."""
    k = KANTENBRUCH
    sx, sy = (1 if aussen_x > 0 else -1), (1 if vorn else -1)
    pts = [(x + sx * 0.01, y - sy * k), (x + sx * 0.01, y + sy * 0.01), (x - sx * k, y + sy * 0.01)]
    return cq.Workplane().workplane(offset=z0).polyline(pts).close().extrude(z1 - z0).val()


def kantenbruch_unten(einzug=0.0):
    """Ring an der Fuge zum Boden: äußere Kante um KANTENBRUCH unter 45° brechen (z = Z_BODEN)."""
    k = KANTENBRUCH
    s = cq.Sketch().rect(BREITE - 2 * k, TIEFE - 2 * k).vertices().fillet(ECK - k)
    kegel = cq.Workplane().workplane(offset=Z_BODEN).placeSketch(s).extrude(k + 0.01, taper=-45).val()
    return umriss(-1, Z_BODEN - 0.01, Z_BODEN + k).cut(kegel)


def kantenbruch_gehaeuse():
    k = KANTENBRUCH
    teile = [polygon_yz([(Y_DECK - k, H + 0.01), (Y_DECK + 0.01, H + 0.01), (Y_DECK + 0.01, H - k)], -300, 300),
             kantenbruch_unten()]
    for sx in (-1, 1):
        teile.append(_bruch_xz(sx * BREITE / 2, Y_DECK, Z_BODEN - 1, H + 1, sx, True))
    return teile


def _langloch_y(laenge, hoehe, x, z, y0, y1):
    """Waagerechtes Langloch mit vollen Endradien in einer Wand senkrecht zu y."""
    sk = cq.Sketch().slot(laenge - hoehe, hoehe)
    w = cq.Workplane("XZ", origin=(0, y1, 0)).center(x, z).placeSketch(sk).extrude(y1 - y0)
    return w.val()


def usb_rueckwand():
    """Rippen innen neben der Buchse; außen bündig, ohne Tropfkante."""
    x, z = RP["buchse_x"], RP_BUCHSE_Z
    y_innen = -(TIEFE / 2 - WAND)
    teile = []
    for dx in (-7.5, 7.5):
        teile.append(kasten(x + dx - 0.8, x + dx + 0.8, y_innen - 0.01, y_innen + 4.0, RP_FREI_O + 0.1,
                            H_INNEN + 0.01))
    return teile


def _tropfen_y(r, x, z, y0, y1):
    """Waagerechtes Loch längs y mit Spitze nach unten (im Gerät), damit es kopfüber ohne Stützen druckt."""
    import math as _m
    pts = [(r * _m.cos(_m.radians(a)), r * _m.sin(_m.radians(a))) for a in range(-45, 226, 15)]
    pts.append((0.0, -r * _m.sqrt(2)))
    w = cq.Workplane("XZ", origin=(0, y1, 0)).center(x, z).polyline(pts).close().extrude(y1 - y0)
    return w.val()


def reset_loecher(versatz=0.0):
    """Nadelloch in der Haut (Tropfen, Spitze nach unten) und Tasche für die Zunge."""
    x, z = RP["reset_x"] + versatz, RP["reset_z"]
    y_aussen, y_innen = -TIEFE / 2, -(TIEFE / 2 - WAND)
    b = RESET_ZUNGE_B / 2 + 0.5
    z0, z1 = RESET_ZUNGE_Z
    return [_tropfen_y(RESET_LOCH / 2, x, z, y_aussen - 1, RESET_TASCHE_GRUND + 0.01),
            kasten(x - b, x + b, RESET_TASCHE_GRUND, y_innen + 0.01, z0 - 0.5, z1 - 0.3)]


def reset_zunge(versatz=0.0):
    """Zunge in der Tasche: oben an der Wand, unten frei; Stege links und rechts des Stößels."""
    x = RP["reset_x"] + versatz
    b = RESET_ZUNGE_B / 2
    z0, z1 = RESET_ZUNGE_Z
    y_hinten = RESET_ZUNGE_VORN - RESET_ZUNGE_D
    zunge = kasten(x - b, x + b, y_hinten, RESET_ZUNGE_VORN, z0, z1)
    steg_y = RESET_GEHAEUSE_Y - RESET_ANSCHLAG
    lichte = RP["reset_stoessel_d"] / 2 + 0.1
    stege = []
    for xa, xb in ((x - b, x - lichte), (x + lichte, x + b)):
        # oben 45° abgeschrägt, kopfüber ohne Stützen druckbar
        tiefe = steg_y - RESET_ZUNGE_VORN
        pts = [(RESET_ZUNGE_VORN - 0.01, z0), (steg_y, z0), (steg_y, RESET_STEG_Z1),
               (RESET_ZUNGE_VORN - 0.01, RESET_STEG_Z1 + tiefe + 0.1)]
        stege.append(polygon_yz(pts, xa, xb))
    # Wurzel: Block von der Wand zur Zunge über der Tasche, oben 45° abgeschrägt
    y_w = -(TIEFE / 2 - WAND) - 0.5
    z_w = z1 - 0.3
    wurzel = polygon_yz([(y_w, z_w), (RESET_ZUNGE_VORN, z_w), (RESET_ZUNGE_VORN, z_w + 1.8),
                         (y_w, z_w + 1.8 + RESET_ZUNGE_VORN - y_w)], x - b, x + b)
    return vereinige([zunge, wurzel] + stege)


def lautsprecher_halter():
    """Pfosten mit Klemmrippen links und rechts der Lautsprechertasche, hinten mit Haken für die Litze."""
    import band as B
    l2, b2 = LS["laenge"] / 2, LS["breite"] / 2
    x0, x1 = LS_X - l2 - LS_SPIEL, LS_X + l2 + LS_SPIEL
    oben_ls = Z_BODEN - LS_TASCHE + LS["hoehe"]
    teile = []
    for seite, x_innen in ((-1, x0), (+1, x1)):
        xa, xb = sorted((x_innen, x_innen + seite * LS_PFOSTEN))
        # vorne nur Klemmpfosten, hinten Klemmpfosten mit Haken für die Litze
        teile.append(kasten(xa, xb, LS_Y + 4.0, LS_Y + 8.0, Z_BODEN - 0.01, Z_BODEN + 3.5))
        y0, y1 = LS_HAKEN_Y
        teile.append(kasten(xa, xb, y0, y1, Z_BODEN - 0.01, oben_ls + 4.2))
        # Haken: Nase 2,5 mm über den Lautsprecher, Unterseite 45°, 1,1 mm über seiner Oberseite
        xs = x_innen - seite * 2.5
        pts = [(x_innen, oben_ls + 1.1), (xs, oben_ls + 3.6), (xs, oben_ls + 4.2), (x_innen + seite * LS_PFOSTEN,
               oben_ls + 4.2), (x_innen + seite * LS_PFOSTEN, oben_ls + 1.1)]
        teile.append(cq.Workplane("XZ", origin=(0, y1, 0)).polyline(pts).close().extrude(y1 - y0).val())
        # Klemmrippen: drei Halbzylinder je Seite, 0,15 mm Übermaß
        for ym in (LS_Y + 6.0, (y0 + y1) / 2 - 1.5, (y0 + y1) / 2 + 1.5):
            teile.append(walze(x_innen + seite * 0.15, ym, 0.5, Z_BODEN - 0.01, Z_BODEN + 3.5).intersect(
                kasten(min(x_innen, x_innen - seite), max(x_innen, x_innen - seite), ym - 1, ym + 1, 0, 20)))
    return teile


def lautsprecher_loecher():
    """Tasche für die Membranseite (Auflage ringsum) und Schlitze in der Unterseite."""
    l2, b2 = LS["laenge"] / 2 + LS_SPIEL, LS["breite"] / 2 + LS_SPIEL
    erg = [kasten(LS_X - l2, LS_X + l2, LS_Y - b2, LS_Y + b2, Z_BODEN - LS_TASCHE, Z_BODEN + 0.5)]
    sb, sl = LS_SCHLITZ
    for x in LS_SCHLITZE:
        sk = cq.Sketch().slot(sl - sb, sb, angle=90)
        erg.append(cq.Workplane().workplane(offset=Z_UNTEN - 1).placeSketch(sk).extrude(Z_BODEN - LS_TASCHE - Z_UNTEN + 1.01)
                   .val().translate(V(x, LS_Y, 0)))
    return erg


def usb_rueckwand_loecher():
    """Langloch in der Haut, Tasche für den Buchsenkragen und die Lasche der Rückplatine."""
    x, z = RP["buchse_x"], RP_BUCHSE_Z
    y_aussen, y_innen = -TIEFE / 2, -(TIEFE / 2 - WAND)
    yb = RP["buchse_vorderkante_y"]
    sl, sh = RP["schlitz"]
    loecher = [_langloch_y(sl, sh, x, z, y_aussen - 1, yb + 0.01)]
    # Kante außen 0,3 mm gebrochen
    sk = cq.Sketch().slot(sl - sh, sh + 0.6)
    fase = (cq.Workplane("XZ", origin=(0, y_aussen - 0.01, 0)).center(x, z).placeSketch(sk)
            .extrude(-0.31, taper=45).val())
    loecher.append(fase)
    # Tasche: Kragen der Buchse mit 0,2 mm Luft seitlich und oben, Lasche der Platine darunter
    bb, bh = RP["buchse_breite"], RP["buchse_hoehe"]
    loecher.append(kasten(x - bb / 2 - 0.2, x + bb / 2 + 0.2, yb - 0.01, y_innen + 5, RP_O - 0.01, RP_O + bh + 0.2))
    lx0, lx1 = RP["lasche_x"]
    loecher.append(kasten(lx0 - 0.2, lx1 + 0.2, RP["lasche_y_min"] - 0.2, y_innen + 1, RP["unterseite_z"] - 0.2,
                          RP_O + 0.01))
    return loecher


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
    bock = walze(x, y, FANG_KAMMER_R + 2.0, Z_BODEN - 0.01, FANG_BRUECKE_U + FANG_BRUECKE_D)
    return bock


def rippen():
    r2 = RIPPE / 2
    teile = []
    ys = RIPPE_LAENGS_Y
    fach = (FACH_X - FACH_B / 2 - FACH_WAND, FACH_X + FACH_B / 2 + FACH_WAND)
    for y in ys:           # Längsträger beidseits des Bügels; die Wand des Akkufachs ersetzt ein Stück
        for x0, x1 in ((-RIPPE_SEITE_X, fach[0]), (fach[1], AUFLAGE_FEST[0] - 1.0)) if y < Z_MITTE_Y else (
                (-RIPPE_SEITE_X, AUFLAGE_FEST[0] - 1.0),):
            teile.append(kasten(x0, x1, y - r2, y + r2, Z_BODEN - 0.01, RIPPE_UNTER_SPINNE))
    teile.append(kasten(AUFLAGE_FEST[1] + 1.0, RIPPE_SEITE_X, ys[0] - r2, ys[0] + r2, Z_BODEN - 0.01,
                        RIPPE_UNTER_SPINNE))
    teile.append(kasten(-78.0 - r2, -78.0 + r2, ys[0], ys[1], Z_BODEN - 0.01, RIPPE_UNTER_SPINNE))
    for x in (-RIPPE_SEITE_X, RIPPE_SEITE_X):   # Seitenträger über den Füßen
        teile.append(kasten(x - r2, x + r2, -106.0, 57.0, Z_BODEN - 0.01, RIPPE_SEITE_O))
    # vordere Rippe; unter der Schlaufe des Flachkabels nur 6 mm hoch
    teile.append(kasten(-RIPPE_SEITE_X, KANAL_X0, 56.0 - r2, 56.0 + r2, Z_BODEN - 0.01, RIPPE_UNTER_SPINNE))
    teile.append(kasten(KANAL_X0 - 0.01, KANAL_X1 + 0.01, 56.0 - r2, 56.0 + r2, Z_BODEN - 0.01, Z_BODEN + 6.0))
    teile.append(kasten(KANAL_X1, RIPPE_SEITE_X, 56.0 - r2, 56.0 + r2, Z_BODEN - 0.01, RIPPE_UNTER_SPINNE))
    for x in (-RIPPE_SEITE_X, RIPPE_SEITE_X):   # Knoten über den Füßen
        for y in (56.0,):
            teile.append(walze(x, y, 3.0, Z_BODEN - 0.01, RIPPE_UNTER_SPINNE))
    return teile


# Auflagen des Bügels: unter dem festen Ende bis zur Lasche (ohne den Kanal des Flachkabels) und am Lastende
AUFLAGE_FEST = (ZELLE_X1 - BLOCK - 1.0, BUEGEL_X1 + 1.0)
AUFLAGE_LAST = (BUEGEL_X0 - 1.0, ZELLE_X0 + 1.0)


def oeffnung_anschlag(z0=Z_UNTEN - 1, z1=Z_BODEN + 1):
    """Langloch um die Schraubenköpfe und die Löcher für den Inbus der Madenschrauben."""
    x0, x1, y0, y1 = OEFFNUNG
    lang = platte_xy(x1 - x0, y1 - y0, OEFFNUNG_R - 0.01, z0, z1, (x0 + x1) / 2, (y0 + y1) / 2)
    return vereinige([lang] + [walze(x, y, INBUS_LOCH, z0, z1) for x, y in ANSCHLAEGE])


def boden(lippe_versatz=(0.0, 0.0)):
    dome = DOME_GEHAEUSE + DOME_FRONT + DOME_FRONT_KURZ
    lippe = boden_lippe(lippe_versatz).cut(*[walze(x, y, DOM_R + 2.7, Z_BODEN - 1, Z_BODEN + 10) for x, y in dome])
    teile = [umriss(0.0, Z_UNTEN, Z_BODEN), lippe]
    # Auflagen des Bügels, die feste ohne den Kanal des Flachkabels
    for a0, a1 in (AUFLAGE_FEST, AUFLAGE_LAST):
        teile.append(kasten(a0, a1, BUEGEL_Y0 + 2.0, BUEGEL_Y1 - 2.0, Z_BODEN - 0.01, Z_BUEGEL_U).cut(
            kasten(KANAL_X0, KANAL_X1, BUEGEL_Y0 - 1, BUEGEL_Y1 + 1, Z_BODEN, Z_BUEGEL_U + 1)))
    # Akkufach mit runden Innenecken und gebrochenen Kanten
    aussen = platte_xy(FACH_B + 2 * FACH_WAND, FACH_T + 2 * FACH_WAND, 3.6, Z_BODEN - 0.01, FACH_O, FACH_X, FACH_Y)
    fach = cq.Workplane().add(aussen).edges(">Z").chamfer(0.5).val()
    fach = fach.cut(platte_xy(FACH_B, FACH_T, 2.0, Z_BODEN, FACH_O + 1, FACH_X, FACH_Y))
    teile.append(fach)
    for x, y in FACH_DOME:
        teile.append(walze(x, y, 4.3, Z_BODEN - 0.01, FACH_O))
    teile += [fangbock(x, y) for x, y in FANG]
    # Brücken für Kabelbinder (Kabel der Wiegezelle), Haken für das Flachkabel
    for bx, by in BRUECKEN:
        teile.append(kasten(bx - 3, bx + 3, by - 4, by + 4, Z_BODEN - 0.01, Z_BODEN + 3.5))
    import band as B
    teile += B.alle_haken()
    teile += lautsprecher_halter()
    teile += rippen()
    for x, y in RP["loecher"]:
        teile.append(walze(x, y, RP_DOM_R, Z_BODEN - 0.01, RP["unterseite_z"]))
    bx0, bx1 = RP["buchse_x"] - 14.0, RP["x_max"] - 2.0
    teile.append(kasten(bx0, bx1, RP["anschlag_y"], RP["anschlag_y"] + 1.6, Z_BODEN - 0.01, RP_O))  # Band läuft darüber
    form = vereinige(teile)

    loecher = [oeffnung_anschlag()]
    for x, y in FUESSE:
        loecher.append(walze(x, y, KT["fuss_durchmesser"] / 2 + 0.25, Z_UNTEN - 1, Z_UNTEN + KT["fuss_senkung"]))
    loecher += [kappe_fang(x, y, spiel=0.05, hoch=1.7).translate(V(0, 0, -0.49)) for x, y in FANG]
    # Boden unter dem Kabelbogen des Displays 1,2 mm dünner
    k0, k1 = punkt(K40_U0 - 2.0, D_V1, 0)[0], punkt(K6_U1 + 2.0, D_V1, 0)[0]
    loecher.append(kasten(k0, k1, 110.0, TIEFE / 2 - WAND - 2.0, Z_BODEN - 1.2, Z_BODEN + 0.1))
    k = KANTENBRUCH
    loecher.append(umriss(-1, Z_BODEN - k, Z_BODEN + 1).cut(umriss(1.0, Z_BODEN - 2, Z_BODEN + 2)).cut(
        cq.Workplane().workplane(offset=Z_BODEN - k - 0.01).placeSketch(
            cq.Sketch().rect(BREITE, TIEFE).vertices().fillet(ECK)).extrude(k + 0.02, taper=45).val()))
    for x, y in M3_BUEGEL + DOME_GEHAEUSE + DOME_FRONT + DOME_FRONT_KURZ:
        loecher.append(walze(x, y, KT["durchgang"] / 2, Z_UNTEN - 1, Z_BODEN + PAD + 1))
        loecher.append(walze(x, y, KT["schraube_kopf_durchmesser"] / 2 + 0.3, Z_UNTEN - 1, Z_UNTEN + 1.0))
    for x, y in FANG:             # Kammer für Schraubenkopf und Scheibe, Loch für den Zapfen
        loecher.append(walze(x, y, FANG_KAMMER_R, Z_UNTEN - 1, FANG_BRUECKE_U))
        loecher.append(walze(x, y, FANG_ZAPFEN_R + FANG_SEITE, FANG_BRUECKE_U - 1, FANG_BRUECKE_U + FANG_BRUECKE_D + 1))
    for x, y in ABLAEUFE:
        loecher.append(walze(x, y, 1.5, Z_UNTEN - 1, Z_BODEN + 1))
    loecher += lautsprecher_loecher()
    for y in ZELL_LOECHER_Y:      # Senkköpfe der Zelle stehen 0,3 mm unter dem Steg vor
        loecher.append(walze(X_FEST, y, KT["m6_kopf_durchmesser"] / 2 + 0.5, Z_BUEGEL_U - 1.0, Z_BUEGEL_U + 0.1))
    for x, y in FACH_DOME:
        loecher.append(einsatz_loch(x, y, FACH_O, nach_oben=False))
    # Kabelauslass des Akkufachs nach vorn, Tunnel der Kabelbinderbrücken
    loecher.append(kasten(*FACH_KABEL, FACH_O - 6, FACH_O + 1))
    for x, y in RP["loecher"]:      # Kernloch, endet 0,5 mm über der Unterseite
        loecher.append(walze(x, y, KT["kernloch"] / 2, Z_UNTEN + 1.5, RP["unterseite_z"] + 1))
    for bx, by in BRUECKEN:       # Tunnel für den Kabelbinder quer zum Kabel
        loecher.append(kasten(bx - 5, bx + 5, by - 1.5, by + 1.5, Z_BODEN - 0.5, Z_BODEN + 1.5))
    # Kabel der Wiegezelle durch die vordere Rippe: tropfenförmiges Loch, die Rippe bleibt durchgehend
    for x, y, r, z in ((ZELLKABEL_X_VORN, 56.0, 2.6, 10.0),):
        loecher.append(walze(0, 0, r, -5, 5).rotate(V(0, 0, 0), V(1, 0, 0), 90).translate(V(x, y, z)))
        loecher.append(cq.Workplane("XZ", origin=(0, y + 5, 0)).polyline(
                           [(x - r / math.sqrt(2), z + r / math.sqrt(2)), (x, z + r * math.sqrt(2)),
                            (x + r / math.sqrt(2), z + r / math.sqrt(2)), (x, z)]).close().extrude(10).val())
    return abziehen(form, loecher)


def kappe_fang(x, y, spiel=0.0, hoch=1.2):
    """Kappe unter einem Fangbolzen, bündig in der Unterseite."""
    return walze(x, y, FANG_KAMMER_R + 0.3 + spiel, Z_UNTEN, Z_UNTEN + hoch)


def kappen():
    """Alle Kappen der Unterseite als ein Druckauftrag."""
    return kappe_fang(*FANG[0]).fuse(*[kappe_fang(x, y) for x, y in FANG[1:]]).clean()


def akkudeckel():
    """Deckel des Akkufachs mit Lippe ins Fach; Schaumstoff darunter hält den Akku."""
    d = platte_xy(FACH_B + 2 * FACH_WAND, FACH_T + 2 * FACH_WAND, 3.6, FACH_O, FACH_O + 1.6, FACH_X, FACH_Y)
    for x, y in FACH_DOME:
        d = d.fuse(walze(x, y, 4.3, FACH_O, FACH_O + 1.6)).fuse(
            kasten(min(x, FACH_X), max(x, FACH_X) + 0.01, min(y, FACH_Y), max(y, FACH_Y) + 0.01, FACH_O, FACH_O + 1.6)
            .intersect(walze(x, y, 4.3, FACH_O - 1, FACH_O + 3).fuse(platte_xy(
                FACH_B + 2 * FACH_WAND, FACH_T + 2 * FACH_WAND, 3.6, FACH_O - 1, FACH_O + 3, FACH_X, FACH_Y))))
    bl, tl = FACH_B - 2 * LIPPE_LUFT, FACH_T - 2 * LIPPE_LUFT
    lippe = platte_xy(bl, tl, 1.8, FACH_O - FACH_DECKELLIPPE, FACH_O + 0.01, FACH_X, FACH_Y).cut(
        platte_xy(bl - 2 * LIPPE, tl - 2 * LIPPE, 0.5, FACH_O - 10, FACH_O + 1, FACH_X, FACH_Y))
    lippe = lippe.cut(kasten(FACH_KABEL[0] - 2, FACH_KABEL[1], FACH_KABEL[2], FACH_KABEL[3], FACH_O - 10,
                             FACH_O + 0.5))
    polster = platte_xy(20.0, 30.0, 2.0, FACH_O - 2.0, FACH_O + 0.01, FACH_X, FACH_Y)
    d = vereinige([d, lippe, polster])
    loecher = [walze(x, y, KT["durchgang"] / 2, FACH_O - 1, FACH_O + 3) for x, y in FACH_DOME]
    loecher.append(kasten(*FACH_KABEL, FACH_O - 1, FACH_O + 3))
    return abziehen(d, loecher)


# Front -------------------------------------------------------------------

def display_lage(variante):
    """n der Glasfläche und der Rückseite des Moduls, Unterseite und Oberseite des Klemmrahmens."""
    var = VARIANTEN[variante]
    n_glas = var["n_glas"]
    n_rueck = n_glas + DI["dicke"]
    if var["rand"] is None:
        n_ru = n_rueck + 0.25            # bündiges Glas: starrer Rahmen mit Klebeband 0,25 mm
    else:
        n_ru = n_rueck + SCHAUM - 0.5   # Glas hinter dem Fenster: Schaum 1,5 mm auf 1,0 gedrückt
    return n_glas, n_rueck, n_ru, n_ru + RAHMEN_DICKE


def aktive_flaeche(rand=0.0):
    u0 = D_U0 + (D_B - DI["aktiv_breite"]) / 2
    v0 = D_V0 + DI["rand_oben"] + (DI["sicht_hoehe"] - DI["aktiv_hoehe"]) / 2
    return u0 - rand, u0 + DI["aktiv_breite"] + rand, v0 - rand, v0 + DI["aktiv_hoehe"] + rand


def _rechteck_f(u0, u1, v0, v1, n0, n1, r=0.0):
    return platte_f(u1 - u0, v1 - v0, r, (u0 + u1) / 2, (v0 + v1) / 2, n0, n1)


# Dichtband um das bündige Glas: im Spalt hinter der sichtbaren Fuge
DICHT_SPALT = 0.6                    # Spalt für das Dichtband, je Seite
DICHT_N0, DICHT_N1 = 1.6, 4.4        # Lage des Dichtbands in n
BUND_RI, BUND_RA, BUND_HOCH = DG["achse_durchmesser"] / 2 + 2.0, DG["achse_durchmesser"] / 2 + 3.6, 3.5
BUND_FLANSCH_R, BUND_FLANSCH_N = 9.0, (FRONT_D, FRONT_D + 1.2)

def front(variante, alte_bohrung=False):
    """Haube mit Display, Drehgeberbund, Domen für Platine, Klemmrahmen und Boden."""
    var = VARIANTEN[variante]
    n_glas, n_rueck, n_ru, _ = display_lage(variante)
    aussen = haube_aussen()
    teile = [aussen.cut(haube_innen())]
    nv = PL["n_vorderseite"]
    # Display: Kragen um das Modul (bündig) oder Tasche hinter dem Fenster
    if var["rand"] is None:
        k = DICHT_SPALT + 2.0
        kragen_ = _rechteck_f(D_U0 - k, D_U1 + k, D_V0 - k, D_V1 + k, FRONT_D - 0.01, n_rueck - 0.3)
        for u0, u1 in ((K40_U0 - 1.0, K40_U1 + 1.0), (K6_U0 - 1.0, K6_U1 + 1.0)):
            kragen_ = kragen_.cut(_rechteck_f(u0, u1, D_V1, D_V1 + 10, 0, 20))
        teile.append(kragen_)
    for u, v in PL["loecher"]:
        if not (D_U0 - 2 < u < D_U1 + 2 and D_V0 - 2 < v < D_V1 + 2):
            teile.append(walze_f(u, v, 3.2, FRONT_D - 0.01, nv))
    for u, v in RAHMEN_ZENTRIER:          # Zapfen ohne Bohrung
        teile.append(walze_f(u, v, 3.0, FRONT_D - 0.01, n_ru + 0.6))
    # Verstärkung um den Achsbund
    teile.append(walze_f(KNOPF_U, KNOPF_V, BUND_FLANSCH_R + 2.0, FRONT_D - 0.01, BUND_FLANSCH_N[1] + 0.8))
    # Dome für den Boden an den Schürzen, mit Steg zur Wand
    for (x, y), kurz in [(d, False) for d in DOME_FRONT] + [(d, True) for d in DOME_FRONT_KURZ]:
        if abs(y) < 110:
            richtung = (x / abs(x), 0.0)
        elif abs(x) < 60:
            richtung = (0.0, 1.0)
        else:
            lang = math.hypot(abs(x) - (BREITE / 2 - ECK), y - (TIEFE / 2 - ECK))
            richtung = ((abs(x) - (BREITE / 2 - ECK)) / lang * math.copysign(1, x), (y - (TIEFE / 2 - ECK)) / lang)
        teile.append(walze(x, y, DOM_R, Z_BODEN, H))
        teile.append(walze(x + 2.5 * richtung[0], y + 2.5 * richtung[1], DOM_R - 1.0, Z_BODEN, H))
    # Lippe unter der Leiste am Knick (45°, Spalt KNICK_DICHT für das Dichtband)
    def zt(y):
        return y - Y_DECK + H_INNEN - KNICK_DICHT * math.sqrt(2)
    t = LIPPE * math.sqrt(2)
    lippe = [(Y_DECK - 3.5, zt(Y_DECK - 3.5)), (Y_HAUBE, zt(Y_HAUBE)), (Y_HAUBE, punkt(0, V_HAUBE, FRONT_D)[2] + 0.2),
             (Y_HAUBE + 2.0, punkt(0, (Y_HAUBE + 2.0 - KNICK) / COS, FRONT_D)[2] + 0.3),
             (Y_HAUBE + 2.0, zt(Y_HAUBE + 2.0) - t), (Y_DECK - 3.5, zt(Y_DECK - 3.5) - t)]
    breit = BREITE / 2 - WAND - FASE_INNEN - 0.5
    teile.append(polygon_yz(lippe, -breit, breit))
    # nichts ragt aus der Haube oder in das Gehäuse
    form = vereinige(teile).intersect(aussen.fuse(innenraum(LIPPE_LUFT)))

    loecher = []
    if var["rand"] is None:
        g = var["schatten"]
        loecher.append(_rechteck_f(D_U0 - g, D_U1 + g, D_V0 - g, D_V1 + g, -1, DICHT_N0 - 0.4))
        k = DICHT_SPALT
        fase = (cq.Workplane().workplane(offset=-(DICHT_N0 - 0.4) + 0.01)
                .rect(D_B + 2 * g, D_H + 2 * g).workplane(offset=-(k - g) - 0.01).rect(D_B + 2 * k, D_H + 2 * k)
                .loft().val().translate(V(DX, DV, 0)))
        loecher.append(in_front(fase))
        loecher.append(_rechteck_f(D_U0 - k, D_U1 + k, D_V0 - k, D_V1 + k, DICHT_N0 - 0.4 + (k - g), 20))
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
    # Achsbund: Loch und Senkung für seinen Flansch von hinten
    loecher.append(walze_f(KNOPF_U, KNOPF_V, BUND_RA + LIPPE_LUFT, -1, 20))
    loecher.append(walze_f(KNOPF_U, KNOPF_V, BUND_FLANSCH_R + LIPPE_LUFT, BUND_FLANSCH_N[0], 20))
    # Kernloch der Platinenschrauben: M3x8 durch 1,6 mm Platine, 6,4 mm tragend, 0,5 mm Luft am Grund
    tief = 8.0 - PL["dicke"] + 0.5
    assert nv - tief >= RESTWAND_SICHT, "Kernloch zu nah an der Sichtfläche"
    for u, v in PL["loecher"]:
        if not (D_U0 - 2 < u < D_U1 + 2 and D_V0 - 2 < v < D_V1 + 2):
            loecher.append(walze_f(u, v, KT["kernloch"] / 2, nv - tief, nv + 1))
    if alte_bohrung:      # nur für den Gegentest: der frühere Fehler (Kernloch bricht vorn durch)
        for u, v in RAHMEN_ZENTRIER + [(22.0, 4.6), (21.0, 68.0), (-25.0, 74.0)]:
            loecher.append(walze_f(u, v, KT["kernloch"] / 2, n_ru - 6.0, n_ru + 1))
    for x, y in DOME_FRONT:
        loecher.append(einsatz_loch(x, y, Z_BODEN))
    for x, y in DOME_FRONT_KURZ:
        loecher.append(walze(x, y, KT["einsatz_loch"] / 2, Z_BODEN - 1, Z_BODEN + EINSATZ_KURZ_L + 1.0))
    loecher += kantenbruch_haube()
    return abziehen(form, loecher)


def kantenbruch_haube():
    k = KANTENBRUCH
    e = V_HAUBE
    oben = in_front(cq.Workplane("YZ").polyline([(e - 0.01, 0.01), (e + k, 0.01), (e - 0.01, -k)]).close()
                    .extrude(300, both=True).val())
    teile = [oben, kantenbruch_unten()]
    for sx in (-1, 1):
        teile.append(_bruch_xz(sx * BREITE / 2, Y_HAUBE, Z_BODEN - 1, H + 1, sx, False))
    return teile


def achsbund():
    """Bund um die Achse des Drehgebers, von hinten in die Haube geklebt; der Knopf greift darüber."""
    rohr = walze_f(KNOPF_U, KNOPF_V, BUND_RA, -BUND_HOCH, BUND_FLANSCH_N[1])
    flansch = walze_f(KNOPF_U, KNOPF_V, BUND_FLANSCH_R, BUND_FLANSCH_N[0], BUND_FLANSCH_N[1])
    return abziehen(rohr.fuse(flansch).clean(), [walze_f(KNOPF_U, KNOPF_V, BUND_RI, -BUND_HOCH - 1, 20)])


def klemmrahmen(variante):
    """Klemmrahmen hinter dem Display, ein Teil, ohne Schrauben.

    Die Platine liegt auf seinen beiden Stützen (je ein Stift in ihre Löcher
    PL["loecher"][0] und [1]) und klemmt ihn gegen das Display, sobald sie an
    den drei Domen der Front festgeschraubt ist.
    """
    _, _, n0, n1 = display_lage(variante)
    stuecke = [
        (D_U0, D_U1, D_V0, D_V0 + 4.0),                                # oben
        (D_U0, D_U0 + 4.5, D_V0, D_V1),                                # links
        (D_U0, K40_U0 - 1.5, D_V1 - 4.5, D_V1),                        # unten links
        (D_U1 - 4.5, D_U1, D_V0, PL["v_min"] - 0.5),                   # rechts oben
        (PL["loecher"][1][0] - 3.0, PL["loecher"][1][0] + 3.0, D_V0, PL["loecher"][1][1] + 3.0),   # Leiste zur Stütze
        (-74.0, -68.0, D_V0, 15.0),                                    # Lasche zur Stütze u = -71
    ]
    teile = [_rechteck_f(u0, u1, v0, v1, n0, n1) for u0, u1, v0, v1 in stuecke]
    teile += [walze_f(u, v, 4.4, n0, n1) for u, v in RAHMEN_ZENTRIER]
    stuetzen = [(u, v) for u, v in PL["loecher"] if D_U0 - 2 < u < D_U1 + 2 and D_V0 - 2 < v < D_V1 + 2]
    nv = PL["n_vorderseite"]
    teile += [walze_f(u, v, 3.0, n1 - 0.01, nv) for u, v in stuetzen]
    teile += [walze_f(u, v, PL["loch_durchmesser"] / 2 - 0.15, nv - 0.01, nv + PL["dicke"] - 0.2) for u, v in stuetzen]
    form = vereinige(teile)
    loecher = [walze_f(u, v, 3.0 + LIPPE_LUFT, n0 - 1, n0 + 0.8) for u, v in RAHMEN_ZENTRIER]
    return abziehen(form, loecher)


def drehknopf():
    """Knopf im Frontsystem (lokal z = -n).

    Spalt 1,0 mm zur Front. Innen greift ein Schirm über den Achsbund und eine
    Nabe in ihn hinein; von außen ist davon nichts zu sehen. Der Knopf wird bis
    zum Grund seiner Bohrung auf die Achse gedrückt, damit liegt er fest. Beim
    Drücken schaltet der Taster nach 0,5 mm, nach 0,7 mm liegt die Decke auf dem
    Bund. Rändel: 40 runde Rillen, die unter der oberen Fase mit einer Kugel
    auslaufen.
    """
    z_rand, z_unter = KNOPF_LUFT, BUND_HOCH + KNOPF_ANSCHLAG
    z1 = z_rand + DG["knopf_hoehe"]
    f = 0.8
    w = (cq.Workplane().circle(KNOPF_R).extrude(f, taper=45).translate((0, 0, z1 - f))
         .union(cq.Workplane().workplane(offset=z_rand).circle(KNOPF_R).extrude(z1 - z_rand - f)))
    knopf = w.val()
    rillen = []
    rr, z_a, z_e = 0.9, z_rand + 1.2, z1 - f - 1.2
    for i in range(40):
        a = math.radians(360 / 40 * i)
        x, y = (KNOPF_R + 0.25) * math.cos(a), (KNOPF_R + 0.25) * math.sin(a)
        rillen.append(cq.Solid.makeCylinder(rr, z_e - z_a, pnt=V(x, y, z_a)))
        rillen.append(cq.Solid.makeSphere(rr, V(x, y, z_a)))
        rillen.append(cq.Solid.makeSphere(rr, V(x, y, z_e)))
    hohl = cq.Solid.makeCylinder(KNOPF_R - 2.0, z_unter - z_rand + 0.01, pnt=V(0, 0, z_rand - 0.01))
    knopf = abziehen(knopf, rillen + [hohl])
    schirm = cq.Solid.makeCylinder(BUND_RA + 0.6 + 1.2, z_unter - z_rand + 0.01, pnt=V(0, 0, z_rand)).cut(
        cq.Solid.makeCylinder(BUND_RA + 0.6, 20, pnt=V(0, 0, -1)))
    nabe = cq.Solid.makeCylinder(BUND_RI - 0.6, z_unter + 0.01 + 1.0, pnt=V(0, 0, -1.0))
    knopf = vereinige([knopf, schirm, nabe])
    # D-Bohrung ohne Spiel: Nennmaß der Achse, drei Quetschrippen 0,15 mm
    ra = DG["achse_durchmesser"] / 2 + 0.15
    tief = DG["achse_ueber_platine"] - PL["n_vorderseite"]      # Grund der Bohrung auf dem Achsende
    d_lang = 5.0
    bohrung = cq.Solid.makeCylinder(ra, tief + 2.0, pnt=V(0, 0, -2.0)).cut(
        cq.Solid.makeBox(10, 10, d_lang + 1, pnt=V(1.5, -5, tief - d_lang)))
    for a in (90, 180, 270):
        bohrung = bohrung.cut(cq.Solid.makeCylinder(0.45, tief + 2.0, pnt=V(ra * math.cos(math.radians(a)),
                                                                             ra * math.sin(math.radians(a)), -2.0)))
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
    rl = LIPPE_LUFT + LIPPE
    teile.append(kasten(a0 - rl, a1 + rl, b0 - rl, b1 + rl, TRAEGER_U - 1.0, PLATTE_U - 1))
    # Dome für Fangbolzen, Sitze der Passstifte, Magnete
    for x, y in FANG:
        teile.append(walze(x, y, 4.0, FANG_DOM_U, SPINNE_U + 0.5))
        teile.append(walze(x, y, FANG_ZAPFEN_R, FANG_ZAPFEN_U, FANG_DOM_U + 0.01))
    for x, y in (STIFT_1,) + tuple(MAGNETE):
        teile.append(walze(x, y, 7.0, PLATTE_U - 10.0, PLATTE_U - 1))
    teile.append(walze(*STIFT_2, 10.0, PLATTE_U - 10.0, PLATTE_U - 1))     # Langloch braucht mehr Fleisch
    form = vereinige(teile)

    frei = [kasten(ZELLE_X0 - LUFT, ZELLE_X1 + LUFT, ZELLE_Y0 - LUFT, ZELLE_Y1 + LUFT, 0, Z_ZELLE_O + LUFT),
            kasten(a0 - LIPPE_LUFT, a1 + LIPPE_LUFT, b0 - LIPPE_LUFT, b1 + LIPPE_LUFT, 0, TRAEGER_U),
            # Schenkel des Bügels: hoch vom festen Ende bis vor den Fuß, niedrig unter dem Fuß
            kasten(BUEGEL_STUFE - LUFT, BUEGEL_SCHENKEL_X1 + LUFT, BUEGEL_Y0 - LUFT, BUEGEL_Y1 + LUFT, 0,
                   Z_BUEGEL_U + BUEGEL_H + LUFT),
            kasten(BUEGEL_X0 - LUFT, BUEGEL_STUFE, BUEGEL_Y0 - LUFT, BUEGEL_Y1 + LUFT, 0,
                   Z_BUEGEL_U + BUEGEL_LAST_H + LUFT)]
    for y in ZELL_LOECHER_Y:
        frei.append(walze(X_LAST, y, KT["m6_kopf_durchmesser"] / 2 + 0.5, TRAEGER_U - 1,
                          TRAEGER_U + KT["m6_kopf_hoehe"] + 0.5))
    for x, y in M3_TRAEGER:
        frei.append(walze(x, y, KT["durchgang"] / 2, TRAEGER_U - 1, PLATTE_U + 1))
        frei.append(walze(x, y, KT["schraube_kopf_durchmesser"] / 2 + 0.3, TRAEGER_U + 4.5, PLATTE_U + 1))
    for x, y in FANG:
        frei.append(walze(x, y, KT["kernloch"] / 2, FANG_ZAPFEN_U - 1, FANG_ZAPFEN_U - FANG_SCHEIBE_H + 8.5))
    # Freiraum über der Rückplatine (12 mm) und 1,5 mm Luft
    frei.append(kasten(RP["x_min"] - LUFT, RP["x_max"] + LUFT, RP["y_min"] - 10, RP["y_max"] + LUFT, 0,
                       RP_FREI_O + LUFT))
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


def _schuerze_stifte(einzug=0.0):
    """Schürze des Labyrinths und die beiden Passstifte unter der Platte oder dem Unterrahmen.

    einzug: die Außenfläche der Schürze liegt so weit innerhalb des Plattenumrisses.
    """
    aussen = OE_EINZUG - einzug
    schuerze = oe(aussen, SCHUERZE_U, PLATTE_U + 0.01).cut(oe(SCHUERZE_INNEN, SCHUERZE_U - 1, PLATTE_U + 1))
    schuerze = schuerze.cut(oe(aussen + 1, SCHUERZE_U - 0.01, SCHUERZE_U + 0.8).cut(
        oe_schraeg(aussen - 0.8, SCHUERZE_U - 0.01, 0.81, nach_innen=False)))
    return [schuerze, stift(STIFT_1), stift(STIFT_2)]


def _scheiben_taschen():
    return [walze(x, y, SCHEIBE_R + 0.1, PLATTE_U - 0.01, PLATTE_U + SCHEIBE_H) for x, y in MAGNETE]


def platte():
    """Gedruckte Platte aus PETG."""
    b, t, r = PT["breite"], PT["tiefe"], PT["eckradius"]
    f_o = 0.6
    mitte = cq.Workplane().workplane(offset=PLATTE_U).placeSketch(
        cq.Sketch().rect(b, t).vertices().fillet(r)).extrude(PLATTE_D - f_o)
    oben = cq.Workplane().workplane(offset=H_PLATTE_OBEN - f_o).placeSketch(
        cq.Sketch().rect(b, t).vertices().fillet(r)).extrude(f_o, taper=45)
    form = mitte.union(oben).val().translate(V(PLATTE_X, PLATTE_Y, 0))
    form = vereinige([form] + _schuerze_stifte())
    return abziehen(form, _scheiben_taschen())


# Unterrahmen mit Alu- oder Steinplatte -------------------------------------
#
# Der Unterrahmen hat unten dieselbe Schnittstelle wie die PETG-Platte. Er ist
# 0,5 mm kleiner als die Deckplatte: Deren Unterkante wird so zur Tropfkante,
# und die Kleberfuge liegt im Schatten. Zwei Streifen Fixierband setzen die
# Fuge auf 1,5 mm, der elastische Kleber füllt den Rest.

FIXIERBAND_Y = (-80.0, 8.0)         # zwei Streifen quer, 9 mm breit, Mitten in y
FIXIERBAND_B = 9.0


def unterrahmen():
    b, t, r = PT["breite"] - 2 * UR_EINZUG, PT["tiefe"] - 2 * UR_EINZUG, PT["eckradius"] - UR_EINZUG
    grund = platte_xy(b, t, r, PLATTE_U, PLATTE_U + UR_D, PLATTE_X, PLATTE_Y)
    form = vereinige([grund] + _schuerze_stifte(UR_EINZUG))
    return abziehen(form, _scheiben_taschen())


def deckplatte(art):
    """Alu- oder Steinplatte, 192 x 174 mm mit 15 mm Eckradius, Kanten nach masse.toml."""
    d = PLATTEN[art]
    b, t, r = PT["breite"], PT["tiefe"], PT["eckradius"]
    z0, z1 = DECK_U, DECK_U + d["dicke"]
    if art == "stein":
        fo, fu = d["fase_oben"], d["fase_unten"]
    else:                               # Radien als 45°-Fase gleicher Breite angenähert
        fo, fu = d["kante_oben"], d["kante_unten"]

    def schicht(z, h, taper):
        sk = cq.Sketch().rect(b, t).vertices().fillet(r)
        return cq.Workplane().workplane(offset=z).placeSketch(sk).extrude(h, taper=taper).val()
    unten = cq.Workplane().workplane(offset=z0 + fu).placeSketch(cq.Sketch().rect(b, t).vertices().fillet(r))         .extrude(-fu, taper=45).val()
    form = vereinige([unten, schicht(z0 + fu, d["dicke"] - fu - fo, 0), schicht(z1 - fo, fo, 45)])
    return form.translate(V(PLATTE_X, PLATTE_Y, 0))


def kleber():
    """Kleberfuge zwischen Unterrahmen und Deckplatte (Fixierband und Kleber zusammen)."""
    e = UR_EINZUG + KLEBER_EINZUG
    b, t, r = PT["breite"] - 2 * e, PT["tiefe"] - 2 * e, PT["eckradius"] - e
    return platte_xy(b, t, r, PLATTE_U + UR_D, DECK_U, PLATTE_X, PLATTE_Y)
