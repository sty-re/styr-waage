"""Stöße auf die Waage: Was sieht die Zelle in den Lastfällen von docs/anforderungen.md (Überlast)?

python stoss.py                 # Prüfung mit dem gebauten Bügel ([buegel] in masse.toml), alle Platten
python stoss.py --vergleich     # dazu Bügelvarianten, Elastomer auf dem Anschlag, weichere Füße
python stoss.py --selbsttest    # Anschlag wie früher im gedruckten Boden (250 N/mm): muss scheitern
python stoss.py --haube metall  # Gehäuse mit der Metallhaube (Gewicht aus den Prüfberichten)

Bestanden ist, wenn die Zelle in jedem Lastfall und mit jeder Platte unter ihrer sicheren
Überlast bleibt (Standardzelle YZC-1B: 120 % der Nennlast), nach unten wie nach oben.

Modell (alle Größen in mm, N, kg, s; nach unten positiv):

- Gehäuse: eine starre Masse auf vier Füßen (Federn, nur Druck). Bügel, festes Ende der Zelle
  und Boden gehören dazu. Dass der gedruckte Boden zwischen Bügel und Füßen nachgibt, ist nicht
  gerechnet; es würde Stöße weiter abfedern.
- Bewegte Teile: Platte, Träger und Lastende als starre Masse. Die Nachgiebigkeit des Trägers
  zwischen Auftreffpunkt und Lastende ist nicht gerechnet, das ist der ungünstige Fall eines
  Treffers genau über dem Lastende.
- Dazwischen parallel: die Zelle (linear, beide Richtungen), der Anschlag nach unten ab 95 % der
  Nennlast, der Anschlag nach oben ab FANG_OBEN des Bügels, die vier Fangbolzen ab FANG_UNTEN
  nach unten und FANG_OBEN nach oben (über den gedruckten Boden, weich).
- Ein Gegenstand trifft mit einer Kontaktfeder (nur Druck) auf die bewegten Teile.
- Keine Dämpfung. Füße, Druckteile und Kontakt nehmen in Wahrheit Energie heraus; ohne sie ist
  die Rechnung nach oben wie nach unten ungünstiger als das Gerät.

Ausgabe: Tabelle auf der Konsole und ausgabe/stoss.json.
"""
import argparse
import json
import math
import pathlib
import sys

from masse import FANG_OBEN, FANG_UNTEN, M, PLATTE_ARTEN, WZ

G = 9.81
HIER = pathlib.Path(__file__).resolve().parent
AUSGABE = HIER / "ausgabe"
BG = M["buegel"]

NENN = WZ["nennlast_kg"]
F_NENN = NENN * G
K_ZELLE = F_NENN / WZ["durchbiegung_nennlast"]        # 121 N/mm (L6D, 0,65 mm bei Nennlast)
X_UNTEN = WZ["durchbiegung_nennlast"] * WZ["ueberlast_anschlag_prozent"] / 100
X_OBEN = BG["fang_oben"]
SICHER = WZ["sichere_ueberlast_prozent"]               # 120 % YZC-1B; L6D und CP 8-3P1: 150 %

