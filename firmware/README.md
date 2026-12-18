# Firmware der Styr-Waage

| Ordner | Inhalt |
|---|---|
| `kern/` | Filter, Tara, Nullpunkt, Abgleich, Protokoll zu Styr, Vertrauen in die CA, Ablauf des Geräts. C11, ohne ESP-IDF, mit Tests |
| `oberflaeche/` | Seiten in LVGL 9.6, 800 × 480, Schrift Nunito (`schriften/OFL.txt`) mit Symbolen aus Font Awesome 5 (SIL OFL 1.1, über LVGL) |
| `oberflaeche/simulator/` | zeichnet jede Seite als PNG nach `bilder/` |
| `main/`, `components/` | ESP-IDF-Projekt für den ESP32-S31: Wandler CS1237, Panel, Touch, Drehgeber, Akku, WLAN, Styr, NVS, OTA, Schlafen, Messprogramm |
| `main/board/` | je Platine eine Datei: eigene Platine, Testboard Waveshare ESP32-S31-Touch-LCD-4.3C |
| `werkzeuge/` | `schriften.py` (Schriften erzeugen), `messen.py` (Messläufe auswerten), `esp-bauen.sh` (ESP-IDF in Docker) |

## Kern und Oberfläche auf dem PC

Braucht CMake und einen C-Compiler (Visual Studio Build Tools, gcc oder clang). LVGL liegt nicht im Repo:

```sh
git clone --depth 1 --branch v9.6.1 https://github.com/lvgl/lvgl.git .werkzeug/lvgl
cmake -S firmware/pc -B firmware/pc/build
cmake --build firmware/pc/build --config Release
ctest --test-dir firmware/pc/build -C Release --output-on-failure
```

Bilder aller Seiten nach `firmware/bilder/`:

```sh
firmware/pc/build/simulator/Release/simulator      # unter Windows: simulator.exe
```

Ohne LVGL nur die Tests: `cmake -S firmware/pc -B firmware/pc/build -DSTYR_SIMULATOR=OFF`.

Schriften neu erzeugen (lädt Nunito, braucht Node.js): `python firmware/werkzeuge/schriften.py`.

## Gerät

ESP-IDF v6.1.1, Ziel `esp32s31`. Mit Docker, ohne lokales ESP-IDF:

```sh
cd firmware
sh werkzeuge/esp-bauen.sh testboard      # oder: platine, messen
```

Mit lokalem ESP-IDF:

```sh
cd firmware
idf.py -B build-testboard -D SDKCONFIG=build-testboard/sdkconfig \
  -D SDKCONFIG_DEFAULTS="sdkconfig.defaults;sdkconfig.testboard" set-target esp32s31 build
idf.py -B build-testboard -p COM5 flash monitor
```

`sdkconfig.platine` schaltet die NVS-Verschlüsselung ein. Beim ersten Start brennt die Firmware dafür einen Schlüssel in ein eFuse, das lässt sich nicht zurücknehmen. Auf dem Testboard bleibt sie aus.

## Messen am Testboard

Die Fassung `messen` gibt jede Messung als CSV auf der seriellen Schnittstelle aus. Kurz drücken setzt eine Marke, lang drücken Tara.

1. 60 s Ruhe mit leerer Platte, dann drücken.
2. Einige Sekunden leer, drücken. 1 kg in die Mitte, drücken. Dann an die vier Ecken, 60 mm neben der Mitte, nach jeder Ecke drücken.
3. Mehrmals auflegen und abnehmen, je mindestens 3 s liegen lassen.
4. Für die Drift ein eigener Lauf über eine Stunde, ohne Marken.

```sh
idf.py -B build-messen -p COM5 flash monitor | tee lauf.csv
python firmware/werkzeuge/messen.py lauf.csv --gewicht 1000 --aus ergebnis.md
```

Die Tabelle nennt Rauschen (Spitze zu Spitze und Standardabweichung, roh und nach dem Filter), Eckenlast, Einschwingzeit und Drift, jeweils mit der Forderung aus `docs/anforderungen.md`.
