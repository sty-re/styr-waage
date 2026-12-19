# Prüfung der Platinen rev A vor der Bestellung

Stand 2026-12-18. Unabhängige Prüfung von Hauptplatine und Rückplatine gegen die Datenblätter, nicht gegen die Skripte. Am Entwurf, an den Skripten und an den Bestelldateien wurde nichts geändert.

**Ergebnis:** Auf den Platinen selbst habe ich keinen Fehler gefunden, der sie unbrauchbar macht. Modulpads, beide Displaystecker, CS1237, Regler, Lader, Akkuschutz, USB-C und die Steckerbelegung des Flachkabels stimmen mit den Datenblättern. Unbrauchbar ist das bestellte **Flachkabel**: 200 mm reichen nicht von Stecker zu Stecker. Dazu kommen neun Befunde, die die Funktion einschränken. Drei davon würde ich vor der Bestellung an der Platine ändern: Reset beim Abziehen von USB (2.1), ungewolltes Einschalten über C5 (2.2) und die Schaltknoten auf In2 (2.6).

Prüfläufe an diesem Stand (Commit 8d62fea, Arbeitskopie ohne Änderungen in platine/):

| | Hauptplatine | Rückplatine |
|---|---|---|
| ERC, alle Stufen | 0 Verstöße | 0 Verstöße |
| DRC, alle Stufen, Schaltplan-Parität | 0 Verstöße, 0 offen, 0 Parität | 0 Verstöße, 0 offen, 0 Parität |
| Bestand für 5 Geräte (jlc_parts, 2026-12-18) | alles lieferbar, Modul C55371223: 12 Stück | alles lieferbar |
| Gerberlagen gerastert und angesehen | alle 13 Lagen | alle 11 Lagen |

## 1. Macht das Gerät unbrauchbar

### 1.1 Flachkabel C6936425 (200 mm) ist zu kurz

- **Stelle:** Kaufteil FFC 24P 1,0 mm, J1 Hauptplatine zu J3 Rückplatine.
- **Beleg:** J1 sitzt bei u = 82, v = 52, n ≈ 10, im Gerät bei (82; 98,0; 17,3) mm (Umrechnung `punkt()` aus gehaeuse/masse.py). J3 der Rückplatine sitzt bei x = 44, y = −101,4, z ≈ 14,6. Die Luftlinie ist 203 mm. Der Weg, den das Gehäusemodell für das Kabel vorsieht (zusammenbau.py, `kabel_rueck`, rechts an Zelle und Spinne vorbei), ist mit dem Stück von x = 44 nach x = 76 an der Rückplatine und dem Stück bis in J1 etwa 267 mm lang. Das Gehäusemodell beginnt das Kabel bei x = 76, nicht an J3 bei x = 44.
- **Vorschlag:** Kabel mit 300 mm, Kontakte gleiche Seite (Typ A), 1,0 mm, 24 Kontakte, 0,3 mm dick. JLCPCB und LCSC führen diese Reihe nur bis 200 mm (Suche heute: C6936380 bis C6936425, dazu die "-B"-Varianten mit Kontakten gegenüber). Also anderswo kaufen, zum Beispiel ein Molex Premo-Flex 1,0 mm Typ A in 305 mm (Lieferbarkeit nicht geprüft). Danach den Kabelweg im Gehäusemodell mit dem echten Startpunkt x = 44 nachrechnen. An den Platinen ändert sich nichts.

**Erledigt in b47ba99 und a026c4d:** Kaufteil jetzt Molex 0151670419 (Premo-Flex 15167, 24 Leiter, 1,0 mm, 305 mm, Typ A, DigiKey WM16432-ND). J3 der Rückplatine sitzt bei x = 64 statt 44 (masse.toml [rueckplatine] kabel_x); der Weg im Gehäusemodell ab J3 ist damit 276,5 mm ohne Schlaufe, die Reserve 21,3 mm. Strom je Leiter und Spannungsabfall neu gerechnet (0,20 V bei 1,2 A, mit den Steckkontakten). Für das Gehäusemodell: Kabelweg an J3 (x = 64, Vorderkante der Rückplatine) beginnen statt bei x_max − 4 und das Kabel als 25 mm breites Band führen.

## 2. Funktion eingeschränkt

### 2.1 Abziehen von USB im Betrieb setzt das Modul zurück

- **Stelle:** Rückplatine Q1 (AO3401A, G = VBUS, S = SYS, D = VBAT), R5 100 k, C1 10 µF an VBUS; Hauptplatine U7 TLV803S an CHIP_EN.
- **Beleg:** Nach dem Abziehen trägt zuerst nur die Body-Diode von Q1 den Laststrom. VSD des AO3401A 0,7 V typisch, 1,0 V höchstens bei 1 A (Datenblatt S. 2). Der Kanal schaltet erst, wenn VBUS um mehr als |VGS(th)| = 0,5 bis 1,3 V unter SYS gefallen ist. VBUS entlädt sich dann nur noch über R5, R8 + R9 und den schlafenden TP4056 aus C1: etwa 10 µF × 50 kΩ = 0,5 s Zeitkonstante, also 0,15 bis 0,35 s mit 0,7 V Verlust. Bei 0,8 A Last (Display an) liegt SYS an der Hauptplatine bei VBAT − 0,7 V − 0,1 V (Kabel). Unter etwa 4,0 V Akku fällt 3V3 damit unter die 2,93 V des TLV803S (Datenblatt S. 5, Tabelle 1): Reset, Selbsthaltung fällt, das Gerät startet neu oder geht aus.
- **Vorschlag:** Q1 durch einen Ideal-Diode-Schalter ersetzen, der auf VBAT > SYS selbst reagiert, etwa TI LM66100 (CE an VBUS), Bestand bei JLCPCB nicht geprüft. Billiger, aber schwächer: R5 auf 10 k und C1 auf 1 µF senken (VBUS fällt dann in etwa 10 ms) und eine Schottkydiode mit kleinem Vf parallel zu Q1. Ohne Änderung: in der Firmware das Abziehen als Neustart hinnehmen.

