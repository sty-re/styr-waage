# Display der Styr-Waage

Stand 18.12.2026. Klasse wie entschieden: 4,3 Zoll IPS, 800 × 480, paralleles RGB über 40-poliges FPC mit 0,5 mm Raster, kapazitiver Touch, mindestens 500 cd/m².

## Ergebnis

Gewählt ist **Newhaven NHD-4.3-800480CF-ASXP-CTP** (Revision Rev3A). Es ist das einzige Panel dieser Klasse, das mehr als 500 cd/m² hat, ein vollständiges Datenblatt mit Timing und Zeichnung mitbringt und sich online in 5 und 100 Stück bestellen lässt.

- Helligkeit 1020 cd/m² typisch, 816 cd/m² mindestens (Datenblatt, PDF-Seite 6).
- Display über ein 40-poliges FPC, Touch über ein zweites, 6-poliges FPC mit 1,0 mm Raster.
- Preis 50,70 € bei Newhaven, 65,74 € bei DigiKey, jeweils ohne Mengenrabatt.
- Kein käufliches ESP32-S3-Board nutzt dieses Panel. Die Firmware entsteht auf dem Sunton ESP32-8048S043C mit gleicher 40-poliger Belegung (Abschnitt Testboard).

Drei Punkte entscheiden, ob es dabei bleibt (Abschnitt Risiken): Das Panel verlangt mindestens 28,2 MHz Pixeltakt, der ESP32-S3 schafft mit Octal-PSRAM bei 80 MHz etwa 22 MHz. Das Hintergrundlicht braucht bis 27,2 V, der im Konzept gewählte MT9284 schaltet bei 28 V ab. Ob der DE-Modus ohne HSYNC/VSYNC geht, sagt das Datenblatt nicht.

Datenblatt: [datenblaetter/NHD-4.3-800480CF-ASXP-CTP.pdf](datenblaetter/NHD-4.3-800480CF-ASXP-CTP.pdf), Revision 11 vom 18.05.2026, 19 Seiten. Seitenangaben unten sind PDF-Seiten (die gedruckte Blattnummer ist eins kleiner). 3D-Modell (STEP): https://newhavendisplay.com/content/3D/NHD-4.3-800480CF-ASXP-CTP.zip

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
| 1 | LEDK (LED-) | Kathode Hintergrundlicht | LED-Treiber, Strommesswiderstand |
| 2 | LEDA (LED+) | Anode Hintergrundlicht, 24,0 V bei 40 mA | Ausgang LED-Treiber |
| 3 | GND | Masse | GND |
| 4 | VDD | Versorgung LCD und Logik, 3,3 V | 3,3 V |
| 5–12 | R0–R7 | Rot | R3–R7 an ESP, R0–R2 siehe RGB565 |
| 13–20 | G0–G7 | Grün | G2–G7 an ESP, G0–G1 siehe RGB565 |
| 21–28 | B0–B7 | Blau | B3–B7 an ESP, B0–B2 siehe RGB565 |
| 29 | GND | Masse | GND |
| 30 | CLK | Pixeltakt | PCLK |
| 31 | DISP | Display an/aus | 3,3 V fest oder GPIO |
| 32 | HSYNC | Zeilensynchronisation | GPIO oder GND (offen, siehe Timing) |
| 33 | VSYNC | Bildsynchronisation | GPIO oder GND (offen) |
| 34 | DEN | Data Enable | DE |
| 35 | BIST | Selbsttest, „1“ an, „0“ Normalbetrieb (Standard) | GND |
| 36 | GND | Masse | GND |
| 37–40 | NC | nicht belegt | offen |

Pin 35 heißt in der Zeichnung (S. 4) „NC“, in der Pin-Tabelle (S. 5) „BIST“. Auf GND legen erfüllt beides.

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
- I2C-Adresse 0x38 (7 Bit). Das Datenblatt schreibt im Beispielcode 0x70 zum Schreiben und 0x71 zum Lesen (S. 18). Kein Konflikt mit dem NAU7802 (fest 0x2A laut dessen Datenblatt, S. 16).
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

Zum Treiber im Konzept (MT9284CS6, LCSC C181786): Laut seinem Datenblatt treibt er „up to 7 Series WLEDs“ (S. 1), regelt auf 300 mV am FB-Pin (CS6-Variante, S. 3) und schaltet bei 28 V typisch ab (OVP, S. 3, kein Mindestwert angegeben). Für 40 mA wäre der Messwiderstand 0,300 V / 0,040 A = 7,5 Ω. Mit 8 LEDs in Reihe und bis 27,2 V bleibt weniger als 1 V Abstand zur Abschaltung. Ein Treiber mit höherer Ausgangsspannung ist sicherer, etwa TPS61169 (LCSC C71045, laut LCSC-Eintrag bis 38 V, Datenblatt noch nicht geprüft).