# Annahmen, geschätzt und nicht gemessen ------------------------------------------
# Fangbolzen: Dom auf Brücke im Fangbock, je etwa 250 N/mm im Boden, in Reihe mit dem Träger zwischen
# Fuß und Bolzen (etwa 150 N/mm). Zusammen vier Bolzen. Nach oben ab FANG_OBEN: Sie fangen nur noch
# Kippen und Abheben, nach oben hält der Bügel.
K_FANG = 4 * 1 / (1 / 250.0 + 1 / 150.0)
FANG_OBEN_BOLZEN = FANG_OBEN
# Füße: 3M Bumpon SJ5744, Polyurethan, Ø 19,1 x 4,1 mm. 3M nennt keine Federrate; mit E etwa 10 MPa:
# E A / h = 10 * 286 / 4,1 = 700 N/mm je Fuß.
K_FUSS = 700.0
# Massen: Gehäuse ohne bewegte Teile (Druckteile ohne Platte und Träger 405 g laut Slicer, Zelle ohne
# Lastende mit Zwischenlage 180 g, Platinen, Display, Akku, Lautsprecher, Schrauben 200 g, geschätzt),
# dazu der Bügel aus masse.toml.
M_GEHAEUSE_OHNE_BUEGEL = 0.785
M_TRAEGER = 0.210 + 0.040                               # Träger (Slicer), Lastende mit Aluplatte und Schrauben
M_PLATTE = {"petg": 0.121, "alu": 0.477, "stein": 1.130}   # gehaeuse/README.md, Gewichte
# Kontakt des Gegenstands mit der Platte: Mehlpaket weich (Papier und Mehl geben nach),
# Topf, Glas, Platte hart. 10 000 N/mm ist für die PETG-Platte zu steif und damit ungünstig.
K_WEICH, K_HART = 50.0, 10000.0
# Schraubenkontakt: flache Kuppe auf der Aluminiumzelle, 2 E* a (Stahl auf Aluminium, E* = 58 700 MPa).
E_STERN = 58700.0

# Lastfälle (docs/anforderungen.md, Überlast) ----------------------------------------
FAELLE = [
    # name, Text, Art, Werte
    ("mehl", "Mehlpaket 1 kg fällt aus 10 cm", "gegenstand", dict(m=1.0, h=0.10, k=K_WEICH)),
    ("topf", "Topf 3 kg hart abgesetzt, 0,3 m/s", "gegenstand", dict(m=3.0, v=0.30, k=K_HART)),
    ("glas", "Glas 0,5 kg fällt aus 5 cm", "gegenstand", dict(m=0.5, h=0.05, k=K_HART)),
    ("platte", "Platte achtlos aufgelegt, aus 2 cm", "platte", dict(h=0.02, k=K_HART)),
    ("absetzen", "Gerät hart abgesetzt, 2 cm frei", "absetzen", dict(h=0.02)),
    ("stuetzen", "Hand stützt sich auf, 300 N", "ruhend", dict(f=300.0)),
    ("tragen", "Gerät an der Platte getragen, 3 g", "ruhend", dict(f=None)),
]
# Nicht gefordert, nur zum Vergleich gerechnet
AUSSER = [
    ("hart_10cm", "1 kg hart aus 10 cm (Dose auf Stein)", "gegenstand", dict(m=1.0, h=0.10, k=K_HART)),
    ("absetzen_5cm", "Gerät aus 5 cm fallen gelassen", "absetzen", dict(h=0.05)),
]


# Steifigkeit des Bügels (Balkenformeln) --------------------------------------------

def traegheit_u(b, h, t):
    """Flächenmoment eines U (Steg unten b x t, zwei Schenkel t x (h - t)) um die waagrechte Schwerachse."""
    a_s, z_s = b * t, t / 2
    a_l, z_l = 2 * t * (h - t), t + (h - t) / 2
    z0 = (a_s * z_s + a_l * z_l) / (a_s + a_l)
    return (b * t ** 3 / 12 + a_s * (z_s - z0) ** 2) + (2 * t * (h - t) ** 3 / 12 + a_l * (z_l - z0) ** 2)


def x_einspannung():
    """Einspannung des Bügels: Mitte zwischen der Kante des festen Blocks und der Schraubenachse.

    Der Block liegt mit Vorspannung auf, deshalb beginnt die freie Länge etwas hinter seiner Kante.
    Gerechnet von der Kante wäre der Bügel 1,25-mal so steif, von der Schraubenachse 0,75-mal."""
    kante = WZ["mitte_x"] + WZ["laenge"] / 2 - WZ["block_laenge"]
    achse = WZ["mitte_x"] + WZ["lochabstand_laengs"] / 2
    return (kante + achse) / 2


