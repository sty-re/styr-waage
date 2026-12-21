"""Stoß auf die Wiegeplatte: Was sieht die Zelle, was tragen Anschlag und Fangbolzen?

python stoss.py

Rechnet zwei Fälle für jede Platte:

1. Ein Gegenstand (1 kg) fällt aus 10 cm mitten auf die Platte. Zwei Grenzen:
   plastisch (er bleibt liegen, etwa ein Mehlpaket) und elastisch (er prallt
   ab, etwa eine Dose auf Stein).
2. Das Gerät wird hart abgesetzt: Es fällt 2 cm tief auf die Arbeitsplatte,
   die Füße federn, die bewegten Teile laufen nach.

Modell: Die bewegten Teile (Platte, Träger, Lastende) sind eine starre Masse.
Darunter liegen parallel die Zelle (ab null), der Anschlag unter dem Lastende
(ab seinem Einstellpunkt) und die vier Fangbolzen (ab FANG_UNTEN). Anschlag
und Fangbolzen geben über den gedruckten Boden nach; ihre Steifigkeit ist
geschätzt, nicht gemessen (unten bei den Annahmen). Die Zelle ist linear bis
zur Bruchlast gerechnet.

Ausgabe: Tabelle auf der Konsole und ausgabe/stoss.json.
"""
import json
import math
import pathlib

from masse import FANG_UNTEN, PLATTE_ARTEN, WZ

G = 9.81
HIER = pathlib.Path(__file__).resolve().parent
AUSGABE = HIER / "ausgabe"

# Annahmen ------------------------------------------------------------------
# Anschlag: Madenschraube im Einsatz im Boden. Der Längsträger des Bodens neben
# der Zelle biegt sich unter 60 N um etwa 0,24 mm (gehaeuse/README.md,
# Steifigkeit), also rund 250 N/mm zwischen Anschlag und festem Ende.
K_ANSCHLAG = 250.0                  # N/mm, geschätzt
# Fangbolzen: Dom auf Brücke im Fangbock, je etwa 250 N/mm im Boden, in Reihe mit
# dem Träger zwischen Fuß und Bolzen (Ecke 5 kg -> 0,6 mm, Bolzen näher an der
# Mitte: etwa 150 N/mm). Zusammen vier Bolzen.
K_FANG = 4 * 1 / (1 / 250.0 + 1 / 150.0)   # N/mm, geschätzt
# Füße: 3M Bumpon SJ5744, Polyurethan 72 Shore M, Ø 19,1 x 4,1 mm. 3M nennt keine
# Federrate; mit E etwa 10 MPa: E A / h = 10 * 286 / 4,1 = 700 N/mm je Fuß.
K_FUESSE = 4 * 700.0                # N/mm, geschätzt
# Gehäuse ohne bewegte Teile: Druckteile ohne Platte und Träger (rund 410 g),
# Zelle mit Aluplatte am festen Ende (rund 200 g), Platinen, Display, Akku,
# Lautsprecher, Schrauben (rund 200 g).
M_GEHAEUSE = 0.81                   # kg
# Bewegte Teile je Platte: Träger 219 g, Platte oder Unterrahmen mit Deckplatte
# und Kleber (gehaeuse/README.md, Gewichte), Lastende mit Aluplatte rund 30 g.
M_BEWEGT = {"petg": 0.371, "alu": 0.725, "stein": 1.379}

NENN = WZ["nennlast_kg"]
DURCH = WZ["durchbiegung_nennlast"]
K_ZELLE = NENN * G / DURCH          # N/mm
X_ANSCHLAG = DURCH * WZ["ueberlast_anschlag_prozent"] / 100
SICHER = WZ.get("sichere_ueberlast_prozent", 120)


def federkraft(x):
    """Kräfte in N bei Durchbiegung x (mm, nach unten, ab unbelasteter Zelle)."""
    zelle = K_ZELLE * x
    anschlag = K_ANSCHLAG * max(0.0, x - X_ANSCHLAG)
    fang = K_FANG * max(0.0, x - FANG_UNTEN)
    return zelle, anschlag, fang


