# Display der Styr-Waage

Stand 18.12.2026. Klasse wie entschieden: 4,3 Zoll IPS, 800 × 480, paralleles RGB über 40-poliges FPC mit 0,5 mm Raster, kapazitiver Touch, mindestens 500 cd/m².

## Ergebnis

Gewählt ist **Newhaven NHD-4.3-800480CF-ASXP-CTP** (Revision Rev3A). Es ist das einzige Panel dieser Klasse, das mehr als 500 cd/m² hat, ein vollständiges Datenblatt mit Timing und Zeichnung mitbringt und sich online in 5 und 100 Stück bestellen lässt.

- Helligkeit 1020 cd/m² typisch, 816 cd/m² mindestens (Datenblatt, PDF-Seite 6).
- Display über ein 40-poliges FPC, Touch über ein zweites, 6-poliges FPC mit 1,0 mm Raster.
- Preis 50,70 € bei Newhaven, 65,74 € bei DigiKey, jeweils ohne Mengenrabatt.
- Angeschlossen an das ESP32-S31-WROOM-3 über den IO-MUX-Satz für RGB565 (docs/modul.md), mit DE, HSYNC und VSYNC. Hintergrundlicht über TPS61169 (docs/bauteile.md). Schaltung und Pinbelegung in platine/README.md.

Offen bleibt der Pixeltakt am S31 (Abschnitt Risiken).

Datenblatt: `NHD-4.3-800480CF-ASXP-CTP.pdf` von Newhaven Display (Quelle in [datenblaetter/LIESMICH.md](datenblaetter/LIESMICH.md)), Revision 11 vom 18.05.2026, 19 Seiten. Seitenangaben unten sind PDF-Seiten (die gedruckte Blattnummer ist eins kleiner). 3D-Modell (STEP): https://newhavendisplay.com/content/3D/NHD-4.3-800480CF-ASXP-CTP.zip

## Geprüfte Panels

| Panel | Helligkeit | Warum nicht |
|---|---|---|
| **Newhaven NHD-4.3-800480CF-ASXP-CTP** | 1020 cd/m² | gewählt |
| Crystalfontz CFAF800480H0-043SC (ST7262, FT5446) | 850 cd/m² | Bestellung beim Hersteller gesperrt („evaluating a touch screen quality concern“), keine Händler |
| CDTech S043HWV94ES-DC46 (HX8664 + HX8264, GT911) | 850 cd/m² | Preis und Menge nur auf Anfrage |
| Startek KD043WVFPA051-02-C030A (ST7262, FT5436) | 1100 bzw. 1137 cd/m² (Seite widerspricht sich) | Preis nur auf Anfrage, kein Datenblatt zum Herunterladen |
| Panel im Waveshare ESP32-S3-Touch-LCD-4.3B | 550 cd/m² | wird nicht einzeln verkauft (keine Teilenummer gefunden) |
| BuyDisplay ER-TFT043A1-7 (ST7262E43, FT5206) | 350 cd/m² | zu dunkel; billigste Rückfallebene |
| Jingcai JC8048B043C_I (Panel des Sunton-Boards) | 350 cd/m² laut displaysmodule.com | zu dunkel |
| Elecrow CrowPanel Advance 4.3 | 400 cd/m² | zu dunkel, Panel nicht einzeln |
| Riverdi RVT43HLTNWC00 | 800 cd/m² | nur 480 × 272 |
| BuyDisplay ER-TFT043A2-3 | | nur 480 × 272 |

Quellen: Herstellerseiten crystalfontz.com (CFAF800480H0-043SC), cdtech-display.com (S043HWV94ES-DC46), lcdlcd.com (Startek), docs.waveshare.com/ESP32-S3-Touch-LCD-4.3B, buydisplay.com (ER-TFT043A1-7), displaysmodule.com (JC8048B043C_I), github.com/Elecrow-RD (CrowPanel Advance 4.3), riverdi.com.

Rückfallebene, falls Newhaven an Pixeltakt oder Preis scheitert: BuyDisplay ER-TFT043A1-7 mit kapazitivem Touch (Steckerversion). Preise laut buydisplay.com: Panel 13,39 USD ab 1 Stück, 11,95 USD ab 100 Stück, Touch-Aufpreis 6,30 USD. Ab 10 Stück gibt es die erste Staffel, für 5 Stück gilt der Einzelpreis. Versandkosten nennt die Seite erst im Warenkorb. Es verfehlt das Helligkeitsziel deutlich.

