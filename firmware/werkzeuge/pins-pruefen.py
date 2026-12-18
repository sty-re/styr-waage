"""Vergleicht das Firmwareprofil der eigenen Platine mit ihrer Netzliste.

Jede Pinzeile in main/board/eigene_platine.c nennt ihr Netz:

    .dreh_b = 39, /* netz ENC_B */

Das Skript liest aus platine/styr-waage.net, an welchem GPIO des Moduls
U1 jedes Netz liegt, und meldet:

- ein Netz, das im Profil auf einem anderen GPIO steht als auf der Platine,
- ein Netz am Modul, das im Profil fehlt (außer denen in OHNE_FIRMWARE),
- einen Pin in .frei, an dem etwas angeschlossen ist.

    python firmware/werkzeuge/pins-pruefen.py [profil] [netzliste]

Läuft auch als ctest "pins". Exit-Code 1 bei einer Abweichung.
"""
import pathlib
import re
import sys

WURZEL = pathlib.Path(__file__).resolve().parents[2]

# Netze am Modul, die die Firmware nicht selbst bedient.
OHNE_FIRMWARE = {
    "TXD0", "RXD0",                          # Konsole, ESP-IDF
    "BOOT", "STRAP60", "IO37_PD",            # Strapping
    "EXT_SDA", "EXT_SCL",                    # Qwiic, noch ohne Firmware
}
# An der Stiftleiste der Rückplatine, unbestückt: dürfen in .frei stehen.
FREI_ERLAUBT = {"EXT_IO1", "EXT_IO2"}


def netz_name(roh):
    """/rechner/ENC_A -> ENC_A, LCD_B3_M (Modulseite der 22 Ohm) -> LCD_B3."""
    n = roh.rsplit("/", 1)[-1]
    return n[:-2] if n.endswith("_M") else n


def netzliste(pfad):
    """GPIO -> Netz am Modul U1. Offene Pins als None."""
    text = pathlib.Path(pfad).read_text(encoding="utf-8")
    netze = text[text.index("(nets"):]
    gpio = {}
    for m in re.finditer(r'\(net\s+\(code "\d+"\)\s+\(name "([^"]*)"\)(.*?)\n\t\t\)', netze, re.S):
        name, rumpf = m.groups()
        for k in re.finditer(r'\(ref "U1"\)\s+\(pin "\d+"\)\s+\(pinfunction "([^"]+)"\)', rumpf):
            f = k.group(1)
            t = re.fullmatch(r"IO(\d+)_\d+", f)
            nr = int(t.group(1)) if t else {"TX0": 58, "RX0": 59}.get(f.split("_")[0])
            if nr is not None:
                gpio[nr] = None if name.startswith("unconnected") else netz_name(name)
    if not gpio:
        sys.exit(f"{pfad}: kein Modul U1 gefunden")
    return gpio


def profil(pfad):
    """(Netz, GPIO) je Pinzeile und die Liste .frei."""
    text = pathlib.Path(pfad).read_text(encoding="utf-8")
    pins = [(n, int(g)) for g, n in re.findall(r"(-?\d+)\s*,\s*/\*\s*netz\s+(\w+)", text)]
    m = re.search(r"\.frei\s*=\s*\{([^}]*)\}", text)
    frei = [int(x) for x in re.findall(r"-?\d+", m.group(1)) if int(x) >= 0] if m else []
    if not pins:
        sys.exit(f"{pfad}: keine Zeile mit /* netz ... */")
    return pins, frei


def pruefen(profil_pfad, netz_pfad):
    platine = netzliste(netz_pfad)
    netz_zu_gpio = {n: g for g, n in platine.items() if n is not None}
    pins, frei = profil(profil_pfad)
    fehler = []

    gesehen = set()
    for netz, g in pins:
        gesehen.add(netz)
        soll = netz_zu_gpio.get(netz)
        if soll is None:
            fehler.append(f"{netz}: im Profil GPIO{g}, auf der Platine nicht am Modul")
        elif soll != g:
            fehler.append(f"{netz}: im Profil GPIO{g}, auf der Platine GPIO{soll}")

    for netz, g in sorted(netz_zu_gpio.items(), key=lambda x: x[1]):
        if netz in gesehen or netz in OHNE_FIRMWARE or g in frei:
            continue
        fehler.append(f"{netz} (GPIO{g}): auf der Platine angeschlossen, im Profil fehlt es")

    for g in frei:
        netz = platine.get(g)
        if netz is not None and netz not in FREI_ERLAUBT:
            fehler.append(f"GPIO{g} steht in .frei, auf der Platine hängt {netz} daran")

    return fehler, len(pins)


def main():
    profil_pfad = sys.argv[1] if len(sys.argv) > 1 else WURZEL / "firmware/main/board/eigene_platine.c"
    netz_pfad = sys.argv[2] if len(sys.argv) > 2 else WURZEL / "platine/styr-waage.net"
    fehler, n = pruefen(profil_pfad, netz_pfad)
    for f in fehler:
        print(f)
    if fehler:
        print(f"{len(fehler)} Abweichung(en) zwischen Profil und Netzliste")
        sys.exit(1)
    print(f"{n} Pins stimmen mit der Netzliste überein")


if __name__ == "__main__":
    main()
