"""Maße der Styr-Waage für das Gehäuseskript.

Alles, was Display, Platine, Wiegezelle, Akku und Kleinteile betrifft,
kommt aus masse.toml im Repo-Stamm. Hier stehen nur Maße, die allein das
Gehäuse betreffen (Spiele, Wandstärken, Lage von Domen), und die
Umrechnung zwischen den beiden Bezugssystemen.
"""
import math
import pathlib
import tomllib

WURZEL = pathlib.Path(__file__).resolve().parent.parent
import os  # noqa: E402
with open(os.environ.get("STYR_MASSE", WURZEL / "masse.toml"), "rb") as f:
    M = tomllib.load(f)

GE, FR, DI, DG, PL, WZ, PT, AK, KT, RP, LS, UR, BG = (M[k] for k in (
    "geraet", "front", "display", "drehgeber", "platine", "wiegezelle", "platte", "akku", "kleinteile",
    "rueckplatine", "lautsprecher", "unterrahmen", "buegel"))

# Gerät
BREITE, TIEFE, ECK, FASE, WAND = GE["breite"], GE["tiefe"], GE["eckradius"], GE["fase"], GE["wand"]
H = GE["deck_hoehe"]                 # Oberseite Deck
KNICK = GE["knick_y"]                # Beginn der Schräge
WINKEL = math.radians(GE["neigung_grad"])
SIN, COS, TAN = math.sin(WINKEL), math.cos(WINKEL), math.tan(WINKEL)
Z_UNTEN = GE["boden_unterkante"]     # Unterseite von Boden und Gehäusewand
BODEN_D = GE["boden_dicke"]
Z_BODEN = Z_UNTEN + BODEN_D          # Oberseite Boden innen
H_INNEN = H - WAND                   # Unterseite Deck
# Fase der Innenfläche, wenn außen 45° mit FASE und überall WAND dick
FASE_INNEN = FASE - WAND + WAND * (math.sqrt(2) - 1)
# In der Schräge liegt die Innenfläche WAND/COS tiefer; die Innenfase
# beginnt an der Wand auf derselben Höhe unter der Kante wie am Deck.
SCHRAEGE_INNEN = WAND / COS
FASE_INNEN_SCHRAEGE = WAND + FASE_INNEN - SCHRAEGE_INNEN
H_PLATTE_OBEN = GE["hoehe"]

# Spiele (gedruckt gegen gedruckt oder Zukaufteil)
SPIEL = 0.2                          # Fügespalt je Seite
LUFT = 1.5                           # Mindestluft um bewegte Teile der Waage
UEBERLAST_WEG = round(WZ["durchbiegung_nennlast"] * WZ["ueberlast_anschlag_prozent"] / 100, 2)

# Wiegezelle: Zelle längs x, Lastende links, festes Ende (Kabel) rechts
Z_MITTE_X, Z_MITTE_Y = WZ["mitte_x"], WZ["mitte_y"]
ALU = KT["aluplatte_dicke"]          # Aluplatte auf dem Lastende
# Überlastbügel ([buegel]): U-Profil aus Stahl auf Auflagen des Bodens, darunter läuft das Flachkabel.
# Auf seinem Steg liegt am festen Ende ein Blech, die Zelle darauf; unter dem Lastende bleibt so Luft.
PAD = 1.6                            # Auflagen des Bügels über dem Boden; das Flachkabel liegt darunter
BUEGEL_D, ZWISCHENLAGE = BG["dicke"], BG["zwischenlage"]
Z_BUEGEL_U = Z_BODEN + PAD           # Unterseite Steg
Z_BUEGEL_O = Z_BUEGEL_U + BUEGEL_D   # Oberseite Steg
Z_ZELLE_U = Z_BUEGEL_O + ZWISCHENLAGE  # Unterseite Zelle
FANG_OBEN_BUEGEL = BG["fang_oben"]   # Weg nach oben bis die Muttern unter dem Steg anliegen
Z_ZELLE_O = Z_ZELLE_U + WZ["hoehe"]
X_LAST = Z_MITTE_X - WZ["lochabstand_laengs"] / 2          # Lochmitte Lastende
X_FEST = Z_MITTE_X + WZ["lochabstand_laengs"] / 2
ZELL_LOECHER_Y = (Z_MITTE_Y - WZ["lochabstand_paar"] / 2, Z_MITTE_Y + WZ["lochabstand_paar"] / 2)

