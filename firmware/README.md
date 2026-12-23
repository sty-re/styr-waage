# Firmware der Styr-Waage

| Ordner | Inhalt |
|---|---|
| `kern/` | Filter, Tara, Nullpunkt, Abgleich, Einheiten, Zuwiegen, Timer, Stückzählen, Bäckerprozente, Kürzel, Entdecken, Aufnehmen, Tonsteuerung und Klangsynthese, Protokoll zu Styr, Vertrauen in die CA, Ablauf des Geräts. C11, ohne ESP-IDF, mit Tests |
| `oberflaeche/` | Seiten in LVGL 9.6, 800 × 480: Kern mit Seitenwechsel und Zustand in `oberflaeche.c`, je Seitengruppe eine Datei `seite_*.c` mit einem Beschreiber je Seite, Gemeinsames in `oberflaeche_intern.h`. Raster, Zonen, Farben und Schriften in `stil.h`, die Bausteine (Titel, Textaktion, gefüllter Knopf, große Zahl, Füllstand, Listenzeile und Zelle, Ring) in `bausteine.c`, Teile mehrerer Seiten (Liste, Seite mit einem Wert, Kopf von Entdecken, Hinweis) in `seite_teile.c`, die Tastatur in `tastatur.c`, Fotos auf Schirmgröße in `foto.c`. Schrift Nunito (`schriften/OFL.txt`) mit einheitlichem Symbolsatz aus Font Awesome 5 (SIL OFL 1.1, über LVGL) |
| `oberflaeche/simulator/` | zeichnet jede Seite als PNG nach `bilder/` (optional `--kuerzel <datei>` für die Kürzel-Belegung) |
| `main/`, `components/` | ESP-IDF-Projekt für den ESP32-S31: Wandler CS1237, Panel, Touch, Drehgeber, Akku, I2S-Ton, WLAN, Styr, NVS, OTA, Schlafen, Messprogramm |
| `main/board/` | je Platine eine Datei: eigene Platine, Testboard Waveshare ESP32-S31-Touch-LCD-4.3C |
| `oberflaeche/web/` | Plattform und gespielter Styr für die Web-Demo (WebAssembly), gebaut nach `web-demo/` |
| `werkzeuge/` | `schriften.py` (Schriften erzeugen), `messen.py` (Messläufe auswerten), `esp-bauen.sh` (ESP-IDF in Docker), `web-bauen.sh` (Web-Demo mit Emscripten in Docker), `pins-pruefen.py` (Pins gegen die Netzliste) |

## Kern und Oberfläche auf dem PC

Braucht CMake und einen C-Compiler (Visual Studio Build Tools, gcc oder clang). LVGL liegt nicht im Repo:

```sh
git clone --depth 1 --branch v9.6.1 https://github.com/lvgl/lvgl.git .werkzeug/lvgl
cmake -S firmware/pc -B firmware/pc/build
cmake --build firmware/pc/build --config Release
ctest --test-dir firmware/pc/build -C Release --output-on-failure
```

Dasselbe läuft auf GitHub bei jeder Änderung unter `firmware/` (`.github/workflows/firmware.yml`), LVGL kommt dort fertig übersetzt aus dem Zwischenspeicher. Daneben laufen die Kerntests mit AddressSanitizer und UBSan.

Der ctest `zufall` spielt Stände, Eingaben, Antworten, Gewichte und Abrisse in beliebiger Reihenfolge und gibt beschädigte Texte an alle Leser. Der Startwert steht fest. Mit Sanitizern (GCC oder Clang) und länger mit anderen Startwerten:

```sh
cmake -S firmware/pc -B bau -DSTYR_SIMULATOR=OFF -DSTYR_SANITIZER=ON && cmake --build bau
bau/test_zufall 4711 1500000   # Startwert, Schritte
```

Der Download einer neuen Fassung läuft dabei als ctest `ota_http` gegen einen Testserver (`werkzeuge/ota-pruefen.py`, braucht Python 3).

