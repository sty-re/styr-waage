#!/usr/bin/env python3
"""Erzeugt die LVGL-Schriften der Waage aus Nunito (SIL OFL 1.1).

    python firmware/werkzeuge/schriften.py

Die Quelldateien kommen in den von git ignorierten Ordner .werkzeug/ im
Repo: Nunito von fontsource über jsDelivr, die Symbole (Font Awesome 5)
aus der LVGL-Kopie in .werkzeug/lvgl. lv_font_conv läuft aus
.werkzeug/node, sonst über npx.

Ausgabe: firmware/oberflaeche/schriften/styr_*.c, je Größe eine Datei.
"""
import os
import shutil
import subprocess
import sys
import urllib.request
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
WERKZEUG = REPO / ".werkzeug"
QUELLE = WERKZEUG / "schrift"
ZIEL = REPO / "firmware" / "oberflaeche" / "schriften"
LVGL = WERKZEUG / "lvgl"

NUNITO_URL = "https://cdn.jsdelivr.net/npm/@fontsource/nunito@5.1.0/files/nunito-latin-{w}-normal.woff"
AWESOME = LVGL / "scripts" / "generators" / "built_in_font" / "FontAwesome5-Solid+Brands+Regular.woff"

LATEIN = "0x20-0x7E,0xA0-0xFF,0x2013,0x201C,0x201E,0x2022,0x2026,0x2212,0x20AC"
ZIFFERN = "0x20,0x25,0x2C-0x2E,0x30-0x3A,0x2212"
# "voll" auf der Ladeanzeige, so groß wie die Zahl.
ZIFFERN_VOLL = ZIFFERN + ",0x6C,0x6F,0x76"
# Die große Zahl (Gestaltung "Füllstand"): nur Ziffern, Komma, Doppelpunkt
# und Minus, damit die beiden großen Schnitte klein bleiben.
ZAHL = "0x2C,0x30-0x3A,0x2212"
# Einheiten neben der großen Zahl: g, kg, ml, oz, Stk, %.
EINHEIT = "0x20,0x25,0x53,0x67,0x6B,0x6C,0x6D,0x6F,0x74,0x7A"
# Einheitlicher Symbolsatz aus Font Awesome 5 Solid (LVGL):
# Liste, Häkchen, Schließen, Zahnrad, Neu laden, Stumm, Lautstärke,
# Bild (Entdecken), Abspielen, Pause, Stopp, Pfeile, Plus, Minus, Warnung,
# Hoch, Runter, Hochladen, Menü, Blitz, Glocke (Timer), WLAN, Akku in fünf
# Stufen, Papierkorb, Rücktaste.
SYMBOLE = (
    "0xF00B,0xF00C,0xF00D,0xF013,0xF021,0xF026,0xF028,0xF03E,0xF04B,0xF04C,0xF04D,"
    "0xF053,0xF054,0xF067,0xF068,0xF071,0xF077,0xF078,0xF093,"
    "0xF0C9,0xF0E7,0xF0F3,0xF1EB,0xF240-0xF244,0xF2ED,0xF55A"
)

SCHRIFTEN = [
    # Name, Schnitt, Größe, Zeichen, mit Symbolen
    # Gestaltung "Füllstand" (stil.h): Zahl, Überlauf der Zahl, Einheit,
    # Titel im Kopf, Zeilen und Zweitgröße der Titel.
    ("styr_zahl_252", 800, 252, ZAHL, False),
    ("styr_zahl_184", 800, 184, ZAHL, False),
    ("styr_einheit_60", 500, 60, EINHEIT, False),
    ("styr_titel_56", 700, 56, LATEIN, False),
    ("styr_zeile_44", 500, 44, LATEIN, False),
    ("styr_zeile_44_fett", 700, 44, LATEIN, False),
    # Bisherige Schnitte, bis alle Seiten umgestellt sind.
    ("styr_zahl_200", 600, 200, ZIFFERN_VOLL, False),
    ("styr_zahl_112", 600, 112, ZIFFERN, False),
    ("styr_titel_48", 600, 48, LATEIN, False),
    ("styr_text_36", 400, 36, LATEIN, False),
    ("styr_aktion_34", 600, 34, LATEIN, True),
    ("styr_klein_28", 400, 28, LATEIN, True),
]


def quelle(schnitt: int) -> Path:
    datei = QUELLE / f"nunito-{schnitt}.woff"
    if not datei.exists():
        QUELLE.mkdir(parents=True, exist_ok=True)
        print(f"lade Nunito {schnitt}")
        urllib.request.urlretrieve(NUNITO_URL.format(w=schnitt), datei)
    return datei


def umwandler() -> list[str]:
    lokal = WERKZEUG / "node" / "node_modules" / ".bin" / ("lv_font_conv.cmd" if os.name == "nt" else "lv_font_conv")
    if lokal.exists():
        return [str(lokal)]
    npx = shutil.which("npx")
    if not npx:
        sys.exit("lv_font_conv fehlt: npm install --prefix .werkzeug/node lv_font_conv@1.5.3")
    return [npx, "--yes", "lv_font_conv@1.5.3"]


def main() -> None:
    if not AWESOME.exists():
        sys.exit(f"Font Awesome fehlt: {AWESOME} (LVGL nach .werkzeug/lvgl holen, siehe firmware/README.md)")
    ZIEL.mkdir(parents=True, exist_ok=True)
    conv = umwandler()
    for name, schnitt, groesse, zeichen, symbole in SCHRIFTEN:
        befehl = conv + [
            "--bpp", "4", "--size", str(groesse), "--no-compress", "--format", "lvgl",
            "--font", str(quelle(schnitt)), "-r", zeichen,
        ]
        if symbole:
            befehl += ["--font", str(AWESOME), "-r", SYMBOLE]
        befehl += ["--lv-font-name", name, "-o", str(ZIEL / f"{name}.c")]
        print(name)
        subprocess.run(befehl, check=True, shell=os.name == "nt")
        # Im Kopf der Datei stehen die Aufrufzeile mit lokalen Pfaden; nur
        # die Dateinamen bleiben.
        datei = ZIEL / f"{name}.c"
        text = datei.read_text(encoding="utf-8")
        for pfad in (QUELLE, AWESOME.parent, ZIEL):
            text = text.replace(str(pfad) + os.sep, "").replace(str(pfad) + "/", "")
        with open(datei, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)


if __name__ == "__main__":
    main()
