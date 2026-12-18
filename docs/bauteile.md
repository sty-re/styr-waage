# Bauteile der Platine

Stand 2026-12-18. Bestand, Klasse und Preise stammen aus der Teile-API von
JLCPCB, abgefragt am 2026-12-18. Die Datenblätter liegen in
`platine/datasheets/` (Dateiname beginnt mit `lcsc_<LCSC-Nummer>`).
Seitenangaben sind PDF-Seiten. Was weder ein Datenblatt noch die Abfrage
belegt, steht als **offen** da.

Kostenrechnung: JLCPCB kauft Platinen × Menge × 1,1 Teile (aufgerundet) zum
Preis der passenden Staffel. Jeder Extended-Teiletyp kostet 3,09 $ Gebühr je
Bestellung (Stand 2026-12 laut pcb-Skill, `references/jlcpcb.md`). Basic und
Preferred kosten keine Gebühr. Angegeben ist der Betrag je Platine für 2 und
für 100 bestückte Platinen. Die Rechnung macht
`platine/werkzeuge/stueckliste.py`, die Vergleichspreise dieselbe Formel.

## Vorab: drei Punkte, die Entscheidungen ändern

1. **Das ESP32-S3-Modul geht nicht in die Economic-Bestückung.** Alle
   ESP32-S3-WROOM-1- und MINI-1-Varianten haben in der API
   `componentProductType` 2. JLCPCB bestückt sie nur in Standard-Bestückung.
   Gegenprobe: ESP32-C3-WROOM-02 (C2934560) hat 0. Dasselbe gilt für das
   ESP32-S31-WROOM-3-N16R16V aus `modul.md` (C55371223, Typ 2, Bestand 87).
   Wege: ganze Platine in Standard-Bestückung (Gebühren dafür nicht abgefragt,
   **offen**), oder Economic für alles andere und das Modul von Hand löten
   (Randpads gehen mit dem Kolben, das Massepad darunter braucht Heißluft
   oder Durchkontakte). Das ist eine Entscheidung für Jan.
2. **Die gewählte Wiegezelle CZL601 hat 2,0 mV/V und 400 ± 10 Ω**
   (`docs/datenblaetter/CZL601-standardloadcells.pdf`, `zukaufteile.md`).
   Gegenüber der Vorgabe 1 mV/V halbiert das das Rauschen in Gramm. Der
   Brückenstrom bei 3,3 V ist aber 8,25 mA. Unten stehen beide Rechnungen.
3. **Der Akku hat eine eigene Schutzplatine** (S-8261 mit 8205,
   Tiefentladung ab 3,0 V, Eigenverbrauch höchstens 8 µA, laut
   `zukaufteile.md` aus dem Datenblatt ZB07009). Diese 8 µA gehen vom
   Ruhestrom-Ziel von 20 µA ab.

## 1. Wandler für die Wiegezelle

### Gewählt: CS1237 (C77801)

Chipsea CS1237-SOP8, Extended, Bestand 51 371, 0,61 $ einzeln, 0,40 $ ab
110 Stück. Je Platine 2,46 $ bei 2 Stück, 0,48 $ bei 100.

Mit der CZL601 (2 mV/V) liegt das Rauschen bei 0,14 g Spitze-Spitze, also
bei der Hälfte der Forderung. Er hat 10 und 40 Hz für Anzeige und
Einschütten und 640 Hz für die kurze Prüfmessung beim Schlafen. Zwei
GPIOs, 0,1 µA im Power-down. Mit einer 1-mV/V-Zelle wäre er mit 0,27 g an
der Grenze; dann CS1238 oder ADS1232 (siehe Tabelle).

Schaltung: Der CS1237 hängt am Analog-LDO (Abschnitt 4). Die Brücke **nicht**
über REFOUT speisen: REFOUT ist VDD über einen internen Schalter (S. 9), und
der Dauerstrom der Versorgung darf 10 mA nicht überschreiten (S. 7). Die
CZL601 zieht bei 3,3 V 8,25 mA, mit dem Chip (2,11 mA, S. 8) sind das
10,4 mA. Deshalb speist ein P-FET AO3401A (Basic) die Brücke vom Analog-LDO,
REFIN liegt an der Brückenspeisung (ratiometrisch), REFO_OFF = 1 (S. 17).
Der Gleichtaktbereich bei PGA 128 ist AGND + 0,75 V bis AVDD − 0,75 V
(S. 8); die Brückenmitte bei 1,65 V liegt gut darin.

### Rechnung

Empfindlichkeit S = Speisung × Kennwert / 5000 g:

| Speisung | 1 mV/V (Vorgabe) | 2 mV/V (CZL601) |
|---|---|---|
| 3,0 V | 0,60 µV/g | 1,20 µV/g |
| 3,3 V | 0,66 µV/g | 1,32 µV/g |

Forderung 0,3 g Spitze-Spitze: bei 1 mV/V und 3,3 V höchstens 198 nV, bei
2 mV/V höchstens 396 nV.

Rauschen bei Gain 128, eingangsbezogen. Wo nur ENOB oder rauschfreie Bits
angegeben sind, gilt Spannweite = VREF/128 und Rauschen = Spannweite / 2^Bits.
Wo das Datenblatt nur Effektivwerte nennt, steht Spitze-Spitze als
Schätzung mit Faktor 6,6 (Annahme, gekennzeichnet mit ≈).