**Erledigt in b47ba99 und a026c4d:** Power-Mux TPS2116 (C3235557) statt SS210 und AO3401A, VBUS mit Vorrang, Umschaltpunkt 4,3 V, drei 22 µF auf der Rückplatine und 64 µF Nennwert an SYS der Hauptplatine (etwa 79 µF bei 4 V). Ungünstigster Fall (1,33 A mit Lautsprecher, doppelte typische Umschaltzeit): SYS bleibt beim Abziehen über min(VBAT; 3,69 V) und fällt beim Anstecken höchstens 0,27 V unter VBAT; Rechnung in platine/README.md, Abschnitt Umschalten zwischen USB und Akku.

### 2.2 Anstecken von USB oder Einlegen des Akkus kann das Gerät einschalten

- **Stelle:** Hauptplatine C5 100 nF von PWR_BTN nach GND, R6 4,7 k nach SYS, Q2 (G = PWR_BTN, S = SYS).
- **Beleg:** C5 hält das Gate fest, während SYS springt. Akku einlegen: SYS springt von 0 auf VBAT, VGS = −VBAT für etwa 0,5 ms, Q2 leitet und lädt C6 über D2 auf. EN_3V3 kommt über VIH (1,2 V höchstens, TLV62569 S. 5), der Wandler startet. USB anstecken (Kabel am laufenden Netzteil): SYS springt von VBAT auf etwa 4,65 V. Bei 3,4 V Akku sind das VGS = −1,25 V, Q2 schaltet (VGS(th) −0,5 bis −1,3 V, AO3401A S. 2). Bei vollem Akku meist nicht. Das Verhalten hängt also vom Akkustand ab.
- **Vorschlag:** C5 zwischen Gate und Source von Q2 legen (PWR_BTN nach SYS statt nach GND). Die Entprellung bleibt, ein Sprung von SYS ändert VGS nicht mehr. Ohne Änderung muss die Firmware jeden Start ohne gedrückten Knopf als "nicht gewollt" erkennen; das geht nicht sicher, weil ein kurzer Druck beim Start der Firmware schon vorbei ist.

**Erledigt in b47ba99 und a026c4d:** C5 liegt zwischen PWR_BTN und SYS, also zwischen Gate und Source von Q2. Dazu schaltet USB das Gerät jetzt gewollt ein (Diode D7 von VBUS_DET an EN_3V3, Entscheidung zu 3. unten).

### 2.3 Kein Ausweg bei hängender Firmware, BOOT und EN im Gehäuse nicht erreichbar

