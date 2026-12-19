# Platinen der Styr-Waage, rev A

Die Waage hat zwei Platinen, beide aus Skripten gebaut und bei JLCPCB bestückt.

Die **Hauptplatine** ist 173 x 48 mm groß, hat 4 Lagen (Signal, Masse, 3,3 V, Signal) und ist 1,6 mm dick. Sie liegt parallel hinter der Front. Alle SMD-Teile und der Drehgeber sitzen auf der Seite, die zur Front zeigt; auf der Rückseite stehen nur die sieben Lötstellen des Drehgebers. Darauf sitzen:

- das Modul ESP32-S31-WROOM-3 rechts oben, Antenne über die Oberkante;
- die Stecker für Display (40-polig) und Touch (6-polig);
- der Wandler CS1237 für die Wägezelle mit eigenem Regler und Buchse;
- der 3,3-V-Abwärtswandler, der Treiber für das Hintergrundlicht und das Einschalten über den Drehgeber;
- der Verstärker für den Lautsprecher mit seiner Buchse an der Unterkante;
- der FFC-Stecker zur Rückplatine an der Unterkante rechts.

Die **Rückplatine** ist 72 x 32 mm groß (mit der Lasche unter der Buchse), hat 2 Lagen und ist einseitig bestückt. Sie liegt waagrecht am Boden an der Rückwand. Darauf sitzen:

- die USB-C-Buchse mit CC-Widerständen und ESD-Schutz, bündig in der Rückwand;
- der Reset-Taster hinter einem Nadelloch in der Rückwand;
- Lader mit Temperaturfühler, Akkuschutz und Lastteilung über einen Power-Mux;
- die Akkubuchse, die VBUS-Erkennung und der schaltbare Akkuteiler;
- eine unbestückte Erweiterung: Qwiic, Stiftleiste und Lochraster.