def bauteil_k(werkstoff_e, b, h, t, schrauben, x_last, y_abstand, x_stufe, h_last):
    """Federrate vom Lastblock über Schraube(n) und Bügel bis zum festen Ende, N/mm.

    Der Bügel ist ein Kragträger ab x_einspannung(): bis x_stufe mit Schenkeln der Höhe h, von dort
    bis zur Schraube bei x_last mit Schenkeln der Höhe h_last (Steg allein bei h_last = t).
    Durchbiegung an der Schraube: F/(3E) * (c³/I_last + (L³ - c³)/I_u), c = x_stufe - x_last.
    schrauben: Anzahl der Anschlagschrauben (1 in der Mitte, 2 nahe den Schenkeln)."""
    L = x_einspannung() - x_last
    c = min(max(0.0, x_stufe - x_last), L)
    i_u = traegheit_u(b, h, t) if h > t else b * t ** 3 / 12
    i_last = traegheit_u(b, h_last, t) if h_last > t else b * t ** 3 / 12
    k_balken = 3 * werkstoff_e / (c ** 3 / i_last + (L ** 3 - c ** 3) / i_u)
    d = werkstoff_e * t ** 3 / (12 * (1 - 0.3 ** 2))
    if schrauben == 1:
        # Steg als langer, gelenkig gelagerter Streifen zwischen den Schenkeln, Einzellast in der Mitte:
        # w = 0,0169 F b² / D (Timoshenko, Theory of Plates and Shells, Tab. 23, b/a gegen unendlich)
        k_steg = d / (0.0169 * (b - t) ** 2)
    else:
        # Steg als Kragstreifen vom Beginn der Biegung bis zur Schraube, Breite unter 45° verteilt
        flach = b / 2 - t - BG["radius_innen"]
        a = max(flach - y_abstand, 1.0)
        breite = 2 * a + BG["anschlag_kuppe"]
        k_steg = 3 * werkstoff_e * breite * t ** 3 / 12 / a ** 3
    k_kontakt = 2 * E_STERN * BG["anschlag_kuppe"] / 2
    je_schraube = 1 / (1 / k_steg + 1 / k_kontakt)
    k = 1 / (1 / k_balken + 1 / (schrauben * je_schraube))
    return {"k": k, "k_balken": k_balken, "k_steg": k_steg, "k_kontakt": k_kontakt, "laenge": L,
            "stufe_bis_schraube": c, "i": i_u, "i_last": i_last}


def u_masse(b, h, t, dichte, x_stufe, h_last):
    """Masse des Bügels in kg: Steg über die ganze Länge, Schenkel in zwei Höhen."""
    steg = b * t * (BG["x_max"] - BG["x_min"])
    hoch = 2 * t * (h - t) * (BG["schenkel_x_max"] - x_stufe) if h > t else 0.0
    tief = 2 * t * (h_last - t) * (x_stufe - BG["x_min"]) if h_last > t else 0.0
    return (steg + hoch + tief) / 1000 * dichte / 1000


VARIANTEN = {
    "flach": dict(text="Aluplatte 4 mm des festen Endes unter das Lastende verlängert",
                  e=70000.0, b=40.0, h=4.0, t=4.0, schrauben=1, dichte=2.66, stufe=-62.0, h_last=4.0),
    "alu_u": dict(text="U-Profil Aluminium 40 x 25 x 3 (EN AW-6060), eine Schraube",
                  e=70000.0, b=40.0, h=25.0, t=3.0, schrauben=1, dichte=2.70, stufe=-62.0, h_last=25.0),
    "stahl_u25_1": dict(text="U-Profil Stahl 40 x 25 x 3, eine Schraube in der Mitte",
                        e=210000.0, b=40.0, h=25.0, t=3.0, schrauben=1, dichte=7.85, stufe=-62.0, h_last=25.0),
    "stahl_u25": dict(text="U-Profil Stahl 40 x 25 x 3, zwei Schrauben, Anschlag oben",
                      e=210000.0, b=40.0, h=25.0, t=3.0, schrauben=2, dichte=7.85, stufe=-62.0, h_last=25.0),
    "stahl_u40": dict(text="U-Profil Stahl 40 x 40 x 3, Lastende 27 mm, zwei Schrauben, Anschlag oben",
                      e=BG["e_modul"], b=BG["breite"], h=BG["schenkel"], t=BG["dicke"], schrauben=2,
                      dichte=BG["dichte"], stufe=BG["stufe_x"], h_last=BG["schenkel_last"]),
}
GEBAUT = "stahl_u40"