## Bezugsquellen und Preise

Preise ohne Mehrwertsteuer, abgerufen am 18.12.2026.

| | Newhaven Display (Hersteller) | DigiKey (digikey.de) |
|---|---|---|
| Teilenummer | NHD-4.3-800480CF-ASXP-CTP | 757-NHD-4.3-800480CF-ASXP-CTP-ND |
| Lagerbestand | 1285 | 378, Lieferzeit Hersteller 18 Wochen |
| 1 Stück | 50,70 € | 65,74 € |
| 5 Stück | 253,50 € (5 × 50,70) | 328,70 € (5 × 65,74) |
| 100 Stück | 5.070 € (100 × 50,70) | 6.574 € (100 × 65,74) |
| Mengenrabatt | keiner angezeigt | keine Staffel angezeigt |
| Versand nach DE | EXW ab Werk, Kosten trägt der Käufer, Betrag nicht genannt (shipping-policy) | laut Hilfeseite „Lieferzeit und Kosten“ frei ab 75 €, darunter 25 €; mit UPS/FedEx DDP, Zoll und Steuer zahlt DigiKey |

Weitere Händler aus der Suche, nicht selbst geprüft: TME 62,47 USD bei 7 Stück Lager, RS nicht vorrätig, Luna Electronic 54,00 € nicht vorrätig, Hawk USA 67,50 USD ab 100 Stück. Mouser war nicht abrufbar.

Für 100 Stück lohnt eine Anfrage bei Newhaven, die Seite hat ein Feld „Quantity Needed?“, aber keine Staffelpreise.

## 40-poliges FPC: Belegung

Quelle: Datenblatt PDF-Seite 4 (Zeichnung) und PDF-Seite 5 (Pin Description).

| Pin | Name | Funktion laut Datenblatt | Anschluss an der Styr-Platine |
|---|---|---|---|
| 1 | LEDK (LED-) | Kathode Hintergrundlicht | TPS61169 FB, RSET 5,1 Ω |
| 2 | LEDA (LED+) | Anode Hintergrundlicht, 24,0 V bei 40 mA | Ausgang TPS61169 |
| 3 | GND | Masse | GND |
| 4 | VDD | Versorgung LCD und Logik, 3,3 V | +3V3_LCD hinter Schalter Q5 und Messbrücke R71 |
| 5–12 | R0–R7 | Rot | R3–R7 an GPIO19, 33–36; R0–R2 an R5–R7 gebrückt |
| 13–20 | G0–G7 | Grün | G2–G7 an GPIO13–18; G0–G1 an G6–G7 gebrückt |
| 21–28 | B0–B7 | Blau | B3–B7 an GPIO8–12; B0–B2 an B5–B7 gebrückt |
| 29 | GND | Masse | GND |
| 30 | CLK | Pixeltakt | GPIO40 |
| 31 | DISP | Display an/aus | GPIO24, 100 kΩ nach GND |
| 32 | HSYNC | Zeilensynchronisation | GPIO44 |
| 33 | VSYNC | Bildsynchronisation | GPIO45 |
| 34 | DEN | Data Enable | GPIO43 |
| 35 | BIST | Selbsttest, „1“ an, „0“ Normalbetrieb (Standard) | GND |
| 36 | GND | Masse | GND |
| 37–40 | NC | nicht belegt | offen |

Pin 35 heißt in der Zeichnung (S. 4) „NC“, in der Pin-Tabelle (S. 5) „BIST“. Auf GND legen erfüllt beides.

Alle Daten-, Takt- und Steuerleitungen haben 22 Ω in Serie direkt am Modul. Auf der Platine trägt Steckerpad p den Kabelpin 41 − p (Herleitung mit Skizze in platine/README.md).

## Kabel: Kontaktseite und Austritt

Quelle: Zeichnung PDF-Seite 4, Steckerempfehlung PDF-Seite 4 und 5.

