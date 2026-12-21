# Messung der Oberfläche

Stand der Oberfläche vor der Neugestaltung, gemessen am 2026-12-21. Alle
Zahlen sind gemessen, wo nicht "Schätzung" steht. Ein Testboard war nicht
angeschlossen (keine serielle Schnittstelle am Rechner), Zahlen vom Gerät
fehlen deshalb.

## Methode

| Wo | Aufruf | Was |
|---|---|---|
| Simulator | `simulator --messen bericht.md` | Jeder der 68 Stände aus den Bildern wird aufgebaut und 250 ms übergeblendet (Wechsel), ruht 300 ms (Ruhe) und bekommt 2 s lang mit jeder Messung ein neues Gewicht von 0 bis 2000 g (Gewicht). Danach der Verzug (unten). |
| Web-Demo | in der Konsole `console.log(styrMessung())` | Bildzeit je Seite, Berührung, Drehen und Last bis zum Bild, Dekodieren der Fotos, Antworten des gespielten Styr, localStorage. |
| Gerät | menuconfig, Styr-Waage, "Oberfläche messen" | Bildzeit je Seite, Warten auf die Sperre des Ablaufs, Touch über I2C, Kopieren in den Bildspeicher; alle 10 s als Tabelle auf der seriellen Schnittstelle. |

Gemeinsam ist `oberflaeche/messung.c`: Es hängt an den Ereignissen der
Anzeige (`REFR_START`, `FLUSH_START`, `REFR_READY`). Ein Bild ist ein
Durchlauf von LVGL, der Pixel ausgibt. Bildzeit ist Layout, Rendern und
Ausgabe zusammen, "Aufbau" die Zeit in `oberflaeche_zeigen()`.

Der Simulator rendert im Messmodus wie das Gerät: zwei Puffer zu 48
Zeilen (`LV_DISPLAY_RENDER_MODE_PARTIAL`), jeder Streifen wird in einen
Bildspeicher kopiert, Bildtakt 15 ms (`CONFIG_LV_DEF_REFR_PERIOD`).
Gemessen auf dem PC im Release-Bau (MSVC). PC-Zeiten sind keine
Gerätezeiten.

Für den Verzug laufen Kern und Oberfläche auf einer gespielten Uhr mit dem
Takt der Aufgaben aus `main/`: Messung alle 25 ms (CS1237, 40 Hz),
Bedienung alle 10 ms, Bildschirmaufgabe alle 5 bis 15 ms, LVGL-Bild und
Touch alle 15 ms. Rechenzeit zählt dort nicht mit, sie steht in den
Bildzeiten. Zelle wie in `kern/waage.h` (8 kg, 0,00186 g je Zählschritt),
Rauschen 0,17 g wie in den Tests des Kerns, 24 Versuche je Zeile mit
versetzten Phasen.

## Bildzeit je Seite (PC)

Wechsel: alle Bilder des Aufbaus und Überblendens. Gewicht: Bilder, wenn
sich mit jeder Messung die Zahl ändert. Gerät ms ist eine Schätzung aus den
Pixeln je Bild (15 bis 30 Mpx/s Rendern, 6 ms für ein volles Bild in den
Bildspeicher im PSRAM).