def anschlag(name):
    """Federraten nach unten und oben. Den Anschlag nach oben im Bügel haben die Varianten mit zwei
    Schrauben; die anderen fangen nach oben nur mit den Fangbolzen."""
    v = VARIANTEN[name]
    unten = bauteil_k(v["e"], v["b"], v["h"], v["t"], v["schrauben"], BG["anschlag_x"], abs(BG["anschlag_y"][0]),
                      v["stufe"], v["h_last"])
    oben = None
    if v["schrauben"] == 2:
        oben = bauteil_k(v["e"], v["b"], v["h"], v["t"], 2, WZ["mitte_x"] - WZ["lochabstand_laengs"] / 2,
                         WZ["lochabstand_paar"] / 2, v["stufe"], v["h_last"])
    return {"text": v["text"], "k_unten": unten["k"], "k_oben": oben["k"] if oben else None, "teile": unten,
            "masse_kg": u_masse(v["b"], v["h"], v["t"], v["dichte"], v["stufe"], v["h_last"])}


# Federn zwischen bewegten Teilen und Gehäuse ----------------------------------------

class Feder:
    def __init__(self, k_unten, k_oben, k_fuss=K_FUSS, m_gehaeuse=None):
        self.ku, self.ko, self.kf = k_unten, k_oben, 4 * k_fuss
        self.mg = m_gehaeuse

    def kraft(self, x):
        """Kraft von unten auf die bewegten Teile (N), x = Weg des Lastendes gegen das Gehäuse."""
        f = K_ZELLE * x
        if x > X_UNTEN:
            f += self.ku * (x - X_UNTEN)
        if x > FANG_UNTEN:
            f += K_FANG * (x - FANG_UNTEN)
        if self.ko is not None and x < -X_OBEN:
            f -= self.ko * (-X_OBEN - x)
        if x < -FANG_OBEN_BOLZEN:
            f -= K_FANG * (-FANG_OBEN_BOLZEN - x)
        return f


def lauf(feder, mb, v_alle=0.0, m=0.0, v_m=0.0, k_c=0.0, dauer=0.04, dt=4e-7):
    """Drei Massen: Gehäuse auf Füßen, bewegte Teile, Gegenstand. Liefert größten Weg nach unten und oben."""
    mg = feder.mg
    if v_alle:     # Gerät fällt: alles hat dieselbe Geschwindigkeit, Füße berühren gerade
        xg, xb = 0.0, mb * G / K_ZELLE
        vg = vb = v_alle * 1000
    else:          # Gerät steht in Ruhe
        xg = (mg + mb) * G / feder.kf
        xb = xg + mb * G / K_ZELLE
        vg = vb = 0.0
    xo, vo = xb, v_m * 1000
    hoch = tief = xb - xg
    t = 0.0
    while t < dauer:
        rel = xb - xg
        fz = feder.kraft(rel)
        ff = feder.kf * xg if xg > 0 else 0.0
        fc = k_c * (xo - xb) if (m and xo > xb) else 0.0
        vb += (mb * G - fz + fc) / mb * 1000 * dt
        vg += (mg * G + fz - ff) / mg * 1000 * dt
        xb += vb * dt
        xg += vg * dt
        if m:
            vo += (m * G - fc) / m * 1000 * dt
            xo += vo * dt
        rel = xb - xg
        if rel > tief:
            tief = rel
        if rel < hoch:
            hoch = rel
        t += dt
    return tief, hoch


def ruhend(feder, f_unten):
    """Ruhende Kraft auf die Zelle (N, nach unten positiv): Weg durch Halbierung."""
    lo, hi = -5.0, 5.0
    for _ in range(60):
        x = (lo + hi) / 2
        if feder.kraft(x) > f_unten:
            hi = x
        else:
            lo = x
    return lo


def prozent(x):
    return round(K_ZELLE * x / F_NENN * 100)