def einfedern(masse, v0, x_start):
    """Größte Durchbiegung einer Masse, die mit v0 (m/s) bei x_start (mm) auf die Federn trifft."""
    energie = 0.5 * masse * v0 ** 2 * 1000.0          # N mm
    x, dx = x_start, 1e-4
    while energie > 0:
        f = sum(federkraft(x + dx / 2)) - masse * G
        energie -= f * dx
        x += dx
        if x > 20:
            break
    return x


def bericht(x):
    zelle, anschlag, fang = federkraft(x)
    return {"durchbiegung_mm": round(x, 3), "zelle_N": round(zelle), "zelle_prozent": round(zelle / (NENN * G) * 100),
            "anschlag_N": round(anschlag), "fangbolzen_N": round(fang)}


def fall_gegenstand(art, m=1.0, h=0.10):
    M = M_BEWEGT[art]
    v = math.sqrt(2 * G * h)
    x_ruhe = M * G / K_ZELLE
    plastisch = einfedern(M + m, m * v / (M + m), x_ruhe)
    elastisch = einfedern(M, 2 * m * v / (M + m), x_ruhe)
    return {"plastisch": bericht(plastisch), "elastisch": bericht(elastisch)}


def hoehe_bis(art, grenze_prozent, m=1.0, plastisch=True):
    """Fallhöhe in cm, ab der die Zelle grenze_prozent ihrer Nennlast sieht."""
    lo, hi = 0.0, 0.5
    for _ in range(40):
        h = (lo + hi) / 2
        M = M_BEWEGT[art]
        v = math.sqrt(2 * G * h)
        x0 = M * G / K_ZELLE
        x = einfedern(M + m, m * v / (M + m), x0) if plastisch else einfedern(M, 2 * m * v / (M + m), x0)
        if federkraft(x)[0] / (NENN * G) * 100 > grenze_prozent:
            hi = h
        else:
            lo = h
    return round(lo * 100, 1)


def fall_absetzen(art, h=0.02, dt=2e-7, dauer=0.03):
    """Gerät fällt h tief auf die Arbeitsplatte. Zwei Massen, Füße und Zelle als Federn (mm, N, kg, s)."""
    M = M_BEWEGT[art]
    v0 = math.sqrt(2 * G * h) * 1000.0       # mm/s
    xg, vg, xb, vb = 0.0, v0, 0.0, v0        # Gehäuse und bewegte Teile, nach unten positiv, ab Berührung
    groesst = 0.0
    t = 0.0
    while t < dauer:
        rel = xb - xg
        fz = sum(federkraft(rel)) if rel > 0 else K_ZELLE * rel    # nach oben: nur die Zelle
        ff = K_FUESSE * xg if xg > 0 else 0.0
        ab = (M * G - fz) / M * 1000.0          # mm/s²
        ag = (M_GEHAEUSE * G + fz - ff) / M_GEHAEUSE * 1000.0
        vb += ab * dt
        vg += ag * dt
        xb += vb * dt
        xg += vg * dt
        groesst = max(groesst, rel)
        t += dt
    return bericht(groesst)


if __name__ == "__main__":
    erg = {"annahmen": {"k_zelle_N_mm": round(K_ZELLE, 1), "anschlag_bei_mm": round(X_ANSCHLAG, 3),
                        "k_anschlag_N_mm": K_ANSCHLAG, "k_fangbolzen_N_mm": round(K_FANG), "fang_unten_mm": FANG_UNTEN,
                        "k_fuesse_N_mm": K_FUESSE, "m_gehaeuse_kg": M_GEHAEUSE, "m_bewegt_kg": M_BEWEGT,
                        "sichere_ueberlast_prozent": SICHER},
           "platten": {}}
    for art in PLATTE_ARTEN:
        erg["platten"][art] = {
            "1_kg_aus_10_cm": fall_gegenstand(art),
            "absetzen_aus_2_cm": fall_absetzen(art),
            "fallhoehe_1_kg_bis_sichere_ueberlast_cm": {"plastisch": hoehe_bis(art, SICHER),
                                                         "elastisch": hoehe_bis(art, SICHER, plastisch=False)},
        }
    AUSGABE.mkdir(exist_ok=True)
    (AUSGABE / "stoss.json").write_text(json.dumps(erg, indent=1, ensure_ascii=False), encoding="utf-8")
    print(json.dumps(erg, indent=1, ensure_ascii=False))