| Baustein | Speisung Brücke | langsam: Sp-Sp | g bei 1 / 2 mV/V | schnell: Sp-Sp | g bei 1 / 2 mV/V | Quelle |
|---|---|---|---|---|---|---|
| NAU7802 | 3,0 V (interner LDO) | 271 nV (10 SPS) | 0,45 / 0,23 | ≈ 990 nV (80 SPS, 150 nV eff.) | 1,65 / 0,83 | S. 11 (rauschfreie Bits 16,54 bei 3,3 V), S. 5 |
| CS1237 | 3,3 V | 180 nV (10 Hz) | 0,27 / 0,14 | 40 Hz: **offen** | | S. 8 |
| CS1238 | 3,3 V | 150 nV (10 Hz) | 0,23 / 0,11 | 40 Hz: **offen** | | S. 8 |
| HX711 | 3,0 V (PNP-Regler) | ≈ 330 nV (50 nV eff.) | 0,55 / 0,28 | ≈ 590 nV (80 SPS, 90 nV eff.) | 0,99 / 0,50 | S. 3 |
| HX712 | 3,3 V | 242 nV (10 Hz) | 0,37 / 0,18 | 519 nV (40 Hz) | 0,79 / 0,39 | S. 3 (rauschfreie Bits bei 5 V) |
| TM7711 | 3,3 V | 298 nV (10 Hz) | 0,45 / 0,23 | 596 nV (40 Hz) | 0,90 / 0,45 | S. 3 (bei 5 V) |
| ADS1232 | 3,3 V | 115 nV (10 SPS) | 0,17 / 0,09 | 254 nV (80 SPS) | 0,38 / 0,19 | S. 5 (Tabelle 3 V) |
| ADS1231 | 3,3 V | 199 nV (10 SPS) | 0,30 / 0,15 | 550 nV (80 SPS) | 0,83 / 0,42 | S. 6 (3 V) |
| ADS1220 | 3,3 V | 410 nV (20 SPS) | 0,62 / 0,31 | | | S. 15 |

Effektivwerte bei der langsamen Rate in Gramm (1 / 2 mV/V): NAU7802
44 nV → 0,07 / 0,04 g; CS1237 35 nV → 0,05 / 0,03 g; CS1238 21 nV → 0,03 /
0,02 g; ADS1232 18 nV → 0,03 / 0,01 g.

Gleitender Mittelwert über 4 Werte senkt weißes Rauschen auf die Hälfte;
die Anzeige bei 10 Hz bekommt damit 2,5 Aktualisierungen je Sekunde.

Temperaturdrift über 15 bis 35 °C (20 K). Offset in Gramm = Drift × 20 K / S;
Gain in Gramm bei 5 kg = ppm/K × 20 K × 5000 g.

| Baustein | Offsetdrift | Offset 20 K (1 / 2 mV/V) | Gaindrift | Gain 20 K bei 5 kg | Quelle |
|---|---|---|---|---|---|
| NAU7802 | 0,02 ppm FS/K (mit Kalibrierung) | 0,02 / 0,01 g | 1 ppm/K | 0,10 g | S. 8 |
| CS1237, CS1238 | 20 nV/K | 0,61 / 0,30 g | 8 ppm/K | 0,80 g | S. 8 |
| HX711 | 6 nV/K | 0,20 / 0,10 g | 5 ppm/K | 0,50 g | S. 3 |
| HX712 | 15 nV/K | 0,45 / 0,23 g | 7 ppm/K | 0,70 g | S. 3 |
| TM7711 | **offen** | | **offen** | | nicht angegeben |
| ADS1232 | 10 nV/K | 0,30 / 0,15 g | 2,5 ppm/K | 0,25 g | S. 3 |
| ADS1231 | 20 nV/K | 0,61 / 0,30 g | 2 ppm/K | 0,20 g | S. 3 |

Den Offset nimmt Tara und Nullnachführung weg. Es bleibt die Gaindrift. Die
CZL601 selbst bringt laut `zukaufteile.md` bis 1,5 g je 10 K; dagegen sind
die 0,8 g des CS1237 über 20 K klein.

Weitere Kennwerte:

| Baustein | Power-down | GPIOs | Brücke abschaltbar | je Platine bei 2 / 100 | Bestand |
|---|---|---|---|---|---|
| NAU7802 (C2614351) | 0,2 µA typ, 1 µA max (S. 7) | 0 (I2C mit Touch teilen) | ja, LDO aus (S. 22) | 4,43 / 1,44 $ | 1943 |
| CS1237 (C77801) | 0,1 µA (S. 8) | 2 | ja, aber nur bis 10 mA (S. 7, 17) | 2,46 / 0,48 $ | 51 371 |
| CS1238 (C81829) | 0,1 µA (S. 8) | 2 | wie CS1237 | 3,22 / 0,79 $ | 25 108 |
| HX711 (C6705483) | 2,0 + 0,2 µA (S. 3) | 2, mit RATE 3 | ja, über PNP-Regler (S. 1) | 2,30 / 0,35 $ | 184 623 |
| HX712 (C118237) | 0,5 + 0,1 µA (S. 3) | 2 | ja, Schalter 3 bis 5 Ω (S. 3) | 2,29 / 0,33 $ | 7521 |
| TM7711 (C601080) | 0,5 µA (S. 4) | 2 | nein | 2,11 / 0,35 $ | 6778 |
| ADS1232 (C27919) | 0,1 + 0,2 µA typ (S. 4) | 3 bis 4 | nein | 5,49 / 1,95 $ | 3889 |
| ADS1231 (C486034) | 0,1 + 0,2 µA (S. 4) | 3 bis 4 | ja, Low-Side-Schalter 30 mA (S. 3) | 4,40 / 1,41 $ | 11 206 |
| ADS1220 (C48263) | **nicht gelesen** | 5 (SPI, DRDY) | ja | 4,96 / 1,75 $ | 14 164 |

Verworfen:

- NAU7802 (C2614351): mit 1 mV/V 0,45 g, also über der Forderung. Bei 3,3 V
  DVDD geht der LDO nur bis 3,0 V (DVDD muss 0,3 V darüber liegen, S. 5);
  der Gleichtaktbereich ist dann AVSS + 1,5 V bis AVDD − 1,5 V (S. 8), also
  genau die Brückenmitte ohne Rand. Teuerster Baustein dieser Klasse, wenig
  Bestand.
- CS1238 (C81829): besser als nötig, 0,73 $ mehr je Platine bei 2 Stück.
  Erste Wahl, falls doch eine 1-mV/V-Zelle kommt.
- HX711 (C6705483): Spitze-Spitze nicht angegeben, geschätzt 0,55 g bei
  1 mV/V; braucht einen PNP-Regler; 2 µA im Power-down.
