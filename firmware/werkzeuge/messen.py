#!/usr/bin/env python3
"""Wertet die CSV des Messprogramms aus (firmware/main/messprogramm.c).

Aufnehmen, am Testboard mit der Fassung "messen" (README.md):

    python -m serial.tools.miniterm COM5 115200 > lauf.csv     oder
    idf.py -p COM5 monitor | tee lauf.csv

Auswerten:

    python firmware/werkzeuge/messen.py lauf.csv
    python firmware/werkzeuge/messen.py lauf.csv --gewicht 1000 --aus ergebnis.md

Die Marken (kurzer Druck auf den Knopf) teilen den Lauf in Abschnitte:

    Marke 0   Ruhe, Platte leer, mindestens 60 s      -> Rauschen
    Marke 1   leer, einige Sekunden                    -> Bezug für Eckenlast
    Marke 2   Gewicht in der Mitte                     -> Abgleich, Eckenlast
    Marke 3-6 Gewicht an den vier Ecken, 60 mm neben der Mitte
    danach    beliebig: Auflegen und Abnehmen          -> Einschwingen

Ein Lauf ohne Marken über eine Stunde mit ruhender Last ergibt die
Drift. Jede Auswertung rechnet nur, wofür der Lauf Daten hat.

Gramm: aus dem Faktor im Kopf der Datei (Abgleich im NVS), sonst aus
--faktor, sonst aus --gewicht mit den Marken 1 und 2.
"""
import argparse
import math
import statistics
import sys
from dataclasses import dataclass, field


@dataclass
class Lauf:
    takt_hz: float = 40.0
    faktor: float = 0.0
    ms: list = field(default_factory=list)
    roh: list = field(default_factory=list)
    gramm: list = field(default_factory=list)
    stabil: list = field(default_factory=list)
    marke: list = field(default_factory=list)


def lesen(pfad: str) -> Lauf:
    lauf = Lauf()
    with open(pfad, encoding="utf-8", errors="replace") as f:
        for zeile in f:
            zeile = zeile.strip()
            if zeile.startswith("#"):
                teile = zeile[1:].strip().split("=", 1)
                if len(teile) == 2:
                    schluessel, wert = teile[0].strip(), teile[1].split()[0]
                    if schluessel == "takt_hz":
                        lauf.takt_hz = float(wert)
                    elif schluessel == "faktor":
                        lauf.faktor = float(wert)
                continue
            felder = zeile.split(",")
            if len(felder) != 5 or not felder[0].isdigit():
                continue  # Kopfzeile, Meldungen des Systems
            try:
                lauf.ms.append(int(felder[0]))
                lauf.roh.append(int(felder[1]))
                lauf.gramm.append(float(felder[2]))
                lauf.stabil.append(felder[3] == "1")
                lauf.marke.append(int(felder[4]))
            except ValueError:
                continue
    if not lauf.ms:
        sys.exit(f"{pfad}: keine Messzeilen gefunden")
    return lauf


def abschnitt(lauf: Lauf, marke: int) -> range:
    idx = [i for i, m in enumerate(lauf.marke) if m == marke]
    return range(idx[0], idx[-1] + 1) if idx else range(0)


def ruhiger_mittelwert(werte: list, takt: float, sekunden: float = 3.0) -> float:
    """Mittel über die letzten Sekunden eines Abschnitts (dann liegt das Gewicht ruhig)."""
    n = max(1, int(sekunden * takt))
    return statistics.fmean(werte[-n:])


def spitze(werte: list) -> float:
    return max(werte) - min(werte)


@dataclass
class Zeile:
    groesse: str
    wert: str
    forderung: str
    ok: bool | None


def rauschen(lauf: Lauf, f: float) -> list:
    r = abschnitt(lauf, 0)
    if len(r) < 10 * lauf.takt_hz:
        return []
    # Die ersten 5 s gehören zum Einschwingen nach dem Start.
    start = r.start + int(5 * lauf.takt_hz)
    roh_g = [(lauf.roh[i] - lauf.roh[start]) * f for i in range(start, r.stop)]
    anz = [lauf.gramm[i] for i in range(start, r.stop)]
    dauer = (lauf.ms[r.stop - 1] - lauf.ms[start]) / 1000
    pp_roh, sd_roh = spitze(roh_g), statistics.pstdev(roh_g)
    pp_anz, sd_anz = spitze(anz), statistics.pstdev(anz)
    zahlen = {round(g) for g in anz}
    return [
        Zeile(f"Rauschen roh, Sp-Sp über {dauer:.0f} s", f"{pp_roh:.2f} g", "", None),
        Zeile("Rauschen roh, Standardabweichung", f"{sd_roh:.3f} g", "", None),
        Zeile("Rauschen nach Filter, Sp-Sp", f"{pp_anz:.2f} g", "höchstens 0,3 g", pp_anz <= 0.3),
        Zeile("Rauschen nach Filter, Standardabweichung", f"{sd_anz:.3f} g", "", None),
        Zeile("Verschiedene Zahlen in Ruhe", str(len(zahlen)), "1", len(zahlen) == 1),
    ]


def drift(lauf: Lauf, f: float) -> list:
    dauer_s = (lauf.ms[-1] - lauf.ms[0]) / 1000
    if dauer_s < 50 * 60:
        return []
    # Mittel je 10 s, damit das Rauschen die Drift nicht überdeckt.
    n = max(1, int(10 * lauf.takt_hz))
    mittel = [statistics.fmean(lauf.roh[i:i + n]) * f for i in range(0, len(lauf.roh) - n + 1, n)]
    zeiten = [lauf.ms[i] / 3_600_000 for i in range(0, len(lauf.roh) - n + 1, n)]
    steigung = statistics.linear_regression(zeiten, mittel).slope if len(mittel) > 2 else 0.0
    spanne = spitze(mittel)
    return [
        Zeile(f"Drift roh über {dauer_s / 3600:.1f} h, größte Spanne der 10-s-Mittel", f"{spanne:.2f} g", "", None),
        Zeile("Drift roh, Steigung", f"{steigung:+.2f} g/h", "", None),
    ]