## Versorgung und Logikpegel

Quelle: PDF-Seite 6.

- VDD 2,8 / 3,3 / 3,5 V (min / typ / max).
- IDD bei 3,3 V: 80 / 160 / 240 mA.
- Eingänge: VIH 0,7 × VDD bis VDD, VIL GND bis 0,3 × VDD. Bei 3,3 V passt das zu den 3,3-V-Ausgängen des ESP32-S3.
- VDD-Anstieg von 0 auf 90 % in höchstens 20 ms (PDF-Seite 12).
- Einschaltfolge PDF-Seite 13: Das Diagramm zeigt STBYB (DISP) beim Einschalten durchgehend high und beim Ausschalten zuerst low. DISP fest auf 3,3 V geht beim Einschalten, beim Ausschalten fehlt dann der saubere Standby-Schritt.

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

Das Newhaven-Datenblatt sagt dazu nichts. Der ESP32-S3 hat höchstens 16 parallele RGB-Datenleitungen (esp-faq, „Does ESP32-S3 support RGB888?“). Angeschlossen werden die oberen Bits:

| Farbe | an den ESP (16 Leitungen) | übrig |
|---|---|---|
| Rot | R3–R7 (Pins 8–12) | R0–R2 (Pins 5–7) |
| Grün | G2–G7 (Pins 15–20) | G0–G1 (Pins 13–14) |
| Blau | B3–B7 (Pins 24–28) | B0–B2 (Pins 21–23) |

Für die übrigen acht Leitungen gibt es zwei Wege:

- Auf GND: Vollweiß wird 248/255 je Kanal statt 255. Das ist der definierte und einfachste Weg.
- An die oberen Bits brücken (R0–R2 an R5–R7, G0–G1 an G6–G7, B0–B2 an B5–B7): Weiß wird volles 255, die Stufen bleiben gleichmäßig.

Das Waveshare-Board ESP32-S3-Touch-LCD-4.3B lässt diese acht Pins offen (Schaltplan Blatt 1). Offene CMOS-Eingänge sind undefiniert, deshalb hier nicht nachmachen. Empfehlung: an die oberen Bits brücken. Am Pin-Bedarf ändert das nichts.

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

TFT und Touch: −20 bis +70 °C, Lagerung −30 bis +80 °C (PDF-Seite 6). Das Modul ESP32-S3-WROOM-1-N16R8 begrenzt die Umgebung auf −40 bis 65 °C, mit PSRAM-ECC auf 85 °C bei 1/16 weniger PSRAM (Modul-Datenblatt v1.8, S. 3).

## GPIO-Rechnung

Das Modul ESP32-S3-WROOM-1-N16R8 hat 36 GPIOs (Datenblatt v1.8, S. 2). IO35, IO36 und IO37 sind bei Octal-PSRAM belegt („not available for other uses“, S. 12). Ohne USB (19, 20) und UART0 (43, 44) bleiben 29. Davon braucht der Rest der Waage etwa 9, einschließlich I2C, das der Touch mitbenutzt. Für das Display bleiben **20**.

| Signal | voll | sparsam | wie gespart |
|---|---|---|---|
| Daten RGB565 | 16 | 16 | |
| PCLK | 1 | 1 | |
| DE | 1 | 1 | |
| HSYNC, VSYNC | 2 | 0 | DE-Modus, in ESP-IDF `hsync_gpio_num = vsync_gpio_num = -1` („If any of them are not used, please set them to -1“, ESP-IDF RGB-LCD-Doku). Ob das Panel das kann, ist offen |
| DISP | 1 | 0 | fest auf 3,3 V (siehe Einschaltfolge) |
| Hintergrundlicht PWM | 1 | 1 | |
| Touch INT | 1 | 0 | Touch abfragen statt Interrupt, kostet CPU-Zeit |
| Touch RESET | 1 | 0 | siehe unten |
| Touch SDA, SCL | 0 | 0 | gemeinsam mit dem NAU7802, in den 9 schon enthalten |
| **Summe** | **24** | **19** | |

Was passt:

- Mit DE-Modus, DISP fest auf 3,3 V, PWM und Touch-INT sind es 20. Das füllt das Budget genau.
- Touch-RESET braucht dann einen Pin außerhalb der 29. Die Firmware lädt und protokolliert über USB-Serial-JTAG, UART0 wird nicht gebraucht. GPIO43 (U0TXD) taugt für Touch-RESET: Die ROM-Ausgaben beim Booten setzen den Touch höchstens zurück, die Firmware setzt ihn danach ohnehin. GPIO44 (U0RXD) bleibt als Reserve, etwa für Touch-INT, wenn ein anderer Pin knapp wird.
- Ein RC-Glied an Touch-RESET widerspricht dem Hinweis „Do not tie to VDD“ (S. 5, 17) nicht wörtlich, ist aber nicht freigegeben. Gemeinsamer Reset mit dem LCD geht nicht, das LCD hat am FPC keinen Reset-Pin.
- Geht der DE-Modus nicht, fehlen zwei Pins. Dann Touch abfragen statt INT und GPIO44 nutzen, oder einen I2C-Portexpander auf den vorhandenen Bus setzen.
- Die Strapping-Pins GPIO0, 3, 45 und 46 (Modul-Datenblatt S. 13) lassen sich als RGB-Datenleitungen verwenden, Sunton und Waveshare tun das. Beim Layout darauf achten, dass nichts diese Pins während des Resets auf einen anderen Pegel zieht.

## Bildrate mit LVGL

Grenzen des Pixeltakts laut Espressif (esp-faq, „How can I increase the upper limit of PCLK settings on ESP32-S3“):

- Octal-PSRAM 80 MHz: etwa 22 MHz.
- Octal-PSRAM 120 MHz: etwa 30 MHz. Das braucht ESP-IDF ab 5.1, `CONFIG_IDF_EXPERIMENTAL_FEATURES` und `CONFIG_SPIRAM_SPEED_120M`, ist experimentell und „may not work properly even with ECC enabled when the temperature is above 65 °C“.
- Bounce Buffer hebt die Grenze auf Kosten von CPU-Zeit. Er hält das Bild auch beim Schreiben in den Flash (NVS, OTA) stabil, wenn zusätzlich XIP aus PSRAM läuft; Cache-Zeile dann 64 Byte (esp-faq, Abschnitt Drift).

Gemessene Bildraten bei 800 × 480 RGB, ESP32-S3 mit Octal-PSRAM 80 MHz:

| Fall | LVGL | Bildrate | Quelle |
|---|---|---|---|
| Teilflächen, Puffer 800 × 100, ohne Tearing-Schutz, 240 MHz CPU, Optimierung auf Tempo, Flash QIO, LVGL-Fast-Memory im IRAM, `LV_DISP_DEF_REFR_PERIOD=10` | 8.3.6 | 35 FPS (lv_demo_music), 34 FPS gewichtet (lv_demo_benchmark) | Espressif esp_lvgl_port performance.md, ältere Fassung, wiedergegeben in Waveshare „LCD & LVGL Performance“ S. 6–7 |
| Vollbild, Direct-Modus mit bildschirmgroßem Puffer, gleiche Einstellungen | 8 | 16 FPS | esp-bsp, components/esp_lvgl_port/docs/performance.md (aktuell) |
| dasselbe | 9.2 | 11 FPS | ebenda |
| lv_demo_benchmark, Mittel über alle Szenen, ESP32-S3-LCD-EV-Board | 9.4 | 17 FPS (ein Bild-Szenario „Multiple RGB images“ 29 FPS, „Moving wallpaper“ 9 FPS) | esp-bsp, bsp/esp32_s3_lcd_ev_board/README.md, Stand 08.01.2026; welches Unterboard, steht nicht dabei |

Für die Waage heißt das: Zahl und kleine Animationen als Teilflächen um 30 FPS, Vollbildwechsel und Fotos über den ganzen Schirm um 10 bis 16 FPS. Mit PSRAM bei 120 MHz liegen alle Werte höher; dafür hat Espressif keine eigene Messung veröffentlicht.

Der Pixeltakt bestimmt nur, wie oft das Panel neu aufgebaut wird, nicht wie schnell LVGL zeichnet. Für das Newhaven-Panel muss er aber über 28,2 MHz liegen, also PSRAM auf 120 MHz (siehe Risiken).

## Testboard

**Sunton ESP32-8048S043C** (auch als ESP32-8048S043C-I verkauft).

