# Platinen der Styr-Waage, rev A

Die Waage hat zwei Platinen, beide aus Skripten gebaut und bei JLCPCB bestückt.

Die **Hauptplatine** ist 173 x 48 mm groß, hat 4 Lagen (Signal, Masse, 3,3 V, Signal) und ist 1,6 mm dick. Sie liegt parallel hinter der Front. Alle SMD-Teile und der Drehgeber sitzen auf der Seite, die zur Front zeigt; auf der Rückseite stehen nur die sieben Lötstellen des Drehgebers. Darauf sitzen:

- das Modul ESP32-S31-WROOM-3 rechts oben, Antenne über die Oberkante;
- die Stecker für Display (40-polig) und Touch (6-polig);
- der Wandler CS1237 für die Wägezelle mit eigenem Regler und Buchse;
- der 3,3-V-Abwärtswandler, der Treiber für das Hintergrundlicht und das Einschalten über den Drehgeber;
- der FFC-Stecker zur Rückplatine an der Unterkante rechts.

Die **Rückplatine** ist 72 x 32 mm groß (mit der Lasche unter der Buchse), hat 2 Lagen und ist einseitig bestückt. Sie liegt waagrecht am Boden an der Rückwand. Darauf sitzen:

- die USB-C-Buchse mit CC-Widerständen und ESD-Schutz, bündig in der Rückwand;
- Lader, Akkuschutz und Lastteilung;
- die Akkubuchse, die VBUS-Erkennung und der schaltbare Akkuteiler;
- eine unbestückte Erweiterung: Qwiic, Stiftleiste und Lochraster.

Ein 20 cm langes Flachkabel (FFC, 24-polig, 1,0 mm) verbindet die beiden Platinen.

Umriss, Löcher und die Lage von Modul, Displaysteckern, Drehgeber, Kabelstecker und Wägezellenbuchse kommen aus [../masse.toml](../masse.toml), Abschnitte [platine], [display], [drehgeber] und [rueckplatine]. Alle übrigen Teile hängen relativ an diesen Ankern. Ändert das Gehäuse dort eine Lage, genügt ein neuer Lauf der Skripte. Die Fertigungsprüfung meldet eine Platine, die nicht zum aktuellen masse.toml passt.

![Hauptplatine von vorn](bilder/haupt-oben.png)
![Rückplatine von oben](bilder/rueck-oben.png)

## Neu bauen

Alles entsteht aus Skripten, in dieser Reihenfolge aus diesem Ordner. `kpy` steht für `"C:\Program Files\KiCad\10.0\bin\python.exe"`, `kcli` für `"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"`.

```
python scripts/gen_lib.py                         # lib/StyrWaage.pretty, lib/3dmodels
python scripts/waage_sch.py                       # Hauptplatine: Schaltplan, .kicad_pro mit Netzklassen, .kicad_dru
kcli sch erc --severity-all -o fab/erc.rpt styr-waage.kicad_sch
kcli sch export netlist -o styr-waage.net styr-waage.kicad_sch
kpy scripts/waage_board.py                        # Umriss, Löcher, Platzierung, Sperrflächen, Flächen, Druck
kpy scripts/route.py 40                           # Freerouting, danach Massevias
kcli pcb drc --severity-all --schematic-parity -o fab/drc.rpt styr-waage.kicad_pcb
kpy scripts/waage_fab.py                          # fab/jlcpcb-order, fab/checks.txt
python scripts/checks/jlc_parts.py --bom fab/jlcpcb-order/styr-waage-bom.csv --boards 5 --standard

python scripts/rueck_sch.py                       # Rückplatine
kcli sch erc --severity-all -o fab/erc-rueck.rpt styr-waage-rueck.kicad_sch
kcli sch export netlist -o styr-waage-rueck.net styr-waage-rueck.kicad_sch
kpy scripts/rueck_board.py
kpy scripts/route.py rueck 30
kcli pcb drc --severity-all --schematic-parity -o fab/drc-rueck.rpt styr-waage-rueck.kicad_pcb
kpy scripts/waage_fab.py --rueck                  # fab/jlcpcb-order-rueck, fab/checks-rueck.txt
python scripts/checks/jlc_parts.py --bom fab/jlcpcb-order-rueck/styr-waage-rueck-bom.csv --boards 5

python scripts/skizze_fpc.py                      # bilder/fpc40-pin1.png
kcli pcb render --side top --width 2400 --height 900 --zoom 1.0 --quality high --background opaque -o bilder/haupt-oben.png styr-waage.kicad_pcb
kcli pcb render --side bottom --width 2400 --height 900 --zoom 1.0 --quality high --background opaque -o bilder/haupt-unten.png styr-waage.kicad_pcb
kcli pcb render --side top --width 2400 --height 1600 --zoom 0.8 --rotate "-45,0,30" --perspective --quality high --background opaque -o bilder/haupt-3d.png styr-waage.kicad_pcb
kcli pcb render --side top --width 2400 --height 1200 --zoom 1.0 --quality high --background opaque -o bilder/rueck-oben.png styr-waage-rueck.kicad_pcb
kcli pcb render --side bottom --width 2400 --height 1200 --zoom 1.0 --quality high --background opaque -o bilder/rueck-unten.png styr-waage-rueck.kicad_pcb
kcli pcb render --side top --width 2400 --height 1600 --zoom 0.8 --rotate "-45,0,30" --perspective --quality high --background opaque -o bilder/rueck-3d.png styr-waage-rueck.kicad_pcb
```

route.py braucht Freerouting 2.6.0 und Java 25. Beide werden über Umgebungsvariablen gefunden; installiert wird nichts. Auf diesem PC:

```
FREEROUTING_JAR=C:\Users\info\Tools\freerouting\freerouting-2.6.0.jar
FREEROUTING_JAVA=C:\Users\info\Tools\freerouting\jdk-25.0.5.1+2-jre\bin\java.exe
```

Das Routing fällt von Lauf zu Lauf etwas anders aus. Deshalb nach jedem Routing DRC, Fertigungsskript und Renderings wiederholen. Die Hauptplatine braucht 15 bis 60 Minuten, die Rückplatine eine. JLCPCBs eigene Footprints für die Passprüfung liegen in fab/jlc_footprints; `python scripts/checks/easyeda_fp.py C1234` holt einen neuen. Die rohen Antworten der Teile-API in fab/jlc_parts enthalten signierte Adressen und sind nicht eingecheckt.

