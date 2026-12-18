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

- Die Panel-Logik hängt hinter Q5 (GPIO4, high = aus), der Touch nicht. Im Schlaf bleibt das Panel versorgt: Licht aus, DISP low, 10 Bilder weiterlaufen lassen, bis es im Standby ist. Beim Wecken DISP high und das Licht nach 12 Bildern. Zum Messen an R71 schaltet `CONFIG_STYR_PANEL_STROMLOS` (menuconfig, Styr-Waage) die Panel-Logik zusätzlich ab: Treiber gibt die Pins frei, dann GPIO4 high; beim Wecken GPIO4 low, 20 ms Anlauf (Gate-RC etwa 3 ms, Reset des Panels 10 ms), dann Signale.
- Laden und Voll kommen von CHRG (GPIO46) und STDBY (GPIO49) des TP4056; an Styr geht `laedt` nur, solange er lädt. CC1/CC2 (GPIO50/51, ADC2) zeigen, wie viel Strom das Netzteil anbietet. Der Ladestrom ist fest, die Firmware schreibt den Wert nur ins Protokoll.
- USB am OTG-Port benutzt die Firmware nicht; Flashen läuft über den ROM-Download. Auf Full Speed begrenzen lässt sich dabei nichts.

### Knopf, Aus und Laden

Derselbe Taster schaltet die Platine ein und hält sie über ein RC-Glied, bis die Firmware PWR_HOLD setzt. Solange er gedrückt ist, bleibt der Wandler an. Die Zeiten der Firmware stehen in `kern/knopf.h`; der ctest `knopf` prüft sie gegen die der Hardware.

| Was | Zeit | Wer |
|---|---|---|
| Entprellen | 30 ms | Firmware |
| Kurz: Tara, Weiter, Übernehmen | unter 0,8 s, beim Loslassen | Firmware |
| Lang: Gewicht an Styr anbieten | 0,8 bis 3 s, beim Loslassen | Firmware |
| Aus | ab 3 s Halten, sofort | Firmware |
| Aus fertig (Licht aus, Nullpunkt gesichert, PWR_HOLD los) | Budget 1 s nach "aus", im Protokoll "aus nach … ms" | Firmware |
| Selbsthaltung nach dem Loslassen | 2,3 bis 5,2 s | R7/C6 |
| Wächter nach dem Anlauf | 200 ms | TLV803EA30 |
| Anlauf bis PWR_HOLD in app_main | Budget 1 s (PSRAM-Test aus), am Muster messen | Firmware |
| Reset | Taster hinter dem Loch in der Rückwand, mit einer Büroklammer | Hardware |

Ein Druck zählt genau einmal, auch wenn er nicht endet: Lehnt etwas am Knopf, kommt nach 3 s einmal "aus", sonst nichts. Die Waage wartet dann mit Licht und WLAN aus im Light Sleep, bis der Knopf losgelassen ist; erst danach fällt der Wandler ab. Im Schlaf weckt ein Knopf, der beim Einschlafen schon unten war, erst nach dem Loslassen und einem neuen Druck. Die ctests `knopf` und `ablauf` prüfen das mit 60 s Dauerdruck, mit und ohne USB.

Mit USB hält die Platine den Wandler selbst an (VBUS_DET über D7 an EN). "Aus" zeigt dann 4 s den Ladezustand (`bilder/laden.png`, bei fertigem Lader `bilder/laden-voll.png`) und schläft am Kabel: Nur der Knopf schaltet ein, Last auf der Platte weckt nicht. Ebenso nach dem Einschalten durch das Anstecken von USB (Reset nach dem Anlauf, USB da, Knopf nicht gedrückt) und nach 12 h Schlaf am Kabel. Wird USB am Kabel gezogen, geht die Waage aus.

Akku leer: Bei 3,65 V unter Last zeigt die Akkuanzeige 0 %. Nach drei Messungen in Folge (6 s) ohne USB zeigt die Waage 3 s "Akku leer" (`bilder/akku-leer.png`), sichert den Nullpunkt und geht aus; schläft sie gerade, ohne Anzeige. Die Schwelle liegt 0,2 V über dem Punkt, an dem der Wächter zuschlägt (VBAT 3,32 bis 3,45 V unter Last), Begründung in `components/akku/akku.c`.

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