- ESP32-S3-WROOM-1-N16R8, 4,3" IPS 800 × 480 mit ST7262, Touch GT911 an I2C (0x5D oder 0x14), 16-Bit-RGB.
- Preis: um 32 bis 44 USD. Die Zahlen stammen aus Suchtreffern (AliExpress-Shop DIYmalls 31,60 USD, eBay 43,98 USD, Amazon.de ASIN B0CLGCMWQ7 ohne sichtbaren Preis). Die Händlerseiten selbst ließen sich nicht abrufen, Preis vor dem Kauf prüfen. Nicht mit dem ESP32-4827S043 (480 × 272) verwechseln.
- Hintergrundlicht an GPIO2 mit PWM, wie bei der eigenen Platine.
- 40-poliger Stecker mit derselben Reihenfolge wie das Newhaven-Panel (VLED−, VLED+, GND, VDD, R0 … B7, GND, DCLK, DISP, HSYNC, VSYNC, DE). Quelle ist ein Fremdschaltplan (macsbug, 18.10.2022), Sunton selbst veröffentlicht keinen.

Freie GPIOs (esp3d.io, Seite zum ESP32-8048S043C, und macsbug-Schaltplan):

| Zweck | GPIO | Stecker |
|---|---|---|
| NAU7802-Breakout, I2C | SDA 19, SCL 20 | P3, Bus gemeinsam mit GT911 wie auf der eigenen Platine; 0x2A kollidiert nicht |
| Drehgeber A, B | 17, 18 | P3 und P4 (P4: IO18, IO17, 3,3 V, GND) |
| Drehgeber-Taster | 43 (U0TXD) | P1; Eingang mit Pull-up gegen GND, nach dem Booten. GPIO44 nicht nehmen, dort treibt der CH340C |

GPIO18 hängt am GT911-INT nur, wenn R17 bestückt wird. Ohne diesen Umbau ist er frei und der Touch wird abgefragt.

Was das Board zeigt und was nicht:

- Firmware, LVGL, Touch-Treiber-Gerüst, Wägezelle und Drehgeber laufen auf derselben Hardwareklasse wie später.
- Das Sunton-Panel ist ein anderes Panel: ST7262, in der verbreiteten Board-Definition (rzeldent/platformio-espressif32-sunton) mit 12,5 MHz Pixeltakt und `pclk_active_neg = true`, GT911 statt FT5426G, Helligkeit nicht belegt.
- Das Newhaven-Panel passt mechanisch in den 40-poligen Stecker, ob die Kontaktseite passt, ist am Stecker zu prüfen. Vorher das Hintergrundlicht trennen: Der Sunton-Wandler ist laut macsbug-Schaltplan auf etwa 15 V für sein Panel ausgelegt, das Newhaven-Panel braucht 22,4 bis 27,2 V. Am einfachsten über ein 40-poliges FPC-Zwischenstück, an dem LEDA und LEDK zu einem Labornetzteil mit 40 mA Strombegrenzung gehen. Der Newhaven-Touch (6 Pins, 1,0 mm) passt nicht in den Sunton-Touchstecker und kommt über eine 1,0-mm-Breakout-Platine an P3 (I2C) und zwei freie Pins.
- Damit lassen sich die offenen Punkte prüfen: Pixeltakt unter 28,2 MHz, PSRAM bei 120 MHz, DE-Modus (HSYNC- und VSYNC-GPIO als normale Ausgänge auf Low setzen und im Treiber auf −1) und die Taktflanke.

Wer vor allem die Helligkeit beurteilen will: Waveshare ESP32-S3-Touch-LCD-4.3B, 550 cd/m², 36,99 bis 43,99 USD auf waveshare.com, offizieller Schaltplan. Es hat außer dem I2C-Anschluss (GPIO8/9) keine freien GPIOs für einen Drehgeber; GPIO6 ist RTC-Interrupt.

## Stecker

Gesucht mit `jlc_search.py` am 18.12.2026, Preis der ersten Staffel in USD.

Welche Kontaktart nötig ist, hängt davon ab, wie oft das Kabel um 180° umgelenkt wird. Flach liegen die Kontakte des 40-poligen Kabels zur Sichtseite, die des Touch-Kabels nach hinten. Jede Umlenkung um 180° dreht das. Zeigen die Kontakte zur Platine, braucht es Bottom Contact, zeigen sie weg, Top Contact.

| Einbau (Platine parallel hinter dem Display) | Weg des Kabels | 40-polig | Touch 6-polig |
|---|---|---|---|
| Bauteile zum Display hin | einmal um die Unterkante des Moduls nach hinten auf die Platine | Bottom | Top |
| Bauteile vom Display weg | um die Modulkante und dann um die Platinenkante (zweimal) | Bottom | Top |
| Bauteile vom Display weg | gerade nach unten an der Platine vorbei, einmal hoch auf die Rückseite | Top | Bottom |