Ergebnisse des letzten Laufs (2026-12-18), gegen masse.toml aus Commit 049ce89:

| | Hauptplatine | Rückplatine |
|---|---|---|
| ERC | 0 Fehler, 0 Warnungen | 0 Fehler, 0 Warnungen |
| DRC mit allen Stufen und Schaltplan-Parität | 0 Verstöße, 0 offen, 0 Footprint-Fehler | 0 Verstöße, 0 offen, 0 Footprint-Fehler |
| Fertigungsskript | PROBLEMS: none | PROBLEMS: none |
| Passung gegen JLCPCBs Footprints | alle 96 CPL-Teile ok | alle 29 CPL-Teile ok |
| Umriss, Bohrungen | 173,0 x 48,0 mm geschlossen; 694 durchkontaktiert, 5 ohne Hülse | 72,0 x 32,0 mm geschlossen; 167 durchkontaktiert, 6 ohne Hülse |
| Druck | 0,15 mm Linie, 1,0 mm Schrift | 0,15 mm Linie, 1,0 mm Schrift |
| Bestand für 5 (jlc_parts.py) | alles lieferbar; knappstes Teil das Modul C55371223 mit 23 Stück | alles lieferbar; knappstes Teil der FFC-Stecker C5123103 mit 2984 |

Die Gerberlagen beider Zips wurden einzeln gerastert (gerber_view.py) und angesehen, ebenso alle Renderings. Die Kollisionsprüfung des Gehäuses (gehaeuse/pruefen.py, mit Druckteilen) besteht mit diesen Werten, auf einer Kopie der Gehäuseskripte gerechnet.

![Hauptplatine von hinten](bilder/haupt-unten.png)
![Hauptplatine schräg](bilder/haupt-3d.png)
![Rückplatine schräg](bilder/rueck-3d.png)

## Entwurfsregeln

Die Regeln in den .kicad_pro- und .kicad_dru-Dateien sind mindestens so streng wie JLCPCBs Fertigungsgrenzen (jlcpcb.com/capabilities/pcb-capabilities). Die DRC prüft sie.

| | JLCPCB | Regel der Platinen | Auf den Platinen |
|---|---|---|---|
| Bahnbreite / Abstand | 0,10 / 0,10 mm (2 Lagen), feiner bei 4 Lagen | 0,15 / 0,15 mm | Signale 0,2 mm, Display 0,15 mm, 3V3 0,5 mm, SYS 0,8 mm (Rückplatine 0,6 mm), Hintergrundlicht 0,4 mm |
| Via Loch / Durchmesser | 0,15 / 0,25 mm, ab 0,3 mm ohne Aufpreis | 0,3 / 0,6 mm | 0,3 / 0,6 mm, abgedeckt |
| Ring um ein Bauteilloch | 0,18 mm, empfohlen 0,25 mm | 0,2 mm | Drehgeber 0,35 mm, USB-Schirm 0,2 mm, Lochraster 0,4 mm |
| Loch zu Bahn | 0,28 mm | 0,3 mm | |
| Loch zu Loch | 0,45 mm zwischen Padlöchern | 0,5 mm (Vias untereinander 0,3 mm) | |
| Kupfer zur Fräskante | 0,2 mm | 0,3 mm | |
| Druck Linie / Schrifthöhe | 0,15 / 1,0 mm | 0,15 / 1,0 mm (DRC und Fertigungsskript) | |
| Druck zu Pad | 0,15 mm | 0,15 mm | |
| Analogteil zu Display-, USB- und Hintergrundlicht-Leitungen | | 1,5 mm (DRU-Regel analog_abstand) | |

KiCads Footprints zeichnen den Druck 0,12 mm breit; gen_lib.py verbreitert ihn auf 0,15 mm. Freerouting kennt die Kantenregel und die Analogregel nicht: Sperrflächen halten 0,5 mm Rand an den Kanten, und route.py gibt Freerouting die Analogregel als Specctra-Klassenabstand von 1,6 mm.

## Aufbau der Hauptplatine

Lagen: F.Cu Signale und Masse, In1 durchgehend Masse, In2 3,3 V als Fläche (unter dem Analogteil ausgespart), durchzogen vom langen Displaybus zwischen Modul und 40-poligem Stecker, der so direkt über der Masselage In1 läuft, B.Cu Signale und Masse. Die Masseflächen sind mit Vias vernäht.

- **Modul** rechts oben, die Platinenkante liegt 12,05 mm über der Padfeldmitte (Datenblatt S. 67: Antennenbereich ab 12,0 mm). Die Antenne steht über die Oberkante. Links und rechts der Antenne sind schmale Streifen frei von Kupfer, ohne die Massevias unter dem Modul zu verdrängen.
- **Display**: 22-Ohm-Widerstände in allen Daten-, PCLK-, DE-, HSYNC- und VSYNC-Leitungen sitzen zweireihig direkt am Modul. Die Displayleitungen laufen auf F.Cu und B.Cu über die Masselage In1.
- **Wandler** CS1237 links neben dem Drehgeber, mit seiner Buchse an der Unterkante. Dieser Teil ist am weitesten von TPS61169, Modul und PCLK entfernt. Er hat seine eigene Masse GNDA, die nur über R60 (0 Ohm) an GND hängt; die Fertigungsprüfung stellt sicher, dass kein anderes Teil beide Netze berührt.
- **Hintergrundlicht** links oben über dem 40-poligen Stecker, kurz zu den LED-Pins des Kabels.
- **3,3-V-Wandler und Einschalten** rechts vom Drehgeber unter dem Modul, darunter der Kabelstecker zur Rückplatine. SYS kommt dort an und läuft als 0,8-mm-Bahn zum Hintergrundlicht am linken Ende.

## Pin 1 der Displaystecker

![Herleitung Pin 1](bilder/fpc40-pin1.png)