def eckenlast(lauf: Lauf, f: float, gewicht: float | None) -> list:
    leer, mitte = abschnitt(lauf, 1), abschnitt(lauf, 2)
    ecken = [abschnitt(lauf, m) for m in (3, 4, 5, 6)]
    if not leer or not mitte or not all(ecken):
        return []
    roh = lambda r: ruhiger_mittelwert(lauf.roh[r.start:r.stop], lauf.takt_hz)
    null = roh(leer)
    m = (roh(mitte) - null) * f
    abw = [((roh(e) - null) * f) - m for e in ecken]
    zeilen = [Zeile("Gewicht in der Mitte", f"{m:.1f} g", f"{gewicht:.0f} g" if gewicht else "", None)]
    for k, a in enumerate(abw, start=1):
        zeilen.append(Zeile(f"Ecke {k} gegen Mitte", f"{a:+.1f} g", "", None))
    groesste = max(abs(a) for a in abw)
    zeilen.append(Zeile("Eckenlast, größte Abweichung", f"{groesste:.1f} g", "höchstens 2 g bei 1 kg", groesste <= 2.0))
    return zeilen


def einschwingen(lauf: Lauf) -> list:
    """Laständerungen in der Anzeige finden und messen, wann sie stehen."""
    t = lauf.takt_hz
    g = lauf.gramm
    ergebnisse = []
    i = int(t)
    while i < len(g) - int(3 * t):
        if abs(g[i] - g[i - int(t / 4)]) < 20:
            i += 1
            continue
        # Ende der Änderung: ab hier bewegt sich die Anzeige je 50 ms um
        # höchstens 2 g, und der Endwert ist das Mittel 2 bis 3 s danach.
        ende = i
        schritt = max(1, int(0.05 * t))
        while ende + schritt < len(g) and abs(g[ende + schritt] - g[ende]) > 2:
            ende += schritt
        if ende + int(3 * t) >= len(g):
            break
        # Kam innerhalb von 3 s schon die nächste Änderung, taugt der
        # Abschnitt nicht: Endwert unbekannt.
        danach = g[ende + int(0.5 * t):ende + int(3 * t)]
        if spitze(danach) > 5:
            i = ende + int(0.5 * t)
            continue
        endwert = statistics.fmean(g[ende + int(2 * t):ende + int(3 * t)])
        letzte = ende
        for k in range(ende, ende + int(2 * t)):
            if abs(g[k] - endwert) > 1:
                letzte = k + 1
        ergebnisse.append((lauf.ms[letzte] - lauf.ms[ende]) / 1000)
        i = ende + int(3 * t)
    if not ergebnisse:
        return []
    groesste = max(ergebnisse)
    return [
        Zeile(f"Einschwingen, {len(ergebnisse)} Laständerungen, größte Zeit bis ±1 g", f"{groesste * 1000:.0f} ms",
              "höchstens 500 ms", groesste <= 0.5),
        Zeile("Einschwingen, Mittel", f"{statistics.fmean(ergebnisse) * 1000:.0f} ms", "", None),
    ]


def tabelle(zeilen: list, quelle: str, lauf: Lauf, f: float) -> str:
    dauer = (lauf.ms[-1] - lauf.ms[0]) / 1000
    kopf = [
        f"Messlauf `{quelle}`: {len(lauf.ms)} Messungen, {dauer / 60:.1f} min, {lauf.takt_hz:.0f} Hz, "
        f"{f * 1000:.4f} mg je Zählschritt.",
        "",
        "| Größe | Wert | Forderung | erfüllt |",
        "|---|---|---|---|",
    ]
    for z in zeilen:
        ok = "" if z.ok is None else ("ja" if z.ok else "**nein**")
        kopf.append(f"| {z.groesse} | {z.wert} | {z.forderung} | {ok} |")
    return "\n".join(kopf) + "\n"


def main() -> None:
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("datei")
    p.add_argument("--faktor", type=float, help="Gramm je Zählschritt, falls der Kopf keinen hat")
    p.add_argument("--gewicht", type=float, help="bekanntes Gewicht in g (Marke 2) für Faktor und Eckenlast")
    p.add_argument("--aus", help="Tabelle zusätzlich in diese Datei (Markdown)")
    a = p.parse_args()

    lauf = lesen(a.datei)
    f = a.faktor or lauf.faktor
    if not f and a.gewicht:
        leer, mitte = abschnitt(lauf, 1), abschnitt(lauf, 2)
        if leer and mitte:
            d = ruhiger_mittelwert(lauf.roh[mitte.start:mitte.stop], lauf.takt_hz) - ruhiger_mittelwert(
                lauf.roh[leer.start:leer.stop], lauf.takt_hz)
            f = a.gewicht / d if d else 0.0
    if not f:
        sys.exit("Ohne Faktor keine Gramm: abgleichen, --faktor angeben oder --gewicht mit den Marken 1 und 2")

    zeilen = rauschen(lauf, f) + drift(lauf, f) + eckenlast(lauf, f, a.gewicht) + einschwingen(lauf)
    if not zeilen:
        sys.exit("Der Lauf hat für keine Auswertung genug Daten (siehe Hilfe: Marken)")
    text = tabelle(zeilen, a.datei, lauf, f)
    print(text)
    if a.aus:
        with open(a.aus, "w", encoding="utf-8") as datei:
            datei.write(text)


if __name__ == "__main__":
    main()