- Beide Kabel kommen an der unteren Längsseite (105,5 mm) aus dem Modul und sind in der Zeichnung flach nach unten ausgelegt.
- Das 40-polige Kabel hat seine Kontakte **auf der Sichtseite**, wenn es flach liegt: Die Vorderansicht zeigt die Kontakte, die Rückansicht an derselben Stelle die Versteifung. Das 6-polige Touch-Kabel hat die Kontakte **auf der Rückseite**: Die Rückansicht zeigt die Pins 6 bis 1. Das passt zu Newhavens Steckerempfehlung: Molex 54104-4031 „Top Contact“ für das Display, Molex 52271-0679 „Bottom Contact“ für den Touch (S. 5), also beide Kabel flach auf eine Platine, deren Bestückungsseite zum Betrachter zeigt.
- Pin 1 des 40-poligen Kabels liegt in der Vorderansicht links.
- Lage: Die Rückansicht bemaßt 18,75 ± 0,5 mm von der Modulkante bis zur Kabelkante, das ist in der Vorderansicht die linke Kante. Die Vorderansicht nennt zusätzlich 37,28 ± 0,4 mm vom linken Rand, der Bezugspunkt dieses Maßes ist in der Zeichnung nicht eindeutig. Am Muster nachmessen.
- Länge über die Unterkante hinaus: 44,6 ± 0,4 mm (Vorderansicht) bzw. 45,67 ± 0,5 mm (Rückansicht). Die beiden Maße haben verschiedene Bezugslinien, am Muster nachmessen.
- Steckende: Breite 20,5 ± 0,1 mm, 40 Kontakte im Raster 0,5 ± 0,05 mm, Kontaktbreite 0,3 ± 0,05 mm, Mitte Pin 1 bis Mitte Pin 40 19,5 ± 0,05 mm, Dicke 0,3 ± 0,03 mm, Kontaktlänge 3,5 ± 0,5 mm.
- Auf dem Kabel sitzt hinter dem Modul ein Bauteilbereich mit PI-Versteifung, höchstens 1,20 mm dick. Dort nicht knicken. Eine zulässige Biegeradius-Angabe fehlt im Datenblatt (offen).
- Touch-Kabel: 6 Kontakte im Raster 1,0 ± 0,05 mm, Kontaktbreite 0,7 ± 0,05 mm, Kontaktlänge 2,7 ± 0,3 mm, Laschenbreite 7 ± 0,1 mm, Dicke 0,3 ± 0,03 mm. Es liegt in der Vorderansicht rechts neben dem 40-poligen Kabel.

## Touch-FPC

Quelle: PDF-Seiten 4, 5, 6, 7, 16, 17, 18.

| Pin | Name | Funktion |
|---|---|---|
| 1 | VDD | 3,3 V |
| 2 | GND | Masse |
| 3 | SCL | I2C-Takt, braucht Pull-up |
| 4 | SDA | I2C-Daten, braucht Pull-up |
| 5 | /INT | Interrupt zum Host, braucht Pull-up |
| 6 | /RESET | Reset, aktiv low, „Do not tie to VDD“ |

- Controller FocalTech FT5426G (S. 7), I2C bis 400 kHz (S. 16).
- I2C-Adresse 0x38 (7 Bit). Das Datenblatt schreibt im Beispielcode 0x70 zum Schreiben und 0x71 zum Lesen (S. 18). Der Touch hat einen eigenen I2C-Bus (GPIO20/21).
- Versorgung 2,7 bis 3,6 V, typisch 11,5 mA im Betrieb, 1,0 µA im Ruhezustand (S. 6). Pegel VIH ab 0,7 × VDD, VIL bis 0,3 × VDD.
- Reset mindestens 1 ms, Meldungen frühestens 200 ms nach Reset oder Einschalten (S. 17). Anmerkung dort: „If Reset is tied to VDD data corruption can occur“.

## Hintergrundlicht

Quelle: PDF-Seiten 4 und 6.

