"""Schneidet jedes Druckteil mit PrusaSlicer (Kommandozeile) und liest Druckzeit und Filament.

python slicen.py
Erwartet PrusaSlicer unter .werkzeug/prusaslicer/ im Repo (tragbare ZIP-Fassung).
G-Code landet in ausgabe/slicer/ (nicht eingecheckt), die Tabelle in ausgabe/slicer.json.
"""
import json
import pathlib
import re
import subprocess

HIER = pathlib.Path(__file__).resolve().parent
SLICER = next((HIER.parent / ".werkzeug" / "prusaslicer").glob("*/prusa-slicer-console.exe"))
AUSGABE = HIER / "ausgabe"
ZIEL = AUSGABE / "slicer"

GEMEINSAM = [
    "--nozzle-diameter", "0.4", "--filament-diameter", "1.75", "--filament-type", "PETG",
    "--filament-density", "1.27", "--temperature", "240", "--first-layer-temperature", "235",
    "--bed-temperature", "85", "--first-layer-bed-temperature", "85",
    "--layer-height", "0.2", "--first-layer-height", "0.2", "--perimeters", "3",
    "--top-solid-layers", "5", "--bottom-solid-layers", "4", "--fill-pattern", "gyroid",
    "--no-support-material", "--bed-shape", "0x0,300x0,300x300,0x300", "--max-print-height", "300",
    "--center", "150,150", "--gcode-flavor", "marlin2",
]
FUELLUNG = {"platte": "40%", "traeger": "25%", "drehknopf": "30%"}


def schneiden(datei):
    name = datei.stem
    aus = ZIEL / f"{name}.gcode"
    befehl = [str(SLICER), "--export-gcode", "--output", str(aus), *GEMEINSAM,
              "--fill-density", FUELLUNG.get(name.split("-")[0], "20%"), str(datei)]
    r = subprocess.run(befehl, capture_output=True, text=True)
    if r.returncode != 0 or not aus.exists():
        return {"teil": name, "fehler": (r.stdout + r.stderr)[-400:]}
    text = aus.read_text(errors="ignore")
    zeit = re.search(r"estimated printing time \(normal mode\) = (.+)", text)
    gramm = re.search(r"filament used \[g\] = ([\d.]+)", text)
    meter = re.search(r"filament used \[mm\] = ([\d.]+)", text)
    return {"teil": name, "zeit": zeit.group(1).strip() if zeit else None,
            "gramm": float(gramm.group(1)) if gramm else None,
            "meter": round(float(meter.group(1)) / 1000, 2) if meter else None}


if __name__ == "__main__":
    ZIEL.mkdir(parents=True, exist_ok=True)
    erg = [schneiden(d) for d in sorted(AUSGABE.glob("*.3mf"))]
    (AUSGABE / "slicer.json").write_text(json.dumps(erg, indent=1, ensure_ascii=False), encoding="utf-8")
    for e in erg:
        print(e)