- **Stelle:** PWR_HOLD (GPIO5), SW1 RESET, SW2 BOOT, TP9, TP10.
- **Beleg:** Hängt der Chip mit PWR_HOLD high und ohne Watchdog-Reset (ESP-IDF #19508, docs/modul.md), bleibt das Gerät an. Der Knopf kann nur einschalten. SW1 und SW2 sitzen auf der Bestückungsseite, die zum Display zeigt. Die Stiftleiste der Rückplatine führt TX und RX, aber weder EN noch GPIO61. Eine Firmware, die nicht mehr startet, lässt sich im geschlossenen Gerät nicht neu flashen.
- **Vorschlag:** Langer Druck als Hardware-Reset: zweites RC-Glied von PWR_ON_D (bei Druck auf SYS) über 1 MΩ / 4,7 µF auf das Gate eines 2N7002, der CHIP_EN nach GND zieht (etwa 4 bis 8 s, je nach VGS(th)), oder ein fertiger Taster-Wächter. Für den Wartungsweg EN und GPIO61 auf die Rückplatine führen; dafür müsste eines der vier GND-Paare im FFC weichen. Beides ist eine Produktentscheidung.

**Erledigt in 845a489:** Reset über einen eigenen Taster in der Rückwand statt über einen langen Druck auf den Drehknopf, der versehentlich auslösen könnte. SW1 der Rückplatine (Alps SKRTLAE010, C110293, seitlich betätigt) sitzt hinter einem Nadelloch, 18 mm neben der USB-C-Buchse, und zieht CHIP_EN über Kabelpin 3 und R78 (470 Ω, auf der Hauptplatine direkt an J1) auf GND (0,15 V, VIL 0,49 V). Kabelpin 3 der dafür einen der vier GND-Kontakte abgibt; drei GND-Kontakte tragen 0,4 A je Kontakt bei 1,2 A. Lage des Stößels für das Gehäuse in masse.toml [rueckplatine] (reset_x, reset_z, reset_spitze_y, reset_stoessel_d, reset_hub). GPIO61 bleibt auf der Hauptplatine: Zum Neu-Flashen einer Firmware, die nicht mehr startet, muss das Gerät geöffnet werden (SW2, TX und RX auf der Hauptplatine).

### 2.4 GPIO36 (LCD R7): 0,27 mA ins abgeschaltete Panel

- **Stelle:** U1 Pad 45 (GPIO36), R49, J3 Pads 29 und 34 (Kabelpins 12 R7 und 7 R2), Q5.
- **Beleg:** Der 10-k-Pull-up R10 im Modul liegt an VDD33, nicht an VDD_SPI (Modulschaltplan, Datenblatt S. 60, Notiz "1: 3.3V flash; 0: 1.8V flash"). Er führt also auch im Tiefschlaf Strom, sobald Q5 das Panel abgeschaltet hat: bis (3,3 − 0,6) V / 10 k = 0,27 mA über die Schutzdioden in die Panelversorgung. Das Panel-Datenblatt erlaubt am Eingang höchstens VDD (S. 6, VIH max = VDD); bei VDD = 0 ist jeder High-Pegel außerhalb der Angabe. Für den Schlafstrom (Forderung unter 0,9 mA im Mittel, docs/anforderungen.md) kommen zu den 90 bis 160 µA aus dem README 270 µA dazu, zusammen 360 bis 430 µA vor den Messungen im Sekundentakt.
- **Strap beim Reset:** sicher. Strapping-Pins werden nur beim Chip-Reset gelesen (Moduldatenblatt S. 18; Chipdatenblatt S. 49: Tiefschlaf und Watchdog sind System- oder Core-Reset). Bei jedem Chip-Reset (Einschalten, TLV803, RESET-Taste) ist GPIO4 hochohmig, R68 zieht das Gate von Q5 auf GND, das Panel ist versorgt (Gate-Zeitkonstante 1 MΩ × 645 pF, AO3401A S. 2, unter 1 ms), und der TLV803 hält EN 200 ms. Ein versorgtes Panel belastet den Pin nur mit Leckstrom, der Pegel ist 1. Offen bleibt nur, ob das Panel an R2 oder R7 einen Pull-down hat; das Datenblatt sagt nichts.
- **Vorschlag, sauberster zuerst:** (a) ohne Platinenänderung: Im Tiefschlaf Q5 eingeschaltet lassen und das Panel nur mit DISP = low in Standby schicken; den Standby-Strom am Muster messen. (b) Ein Puffer mit Ioff (z. B. 74LVC1G34, versorgt aus +3V3_LCD) zwischen R49 und dem Stecker; etwa 3 ns Laufzeit gegen 8 ns Setup und Hold (Panel S. 11) sind unkritisch. (c) R7 auf einen anderen Pin legen kostet den IO-MUX-Weg für den ganzen Bus; nicht ohne Messung des Pixeltakts.

**Nicht geändert, weil** die Hardware nach Entscheidung bleibt: Die Firmware lässt das Panel im Tiefschlaf versorgt und schickt es über DISP in Standby. In b47ba99 und a026c4d kamen Messbrücken (0 Ω, 0805) dazu: R71 in der Zuleitung der Panel-Logik, R70 vor dem Modul, R72 vor dem RT9080 des Wandlers, damit die Ruheströme am Muster einzeln messbar sind.

### 2.5 Flachkabel: Richtung nicht beliebig, 38 mm Versatz

- **Stelle:** J1 Hauptplatine (Pads bei u = 70,5 bis 93,5), J3 Rückplatine (x = 32,5 bis 55,5), beide KH-FPC1.0-24P, Kontakte oben und unten.
- **Beleg:** Das README sagt, es sei gleich, welche Seite des Kabels oben liegt. Das stimmt nicht. Mit einem Kabel "Kontakte gleiche Seite" ergibt eine Lage Pad k an Pad k, die um 180° gedrehte Lage Pad k an Pad 25 − k. Die Versorgung ist spiegelbildlich und überlebt das; die Signale nicht (USB D+ an 3,3 V der Rückplatine, TXD0 auf CC1, VBAT_ADC und BAT_MESS_EN vertauscht). Herleitung für die richtige Lage: Das Kabel verlässt J1 nach +v, also nach vorn unten, und biegt um die Unterkante der Hauptplatine nach hinten. Drehung um die x-Achse um 150° (vom Gefälle der Front bis waagrecht nach hinten). Liegen die Kontakte an J1 zur Platine (unten), zeigen sie danach nach oben. An J3 der Rückplatine also Kontakte nach oben, Kabelader 1 bleibt bei kleinem x, Pad 1 an Pad 1. Zusätzlich müssen die 38 mm Versatz in x ohne Netto-Verdrehung überbrückt werden, etwa mit zwei 45°-Falten in derselben Richtung; die Aussage "nur um Achsen quer zur Länge gebogen" geht mit dem Versatz nicht.
- **Vorschlag:** In der Montageanleitung und im Druck festlegen: "Hauptplatine: Goldkontakte zur Platine. Rückplatine: Goldkontakte nach oben." Pfeil oder Strich an beide Stecker in den Bestückungsdruck. Wer das erzwingen will: unten kontaktierender Stecker an der Hauptplatine, oben kontaktierender an der Rückplatine.

**Erledigt in b47ba99 und a026c4d:** Lage festgelegt: an J1 Kontakte zur Platine, an J3 Kontakte oben, Ader 1 an beiden Enden links, den Versatz nehmen zwei gegensinnige 45-Grad-Falten auf, keine Verdrehung. Druck an beiden Steckern ("1 KONTAKTE ZUR PLATINE 24", "1 KONTAKTE OBEN 24"), README mit Skizze bilder/kabel-lage.png. Der Versatz ist durch J3 bei x = 64 von 38 auf 18 mm gesunken.

### 2.6 Schaltknoten beider Wandler laufen über In2

- **Stelle:** Netz /versorgung/SW_3V3 (U5 Pin 3 zu L1): 8,4 mm, davon 6,3 mm auf In2. Netz /versorgung/SW_BL (U6 Pin 1 zu L2 und D5): 13,9 mm, davon 6,0 mm auf In2, mit bis 28 V Hub bei 1,2 MHz (TPS61169 S. 5).
- **Beleg:** board_report. Bei JLCPCBs Standardaufbau für 4 Lagen 1,6 mm liegt In2 0,21 mm über B.Cu (Masse) und 1,07 mm unter In1. Die Knoten koppeln so kapazitiv in die 3,3-V-Fläche und in B.Cu, und beim Hochsetzsteller liegt die Via-Induktivität im schnellen Stromkreis aus SW, D5 und C10/C11.
- **Vorschlag:** Beide Knoten kurz auf F.Cu führen. U5 Pin 3 und L1 liegen 5 mm auseinander, U6 Pin 1 und D5 Anode etwa 6 mm. Sperrfläche auf In2 unter beiden Spulen.

**Erledigt in b47ba99 und a026c4d:** SW_3V3 (2 mm) und SW_BL (3 mm zur Spule, 4,4 mm zur Diode) sind feste Bahnen auf F.Cu; U5 dafür um 180 Grad gedreht, L2 und D5 umgesetzt. In2 ist eine reine 3,3-V-Lage ohne Bahnen und unter L1 und L2 ausgespart.

### 2.7 Displaybus: Bezugsfläche ist B.Cu, nicht In1

- **Stelle:** README, Abschnitt "Aufbau der Hauptplatine"; Bus auf In2 (LCD-Klasse 2513 mm auf In2, 420 mm auf B.Cu).
- **Beleg:** Die Platinendatei hat keinen eigenen Lagenaufbau, es gilt JLCPCBs Standard (Prepreg 0,21 mm, Kern 1,07 mm). Der Bus auf In2 bezieht sich damit auf die Massefläche B.Cu, nicht auf In1. B.Cu wird unter dem Bus von LCD-, SYS- und 3V3-Bahnen durchschnitten; PCLK läuft 30 mm auf B.Cu über der 3,3-V-Fläche. Die Datenleitungen liegen mit 0,15 / 0,15 mm dicht, Übersprechen klingt aber innerhalb der 17 ns zwischen Datenwechsel und Übernahme ab. PCLK liegt auf In2 abseits mit 1,8 mm Abstand; das ist gut.
- **Vorschlag:** README korrigieren. Wenn ohnehin neu geroutet wird: PCLK ganz auf In2 und B.Cu unter dem Bus frei von Bahnen halten, oder den Bus auf In1/In2 tauschen (Masse auf In2). Kein Grund, die Bestellung aufzuhalten.

**Erledigt in b47ba99 und a026c4d:** In2 ist jetzt Versorgungslage, Freerouting legt dort keine Bahnen. Der Displaybus läuft auf F.Cu über der Masse In1 oder auf B.Cu über der 3,3-V-Fläche In2. README (6f1552b) beschreibt den Lagenaufbau nach JLCPCBs Standard.

### 2.8 Einschalten des Panels über Q5 zieht 3V3 kurz ein

- **Stelle:** Q5, C19 10 µF + C20 an +3V3_LCD.
- **Beleg:** Schaltet GPIO4 das Gate hart nach low, teilen sich 10 µF mit den etwa 50 µF an 3V3 die Ladung: rechnerisch 0,5 V Einbruch für einige µs, nahe an der Schwelle des TLV803S. Beim Einschalten des Geräts entsteht der Einbruch nicht, weil Q5 dann schon leitet.
- **Vorschlag:** In der Firmware das Panel nicht durch Ausgang low einschalten, sondern GPIO4 als Eingang freigeben: R68 entlädt das Gate dann über etwa 1 ms, ein sanfter Anlauf. Das Panel verlangt höchstens 20 ms Anstieg (S. 11).

**Erledigt in b47ba99 und a026c4d:** Gate-RC R73 100 kΩ und C38 10 nF an Q5. GPIO4 low lädt +3V3_LCD mit etwa 25 mA statt eines Ladungsausgleichs mit den 3V3-Kondensatoren; die Firmware muss nichts Besonderes tun. Bei hochohmigem GPIO4 (Reset) steigt die Panelversorgung in 11,7 ms, unter den 20 ms des Panels.

### 2.9 Überstand an den Kanten und Fräsränder von JLCPCB

- **Stelle:** U1 steht 5,95 mm über die Oberkante der Hauptplatine (Modul bis +18 mm, Kante bei +12,05 mm ab Padfeldmitte). J1 der Rückplatine steht 0,4 mm über die Laschenkante.
- **Beleg:** Die Bestellung sieht "Fräsränder von JLCPCB" vor. Setzt JLCPCB die Ränder an die langen Seiten, liegt das Modul über dem Rand und die USB-Buchse über der Trennlinie.
- **Vorschlag:** In die Bestellnotiz: Ränder nur an den kurzen Seiten, oder mit Frässpalt an der Ober- bzw. Laschenkante. In der DFM-Rückmeldung darauf achten.

**Erledigt in b47ba99 und a026c4d:** Die Hauptplatine kommt als eigener Nutzen aus waage_fab.py: 173 x 72 mm, Ränder oben und unten mit Stegen zum Ausbrechen, 8-mm-Schlitz unter der Antenne, keine Stege neben dem Modul oder an den Kabelaustritten, drei Passmarken und vier Fixierlöcher auf den Rändern (JLCPCB verlangt für Standard Ränder, Passmarken und 70 x 70 mm). Die Rückplatine geht in Economic ohne Ränder; an der USB-Kante bleibt kein Steg. Bestellnotizen für beide im README.

### 2.10 Ladezeit verfehlt die Anforderung

- **Stelle:** R6 2,2 k an PROG (Rückplatine).
- **Beleg:** 425 bis 575 mA (TP4056 S. 4). 2000 mAh brauchen damit 4 h in der Konstantstromphase plus die Spannungsphase; die Forderung "voll in höchstens 4 h" ist nicht zu halten.
- **Vorschlag:** Forderung anpassen oder 1,1 k (850 bis 1150 mA, S. 4). Dann 1,3 W im TP4056 bei 3 V Akku und Thermoregelung; nur mit mehr Kupfer am EP. Produktentscheidung.

**Nicht geändert, weil** es nach Entscheidung bei 500 mA bleibt. In 6f1552b steht in docs/anforderungen.md unter Strom die Zahl: voll in etwa 4,5 bis 5,5 h, mit Begründung (USB-2-Anschluss, Wärme des Linearladers).

### 2.11 Weitere Punkte zur Funktion

- **Selbsthaltezeit:** EN fällt ab etwa 3,0 V (SYS − Diode) über R7 1 M / C6 1 µF bis zur Schwelle 0,4 bis 0,85 V (TLV62569 S. 5): 1,3 bis 2,0 s, mit Kapazitätsverlust des 0402 bei 3 V etwa 0,9 s im ungünstigsten Fall. Das README nennt 1,4 s. Die Firmware muss PWR_HOLD früh setzen, nach 200 ms Wächterverzögerung; einen PSRAM-Speichertest beim Start abschalten.
  **Erledigt in b47ba99 und a026c4d:** C6 jetzt 2,2 µF 0603, Haltezeit 2,3 bis 5,2 s; Hinweis "PWR_HOLD früh setzen" im README.
- **USB über das FFC:** Der OTG-Port ist High-Speed. In der eigenen Firmware auf Full Speed begrenzen. Ob der ROM-Download über OTG auf Full Speed zurückfällt, ist unbekannt; die erste Firmware deshalb über UART flashen (siehe "Flash-Weg").
  **Nicht geändert, weil** das die Firmware betrifft; das README nennt Full Speed und die erste Firmware über UART, mit dem 305-mm-Kabel erst recht.
- **Lage der Displaykabel:** Die Newhaven-Zeichnung (S. 4) widerspricht sich. Vorderansicht: rechte Kante des 40-poligen Kabels 37,28 mm von links, also Mitte 27,0 mm; Rückansicht: linke Kante 18,75 mm, Mitte 29,0 mm (verwendet). Touchkabel nach Bildmaß Mitte 52,5 bis 53,4 mm, verwendet 54,0 mm. Bis zu 2 mm seitlicher Versatz im Stecker; am Muster messen, bevor die Platine wiederholt wird.
  **Nicht geändert, weil** die Lage aus [display] in masse.toml kommt (Gehäuse) und nur am Muster zu klären ist; in docs/display.md unter Risiken (6f1552b).

## 3. Schönheit und Unterlagen

- **README, Touchstecker J4:** "Steckerpad p trägt Kabelpin 7 − p" ist falsch. Richtig ist Pad p = Kabelpin p; die Netzliste stimmt (Herleitung unten). Der Bestückungsdruck "1 TOUCH 6" stimmt.
  **Erledigt in 6f1552b:** README berichtigt, Pad p = Kabelpin p.
- **README, Pull-up an GPIO36:** Der offene Punkt "hängt davon ab, ob VDD_SPI abgeschaltet ist" ist entschieden: R10 hängt an VDD33 (siehe 2.4).
  **Erledigt in 6f1552b:** README nennt den Pull-up an VDD33 und die Folge für den Tiefschlaf.
- **README, FFC:** Aussagen zu "gleich, welche Seite oben" und zum verdrehungsfreien Weg korrigieren (2.5).
  **Erledigt in 6f1552b:** siehe 2.5.
- **docs/modul.md veraltet:** Pintabelle und Abschnitt "Entscheidung USB gegen IO-MUX" nennen R4/R5/R7 auf GPIO38/39/37, USB-C an GPIO33/34, Wandler an GPIO50/51, ENC_B an GPIO4, Ladestatus an GPIO6, "GPIO36 bleibt frei" und "Logikversorgung des Panels nicht schalten". Gebaut sind R4 bis R7 auf GPIO33 bis 36, USB an den OTG-Pads 40/41, Wandler an GPIO0/1, ENC_B an GPIO39, VBUS_DET an GPIO6, CHG an GPIO46, Panelversorgung über Q5. Maßgeblich sind Netzliste und platine/README.md.
  **Erledigt in 6f1552b:** Pin-Zuordnung durch den gebauten Stand ersetzt, "Entscheidung USB gegen IO-MUX" gestrichen, Strapping-Folgerung zu GPIO36 berichtigt.
- **docs/display.md und docs/bauteile.md** sind auf dem Stand ESP32-S3 (GPIO-Rechnung, NAU7802, MT9284, zwei RT9080, C77801). Als Verlauf kennzeichnen oder nachziehen.
  **Erledigt in 6f1552b:** beide auf den gebauten Stand gebracht (S31, zwei Platinen, TPS61169, TPS2116, C7464028); Abschnitte zum S3 gestrichen.
- **Ruhestrom "Aus":** Die Summe im README (9,6 µA typisch, 18 µA höchstens) gilt bei 25 °C. Der Sperrstrom des SS210 steigt laut Bild 2 (S. 2) von etwa 1 µA bei 25 °C auf etwa 60 µA bei 75 °C; bei 35 °C Küche liegt die Summe an der Grenze von 20 µA.
  **Erledigt in b47ba99 und a026c4d:** Die SS210 entfällt mit dem Power-Mux. Neue Summe im README: typisch 11 µA, Summe aller Höchstwerte 23 µA (meist bis 85 °C), mit dem abgeschalteten Verstärker.
- **Tiefentladung:** Die Anforderung "trennt unter 3,0 V" erfüllt die Platine nur sinngemäß: Unter etwa 3,3 V Akku unter Last setzt der TLV803S zurück und die Selbsthaltung fällt. Danach zieht die Platine weiter 10 bis 20 µA, bis der XB5353A bei 2,3 bis 2,5 V trennt (S. 3).
  **Nicht geändert, weil** die Schutzplatine im Akku bei 3,0 V trennt (docs/zukaufteile.md) und der neue Wächter (3,02 bis 3,14 V am 3,3-V-Ausgang) das Gerät unter etwa 3,3 bis 3,45 V Akku abschaltet; danach zieht die Platine etwa 10 µA, bis die Schutzplatine trennt.
- **TLV803S:** 2,93 V liegt unter der Mindestversorgung des Moduls von 3,0 V (Moduldatenblatt S. 44). Zwischen 2,93 und 3,0 V läuft das Modul außerhalb der Angabe.
  **Erledigt in b47ba99 und a026c4d:** TLV803EA30 (C5218924), 3,02 bis 3,14 V, Pinbelegung gleich.
- **Ausgangskondensatoren TPS61169:** C10, C11 1 µF 50 V X7R 0805 haben bei 27 V etwa 40 bis 50 % ihres Werts, zusammen 0,8 bis 1 µF. Das Datenblatt verlangt 1 bis 10 µF (S. 4). Ein dritter oder ein 2,2-µF-Typ gibt Reserve.
  **Erledigt in b47ba99 und a026c4d:** dritter 1 µF 50 V (C40), zusammen etwa 1,2 µF bei 27 V.
- **Vias im Thermalpad des Moduls** werden mit "Vias abgedeckt" nicht abgedeckt, weil das Pad offen ist; Lot kann abfließen. Unkritisch, Espressif zeichnet Vias dort ein (S. 67).
  **Nicht geändert, weil** Espressif die Vias dort vorsieht (S. 67) und die 0,3-mm-Bohrungen wenig Lot ziehen; gefüllte Vias kosten bei JLCPCB Aufpreis.
- **C7464028** ist bei LCSC als von Hand umgegurtete Ware geführt ("人工转编带"). Gleicher Chip; bei Bestückfehlern daran denken.
  **Nicht geändert, weil** C77801 nicht mehr gefertigt wird und C7464028 der einzige bestellbare CS1237 ist; im README unter Nicht geprüft.

## Antworten auf die Hinweise aus der Firmware-Arbeit

**1. Touchstecker J4 und Displaystecker J3: Die Netzliste stimmt bei beiden, das README bei J4 nicht.**

Herleitung aus der Newhaven-Zeichnung (PDF S. 4):

- Vorderansicht (Glasseite): 40-poliges Kabel flach nach unten, Kontakte sichtbar, "1" links, "40" rechts.
- Rückansicht: Touchkabel mit Kontakten, Beschriftung "6" links, "1" rechts, dazu "1VDD 2GND 3SCL 4SDA 5INT 6RST". Die Rückansicht ist links-rechts gespiegelt (das 40-polige Kabel liegt dort rechts vom Touchkabel, vorn links davon). Von vorn liegt Touchpin 1 also links.
- Beide Kabel werden an der Unterkante um eine Achse entlang u (waagrecht) um 180° auf die Rückseite gelegt. Eine Drehung um u ändert u nicht: Von vorn gesehen bleibt Pin 1 bei beiden Kabeln links. Die Kontaktseite kehrt sich um: Die 40-poligen Kontakte zeigen danach zur Platine, die Touchkontakte zum Display. Beide Stecker haben Kontakte oben und unten (LCSC-Einträge "Double-Sided Contacts", Kinghelm-Zeichnung "DUAL CONTACT SIDE"), die Kontaktseite ist also kein Problem.
- Die Platine liegt mit der Bestückungsseite zur Front; die KiCad-Draufsicht ist die Vorderansicht (u = x − 100, v = y − 20, nicht gespiegelt; geprüft an Löchern, Modul und Steckern gegen masse.toml).
- Öffnung der Stecker: Bei J3, J4 und J1 liegen die Signalpads oben (kleines v), die Haltepads unten. Die Kinghelm-Zeichnung zeigt das Kabel auf der Seite gegenüber den Anschlussbeinen eingeführt (Seitenansicht, "FFC INSERT DEPTH 2.10"). Die Öffnung zeigt also nach unten, zum Kabel. Für den XUNPU-Stecker gibt JLCPCBs Footprint dieselbe Anordnung (Pads oben, Gehäuse 5,45 mm nach unten); dessen Datenblatt bei LCSC ist beschädigt.
- J3: Pad 1 liegt rechts (lokal x = +9,75), Pad 40 links. Kabelpin 1 (links) landet auf Pad 40, also Pad p = Kabelpin 41 − p. Netzliste: Pad 40 LED_K (LEDK), 39 LED_A (LEDA), 38 GND, 37 +3V3_LCD (VDD), 36 bis 29 R5, R6, R7, R3 bis R7 (Kabel R0 bis R7, untere Bits an die oberen gebrückt), 28 bis 21 G6, G7, G2 bis G7, 20 bis 13 B5, B6, B7, B3 bis B7, 12 GND, 11 PCLK, 10 DISP, 9 HSYNC, 8 VSYNC, 7 DE, 6 GND (BIST/NC), 5 GND, 4 bis 1 offen. Jede Leitung stimmt mit der Tabelle S. 4.
- J4: Pad 1 liegt links (lokal x = −2,5). Kabelpin 1 landet auf Pad 1, also Pad p = Kabelpin p. Netzliste: 1 +3V3 (VDD), 2 GND, 3 TP_SCL, 4 TP_SDA, 5 TP_INT, 6 TP_RST. Stimmt mit S. 4.

**2. GPIO36:** siehe 2.4. Kurz: im Tiefschlaf mit abgeschaltetem Panel fließen sicher bis 0,27 mA, weil R10 an VDD33 hängt; das liegt außerhalb der Panel-Angabe (VIH ≤ VDD) und kostet ein Drittel des Schlafbudgets. Der Strap-Pegel beim Chip-Reset ist sicher 1. Sauberste Lösung ohne neue Platine: Panel im Tiefschlaf versorgt lassen und über DISP in Standby schicken, Standby-Strom am Muster messen.

**3. Einschalten und Selbsthaltung:**

- Die Annahme "USB anstecken schaltet nicht ein" gilt nicht sicher: Über C5 nach GND schaltet ein Sprung von SYS Q2 kurz ein, bei Akku unter etwa 3,7 V sicher, beim Einlegen des Akkus immer (2.2).
- Bei einem Absturz mit Watchdog-Reset wird GPIO5 hochohmig, EN fällt in etwa 1 s, das Gerät geht aus oder startet neu, wenn die Firmware PWR_HOLD rechtzeitig wieder setzt. Hängt der Chip ohne Watchdog, bleibt das Gerät an; heraus kommt man nur mit der RESET-Taste (im Gehäuse nicht erreichbar) oder durch Abziehen des Akkus. Ein langer Druck bewirkt nichts (2.3).
- Diode von VBUS an EN: Ein 1N4148WS (C2128, schon dreimal in der BOM, Basic, also keine neue Teilegebühr) von VBUS_DET (Teiler 100 k / 100 k, 2,5 V, keine neue FFC-Leitung nötig) an EN_3V3. EN liegt dann bei 2,5 V × 1 M / 1,05 M − 0,3 V ≈ 2,1 V, über VIH 1,2 V. Wirkung: Mit USB ist 3,3 V immer an; das Gerät kann am USB nicht aus sein, nur schlafen (Strom aus VBUS, nicht aus dem Akku, Laden unbeeinflusst). VBUS_DET liest etwa 5 % weniger. Gegen den Absturz hilft die Diode nicht. Ob das Gerät am Kabel immer an sein soll, ist eine Produktentscheidung; zusammen mit 2.2 sollte das Verhalten in jedem Fall eindeutig werden.

**Erledigt in b47ba99 und a026c4d:** C5 an SYS (2.2), USB schaltet ein (D7, Entscheidung). Aus einem Hänger ohne Watchdog führt der Reset-Taster in der Rückwand (2.3, 845a489).

**4. docs/modul.md:** bestätigt, siehe Abschnitt 3.

## Geprüft und für richtig befunden

**Modul U1 (ESP32-S31-WROOM-3, Datenblatt v0.7):**

- Alle 99 Pads gegen Bild 3-1 und Tabelle 3-1 (S. 12 bis 15): Lage (1 bis 25 links von oben, 26 bis 47 unten, 48 bis 72 rechts von unten, 73 bis 94 oben, Eckpads 96 bis 99, Thermalpad 95 aus 9 Quadraten) und Funktion jedes belegten Pads.
- Massepads 1, 2, 26, 47, 48, 72 bis 90, 92 bis 99 an GND; NC 33 bis 39 und 91 offen.
- EN: R12 10 k, C14 1 µF, SW1, TLV803S offener Drain, wie Leitfaden S. 8 und Datenblatt S. 22 f.
- Strapping: GPIO61 10 k hoch und BOOT-Taste; GPIO60 10 k hoch (SPI-Boot, ROM-Ausgabe an); GPIO37 10 k nach GND, nie hochohmig (S. 22); GPIO36 im Modul hoch, Pegel beim Reset siehe 2.4. Kein Kondensator an GPIO61.
- Abblockung: 22 µF + 100 nF an 3V3 am Modul.
- Antenne: Padfeldmitte 12,05 mm unter der Kante, Antennenbereich ab 12,0 mm (S. 67), ganz über der Kante; rechts davon kein Kupfer neben der Antenne.
- Tiefschlaf: Nur GPIO0 bis 7 sind LP-GPIOs. GPIO0 (SCLK, halten high = CS1237 aus), 1 (DOUT, wecken bei DRDY), 2 (Knopf, wecken), 3 (ENC_A, wecken), 4 (Panel aus, halten), 5 (Selbsthaltung, halten), 6 (VBUS, wecken), 7 (Brücke aus, halten). Passt.
- IO-MUX-Satz für RGB565 nach Leitfaden S. 20: DATA0 bis 15 auf GPIO8 bis 19 und 33 bis 36, PCLK 40, DE 43, HSYNC 44, VSYNC 45; Reihenfolge B3 bis B7, G2 bis G7, R3 bis R7 stimmt.
- GPIO20 bis 25 (VDDPST_SD) ab Reset 3,3 V; Touch, DISP und PWM daran sind 3,3-V-Teile.

**Display:** 40-polige Belegung (oben), Hintergrundlicht TPS61169 (Pinbelegung S. 3, VREF 188 bis 220 mV, RSET 5,1 Ω = 37 bis 43 mA gegen 40 mA typisch des Panels, OVP 36 bis 39 V über 27,2 V, Strombegrenzung 1,2 A min, CTRL mit 300 k intern nach GND, PWM 5 bis 100 kHz), D5 Richtung, L2 4,7 µH. DISP mit 100 k nach GND, BIST auf GND, Touch: I2C 4,7 k, INT 10 k hoch, RESET 100 k nach GND (nicht an VDD, S. 5).

**CS1237 U9 (C7464028):** C7464028 ist der Chipsea CS1237 im SOP-8 unter der Bezeichnung "CS1237-SO" (JLCPCB-API: Hersteller CHIPSEA). Chipsea hat nur ein SOP-8-Gehäuse; das Datenblatt Rev 1.1 (S. 9, auch in den Kopien bei crossic.com und asidesigner.com) gibt 1 REFIN, 2 GND, 3 AINN, 4 AINP, 5 SCLK, 6 DRDY/DOUT, 7 VDD, 8 REFOUT. Die Netzliste stimmt Pin für Pin; JLCPCBs Footprint von C7464028 hat dieselbe Padfolge. REFIN an EXC hinter Q4 (ratiometrisch, der Spannungsabfall von Q4 hebt sich auf), REFIN 1,5 V bis VDD (S. 8) erfüllt. Eingang 100 Ω + 100 nF differentiell + 10 nF je Leitung; Gleichtakt der Brücke 1,65 V im Bereich AGND + 0,75 bis AVDD − 0,75 bei PGA 128 (S. 8). Eigener RT9080 aus SYS, EN an 3V3; GNDA nur über R60 an GND; 33 mm zum Modul, 40 mm zum Abwärtswandler, 105 mm zum TPS61169; DRU-Abstand 1,5 mm zu Display-, USB- und Hintergrundlichtleitungen; In1 unter dem Analogteil durchgehend Masse, In2 dort ausgespart. Wägezellenbuchse J5: 1 E+, 2 S−, 3 S+, 4 E−, 5 Schirm, passend zum Druck.

**Regler und Schalter:** Pinbelegung TLV62569 DBV (1 EN, 2 GND, 3 SW, 4 VIN, 5 FB), Teiler 100 k / 22 k = 3,327 V, kein interner Pull-down an EN; RT9080 TSOT-23-5 (1 VIN, 2 GND, 3 EN, 4 NC, 5 VOUT), Dropout 0,31 V bei 600 mA; TLV803S DBZ (1 GND, 2 RESET, 3 VDD), 2,93 V, offener Drain; AO3401A (1 G, 2 S, 3 D) an Q1, Q2, Q4, Q5 in richtiger Richtung; 2N7002 Q2 Rückplatine; Dioden D1 bis D6 Richtung; LED D6 gegen 3V3, aktiv low.

**Strom:** TP4056 ESOP-8 (1 TEMP auf GND = NTC aus, 2 PROG 2,2 k, 3 GND, 4 VCC, 5 BAT, 6 STDBY, 7 CHRG, 8 CE an VCC, EP an GND), 425 bis 575 mA, Rückstrom aus dem Akku 2 µA höchstens (S. 4). XB5353A (1 VT offen, 2 GND an Akku-Minus, 3 VDD über 100 Ω, 4/5 VM an Platinenmasse), Überstrom 2,1 A min gegen 1,2 A Spitze. Lastteilung: Body-Diode von Q1 in Richtung Akku nach SYS, mit USB VGS = +0,4 V aus, Akku lädt ohne Last. Abwärtswandler bleibt bis etwa 3,4 V Akku unter Last in Regelung. Strom je FFC-Kontakt 0,3 A gegen 0,5 A (Kinghelm S. 1); Abfall über das Kabel bei 1,2 A etwa 0,1 bis 0,13 V (Kupfer 35 µm laut Kabeldatenblatt, 30 mΩ höchstens je Kontakt). Ruhestrom "Aus" bei 25 °C wie im README.

**USB-C (Rückplatine):** Footprint gegen KiCads HRO TYPE-C-31-M-12, CC1 und CC2 je 5,1 k nach GND, D+ und D− beider Seiten verbunden, SRV05-4A (1 IO1 D+, 2 GND, 3 IO2 D−, 4 IO3 CC2, 5 VP an VBUS, 6 IO4 CC1), Schirm an GND, VBUS-Erkennung 100 k / 100 k auf GPIO6. CC-Messung über 10 k an GPIO50/51 (ADC2): Auch am stromlosen Modul sieht die Quelle noch einen gültigen Rd (bei 330 µA etwa 1,28 V, bei 80 µA 0,44 V, über vRa 0,2 V).

**FFC J1/J3:** Belegung an beiden Enden gleich, Pad 1 beider Stecker bei kleinem x; Versorgung spiegelbildlich (1, 2, 23, 24 SYS; 3, 4, 21, 22 GND). Richtung des Kabels siehe 2.5.

**Drehgeber und Taster:** Footprint SW3 gegen Alps-Zeichnung Nr. 5 (Katalog S. 289): A (−5,55; −4,15), B (5,55; −4,15), C (−5,55; 4,15), D (5,95; 3,45), E (0; −6,85), Bohrung 1,05 mm, Haltelaschen ±5,625. C an GND, Schalter D an GND, E an PWR_BTN. TS-1187A: A mit B und C mit D intern verbunden (XKB-Zeichnung); Pads "1" oben, "2" unten, also schließt der Taster nur beim Drücken. Die Pads liegen 6,0 × 3,7 mm, eine Drehung um 90° passt nicht auf JLCPCBs Footprint.

**Fertigung:** CPL-Drehung aller gepolten Teile und ICs gegen JLCPCBs Footprints (fab/checks.txt, fab/checks-rueck.txt) nachvollzogen: U9 KiCad 90° = JLCPCB 0° mit Pin 1 unten links; U2 Abweichung 0,41 mm nur durch längere Pads bei JLCPCB; Stecker J1, J3, J4 unverwechselbar (Pads und Haltepads unsymmetrisch). Regeln 0,15/0,15 mm, Via 0,3/0,6 mm, Kupfer zur Kante 0,3 mm, Druck 0,15 / 1,0 mm, alle innerhalb JLCPCBs Grenzen für 4 und 2 Lagen. Bestand und Lebenszyklus heute: kein Teil abgekündigt oder ohne Bestand; das Modul nur in Standard.

**Mechanik:** Umrisse 173 × 48 und 72 × 32 mm geschlossen, Löcher an den Stellen aus masse.toml (H1 bis H5, Rückplatine H1 bis H4), Modul u = 81, Displaystecker u = −55,63 / −30,63 bei v = 35,32, Drehgeber u = 64,63 / v = 40,57, Kabelstecker u = 82, Wägezellenbuchse u = 37, USB-Buchse x = 64 mit 0,4 mm Überstand. Bauhöhen laut fab/checks.txt innerhalb der Grenzen.

**Flash-Weg ohne USB-Serial-JTAG:** GPIO33/34 tragen R4/R5, USB-Serial-JTAG ist damit nicht nutzbar. Die erste Firmware kommt vor dem Einbau über UART0: TP7 (TX, hinter 470 Ω) und TP8 (RX) auf der Hauptplatine oder J5 Pin 6/7 der Rückplatine, BOOT (SW2) halten und RESET (SW1) drücken, Joint Download Boot (Moduldatenblatt S. 20). Alternativ dieselben Tasten und USB-C über den OTG-Port; ob esptool den OTG-Download des S31 kann, habe ich nicht geprüft. Danach nur noch über die Firmware selbst (OTA); siehe 2.3.

## Ohne Muster nicht prüfbar

- Öffnungsrichtung des XUNPU-Steckers C2856837 (Datenblatt bei LCSC beschädigt; Annahme aus JLCPCBs Footprint und der gleichen Bauart von Kinghelm).
- Seitliche Lage beider Displaykabel und die Faltung des 40-poligen Kabels an der Wurzel (3,2 mm flexibles Stück vor der Versteifung, kein Biegeradius im Datenblatt).
- Ob das Panel an R2/R7 interne Pull-downs hat und wie viel Strom es im Standby zieht.
- Einbruch von 3V3 beim Abziehen von USB (2.1) und beim Einschalten des Panels (2.8), Schwelle für das Einschalten über C5 (2.2) am echten Q2.
- Pixeltakt 28,2 MHz über 13 bis 16 cm Bus mit 22 Ω, Übersprechen, Abstrahlung der Schaltknoten.
- Rauschen und Drift der Waage, Einfluss von WLAN und Hintergrundlicht auf den CS1237.
- Funkreichweite im Gehäuse.
- USB-Enumeration über 305 mm FFC, Full Speed und High Speed.
- Temperatur von TP4056, TLV62569 und TPS61169 im Gehäuse.
- Ruhe- und Schlafströme.
- Bestückungsvorschau bei JLCPCB (Pin 1 und Polung, vor allem U1, U9, D-Teile, J1/J2 der Rückplatine).