- HX712 (C118237): erfüllt mit 2 mV/V, aber Daten nur bei 5 V, nur 10 und
  40 Hz, 100 ms Einschwingen bei 40 Hz (S. 3). Für die Prüfmessung im Schlaf
  zehnmal so viel Energie wie der CS1237 bei 640 Hz.
- TM7711 (C601080): keine Driftangaben, Brücke nicht abschaltbar.
- ADS1232 (C27919): das beste Rauschen mit Messwerten, aber 3 bis 4 GPIOs,
  externer Brückenschalter, und der Gleichtaktbereich (AGND + 1,5 V bis
  AVDD − 1,5 V, S. 3) wird unter 3,1 V AVDD zu eng. Rückfall bei
  1-mV/V-Zellen.
- ADS1231 (C486034): 0,30 g bei 1 mV/V, zu knapp; teurer als der CS1237.
- ADS1220 (C48263): mehr Rauschen als alle anderen bei Gain 128.

## 2. Drehgeber mit Taster

Annahme zur Höhe: Die Platine sitzt 9 mm hinter der Innenseite der 2 mm
dicken Front. Die Außenseite der Front liegt dann 11 mm über der Platine.

### Gewählt: Alps EC12D1524403 (C112349), bedrahtet, von Hand gelötet

Extended, Bestand 1863, 0,87 $ einzeln, 0,54 $ ab 100. Von Hand gelötet
entfällt die Gebühr: 0,87 $ je Platine bei 2 Stück, 0,54 $ bei 100.

- 30 Rasten, 15 Impulse, Taster mit 0,5 mm Hub (S. 2).
- Achse aus Kunststoff, Ø 5,975 mm, Abflachung auf 4,475 mm über die
  oberen 5 mm. Achsende 17,5 mm über der Platine (Zeichnung 5, S. 3).
- Über der Front stehen 6,5 mm Achse. Die Abflachung liegt ganz darüber
  (12,5 bis 17,5 mm). Der gedruckte Knopf greift 5 mm auf die D-Fläche.
- Nennlast der Kontakte 0,5 mA bei 5 V (S. 1). Pull-ups von 10 kΩ an 3,3 V
  ergeben 0,33 mA. Kleinster Schaltstrom des Tasters: **offen** (Seite 290
  des Alps-Katalogs fehlt im PDF).

### Alternativen

| Teil | Achse | Achsende über Platine | über Front | Taster | je Platine bei 2 / 100 | Grund |
|---|---|---|---|---|---|---|
| Alps EC11J1525402 SMD (C209762) | Metall, Ø 5,975, D 4,45 auf 7 mm | 24,5 mm (S. 2) | 13,5 mm | 1,5 mm Hub, 0,1 A, mind. 1 mA (S. 1) | 6,10 / 2,02 $ | teuer, Bestand 863 |
| Alps EC11E15244B2 bedrahtet (C470754) | Metall, Ø 6, D 4,5 auf 7 mm | 24,5 mm (S. 3, Bild 5) | 13,5 mm | 1,5 mm Hub | 2,28 / 1,74 $ von Hand | mehr als doppelt so teuer wie EC12D |
| Alps EC11E1834403 (C361165) | wie oben | 24,5 mm | 13,5 mm | 1,5 mm | 1,59 $ | ohne Rastung (S. 1) |
| Mitsumi SIQ-02FVS3 (C2925423) und Nachbauten | Rändelrad seitlich | 4 mm hoch (S. 3) | | Schiebetaster | 8,00 / 2,95 $ | Daumenrad, kein Knopf möglich |
| CTR ED11601M-FB15A7.0 SMD (C42414320) | laut Teilenummer 15 mm | **offen** | | ja (API) | 4,13 / 1,46 $ | kein Datenblatt, Bestand 221 |
| SHETIME BMQ11/BMQ22, HOAUC HYCW (0,07 bis 0,24 $) | **offen** | | | teils | | kein Datenblatt |
| Ohne Drehgeber: ein Taster TS-1187A (C318884, Basic) + Touch | | 1,5 mm hoch | Stößel im Druck | | 0,03 / 0,02 $ | spart 0,85 $; Bedienung mit nassen Fingern nur über Touch. Produktfrage |

Wenn die Platine ohnehin in Standard-Bestückung geht (Punkt 1 oben), kann
JLCPCB den EC12D auch einlöten. Die Gebühr dafür ist **offen**.

## 3. Laden und Akkuschutz

### Gewählt: TP4056 (C16581) mit Lastteilung und XB5353A (C80628)

- TP4056-42-ESOP8, **Preferred**, Bestand 141 638, 0,18 $. Keine Gebühr.
  Je Platine 0,27 $ bei 2, 0,16 $ bei 100.
- Lastteilung aus Basic-Teilen: P-FET AO3401A (C15127) vom Akku nach SYS,
  Gate über 100 kΩ an Masse und an VBUS; Schottky SS210 (C14996) von VBUS
  nach SYS. Mit USB läuft das Gerät aus VBUS, der Lader sieht nur den Akku
  und beendet die Ladung richtig.
- Akkuschutz XB5353A, Extended, Bestand 3004, 0,08 $. Je Platine 1,67 $ bei
  2, 0,10 $ bei 100. Ein Baustein mit eingebautem MOSFET.

Rechnung:

- Ladestrom: RPROG 2,2 kΩ gibt 425 bis 575 mA (S. 5). Das sind 0,25 C;
  der Akku verträgt 1,5 A (zukaufteile.md). Ladezeit grob 2000 mAh /
  0,5 A = 4 h plus CV-Phase (**offen**).
- Verlust im TP4056 bei 5,0 V: (5,0 − VBAT) × 0,5 A = 1,0 W bei 3,0 V,
  0,65 W bei 3,7 V, 0,4 W bei 4,2 V. Ab 145 °C regelt er den Strom herunter
  (S. 5). Diese Wärme gehört weit weg von Wandler und Wiegezelle.