def fall(feder, art, typ, werte):
    mp = M_PLATTE[art] + M_TRAEGER
    if typ == "gegenstand":
        v = werte.get("v") or math.sqrt(2 * G * werte["h"])
        tief, hoch = lauf(feder, mp, m=werte["m"], v_m=v, k_c=werte["k"],
                          dauer=0.10 if werte["k"] < 1000 else 0.04)
    elif typ == "platte":
        tief, hoch = lauf(feder, M_TRAEGER, m=M_PLATTE[art], v_m=math.sqrt(2 * G * werte["h"]), k_c=werte["k"])
    elif typ == "absetzen":
        tief, hoch = lauf(feder, mp, v_alle=math.sqrt(2 * G * werte["h"]))
    else:
        if werte["f"] is None:                    # an der Platte hängt das Gehäuse, Ruck 3 g
            x = ruhend(feder, -3 * feder.mg * G)
        else:
            x = ruhend(feder, werte["f"] + mp * G)
        tief, hoch = max(x, 0.0), min(x, 0.0)
    return {"unten_prozent": prozent(tief), "oben_prozent": prozent(-hoch),
            "anschlag_unten_N": round(feder.ku * max(0.0, tief - X_UNTEN)),
            "anschlag_oben_N": round((feder.ko or K_FANG) * max(0.0, -hoch - X_OBEN))}


def tabelle(feder, faelle):
    erg = {}
    for name, text, typ, werte in faelle:
        erg[name] = {"text": text} | {art: fall(feder, art, typ, werte) for art in PLATTE_ARTEN}
    return erg


def metallhaube_mehr():
    """So viel kg wiegt das Gehäuse mit Metallhaube, Stirnteil und Resethalter mehr als mit der PETG-Haube."""
    verfahren = json.loads((AUSGABE / "pruefung-metallhaube-verfahren.json").read_text(encoding="utf-8"))
    gramm = {e["teil"]: e.get("gramm") or 0.0
             for e in json.loads((AUSGABE / "slicer.json").read_text(encoding="utf-8"))}
    return (verfahren["gewicht_g"] + gramm.get("stirnteil", 0.0) + gramm.get("resethalter", 0.0)
            - gramm["gehaeuse"]) / 1000


def feder_fuer(name, k_fuss=K_FUSS, elastomer=None, mehr=0.0):
    a = anschlag(name)
    ku, ko = a["k_unten"], a["k_oben"]
    if elastomer:
        ku = 1 / (1 / ku + 1 / elastomer)
    return Feder(ku, ko, k_fuss, M_GEHAEUSE_OHNE_BUEGEL + a["masse_kg"] + mehr), a


def zeigen(titel, erg):
    print(f"\n{titel}")
    print(f"{'Fall':44s}" + "".join(f"{a:>16s}" for a in PLATTE_ARTEN))
    for name, z in erg.items():
        zeile = "".join(f"{z[a]['unten_prozent']:>8d} /{z[a]['oben_prozent']:>5d} %" for a in PLATTE_ARTEN)
        print(f"{z['text']:44s}{zeile}")