Das 40-polige Kabel tritt an der Unterkante des Displays aus und wird an der Wurzel um 180 Grad auf die Rückseite gelegt. Die Faltachse läuft waagrecht (entlang u). Deshalb bleibt links links: Von vorn gesehen liegt Kabelpin 1 nach der Faltung weiterhin links, und das Kabel kommt von unten in den Stecker. Die Kontakte zeigen nach der Faltung zur Platine.

Der Stecker (XUNPU FPC-05FB-40PH20, C2856837) sitzt mit der Öffnung nach unten. Von vorn gesehen hat er dann Pad 1 rechts. Steckerpad p trägt also Kabelpin 41 − p. Der Bestückungsdruck zeigt neben dem Stecker "1" links und "40" rechts für die Kabelpins. Für den 6-poligen Touchstecker (Kinghelm C5123095) gilt dasselbe mit 7 − p.

Das Datenblatt von C2856837 bei LCSC ist beschädigt und ließ sich nicht lesen. Die Lage von Kontakten und Öffnung stammt aus JLCPCBs eigenem Footprint und aus der Zeichnung des Kinghelm-Steckers gleicher Bauart (Kontakte hinten, Öffnung vorn). Vor dem ersten Stecken am Muster nachsehen.

## Pinbelegung

Modulpads nach dem Datenblatt ESP32-S31-WROOM-3 v0.7, Zustand nach dem Reset aus dem Chipdatenblatt v0.6, Tabelle 2-1 (IE: Eingang an, WPU: schwacher Pull-up an, USB_PU: USB-Pull-up an). Massepads: 1, 2, 26, 47, 48, 72 bis 90 und 92 bis 99 (32 Pads). Frei: 15 Pads.

| Pad | GPIO | Netz | Strapping, Beschaltung | Nach dem Reset |
|---|---|---|---|---|
| 3, 4 | | +3V3 | 22 uF und 100 nF am Modul | |
| 5 | | CHIP_EN | 10 k nach 3V3, 1 uF, Reset-Taster, TLV803S | |
| 8 | 0 | WZ_SCLK | | IO |
| 9 | 1 | WZ_DOUT | | IO |
| 6 | 2 | ENC_SW (Taster des Drehgebers, LP-GPIO) | | IO |
| 7 | 3 | ENC_A | 100 k hoch, 10 k / 10 nF | IO |
| 10 | 4 | LCD_PWR_OFF (Panelversorgung, LP-GPIO) | 1 M nach GND: Panel an | IO |
| 11 | 5 | PWR_HOLD (Selbsthaltung, LP-GPIO) | | IO |
| 12 | 6 | VBUS_DET | | IO |
| 13 | 7 | WZ_EXC_N (Brückenspeisung) | 100 k nach 3V3A: aus | IO |
| 14 bis 25 | 8 bis 19 | LCD B3 bis B7, G2 bis G7, R3 | 22 Ohm | IE |
| 27 | 20 | TP_SDA | 4,7 k hoch | IE |
| 28 | 21 | TP_SCL | 4,7 k hoch | IE |
| 29 | 22 | TP_INT | 10 k hoch | IE |
| 30 | 23 | TP_RST | 100 k nach GND: Touch im Reset | IE |
| 31 | 24 | LCD_DISP | 100 k nach GND: Panel im Standby | IE |
| 32 | 25 | BL_PWM | | IE |
| 40, 41 | | USB_DP, USB_DN (USB OTG) | | |
| 42 bis 45 | 33 bis 36 | LCD R4 bis R7 | 22 Ohm; GPIO36 Strapping VDD_SPI, im Modul 10 k hoch | 33, 34: USB_PU, IE; 35, 36: IE |
| 46 | 37 | IO37_PD | Strapping JTAG, 10 k nach GND | IE |
| 49 | 38 | frei | | IE |
| 50 | 39 | ENC_B | 100 k hoch, 10 k / 10 nF | IE |
| 51 | 40 | LCD_PCLK | 22 Ohm | IE |
| 52 | 42 | BAT_MESS_EN | 1 M nach GND auf der Rückplatine | IE |
| 53 | 43 | LCD_DE | 22 Ohm | IE |
| 54 | 44 | LCD_HSYNC | 22 Ohm | IE |
| 55 | 45 | LCD_VSYNC | 22 Ohm | IE |
| 56 | 46 | CHG_N | Pull-up intern einschalten | IE |
| 57 | 47 | LED_STAT (rote LED, aktiv low) | 1 k | IE |
| 58 | 48 | VBAT_ADC | 100 nF | IO |
| 59 | 49 | STDBY_N | Pull-up intern einschalten | IO |
| 60 | 50 | CC1_ADC | 10 k auf der Rückplatine | IO |
| 61 | 51 | CC2_ADC | 10 k auf der Rückplatine | IO |
| 62 | 52 | EXT_IO1 (Erweiterung) | | IE |
| 63 | 53 | EXT_IO2 (Erweiterung) | | IE |
| 64 | 54 | EXT_SDA (Erweiterung, MTDO) | 4,7 k hoch auf der Rückplatine | IE |
| 65 | 55 | EXT_SCL (Erweiterung, MTCK) | 4,7 k hoch auf der Rückplatine | IE |
| 66, 67 | 56, 57 | frei | | IE |
| 68 | 58 | TXD0 | 470 Ohm, Testpunkt TX | IE |
| 69 | 59 | RXD0 | Testpunkt RX | IE |
| 70 | 60 | STRAP60 | Strapping, 10 k hoch | WPU, IE |
| 71 | 61 | BOOT | Strapping, 10 k hoch, Taster BOOT | WPU, IE |

Abweichungen vom Firmwareprofil:

- ENC_B liegt auf GPIO39 statt GPIO4. GPIO4 schaltet jetzt die Versorgung der Panel-Logik.
- Unverändert: Wandler GPIO0/1, Brückenspeisung GPIO7, Laden GPIO46, VBUS GPIO6, Akkuteiler GPIO42, LCD auf den IO-MUX-Pins.
- Neu: CC1/CC2 auf GPIO50/51, STDBY auf GPIO49, Erweiterung auf GPIO52 bis 55.

Für die Firmware:

- GPIO33 und 34 haben nach dem Reset den USB-Pull-up an; der LCD-Treiber muss die Pins übernehmen.
- GPIO54 und 55 sind JTAG-Pins; für I2C werden sie normal umgestellt.
- USB läuft über die OTG-Pads 40/41 und das Flachkabel. Full Speed reicht und ist sicherer, siehe "Nicht geprüft".

Frei für Erweiterungen bleiben GPIO52 und 53 (an der Stiftleiste der Rückplatine), GPIO54 und 55 als I2C (Qwiic), dazu GPIO38, 56 und 57 ohne Anschluss. Kein LP-GPIO ist mehr frei: GPIO0 bis 7 sind belegt. Eine Erweiterung kann deshalb nicht selbst aus dem Tiefschlaf wecken.

## Kabel zur Rückplatine

FFC 1,0 mm, 24-polig, 200 mm, Kontakte auf derselben Seite (SHOU HAN FFC-1.0-24P-200mm, LCSC C6936425, Kaufteil). Stecker an beiden Enden Kinghelm KH-FPC1.0-H2.0SMT-24P-QCHF (C5123103), 2,0 mm hoch, Kontakte oben und unten, 0,5 A je Kontakt. Auf beiden Platinen trägt Pad k den Kabelpin k. Beide Stecker liegen mit Pad 1 links (x klein, von vorn bzw. von oben gesehen); der Stecker der Hauptplatine sitzt an der Unterkante bei u = 82, Öffnung nach unten, der der Rückplatine an deren Vorderkante bei x = 44, Öffnung nach vorn. Das Kabel läuft ohne Verdrehung und wird nur um Achsen quer zu seiner Länge gebogen, so bleibt links links. Weil beide Stecker oben und unten Kontakte haben, ist gleich, welche Seite des Kabels oben liegt.

| Kabelpin | Netz | | Kabelpin | Netz |
|---|---|---|---|---|
| 1 | SYS | | 13 | BAT_MESS_EN |
| 2 | SYS | | 14 | EXT_SDA |
| 3 | GND | | 15 | EXT_SCL |
| 4 | GND | | 16 | EXT_IO1 |
| 5 | USB_DP | | 17 | EXT_IO2 |
| 6 | USB_DN | | 18 | TXD0 |
| 7 | CC1_ADC | | 19 | RXD0 |
| 8 | CC2_ADC | | 20 | +3V3 |
| 9 | VBUS_DET | | 21 | GND |
| 10 | CHG_N | | 22 | GND |
| 11 | STDBY_N | | 23 | SYS |
| 12 | VBAT_ADC | | 24 | SYS |

Die Versorgung liegt spiegelbildlich: Auch ein verkehrt eingelegtes Kabel verbindet SYS mit SYS und GND mit GND.

SYS führt vier Kontakte, GND ebenso. Das sind 2 A gegen höchstens 1,2 A Spitzenstrom des Geräts. Ein Leiter des Kabels hat etwa 0,82 Ohm/m. Bei 20 cm und vier parallelen Leitern hin und vier zurück fallen bei 1,2 A etwa 0,1 V ab, bei Dauerlast (etwa 0,6 A) 0,05 V.

## Versorgung

- **Laden:** TP4056 (C16581) aus VBUS, 2,2 k an PROG. Das Datenblatt nennt dafür 425 bis 575 mA (S. 4), Mitte etwa 500 mA. CHG und STDBY gehen als offene Kollektoren an GPIO46 und 49.
- **Lastteilung:** VBUS speist SYS über die Schottkydiode SS210. Der P-FET AO3401A verbindet den Akku mit SYS, solange kein USB steckt. Mit USB sperrt sein Gate (100 k nach GND, Gate an VBUS), der Lader lädt nur den Akku.
- **Akkuschutz:** XB5353A (C80628) mit 100 Ohm und 100 nF an VDD, Tiefentladung ab 2,3 bis 2,5 V, Freigabe ab 3,0 V (Datenblatt S. 3), dazu Überladung, Überstrom und Kurzschluss, in der Minusleitung.
- **3,3 V:** TLV62569 (C141836), Abwärtswandler 2 A, mit 2,2 uH (C83423) und 22 uF. Teiler 100 k / 22 k gibt 3,327 V. Ein RT9080 reicht für Modul und Display nicht: Modul 375 mA beim Senden, Panel-Logik und Touch bis 240 mA, LED-Treiber-Logik 12 mA ergeben 627 mA Spitze gegen 610 mA Mindest-Strombegrenzung. Dazu kämen bei 230 K/W und 1,1 V Abfall mehr als 150 K Erwärmung. Der Wandler arbeitet bis etwa 3,42 V Eingang mit voller Ausgangsspannung (3,3 V + 0,63 A x (0,1 Ohm FET + DCR)), darunter geht er in 100 % Tastgrad, und der Wächter TLV803S hält das Modul ab 2,93 V im Reset.
- **Analog:** eigener RT9080-33 (C841192) aus SYS für CS1237 und Brücke, freigegeben von 3V3. Die Brücke wird über AO3401A (GPIO7) geschaltet. CS1237 misst ratiometrisch: REFIN an der Brückenspeisung, Eingänge über 100 Ohm mit 100 nF differentiell und 10 nF je Leitung gegen GNDA.
- **Einschalten:** Der Taster des Drehgebers zieht PWR_BTN nach GND. Damit schaltet Q2 (P-FET) EN des Abwärtswandlers ein, R7 1 M und C6 1 uF halten ihn etwa 1,4 s. In dieser Zeit setzt die Firmware PWR_HOLD (GPIO5). Zum Ausschalten nimmt sie PWR_HOLD zurück. Der Taster ist über 1N4148 auch als ENC_SW (GPIO2) lesbar.
- **Hintergrundlicht:** TPS61169 (C71045), Aufwärtswandler für 8 LEDs in Reihe, bis 27,2 V und 40 mA. RSET 5,1 Ohm gibt 40 mA (204 mV / 5,1 Ohm, Datenblatt S. 5). PWM von GPIO25 auf CTRL. 4,7 uH (Isat 2,5 A, 98 mOhm), SS210, 2 x 1 uF 50 V am Ausgang. Bei offenem Ausgang schaltet der Baustein bei 36 bis 39 V ab (Überspannungsschutz, Datenblatt S. 6); die Kondensatoren halten 50 V. Eingangsstrom bei 3,0 V Akku etwa 0,43 A, Spitze in der Spule etwa 0,67 A.
- **Wächter:** TLV803S (C132016), offener Drain auf CHIP_EN, 2,93 V.