Das Aufnehmen lässt sich mit dem Kern gegen ein laufendes Styr spielen, ohne Waage. Das Programm `waage_leitung` ist die Waage, das Skript spricht HTTP: Seiten, Tara, Rückgängig, Suche, ein zweites Gerät und Nachkochen, in etwa 70 s, auch Drücken im falschen Moment. Nur gegen Testdaten, es legt ein Rezept an. Den Code zeigt Styr unter Einstellungen › Waagen › Koppeln:

```sh
STYR_ADRESSE=http://127.0.0.1:5176 STYR_CODE=ABCDE-FGH23 node firmware/werkzeuge/aufnahme-pruefen.mjs
```

## Wägezelle und Auflageplatten

Die Zelle steht als eine Zahl in `kern/waage.h`: `ZELLE_NENNLAST_G` (8 kg, 2 mV/V, 3,3 V, CS1237 mit PGA 128 und ratiometrischer Referenz). Daraus folgen der Faktor vor dem ersten Abgleich (0,00186 g je Zählschritt), das geschätzte Rauschen und die Weckschwelle im Schlaf (15,0 g, damit 20 g sicher wecken). Netto wiegt die Waage 0 bis 5000 g. "Zu schwer" kommt ab 5100 g brutto, wenn der Wandler anschlägt oder wenn die Zelle mehr als 7200 g ab dem leeren Träger trägt. Diese Grenze liegt bei 90 % statt bei der Nennlast, weil der Anschlag bei 95 % sitzt (anforderungen.md, Überlast): Am Anschlag steigt die Anzeige nicht weiter, eine Grenze bei 8 kg käme nie.

Die Waage kennt bis zu drei Auflageplatten (anforderungen.md: Kunststoff 121 g, Aluminium 477 g, Stein 1130 g) und den leeren Träger, jeweils als Nullpunkt in Zählschritten, gesichert mit dem Abgleich im NVS (Format `SWA2`; ein Abgleich im alten Format gilt nicht mehr, dann neu abgleichen).

- Gelernt wird nur ausdrücklich, auf der Seite Einstellungen: Platte abnehmen, `EINGABE_TRAEGER_LERNEN` (der leere Träger wird Bezug), dann jede Platte auflegen und `EINGABE_PLATTE_LERNEN`. Am Gerät: Einstellungen › Platten, erst "Platte abnehmen" und Weiter, dann jede Platte auflegen und Lernen; rechts im Kopf stehen die gelernten Platten, darunter, warum eine abgelehnt wurde (`bilder/platten-abnehmen.png`, `bilder/platten-gelernt.png`, `bilder/platten-zu-nah.png`). Außerdem gilt die leere Platte im Abgleich als gelernt.
- Abgelehnt wird eine Platte, die 20 bis 200 g neben einer gelernten liegt, leichter als 50 g oder schwerer als 1500 g über dem Träger ist. Innerhalb von 20 g ist es dieselbe Platte, ihr Nullpunkt wird aufgefrischt. Eine vierte Platte ersetzt die, die am längsten nicht erkannt wurde.
- Von selbst lernt die Waage keine Platte. Eine Platte, die beim Einschalten aufliegt, und eine Schüssel, die beim Einschalten auf der bekannten Platte steht, sehen gleich aus: ruhend, 50 bis 1500 g über dem leichtesten Nullpunkt, danach oft Tara. Jede Regel, die daraus lernt, lernt auch Schüsseln.
- Beim Einschalten gilt die ruhende Last als null, wenn sie höchstens 100 g vom gespeicherten Nullpunkt oder von einer gelernten Platte entfernt ist; der nächste gewinnt. Sonst gilt der gespeicherte Nullpunkt der zuletzt erkannten Platte.
- Liegt sie höchstens 6 g neben einer Platte, wandert deren Nullpunkt mit (Temperatur, Kriechen). Eine kleine Schüssel verschiebt die Platte nicht.
- Grenze der Regel: Eine Schüssel, die mit ihrer Platte innerhalb von 100 g so viel wiegt wie eine andere gelernte Platte, gilt beim Einschalten als diese Platte und wird null. Mit den drei Platten sind das Schüsseln von 256 bis 456 g und von 909 bis 1109 g auf der Kunststoffplatte und von 553 bis 753 g auf der Aluminiumplatte.