Empfehlung: Stecker mit Kontakten oben und unten. Sie passen in jedem Fall, und eine falsch eingeschätzte Kabellage kostet keine neue Platine.

| Zweck | LCSC | Teil | Kontakt | Lager | Preis |
|---|---|---|---|---|---|
| **40-polig, empfohlen** | C2856837 | XUNPU FPC-05FB-40PH20, Klappdeckel, 2,0 mm hoch | oben und unten | 84.337 | 0,2544 |
| 40-polig, Bottom | C2856812 | XUNPU FPC-05F-40PH20, Klappdeckel, 2,0 mm | unten | 23.678 | 0,2131 |
| 40-polig, Bottom (im Konzept) | C5362161 | HanElectricity 05A20L40P, Klappdeckel, 2,0 mm | unten | 3.373 | 0,1136 |
| 40-polig, Top | C42378262 | SOFNG 05DS-40PS, Schieber, 2,1 mm | oben | 132 (knapp) | 0,2825 |
| **Touch 6-polig 1,0 mm, empfohlen** | C5123095 | Kinghelm KH-FPC1.0-H2.0SMT-6P-QCHF, Klappdeckel, 2,0 mm, vergoldet | oben und unten | 2.063 | 0,1451 |
| Touch, Bottom | C3446095 | XUNPU FPC-1.0FX-6PWBH20, Klappdeckel, 2,0 mm | unten | 1.905 | 0,202 |
| Touch, Top | C47271 | BOOMELE 1.0-6P Contact,Top, Schieber, 2,8 mm | oben | 1.703 | 0,097 |

Alle für 0,3 mm dicke Kabel, passend zu 0,3 ± 0,03 mm am Panel. Pin 1 des Steckers an Pin 1 des Kabels: Bei einer Umlenkung spiegelt sich die Reihenfolge, das beim Layout gegen die Vorderansicht (Pin 1 links) prüfen. Die Kontaktart der Teile stammt aus den LCSC-Einträgen, nicht aus den Stecker-Datenblättern.

## Risiken und offene Punkte

1. **Pixeltakt.** Das Panel verlangt 28,2 bis 46,5 MHz (S. 11). Der ESP32-S3 schafft mit Octal-PSRAM bei 80 MHz etwa 22 MHz, bei 120 MHz etwa 30 MHz (esp-faq). 120 MHz ist experimentell und laut Espressif über 65 °C unsicher. Ob das Panel auch unter 28,2 MHz sauber läuft, ist offen. Zuerst am Testboard prüfen. Fällt der Test schlecht aus, ist das BuyDisplay ER-TFT043A1-7 der Ersatz (350 cd/m²), oder ein heller ST7262-Panel per Anfrage bei Startek oder CDTech.
2. **Hintergrundlicht-Spannung.** 8 LEDs in Reihe, bis 27,2 V. Der MT9284 ist für 7 LEDs ausgelegt und schaltet bei 28 V ab. Treiber mit höherer Ausgangsspannung wählen.
3. **DE-Modus.** Nicht beschrieben. Ohne ihn braucht das Display zwei GPIOs mehr, als im Budget sind.
4. **Preis.** 50,70 € je Panel ohne Staffel, rund das Vierfache des BuyDisplay-Panels mit Touch. Für 100 Stück Angebot bei Newhaven anfragen.
5. **Revisionswechsel.** Newhaven hat 2026 zweimal geändert: Treiber auf EK79716B (Rev2E, April), Helligkeit erhöht (Rev3A, Mai). Timing und Helligkeit gelten für Rev3A. Bei der Bestellung die Revision angeben und die Product Change Notices verfolgen.
6. **Kabellage.** Seitlicher Abstand (18,75 oder 37,28 mm) und Länge (44,6 oder 45,67 mm) sind in der Zeichnung nicht eindeutig. Am 3D-Modell oder am Muster nachmessen, bevor die Platine festliegt. Ein zulässiger Biegeradius fehlt.
7. **Deckglas.** Es steht nicht über das Modul hinaus. Bündiger Einbau von vorn braucht eine Tasche mit Absatz; Kleben von hinten lässt das Glas zurückliegen.
8. **Taktflanke.** Panel übernimmt an der fallenden Flanke; die Einstellung in ESP-IDF am Testboard bestätigen.
9. **Temperatur.** Das N16R8-Modul ist ohne PSRAM-ECC bis 65 °C freigegeben, das Panel bis 70 °C. Neben dem Herd beachten.