- Ruhestrom ohne USB: 1 µA typ, 2 µA max in den BAT-Pin (S. 5).
- SYS mit USB: 5,0 V minus etwa 0,6 V über der SS210 bei 0,4 A (Bild 3,
  S. 2), also etwa 4,4 V.
- Warum SS210 statt B5819W: Ohne USB liegt die Diode mit etwa 4 V in
  Sperrrichtung. Die B5819W (C8598) sperrt dann etwa 5 µA bei 25 °C
  (Kurve S. 2), die SS210 etwa 1 µA (Bild 2, S. 2, 4 % der Nennspannung).
  Beide sind Kurven ohne Höchstwert; bei 75 °C steigt es auf das
  Zehnfache und mehr.
- USB-Budget: 0,5 A Laden plus Gerät plus Hintergrundlicht ist mehr als die
  0,5 A eines USB-2-Ports am Rechner. Ein USB-C-Netzteil gibt nach CC mehr.
  Die Firmware kann die CC-Spannung messen und den Ladestrom über einen
  zweiten PROG-Widerstand senken. **Offen**, ob nötig.
- XB5353A: Überladung 4,25 bis 4,35 V, Tiefentladung 2,3 bis 2,5 V,
  Überstrom 2,1 bis 3,9 A, Ruhestrom 2,8 µA typ, 6 µA max (S. 3). Die
  Schutzplatine im Akku schaltet bei 4,28 V und 3,0 V früher ab. Der
  XB5353A schützt also nur, wenn jemand einen Akku ohne Schutzplatine
  einsetzt. Für 0,10 $ und 2,8 µA nehme ich ihn trotzdem (strenge Wahl).
  Wer darauf verzichtet, spart 1,67 $ je Platine bei 2 Stück.

Verworfen:

- TP4057 (C12044, Preferred): höchstens 500 mA, das ist auch der Grenzwert
  des BAT-Pins (S. 2). SOT-23-6 wird bei 0,65 W heiß und regelt ab.
- BQ24074 (C54313): echter Power-Path, 6,5 µA max in den BAT-Pin (S. 8),
  aber 4,77 / 1,72 $ je Platine. Linear, also dieselbe Wärme wie der TP4056.
- ETA6003 (C5455585): Schaltlader mit Power-Path, weniger Wärme, aber
  QFN, Spule als zweiter Extended-Typ, 2,35 / 0,40 $ plus Spule.
  Ruhestrom aus dem Akku nicht gelesen. Gute Wahl, falls die Ladewärme am
  Muster die Waage stört.
- IP2312U (C605432), ETA9740 (C7465512): Schaltlader ohne Power-Path,
  plus Spule.
- DW01A (C351410) + FS8205A (C2830320): zwei Extended-Typen, 3,24 $ je
  Platine bei 2. DW01A 3 µA typ, 6 µA max (S. 4). Mit HJ8205 (C20069150,
  Preferred) statt FS8205A wäre es ein Gebührentyp, aber noch immer zwei
  Teile statt einem.

## 4. 3,3 V und Analogversorgung

### Gewählt: zweimal RT9080-33GJ5 (C841192)

Richtek, Extended, Bestand 11 415, 0,12 $. Zweimal derselbe Typ, also eine
Gebühr: 1,84 $ je Platine bei 2, 0,22 $ bei 100.

- Ein RT9080 für 3,3 V (ESP32, Display-Logik), Enable vom Einschalter.
- Ein RT9080 nur für den Wandler und die Brücke, Enable an 3,3 V. Er trennt
  die WLAN-Stromspitzen (355 mA, ESP32-S3-WROOM-1 S. 17) von der Messung.
  Die Netzunterdrückung des CS1237 steht nicht im Datenblatt (**offen**).

Lastannahme 3,3 V: ESP32 80 bis 120 mA, Display-Logik 20 bis 40 mA, dazu
der Analogzweig 10,4 mA (Brücke 8,25 mA, CS1237 2,11 mA). Zusammen 110 bis
170 mA, Spitze etwa 400 mA.

Laufzeit nur für 3,3 V (Akku 1900 mAh mindestens, 2000 mAh typisch laut
zukaufteile.md):

- LDO: Akkustrom = Laststrom + 2 µA. 1900 bis 2000 mAh / 110 bis 170 mA =
  11 bis 18 h.
- Abwärtswandler TLV62569: Akkustrom = 3,3 V × I / (η × VBAT). Das
  Datenblatt zeigt keine Kurve für 3,3 V Ausgang (S. 10 nur 1,2 V und
  1,8 V, dort 90 bis 96 % bei 100 mA). Mit angenommenen 90 %: Faktor 0,87
  bei 4,2 V, 0,99 bei 3,7 V, 1,08 bei 3,4 V. Über die Entladung gemittelt
  kein Gewinn; mit 95 % etwa 5 %. Unter etwa 3,4 V läuft er mit 100 %
  Tastgrad und verhält sich wie ein Schalter.
- Das Hintergrundlicht ist nicht dabei. 24 V × 40 mA = 0,96 W; mit
  angenommenen 85 % Wirkungsgrad (**offen**) sind das bei 3,7 V etwa
  0,3 A aus dem Akku. Bei voller Helligkeit halbiert das die Laufzeit
  mehr als jede Reglerwahl.

Verlustwärme bei 170 mA:

| | 4,2 V Akku | 3,7 V Akku | USB, SYS 4,4 V |
|---|---|---|---|
| RT9080 | 0,15 W, +35 K | 0,07 W, +16 K | 0,19 W, +43 K |
| TLV62569 bei 90 % | 0,06 W | 0,06 W | 0,06 W |

Temperaturanstieg mit θJA 230,6 K/W für TSOT-23-5 auf Richteks
Testplatine (S. 4). Bei 4,4 V und 400 mA Spitze sind es kurz 0,44 W; die
Dauerleistung liegt unter den 0,43 W bei 25 °C (S. 4).