### Strom im ausgeschalteten Zustand

Akku steckt, kein USB, Gerät aus (Abwärtswandler, RT9080 und TPS61169 abgeschaltet). Werte aus den Datenblättern, typisch und höchstens.

| Teil | typisch | höchstens |
|---|---|---|
| XB5353A Akkuschutz | 2,8 uA | 6 uA |
| TP4056, Rückstrom aus dem Akku | 1 uA | 2 uA |
| TLV62569 abgeschaltet | 0,1 uA | 2 uA |
| RT9080 abgeschaltet | 0,1 uA | 0,5 uA |
| TPS61169 abgeschaltet | | 2 uA |
| SS210 Sperrstrom | 1 uA | 1 uA |
| AO3401A Lastteilung, Leckstrom | | 1 uA |
| Akkuteiler: 1 M aus VBAT in die Schutzdiode des stromlosen Moduls | 3,2 uA | 3,7 uA |
| Summe | etwa 9,6 uA | etwa 18 uA |

Damit bleibt die Waage unter 20 uA. Ein Akku mit eigener Schutzplatine zieht deren Strom zusätzlich.

### Strom im Tiefschlaf

Modul im Tiefschlaf, Panel über Q5 aus, Brücke aus.

| Teil | Strom |
|---|---|
| Modul | 12 uA |
| TLV62569 Ruhestrom | 35 uA |
| Teiler am Rückkopplungspin | 27 uA |
| TLV803S | 9 bis 15 uA |
| RT9080 Analog | 2 bis 4 uA |
| Pull-ups des Drehgebers (je 33 uA, wenn ein Kontakt in der Rastlage geschlossen ist) | 0 bis 66 uA |
| R68 am Gate von Q5 | 3,3 uA |
| GPIO36: 10 k im Modul nach 3,3 V in den Eingang des stromlosen Panels | bis 0,27 mA |

Ohne den letzten Posten sind es etwa 90 bis 160 uA. Ob der Pull-up an GPIO36 im Tiefschlaf Strom führt, hängt davon ab, ob VDD_SPI dabei abgeschaltet ist; das ist nicht geprüft. Den Ruhestrom des Panels ohne Logikversorgung nennt sein Datenblatt nicht.

### Akku verkehrt herum

Die Akkubuchse ist JST PH 2-polig, stehend, mit großem + und − im Druck neben den Pins. Käufliche Akkus mit JST-PH-Stecker haben keine einheitliche Polung. Steckt einer verkehrt:

- Der XB5353A liegt mit 100 Ohm in VDD. Die Diode von GND nach VDD in ihm leitet, der Strom bleibt bei etwa (3,7 V − 0,7 V) / 100 Ohm = 30 bis 35 mA. Laut Hersteller übersteht der Baustein das. Er öffnet seinen FET nicht, die Platinenmasse liegt dann über etwa 100 k an keinem festen Potenzial, und SYS bekommt keine negative Spannung.
- Vor dem ersten Einstecken die Polung des Akkus mit einem Messgerät gegen den Druck prüfen.

## USB-C und Rückplatine

Die Buchse HRO TYPE-C-31-M-12 (C165948) liegt auf der Lasche der Rückplatine. Ihre Vorderkante steht 0,4 mm über die Platinenkante, bei y = −129,7, 0,3 mm hinter der Außenfläche der Rückwand. Der Stecker sitzt so gerade in der Wand. CC1 und CC2 haben je 5,1 k nach GND und gehen über 10 k an GPIO50/51, damit die Firmware die Stromangabe des Netzteils lesen kann. SRV05-4A schützt D+, D− und VBUS.

Dass USB-C, Lader und Akku auf die Rückplatine gewandert sind, hat die Hauptplatine vereinfacht: kein Ausschnitt für die Buchse mehr, keine Laderwärme neben dem Analogteil, der Akkuteiler sitzt neben dem Akku. Kürzer wird sie nicht. Die Länge geben Display (Kabel links), Drehgeber rechts daneben und das Modul mit Antenne am rechten Ende vor.

Warum die Hauptplatine nicht unter 100 mm passt: Das Display ist 105,5 mm breit, sein 40-poliges Kabel kommt bei u = −56 an, der Drehgeber sitzt mit 40-mm-Knopf bei u = 65, das Modul mit der Antenne außerhalb von Display und Knopf bei u = 81. Damit liegt sie in JLCPCBs Preisklasse für 4 Lagen nach Fläche, ohne den Sonderpreis bis 100 x 100 mm.

## Erweiterung auf der Rückplatine

Unbestückt, für später:

- **Qwiic** J4 (JST SH 1,0 mm, 4-polig, C160404): 1 GND, 2 3V3, 3 SDA, 4 SCL, nach der Qwiic-Belegung. Pull-ups 4,7 k sind bestückt.
- **Stiftleiste** J5 (2,54 mm, 7-polig): 3V3, SYS, GND, IO52, IO53, TX, RX.
- **Lochraster** 7 x 7 mit 2,54 mm, 18 x 18 mm, frei von Bahnen.

## Bestelldateien