# Plattform: Platte liegt flächig auf einem Rippenträger (Spinne), der durch
# einen großen Durchbruch im Deck reicht. Ein eingeklebter Kragenrahmen und
# die Schürze der Platte bilden das Labyrinth.
TRAEGER_U = Z_ZELLE_O + ALU          # Unterseite Träger = Oberseite Aluplatte am Lastende
PLATTE_X, PLATTE_Y = 0.0, Z_MITTE_Y
PLATTE_D = PT["dicke"]
PLATTE_U = H_PLATTE_OBEN - PLATTE_D  # Unterseite Platte = Oberseite Spinne
OE_EINZUG = 6.0                      # Durchbruch im Deck: Plattenumriss minus 6 mm
OE_B, OE_T, OE_R = PT["breite"] - 2 * OE_EINZUG, PT["tiefe"] - 2 * OE_EINZUG, PT["eckradius"] - OE_EINZUG
KRAGEN_O = PLATTE_U - LUFT           # Oberkante Kragen
SCHUERZE_U = H + LUFT                # Unterkante Schürze
KRAGEN_INNEN = -2.2                  # Innenfläche Kragen, bezogen auf die Kante des Durchbruchs
FLANSCH = 2.3                        # Flansch auf dem Deck, bis hier
SCHUERZE_INNEN = FLANSCH + LUFT
SPINNE_EINZUG = -KRAGEN_INNEN + LUFT # Spinne innerhalb des Kragens
SPINNE_U = 23.5                      # Unterkante der Rippen, wo nichts darunter liegt
SPINNE_HAUT = 1.5
SPINNE_RIPPE = 2.0
# Fangbolzen: Wege bis zum Anschlag, gemessen an der unbelasteten Zelle. Unten 1,4: Steinplatte und
# 5 kg ganz an der Ecke (Zelle 0,11 + 0,41, Träger 0,6) setzen noch nicht auf. Oben 0,9: Nach oben hält
# der Bügel bei 0,5 mm (77 % der Nennlast); die Fangbolzen fangen nur Kippen und Abheben.
FANG_UNTEN, FANG_OBEN, FANG_SEITE = 1.4, 0.9, 0.5
LIPPE, LIPPE_H, LIPPE_LUFT, EINFUEHR = 1.6, 2.8, 0.2, 0.5
SCHATTEN = 0.2                       # sichtbare Fuge außen, überall gleich
KANTENBRUCH = 0.25                   # an beiden Teilen jeder Fuge
# Fase des Decks: 4,0 mm waagrecht, 4,62 mm senkrecht. So trifft sie am Knick
# genau auf die Fase der Haube (45° zur Schräge, 4,0 mm breit).
FASE_HOCH = FASE / COS

# Platten: PETG gedruckt, Alu und Stein auf einem gedruckten Unterrahmen. Der Unterrahmen liegt wie die
# PETG-Platte bei PLATTE_U auf der Spinne, darüber Kleberfuge und Deckplatte.
PLATTEN = {"petg": dict(dicke=PLATTE_D, dichte=None), "alu": M["platte_alu"], "stein": M["platte_stein"]}
PLATTE_ARTEN = ("petg", "alu", "stein")
UR_D, UR_EINZUG, KLEBERFUGE, KLEBER_EINZUG = UR["dicke"], UR["einzug"], UR["kleberfuge"], UR["kleber_einzug"]
DECK_U = PLATTE_U + UR_D + KLEBERFUGE   # Unterseite von Alu- oder Steinplatte


def platte_oben(art="petg"):
    """Oberkante der Wiegeplatte über dem Tisch, also Höhe des Geräts."""
    return H_PLATTE_OBEN if art == "petg" else DECK_U + PLATTEN[art]["dicke"]


# Front: u nach rechts, v die Schräge hinab ab dem Knick, n ins Gerät
FRONT_D = FR["dicke"]
FRONT_RAND = 6.5                     # Tiefe des Rands mit Flansch unter den Fasen
FUGE = SCHATTEN                      # Fuge zwischen Front und Gehäuse

# Display: Mitte und Ecken in der Front
DX, DV = DI["u_mitte"], DI["v_mitte"]
D_B, D_H = DI["breite"], DI["hoehe"]
D_U0, D_U1 = DX - D_B / 2, DX + D_B / 2
D_V0, D_V1 = DV - D_H / 2, DV + D_H / 2
K40_U0 = D_U0 + DI["kabel40_mitte_von_links"] - DI["kabel40_breite"] / 2
K40_U1 = K40_U0 + DI["kabel40_breite"]
K6_U0 = D_U0 + DI["kabel6_mitte_von_links"] - DI["kabel6_breite"] / 2
K6_U1 = K6_U0 + DI["kabel6_breite"]

# Frontvarianten: Lage des Glases (n), Fensterrand, Farbe der Front
VARIANTEN = {
    "tasche": dict(n_glas=0.0, rand=None, fase=0.0, schatten=0.4, front_dunkel=False),
    "fenster": dict(n_glas=1.5, rand=1.5, fase=1.0, schatten=0.0, front_dunkel=False),
    "blende": dict(n_glas=0.0, rand=None, fase=0.0, schatten=0.25, front_dunkel=True),
}
EMPFEHLUNG = "blende"
SCHAUM = KT["schaumband_dicke"]


def punkt(u, v, n):
    """Punkt der Front (u, v, n) im Gerätesystem (x, y, z)."""
    return (u, KNICK + v * COS - n * SIN, H - v * SIN - n * COS)


def front_von(x, y, z):
    """Umkehrung von punkt()."""
    dy, dz = y - KNICK, z - H
    return (x, dy * COS - dz * SIN, -dy * SIN - dz * COS)


def z_oben(y):
    """Höhe der Außenfläche (ohne Fase) über dem Tisch."""
    return H if y <= KNICK else H - TAN * (y - KNICK)