Abfall: 0,31 V typ, 0,53 V max bei 600 mA für 3,3 V Ausgang (S. 4), also
0,52 bis 0,88 Ω. Bei 400 mA Spitze bleibt der ESP32 über seinen 3,0 V
(WROOM-1 S. 16), solange der Akku über 3,21 V (typ) bzw. 3,35 V (max)
liegt. Die Firmware schaltet bei 3,4 V ab.

Ruhestrom: RT9080 2 µA typ, 4 µA max; abgeschaltet 0,1 µA typ, 0,5 µA max
(S. 4).

Verworfen:

- TLV62569 (C141836, Konzept): 35 µA Ruhestrom (S. 4), Spule als zweiter
  Extended-Typ, kein Laufzeitgewinn bei 3,0 bis 4,2 V Eingang.
- TLV75533 (C404027): 25 µA typ, 31 µA max (S. 5), Abfall 215 mV max bei
  500 mA und 85 °C (S. 5). Gut, aber zwölfmal mehr Ruhestrom als der RT9080
  bei gleichem Preis, Bestand 1080.
- RT9013-33 (C47773): 25 µA Ruhestrom, 250 °C/W (S. 3).
- ME6211 (C82942): billiger (0,08 $ je Platine bei 100), laut API 60 µA
  Ruhestrom; Datenblatt nicht gelesen.
- Basic-Regler: XC6206 (C5446) nur 200 mA, HT7533 (C14289) nur 100 mA,
  AMS1117 (C6186) 1,1 V Abfall und 5 mA Ruhestrom (API-Angaben). Keiner
  passt.

## 5. Ein- und Ausschalten, Schlafen

### Schaltung für "Aus"

Der Taster des Drehgebers schaltet den 3,3-V-Regler ein, der ESP32 hält ihn.

- Taster zwischen Masse und Knoten B. Knoten B über 3,3 kΩ an SYS.
- P-FET AO3401A: Source an SYS, Gate an Knoten B, Drain über Diode D1
  (1N4148WS) an EN des RT9080. EN über 1 MΩ an Masse.
- GPIO_HALT über Diode D2 (1N4148WS) an EN.
- Abfrage: Diode D3 (1N4148WS) mit Anode am GPIO_TASTER (interner Pull-up,
  45 kΩ, WROOM-1 S. 16), Kathode an Knoten B. Gedrückt liest der GPIO die
  Flussspannung, höchstens 0,715 V bei 1 mA (1N4148WS S. 1), unter
  0,25 × VDD = 0,825 V (WROOM-1 S. 16).
- Ablauf: Drücken zieht B auf Masse, der FET schaltet EN ein
  (Schwelle 0,9 V, RT9080 S. 5), der ESP32 startet und setzt GPIO_HALT.
  Zum Ausschalten nimmt er GPIO_HALT weg, nachdem der Taster losgelassen
  ist.
- Gedrückt fließen 4,2 V / 3,3 kΩ = 1,3 mA. Das deckt den Mindeststrom des
  EC11J-Tasters von 1 mA (S. 1). Losgelassen fließt nichts.
- Mit USB läuft der Regler aus SYS an, sobald EN kommt. Ohne Tastendruck
  bleibt er aus; der Lader arbeitet unabhängig.
- TPS61169 (Hintergrundlicht) hat einen internen 300-kΩ-Pull-down an CTRL
  (S. 5) und bleibt aus, solange der ESP32 nichts treibt.
- Akkuspannung: Teiler 1 MΩ / 1 MΩ hinter einem P-FET AO3401A, den ein
  2N7002 einschaltet. Ein Teiler direkt am Akku würde ohne 3,3 V über die
  Schutzdioden des ADC-Pins etwa 3,7 µA in die tote Schiene drücken.

Ruhestrom im Zustand "Aus" (VBAT 3,7 bis 4,2 V, 25 °C):

| Teil | typ | max | Quelle |
|---|---|---|---|
| Schutzplatine im Akku | **offen** | 8 µA | zukaufteile.md |
| XB5353A | 2,8 µA | 6 µA | S. 3 |
| TP4056, BAT-Pin ohne VCC | 1 µA | 2 µA | S. 5 |
| RT9080 × 2, abgeschaltet | 0,2 µA | 1,0 µA | S. 4 |
| TPS61169, CTRL low | 1 µA | 2 µA | S. 5 |
| SS210, Sperrstrom bei 4 V | ≈ 1 µA (Kurve) | **offen** | Bild 2, S. 2 |
| AO3401A × 4, Leckstrom | | je 1 µA bei 30 V | S. 2 |
| 2N7002 | | 0,08 µA bei 60 V | S. 2 |
| 1N4148WS × 3 | | je 0,025 µA bei 20 V | S. 1 |
| **Platine** | **6,0 µA** | **etwa 15 µA** | |
| **mit Akku-Schutzplatine** | | **bis 23 µA** | |

Die Leckströme der FETs gelten bei 30 V und 60 V; bei 4 V sind sie kleiner,
eine Zahl dafür gibt es nicht. Typisch liegt die Platine bei 6 µA; mit dem
Höchstwert der Akku-Schutzplatine sind es 14 µA. Ohne XB5353A 3,2 µA typ.
Das Ziel unter 20 µA hält typisch; im ungünstigsten Fall reißt es knapp.
Am Muster messen.

### Schlafen und Aufwachen durch Taster oder Last

"Schlafen" ist nicht "Aus": Die 3,3 V bleiben an, der ESP32 liegt im Deep
Sleep, und der ULP-Koprozessor prüft die Waage in Abständen. Aus "Aus"
weckt nur der Taster.

Was "Aufwachen durch Last" für die Schaltung heißt:

- Der Wandler muss periodisch messen. Dafür schaltet der ULP die Brücke
  über den P-FET ein, liest den CS1237 und schaltet wieder ab. SCLK, DOUT
  und das Gate des Brückenschalters müssen deshalb an RTC-GPIOs (GPIO0 bis
  21 sind beim ESP32-S3 RTC_GPIO, WROOM-1 S. 10 bis 12).
- Kurze Messung: bei 640 Hz braucht der CS1237 vier Wandlungen, 6,25 ms
  bis zum gültigen Wert (S. 13). Bei 10 Hz wären es 300 ms.