fab/jlcpcb-order und fab/jlcpcb-order-rueck enthalten je das Gerber-Zip (Kupfer, Maske, Paste und Druck beider Seiten, Umriss, metrische Bohrdateien), die BOM (Comment, Designator, Footprint, LCSC Part #) und die CPL (Designator, Mid X, Mid Y, Layer, Rotation). Drehung und Versatz der CPL sind gegen JLCPCBs eigene Footprints gerechnet (scripts/checks/jlc_fit.py); das Ergebnis und die Lage von Pin 1 für die Bestückungsvorschau stehen am Ende von fab/checks.txt und fab/checks-rueck.txt. styr-waage-tht.csv nennt den Drehgeber zum Selbstlöten und wird nicht hochgeladen.

Die beiden Platinen werden getrennt bestellt (Begründung unter Kosten).

Hauptplatine:

| Einstellung | Wert |
|---|---|
| Gerber-Datei | fab/jlcpcb-order/styr-waage-gerbers.zip |
| Material, Lagen | FR-4, 4 |
| Maße, Menge | 173 x 48 mm (aus dem Zip), 5 |
| Lagenaufbau | JLCPCBs Standard für 4 Lagen, 1,6 mm (In1 Masse, In2 3,3 V) |
| Produktart, Lieferform | Industrie-/Konsumelektronik, Einzelplatine |
| Dicke | 1,6 mm |
| Farbe, Druck | grün, weiß |
| Oberfläche | ENIG (0,5-mm-Stecker und Modul mit Pads unter dem Gehäuse brauchen ebene Pads) |
| Außenkupfer, Vias | 1 oz, abgedeckt |
| Kennzeichnung | keine. JLCPCB druckt seit Mai 2026 keine Bestellnummer mehr und setzt ohne Auftrag keine; die Platine hat keinen Platzhalter |
| Lötkanten, Kantenmetallisierung, Goldkontakte, Impedanz | nein |
| Bestückung | ja, **Standard** (das Modul gibt es nur dort), Oberseite, 5 Stück, Fräsränder von JLCPCB, Bestückung bestätigen: ja |
| BOM, CPL | styr-waage-bom.csv, styr-waage-cpl.csv |
| Nicht bestückt | SW3 (Drehgeber, selbst löten); Testpunkte und Löcher haben keine Teile |

Rückplatine:

| Einstellung | Wert |
|---|---|
| Gerber-Datei | fab/jlcpcb-order-rueck/styr-waage-rueck-gerbers.zip |
| Material, Lagen | FR-4, 2 |
| Maße, Menge | 72 x 32 mm (aus dem Zip), 5 |
| Produktart, Lieferform | Industrie-/Konsumelektronik, Einzelplatine |
| Dicke | 1,6 mm |
| Farbe, Druck | grün, weiß |
| Oberfläche | bleifrei HASL |
| Außenkupfer, Vias | 1 oz, abgedeckt |
| Kennzeichnung | keine (wie oben) |
| Lötkanten, Kantenmetallisierung, Goldkontakte, Impedanz | nein |
| Bestückung | ja, Economic, Oberseite, 5 Stück, Fräsränder von JLCPCB, Bestückung bestätigen: ja |
| BOM, CPL | styr-waage-rueck-bom.csv, styr-waage-rueck-cpl.csv |
| Nicht bestückt | J4 (Qwiic), J5 (Stiftleiste), LR1 (Lochraster): nicht in BOM und CPL |

Dazu als Teil im selben Warenkorb: 5 x FFC C6936425 (Kabel). In der Bestückungsvorschau Pin 1 und Polung gegen die Tabellen am Ende der Prüfdateien vergleichen, vor allem Modul, Spannungsregler, CS1237, Dioden, USB-Buchse und Akkubuchse.

## Kosten

Preise der JLCPCB-Teile-API vom 2026-12-18 in der Staffel für die Stückzahl, mit 10 % Zugabe. Gebühren nach jlcpcb.com/help/article/pcb-assembly-price (Stand der Seite 2026-10-22). Ohne Versand, Zoll und Steuer, ohne Display. Alle Preise sind Listenpreise, kein Angebot.

| | 5 Geräte | je Gerät | 100 Geräte | je Gerät |
|---|---|---|---|---|
| Hauptplatine: Teile (davon Modul 54,73 $ bzw. etwa 980 $) | 74,11 $ | | 1259,97 $ | |
| Hauptplatine: Drehgeber zum Selbstlöten | 5,22 $ | | 59,44 $ | |
| Hauptplatine: Standard-Bestückung | 89,91 $ | | 150,19 $ | |
| Hauptplatine: Leiterplatte 4 Lagen, nur Flächenanteil (Untergrenze) | 2,93 $ | | 58,63 $ | |
| **Hauptplatine** | **172,18 $** | **34,44 $** | **1528,22 $** | **15,28 $** |
| Rückplatine: Teile | 7,03 $ | | 105,98 $ | |
| Rückplatine: Economic-Bestückung | 23,35 $ | | 40,68 $ | |
| Rückplatine: Leiterplatte 2 Lagen | 2,00 $ (Sonderpreis) | | 15,42 $ (Schätzung) | |
| **Rückplatine** | **32,38 $** | **6,48 $** | **162,08 $** | **1,62 $** |
| Kabel C6936425 | 1,21 $ | | 17,21 $ | |
| **Summe** | **205,77 $** | **41,15 $** | **1707,51 $** | **17,08 $** |

Für 100 Geräte reicht der heutige Bestand des Moduls nicht (23 Stück); die Zeile gilt, wenn JLCPCB nachbestellt oder das Modul beigestellt wird.

**Standard statt Economic für die Hauptplatine:** Das Modul C55371223 bestückt JLCPCB nur in Standard. Economic ohne Modul kostet an Gebühren 46,30 $ statt 89,91 $ bei 5 Platinen. Standard kostet also 43,61 $ je Bestellung mehr (8,72 $ je Platine), bei 100 Platinen 58,90 $ (0,59 $ je Platine). Dafür lötet JLCPCB das Modul. Selbst einlöten ginge nur mit Heißluft oder Heizplatte: Alle 99 Pads liegen unter dem 22 x 24 mm großen Modul, ohne Lötkante.

**Getrennt bestellen statt im Nutzen:** Die Rückplatine im Nutzen der Hauptplatine würde mindestens kosten: 2,69 $ mehr Leiterplattenfläche (Nutzen 173 x 92 mm statt 173 x 48 mm, zur Untergrenze der 4-Lagen-Rate), 12,24 $ für 8 zusätzliche Teiletypen in Standard und 0,91 $ für 114 Lötstellen je Platine, zusammen 15,84 $. Getrennt kostet die Rückplatine an Gebühren und Leiterplatte 25,35 $. Der Nutzen spart also höchstens 9,51 $. Dagegen stehen: JLCPCBs Preis für 4 Lagen liegt deutlich über der Untergrenze und wächst mit der Fläche, verschiedene Designs in einem Nutzen kosten Aufpreis, und die Ausbrechstege ließen Reste an der Kante, an der die USB-Buchse bündig mit der Rückwand abschließen soll. Getrennt ist der sichere Weg.

**Warum die Hauptplatine teuer ist:** Gut die Hälfte sind Teile, davon 55 $ das Modul. Die Standard-Bestückung kostet je Bestellung fest 34 $ (Rüsten, Schablone) und 1,53 $ für jeden der 34 Teiletypen. Der Preis der 4-Lagen-Leiterplatte selbst steht erst im Angebot auf jlcpcb.com.

## Mechanik und masse.toml

Die Hauptplatine liegt in der Ebene n = 11 hinter der Front, Bestückungsseite zur Front. Bauhöhen über der Platine (aus den 3D-Modellen, geprüft von waage_fab.py gegen masse.toml):

- hinter dem Display höchstens 4,5 mm, sonst 4,0 mm (hoehe_bauteile_max);
- in den Sperrflächen des Gehäuses (sperr_vorderseite: Leisten des Klemmrahmens, versteiftes Displaykabel) die dort genannte Höhe;
- Ausnahmen: der Drehgeber und die Wägezellenbuchse J5 (JST PH liegend, 5,5 mm, stecker_hoehe);
- Rückseite: nur die Lötstellen des Drehgebers, unter 2,5 mm.

Die Rückplatine hat 12 mm frei bis zum Rippenträger (freiraum_oben). Am höchsten ist die unbestückte Stiftleiste J5 mit 8,5 mm, bestückt die stehende Akkubuchse mit 6,6 mm.

Die Löcher sind M3 mit 3,2 mm. Um jedes bleibt ein Kreis von 3,5 mm Radius frei von Kupfer und Bauteilen (Kopf ISO 14583 mit 5,7 mm plus Rand).

Änderungen dieses Durchgangs an masse.toml, alle in [platine] und [rueckplatine]:

| Schlüssel | vorher | jetzt | Grund |
|---|---|---|---|
| [platine] u_min | −75,0 | −75,0 | Zwischenzeitlich −79,5, solange das Display 4 mm weiter links saß (985344c); mit der endgültigen Lage (38a305f) wieder wie zuvor. |
| [platine] loecher, Loch links unten | −71 / 52 | −44 / 52 | Lag im Weg des 40-poligen Kabels. Das Gehäuse hat es danach mit dem Display verschoben, zuletzt auf −39,76 / 52 (38a305f). |
| [platine] usb_v, usb_kante, usb_mitte_n, usb_ueberstand, stecker_akku_u | | entfernt | USB-C, Lader und Akku sitzen auf der Rückplatine. |
| [platine] kabel_rueck_u, kabel_rueck_laenge | | 82,0 und 200,0 | FFC-Stecker an der Unterkante, dort, wo das Gehäuse das Kabel rechts am Kabel der Wägezelle vorbeiführt. Bei u = 75 hätten sich die beiden Kabel im Gehäusemodell gekreuzt. |
| [platine] loecher, Loch rechts unten | 93,5 / 52 | 93,5 / 44,5 | Platz für den Kabelstecker: sein rechtes Haltepad reicht bis u = 96,8, um das Loch bleiben 3,5 mm frei. Das Gehäuse erzeugt den Dom aus diesem Wert. |
| [platine] stecker_hoehe, stecker_wiegezelle_u | | 5,5 und 37,0 | Die liegende JST-PH-Buchse der Wägezelle ist 5,5 mm hoch, mehr als hoehe_bauteile_max. |
| [rueckplatine] loecher neben der Buchse | x 57 und 71, dann 55,5 und 72,5 | x 55 und 73 | Bei 57/71 überdeckte der Schraubenkopf das Buchsengehäuse, bei 55,5/72,5 überlappten sich noch die Sperrflächen von Kopf und Buchse (DRC). Jetzt 1,7 mm Luft. |

fpc40_u, fpc6_u, fpc40_v und fpc6_v folgen aus [display]: u = linke Modulkante + kabel40/6_mitte_von_links, v = Modulunterkante − 38,85 (gleicher Kabelweg ab der Modulkante wie im ersten Entwurf). Das Gehäuse hat sie in a272f88 eingetragen; waage_fab.py prüft, dass sie zu [display] passen.

## Bauteile

Die vollständigen Listen stehen in den BOM-Dateien. Hier die Teile, deren Wahl nicht auf der Hand liegt.

Hauptplatine:

| Teil | Bauteil | LCSC | Warum |
|---|---|---|---|
| U1 | ESP32-S31-WROOM-3-N16R16V | C55371223 | Vorgabe. Nur mit Standard-Bestückung erhältlich. |
| U5, L1 | TLV62569DBV, 2,2 uH SWPA4020S | C141836, C83423 | 3,3 V für Modul und Display; ein RT9080 reicht nicht (siehe Versorgung). |
| U8 | RT9080-33GJ5 | C841192 | Eigener, leiser Regler für Wandler und Brücke. |
| U9 | CHIPSEA CS1237-SO | C7464028 | Vorgabe CS1237. 24 bit, ratiometrisch an der Brückenspeisung. Die bisher übliche Nummer C77801 wird nicht mehr gefertigt (JLCPCB, 2026-12-18). |
| Q4, Q5 | AO3401A | C15127 | Brückenspeisung und Panel-Logik schalten; 85 mOhm schon bei 2,5 V Gatespannung. |
| U6, L2 | TPS61169, 4,7 uH | C71045, C48427 | Hintergrundlicht, 8 LEDs in Reihe. |
| U7 | TLV803S | C132016 | Wächter auf EN, 2,93 V. |
| R30 bis R49 | 22 Ohm 0402 | | Serienwiderstände der Displayleitungen. Basic hat keine Widerstandsnetzwerke unter 470 Ohm. |
| J3 | XUNPU FPC-05FB-40PH20 | C2856837 | Vorgabe, 0,5 mm, 40-polig. |
| J4 | Kinghelm KH-FPC1.0-H2.0SMT-6P | C5123095 | Vorgabe, Touch. |
| J1 | Kinghelm KH-FPC1.0-H2.0SMT-24P | C5123103 | Kabel zur Rückplatine, Kontakte oben und unten, 0,5 A je Kontakt. |
| J5 | JST S5B-PH-SM4-TB, liegend | C265104 | Wägezelle: 1 E+, 2 S−, 3 S+, 4 E−, 5 Schirm. Liegend, damit der Stecker in der Ebene der Platine steckt. |
| SW1, SW2 | Taster TS-1187A | C318884 | Reset und BOOT. |
| SW3 | Alps EC12D1524403 | C112349 | Vorgabe, von Hand gelötet. |

Rückplatine:

| Teil | Bauteil | LCSC | Warum |
|---|---|---|---|
| J1 | HRO TYPE-C-31-M-12 | C165948 | 16-polige USB-C-Buchse mit Schirmlaschen durchgesteckt, hält die Steckkraft. |
| U1 | SRV05-4A | C20615829 | ESD für D+, D− und VBUS; preferred, ohne Ladegebühr. |
| U2 | TP4056 | C16581 | Vorgabe, 500 mA. |
| U3 | XB5353A | C80628 | Vorgabe. Akkuschutz mit eingebautem FET. |
| Q1, D1 | AO3401A, SS210 | C15127, C14996 | Lastteilung. |
| Q2 | 2N7002 | C8545 | Fußpunkt des Akkuteilers abschalten. |
| J2 | JST B2B-PH-SM4-TB, stehend | C160352 | Akku. Stehend, weil auf der Rückplatine 12 mm frei sind. |
| J3 | Kinghelm KH-FPC1.0-H2.0SMT-24P | C5123103 | Kabel zur Hauptplatine. |
| J4 | JST SM04B-SRSS-TB | C160404 | Qwiic, unbestückt. |

## Von Hand löten und Kaufteile

| Teil | Was | Wie |
|---|---|---|
| SW3 | Drehgeber Alps EC12D1524403 (C112349) | nach der Lieferung von Hand, von der Rückseite: 5 Kontakte und 2 Haltelaschen. Er steht in fab/jlcpcb-order/styr-waage-tht.csv, die nicht hochgeladen wird. |
| Kabel | FFC 1,0 mm 24P 200 mm, Kontakte gleiche Seite (C6936425) | Kaufteil, 1 je Gerät; über JLCPCBs Teileshop oder LCSC |
| Display | Newhaven NHD-4.3-800480CF-ASXP-CTP | Kaufteil |
| J4, J5, LR1 | Erweiterung auf der Rückplatine | nicht bestückt |

## Nicht geprüft

Alles hier beruht auf Datenblättern, Rechnung oder Annahmen und ist erst an einer gebauten Platine sicher.

- **Preis der Hauptplatine:** JLCPCBs Preis für 4 Lagen ist über die API nicht abzufragen. Die Kosten rechnen mit 70,60 $/m² als untere Grenze; das Angebot auf jlcpcb.com wird höher liegen. Alle Preise sind Listenpreise, kein Angebot.
- **Bestand des Moduls:** C55371223 gibt es nur mit Standard-Bestückung. Der Bestand fiel am 2026-12-18 innerhalb weniger Stunden von 87 auf 23 Stück. Für 5 Platinen (6 Teile) reicht er heute; vor der Bestellung neu abfragen. Für 100 Platinen (110 Teile) reicht er nicht; dann bei JLCPCB vorbestellen oder das Modul beistellen.
- **CS1237 C7464028:** Die bisherige Nummer C77801 wird nicht mehr gefertigt. C7464028 ist derselbe CHIPSEA CS1237 im SOP-8, aber JLCPCB hat kein Datenblatt dazu hinterlegt. Pinbelegung aus dem Datenblatt von C77801; JLCPCBs Footprint passt Pad für Pad.
- **Displaystecker C2856837:** Das Datenblatt bei LCSC ist beschädigt. Lage von Kontakten und Öffnung aus JLCPCBs Footprint und der Kinghelm-Zeichnung gleicher Bauart. Am Muster prüfen, bevor das Kabel gesteckt wird.
- **Kabelrichtung:** Pin 1 der Displaykabel nach der Faltung ist hergeleitet, nicht am Muster gesehen. Ebenso, dass das FFC zur Rückplatine (Kontakte gleiche Seite) in beide Stecker mit den Kontakten richtig herum passt.
- **Kabellänge:** 200 mm sind für den Weg von der Unterkante der Hauptplatine zur Vorderkante der Rückplatine gewählt. Das Gehäusemodell führt das Kabel als vereinfachten Strang; Länge und Faltung des 25 mm breiten Kabels sind nicht am Muster geprüft.
- **USB über das Flachkabel:** D+ und D− laufen 20 cm über ein ungeschirmtes FFC ohne definierte Impedanz. Full Speed (12 Mbit/s) sollte gehen, High Speed nicht sicher. Empfehlung: in der Firmware auf Full Speed begrenzen.
- **Strom im Tiefschlaf:** Der 10-k-Pull-up an GPIO36 im Modul kann bis 0,27 mA in das stromlose Panel treiben. Der Ruhestrom des Panels ist im Datenblatt nicht genannt. Messen.
- **Abwärtswandler unter Last:** Die Rechnung mit 627 mA Spitze und 3,42 V Mindesteingang ist nicht gemessen; ebenso die Erwärmung von TLV62569 und TPS61169.
- **Hintergrundlicht:** 40 mA bei 8 LEDs, Helligkeit und Spulenstrom bei leerem Akku nicht gemessen.
- **Akku verkehrt herum:** Verhalten des XB5353A beruht auf der Herstellerangabe.
- **Wägezelle:** Rauschen, Drift und Abstand des Analogteils zu den schnellen Leitungen sind nicht gemessen. Farben der Adern (rot E+, weiß S−, grün S+, schwarz E−) nach der üblichen Belegung; an der gelieferten Zelle prüfen.
- **Funk:** Antenne über der Kante, Reichweite im Gehäuse nicht gemessen.
- **Bestückungsvorschau:** Lage und Drehung der Teile wurden gegen JLCPCBs Footprints gerechnet, nicht in JLCPCBs Vorschau angesehen. "Confirm parts placement" bei der Bestellung einschalten.
- **Firmware:** Keine Firmware auf der Platine gelaufen.
