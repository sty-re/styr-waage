"""Vorläufige Stückliste der Styr-Waage mit Kosten je bestückter Platine.

  python werkzeuge/stueckliste.py [--neu]

Liest die Teile-Datensätze aus fab/jlc_parts/<LCSC>.json (mit --neu oder wenn einer fehlt frisch von der
JLCPCB-API) und rechnet für 2 und 100 Platinen: gekaufte Menge = aufrunden(Platinen x Menge x 1,1), Preis
aus der Preisstaffel für diese Menge, dazu 3,09 $ je Extended-Teiletyp (Basic und Preferred frei).
Gebühr laut references/jlcpcb.md des pcb-Skills, gelesen 2026-12. Druckt eine Markdown-Tabelle.
"""
import argparse
import json
import math
import os
import sys

sys.stdout.reconfigure(encoding="utf-8")
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "scripts", "checks"))
import jlc_parts  # noqa: E402

GEBUEHR_EXTENDED = 3.09
CACHE = os.path.join(os.getcwd(), "fab", "jlc_parts")

# (Gruppe, Funktion, LCSC, Menge je Platine)
TEILE = [
    ("modul", "Rechner ESP32-S3-WROOM-1-N16R8 (nur Standard-Bestückung)", "C2913202", 1),
    ("kern", "Wandler CS1237", "C77801", 1),
    ("kern", "3,3 V und Analog-LDO RT9080-33", "C841192", 2),
    ("kern", "Lader TP4056, 500 mA", "C16581", 1),
    ("kern", "Akkuschutz XB5353A", "C80628", 1),
    ("kern", "USB-C 16-polig", "C165948", 1),
    ("kern", "ESD SRV05-4A (D+, D-, CC1, CC2)", "C20615829", 1),
    ("kern", "JST PH 4-polig Wiegezelle", "C160354", 1),
    ("kern", "JST PH 2-polig Akku", "C160352", 1),
    ("kern", "P-FET AO3401A (Lastteilung, Ein/Aus, Brücke, Akkuteiler)", "C15127", 4),
    ("kern", "N-FET 2N7002 (Akkuteiler)", "C8545", 1),
    ("kern", "Schottky SS210 (USB nach SYS)", "C14996", 1),
    ("kern", "Diode 1N4148WS (Ein/Aus)", "C2128", 3),
    ("kern", "Taster BOOT/RESET TS-1187A", "C318884", 2),
    ("kern", "LED rot (lädt)", "C2286", 1),
    ("kern", "LED grün (voll)", "C2297", 1),
    ("kern", "R 5,1 k (CC)", "C25905", 2),
    ("kern", "R 2,2 k (PROG, 500 mA)", "C25879", 1),
    ("kern", "R 1 M", "C26083", 6),
    ("kern", "R 100 k", "C25741", 5),
    ("kern", "R 10 k", "C25744", 5),
    ("kern", "R 3,3 k (Tasterstrom)", "C25890", 1),
    ("kern", "R 4,7 k (LEDs)", "C25900", 2),
    ("kern", "C 100 nF 0402", "C1525", 12),
    ("kern", "C 1 uF 0402", "C52923", 4),
    ("kern", "C 10 uF 0805", "C15850", 5),
    ("kern", "C 22 uF 0805", "C45783", 2),
    ("drehgeber", "Drehgeber Alps EC11J SMD (falls bestückt statt EC12D)", "C209762", 1),
    ("licht", "LED-Treiber TPS61169 (2 x 8 LEDs, 40 mA)", "C71045", 1),
    ("licht", "Spule 4,7 uH", "C48427", 1),
    ("licht", "Schottky SS210 (Boost)", "C14996", 1),
    ("licht", "C 1 uF 50 V 0805", "C28323", 1),
]


def datensatz(code, neu):
    p = os.path.join(CACHE, code + ".json")
    if neu or not os.path.exists(p):
        it = jlc_parts.query(code)
        os.makedirs(CACHE, exist_ok=True)
        json.dump(it, open(p, "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    return json.load(open(p, encoding="utf-8"))


def preis(it, n):
    ps = it.get("componentPrices") or []
    for p in ps:
        if p["startNumber"] <= n and (p["endNumber"] == -1 or n <= p["endNumber"]):
            return p["productPrice"]
    return ps[0]["productPrice"] if ps else 0.0


def klasse(it):
    k = it.get("componentLibraryType")
    return "Preferred" if k == "expand" and it.get("preferredComponentFlag") else ("Basic" if k == "base" else "Extended")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--neu", action="store_true")
    a = ap.parse_args()
    summen = {}
    print("| Funktion | LCSC | Klasse | Bestand | Menge | $/Platine bei 2 | $/Platine bei 100 |")
    print("|---|---|---|---|---|---|---|")
    gezahlt = set()
    for gruppe, name, code, q in TEILE:
        it = datensatz(code, a.neu)
        kl = klasse(it)
        zeile = []
        for n in (2, 100):
            kauf = math.ceil(n * q * 1.1)
            teile = preis(it, kauf) * kauf
            fee = GEBUEHR_EXTENDED if kl == "Extended" and (gruppe, code) not in gezahlt else 0.0
            je = (teile + fee) / n
            zeile.append(je)
            s = summen.setdefault(gruppe, {2: 0.0, 100: 0.0})
            s[n] += je
        if kl == "Extended":
            gezahlt.add((gruppe, code))
        print("| %s | %s | %s | %s | %d | %.2f | %.2f |" % (name, code, kl, it.get("stockCount"), q, zeile[0], zeile[1]))
    print()
    for g, s in summen.items():
        print("Summe %-10s 2 Platinen: %.2f $ je Platine   100 Platinen: %.2f $ je Platine" % (g, s[2], s[100]))


if __name__ == "__main__":
    main()