| Seite | Wechsel: Bild ms Mittel / max | Pixel je Bild | Aufbau ms max | Gerät ms (Schätzung) | Gewicht: Bild ms Mittel / max | Pixel je Bild | Gerät ms (Schätzung) |
|---|---|---:|---:|---|---|---:|---|
| Wiegen | 1,19 / 2,08 | 362729 | 0,33 | 18 bis 30 | 0,21 / 0,44 | 92708 | 4,5 bis 7,6 |
| Kochen Ziel | 1,50 / 2,33 | 373473 | 0,46 | 18 bis 31 | 0,14 / 0,77 | 63438 | 3,1 bis 5,2 |
| Kochen Text | 1,56 / 2,91 | 376827 | 0,21 | 18 bis 31 | | | |
| Vorrat | 1,12 / 1,78 | 377316 | 0,10 | 18 bis 31 | 0,24 / 0,47 | 127803 | 6,3 bis 10,5 |
| Einstellungen | 1,37 / 1,83 | 384000 | 0,40 | 19 bis 32 | | | |
| WLAN | 1,00 / 2,92 | 243098 | 0,41 | 12 bis 20 | 0,06 / 0,26 | 25924 | 1,3 bis 2,1 |
| Adresse (Tastatur) | 2,64 / 5,07 | 384000 | 0,36 | 19 bis 32 | | | |
| Abgleich leer | 1,04 / 1,59 | 384000 | 0,20 | 19 bis 32 | 0,06 / 0,32 | 40378 | 2,0 bis 3,3 |
| Werkzeuge | 1,73 / 2,33 | 384000 | 0,41 | 19 bis 32 | | | |
| Zuwiegen | 1,50 / 1,88 | 384000 | 0,35 | 19 bis 32 | 0,07 / 0,11 | 40787 | 2,0 bis 3,4 |
| Stück | 0,74 / 1,47 | 253517 | 0,30 | 12 bis 21 | 0,15 / 0,29 | 85443 | 4,2 bis 7,0 |
| Entdecken Liste | 1,47 / 6,54 | 331151 | 0,36 | 16 bis 27 | 0,04 / 0,35 | 19211 | 0,9 bis 1,6 |
| Entdecken Rezept | 1,78 / 3,91 | 249336 | 0,58 | 12 bis 21 | 0,44 / 1,47 | 54041 | 2,6 bis 4,4 |
| Entdecken Schritt | 1,95 / 3,55 | 255907 | 0,53 | 13 bis 21 | 0,95 / 2,40 | 82139 | 4,0 bis 6,8 |
| Timeralarm | 1,00 / 1,31 | 384000 | 0,12 | 19 bis 32 | | | |

Die übrigen Seiten liegen beim Wechsel zwischen 0,8 und 2,2 ms (PC) und
zeigen kein Gewicht. Die vollständige Tabelle schreibt `--messen`.

Was daraus folgt:

- Jedes Bild beim Überblenden zeichnet den ganzen Schirm (384000 Pixel).
  Geschätzt 19 bis 32 ms je Bild auf dem Gerät, also mehr als der Bildtakt
  von 15 ms: Die 140 ms Überblenden schaffen dort vermutlich nur 5 bis 7
  statt 9 Bilder. Am Gerät zu prüfen.
- Die schwerste Seite beim Wiegen ist Vorrat (128000 Pixel je neue Zahl,
  die 200-px-Ziffern mit `zahl_einheit_mittig()` werden bei jeder Änderung
  in voller Breite neu gezeichnet), danach Wiegen (93000) und Stück
  (85000). Geschätzt 4 bis 11 ms je Bild, das passt in 15 ms.
- Entdecken Rezept und Schritt zeichnen das Foto mit jeder Zahl neu (siehe
  nächster Abschnitt). Auf dem Gerät ist das Foto 800 × 480 groß
  (`?b=800&h=480`) und wird beim Zeichnen auf 300 × 224 bzw. 320 × 240
  verkleinert; das Verkleinern ist in der Schätzung nicht enthalten und
  dürfte die teuerste Einzelarbeit sein.

## Neu gezeichnet ohne Änderung

In 300 ms Ruhe sollte kein Bild entstehen. Diese Stände zeichnen trotzdem
mit jedem Bildtakt neu (20 Bilder in 300 ms):

| Stand | Bereich x1,y1 bis x2,y2 | Pixel je Bild | Ursache |
|---|---|---:|---|
| wiegen-an-styr | 541,384 bis 767,459 | 17252 | `lv_obj_set_style_text_color()` auf "An Styr" bei jedem Zeigen |
| stueck | 32,192 bis 767,275 | 57792 | Textfarbe der vier Referenzknöpfe bei jedem Zeigen |
| entdecken-liste, -langer-titel, -offline-cache | 32,94 bis 781,358 | bis 182920 | `lv_image_set_src()`, Schrift und Zeilenabstand bei jedem Zeigen |
| entdecken-rezept | 32,102 bis 331,325 | 67200 | `lv_image_set_src()` bei jedem Zeigen |
| entdecken-rezept-ohne-foto | 22,11 bis 479,202 | 40688 | Breite der Zutatennamen bei jedem Zeigen |
| entdecken-schritt | 32,108 bis 351,347 | 76800 | `lv_image_set_src()` bei jedem Zeigen |
| einrichten-wlan | 667,92 bis 729,368 | 15372 | Schrift der WLAN-Symbole bei jedem Zeigen |
| einrichten-wlan-suche | 38,90 bis 601,152 | 35532 | Farbe von "Suche läuft" wechselt zweimal je Zeigen |