def schlimmster(erg):
    return max(max(z[a]["unten_prozent"], z[a]["oben_prozent"]) for z in erg.values() for a in PLATTE_ARTEN)


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--vergleich", action="store_true", help="auch Bügelvarianten, Elastomer und weiche Füße")
    ap.add_argument("--selbsttest", action="store_true", help="Anschlag im gedruckten Boden: muss scheitern")
    ap.add_argument("--haube", default="petg", choices=["petg", "metall"])
    a = ap.parse_args()
    mehr = metallhaube_mehr() if a.haube == "metall" else 0.0

    if a.selbsttest:
        feder = Feder(250.0, None, K_FUSS, M_GEHAEUSE_OHNE_BUEGEL + mehr)
        info = {"text": "Selbsttest: Madenschraube im gedruckten Boden, 250 N/mm, ohne Anschlag oben"}
    else:
        feder, info = feder_fuer(GEBAUT, mehr=mehr)
    print(json.dumps({k: (round(v, 3) if isinstance(v, float) else v) for k, v in info.items() if k != "teile"},
                     ensure_ascii=False))
    if "teile" in info:
        print("Teilfedern:", {k: round(v) for k, v in info["teile"].items()})
    erg = tabelle(feder, FAELLE)
    zeigen(f"Last der Zelle in % der Nennlast, nach unten / nach oben (Grenze {SICHER} %)", erg)
    bericht = {"annahmen": {"k_zelle_N_mm": round(K_ZELLE, 1), "anschlag_unten_mm": round(X_UNTEN, 3),
                            "anschlag_oben_mm": X_OBEN, "k_anschlag_unten_N_mm": round(feder.ku),
                            "k_anschlag_oben_N_mm": round(feder.ko) if feder.ko else None,
                            "k_fangbolzen_N_mm": round(K_FANG), "fang_unten_mm": FANG_UNTEN,
                            "fang_oben_bolzen_mm": FANG_OBEN_BOLZEN, "k_fuss_N_mm": K_FUSS,
                            "m_gehaeuse_kg": round(feder.mg, 3), "m_traeger_kg": M_TRAEGER, "m_platte_kg": M_PLATTE,
                            "k_kontakt_weich_hart_N_mm": [K_WEICH, K_HART], "sichere_ueberlast_prozent": SICHER},
               "anschlag": {k: v for k, v in info.items() if k != "teile"}, "faelle": erg}
    ausser = tabelle(feder, AUSSER)
    zeigen("Nicht gefordert, zum Vergleich", ausser)
    bericht["nicht_gefordert"] = ausser

    if a.vergleich:
        vgl = {}
        for name in VARIANTEN:
            f, inf = feder_fuer(name)
            e = tabelle(f, FAELLE)
            vgl[name] = {"text": inf["text"], "k_unten_N_mm": round(inf["k_unten"]),
                         "masse_kg": round(inf["masse_kg"], 3), "schlimmster_prozent": schlimmster(e), "faelle": e}
            zeigen(f"{inf['text']}: {round(inf['k_unten'])} N/mm", e)
        f, _ = feder_fuer(GEBAUT, elastomer=2 * 2900.0)
        e = tabelle(f, FAELLE)
        vgl["elastomer"] = {"text": "wie gebaut, 0,5 mm PU 90 Shore A auf beiden Kuppen (je etwa 2900 N/mm)",
                            "k_unten_N_mm": round(f.ku), "schlimmster_prozent": schlimmster(e), "faelle": e}
        zeigen(vgl["elastomer"]["text"], e)
        for kf in (300.0, 150.0):
            f, _ = feder_fuer(GEBAUT, k_fuss=kf)
            e = tabelle(f, FAELLE[4:5])
            vgl[f"fuesse_{int(kf)}"] = {"text": f"wie gebaut, Füße {int(kf)} N/mm", "faelle": e}
            zeigen(vgl[f"fuesse_{int(kf)}"]["text"], e)
        for h in (0.01, 0.015):
            e = tabelle(feder, [("absetzen", f"Gerät abgesetzt, {h * 100:g} cm frei", "absetzen", dict(h=h))])
            vgl[f"absetzen_{h * 100:g}cm"] = {"faelle": e}
            zeigen(f"Absetzen aus {h * 100:g} cm", e)
        bericht["vergleich"] = vgl

    zuviel = [(z["text"], art, z[art]["unten_prozent"], z[art]["oben_prozent"]) for z in erg.values()
              for art in PLATTE_ARTEN if max(z[art]["unten_prozent"], z[art]["oben_prozent"]) >= SICHER]
    bericht["bestanden"] = not zuviel
    bericht["ueber_der_grenze"] = zuviel
    AUSGABE.mkdir(exist_ok=True)
    name = ("stoss-selbsttest" if a.selbsttest else "stoss") + ("-metall" if a.haube == "metall" else "") + ".json"
    (AUSGABE / name).write_text(json.dumps(bericht, indent=1, ensure_ascii=False), encoding="utf-8")
    if zuviel:
        print(f"\nFEHLER: Zelle bei {SICHER} % oder mehr:")
        for t, art, u, o in zuviel:
            print(f" - {t}, {art}: unten {u} %, oben {o} %")
        sys.exit(1)
    print(f"\nAlle Lastfälle unter {SICHER} %.")