- 16 weiße LEDs in 2 Strängen zu je 8 in Reihe (LED-Schaltbild S. 4). Das FPC führt nur LEDA und LEDK, die Stränge liegen also parallel. Wie sich der Strom auf die Stränge teilt, steht nicht im Datenblatt.
- Strom 40 mA typisch (30 bis 50 mA) bei 25 °C.
- Spannung 24,0 V typisch, 22,4 bis 27,2 V bei 40 mA. Das sind 2,8 bis 3,4 V je LED.
- Helligkeit 1020 cd/m² typisch, 816 cd/m² mindestens, gemessen bei 40 mA. „Luminance is directly related to Backlight Supply Current.“
- Lebensdauer bis halbe Helligkeit 30.000 h mindestens, 50.000 h typisch.
- Kontrast 800 typisch, Blickwinkel 80° in alle Richtungen bei CR ≥ 10, Reaktionszeit 30 ms typisch.

Treiber auf der Platine: TPS61169 (C71045), Überspannungsschutz 36 bis 39 V, 204 mV / 5,1 Ω = 40 mA, Helligkeit über PWM an CTRL (GPIO25). Der zuerst geplante MT9284 treibt höchstens 7 LEDs und schaltet bei 28 V ab; er wäre mit 27,2 V zu knapp gewesen.

## Versorgung und Logikpegel

Quelle: PDF-Seite 6.

- VDD 2,8 / 3,3 / 3,5 V (min / typ / max).
- IDD bei 3,3 V: 80 / 160 / 240 mA.
- Eingänge: VIH 0,7 × VDD bis VDD, VIL GND bis 0,3 × VDD. Bei 3,3 V passt das zu den 3,3-V-Ausgängen des ESP32-S31.
- VDD-Anstieg von 0 auf 90 % in höchstens 20 ms (PDF-Seite 12).
- Einschaltfolge PDF-Seite 13: Das Diagramm zeigt STBYB (DISP) beim Einschalten durchgehend high und beim Ausschalten zuerst low. DISP liegt an GPIO24 mit 100 kΩ nach GND: bis die Firmware startet Standby, danach steuert sie die Folge. Die Logikversorgung schaltet Q5 (AO3401A) mit sanftem Anlauf; ohne Ansteuerung ist sie an. Die Firmware lässt sie auch im Tiefschlaf an und schickt das Panel über DISP in Standby (siehe docs/modul.md, GPIO36).

## Timing

Quelle: PDF-Seiten 11 und 12.

| Größe | Min | Typ | Max | Einheit |
|---|---|---|---|---|
| Pixeltakt DCLK | **28,2** | 29,2 | 46,5 | MHz |
| Zeile gesamt Th | 908 | 928 | 1088 | DCLK |
| Zeile sichtbar | | 800 | | DCLK |
| HSYNC-Puls Thw | 1 | 48 | 87 | DCLK |
| HSYNC Back Porch Thbp | 87 | 40 | 1 | DCLK |
| HSYNC Front Porch Thfp | 20 | 40 | 200 | DCLK |
| Bild gesamt Tv | 517 | 525 | 712 | Zeilen |
| Bild sichtbar | | 480 | | Zeilen |
| VSYNC-Puls Tvw | 1 | 1 | 3 | Zeilen |
| VSYNC Back Porch Tvbp | 31 | 31 | 29 | Zeilen |
| VSYNC Front Porch Tvfp | 5 | 13 | 200 | Zeilen |

- Fest vorgegeben: Thw + Thbp = 88 DCLK und Tvw + Tvbp = 32 Zeilen. Die Spalten Min/Max der Back Porch sind deshalb gegenläufig.
- Setup- und Hold-Zeiten für Daten, DEN, HSYNC, VSYNC je 8 ns, Taktperiode mindestens 20 ns, Tastverhältnis 40 bis 60 % (S. 12).
- Das Panel übernimmt die Daten an der **fallenden** Flanke von CLKIN (Diagramm S. 12). In ESP-IDF heißt das `pclk_active_neg = false`, damit der ESP an der steigenden Flanke ausgibt. Diese Zuordnung ist aus der IDF-Beschreibung des Flags abgeleitet und am Testboard zu prüfen. Das Sunton-Board fährt sein ST7262-Panel mit `pclk_active_neg = true`.
- Bildwiederholrate des Panels: typisch 928 × 525 = 487.200 Takte je Bild, bei 29,2 MHz also 60 Hz. Mit dem kleinsten Rahmen (908 × 517) und dem Mindesttakt 28,2 MHz sind es 60 Hz.
- **DE-Modus:** Das Datenblatt zeigt ein Zeitdiagramm „DE mode“ neben „HV mode“ (S. 11 und 14), sagt aber nicht, wie der Modus gewählt wird und ob HSYNC/VSYNC dann auf GND dürfen. Beim ST7262 (anderer Treiber) wählt man DE-Modus mit HSYNC und VSYNC auf GND (ST7262E43-Datenblatt S. 49). Für den EK79716B im Newhaven-Panel ist das **offen**: bei Newhaven anfragen und am Testboard prüfen (Abschnitt Testboard).