LVGL zeichnet ein Objekt neu, sobald eine Stil-Eigenschaft gesetzt wird,
auch mit demselben Wert. Bei abgeschnittenen Texten (`LV_LABEL_LONG_MODE_DOTS`)
schreibt LVGL die Punkte in den Text, `text_setzen()` fand den Text dann nie
gleich (langer Titel in Entdecken, Zutaten in Entdecken Rezept). Das kostet
auf dem Gerät Rechenzeit und Strom, ohne dass sich etwas ändert.

Behoben mit den Setzern `schrift_setzen()`, `zeilenabstand_setzen()`,
`foto_setzen()` und `zeile_hinweis()` in `stil.c` und einer Prüfsumme des
zuletzt gesetzten Textes in `text_setzen()`. Danach zeichnet kein Stand in
Ruhe neu, alle 68 Bilder bleiben byte-gleich. Mit neuem Gewicht je Messung
zeichnen die betroffenen Seiten danach deutlich weniger:

| Seite | Pixel je Bild vorher | nachher | Gerät ms nachher (Schätzung) |
|---|---:|---:|---|
| Stück | 85443 | 46315 | 2,3 bis 3,8 |
| Entdecken Liste | 19211 | 7344 | 0,4 bis 0,6 |
| Entdecken Rezept | 54041 | 9119 | 0,4 bis 0,8 |
| Entdecken Schritt | 82139 | 8944 | 0,4 bis 0,7 |

## Verzug (Takte des Geräts)

Mittel / Maximum in ms, in Klammern in Bildern zu 15 ms. "Kern" ist die
Zeit von der ersten Messung mit der neuen Last, bis der Kern das Gewicht
auf ±1 g hat (Filter und Anzeige-Hysterese); "Oberfläche" von dort bis
zum ausgegebenen Bild. "bis zum Bild" zählt ab der Laständerung bzw. ab
dem Loslassen.

| Szenario | bis zum Bild | davon Kern | davon Oberfläche | erste Reaktion | Druckbild |
|---|---|---|---|---|---|
| Last 0 auf 500 g, Sprung | 45 / 57 (3,0 / 3,8) | 25 / 25 | 7 / 13 (0,5 / 0,9) | 45 / 57 | |
| Last 0 auf 500 g, Platte schwingt (5 Hz, Dämpfung 0,3) | 451 / 602 | 431 / 575 | 7 / 14 | 46 / 65 | |
| Last 0 auf 5 g, Sprung | 44 / 57 (2,9 / 3,8) | 25 / 25 | 6 / 13 | 44 / 57 | |
| Einschütten 0 bis 500 g in 1 s | 40 / 58 nach dem Ende | | | 46 / 65 | |
| Tipp auf "Entdecken" | 47 / 55 (3,1 / 3,7) | | | | 7 / 15 (0,5 / 1,0) |
| Tipp auf die Zahl (Tara) | 314 / 330 (20,9 / 22,0) | | | | keins |
| Drehen in Werkzeuge | 13 / 23 (0,9 / 1,5) | | | | |
| Knopf kurz (Tara) | 56 / 71 (3,7 / 4,7) | | | | |

Beim Einschütten läuft die Zahl der Last im Mittel 32 ms hinterher
(höchstens 40 ms).

Gegen die Forderungen:

- Die Zahl folgt einem Sprung nach 45 ms im Mittel, höchstens 57 ms, also
  innerhalb von 150 ms. Davon sind bis zu 25 ms das Warten auf die nächste
  Messung, 25 ms Filter (Median über drei Werte) und bis 13 ms Oberfläche.
  Mit einer schwingenden Platte bestimmt das Ausschwingen die Zeit bis
  ±1 g, die erste Reaktion kommt weiter nach 46 ms.