Ein 305 mm langes Flachkabel (FFC, 24-polig, 1,0 mm, Molex 0151670419) verbindet die beiden Platinen.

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
kpy scripts/waage_fab.py                          # Nutzen fab/nutzen, fab/jlcpcb-order, fab/checks.txt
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
python scripts/skizze_kabel.py                    # bilder/kabel-lage.png
kcli pcb render --side top --width 2400 --height 1100 --zoom 1.0 --quality high --background opaque -o bilder/haupt-nutzen.png fab/nutzen/styr-waage-nutzen.kicad_pcb
kcli pcb render --side top --width 2400 --height 900 --zoom 1.0 --quality high --background opaque -o bilder/haupt-oben.png styr-waage.kicad_pcb
kcli pcb render --side bottom --width 2400 --height 900 --zoom 1.0 --quality high --background opaque -o bilder/haupt-unten.png styr-waage.kicad_pcb
kcli pcb render --side top --width 2400 --height 1600 --zoom 0.8 --rotate "-45,0,30" --perspective --quality high --background opaque -o bilder/haupt-3d.png styr-waage.kicad_pcb
kcli pcb render --side top --width 2400 --height 1200 --zoom 1.0 --quality high --background opaque -o bilder/rueck-oben.png styr-waage-rueck.kicad_pcb
kcli pcb render --side bottom --width 2400 --height 1200 --zoom 1.0 --quality high --background opaque -o bilder/rueck-unten.png styr-waage-rueck.kicad_pcb
kcli pcb render --side top --width 2400 --height 1600 --zoom 0.8 --rotate "-45,0,30" --perspective --quality high --background opaque -o bilder/rueck-3d.png styr-waage-rueck.kicad_pcb
```

route.py braucht Freerouting 2.6.0 und Java 25. Beide werden über Umgebungsvariablen gefunden; installiert wird nichts:

```
FREEROUTING_JAR=<Ordner>/freerouting-2.6.0.jar
FREEROUTING_JAVA=<Java 25>/bin/java.exe
```

Das Routing fällt von Lauf zu Lauf etwas anders aus. Deshalb nach jedem Routing DRC, Fertigungsskript und Renderings wiederholen. Die Hauptplatine braucht 15 bis 60 Minuten, die Rückplatine eine. JLCPCBs eigene Footprints für die Passprüfung liegen in fab/jlc_footprints; `python scripts/checks/easyeda_fp.py C1234` holt einen neuen. Die rohen Antworten der Teile-API in fab/jlc_parts enthalten signierte Adressen und sind nicht eingecheckt.

Ergebnisse des letzten Laufs (2026-12-18, dritte Runde: Reset-Taster, Lautsprecher, Temperaturfühler am Lader):

| | Hauptplatine | Rückplatine |
|---|---|---|
| ERC | 0 Fehler, 0 Warnungen | 0 Fehler, 0 Warnungen |
| DRC mit allen Stufen und Schaltplan-Parität | 0 Verstöße, 0 offen, 0 Footprint-Fehler | 0 Verstöße, 0 offen, 0 Footprint-Fehler |
| Fertigungsskript | PROBLEMS: none | PROBLEMS: none, Lage des Reset-Tasters gegen masse.toml ok |
| Passung gegen JLCPCBs Footprints | alle 113 CPL-Teile ok | alle 35 CPL-Teile ok |
| Umriss, Bohrungen | Nutzen 173 x 72 mm geschlossen (Platine 173 x 48 mm); 638 durchkontaktiert, 54 ohne Hülse | 72 x 32 mm geschlossen; 169 durchkontaktiert, 8 ohne Hülse |
| Druck | 0,15 mm Linie, 1,0 mm Schrift | 0,15 mm Linie, 1,0 mm Schrift |
| Bahnbreiten | SYS 0,8 mm auf ganzer Länge, 3V3 0,5 mm, Lautsprecher 0,4 mm, Schaltknoten nur auf F.Cu | SYS, VBUS, VBAT 0,3 bis 0,6 mm |
| Bestand für 5 (jlc_parts.py) | alles lieferbar; knappstes Teil das Modul C55371223 mit 12 Stück (abgefragt 2026-12-18), 6 nötig | alles lieferbar; knappstes Teil der FFC-Stecker C5123103 mit 2959 |
| Pinprofil der Firmware (firmware/werkzeuge/pins-pruefen.py) | 46 Pins stimmen | |

Gerber, BOM und CPL in fab/jlcpcb-order und fab/jlcpcb-order-rueck sind aus genau den eingecheckten Platinendateien exportiert, zu denen die DRC-Berichte fab/drc.rpt und fab/drc-rueck.rpt gehören. Die Gerberlagen beider Zips wurden einzeln gerastert (gerber_view.py) und angesehen, ebenso alle Renderings. Die Kollisionsprüfung des Gehäuses (gehaeuse/ausgabe/pruefung-blende.json) rechnet mit diesen Werten, auch mit Lautsprecher, Lautsprecherlitze, Reset-Taster und Nadelloch, und meldet weder Kollision noch Fehler. Die Litze des Lautsprechers braucht dort 150 mm Weg bei 150 mm Länge, also ohne Reserve.

![Hauptplatine von hinten](bilder/haupt-unten.png)
![Hauptplatine schräg](bilder/haupt-3d.png)
![Rückplatine schräg](bilder/rueck-3d.png)

## Entwurfsregeln

Die Regeln in den .kicad_pro- und .kicad_dru-Dateien sind mindestens so streng wie JLCPCBs Fertigungsgrenzen (jlcpcb.com/capabilities/pcb-capabilities). Die DRC prüft sie.

| | JLCPCB | Regel der Platinen | Auf den Platinen |
|---|---|---|---|
| Bahnbreite / Abstand | 0,10 / 0,10 mm (2 Lagen), feiner bei 4 Lagen | 0,15 / 0,15 mm | Signale 0,2 mm, Display 0,15 mm, 3V3 0,5 mm, SYS 0,8 mm (Rückplatine 0,3 bis 0,6 mm), Hintergrundlicht und Lautsprecher 0,4 mm |
| Via Loch / Durchmesser | 0,15 / 0,25 mm, ab 0,3 mm ohne Aufpreis | 0,3 / 0,6 mm | 0,3 / 0,6 mm, abgedeckt |
| Ring um ein Bauteilloch | 0,18 mm, empfohlen 0,25 mm | 0,2 mm | Drehgeber 0,35 mm, USB-Schirm 0,2 mm, Lochraster 0,4 mm |
| Loch zu Bahn | 0,28 mm | 0,3 mm | |
| Loch zu Loch | 0,45 mm zwischen Padlöchern | 0,5 mm (Vias untereinander 0,3 mm) | |
| Kupfer zur Fräskante | 0,2 mm | 0,3 mm | |
| Druck Linie / Schrifthöhe | 0,15 / 1,0 mm | 0,15 / 1,0 mm (DRC und Fertigungsskript) | |
| Druck zu Pad | 0,15 mm | 0,15 mm | |
| Analogteil zu Display-, USB- und Hintergrundlicht-Leitungen | | 1,5 mm (DRU-Regel analog_abstand) | |

KiCads Footprints zeichnen den Druck 0,12 mm breit; gen_lib.py verbreitert ihn auf 0,15 mm. Freerouting kennt die Kantenregel und die Analogregel nicht: Sperrflächen halten 0,5 mm Rand an den Kanten, und route.py gibt Freerouting die Analogregel als Specctra-Klassenabstand von 1,6 mm.

Freerouting schnürt Bahnen ein, wo es eng wird, und eine seiner Ausweichstrategien ("continue-auto-neck") schnürt ganze Strecken ein, auch Versorgungen; abschalten lässt sie sich in 2.6.0 nicht. route.py routet deshalb in zwei Läufen: Zuerst nur die Versorgungen (Netzklassen SYSPWR, POWER, HV, alle anderen über --router.ignore_net_classes ausgenommen), die danach gesperrt werden, dann den Rest. Am Ende sind sie wieder frei. Die Massepads der Displaystecker, die Massepads von C41 und C42 und das Exposed Pad des Verstärkers haben feste Vias aus waage_board.py, damit Freerouting sie nicht zwischen fremden Bahnen einschließt. Außerdem setzt route.py nach dem Import jede Bahn wieder auf die Breite ihrer Netzklasse, wo 0,25 mm Abstand zu fremdem Kupfer bleiben (1,6 mm zwischen Analog- und lauten Klassen), sonst so breit wie möglich. Auf der Rückplatine routet Freerouting die Versorgungen mit 0,3 mm, weil 0,6 mm nicht an die Pins des TPS2116 (0,5 mm Raster) passen; danach verbreitert route.py sie auf bis zu 0,6 mm. Die kleinen Verbraucher an SYS auf der Hauptplatine (Taster-Pull-up R6, C5) hängen aus demselben Grund an SYS_S hinter der 0-Ohm-Brücke R74. Bleibt eine Versorgung danach auf mehr als 2 mm unter drei Vierteln ihrer Klassenbreite (Freerouting hat sie dann auf ganzer Strecke eingeschnürt und andere Bahnen dicht daneben gelegt), bleibt nach finish() eine Verbindung offen oder meldet die DRC einen Fehler, routet route.py neu, höchstens dreimal, und bricht sonst mit Fehler ab.

## Aufbau der Hauptplatine

Lagen nach JLCPCBs Standardaufbau für 4 Lagen, 1,6 mm (Prepreg 0,21 mm, Kern 1,07 mm): F.Cu Signale und Masse, In1 durchgehend Masse, In2 durchgehend 3,3 V (unter dem Analogteil und unter den beiden Spulen ausgespart), B.Cu Signale und Masse. In2 ist eine reine Versorgungslage, Freerouting legt dort keine Bahnen. Damit liegt jede Bahn auf F.Cu 0,21 mm über der Masse In1 und jede Bahn auf B.Cu 0,21 mm über der 3,3-V-Fläche In2, die über die Abblockkondensatoren wechselstrommäßig an Masse hängt. Die Masseflächen sind mit Vias vernäht.

- **Modul** rechts oben, die Platinenkante liegt 12,05 mm über der Padfeldmitte (Datenblatt S. 67: Antennenbereich ab 12,0 mm). Die Antenne steht 5,95 mm über die Oberkante. Links und rechts der Antenne sind schmale Streifen frei von Kupfer, ohne die Massevias unter dem Modul zu verdrängen.
- **Display**: 22-Ohm-Widerstände in allen Daten-, PCLK-, DE-, HSYNC- und VSYNC-Leitungen sitzen zweireihig direkt am Modul.
- **Wandler** CS1237 links neben dem Drehgeber, mit seiner Buchse an der Unterkante. Dieser Teil ist am weitesten von TPS61169, Modul und PCLK entfernt. Er hat seine eigene Masse GNDA, die nur über R60 (0 Ohm) an GND hängt; die Fertigungsprüfung stellt sicher, dass kein anderes Teil beide Netze berührt.
- **Hintergrundlicht** links oben über dem 40-poligen Stecker, kurz zu den LED-Pins des Kabels. Der Schaltknoten läuft 3 mm senkrecht von U6 Pin 1 in die Spule und 4,4 mm waagrecht zur Diode, beides als feste Bahn auf F.Cu.
- **3,3-V-Wandler und Einschalten** rechts vom Drehgeber unter dem Modul, darunter der Kabelstecker zur Rückplatine. Der Schaltknoten des Wandlers ist 2 mm lang, auf F.Cu. SYS kommt am Kabelstecker an und läuft als 0,8-mm-Bahn zum Hintergrundlicht am linken Ende.
- **Messbrücken** R70 (Modul), R71 (Panel-Logik) und R72 (Wandler mit Brücke), je 0 Ohm in 0805: auslöten und ein Strommessgerät an die beiden Pads legen.
- **Lautsprecher:** Verstärker U10 rechts neben der Wägezellenbuchse, außerhalb des Displays, über seiner Buchse J6 an der Unterkante. Ausgänge 3 mm bis zur Buchse, Rückstrom nach rechts zum Kabelstecker. Messbrücke R75 (0 Ohm 0805) für seinen Strom.

## Pin 1 der Displaystecker

![Herleitung Pin 1](bilder/fpc40-pin1.png)

Das 40-polige Kabel tritt an der Unterkante des Displays aus und wird an der Wurzel um 180 Grad auf die Rückseite gelegt. Die Faltachse läuft waagrecht (entlang u). Deshalb bleibt links links: Von vorn gesehen liegt Kabelpin 1 nach der Faltung weiterhin links, und das Kabel kommt von unten in den Stecker. Die Kontakte zeigen nach der Faltung zur Platine.

Der Stecker (XUNPU FPC-05FB-40PH20, C2856837) sitzt mit der Öffnung nach unten. Von vorn gesehen hat er dann Pad 1 rechts. Steckerpad p trägt also Kabelpin 41 − p. Der Bestückungsdruck zeigt neben dem Stecker "1" links und "40" rechts für die Kabelpins. Beim 6-poligen Touchstecker (Kinghelm C5123095) liegt Pad 1 links (Footprint x = −2,5): Pad p trägt Kabelpin p. Der Druck "1 TOUCH 6" stimmt damit überein.

Das Datenblatt von C2856837 bei LCSC ist beschädigt und ließ sich nicht lesen. Die Lage von Kontakten und Öffnung stammt aus JLCPCBs eigenem Footprint und aus der Zeichnung des Kinghelm-Steckers gleicher Bauart (Kontakte hinten, Öffnung vorn). Vor dem ersten Stecken am Muster nachsehen.

## Pinbelegung

Modulpads nach dem Datenblatt ESP32-S31-WROOM-3 v0.7, Zustand nach dem Reset aus dem Chipdatenblatt v0.6, Tabelle 2-1 (IE: Eingang an, WPU: schwacher Pull-up an, USB_PU: USB-Pull-up an). Massepads: 1, 2, 26, 47, 48, 72 bis 90 und 92 bis 99 (32 Pads). Frei: 15 Pads.

| Pad | GPIO | Netz | Strapping, Beschaltung | Nach dem Reset |
|---|---|---|---|---|
| 3, 4 | | +3V3_MOD | über Messbrücke R70 an +3V3; 22 uF und 100 nF am Modul | |
| 5 | | CHIP_EN | 10 k nach 3V3, 1 uF, Reset-Taster SW1, Wächter TLV803EA30; über R78 (470 Ohm, direkt an J1) und Kabelpin 3 an den Reset-Taster der Rückplatine | |
| 8 | 0 | WZ_SCLK | | IO |
| 9 | 1 | WZ_DOUT | | IO |
| 6 | 2 | ENC_SW (Taster des Drehgebers, LP-GPIO) | | IO |
| 7 | 3 | ENC_A | 100 k hoch, 10 k / 10 nF | IO |
| 10 | 4 | LCD_PWR_OFF (Panelversorgung, LP-GPIO) | 1 M nach GND, 100 k und 10 nF zum Gate von Q5: Panel an | IO |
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
| 42 bis 45 | 33 bis 36 | LCD R4 bis R7 | 22 Ohm; GPIO36 Strapping VDD_SPI, im Modul 10 k an VDD33 (Datenblatt S. 60) | 33, 34: USB_PU, IE; 35, 36: IE |
| 46 | 37 | IO37_PD | Strapping JTAG, 10 k nach GND | IE |
| 49 | 38 | I2S_DIN (Lautsprecher) | | IE |
| 50 | 39 | ENC_B | 100 k hoch, 10 k / 10 nF | IE |
| 51 | 40 | LCD_PCLK | 22 Ohm | IE |
| 52 | 42 | BAT_MESS_EN | 1 M nach GND auf der Rückplatine; über 10 k an SD_MODE des Verstärkers (hoch: Akkuteiler und Verstärker an) | IE |
| 53 | 43 | LCD_DE | 22 Ohm | IE |
| 54 | 44 | LCD_HSYNC | 22 Ohm | IE |
| 55 | 45 | LCD_VSYNC | 22 Ohm | IE |
| 56 | 46 | CHG_N | Pull-up intern einschalten | IE |
| 57 | 47 | LED_STAT (rote LED, aktiv low) | 1 k | IE |
| 58 | 48 | VBAT_ADC | 1 nF, auf der Rückplatine noch einmal 1 nF | IO |
| 59 | 49 | STDBY_N | Pull-up intern einschalten | IO |
| 60 | 50 | CC1_ADC | 10 k auf der Rückplatine | IO |
| 61 | 51 | CC2_ADC | 10 k auf der Rückplatine | IO |
| 62 | 52 | EXT_IO1 (Erweiterung) | | IE |
| 63 | 53 | EXT_IO2 (Erweiterung) | | IE |
| 64 | 54 | EXT_SDA (Erweiterung, MTDO) | 4,7 k hoch auf der Rückplatine | IE |
| 65 | 55 | EXT_SCL (Erweiterung, MTCK) | 4,7 k hoch auf der Rückplatine | IE |
| 66 | 56 | I2S_BCLK (Lautsprecher) | | IE |
| 67 | 57 | I2S_LRCLK (Lautsprecher) | | IE |
| 68 | 58 | TXD0 | 470 Ohm, Testpunkt TX | IE |
| 69 | 59 | RXD0 | Testpunkt RX | IE |
| 70 | 60 | STRAP60 | Strapping, 10 k hoch | WPU, IE |
| 71 | 61 | BOOT | Strapping, 10 k hoch, Taster BOOT | WPU, IE |

GPIO38, 56 und 57 tragen I2S zum Lautsprecher und stehen damit nicht mehr in .frei des Firmwareprofils; die Firmware prüft ihr Profil gegen die Netzliste (firmware/werkzeuge/pins-pruefen.py).

Für die Firmware:

- GPIO33 und 34 haben nach dem Reset den USB-Pull-up an; der LCD-Treiber muss die Pins übernehmen.
- GPIO54 bis 57 sind JTAG-Pins (MTDO, MTCK, MTDI, MTMS); für I2C (54, 55) und I2S (56, 57) werden sie als normale GPIOs umgestellt.
- USB läuft über die OTG-Pads 40/41 und das Flachkabel. Full Speed reicht und ist sicherer, siehe "Nicht geprüft".
- PWR_HOLD früh setzen: Die Selbsthaltung hält EN nach dem Loslassen 2,3 bis 5,2 s, davon gehen 200 ms Wächterverzögerung ab.
- Lautsprecher: I2S nach Philips, 16 oder 32 bit, LRCLK nur 8, 16, 32, 44,1, 48, 88,2 oder 96 kHz (nicht 11,025, 12, 22,05, 24), BCLK das 32-, 48- oder 64-Fache. Ton auf dem linken Kanal (oder auf beiden). Vor dem Ton BAT_MESS_EN hoch und 10 ms warten (7,5 ms Einschaltzeit), danach die Daten auf null auslaufen lassen, BAT_MESS_EN tief, dann erst den Takt anhalten. LRCLK nie ohne BCLK abschalten. Töne mit höchstens −3 dBFS (siehe Lautsprecher). Im Tiefschlaf ist der Verstärker über die Pull-downs abgeschaltet; die drei I2S-Pins schwach treiben (kleinste Treiberstärke).
- Das Panel nicht durch GPIO4 low hart einschalten müssen: Das Gate-RC sorgt für den sanften Anlauf, GPIO4 low oder hochohmig genügt.
- Im Tiefschlaf das Panel versorgt lassen (GPIO4 low halten) und über DISP in Standby schicken; siehe Strom im Tiefschlaf.
- Der Reset-Taster in der Rückwand zieht CHIP_EN ohne die Firmware. Danach ist PWR_HOLD hochohmig: Die neu gestartete Firmware setzt es wie beim Einschalten früh, sonst geht das Gerät ohne USB nach 2 bis 4 s aus (C6 entlädt sich über R7 von etwa 2,6 V).

Frei für Erweiterungen bleiben GPIO52 und 53 (an der Stiftleiste der Rückplatine) und GPIO54 und 55 als I2C (Qwiic). Kein GPIO ist ohne Anschluss, kein LP-GPIO ist mehr frei: GPIO0 bis 7 sind belegt. Eine Erweiterung kann deshalb nicht selbst aus dem Tiefschlaf wecken.

## Kabel zur Rückplatine

![Lage des Flachkabels](bilder/kabel-lage.png)

**Kabel:** Molex 0151670419 (Premo-Flex 15167), 24 Leiter, Raster 1,0 mm, 304,8 mm lang, Typ A (Kontakte an beiden Enden auf derselben Seite), Enden 0,30 mm dick mit Versteifung. DigiKey WM16432-ND, 762 Stück auf Lager, 3,25 $ einzeln, 2,76 $ ab 10, 2,35 $ ab 100 (abgefragt 2026-12-18). Zukaufteil, nicht von JLCPCB: Dort und bei LCSC endet diese Reihe bei 200 mm.

**Warum 305 mm:** Das Gehäusemodell führt das Kabel als 25 mm breites Band rechts an Wägezelle und Träger vorbei (gehaeuse/zusammenbau.py; Ergebnis in gehaeuse/ausgabe/pruefung-blende.json, Abschnitt band). Von J3 der Rückplatine bis J1 der Hauptplatine ist dieser Weg ohne Schlaufe 276,5 mm lang, die Luftlinie 200 mm. 200 mm reichen also auf keinen Fall. 305 mm lassen 21,3 mm Reserve; sie liegen als flache Schlaufe am Boden.

**Stecker** an beiden Enden: Kinghelm KH-FPC1.0-H2.0SMT-24P-QCHF (C5123103), 2,0 mm hoch, Kontakte oben und unten, 0,5 A je Kontakt. Hauptplatine: J1 an der Unterkante bei u = 82, Öffnung nach unten. Rückplatine: J3 an der Vorderkante bei x = 64 (masse.toml kabel_x), Öffnung nach vorn; so weit rechts, wie der 31 mm breite Stecker auf die Rückplatine passt.

**Lage des Kabels, eindeutig:**

- An J1 (Hauptplatine) zeigen die Kontakte des Kabels **zur Platine**. Das Kabel verlässt J1 nach vorn unten, biegt um die Unterkante der Hauptplatine nach hinten und läuft am Boden zur Rückplatine. Die Kontaktseite bleibt dabei auf derselben Seite der Laufrichtung und zeigt am Boden nach oben.
- An J3 (Rückplatine) zeigen die Kontakte **nach oben**.
- Ader 1 liegt an beiden Enden links (kleines x, von vorn bzw. von oben gesehen); auf beiden Platinen trägt Pad k den Kabelpin k.
- Den seitlichen Versatz von 18 mm (J3 bei x = 64, J1 bei x = 82) nehmen zwei Falten mit je 45 Grad im Bodenabschnitt auf, gegensinnig: Richtung und Kontaktseite sind danach wieder wie vorher, Ader 1 bleibt links. Keine Verdrehung um die Längsachse.
- Der Druck sagt es an beiden Steckern: "1" und "24" an den Enden, dazwischen "KONTAKTE ZUR PLATINE" (J1) bzw. "KONTAKTE OBEN" (J3).

Ein umgedreht eingelegtes Kabel (Typ A, um 180 Grad gedreht) verbindet Pad k mit Pad 25 − k. SYS bleibt auf SYS und GND auf GND. CHIP_EN (Pad 3) liegt dann auf GND der Rückplatine (Pad 22): Das Modul bleibt im Reset, die Firmware startet nicht, und der Strom bleibt klein, obwohl GND nur noch über zwei Kontakte zurückläuft. Die Signale stimmen nicht (USB D+ läge an 3,3 V der Rückplatine, TXD0 an CC1). Deshalb die Lage beim Einbau gegen den Druck prüfen.

| Kabelpin | Netz | | Kabelpin | Netz |
|---|---|---|---|---|
| 1 | SYS | | 13 | BAT_MESS_EN |
| 2 | SYS | | 14 | EXT_SDA |
| 3 | CHIP_EN | | 15 | EXT_SCL |
| 4 | GND | | 16 | EXT_IO1 |
| 5 | USB_DP | | 17 | EXT_IO2 |
| 6 | USB_DN | | 18 | TXD0 |
| 7 | CC1_ADC | | 19 | RXD0 |
| 8 | CC2_ADC | | 20 | +3V3 |
| 9 | VBUS_DET | | 21 | GND |
| 10 | CHG_N | | 22 | GND |
| 11 | STDBY_N | | 23 | SYS |
| 12 | VBAT_ADC | | 24 | SYS |

**CHIP_EN auf Pin 3:** Die 24 Leiter sind voll, CHIP_EN nimmt einen der früher vier GND-Kontakte. Pin 3 liegt zwischen SYS (2) und GND (4), weit weg von USB_DP und USB_DN (5, 6); seine Nachbarn sind ruhige Gleichspannungen.

**Strom und Spannungsabfall:** SYS hat vier Leiter (1, 2, 23, 24), GND drei (4, 21, 22). Molex gibt 0,8 A je Leiter an (alle belastet, 40 K Erwärmung, Spezifikation PS-15167-001), der Stecker 0,5 A je Kontakt. Bei 1,2 A Spitzenstrom des Geräts ohne Lautsprecher trägt jeder GND-Kontakt 0,4 A, jeder SYS-Kontakt 0,3 A, beides unter 0,5 A. Die Grenze für die Masse liegt damit bei 1,5 A. Der Lautsprecher zieht bei Vollaussteuerung mit Rechteck bis 0,26 A dazu, zusammen 1,46 A und 0,49 A je GND-Kontakt; die Firmware hält Töne deshalb bei −3 dBFS (0,13 A, 0,44 A je Kontakt). Ein Leiter (0,7 x 0,035 mm Kupfer) hat 0,73 Ohm/m, auf 305 mm also 0,22 Ohm: vier parallel 0,056 Ohm (SYS), drei parallel 0,074 Ohm (GND). Mit 30 mOhm je Steckkontakt (Kinghelm) kommen an beiden Steckern 0,015 Ohm (SYS) und 0,020 Ohm (GND) dazu, hin und zurück 0,165 Ohm: 0,20 V bei 1,2 A Spitze, 0,10 V bei 0,6 A Dauerlast.

## Versorgung

- **Laden:** TP4056 (C16581) aus VBUS, 2,2 k an PROG. Das Datenblatt nennt dafür 425 bis 575 mA (S. 4). CHG und STDBY gehen als offene Kollektoren an GPIO46 und 49. Ladezeit für 2000 mAh etwa 4,5 bis 5,5 h (docs/anforderungen.md).
- **Lastteilung:** Power-Mux TPS2116 (C3235557) im Prioritätsbetrieb: VIN1 = VBUS hat Vorrang, VIN2 = Akku, Ausgang SYS. PR1 über 330 k / 100 k an VBUS: Umschalten bei VBUS = 4,3 V (3,96 bis 4,64 V mit VREF 0,92 bis 1,08 V, S. 6). Mit USB speist VBUS über 50 mOhm das Gerät, der Lader sieht nur den Akku.
- **Akkuschutz:** XB5353A (C80628) mit 100 Ohm und 100 nF an VDD, Tiefentladung ab 2,3 bis 2,5 V, Freigabe ab 3,0 V (Datenblatt S. 3), dazu Überladung, Überstrom und Kurzschluss, in der Minusleitung.
- **3,3 V:** TLV62569 (C141836), Abwärtswandler 2 A, mit 2,2 uH (C83423) und 22 uF. Teiler 100 k / 22 k gibt 3,327 V. Ein RT9080 reicht für Modul und Display nicht: Modul 375 mA beim Senden, Panel-Logik und Touch bis 240 mA, LED-Treiber-Logik 12 mA ergeben 627 mA Spitze gegen 610 mA Mindest-Strombegrenzung. Dazu kämen bei 230 K/W und 1,1 V Abfall mehr als 150 K Erwärmung. Der Wandler regelt bis etwa 3,42 V Eingang (3,3 V + 0,63 A x (0,1 Ohm FET + DCR)), darunter geht er in 100 % Tastgrad.
- **Wächter:** TLV803EA30 (C5218924), offener Drain auf CHIP_EN, 3,02 bis 3,14 V, 200 ms. Damit läuft das Modul nicht unter seiner Mindestversorgung von 3,0 V (Moduldatenblatt S. 44). Der Wandler liefert 3,24 V und mehr.
- **Analog:** eigener RT9080-33 (C841192) aus SYS über die Messbrücke R72, freigegeben von 3V3. Die Brücke wird über AO3401A (GPIO7) geschaltet. CS1237 misst ratiometrisch: REFIN an der Brückenspeisung, Eingänge über 100 Ohm mit 100 nF differentiell und 10 nF je Leitung gegen GNDA.
- **Einschalten:** Der Taster des Drehgebers zieht PWR_BTN nach GND. Damit schaltet Q2 (P-FET) EN des Abwärtswandlers ein. R7 1 M und C6 2,2 uF (0603, bei 3 V etwa 1,8 uF) halten EN nach dem Loslassen, bis es unter die Schwelle 0,4 bis 0,85 V fällt (TLV62569 S. 5): ab 3,0 bis 4,3 V sind das 2,3 bis 5,2 s. In dieser Zeit setzt die Firmware PWR_HOLD (GPIO5). Zum Ausschalten nimmt sie PWR_HOLD zurück. Der Taster ist über 1N4148 auch als ENC_SW (GPIO2) lesbar. C5 liegt zwischen Gate und Source von Q2: Springt SYS beim Einlegen des Akkus oder beim Anstecken von USB, springt das Gate mit, und Q2 bleibt aus.
- **USB schaltet ein:** D7 (1N4148WS) von VBUS_DET an EN. VBUS_DET liegt mit 100 k / 100 k bei 2,5 V; EN kommt damit auf (2,5 V − Vf) x 1 M / 1,05 M = 1,9 bis 2,1 V, über VIH 1,2 V. Im ungünstigsten Fall (VBUS 4,4 V, −20 °C, Vf 0,6 V) sind es 1,5 V. Mit USB ist 3,3 V immer an: Das Gerät lässt sich am Kabel flashen und zeigt den Ladezustand; ausschalten geht am Kabel nicht, nur schlafen. Ohne USB liegt VBUS_DET auf 0 V, D7 sperrt, und aus EN fließt nur der Sperrstrom der Diode (Nanoampere). VBUS_DET liest am Teiler etwa 5 % weniger.
- **Reset-Taster in der Rückwand:** SW1 der Rückplatine, siehe Abschnitt Reset-Taster. Er setzt das Modul zurück, auch wenn die Firmware hängt; der Drehknopf kann das nicht.
- **Panel-Logik:** Q5 (AO3401A) mit Gate-RC: R73 100 k und C38 10 nF. GPIO4 low entlädt das Gate mit 1,1 ms; der Ausgang steigt höchstens mit etwa 2,3 V/ms, das lädt die 11 uF an +3V3_LCD mit rund 25 mA. Ohne RC teilten sich 10 uF und die etwa 50 uF an 3V3 die Ladung, rechnerisch ein Einbruch von 0,5 V. Bei 25 mA aus dem Abwärtswandler bleibt 3V3 in Regelung. Hochohmiges GPIO4 (Reset) entlädt das Gate über R68 und R73 mit 11,7 ms; der Anstieg bleibt unter den 20 ms des Panels (S. 11).
- **Hintergrundlicht:** TPS61169 (C71045), Aufwärtswandler für 8 LEDs in Reihe, bis 27,2 V und 40 mA. RSET 5,1 Ohm gibt 40 mA (204 mV / 5,1 Ohm, Datenblatt S. 5). PWM von GPIO25 auf CTRL. 4,7 uH (Isat 2,5 A, 98 mOhm), SS210, drei 1 uF 50 V am Ausgang (bei 27 V je etwa 0,4 uF, zusammen 1,2 uF gegen 1 bis 10 uF im Datenblatt, S. 4). Bei offenem Ausgang schaltet der Baustein bei 36 bis 39 V ab (S. 6). Eingangsstrom bei 3,0 V Akku etwa 0,43 A, Spitze in der Spule etwa 0,67 A.

### Umschalten zwischen USB und Akku

Der TPS2116 schaltet break-before-make: Für die Umschaltzeit tSW, typisch 6,2 bis 8 us (S. 7, kein Höchstwert angegeben), ist SYS von beiden Quellen getrennt und hängt nur an seinen Kondensatoren. Der neue Kanal schaltet erst ein, wenn SYS auf seine Eingangsspannung gefallen ist (S. 12). Rechnung für den ungünstigsten Fall: 1,33 A Last (1,2 A Spitze und 0,13 A Lautsprecher bei −3 dBFS), tSW = 16 us (doppelte typische Zeit). An SYS hängen bei 4 V etwa 79 uF: auf der Rückplatine C2, C7 und C8 (je 22 uF 0805, bei 4 V je etwa 13 uF), auf der Hauptplatine C2 und C41 (22 uF, je etwa 13 uF) und C7 und C9 (10 uF 0805, je etwa 7 uF). SYS sinkt in tSW um I x tSW / C = 0,27 V.

- **USB abziehen:** VBUS fällt, bei VBUS = 3,96 bis 4,64 V schaltet der Mux um. SYS liegt dann noch bei mindestens 3,96 V und fällt in tSW höchstens auf 3,69 V. Ist der Akku tiefer, schaltet der Akkukanal ein, sobald SYS ihn erreicht. SYS bleibt also über min(VBAT; 3,69 V). Auf der Hauptplatine fehlen davon noch 0,22 V Kabelabfall bei 1,33 A: Der Wandler hat mindestens 3,47 V und bleibt über 3,42 V, der Grenze, bis zu der er regelt, solange der Akku über 3,69 V liegt. Darunter läuft er mit 100 % Tastgrad und folgt VBAT − 0,3 V; der Wächter löst erst unter VBAT = 3,3 bis 3,45 V aus. Das ist dieselbe Grenze wie ohne Umschalten, also bis zur Abschaltschwelle ohne Neustart.
- **USB anstecken:** Der Akkukanal öffnet, SYS fällt für höchstens 16 us um höchstens 0,27 V unter VBAT, dann übernimmt VBUS. Bei VBAT = 3,6 V sind das 3,33 V an SYS und 3,11 V am Wandler. Seine Ausgangskondensatoren (C8 22 uF, C12 22 uF und die Abblockung, etwa 50 uF) halten 3V3 in dieser Zeit bei 0,63 A Last auf 0,2 V genau; 3V3 bleibt über 3,1 V. Im ungünstigsten Fall (VBAT knapp über der Abschaltschwelle, 1,2 A, doppelte Umschaltzeit) liegt das an der oberen Toleranz des Wächters; typisch (8 us, 0,8 A) sinkt SYS nur um 0,08 V.

### Strom im ausgeschalteten Zustand

Akku steckt, kein USB, Gerät aus (Abwärtswandler, RT9080 und TPS61169 abgeschaltet). Werte aus den Datenblättern, typisch und höchstens.

| Teil | typisch | höchstens |
|---|---|---|
| XB5353A Akkuschutz | 2,8 uA | 6 uA |
| TP4056, Rückstrom aus dem Akku | 1 uA | 2 uA |
| TPS2116 Power-Mux, Akkukanal | 1,35 uA | 3,7 uA (bis 85 °C) |
| TLV62569 abgeschaltet | 0,1 uA | 2 uA |
| RT9080 abgeschaltet | 0,1 uA | 0,5 uA |
| TPS61169 abgeschaltet | 1 uA | 2 uA |
| AO3401A Q2, 2N7002, Leckstrom | | 1 uA |
| MAX98357A abgeschaltet (SD_MODE über die Pull-downs tief) | 0,6 uA | 2 uA (25 °C) |
| Akkuteiler: 1 M aus VBAT in die Schutzdiode des stromlosen Moduls | 3,2 uA | 3,7 uA |
| Summe | etwa 11 uA | 23 uA (Summe aller Höchstwerte, die meisten bis 85 °C) |

Typisch bleibt die Waage bei 11 uA, unter der Forderung von 20 uA. Die Summe aller Höchstwerte liegt mit 23 uA darüber; sie gilt nur, wenn jedes Teil am Rand seiner Angabe und warm ist. Gegenüber dem ersten Entwurf ist der Sperrstrom der SS210 weggefallen, der bei 75 °C bis 60 uA erreichte. Ein Akku mit eigener Schutzplatine zieht deren Strom zusätzlich (höchstens 8 uA, docs/zukaufteile.md).

### Strom im Tiefschlaf

Modul im Tiefschlaf, Panel-Logik versorgt im Standby (DISP low), Brücke aus. Die Panel-Logik bleibt versorgt, weil der 10-k-Pull-up an GPIO36 im Modul an VDD33 hängt (Moduldatenblatt S. 60): Bei abgeschaltetem Panel triebe er bis (3,3 − 0,6) V / 10 k = 0,27 mA über die Schutzdioden in die Panelversorgung.

| Teil | Strom |
|---|---|
| Modul | 12 uA |
| TLV62569 Ruhestrom | 35 uA |
| Teiler am Rückkopplungspin | 27 uA |
| TLV803EA30 | 0,25 uA |
| RT9080 Analog | 2 bis 4 uA |
| Pull-ups des Drehgebers (je 33 uA, wenn ein Kontakt in der Rastlage geschlossen ist) | 0 bis 66 uA |
| TPS2116, XB5353A, TP4056, TPS61169 | etwa 6 uA |
| MAX98357A abgeschaltet | 0,6 uA |
| Panel im Standby | nicht im Datenblatt, an R71 messen |
| Prüfmessung der Waage: (8,25 + 2,11) mA x 7 ms je Sekunde | 73 uA |

Ohne das Panel sind es etwa 160 bis 230 uA, unter der Forderung von 0,9 mA im Mittel. Was das Panel im Standby zieht, zeigt die Messbrücke R71; R70 und R72 zeigen Modul und Wandler einzeln.

### Schutz des Akkus

- **Zwei Stufen gegen Überladung, Tiefentladung, Überstrom und Kurzschluss:** Auf der Rückplatine sitzt der XB5353A in der Minusleitung (Überladung 4,25 bis 4,35 V, Tiefentladung 2,3 bis 2,5 V, Überstrom 2,1 bis 3,9 A, Kurzschluss; Datenblatt S. 3). Die gewählte Zelle PKNERGY LP103450 hat ihre eigene Schutzplatine (S-8261 mit 8205: 4,28 V, 3,0 V, 1 bis 3 A; docs/zukaufteile.md). Die Schutzplatine der Zelle schützt auch das Kabel zwischen Zelle und Buchse, das der XB5353A nicht sieht. Ein Akku mit Schutzplatine ist deshalb Pflicht (Stückliste unter Kaufteile).
- **Laden nur zwischen etwa 3 und 43 °C:** TEMP des TP4056 hängt an einem Teiler aus 6,2 k (R17 4,7 k und R18 1,5 k, beide Basic) von VBUS und dem NTC TH1 (Murata NCP15XH103F03RC, C77131, 10 k, B25/50 3380 K, 1 %) nach GND. Der TP4056 hält das Laden an, wenn TEMP unter 45 % oder über 80 % von VCC liegt (S. 5, S. 10 bis 11; Grenzen 43 bis 45 % und 80 bis 82 %). 45 % entsprechen R_NTC = 0,818 x 6,2 k = 5,07 k, also 42,7 °C; an der Grenze 43 % sind es 4,68 k und 45,2 °C. 80 % entsprechen 24,8 k, etwa +3 °C, an der Grenze 82 % etwa 0 °C. Der Teiler hängt an VBUS und zieht ohne USB nichts aus dem Akku. TH1 sitzt am linken Rand der Rückplatine neben dem Akku, 55 mm vom TP4056, und misst die Luft im Gehäuse neben der Zelle; ein NTC in der Zelle ginge nur mit einem dreiadrigen Akku.
- **Keine Sicherung im Akkupfad:** Überstrom und Kurzschluss schalten der XB5353A und die Schutzplatine der Zelle unabhängig voneinander ab. Eine Polyfuse in der Plusleitung brächte 50 bis 100 mOhm mehr und bei 1,2 A bis 0,12 V Abfall, genau dort, wo der Abwärtswandler bei leerem Akku seine Reserve braucht. Gegen einen Kurzschluss im Kabel der Zelle hilft eine Sicherung auf der Platine nicht.

### Akku verkehrt herum

Die Akkubuchse ist JST PH 2-polig, stehend, mit großem + und − im Druck neben den Pins. Käufliche Akkus mit JST-PH-Stecker haben keine einheitliche Polung. Steckt einer verkehrt:

- Der XB5353A liegt mit 100 Ohm in VDD. Die Diode von GND nach VDD in ihm leitet, der Strom bleibt bei etwa (3,7 V − 0,7 V) / 100 Ohm = 30 bis 35 mA. Laut Hersteller übersteht der Baustein das. Er öffnet seinen FET nicht, die Platinenmasse liegt dann über etwa 100 k an keinem festen Potenzial, und SYS bekommt keine negative Spannung.
- Vor dem ersten Einstecken die Polung des Akkus mit einem Messgerät gegen den Druck prüfen.

## Reset-Taster

Ein Hardware-Reset ohne Öffnen des Geräts: Hinter einem Nadelloch in der Rückwand sitzt SW1 der Rückplatine, ein seitlich betätigter Taster Alps SKRTLAE010 (C110293, Extended, Economic-Bestückung möglich; 47 427 Stück auf Lager, 0,143 $ einzeln, 0,116 $ ab 50, abgefragt 2026-12-18). Eine Büroklammer drückt ihn. Maße, Lötbild und Kennwerte aus dem Datenblatt von Alps (Produktseite SKRTLAE010 auf alps.com, bei LCSC unter C110293).

- **Lage:** Stößel nach hinten (−y), Achse parallel zur USB-C-Buchse, bei x = 46, 18 mm links der Buchsenachse (x = 64). Eine Büroklammer, die vom Loch abrutscht, erreicht die Buchse nicht. Achse 1,7 mm über der Platine, z = 15,3. Die Stößelspitze endet bei y = −126,6, 1,0 mm vor der Innenseite der Rückwand (−127,6) und 0,7 mm innerhalb der Platinenkante. Der Hub ist 0,2 mm, die Betätigungskraft 1,6 N. Die Werte stehen in masse.toml [rueckplatine] (reset_x, reset_z, reset_stoessel_d, reset_spitze_y, reset_hub); das Gehäuse bohrt danach das Loch, die Fertigungsprüfung vergleicht die Platine mit ihnen.
- **Schaltung:** Kontakt 1/3 und die Haltelaschen an GND, Kontakt 2 direkt an Kabelpin 3 (RST_KABEL). Auf der Hauptplatine sitzt R78 (470 Ohm) unmittelbar an J1 Pad 3 zwischen Kabel und CHIP_EN, das dort an 10 k nach 3V3 und 1 uF hängt. So liegt CHIP_EN nie ohne Widerstand am Kabel: Eine Lötbrücke zwischen Pad 3 und Pad 2 (SYS) brächte sonst bis 5,5 V an EN, mit R78 fließen höchstens (5,5 − 3,3) V / 470 Ohm = 4,7 mA in die Schutzdiode. CHIP_EN hat eine eigene Netzklasse mit 0,4 mm Abstand und läuft nicht dicht neben PCLK.
- **Pegel:** Gedrückt liegt CHIP_EN bei 3,33 V x 470 / 10 470 = 0,15 V; Kabelleiter (0,22 Ohm) und Kontakte liegen mit R78 in Reihe und ändern das nicht merklich. VIL von CHIP_PU ist 0,15 x VDD (Chipdatenblatt S. 90), bei 3,24 V also 0,49 V; 0,34 V Abstand. Der 1 uF entlädt sich mit höchstens 7 mA (Taster: 50 mA) und Zeitkonstante 0,45 ms; EN ist nach 1 ms unter VIL. Jeder Druck von Hand dauert länger als die verlangten 1 ms Reset.
- **ESD:** Keine eigene Schutzdiode. Die Büroklammer trifft den Kunststoffstößel; ein Funke springt auf das Blech des Tasters, das an GND liegt. Erreicht er doch Kontakt 2, liegen 470 Ohm vor dem 1 uF an EN: 8 kV aus 150 pF (1,2 uC) heben ihn um höchstens 1,2 V, was über 3,3 V geht, leitet die Schutzdiode des Pins in die Kondensatoren an 3V3. Eine TVS-Diode an EN brächte gegenüber den 1 uF wenig.
- **Lötbild:** KiCads Footprint (wie das Lötbild von Alps und JLCPCB) legt die Kontaktpads 0,08 mm und die Haltepads 0,15 mm neben die Löcher der Zapfen. Im Footprint in lib/StyrWaage.pretty sind die Kontaktpads um 0,5 mm gekürzt (0,32 mm zum Loch). Die Haltepads bleiben 0,9 mm lang wie bei KiCad und JLCPCB, weil sie die Kraft der Büroklammer aufnehmen; für sie gilt eine eigene DRC-Regel mit 0,15 mm zum Loch. Unter dem Stößel liegt kein Kupfer.

Neu flashen im geschlossenen Gerät geht damit noch nicht: Dazu müsste GPIO61 (BOOT) beim Loslassen von RESET auf GND liegen, und dafür gibt es im Kabel keinen Leiter. BOOT (SW2) und die UART sitzen auf der Hauptplatine.

## Lautsprecher

Für Timer und Töne hat die Hauptplatine einen I2S-Verstärker Klasse D, mono, mit eigener Buchse. Der Ausgang läuft nicht über das Flachkabel: Verstärker und Buchse sitzen auf der Hauptplatine, direkt am Modul.

- **Verstärker:** U10 MAX98357AETE+T (C910544, Extended; 19 928 Stück auf Lager, 1,24 $ einzeln, 0,81 $ ab 100, abgefragt 2026-12-18). Ausgewählt vor dem NS4168 (C910588, 7 878 Stück, 0,71 $): mehr Bestand, 2,5 statt 3,0 V Mindestversorgung, 2,4 statt 13 mA Ruhestrom und eine echte Abschaltung mit 0,6 uA. Datenblatt Maxim 19-6779 Rev 7.
- **Versorgung:** aus SYS vor dem 3,3-V-Regler (2,5 bis 5,5 V), über die Messbrücke R75 (0 Ohm 0805) als SYS_AMP, mit 22 uF und 100 nF direkt an VDD (Datenblatt S. 33: 10 uF und 0,1 uF, mehr bei langer Zuleitung). Das Exposed Pad hat vier feste Vias (0,3 mm, 2 x 2 mit 0,6 mm Teilung) zur Massefläche In1 (Datenblatt S. 15). Der Verstärker sitzt rechts neben der Wägezellenbuchse, außerhalb des Displays, 13 mm vom CS1237 und 5 mm außerhalb der GNDA-Fläche. Sein Rückstrom fließt über In1 nach rechts zum Kabelstecker, nicht unter dem Analogteil durch; GNDA hängt ohnehin nur über R60 an GND. Die Ausgänge haben die Netzklasse AUDIO und halten wie Display und Hintergrundlicht 1,5 mm Abstand zu den Analognetzen.
- **I2S:** BCLK GPIO56, LRCLK GPIO57, DIN GPIO38, die drei bisher freien GPIOs; keiner ist ein Strapping-Pin (Strapping: GPIO36, 37, 60, 61). Kein MCLK nötig.
- **Abschalten:** Ohne Takt geht der MAX98357A nur in Standby und zieht dann 340 uA (S. 4, S. 16). Stromlos (0,6 uA, höchstens 2 uA) ist er nur mit SD_MODE tief. Ein vierter GPIO ist nicht frei; SD_MODE hängt deshalb über R77 (10 k) und C43 (100 nF) an BAT_MESS_EN (GPIO42). Hoch heißt Verstärker an, linker Kanal (3,3 V x 100 k / 110 k = 3,0 V, über 1,4 V) und Akkuteiler an (etwa 2 uA, unerheblich). Tief, hochohmig, im Tiefschlaf und bei stromlosem Modul ziehen der interne 100-k-Pull-down und der 1 M auf der Rückplatine SD_MODE auf 0 V: abgeschaltet. Beim Messen des Akkus wacht der Verstärker für die Messdauer in Standby auf, ohne Takt bleibt er stumm. Knacken: Einschalten und Abschalten liegen bei −66 und −72 dBV (S. 4), die Rampe ist eingebaut; die Firmware lässt die Daten vor dem Abschalten auslaufen (Firmware-Hinweise oben).
- **Pegel:** GAIN_SLOT über R76 (100 k) an VDD: 3 dB (Tabelle 8, S. 28). 0 dBFS Sinus ergeben 5,1 dBV = 1,8 V eff, 0,40 W an 8 Ohm; das bleibt auch bei leerem Akku (3,3 V) ohne Begrenzung. Strom aus SYS bei 0 dBFS Sinus etwa 0,13 A, bei Vollaussteuerung mit Rechteck 0,8 W und 0,26 A. Mit −3 dBFS bleibt auch ein Rechteck bei 0,4 W und 0,13 A; damit bleibt das Flachkabel mit dem Rest des Geräts unter 0,5 A je Kontakt. Bei leerem Akku (3,0 V) braucht dieselbe Leistung 0,16 A, zusammen mit 1,2 A sind das 0,45 A je GND-Kontakt gegen 0,5 A.
- **Ohne Ausgangsfilter:** Das Datenblatt zeigt mit 30 cm Lautsprecherkabel ohne Filter die Abstrahlung unter EN55022B (Fig. 14, S. 28). Das Kabel hier ist 15 cm lang; Ferrite sind nicht nötig. Der Ausgang ist trotzdem ein ungefiltertes 330-kHz-Rechteck: Das Lautsprecherkabel läuft im Gehäuse nach rechts oder hinten, weg vom Kabel der Wägezelle.
- **Buchse:** J6, JST PH 2-polig liegend (XYECONN XY-S2B-PH-SM4-TB, C54582899, baugleich mit JST S2B-PH-SM4-TB; 3 298 Stück, 0,05 $), Öffnung nach unten wie die Wägezellenbuchse, Mitte bei u = 52 (masse.toml stecker_lautsprecher_u), 5,5 mm hoch. Der Stecker ist verpolsicher. Pad 1 OUTP, Pad 2 OUTN.
- **Lautsprecher:** FUET FS3020MS0820-H4.7-P2.0-L150 (LCSC C20613571): 8 Ohm, 2 W, 90 dB, rechteckig 30 x 20 x 4,7 mm, 150 mm Litze mit JST-PH-Stecker. 30 Stück auf Lager bei LCSC, 1,36 $; für 100 Geräte reicht das nicht. Die Ausführung ohne Litze (C782099, 96 Stück) mit einem eigenen Kabel ist der Ersatz. Maße und Kabellänge stehen in masse.toml [lautsprecher]. Schallöffnung nach unten oder hinten.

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

**Nutzen der Hauptplatine.** Standard-Bestückung verlangt Transportränder, Passmarken und mindestens 70 x 70 mm (jlcpcb.com/capabilities/pcb-assembly-capabilities, gelesen 2026-12-18). Die Hauptplatine ist 173 x 48 mm, und das Modul steht 5,95 mm über die Oberkante; Ränder, die JLCPCB an die langen Seiten setzt, lägen unter dem Modul. Deshalb kommt der Nutzen aus dem Fertigungsskript (fab/nutzen/styr-waage-nutzen.kicad_pcb, Gerber daraus):

- 173 x 72 mm: oben und unten je ein 7 mm breiter Rand, verbunden über 5 mm breite Stege mit Bohrungen zum Ausbrechen (0,5 mm, Teilung 0,8 mm, am Platinenrand).
- Oben ein 8 mm breiter Schlitz, in dem die Antenne frei liegt; unten 2 mm.
- Stege oben bei u = −75 bis −70, −2,5 bis 2,5 und 93 bis 98 (nicht neben dem Modul), unten bei −75 bis −70, −42,5 bis −37,5, −12,5 bis −7,5, 57,5 bis 62,5 und 95,5 bis 98, also nicht dort, wo Displaykabel, Wägezellenkabel, Lautsprecherkabel (u 47,9 bis 56,1) und Rückplatinenkabel (u 69,5 bis 94,5) über die Kante laufen. Nach dem Ausbrechen bleiben dort Reste von etwa 0,3 mm; die Kante an den Stegen glatt feilen.
- Drei Passmarken (1 mm Kupfer, 2 mm Maske, 3,85 mm vom Rand) und vier Fixierlöcher 2,0 mm auf den Rändern.

![Nutzen der Hauptplatine](bilder/haupt-nutzen.png)

Hauptplatine:

| Einstellung | Wert |
|---|---|
| Gerber-Datei | fab/jlcpcb-order/styr-waage-gerbers.zip |
| Material, Lagen | FR-4, 4 |
| Maße, Menge | 173 x 72 mm (Nutzen, aus dem Zip), 5 |
| Lagenaufbau | JLCPCBs Standard für 4 Lagen, 1,6 mm (In1 Masse, In2 3,3 V) |
| Produktart, Lieferform | Industrie-/Konsumelektronik, Nutzen vom Kunden ("Panel by Customer"), 1 Platine je Nutzen, keine weiteren Ränder |
| Dicke | 1,6 mm |
| Farbe, Druck | grün, weiß |
| Oberfläche | ENIG (0,5-mm-Stecker und Modul mit Pads unter dem Gehäuse brauchen ebene Pads) |
| Außenkupfer, Vias | 1 oz, abgedeckt |
| Kennzeichnung | keine. JLCPCB druckt seit Mai 2026 keine Bestellnummer mehr und setzt ohne Auftrag keine; die Platine hat keinen Platzhalter |
| Lötkanten, Kantenmetallisierung, Goldkontakte, Impedanz | nein |
| Bestückung | ja, **Standard** (das Modul gibt es nur dort), Oberseite, 5 Stück, Ränder und Passmarken: vom Kunden, Bestückung bestätigen: ja |
| BOM, CPL | styr-waage-bom.csv, styr-waage-cpl.csv (Koordinaten der Platine im Nutzen) |
| Nicht bestückt | SW3 (Drehgeber, selbst löten); Testpunkte und Löcher haben keine Teile |
| Bestellnotiz | "Panel by customer: edge rails top and bottom with mouse bites, 3 fiducials and 4 tooling holes on the rails. The ESP32 module overhangs the top board edge by 6 mm into the 8 mm routed slot, please do not add rails on the long sides. Do not depanel." |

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
| Bestückung | ja, Economic (keine Ränder nötig), Oberseite, 5 Stück, Bestückung bestätigen: ja |
| BOM, CPL | styr-waage-rueck-bom.csv, styr-waage-rueck-cpl.csv |
| Nicht bestückt | J4 (Qwiic), J5 (Stiftleiste), LR1 (Lochraster): nicht in BOM und CPL |
| Bestellnotiz | "The USB-C receptacle J1 overhangs the tab edge by 0.4 mm on purpose (flush with the enclosure wall). Please use the four 3.2 mm mounting holes as tooling holes and do not add rails or extra holes." |

Das Flachkabel (5 x Molex 0151670419) kommt von DigiKey, nicht von JLCPCB. In der Bestückungsvorschau Pin 1 und Polung gegen die Tabellen am Ende der Prüfdateien vergleichen, vor allem Modul, Spannungsregler, CS1237, Dioden, USB-Buchse und Akkubuchse.

## Kosten

Preise der JLCPCB-Teile-API vom 2026-12-18 in der Staffel für die Stückzahl, mit 10 % Zugabe. Gebühren nach jlcpcb.com/help/article/pcb-assembly-price (Stand der Seite 2026-10-22). Kabel zum DigiKey-Preis, Lautsprecher zum LCSC-Preis vom selben Tag. Ohne Versand, Zoll und Steuer, ohne Display und Akku. Alle Preise sind Listenpreise, kein Angebot.

| | 5 Geräte | je Gerät | 100 Geräte | je Gerät |
|---|---|---|---|---|
| Hauptplatine: Teile (davon Modul 54,73 $ bzw. 988,16 $) | 83,72 $ | | 1372,74 $ | |
| Hauptplatine: Drehgeber zum Selbstlöten | 5,22 $ | | 59,44 $ | |
| Hauptplatine: Standard-Bestückung | 97,98 $ | | 166,12 $ | |
| Hauptplatine: Leiterplatte 4 Lagen, Nutzen 173 x 72 mm, nur Flächenanteil (Untergrenze) | 4,40 $ | | 87,94 $ | |
| **Hauptplatine** | **191,32 $** | **38,26 $** | **1686,24 $** | **16,86 $** |
| Rückplatine: Teile | 10,28 $ | | 144,10 $ | |
| Rückplatine: Economic-Bestückung | 32,72 $ | | 53,09 $ | |
| Rückplatine: Leiterplatte 2 Lagen | 2,00 $ (Sonderpreis) | | 15,42 $ (Schätzung) | |
| **Rückplatine** | **45,01 $** | **9,00 $** | **212,61 $** | **2,13 $** |
| Kabel Molex 0151670419 (DigiKey, 3,25 $ einzeln, 2,35 $ ab 100) | 16,25 $ | | 234,58 $ | |
| Lautsprecher FUET FS3020MS0820-H4.7-P2.0-L150 (LCSC, 1,36 $ einzeln, 0,83 $ ab 100) | 6,80 $ | | 82,52 $ | |
| **Summe** | **259,38 $** | **51,88 $** | **2215,95 $** | **22,16 $** |

Für 100 Geräte reicht der heutige Bestand nicht beim Modul (12 Stück (abgefragt 2026-12-18)) und beim Lautsprecher (30 Stück); die Zeilen gelten, wenn nachbestellt oder das Modul beigestellt wird.

Der Lautsprecher kostet an Teilen auf der Hauptplatine 1,24 $ für den MAX98357A und 0,05 $ für die Buchse je Gerät, dazu zwei neue Teiletypen in der Standard-Bestückung (3,06 $ je Bestellung). Der Temperaturfühler am Lader kostet auf der Rückplatine 0,02 $ Teile und 3,07 $ Extended-Gebühr je Bestellung; die beiden Widerstände sind Basic. Der Reset-Taster kostet 0,14 $ und ebenfalls 3,07 $ Extended-Gebühr; sein Widerstand R78 auf der Hauptplatine ist ein schon vorhandener Typ. Der 1-nF-Kondensator an VBAT_ADC ist auf der Hauptplatine ein neuer Basic-Typ (1,53 $ je Bestellung).

**Standard statt Economic für die Hauptplatine:** Das Modul C55371223 bestückt JLCPCB nur in Standard. Economic ohne Modul kostet an Gebühren 52,85 $ statt 97,98 $ bei 5 Platinen. Standard kostet also 45,13 $ je Bestellung mehr (9,03 $ je Platine), bei 100 Platinen 60,53 $ (0,61 $ je Platine). Dafür lötet JLCPCB das Modul. Selbst einlöten ginge nur mit Heißluft oder Heizplatte: Alle 99 Pads liegen unter dem 22 x 24 mm großen Modul, ohne Lötkante.

**Getrennt bestellen statt im Nutzen:** Die Rückplatine im Nutzen der Hauptplatine würde mindestens kosten: 2,08 $ mehr Leiterplattenfläche (34 mm mehr Höhe zur Untergrenze der 4-Lagen-Rate), 19,89 $ für 13 zusätzliche Teiletypen in Standard und 1,07 $ für 134 Lötstellen je Platine, zusammen 23,04 $. Getrennt kostet die Rückplatine an Gebühren und Leiterplatte 34,72 $. Der Nutzen spart also höchstens 11,68 $. Dagegen stehen: JLCPCBs Preis für 4 Lagen liegt deutlich über der Untergrenze und wächst mit der Fläche, verschiedene Designs in einem Nutzen kosten Aufpreis, und Ausbrechstege ließen Reste an der Kante, an der die USB-Buchse bündig mit der Rückwand abschließt und der Reset-Taster hinter dem Nadelloch sitzt. Getrennt ist der sichere Weg.

**Warum die Hauptplatine teuer ist:** Gut die Hälfte sind Teile, davon 55 $ das Modul. Die Standard-Bestückung kostet je Bestellung fest 34 $ (Rüsten, Schablone) und 1,53 $ für jeden der 39 Teiletypen. Der Preis der 4-Lagen-Leiterplatte selbst steht erst im Angebot auf jlcpcb.com.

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
| [platine] kabel_rueck_u, kabel_rueck_laenge | | 82,0 und 305,0 | FFC-Stecker an der Unterkante, dort, wo das Gehäuse das Kabel rechts am Kabel der Wägezelle vorbeiführt. Bei u = 75 hätten sich die beiden Kabel im Gehäusemodell gekreuzt. |
| [platine] loecher, Loch rechts unten | 93,5 / 52 | 93,5 / 44,5 | Platz für den Kabelstecker: sein rechtes Haltepad reicht bis u = 96,8, um das Loch bleiben 3,5 mm frei. Das Gehäuse erzeugt den Dom aus diesem Wert. |
| [platine] stecker_hoehe, stecker_wiegezelle_u | | 5,5 und 37,0 | Die liegende JST-PH-Buchse der Wägezelle ist 5,5 mm hoch, mehr als hoehe_bauteile_max. |
| [rueckplatine] kabel_x | | 64,0 | Mitte von J3 an der Vorderkante, so weit rechts wie es geht: weniger seitlicher Versatz zu J1 (u = 82), kürzerer Weg. |
| [platine] stecker_lautsprecher_u | | 52,0 | Lautsprecherbuchse J6, JST PH 2-polig liegend wie J5, 5,5 mm hoch, Öffnung nach unten. |
| [lautsprecher] teil, laenge, breite, hoehe, kabel_laenge | | FUET FS3020MS0820-H4.7-P2.0-L150, 30, 20, 4,7, 150 | Neuer Abschnitt: Maße des Lautsprechers für das Gehäuse. |
| [rueckplatine] reset_x, reset_z, reset_stoessel_d, reset_spitze_y, reset_hub | | 46,0, 15,3, 2,0, −126,6, 0,2 | Reset-Taster hinter dem Nadelloch (Abschnitt Reset-Taster). |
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
| U7 | TLV803EA30 | C5218924 | Wächter auf EN, 3,02 bis 3,14 V, nicht unter der Mindestversorgung des Moduls. |
| D7 | 1N4148WS | C2128 | USB schaltet den Abwärtswandler ein. |
| R70 bis R72 | 0 Ohm 0805 | C17477 | Messbrücken für Modul, Panel-Logik und Wandler. |
| R74 | 0 Ohm 0402 | C17168 | SYS_S für Taster-Pull-up R6 und C5: Mikroampere, Bahnen mit 0,2 mm passen an deren kleine Pads. |
| U10 | MAX98357AETE+T | C910544 | Lautsprecher, I2S Klasse D, 0,6 uA abgeschaltet (siehe Lautsprecher). |
| R75 | 0 Ohm 0805 | C17477 | Messbrücke für den Verstärker (SYS_AMP). |
| R78 | 470 Ohm 0402 | C25117 | Direkt an J1 Pad 3 zwischen Kabel und CHIP_EN: begrenzt den Entladestrom des 1 uF, einen Funken über die Büroklammer und eine Lötbrücke zu SYS. |
| J6 | XYECONN XY-S2B-PH-SM4-TB | C54582899 | Lautsprecher, JST PH 2-polig liegend; das Original von JST (C295747) hat 2 Stück auf Lager. |
| R30 bis R49 | 22 Ohm 0402 | | Serienwiderstände der Displayleitungen. Basic hat keine Widerstandsnetzwerke unter 470 Ohm. |
| J3 | XUNPU FPC-05FB-40PH20 | C2856837 | Vorgabe, 0,5 mm, 40-polig. |
| J4 | Kinghelm KH-FPC1.0-H2.0SMT-6P | C5123095 | Vorgabe, Touch. |
| J1 | Kinghelm KH-FPC1.0-H2.0SMT-24P | C5123103 | Kabel zur Rückplatine, Kontakte oben und unten, 0,5 A je Kontakt. |
| J5 | JST S5B-PH-SM4-TB, liegend | C265104 | Wägezelle: 1 E+, 2 S−, 3 S+, 4 E−, 5 Schirm. Liegend, damit der Stecker in der Ebene der Platine steckt. |
| SW1, SW2 | Taster TS-1187A | C318884 | Reset und BOOT, nur bei offenem Gerät erreichbar. |
| SW3 | Alps EC12D1524403 | C112349 | Vorgabe, von Hand gelötet. |

Rückplatine:

| Teil | Bauteil | LCSC | Warum |
|---|---|---|---|
| J1 | HRO TYPE-C-31-M-12 | C165948 | 16-polige USB-C-Buchse mit Schirmlaschen durchgesteckt, hält die Steckkraft. |
| U1 | SRV05-4A | C20615829 | ESD für D+, D− und VBUS; preferred, ohne Ladegebühr. |
| U2 | TP4056 | C16581 | Vorgabe, 500 mA. |
| U3 | XB5353A | C80628 | Vorgabe. Akkuschutz mit eingebautem FET. |
| U4 | TPS2116 | C3235557 | Power-Mux: USB hat Vorrang, Umschalten in beiden Richtungen ohne Neustart (siehe Versorgung). |
| TH1 | Murata NCP15XH103F03RC | C77131 | NTC am TEMP des Laders, neben dem Akku: Laden nur zwischen etwa 3 und 43 °C. |
| R17, R18 | 4,7 k und 1,5 k 0402 | C25900, C25867 | Zusammen 6,2 k vom VBUS an TEMP, beide Basic statt eines Extended 6,2 k. |
| Q2 | 2N7002 | C8545 | Fußpunkt des Akkuteilers abschalten. |
| J2 | JST B2B-PH-SM4-TB, stehend | C160352 | Akku. Stehend, weil auf der Rückplatine 12 mm frei sind. |
| J3 | Kinghelm KH-FPC1.0-H2.0SMT-24P | C5123103 | Kabel zur Hauptplatine. |
| SW1 | Alps SKRTLAE010 | C110293 | Reset hinter dem Nadelloch in der Rückwand, seitlich betätigt. |
| J4 | JST SM04B-SRSS-TB | C160404 | Qwiic, unbestückt. |

## Von Hand löten und Kaufteile

| Teil | Was | Wie |
|---|---|---|
| SW3 | Drehgeber Alps EC12D1524403 (C112349) | nach der Lieferung von Hand, von der Rückseite: 5 Kontakte und 2 Haltelaschen. Er steht in fab/jlcpcb-order/styr-waage-tht.csv, die nicht hochgeladen wird. |
| Kabel | Molex 0151670419, FFC 1,0 mm, 24 Leiter, 305 mm, Typ A | Kaufteil, 1 je Gerät, DigiKey WM16432-ND; Lage siehe Kabel zur Rückplatine |
| Display | Newhaven NHD-4.3-800480CF-ASXP-CTP | Kaufteil |
| Akku | LiPo 103450, 2000 mAh, **mit Schutzplatine**, JST-PH-Stecker 2-polig | Kaufteil, Pflicht: eine Zelle ohne eigene Schutzplatine ist nicht zulässig (Schutz des Akkus). Gewählt PKNERGY LP103450 (docs/zukaufteile.md). Polung vor dem Einstecken gegen den Druck prüfen |
| Lautsprecher | FUET FS3020MS0820-H4.7-P2.0-L150, 8 Ohm, 2 W, 30 x 20 x 4,7 mm | Kaufteil bei LCSC (C20613571), an J6 der Hauptplatine. Nie den Akku an J6 stecken: beide haben JST PH 2-polig |
| J4, J5, LR1 | Erweiterung auf der Rückplatine | nicht bestückt |

## Nicht geprüft

Alles hier beruht auf Datenblättern, Rechnung oder Annahmen und ist erst an einer gebauten Platine sicher.

- **Preis der Hauptplatine:** JLCPCBs Preis für 4 Lagen ist über die API nicht abzufragen. Die Kosten rechnen mit 70,60 $/m² als untere Grenze; das Angebot auf jlcpcb.com wird höher liegen. Alle Preise sind Listenpreise, kein Angebot.
- **Bestand des Moduls:** C55371223 gibt es nur mit Standard-Bestückung. Bestand: 12 Stück (abgefragt 2026-12-18), am Morgen desselben Tages noch 87. Für 5 Platinen (6 Teile) reicht er; vor der Bestellung neu abfragen. Für 100 Platinen (110 Teile) reicht er nicht; dann bei JLCPCB vorbestellen oder das Modul beistellen.
- **CS1237 C7464028:** Die bisherige Nummer C77801 wird nicht mehr gefertigt. C7464028 ist derselbe CHIPSEA CS1237 im SOP-8, aber JLCPCB hat kein Datenblatt dazu hinterlegt. Pinbelegung aus dem Datenblatt von C77801; JLCPCBs Footprint passt Pad für Pad.
- **Displaystecker C2856837:** Das Datenblatt bei LCSC ist beschädigt. Lage von Kontakten und Öffnung aus JLCPCBs Footprint und der Kinghelm-Zeichnung gleicher Bauart. Am Muster prüfen, bevor das Kabel gesteckt wird.
- **Kabelrichtung:** Pin 1 der Displaykabel nach der Faltung ist hergeleitet, nicht am Muster gesehen. Ebenso die Lage des Flachkabels zur Rückplatine mit den beiden Falten.
- **Kabelweg im Gehäuse:** 276,5 mm ohne Schlaufe und 21,3 mm Reserve im Gehäusemodell, das das Kabel als 25 mm breites Band mit zwei Falten führt. Ob das echte Kabel so liegt und die Falten hält, am Muster prüfen.
- **USB über das Flachkabel:** D+ und D− laufen 30 cm über ein ungeschirmtes FFC ohne definierte Impedanz. Full Speed (12 Mbit/s) sollte gehen, High Speed nicht sicher. In der Firmware auf Full Speed begrenzen; die erste Firmware über UART flashen.
- **Umschalten des Power-Mux:** Die Rechnung nutzt die typische Umschaltzeit des TPS2116 mal zwei, einen Höchstwert nennt das Datenblatt nicht. Am Muster mit 1,2 A Last und niedrigem Akku das Anstecken und Abziehen messen.
- **Strom im Tiefschlaf:** Standby-Strom des Panels steht nicht im Datenblatt. An R71 messen; Modul an R70, Wandler an R72.
- **Abwärtswandler unter Last:** Die Rechnung mit 627 mA Spitze und 3,42 V Mindesteingang ist nicht gemessen; ebenso die Erwärmung von TLV62569 und TPS61169.
- **Hintergrundlicht:** 40 mA bei 8 LEDs, Helligkeit und Spulenstrom bei leerem Akku nicht gemessen.
- **Akku verkehrt herum:** Verhalten des XB5353A beruht auf der Herstellerangabe.
- **Erstes Einstecken des Akkus:** Der XB5353A schaltet nach dem Anschließen einer Zelle eventuell erst ein, wenn einmal USB (Ladespannung) anliegt. Am Muster prüfen, ob das Gerät mit frisch eingestecktem Akku ohne USB startet; sonst gehört das in die Bauanleitung.
- **Akkumessung:** VBAT_ADC hat 2 x 1 nF bei 500 k Quelle (tau 1 ms); die Firmware wartet nach BAT_MESS_EN 10 ms. Ob der Abtastkondensator des ADC bei schnell aufeinander folgenden Messungen den Wert merklich drückt, am Muster gegen ein Messgerät prüfen.
- **Wägezelle:** Rauschen, Drift und Abstand des Analogteils zu den schnellen Leitungen sind nicht gemessen. Farben der Adern (rot E+, weiß S−, grün S+, schwarz E−) nach der üblichen Belegung; an der gelieferten Zelle prüfen.
- **Funk:** Antenne über der Kante, Reichweite im Gehäuse nicht gemessen.
- **Bestückungsvorschau:** Lage und Drehung der Teile wurden gegen JLCPCBs Footprints gerechnet, nicht in JLCPCBs Vorschau angesehen. "Confirm parts placement" bei der Bestellung einschalten.
- **Reset-Taster:** Ob die Büroklammer durch das Loch den Stößel trifft und 0,2 mm Hub bekommt, hängt an den Toleranzen von Gehäuse, Domen und Lötlage. Am Muster mit einer Büroklammer und einer SIM-Nadel prüfen, ebenso, dass CHIP_EN gedrückt unter 0,49 V fällt.
- **Lautsprecher:** Lautstärke im Gehäuse, Knacken beim Ein- und Ausschalten und ob das Lautsprecherkabel in die Wägezelle einstreut (Nullpunkt und Rauschen mit und ohne Ton vergleichen), am Muster prüfen. Ebenso die Wärme des Verstärkers bei langen Tönen.
- **NTC am Lader:** TH1 misst die Luft neben der Zelle, nicht die Zelle. Ob die Wärme des TP4056 (bis 1 W bei leerem Akku) den Fühler 55 mm daneben merklich anhebt und das Laden zu früh anhält, am Muster mit warmem Gehäuse messen.
- **Nutzen:** Ränder, Stege und Passmarken sind selbst gezeichnet (Abschnitt Bestelldateien). JLCPCBs DFM-Rückmeldung abwarten, bevor die Bestellung bestätigt wird.
- **Firmware:** Keine Firmware auf der Platine gelaufen.