Die ctests `waage` und `ablauf` prüfen das: Lernen mit dem Träger und die Gründe für eine Ablehnung, Wechsel zwischen den drei Platten, eine Schüssel beim Einschalten mit jeder Platte, Wanderung einer Platte über zehn Einschaltungen, eine vierte Platte, Lernen nur in Ruhe, die Grenze der Zelle, die Weckschwelle und das Lernen über die Einstellungen.

## Pins der eigenen Platine

Die Pins stehen nur in `main/board/eigene_platine.c`, jede Zeile mit ihrem Netz aus `platine/styr-waage.net` (`/* netz ENC_B */`). Der ctest `pins` (`werkzeuge/pins-pruefen.py`) vergleicht beides und schlägt fehl, wenn ein Netz auf einem anderen GPIO liegt, ein angeschlossenes Netz im Profil fehlt oder ein Pin in `.frei` belegt ist. Nach jeder Änderung an der Platine laufen lassen:

```sh
python firmware/werkzeuge/pins-pruefen.py
```

- Die Panel-Logik hängt hinter Q5 (GPIO4, high = aus), der Touch nicht. Im Schlaf bleibt das Panel versorgt: Licht aus, DISP low, 10 Bilder weiterlaufen lassen, bis es im Standby ist. Beim Wecken DISP high und das Licht nach 12 Bildern. Zum Messen an R71 schaltet `CONFIG_STYR_PANEL_STROMLOS` (menuconfig, Styr-Waage) die Panel-Logik zusätzlich ab: Treiber gibt die Pins frei, dann GPIO4 high; beim Wecken GPIO4 low, 20 ms Anlauf (Gate-RC etwa 3 ms, Reset des Panels 10 ms), dann Signale.
- Laden und Voll kommen von CHRG (GPIO46) und STDBY (GPIO49) des TP4056; an Styr geht `laedt` nur, solange er lädt. Außerhalb von etwa 3 bis 43 °C hält der Lader an und lässt beide Ausgänge offen, genau wie ohne Akku. Liegt dabei am Akkuteiler eine Akkuspannung (3,0 bis 4,3 V), zeigt die Ladeanzeige "Zu warm oder zu kalt zum Laden" (`bilder/laden-temperatur.png`). CC1/CC2 (GPIO50/51, ADC2) zeigen, wie viel Strom das Netzteil anbietet. Der Ladestrom ist fest, die Firmware schreibt den Wert nur ins Protokoll.
- BAT_MESS_EN (GPIO42) schaltet den Akkuteiler und über 10 k SD_MODE des Lautsprecherverstärkers. `components/freigabe` zählt, wer den Pin braucht (`kern/anforderung.c`, ctest `anforderung`): Er bleibt hoch, solange Akkumessung oder Ton ihn anfordern, sonst tief, dann ist der Verstärker abgeschaltet (0,6 µA). Während eines Tons misst die Firmware den Akku nicht.
- Ton: erst der I2S-Takt, nach 2 ms SD_MODE hoch, 10 ms Nullen (Einschaltzeit 7,5 ms, MAX98357A S. 4), dann der Klang; danach 100 ms Nullen, SD_MODE tief, erst dann den Takt anhalten. Kein Klang geht über −3 dBFS (`TON_SPITZE_MAX` in `kern/ton.h`, ctest `ton`): Mehr wäre auf den GND-Kontakten des Flachkabels zu viel Strom.
- Der Reset-Taster in der Rückwand startet das Modul neu wie ein Einschalten. Steckt dabei USB, zeigt die Waage danach den Ladezustand und schläft am Kabel, bis der Knopf gedrückt wird.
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
firmware/pc/build/simulator/Release/simulator firmware/bilder --kuerzel kuerzel.conf
```

Bildzeit, neu gezeichnete Pixel, Animationen und Verzug von Last, Touch und Drehknopf messen (Methode und Ergebnisse vorher und nachher in `messung-oberflaeche.md`):

```sh
firmware/pc/build/simulator/Release/simulator --messen bericht.md
```

Der ctest `layout` (`oberflaeche/simulator/layout.c`) prüft jede Seite in Reihen von Zuständen: Nichts verschiebt sich, wenn die Zahl eine Stelle bekommt, die Einheit wechselt, ein Foto spät kommt, ein Timer startet, eine Meldung erscheint oder ein Titel lang ist; alles liegt in den Zonen aus `stil.h`; Ziffern sind gleich breit; kein Text liegt auf einem anderen, auf der großen Zahl oder auf dem Knopf; jedes antippbare Element bekommt beim Drehen einen sichtbaren Fokus (eine Seite ohne Drehen darf nur ein Element haben, das Drücken auslöst). `oberflaeche/simulator/layout-erwartet.txt` ist leer; jeder Befund lässt den Test scheitern.

Ohne LVGL nur die Tests: `cmake -S firmware/pc -B firmware/pc/build -DSTYR_SIMULATOR=OFF`.

Schriften neu erzeugen (lädt Nunito, braucht Node.js): `python firmware/werkzeuge/schriften.py`.

## Web-Demo

Kern, Oberfläche und LVGL als WebAssembly im Browser, derselbe Code wie auf dem Gerät. Die Plattform dazu steht in `oberflaeche/web/` (Display, Berührung, Drehknopf über `kern/knopf.c`, eine schwingende Platte mit Rauschen als Wandler, Ton aus `kern/ton.c` über Web Audio, Speicher im localStorage), Styr wird mit acht Beispielrezepten gespielt, ohne Netz. Aufnehmen geht dort von Anfang bis Ende (`oberflaeche/web/aufnahme.c`): Gewicht auflegen, benennen, Verb wählen, durchsehen, und das Rezept steht danach in Entdecken und lässt sich nachkochen. Bauen braucht nur Docker:

```sh
sh firmware/werkzeuge/web-bauen.sh        # oder: powershell -File firmware/werkzeuge/web-bauen.ps1
```

Das Ergebnis liegt in `web-demo/`: `index.html` mit `styr-waage.js` und `.wasm` für die Website (braucht einen Webserver, etwa `python -m http.server -d firmware/web-demo`) und `styr-waage-demo.html`, die alles enthält und per Doppelklick läuft. Bilder: `bilder/web-demo/`.

## Oberfläche, Funktionen, Kürzel und Gesten

Alle Seiten folgen der Gestaltung "Füllstand" (`stil.h`): 8-px-Raster, 40 px Rand, Kopf `0..104` (Titel links, ein Wert oder eine Textaktion rechts), Inhalt `104..372`, Fuß `372..448` (Textaktionen links, höchstens ein gefüllter Knopf rechts, 76 px hoch, Radius 12 px), auf Wiegen darunter der Griff (`448..480`). Seiten mit Tastatur: Kopf `0..104` (Titel, an seiner Stelle eine Meldung), Feld `104..176`, Tastatur `176..480`. Wo ein Wert einen Bezug hat (Ziel, bisheriger Vorrat, Bäckerprozente, Akku beim Laden, Fortschritt beim Aktualisieren, Einstellungen mit Bereich), füllt sich die Seite von unten bis zum Wert, 100 % ist die Unterkante des Kopfs; über dem Ziel wird die Oberfläche orange. Ohne Ziel zeigt Wiegen keine Füllung, wie im Entwurf.

- Die Zahl: Nunito ExtraBold 252 px, rechtsbündig in festen Ziffernzellen bis x 652, die Einheit fest ab x 668, Grundlinie 344 auf jeder Seite mit Zahl. Ausnahme sind Zutat und Zeit beim Aufnehmen: Dort steht die Zahl mittig zwischen Minus und Plus, die Einheit darunter. Passt ein Wert nicht (kg, oz ab 100, ab −1000 g), steht er in 184 px an derselben Kante. Neu gezeichnet werden nur die Zellen, die sich ändern. Die Kante bleibt bei 652: Vier Ziffern brauchen 604 px und beginnen dort bei x 48; jede Kante weiter links als 644 schöbe 1000 bis 5000 g in die kleinere Größe. Drei Ziffern stehen dafür 26 px rechts der Mitte.
- Jeder Zustand hat einen festen Platz, der von Anfang an frei ist: Nichts verschiebt sich, wenn die Zahl eine Stelle bekommt, die Einheit wechselt, ein Foto spät oder nie kommt, ein Timer startet oder ein Titel lang ist (Titel werden 44 px, dann mit Punkten).
- Drehknopf (Voreinstellung "Auswahl"): Jedes antippbare Element ist erreichbar und zeigt den Fokus (Textaktionen in Akzentfarbe mit 4-px-Strich, der gefüllte Knopf hell statt gedämpft, die gewählte Zeile als Band). Drücken löst aus, was den Fokus hat.
  - Wiegen: Drehen geht durch Entdecken, Timer, Stumm, Zahnrad, die Angabe unten links, An Styr, den Griff und die Zahl; nach 8 s ohne Drehen tariert der Knopf wieder (`bilder/wiegen-fokus.png`).
  - Listen (Einstellungen, Ton, Kürzel, WLAN, Werkzeuge): Drehen geht durch die Zeilen und dahinter auf die Aktionen im Fuß. Wo eine Zeile einen Wert hat, bearbeitet Drücken ihn, Drehen ändert ihn, Drücken bestätigt.
  - Seiten mit einem Wert (Ziel, Bäckerprozente, Stückzählen, Timer, Abgleich): Sie öffnen mit Fokus auf der Zahl, Drehen ändert sie, Minus und Plus im Fuß leuchten dazu. Drücken bestätigt und geht auf den Knopf, ein zweites Drücken setzt. Von dort geht Drehen zurück über Abbrechen und "Löschen" oder "Beenden" oben rechts auf die Zahl. Läuft der Timer, gibt es keine Zahl zu drehen, der Fokus steht auf "Pause".
  - Entdecken: Drehen blättert durch die Rezepte und Schritte, die Pfeile im Fuß leuchten dazu; hinter dem letzten geht es auf die Aktionen im Fuß. Im Rezept geht Drehen durch Kochen, Schritte und Zurück; passen die Zutaten nicht auf eine Seite, blättert Drehen danach durch sie.
  - Aufnehmen: Drehen geht reihum durch alles, was gerade zu sehen ist, der gefüllte Knopf ist vorn. In "Und jetzt?", Namen und Zutaten wählt Drehen die Zeile, dahinter kommen die Aktionen im Fuß; in den Seiten Zutat und Zeit ändert es erst den Wert, für den Finger stehen Minus und Plus groß links und rechts der Zahl. Ein langer Druck öffnet überall das Menü der Aufnahme.
  - Wechselt eine Seite von selbst (ein neuer Stand, etwas aufgelegt, ein Timer ist um), gilt ein Druck oder Tipp noch 0,4 s lang dem, was vorher an der Stelle stand (`REAKTION_MS`, `gemeint()` in `kern/ablauf.c`). Die Auswahl folgt der Sache, nicht der Zeile. Gibt es das Gemeinte nicht mehr, sagt es der Kopf.
  - Im Kochschritt wählt Drehen erst die Zutaten, danach Zurück, Beenden und die Zahl.
- Ein Tipp auf die Zahl dunkelt sie sofort ab; Tara folgt nach der Frist für den Doppeltipp (200 ms vom Loslassen bis zum zweiten Aufsetzen), der das Kürzel "Doppeltipp" auslöst.
- Bewegung gibt es nur bei einem Zustandswechsel: Ist das Ziel erreicht, wird die Linie des Füllstands für 240 ms dicker (auf Wiegen und im Kochschritt), der Timerring läuft jede Sekunde ein Stück weiter. Eine neue Seite steht ohne Überblenden im nächsten Bild. Was das kostet, steht in `messung-oberflaeche.md`.

### Funktionen

- **Wiegen (Ruhezustand)**: nur die Zahl, *Entdecken* oben links, das Zahnrad oben rechts, der Griff unten mittig öffnet die Werkzeuge: acht Zellen in zwei Spalten, aktive mit ihrem Wert, im Fuß "Aufnehmen", beim Kochen dazu "Skalieren" (`bilder/wiegen.png`, `bilder/werkzeuge.png`). Timer, Tara, Halten, ohne Verbindung, Akku und stumm stehen an festen Plätzen im Kopf (`bilder/wiegen-fokus.png`, `bilder/wiegen-tara-ohne-styr.png`), Ziel, Zuwiegen, Bäckerprozente und Stückzählen unten (`bilder/wiegen-ziel.png`, `bilder/wiegen-zuwiegen.png`), *An Styr* unten rechts (`bilder/wiegen-an-styr.png`), kg und oz in `bilder/wiegen-kg.png`, `bilder/wiegen-oz.png`, negativ in `bilder/wiegen-negativ.png`.
- **Entdecken**: Rezepte aus Styr direkt an der Waage durchblättern (Touch-Wischen, die Pfeile im Fuß oder Drehknopf) mit Foto, Dauer und Portionen, die Zutaten ansehen (fünf je Seite, groß), die Zubereitungsschritte mit Foto lesen und mit *Kochen* direkt starten, mit *Aufnehmen* nachkochen und mitschreiben (`bilder/entdecken-liste.png`, `bilder/entdecken-liste-ohne-foto.png`, `bilder/entdecken-liste-langer-titel.png`, `bilder/entdecken-rezept.png`, `bilder/entdecken-rezept-ohne-foto.png`, `bilder/entdecken-schritt.png`). Das Gewicht bleibt klein im Kopf sichtbar, sobald etwas auf der Waage liegt; *Wiegen* führt jederzeit mit einem Griff zurück. Ohne Verbindung bleibt die zuletzt geladene Liste nutzbar (`bilder/entdecken-offline-cache.png`), ohne Speicherstand oder Kopplung erscheint ein ruhiger Hinweis (`bilder/entdecken-offline.png`, `bilder/entdecken-nicht-gekoppelt.png`, `bilder/entdecken-leer.png`).
- **Aufnehmen**: ein Rezept beim Kochen aufnehmen, mit Styr (docs/schnittstelle.md › Aufnehmen). Beginnen über Werkzeuge, ein Kürzel oder Entdecken › Rezept (dann nachkochen). Etwas auflegen, und die Waage fragt "Was ist das?" mit Vorschlägen (`bilder/aufnehmen-was.png`, `bilder/aufnehmen-namen.png`, `bilder/aufnehmen-eingeben.png`), danach "Und jetzt?" (`bilder/aufnehmen-verb.png`, `bilder/aufnehmen-verb-weitere.png`), dann läuft die Uhr mit (`bilder/aufnehmen-uhr.png`). Was allein weiterläuft, steht klein über der Zahl (`bilder/aufnehmen-uhr-allein.png`, `bilder/aufnehmen-uhr-nebenbei.png`, `bilder/aufnehmen-nebenbei-fertig.png`), dazwischen wartet die Waage auf das Nächste (`bilder/aufnehmen-bereit.png`, `bilder/aufnehmen-bereit-nebenbei.png`). Zutaten ohne Waage, Mengen, Verb und Zeit lassen sich berichtigen (`bilder/aufnehmen-liste.png`, `bilder/aufnehmen-zutat.png`, `bilder/aufnehmen-zutat-ohne-menge.png`, `bilder/aufnehmen-zeit.png`), Rückgängig steht immer unten links. Beim Nachkochen zeigt die Seite den Satz, die nächste Zutat und füllt sich bis zur Zeit im Rezept (`bilder/aufnehmen-nachkochen.png`, `bilder/aufnehmen-nachkochen-ueber.png`, `bilder/aufnehmen-verglichen.png`). Am Ende alles runden oder genau lassen (`bilder/aufnehmen-durchsehen.png`). Menü mit Beenden, Verwerfen und Wiegen (`bilder/aufnehmen-menue.png`, `bilder/aufnehmen-verwerfen.png`), Schritt löschen fragt nach (`bilder/aufnehmen-schritt-loeschen.png`); von Wiegen führt "Aufnahme" oben links zurück (`bilder/wiegen-aufnahme.png`). Lehnt Styr etwas ab, steht der Grund 3 s im Kopf (`bilder/aufnehmen-hinweis.png`). Alles liegt in Styr, die Waage übersteht so Abrisse und Neustarts; sie tariert nach jeder angenommenen Zutat selbst und erkennt die Schüssel wieder, wenn sie heruntergenommen und zurückgestellt wird (`kern/aufnahme.h`). Am Akku schläft sie auch während einer Aufnahme, nach 20 Minuten Ruhe; dann weckt auch der Finger, über die INT-Leitung des Touch (`main/schlafen.c`).
- **Einheiten**: `g`, `kg`, `ml` (Wasser, 1,00 g/ml), `ml` (Milch, 1,03 g/ml), `oz` (`bilder/wiegen-einheit-timer.png`). Standardeinheit in den Einstellungen wählbar.
- **Freies Zielgewicht**: Ziel 10 bis 5000 g mit Füllstand und Restanzeige auch ohne Styr; eingestellt mit dem Drehknopf oder Minus und Plus, "Löschen" oben rechts (`bilder/wiegen-ziel.png`, `bilder/wiegen-ziel-zu-viel.png`, `bilder/ziel-stellen.png`).
- **Zuwiegen mit Zwischensummen**: bis zu 12 Zutaten nacheinander in eine Schüssel, jede einzeln tariert; die Seite zeigt die laufende Zutat groß und die Gesamtsumme oben rechts (`bilder/zuwiegen.png`, `bilder/wiegen-zuwiegen.png`).
- **Küchentimer & Timeralarm**: lokaler Countdown (10 s bis 99 min, in Minuten und Sekunden neben einem Ring, der mit der Zeit abläuft), läuft beim Wiegen weiter und hält die Waage wach (`bilder/timer.png`, `bilder/timer-laeuft.png`). Ist ein lokaler Timer oder ein Styr-Kochtimer abgelaufen, erscheint der Vollbild-Alarm mit dem Namen des Timers (`bilder/timer-alarm.png`, `bilder/timer-alarm-rezept.png`); ein angenehmer Ton wiederholt bis zum Tipp irgendwo, Knopfdruck oder Bestätigen am Telefon. Auch stummgeschaltet bleibt der Alarm sichtbar.
- **Ton und Lautstärke**: eingebaute, synthetisierte Klänge ohne Dateien vom Server über einen Mono-I2S-Verstärker (`main/ton_i2s.c`, MAX98357A an `I2S_BCLK`/`I2S_LRCLK`/`I2S_DIN` in `main/board/eigene_platine.c`, I2S-Takt und Verstärker in Ruhe und im Schlaf abgeschaltet, höchstens −3 dBFS; auf dem Testboard ohne Verstärker sauber stumm). Kurze, dezente Rückmeldungen bei Tara, Zielgewicht erreicht und Fehler; kein Ton bei gewöhnlicher Berührung. Unter *Einstellungen › Ton und Lautstärke* (`bilder/einstellungen-ton.png`, `bilder/einstellungen-lautstaerke.png`; Drücken bearbeitet den Wert in der Zeile, Drehen ändert ihn, Drücken bestätigt, wie Helligkeit, Schlafen und Standardeinheit in `bilder/einstellungen-wert.png`, `bilder/einstellungen-einheit.png`) lassen sich Lautstärke (mit Probeton), Rückmeldungen, Timerton und Stummschaltung getrennt schalten (`bilder/wiegen-stumm.png`).
- **Bäckerprozente & Rezept-Skalierung**: Basisgewicht als 100 % setzen und Zutaten direkt in Prozent ablesen (`bilder/baecker.png`, `bilder/wiegen-baecker.png`). Im Styr-Kochmodus lassen sich Zielgewichte lokal von 50 % bis 200 % skalieren (`bilder/kochen-ziel-schokolade.png`).
- **Stückzählen**: Referenzmenge (5, 10, 20 oder 50 Stück) als Zahl wählen, auflegen, einmessen und Stückzahl anzeigen (`bilder/stueck.png`, `bilder/wiegen-stueck.png`).
- **Wert halten**: friert den angezeigten Messwert ein (`bilder/wiegen-halten.png`).
- **Styr-Integration**: Kochschritte mit Ziel und Rezepttext/Foto (`bilder/kochen-ziel*.png`, `bilder/kochen-text*.png`), Kochen direkt an der Waage beenden mit Rückfrage (`bilder/kochen-beenden.png`, zurück nach Entdecken oder Wiegen), Vorratsaufträge (`bilder/vorrat*.png`), Gewicht an Styr anbieten (`bilder/wiegen-an-styr.png`), Einrichten mit CA-Fingerabdruck (`bilder/einrichten-*.png`, `bilder/zertifikat-geaendert.png`), Abgleich (`bilder/abgleich-*.png`) und Aktualisieren (`bilder/aktualisieren.png`).

### Belegbare Kürzel und Gesten

Unter *Einstellungen › Kürzel und Gesten* (`bilder/kuerzel.png`, `bilder/kuerzel-waehlen.png`; die Aktion wird in der Zeile gewählt wie ein Wert in den Einstellungen, "Standard" stellt alle zurück) sind acht Auslöser im Wiegebildschirm frei belegbar und werden im NVS (im Simulator über `--kuerzel <datei>`) gespeichert. Fest bleibt **3 s Halten = Aus** (`kern/knopf.h`).

| Auslöser | Voreinstellung |
|---|---|
| Knopf kurz | Tara |
| Knopf lang (0,8 bis 3 s) | An Styr senden |
| Drehen | Auswahl (Fokus bewegen) |
| Doppeltipp auf die Zahl | Wert halten |
| Wischen links | Einheit wechseln |
| Wischen rechts | Zuwiegen |
| Wischen oben | Werkzeuge |
| Wischen unten | Küchentimer |

Wählbare Aktionen: *Aus*, *Tara*, *Einheit*, *Wert halten*, *An Styr senden*, *Werkzeuge*, *Küchentimer*, *Zielgewicht*, *Zuwiegen*, *Stückzählen*, *Bäckerprozente*, *Entdecken*, *Stummschaltung*, *Einstellungen*, *Aufnehmen* sowie (nur beim Drehen) *Helligkeit* und *Auswahl*. Wer Drehen auf eine andere Aktion legt, erreicht Entdecken, Zahnrad und die übrigen Elemente auf Wiegen nur noch per Touch.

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
Styr), über UART flashen, wie beim ersten Flashen: Gerät öffnen, einen
USB-UART-Wandler mit 3,3 V an TP7 (TX), TP8 (RX) und GND der
Hauptplatine, BOOT (SW2) halten und RESET (SW1) drücken. Der Port unten
ist der des Wandlers. USB-Download über den OTG-Port des S31 ist nicht
geprüft. Das NVS bleibt erhalten, WLAN, Kopplung und Abgleich auch:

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