- Touch: Der gedrückte Knopf erscheint im nächsten oder übernächsten Bild
  (höchstens 15 ms). Die Folge eines Tipps (neue Seite) kommt nach 47 ms,
  davon 25 ms, bis LVGL die Überblende-Animation startet.
- Ein Tipp auf die Zahl tariert erst nach 280 ms (`DOPPELDIPP_MS`, Frist
  für den Doppeltipp) und zeigt bis dahin nichts: kein Druckzustand auf der
  Zahl.
- Drehen erscheint nach 13 ms im Mittel, höchstens 23 ms (1,5 Bilder):
  Die Bedienaufgabe fragt den Drehgeber nur alle 10 ms ab, die
  Bildschirmaufgabe wartet bis 15 ms. "Nächstes Bild" ist damit nicht immer
  erreicht.
- Der Knopf tariert 56 ms nach dem Loslassen: 30 ms Entprellen, dann
  wartet die Tara auf die nächste Messung.

## Web-Demo (Chromium ohne Fenster, PC)

Acht Lastsprünge auf 500 g und zurück, sechsmal Drehen, zwölf Tipps auf
Entdecken und Wiegen, viermal Werkzeuge mit Drehen (Skript außerhalb des
Repos, Playwright). Die Demo läuft im Takt von `requestAnimationFrame`
(60 Hz).

| Was | Anzahl | Mittel ms | max ms |
|---|---:|---:|---:|
| Bild auf Wiegen | 1028 | 1,01 | 3,30 |
| Bild auf Entdecken Liste | 427 | 1,02 | 3,00 |
| Bild auf Werkzeuge | 57 | 1,49 | 3,10 |
| Touch bis zum nächsten Bild mit Änderung | 20 | 46,7 | 167,8 |
| Drehen bis Bild | 22 | 8,8 | 17,2 |
| Last bis Zahl ±1 g (Platte der Demo schwingt) | 16 | 390,0 | 400,7 |
| Foto dekodieren (PNG, Hauptfaden) | 1 | 5,4 | 5,4 |
| Antwort des gespielten Styr (mit Dekodieren) | 2 | 3,5 | 6,5 |

Ein Tipp auf den Griff oder eine Fläche ohne Druckzustand zeigt erst die
Folge (neue Seite), daher die langen Touch-Zeiten.

Derselbe Ablauf nach der Korrektur der Neuzeichnungen (unten) und mit der
8-kg-Zelle: 420 statt 1028 Bilder auf Wiegen ("An Styr" wurde in Ruhe neu
gezeichnet), 81 statt 427 auf Entdecken Liste (das Foto). Die Verzüge
bleiben gleich (Drehen 8,1 / 15,7 ms, Touch 47,5 / 185,0 ms, Last
384,7 / 397,4 ms).

## Was die Bildschirmaufgabe blockieren kann

Auf dem Gerät zeichnet die Aufgabe "bildschirm" (`main/bildschirm.c`).
Netz und NVS laufen in eigenen Aufgaben; auf die Bildschirmaufgabe wirken
sie über die Sperre des Ablaufs (`geraet_sperren()`) und die Sperre von
LVGL.

