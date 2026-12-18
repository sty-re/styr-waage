# Firmware der Styr-Waage

| Ordner | Inhalt |
|---|---|
| `kern/` | Filter, Tara, Nullpunkt, Abgleich, Protokoll zu Styr, Vertrauen in die CA, Ablauf des Geräts. C11, ohne ESP-IDF, mit Tests |
| `oberflaeche/` | Seiten in LVGL 9.6, 800 × 480, Schrift Nunito (`schriften/OFL.txt`) mit Symbolen aus Font Awesome 5 (SIL OFL 1.1, über LVGL) |
| `oberflaeche/simulator/` | zeichnet jede Seite als PNG nach `bilder/` |
| `main/`, `components/` | ESP-IDF-Projekt für den ESP32-S31: Wandler CS1237, Panel, Touch, Drehgeber, Akku, WLAN, Styr, NVS, OTA, Schlafen, Messprogramm |
| `main/board/` | je Platine eine Datei: eigene Platine, Testboard Waveshare ESP32-S31-Touch-LCD-4.3C |
| `werkzeuge/` | `schriften.py` (Schriften erzeugen), `messen.py` (Messläufe auswerten), `esp-bauen.sh` (ESP-IDF in Docker), `pins-pruefen.py` (Pins gegen die Netzliste) |

## Kern und Oberfläche auf dem PC

Braucht CMake und einen C-Compiler (Visual Studio Build Tools, gcc oder clang). LVGL liegt nicht im Repo:

```sh
git clone --depth 1 --branch v9.6.1 https://github.com/lvgl/lvgl.git .werkzeug/lvgl
cmake -S firmware/pc -B firmware/pc/build
cmake --build firmware/pc/build --config Release
ctest --test-dir firmware/pc/build -C Release --output-on-failure
```

Der Download einer neuen Fassung läuft dabei als ctest `ota_http` gegen einen Testserver (`werkzeuge/ota-pruefen.py`, braucht Python 3).

## Pins der eigenen Platine

Die Pins stehen nur in `main/board/eigene_platine.c`, jede Zeile mit ihrem Netz aus `platine/styr-waage.net` (`/* netz ENC_B */`). Der ctest `pins` (`werkzeuge/pins-pruefen.py`) vergleicht beides und schlägt fehl, wenn ein Netz auf einem anderen GPIO liegt, ein angeschlossenes Netz im Profil fehlt oder ein Pin in `.frei` belegt ist. Nach jeder Änderung an der Platine laufen lassen:

```sh
python firmware/werkzeuge/pins-pruefen.py
```

- Die Panel-Logik hängt hinter Q5 (GPIO4, high = aus), der Touch nicht. Beim Schlafen geht erst das Licht aus, dann DISP, nach 10 Bildern gibt der Treiber die Panelpins frei, dann fällt die Versorgung. Beim Wecken umgekehrt, mit 40 ms für VDD und den internen Reset.
- Laden und Voll kommen von CHRG (GPIO46) und STDBY (GPIO49) des TP4056; an Styr geht `laedt` nur, solange er lädt. CC1/CC2 (GPIO50/51, ADC2) zeigen, wie viel Strom das Netzteil anbietet. Der Ladestrom ist fest, die Firmware schreibt den Wert nur ins Protokoll.
- USB am OTG-Port benutzt die Firmware nicht; Flashen läuft über den ROM-Download. Auf Full Speed begrenzen lässt sich dabei nichts.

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

## Neue Fassung ausliefern

1. Fassung hochzählen: `PROJECT_VER` in `firmware/CMakeLists.txt`, drei
   Zahlen (`1.0.2`). Die Waage lädt nur eine höhere Fassung als ihre.
2. Bauen: `sh werkzeuge/esp-bauen.sh platine` (oder `testboard`). Das
   Abbild ist `build-platine/styr-waage-platine-a.bin` bzw.
   `build-testboard/styr-waage-testboard.bin`. Über 4 MB bricht der Bau
   ab, ab 3,5 MB warnt er; mehr nimmt Styr nicht an.
3. Hochladen: in Styr Einstellungen › Waagen › Firmware › "Firmware
   hochladen …" und die `.bin` wählen. Platine und Fassung liest Styr aus
   dem Abbild (Projektname `styr-waage-<kennzeichen>` und `PROJECT_VER`),
   gefragt wird nichts. Styr hält je Platine eine Fassung bereit; ein
   neues Abbild ersetzt nur die Fassung derselben Platine. Ein Abbild ohne
   bekanntes Kennzeichen (auch `messen`) lehnt Styr ab.

Danach zeigt jede Waage unter Einstellungen › Fassung "1.0.2 laden". Ein
Tipp lädt sie, sobald die Platte leer ist und niemand kocht; sonst holt
sie sie nachts zwischen 2 und 5 Uhr selbst. Nach dem Neustart läuft die
Fassung auf Probe, bis Anzeige, Wandler und Styr gelaufen sind. Klappt
das nicht binnen 5 min, startet die Waage die alte Fassung und lässt die
neue 24 h liegen. Die Regeln im Einzelnen: `docs/schnittstelle.md` ›
Aktualisieren.

Zurückziehen: In Styr neben der Fassung "Zurückziehen" tippen und
bestätigen. Danach bietet Styr dieser Platine nichts mehr an, Waagen, die
die Fassung noch nicht haben, laden sie nicht mehr. Wer sie schon hat,
behält sie: Die Waage lädt nie eine ältere Fassung. Für diese Waagen den
alten Stand mit einer höheren Nummer bauen (`1.0.3` mit dem Code von
`1.0.1`) und hochladen.

Wenn alles schiefgeht (die Waage startet nicht mehr, kommt nicht an
Styr), per USB flashen. Das NVS bleibt erhalten, WLAN, Kopplung und
Abgleich auch:

```sh
cd firmware
idf.py -B build-platine -p COM5 flash
# ohne lokales ESP-IDF, mit den Dateien aus dem Bau:
python -m esptool --chip esp32s31 -p COM5 -b 460800 write-flash 0x2000 build-platine/bootloader/bootloader.bin \
  0x8000 build-platine/partition_table/partition-table.bin 0xf000 build-platine/ota_data_initial.bin \
  0x20000 build-platine/styr-waage-platine-a.bin
```

`ota_data_initial.bin` stellt die Waage auf die erste Partition zurück.
Erst `erase-flash` löscht auch das NVS.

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