- Das Rauschen bei 640 Hz steht nicht im Datenblatt (**offen**). Die
  Weckschwelle (etwa 10 g) am Muster festlegen.
- Der Nullpunkt liegt im RTC-Speicher; die Nullnachführung muss Drift von
  Lasten trennen.
- Display-Logik im Schlaf aus: P-FET Q5 (AO3401A) vor der Versorgung der
  Panel-Logik, Gate an LP-GPIO4, ohne Ansteuerung an (platine/README.md).
  Der Touch bleibt versorgt (1 µA im Ruhezustand) und kann wecken.
- Der Taster weckt über einen RTC-GPIO (ext0).

Strom im Schlaf:

| Teil | Strom | Quelle |
|---|---|---|
| ESP32-S3 Deep Sleep, RTC-Peripherie an | 8 µA | WROOM-1 S. 18 |
| RT9080 × 2 im Betrieb | 4 µA typ, 8 µA max | S. 4 |
| CS1237 Power-down | 0,1 µA | S. 8 |
| Rest der Platine wie oben (ohne RT9080) | 5,8 µA | |
| Schutzplatine im Akku | bis 8 µA | zukaufteile.md |
| Prüfmessung: (8,25 + 2,11) mA × 7 ms je Sekunde | 73 µA | |
| ULP während der Messung | **offen** | nicht im Moduldatenblatt |

Zusammen etwa 100 µA bei einer Prüfung je Sekunde, etwa 60 µA bei einer
alle zwei Sekunden. 1900 mAh reichen damit 2 bis 3,5 Jahre; die
Selbstentladung des Akkus ist dann größer (**offen**, kein Wert im
Datenblatt).

## 6. USB-C, ESD, Akkumessung, Stecker, Testpunkte

### Gewählt

- **USB-C:** Korean Hroparts TYPE-C-31-M-12 (C165948), Extended, Bestand
  166 964, 0,19 $. Je Platine 1,82 $ bei 2, 0,19 $ bei 100. Bekanntes Land
  Pattern. Billiger: SHOU HAN TYPE-C16PIN (C393939), 1,65 / 0,09 $, Land
  Pattern dann gegen dessen Zeichnung prüfen.
- **CC:** je 5,1 kΩ (C25905, Basic) an CC1 und CC2 nach Masse.
- **ESD:** SRV05-4A von hongjiacheng (C20615829), **Preferred**, Bestand
  37 976, 0,05 $. Keine Gebühr: 0,07 / 0,04 $. Vier Kanäle für D+, D−,
  CC1, CC2; Pin 1, 3, 4, 6 Ein-/Ausgang, 2 Masse, 5 VCC (S. 1, Bild).
  0,5 pF zwischen den Leitungen, 1,0 pF gegen Masse, 15 kV Luft und
  Kontakt, Klemmspannung 12 V typ bei 4 A (S. 1 bis 2). VCC an VBUS, dann
  belastet er den Akku nicht.
  - Verworfen USBLC6-2SC6 von ST (C7519, Konzept): Extended, 1,79 / 0,17 $,
    nur zwei Leitungen. Die Nachbauten (C2687116) sind ebenfalls Extended.
  - Basic gibt es für ESD-Dioden nicht (Suche mit `--basic` leer).
  - Zu prüfen am Muster: Ob der Pull-up des USB-Phy auf D+ im Betrieb ohne
    USB über die Steuerdiode nach VBUS Strom zieht.
- **Akkuspannung:** Teiler 1 MΩ / 1 MΩ (C26083) mit 100 nF am ADC-Pin,
  geschaltet über AO3401A und 2N7002 (Abschnitt 5). An einen ADC1-Kanal
  (GPIO1 bis 10), weil ADC2 mit WLAN kollidiert. Der Messbereich des
  ESP32-S3-ADC steht im Chipdatenblatt, nicht gelesen (**offen**).
- **VBUS erkennen:** Teiler 100 kΩ / 100 kΩ von VBUS an einen GPIO. Zieht
  nur aus USB.
- **Stecker Wiegezelle:** JST B4B-PH-SM4-TB (C160354), stehend, Extended,
  Bestand 17 661, 0,28 $. 1,96 / 0,26 $. Gegenstück PHR-4. Adern der
  CZL601: rot E+, schwarz E−, grün S+, weiß S− (zukaufteile.md).
  Pinbelegung erst am gelieferten Kabel festlegen.
- **Stecker Akku:** JST B2B-PH-SM4-TB (C160352), Extended, Bestand
  109 141, 0,20 $. 1,85 / 0,21 $. Polung des Akkusteckers ist laut
  zukaufteile.md offen; bei Lieferung messen und erst dann das Land
  Pattern drehen.
- Nachbauten der PH-Stecker kosten 0,04 bis 0,07 $ (etwa C18077901,
  C722761), sind aber ebenfalls Extended. Bei 100 Stück spart das etwa
  0,35 $ je Platine. Für die ersten Platinen JST, weil die Stecker der
  gekauften Teile JST sind.
- Wer die Wiegezelle direkt anlötet, spart einen Extended-Typ (1,96 $ je
  Platine bei 2). Produktfrage.

### Testpunkte

Runde Pads 1,0 mm auf der Oberseite, keine Teile: VBUS, VBAT, SYS, 3V3,
AVDD (Analog-LDO), Brückenspeisung, GND (zweimal), CHIP_PU/EN, GPIO0,
TXD0, RXD0, D+, D−, SCLK und DOUT des Wandlers, Knoten B des Tasters,
GPIO_HALT.

## 7. Modul

Gewählt und auf der Platine ist das **ESP32-S31-WROOM-3-N16R16V**
(C55371223), siehe `docs/modul.md` und `platine/README.md`. Der Rest
dieses Abschnitts beschreibt den ESP32-S3, der vorher geplant war, nur
noch zum Vergleich.


Bestand und Preis am 2026-12-18; Preis je Platine mit Gebühr:

| Variante | LCSC | Bestand | 1 Stück | ab 110 | je Platine 2 / 100 | Flash / PSRAM |
|---|---|---|---|---|---|---|
| WROOM-1-N16R8 | C2913202 | 20 971 | 5,41 $ | 3,78 $ | 9,67 / 4,22 $ | 16 MB / 8 MB Octal |
| WROOM-1-N8R8 | C2913201 | 11 397 | 5,08 $ | 3,64 $ | 9,16 / 4,07 $ | 8 MB / 8 MB Octal |
| WROOM-1-N8R2 | C2913204 | 11 675 | 4,64 $ | 3,22 $ | 8,50 / 3,60 $ | 8 MB / 2 MB Quad |
| WROOM-1-N16R2 | C2913205 | 5026 | 5,06 $ | 3,95 $ | 9,14 / 4,41 $ | 16 MB / 2 MB Quad |
| WROOM-1-N16 | C2913199 | 2155 | 4,93 $ | 3,72 $ | 8,94 / 4,16 $ | 16 MB / keins |
| WROOM-1-N8 | C2913198 | 1635 | 4,36 $ | 3,38 $ | 8,08 / 3,78 $ | 8 MB / keins |
| WROOM-1-N4 | C2913197 | 783 | 4,23 $ | 3,29 $ | 7,90 / 3,68 $ | 4 MB / keins |
| MINI-1-N8 | C2913206 | 15 440 | 4,68 $ | 3,32 $ | 8,56 / 3,71 $ | 8 MB / keins |
| MINI-1-N4R2 | C3013941 | 8514 | 4,98 $ | 3,62 $ | 9,01 / 4,05 $ | 4 MB / 2 MB Quad |

Alle haben `componentProductType` 2 (siehe oben).

Intern belegte GPIOs:

- WROOM-1 mit R8 (Octal-PSRAM): IO35, IO36, IO37 sind mit dem PSRAM
  verbunden und nicht nutzbar (WROOM-1 S. 12, Fußnote b). Die übrigen
  Varianten führen sie heraus.
- WROOM-1: 36 GPIOs an den Pads (Pintabelle S. 10 bis 12), mit R8 also 33.
  GPIO26 bis 32 sind im Modul für Flash und PSRAM belegt und nicht
  herausgeführt.
- MINI-1: Flash und PSRAM im Chipgehäuse (MINI-1 S. 3). IO33 bis IO37
  liegen frei (S. 11). Bei -N4R2 ist IO26 mit dem PSRAM verbunden (S. 12,
  Fußnote b).
- Module mit R8 dürfen nur bis 65 °C Umgebung (WROOM-1 S. 3), mit PSRAM-ECC
  bis 85 °C bei 1/16 weniger PSRAM.

Strapping-Pins (WROOM-1 S. 13, Tabelle 4):

| Pin | Standard | steuert | Folge für die Platine |
|---|---|---|---|
| GPIO0 | Pull-up, 1 | Startmodus | BOOT-Taster nach Masse, sonst nichts daran |
| GPIO3 | schwebend | Quelle des JTAG | kein Teil, das beim Start einen Pegel erzwingt |
| GPIO45 | Pull-down, 0 | Spannung VDD_SPI | muss beim Start 0 sein; kein Pull-up |
| GPIO46 | Pull-down, 0 | Startmodus, ROM-Ausgabe | kein Pull-up |

Haltezeit nach CHIP_PU: 3 ms (S. 13, Tabelle 5). Weitere Werte: VDD 3,0
bis 3,6 V, Versorgung muss 0,5 A liefern (S. 16); Senden 802.11b bis
355 mA (S. 17); Deep Sleep 7 bis 8 µA, CHIP_PU low 1 µA (S. 18).

GPIO-Bedarf dieser Platine ohne Display: CS1237 2, Brückenschalter 1,
Drehgeber 2, Taster 1, GPIO_HALT 1, Akkuteiler 2, VBUS 1, Lader-Status 0
bis 2, Hintergrundlicht 1, Display-Schalter 1, USB 2. Zusammen 14 bis 16.
Bei 33 nutzbaren Pins mit R8 bleiben 17 bis 19 fürs Display.

## 8. Hintergrundlicht

Das gewählte Panel (display.md) hat 2 Stränge zu 8 LEDs, 40 mA, 22,4 bis
27,2 V.

### Gewählt: TPS61169 (C71045)

TI, Extended, Bestand 6136, 0,42 $. Je Platine 2,17 $ bei 2, 0,37 $ bei 100.

- Überspannungsschutz 36 bis 39 V (S. 6), Strombegrenzung 1,2 bis 2,4 A,
  Abschaltstrom 1 µA typ, 2 µA max, FB-Spannung 188 bis 220 mV (S. 5).
- Messwiderstand für 40 mA: 0,204 V / 0,040 A = 5,1 Ω.
- Spule 4,7 bis 10 µH (S. 4); Sunlord SWPA4020S4R7MT (C48427), 4,7 µH,
  98 mΩ, Extended, 1,63 / 0,08 $. Diode SS210 (Basic, 100 V, 2 A).
  Ausgangskondensator 1 µF 50 V (C28323, Basic).
- Im Aus fließt bei 8 LEDs in Reihe kein Strom durch Spule und Diode,
  weil 4,2 V weit unter der Flussspannung des Strangs liegen (S. 9 nennt
  den Pfad).

Verworfen:

- MT9284CS6 (C181786, Konzept) und MT9284-28J (C181780): bis 7 LEDs
  (S. 1), Abschaltung bei 28 V typ ohne Mindestwert (S. 3). Mit 27,2 V
  zu knapp. Für 6 bis 7 LEDs wäre der MT9284-28J die billige Wahl
  (1,61 / 0,07 $, FB 104 mV, Abschaltstrom 0,1 µA typ, 1 µA max, S. 3).
- SY7200A (C107309): Klemmspannung 28 bis 33 V und 10 µA typ, 15 µA max
  Abschaltstrom (S. 3). Zu viel Ruhestrom aus dem Akku.