## Treiber-IC und Initialisierung

- Source-Treiber EK79716B, Gate-Treiber EK73002AB2 (PDF-Seite 7). Bis Revision 9 war es ein anderer Treiber, gewechselt mit Revision 10 vom 10.04.2026 (Revisionsliste S. 3).
- Das FPC hat keine SPI-Leitungen und das Datenblatt beschreibt keine Register für das TFT. Eine SPI-Initialisierung ist nicht nötig. Die Register-Seiten (S. 8 bis 10) betreffen nur den Touch-Controller.
- Eingebaute EMI-Abschirmung (S. 4).

## RGB565 an einem 24-Bit-Panel

Das Newhaven-Datenblatt sagt dazu nichts. Die Platine nutzt 16 Datenleitungen (RGB565, IO-MUX-Satz des S31). Angeschlossen sind die oberen Bits:

| Farbe | an den ESP (16 Leitungen) | übrig |
|---|---|---|
| Rot | R3–R7 (Pins 8–12) | R0–R2 (Pins 5–7) |
| Grün | G2–G7 (Pins 15–20) | G0–G1 (Pins 13–14) |
| Blau | B3–B7 (Pins 24–28) | B0–B2 (Pins 21–23) |

Für die übrigen acht Leitungen gibt es zwei Wege:

- Auf GND: Vollweiß wird 248/255 je Kanal statt 255. Das ist der definierte und einfachste Weg.
- An die oberen Bits brücken (R0–R2 an R5–R7, G0–G1 an G6–G7, B0–B2 an B5–B7): Weiß wird volles 255, die Stufen bleiben gleichmäßig.

Gebaut: an die oberen Bits gebrückt. Offene CMOS-Eingänge wären undefiniert.

## Maße

Quelle: Zeichnung PDF-Seite 4, Toleranz ohne Angabe ± 0,3 mm.

| Maß | Wert |
|---|---|
| Umriss | 105,5 ± 0,2 × 67,2 ± 0,2 mm |
| Dicke gesamt | 4,70 ± 0,30 mm (TFT 2,95 ± 0,20, Kleber 0,30, Touch mit Deckglas 1,45 ± 0,10) |
| Sichtfläche Touch (CTP VA) | 96,1 ± 0,15 × 54,80 ± 0,15 mm |
| Aktive Fläche TFT | 95,04 × 53,86 mm |
| Rand bis Touch-Sichtfläche | links und rechts je 4,70 mm, oben 3,80 mm, unten 8,60 mm (aus den Maßen gerechnet) |
| Rand bis aktive Fläche | links und rechts je 5,23 mm, oben 4,18 mm, unten 9,16 mm |
| Mitte aktive Fläche | 52,75 mm von links, 31,11 mm von oben |
| Bauteilbereich auf dem FPC hinter dem Modul | höchstens 1,20 mm |

Die Ränder sind ungleich: Die aktive Fläche sitzt 2,49 mm über der Mitte des Umrisses (31,11 statt 33,6 mm von oben), unten ist der breite Rand, an dem die Kabel austreten.

Das Deckglas hat kein eigenes Maß in der Zeichnung. Der Umriss 105,5 × 67,2 ist das größte Maß des Moduls, das Glas steht also nicht über das TFT hinaus. Es ist größer als die aktive Fläche, mit schwarzem Rand („Black Silk“). Für den Einbau heißt das:

- Bündig von vorn: Tasche in der Front mindestens 105,9 × 67,6 mm (Umriss plus Toleranz), Tiefe 4,70 ± 0,30 mm. Das Modul liegt hinten auf einem Absatz auf, der nur die TFT-Rückseite berührt und das FPC am unteren Rand freilässt.
- Von hinten geklebt: Fensteröffnung höchstens 96,1 × 54,8 mm, die Klebefläche ist der schwarze Rand mit 3,80 mm oben und 4,70 mm an den Seiten. Das Glas liegt dann um die Wandstärke zurück, nicht bündig.

