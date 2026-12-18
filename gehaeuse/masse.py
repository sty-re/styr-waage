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
with open(WURZEL / "masse.toml", "rb") as f:
    M = tomllib.load(f)

GE, FR, DI, DG, PL, WZ, PT, AK, KT = (M[k] for k in (
    "geraet", "front", "display", "drehgeber", "platine", "wiegezelle", "platte", "akku", "kleinteile"))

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
ALU = KT["aluplatte_dicke"]
PAD = 1.0                            # Auflage des festen Endes auf dem Boden
Z_ZELLE_U = Z_BODEN + PAD + ALU      # Unterseite Zelle
Z_ZELLE_O = Z_ZELLE_U + WZ["hoehe"]
X_LAST = Z_MITTE_X - WZ["lochabstand_laengs"] / 2          # Lochmitte Lastende
X_FEST = Z_MITTE_X + WZ["lochabstand_laengs"] / 2
ZELL_LOECHER_Y = (Z_MITTE_Y - WZ["lochabstand_paar"] / 2, Z_MITTE_Y + WZ["lochabstand_paar"] / 2)

# Träger und Platte
TRAEGER_U = Z_ZELLE_O + ALU          # Unterseite Träger = Oberseite Aluplatte am Lastende
TRAEGER_D = 9.0
TRAEGER_O = TRAEGER_U + TRAEGER_D
ANSCHLAG_OBEN = 0.8                  # Luft Träger zu Anschlagring nach oben
ANSCHLAG_SEITE = 0.5                 # Luft Pfosten zu Anschlagring seitlich
PFOSTEN = 18.0                       # Vierkant, Kantenlänge
PFOSTEN_OBEN = H_INNEN + 0.1         # Vierkant endet knapp über dem Anschlagring
PFOSTEN_R = 10.0                     # Rundteil und Kegelfuß
KEGEL_UNTEN, KEGEL_OBEN = 54.0, 57.5
PLATTE_X, PLATTE_Y = 0.0, Z_MITTE_Y
PLATTE_D = PT["dicke"]
PLATTE_U = H_PLATTE_OBEN - PLATTE_D
KRAGEN_RI, KRAGEN_RA, KRAGEN_O = 14.0, 16.0, H + 3.0
KRAGEN_FLANSCH = 20.0
NUT_RI, NUT_RA = KRAGEN_RI - LUFT, KRAGEN_FLANSCH + LUFT   # Ringtasche unter der Platte
NUT_O = KRAGEN_O + LUFT

# Front: u nach rechts, v die Schräge hinab ab dem Knick, n ins Gerät
FRONT_D = FR["dicke"]
FRONT_RAND = 6.5                     # Tiefe des Rands mit Flansch unter den Fasen
FUGE = 0.2                           # Fuge zwischen Front und Gehäuse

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
    "blende": dict(n_glas=DI["n_glas"], rand=DI["n_glas"], fase=0.4, schatten=0.0, front_dunkel=True),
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