| Stelle | Was wartet | Wie lange |
|---|---|---|
| `main/bildschirm.c:200` | Bildschirmaufgabe wartet ohne Frist auf `geraet_sperren()`, solange Messung, Bedienung oder Netz den Ablauf halten | PC: Messung und Takt unter 0,01 ms, `ablauf_sicht` unter 0,01 ms, Rezeptliste mit 20 Rezepten lesen 0,02 ms (max 0,18 ms). Gerät: nicht gemessen |
| `main/netz.c:614`, `:630` | JSON von Rezeptliste und Rezept wird unter `geraet_sperren()` gelesen | wie oben, Lesen ist kurz; der Netzverkehr selbst liegt außerhalb der Sperre |
| `main/bildschirm.c:200` bis `:212` | umgekehrt: Die Bildschirmaufgabe hält den Ablauf, während sie eine Seite baut; so lange wartet die Messaufgabe (Priorität 10) | Aufbau PC meist unter 0,6 ms, einmal 12 ms (Werkzeuge im Verzugslauf); Gerät nicht gemessen. Über 25 ms ginge eine Messung des CS1237 verloren |
| `main/bildschirm.c:158` | `esp_lcd_panel_draw_bitmap()` kopiert jeden Streifen in den Bildspeicher im PSRAM, im Takt der Ausgabe | Schätzung 6 ms je volles Bild |
| `components/beruehrung/beruehrung.c:63`, `:74`, `:79` | Touch über I2C im Lesen von LVGL, Frist 20 ms je Übertragung (GT911: zwei) | normal unter 1 ms (Schätzung), bei hängendem Bus bis 40 ms |
| `main/netz.c:535` | Netzaufgabe wartet bis 500 ms auf die Sperre von LVGL, um ein neues Foto zu setzen; der Hardware-Dekoder läuft vorher in der Netzaufgabe | blockiert die Bildschirmaufgabe nicht; danach baut sie die Seite mit Foto neu (Aufbau oben) |
| `main/geraet.c:97`, `:100`, `:159` | NVS schreiben (Einstellungen, Abgleich, Nullpunkt) | in Bedienung und Messung, ohne Sperre des Ablaufs; mit `CONFIG_SPIRAM_XIP_FROM_PSRAM` laufen die anderen Aufgaben weiter. Nicht gemessen |
| `oberflaeche/oberflaeche.c:105` | Tara nach einem Tipp auf die Zahl erst nach 280 ms (Doppeltipp) | gewollt, siehe Verzug |
| Web: `oberflaeche/web/styr.c:550` | PNG dekodieren auf dem Hauptfaden | 5,3 ms (PC, WebAssembly) |
| Web: `oberflaeche/web/haupt.c:478` | localStorage schreiben auf dem Hauptfaden | nicht ausgelöst; synchron, Dauer hängt vom Browser ab |

## Prüfung der Anordnung (ctest `layout`)

`oberflaeche/simulator/layout.c` ist eine Tabelle aus Seiten, Reihen von
Zuständen und benannten Elementen (Felder von `ansicht`). Jedes Element hat
einen Anker: fest, links (linke Kante und Mitte in der Höhe), rechts oder
mitte. Für Zahlen gilt rechts: Die Einerstelle steht fest, wie auf einer
Waage üblich, die Einheit dahinter ebenso. Dazu prüft sie auf jeder Seite
und in jedem Zustand die Zonen aus `stil.h`, die Ziffernbreiten aller
Schriften und ob jedes antippbare Element beim Drehen einen sichtbaren
Fokus bekommt (wie der Knopf eine Seite bewegt, steht in der Tabelle nach
`kern/ablauf.c`).

Die 57 heutigen Befunde stehen in
`oberflaeche/simulator/layout-erwartet.txt`. Der ctest schlägt fehl, wenn
ein neuer dazukommt oder ein bekannter verschwindet; dann die Zeile
streichen. `layout --bericht datei.md` schreibt alle Befunde mit
Koordinaten.

Ziffern: In allen sechs Schriften sind 0 bis 9 gleich breit (200 px: 120,
112 px: 67, 48: 29, 36: 22, 34: 20, 28: 17), das Minus in der 200-px-Zahl
auch (120). Kein Befund.

Verschoben:

| Seite | Reihe | Was sich bewegt |
|---|---|---|
| Wiegen | Ziffern 9 bis −1000 g | Zahl und Einheit sind gemeinsam zentriert: Mit jeder Stelle springen beide um eine halbe Ziffer (60 px) |
| Wiegen | Einheit g, kg, ml, oz | Zahl und Einheit springen mit der Breite der Einheit |
| Wiegen | Statussymbole | Das Stumm-Symbol rückt 56 px nach links, wenn die Akkuwarnung kommt |
| Wiegen | Timer startet | Die Meldung "Styr antwortet nicht" rückt hinter den Timer (135 px) |
| Kochen Ziel | Ziffern | Zahl linksbündig: Die Einheit wandert mit jeder Stelle nach rechts |
| Kochen Ziel, Kochen Text | Timer startet | "1 / 2" bzw. "4 / 9" rechts im Kopf rückt vor den Timer |
| Kochen Text | Foto kommt | Der Text springt von voller Breite in die rechte Spalte und von 48 auf 36 px |
| Vorrat, Abgleich leer, Abgleich Gewicht, Zuwiegen | Ziffern | wie Wiegen bzw. Kochen Ziel |
| Einstellungen, Ton | Wert 0 bis 100 % | Zahl und "%" zentriert, springen mit jeder Stelle |
| Timer | 0:09 bis 1:00:00 | Zeit zentriert, springt mit jeder Stelle |
| Entdecken Liste | Foto kommt | Titel springt von voller Breite in die rechte Spalte |
| Entdecken Liste | langer Titel | Titel und Dauer/Portionen rücken nach oben bzw. unten |
| Entdecken Schritt | Foto kommt | Text springt in die rechte Spalte |