Ein überstehendes Deckglas hat unter den Kandidaten nur Startek KD043WVFPD051-01-C050A (Umriss 115,40 × 79,15 mm laut Herstellerseite, Helligkeit dort nicht genannt), nur auf Anfrage.

## Betriebstemperatur

TFT und Touch: −20 bis +70 °C, Lagerung −30 bis +80 °C (PDF-Seite 6). Das Modul ESP32-S31-WROOM-3 ist für −40 bis 85 °C angegeben (docs/modul.md); das Panel begrenzt also.

## Anschluss an das Modul

16 Datenleitungen, PCLK, DE, HSYNC, VSYNC, DISP und PWM des Hintergrundlichts am Modul, Touch mit SDA, SCL, INT und RST. Die GPIO-Nummern stehen in der Tabelle oben und in platine/README.md; die Firmware prüft ihr Profil gegen die Netzliste (firmware/werkzeuge/pins-pruefen.py).

## Bildrate mit LVGL

Espressifs Messungen für den S31 bei 800 × 480 RGB565 (52 fps) stehen in docs/modul.md, Abschnitt Gemessene Bildraten. Am Panel selbst ist nichts gemessen.

## Testboard

Waveshare ESP32-S31-Touch-LCD-4.3C, gleiches Modul, LCD auf denselben IO-MUX-Pins (docs/modul.md). Das Newhaven-Panel passt nicht direkt in dessen Stecker; geprüft werden dort Pixeltakt, Taktflanke und Treiber.

## Stecker

Gebaut: Stecker mit Kontakten oben und unten, damit die Kontaktseite des Kabels nach der Umlenkung keine Rolle spielt.

| Zweck | LCSC | Teil | Kontakt |
|---|---|---|---|
| Display 40-polig, 0,5 mm | C2856837 | XUNPU FPC-05FB-40PH20, Klappdeckel, 2,0 mm hoch | oben und unten |
| Touch 6-polig, 1,0 mm | C5123095 | Kinghelm KH-FPC1.0-H2.0SMT-6P-QCHF, Klappdeckel, 2,0 mm | oben und unten |

Beide Kabel werden an der Unterkante des Displays um 180° auf die Rückseite gelegt (Achse entlang u). Von vorn gesehen bleibt Pin 1 links. Der 40-polige Stecker hat mit der Öffnung nach unten Pad 1 rechts: Pad p trägt Kabelpin 41 − p. Beim Touchstecker liegt Pad 1 links: Pad p trägt Kabelpin p. Das Datenblatt von C2856837 bei LCSC ist beschädigt; die Öffnungsrichtung stammt aus JLCPCBs Footprint und der Kinghelm-Zeichnung gleicher Bauart.

## Risiken und offene Punkte

1. **Pixeltakt.** Das Panel verlangt 28,2 bis 46,5 MHz (S. 11). Für den S31 nennt kein Dokument das Maximum über den IO-MUX. Am Testboard prüfen.
2. **Preis.** 50,70 € je Panel ohne Staffel. Für 100 Stück Angebot bei Newhaven anfragen.
3. **Revisionswechsel.** Newhaven hat 2026 zweimal geändert: Treiber auf EK79716B (Rev2E, April), Helligkeit erhöht (Rev3A, Mai). Timing und Helligkeit gelten für Rev3A. Bei der Bestellung die Revision angeben.
4. **Kabellage.** Die Zeichnung widerspricht sich bei der seitlichen Lage (40-polig Mitte 27,0 oder 29,0 mm von links, verwendet 29,0; Touch 52,5 bis 54,0 mm, verwendet 54,0). Bis zu 2 mm Versatz im Stecker; am Muster messen. Ein zulässiger Biegeradius fehlt.
5. **Deckglas.** Es steht nicht über das Modul hinaus; bündiger Einbau von vorn braucht eine Tasche mit Absatz.
6. **Taktflanke.** Panel übernimmt an der fallenden Flanke; die Einstellung in ESP-IDF am Testboard bestätigen.
7. **Standby-Strom** des Panels steht nicht im Datenblatt; an der Messbrücke R71 messen.