Falls ein anderes Display nur 1 oder 2 LEDs parallel hat (etwa 3 V): kein
Wandler. N-FET AO3400A (C20917, Basic) nach Masse, PWM vom ESP32,
Vorwiderstand von 3,3 V. Bei einer Flussspannung von 3,0 V und 20 mA sind
das 15 Ω. Die Flussspannung des Displays bestimmt den Strom stark
(0,1 V Abweichung ergibt ein Drittel mehr oder weniger Strom). Ohne
Datenblatt des Displays **offen**.

## Vorläufige Stückliste

Abgefragt 2026-12-18. Ohne Display-Stecker und ohne Teile für die
Display-Versorgung. Nicht enthalten: Leiterplatte, Rüst- und
Schablonengebühr, Lötstellen, Versand, Zoll, Steuern, Gebühren der
Standard-Bestückung.

| Funktion | LCSC | Klasse | Bestand | Menge | $/Platine bei 2 | $/Platine bei 100 |
|---|---|---|---|---|---|---|
| Wandler CS1237 | C77801 | Extended | 51371 | 1 | 2.46 | 0.48 |
| 3,3 V und Analog-LDO RT9080-33 | C841192 | Extended | 11415 | 2 | 1.84 | 0.22 |
| Lader TP4056, 500 mA | C16581 | Preferred | 141638 | 1 | 0.27 | 0.16 |
| Akkuschutz XB5353A | C80628 | Extended | 3004 | 1 | 1.67 | 0.10 |
| USB-C 16-polig | C165948 | Extended | 166964 | 1 | 1.82 | 0.19 |
| ESD SRV05-4A (D+, D−, CC1, CC2) | C20615829 | Preferred | 37976 | 1 | 0.07 | 0.04 |
| JST PH 4-polig Wiegezelle | C160354 | Extended | 17661 | 1 | 1.96 | 0.26 |
| JST PH 2-polig Akku | C160352 | Extended | 109141 | 1 | 1.85 | 0.21 |
| P-FET AO3401A (Lastteilung, Ein/Aus, Brücke, Akkuteiler) | C15127 | Basic | 879836 | 4 | 0.35 | 0.24 |
| N-FET 2N7002 (Akkuteiler) | C8545 | Basic | 4756102 | 1 | 0.02 | 0.02 |
| Schottky SS210 (USB nach SYS) | C14996 | Basic | 613777 | 1 | 0.05 | 0.03 |
| Diode 1N4148WS (Ein/Aus) | C2128 | Basic | 4869393 | 3 | 0.03 | 0.03 |
| Taster BOOT und RESET TS-1187A | C318884 | Basic | 432761 | 2 | 0.05 | 0.03 |
| LED rot (lädt) | C2286 | Basic | 9715548 | 1 | 0.01 | 0.01 |
| LED grün (voll) | C2297 | Basic | 3349703 | 1 | 0.02 | 0.02 |
| R 5,1 k (CC) | C25905 | Basic | 9357852 | 2 | 0.00 | 0.00 |
| R 2,2 k (PROG, 500 mA) | C25879 | Basic | 3291051 | 1 | 0.00 | 0.00 |
| R 1 M | C26083 | Basic | 2858990 | 6 | 0.01 | 0.01 |
| R 100 k | C25741 | Basic | 12635340 | 5 | 0.00 | 0.00 |
| R 10 k | C25744 | Basic | 31733319 | 5 | 0.00 | 0.00 |
| R 3,3 k (Tasterstrom) | C25890 | Basic | 1925961 | 1 | 0.00 | 0.00 |
| R 4,7 k (LEDs) | C25900 | Basic | 15480012 | 2 | 0.00 | 0.00 |
| C 100 nF 0402 | C1525 | Basic | 30761856 | 12 | 0.03 | 0.02 |
| C 1 µF 0402 | C52923 | Basic | 11127960 | 4 | 0.02 | 0.02 |
| C 10 µF 0805 | C15850 | Basic | 7122569 | 5 | 0.12 | 0.09 |
| C 22 µF 0805 | C45783 | Basic | 4442846 | 2 | 0.15 | 0.12 |
| **Summe Platine ohne Modul** | | | | | **12.84** | **2.32** |
| Modul ESP32-S3-WROOM-1-N16R8 (nur Standard-Bestückung) | C2913202 | Extended | 20971 | 1 | 9.67 | 4.22 |
| **Summe mit Modul** | | | | | **22.51** | **6.54** |

Getrennt:

| Teil | LCSC | je Platine bei 2 | bei 100 |
|---|---|---|---|
| Drehgeber EC12D1524403, von Hand gelötet, LCSC-Preis | C112349 | 0.87 | 0.54 |
| statt dessen EC11J SMD bestückt | C209762 | 6.10 | 2.02 |
| Hintergrundlicht TPS61169 + Spule + SS210 + 1 µF 50 V (nur für das gewählte Display) | C71045, C48427, C14996, C28323 | 3.88 | 0.51 |

Gegenüber dem Konzept (NAU7802, EC11J, TP4056 + DW01A + FS8205A,
TLV62569 mit Spule, USBLC6-2, MT9284 mit Spule) spart diese Wahl bei 2 Platinen
etwa 11 $ je Platine, vor allem durch Drehgeber, Akkuschutz, ESD-Schutz
und Wandler.

## Offen

- Gebühren der Standard-Bestückung bei JLCPCB, falls das Modul bestückt
  werden soll; oder Entscheidung, das Modul von Hand zu löten.
- Rauschen des CS1237 bei 40 Hz und 640 Hz: am Muster messen.
- Netzunterdrückung des CS1237: nicht im Datenblatt.
- Mindestschaltstrom des EC12D-Tasters.
- Wirkungsgrad des TPS61169 bei 24 V und 40 mA aus 3,0 bis 4,2 V.
- ULP-Strom des ESP32-S3 während der Prüfmessung.
- Messbereich des ESP32-S3-ADC für den Akkuteiler (Chipdatenblatt).
- Polung des Akkusteckers und Belegung des Wiegezellenkabels am Muster.
- Ruhestrom "Aus" am Muster messen, vor allem SS210 und Akku-Schutzplatine.