Zonen:

| Seite | Was |
|---|---|
| Wiegen | Griffstrich unten (y 462 bis 466) liegt unter der Fußzeile |
| Kennwort, Adresse, Koppelcode | Eingabefeld (y 78 bis 126) über Kopf und Inhalt, Tastatur (y 188 bis 479) über Inhalt und Fuß |
| Laden | Blitz-Symbol (y 58 bis 98) über Kopf und Inhalt, Ladebalken bis y 379 |
| Zuwiegen | bei −1000 g ragt die Einheit rechts aus dem Schirm (x 791 bis 819) |
| Timeralarm | Glocke (y 48 bis 88) über Kopf und Inhalt |

Drehknopf ohne sichtbaren Fokus:

| Seite | Nicht erreichbar |
|---|---|
| Wiegen | Zahnrad, Zahl (Tara), Entdecken, Griff; Drehen wechselt die Einheit |
| Kochen Ziel | Zahl, Zurück, Tara, Beenden, Weiter; Drehen wählt die Zutat |
| Kochen Text | Beenden |
| Vorrat | Übernehmen |
| Einstellungen | Hoch, Runter, Fertig |
| WLAN | Abbrechen, Neu suchen |
| Werkzeuge | Schließen, Tara bzw. Skalieren |

Was der Knopf durch Drücken ersetzt (Tara auf Wiegen, Übernehmen im
Vorrat), steht trotzdem in der Liste: Ob das reicht, entscheidet die
Neugestaltung.

## Was ohne Gerät offen bleibt

- Bildzeiten auf dem ESP32-S31: Die Schätzungen oben nehmen 15 bis 30
  Mpx/s an. Mit "Oberfläche messen" in menuconfig schreibt das Testboard
  dieselbe Tabelle alle 10 s auf die serielle Schnittstelle.
- Verkleinern der 800 × 480 großen Fotos beim Zeichnen.
- Wie lange die Bildschirmaufgabe auf `geraet_sperren()` wartet und wie
  lange I2C beim Touch braucht.
- Ob Flash-Schreiben die Anzeige stört (Bildspeicher im PSRAM).

## Nach der Neugestaltung, Teil 1 (2026-12-21)

Wiegen, Kochen, Vorrat, Einstellungen und Ton in der Gestaltung
"Füllstand", gleiche Methode (`simulator --messen`, PC, Release).

| Seite | Pixel je neue Zahl vorher | nachher | Gerät ms nachher (Schätzung) |
|---|---:|---:|---|
| Wiegen | 92708 | 83529 | 4,1 bis 6,9 |
| Kochen Ziel | 63438 | 106247 | 5,2 bis 8,7 |
| Vorrat | 127803 | 80834 | 4,0 bis 6,7 |

Die Ziffern sind 252 statt 200 px hoch. Neu gezeichnet werden nur die
Ziffernzellen, die sich ändern (`bausteine.c`), und beim Füllstand nur der
Streifen zwischen altem und neuem Stand über die volle Breite; deshalb
zeichnet Kochen Ziel mehr als vorher (Zahl und Füllstand ändern sich mit
jeder Messung). In Ruhe zeichnet keine Seite neu.

Ein Tipp auf die Zahl zeigt jetzt nach 8 ms im Mittel (höchstens 15 ms)
das Druckbild: Die Zahl dunkelt ab, bis Tara nach der Frist für den
Doppeltipp ausgelöst wird (weiter 314 ms bis zur Null).
