# Bauteile der Platinen

Stand 2026-12-21, nach der Prüfung vor der Bestellung (platine/PRUEFUNG.md). Gebaut sind zwei Platinen: die
**Hauptplatine** hinter der Front (Modul, Regler, Wandler, Display, Drehgeber) und die **Rückplatine** am Boden an
der Rückwand (USB-C, Lader, Akkuschutz, Lastteilung, Akkubuchse, Reset-Taster). Ein 24-poliges Flachkabel
verbindet beide.
Schaltung, Pinbelegung, Kabel und Ströme stehen in `platine/README.md`, Kosten in `platine/bestellen.md`; maßgeblich sind die Netzlisten,
die `platine/scripts/` erzeugt. Dieses Dokument begründet die Wahl der Bauteile.

Bestand, Klasse und Preise stammen aus der Teile-API von JLCPCB, abgefragt am 2026-12-18. Die Datenblätter liegen
nicht im Repo; `platine/datasheets/LIESMICH.md` nennt jedes mit Quelle und sagt, wie die LCSC-Teile nach `platine/datasheets/` kommen
(Dateiname beginnt mit `lcsc_<LCSC-Nummer>` oder `ti_`). Seitenangaben sind PDF-Seiten.

## 1. Wandler für die Wiegezelle

### Gewählt: CS1237 (C7464028)

Chipsea CS1237 im SOP-8. Die bisher übliche Nummer C77801 wird nicht mehr gefertigt; C7464028 ist derselbe Chip
(bei LCSC von Hand umgegurtete Ware). Pinbelegung aus dem Datenblatt in `lcsc_C77801`.

Mit der 8-kg-Zelle (2 mV/V, docs/zukaufteile.md) liegt das Rauschen bei 0,22 g Spitze-Spitze, unter der Forderung
von 0,3 g. Er hat 10 und 40 Hz für Anzeige und Einschütten und 640 Hz für die kurze Prüfmessung beim Schlafen. Zwei
GPIOs, 0,1 µA im Power-down. Mit einer 10-kg-Zelle wären es 0,27 g, mit 1 mV/V 0,44 g; dann CS1238 oder ADS1232.

Schaltung: eigener Regler RT9080-33 aus SYS (Abschnitt 4), die Brücke über einen P-FET AO3401A aus diesem Regler
(GPIO7), REFIN an der Brückenspeisung (ratiometrisch), REFO_OFF = 1 (S. 17). Die Brücke nicht über REFOUT speisen:
REFOUT ist VDD über einen internen Schalter (S. 9), und die Zelle (405 bis 415 Ω, bei der 8-kg-Zelle wie bei der
5-kg-Zelle) zieht mit dem Chip 10,1 bis 10,3 mA, mehr als die 10 mA Dauerstrom der Versorgung (S. 7). Gleichtaktbereich bei PGA 128: AGND + 0,75 V bis AVDD − 0,75 V (S. 8); die
Brückenmitte bei 1,65 V liegt darin. Eingang über 100 Ω mit 100 nF differentiell und 10 nF je Leitung.

### Rechnung

Empfindlichkeit S = Speisung × Kennwert / Nennlast:

| Speisung | 2 mV/V, 5 kg | 2 mV/V, 8 kg (gewählt) | 2 mV/V, 10 kg | 1 mV/V, 8 kg |
|---|---|---|---|---|
| 3,3 V | 1,32 µV/g | 0,825 µV/g | 0,66 µV/g | 0,41 µV/g |

Forderung 0,3 g Spitze-Spitze: bei 8 kg und 2 mV/V höchstens 248 nV.

**Eingangsbereich** bei PGA 128: ±0,5 × VREF / 128 = ±12,9 mV bei 3,3 V (S. 8). Die 8-kg-Zelle gibt bei 150 % ihrer
Nennlast 9,9 mV, dazu ihr Nullpunktfehler (YZC-1B ±1 %FS, 0,07 mV; Tedea ±0,2 mV/V, 0,66 mV). Auch eine Zelle am
Anschlag (95 %) oder darüber übersteuert ihn nicht. **Gleichtakt** 1,65 V, **Eingangsfilter** (100 Ω, 100 nF, 10 nF)
und **Brückenwiderstand** 350 Ω am Ausgang sind dieselben wie bei der 5-kg-Zelle. An den Platinen ändert sich
nichts.

Rauschen bei Gain 128, eingangsbezogen. Wo das Datenblatt nur Effektivwerte nennt, steht Spitze-Spitze als
Schätzung mit Faktor 6,6 (≈).

Die Spalten "g" gelten für 1 und 2 mV/V an einer 5-kg-Zelle; bei 8 kg sind sie mit 1,6 zu malnehmen.

| Baustein | Speisung Brücke | langsam: Sp-Sp | g bei 1 / 2 mV/V | schnell: Sp-Sp | g bei 1 / 2 mV/V | Quelle |
|---|---|---|---|---|---|---|
| NAU7802 | 3,0 V (interner LDO) | 271 nV (10 SPS) | 0,45 / 0,23 | ≈ 990 nV (80 SPS) | 1,65 / 0,83 | S. 11, S. 5 |
| CS1237 | 3,3 V | 180 nV (10 Hz) | 0,27 / 0,14 | 40 Hz: offen | | S. 8 |
| CS1238 | 3,3 V | 150 nV (10 Hz) | 0,23 / 0,11 | 40 Hz: offen | | S. 8 |
| HX711 | 3,0 V (PNP-Regler) | ≈ 330 nV | 0,55 / 0,28 | ≈ 590 nV (80 SPS) | 0,99 / 0,50 | S. 3 |
| HX712 | 3,3 V | 242 nV (10 Hz) | 0,37 / 0,18 | 519 nV (40 Hz) | 0,79 / 0,39 | S. 3 |
| ADS1232 | 3,3 V | 115 nV (10 SPS) | 0,17 / 0,09 | 254 nV (80 SPS) | 0,38 / 0,19 | S. 5 |
| ADS1231 | 3,3 V | 199 nV (10 SPS) | 0,30 / 0,15 | 550 nV (80 SPS) | 0,83 / 0,42 | S. 6 |

Temperaturdrift über 15 bis 35 °C (20 K): CS1237 20 nV/K Offset (0,48 g an der 8-kg-Zelle, nimmt die
Nullnachführung weg) und 8 ppm/K Gain (0,8 g bei 5 kg, S. 8). Die YZC-1B 8 kg selbst bringt bis 2,4 g je 10 K am
Nullpunkt (zukaufteile.md).

**Aufwachen auf 20 g:** 20 g sind an der 8-kg-Zelle 16,5 µV (vorher 26,4 µV). Die Prüfmessung beim Schlafen läuft mit
640 Hz; nach dem Wecken verwirft die Firmware vier Wandlungen (S. 13) und vergleicht einen Wert mit dem Gewicht beim
Einschlafen. Das Rauschen bei 640 Hz nennt das Datenblatt nicht. Wächst es wie üblich mit der Wurzel der Datenrate,
sind es 8 × 180 nV = 1,4 µV Spitze-Spitze (Schätzung, **offen**), an der 8-kg-Zelle 1,75 g. 20 g liegen elfmal
darüber: ein Wert reicht, wie bisher. Die Brücke zieht mit 405 bis 415 Ω so viel wie vorher; der mittlere
Schlafstrom bleibt bei 160 bis 230 µA ohne Panel (platine/README.md), unter 0,9 mA. Die Firmware weckt ab
15 g: 20 g minus zweimal das Rauschen bei 640 Hz (1,75 g) und 1,5 g Wanderung des Nullpunkts im Schlaf
(`SCHLAF_WECKEN_G` in `firmware/kern/ablauf.h`). So weckt ein Gegenstand von 20 g sicher.

Verworfen: NAU7802 (0,45 g bei 1 mV/V, enger Gleichtaktbereich mit dem internen LDO), CS1238 (besser als nötig,
teurer; erste Wahl für eine 1-mV/V-Zelle), HX711 (2 µA Power-down, PNP-Regler), HX712 (Daten nur bei 5 V, 100 ms
Einschwingen), TM7711 (keine Driftangaben), ADS1232 (3 bis 4 GPIOs, enger Gleichtaktbereich unter 3,1 V),
ADS1231 (0,30 g bei 1 mV/V), ADS1220 (mehr Rauschen bei Gain 128).

## 2. Drehgeber mit Taster

### Gewählt: Alps EC12D1524403 (C112349), bedrahtet, von Hand gelötet

- 30 Rasten, 15 Impulse, Taster mit 0,5 mm Hub (S. 2).
- Achse aus Kunststoff, Ø 5,975 mm, Abflachung auf 4,475 mm über die oberen 5 mm. Achsende 17,5 mm über der
  Platine (Zeichnung 5, S. 3); die Bestückungsseite liegt 11 mm hinter der Außenfläche der Front.
- A und B mit 100 kΩ hoch und 10 kΩ / 10 nF entprellt (in der Rastlage kann ein Kontakt geschlossen sein: 33 µA
  statt 330 µA bei 10 kΩ). Nennlast der Kontakte 0,5 mA bei 5 V (S. 1).
- Der Taster schaltet das Gerät ein, wird als ENC_SW gelesen und setzt bei langem Druck das Modul zurück
  (Abschnitt 5).

Alternativen: EC11J SMD (C209762, 6,10 $ je Platine bei 2, Achse 24,5 mm hoch), EC11E bedrahtet (C470754, mehr als
doppelt so teuer), EC11E1834403 (ohne Rastung), Mitsumi SIQ-02FVS3 (Daumenrad, kein Knopf).

## 3. Laden, Lastteilung und Akkuschutz (Rückplatine)

### Gewählt: TP4056 (C16581), Power-Mux TPS2116 (C3235557), XB5353A (C80628)

- **Lader TP4056-42-ESOP8**, Preferred. 2,2 kΩ an PROG: 425 bis 575 mA (S. 4). Verlust bei 5,0 V:
  (5,0 − VBAT) × 0,5 A = 1,0 W bei 3,0 V, 0,65 W bei 3,7 V. Ab 145 °C regelt er herunter (S. 5). Die Wärme sitzt
  auf der Rückplatine, weit weg von Wandler und Wiegezelle. Ladezeit siehe `docs/anforderungen.md`.
- **Lastteilung TPS2116**, Power-Mux im Prioritätsbetrieb: VIN1 = VBUS hat Vorrang, VIN2 = Akku. PR1 über
  330 kΩ / 100 kΩ an VBUS, Umschaltpunkt 3,96 bis 4,64 V (VREF 0,92 bis 1,08 V, S. 6). Mit USB speist VBUS das
  Gerät, der Lader sieht nur den Akku und beendet die Ladung richtig. Umschalten ist break-before-make mit
  typisch 6 bis 8 µs (S. 7); der neue Kanal schaltet erst ein, wenn SYS auf seine Spannung gefallen ist (S. 12).
  Mit drei 22-µF-Kondensatoren auf der Rückplatine und 64 µF Nennwert an SYS der Hauptplatine (zusammen etwa
  79 µF bei 4 V) sinkt SYS beim Abziehen höchstens auf min(VBAT; 3,69 V), beim Anstecken um höchstens 0,27 V unter
  VBAT (1,33 A mit Lautsprecher, doppelte typische Umschaltzeit). Ruhestrom aus dem Akku 1,35 µA typisch,
  3,7 µA höchstens bis 85 °C (S. 5).
- **Akkuschutz XB5353A**, ein Baustein mit eingebautem MOSFET: Überladung 4,25 bis 4,35 V, Tiefentladung 2,3 bis
  2,5 V, Überstrom 2,1 bis 3,9 A, Ruhestrom 2,8 µA typisch, 6 µA höchstens (S. 3). Die Schutzplatine im Akku
  schaltet früher (4,28 V und 3,0 V); der XB5353A ist die zweite, unabhängige Stufe. Ein Akku mit eigener
  Schutzplatine ist Pflicht, weil nur sie das Kabel zwischen Zelle und Buchse schützt.
- **Laden nach Temperatur:** NTC Murata NCP15XH103F03RC (C77131, 10 kΩ, B 3380 K) am TEMP des TP4056, mit
  6,2 kΩ (4,7 kΩ + 1,5 kΩ, Basic) von VBUS. Laden nur zwischen etwa 3 und 43 °C, im ungünstigsten Fall 0 bis
  45 °C (Schwellen 45 und 80 % von VCC, S. 5 und S. 10 bis 11). Der NTC sitzt neben dem Akku, weit vom Lader.
- **Keine Sicherung:** Überstrom und Kurzschluss schalten XB5353A und Schutzplatine unabhängig ab; eine Polyfuse
  kostete bis 0,12 V am Abwärtswandler bei leerem Akku.

Verworfen:

- Schottkydiode SS210 von VBUS nach SYS und P-FET AO3401A vom Akku (erster Entwurf): Beim Abziehen von USB trug
  zuerst die Body-Diode des P-FET den Strom, SYS fiel um 0,7 bis 1,0 V, unter etwa 4 V Akku setzte der Wächter
  das Modul zurück (PRUEFUNG 2.1). Dazu stieg der Sperrstrom der SS210 bei Wärme auf bis 60 µA.
- LM66100 (C2869734) als Ideal-Diode: schaltet erst nach 27 bis 90 µs ein und überbrückt bis dahin mit seiner
  Body-Diode (bis 1,1 V, S. 5); bei 1,2 A Last reicht das nicht sicher.
- TP4057 (höchstens 500 mA, SOT-23-6 wird heiß), BQ24074 (Power-Path, aber 4,77 $ je Platine bei 2 und dieselbe
  Wärme), ETA6003 (Schaltlader, QFN, zweite Spule), DW01A + FS8205A (zwei Teile statt einem).

## 4. 3,3 V und Analogversorgung (Hauptplatine)

### Gewählt: TLV62569DBV (C141836) für 3,3 V, RT9080-33 (C841192) für den Wandler

- **3,3 V aus dem Abwärtswandler TLV62569** mit 2,2 µH (SWPA4020S, C83423) und 22 µF, Teiler 100 kΩ / 22 kΩ,
  3,327 V. Ein RT9080 reicht für Modul und Display nicht: Modul 375 mA beim Senden, Panel-Logik und Touch bis
  240 mA, LED-Treiber 12 mA ergeben 627 mA Spitze gegen 610 mA Mindest-Strombegrenzung, und bei 230 K/W und
  1,1 V Abfall wären es mehr als 150 K Erwärmung. Der Wandler regelt bis etwa 3,42 V Eingang; darunter läuft er
  mit 100 % Tastgrad.
- **RT9080-33 nur für den Wandler und die Brücke**, aus SYS, Enable an 3,3 V. Er trennt die Stromspitzen des
  Funks von der Messung. Ruhestrom 2 µA typisch, 4 µA höchstens, abgeschaltet 0,1 / 0,5 µA (S. 4).
- **Wächter TLV803EA30** (C5218924) auf EN des Moduls: 3,02 bis 3,14 V, offener Drain, 0,25 µA (Datenblatt
  SLVSES2J S. 6). Der vorher gewählte TLV803S lag mit 2,93 V unter der Mindestversorgung des Moduls von 3,0 V
  (PRUEFUNG 3).

Verworfen: zweimal RT9080 (erster Entwurf, siehe oben), TLV75533 (25 µA Ruhestrom), RT9013-33 (25 µA),
Basic-Regler XC6206, HT7533, AMS1117 (zu wenig Strom oder zu viel Abfall).

## 5. Ein- und Ausschalten, Schlafen

- **Einschalten:** Der Taster des Drehgebers zieht PWR_BTN nach GND. Q2 (AO3401A, Source an SYS) schaltet EN des
  Abwärtswandlers über eine Diode ein. 1 MΩ und 2,2 µF halten EN 2,3 bis 5,2 s, bis die Firmware die Selbsthaltung
  PWR_HOLD (GPIO5) setzt. Zum Ausschalten nimmt sie PWR_HOLD zurück. C5 (100 nF) liegt zwischen Gate und Source
  von Q2: Ein Sprung von SYS beim Einlegen des Akkus oder Anstecken von USB schaltet nicht ein (PRUEFUNG 2.2).
- **USB schaltet ein:** VBUS_DET hebt EN über eine Diode auf etwa 2 V. Mit USB ist 3,3 V immer an; das Gerät kann
  am Kabel geflasht werden und den Ladezustand zeigen. Ohne USB sperrt die Diode.
- **Reset ohne Firmware:** Taster Alps SKRTLAE010 (C110293, seitlich betätigt) auf der Rückplatine hinter einem
  Nadelloch in der Rückwand, 18 mm neben der USB-C-Buchse. Er zieht EN des Moduls über Kabelpin 3 und 470 Ω direkt am Stecker der Hauptplatine auf
  GND, auch wenn die Firmware hängt. Der Drehknopf löst keinen Reset aus. Lage des Stößels in masse.toml
  [rueckplatine].
- **Hintergrundlicht** bleibt aus, solange die Firmware nichts treibt (CTRL mit 300 kΩ intern nach GND).
- **Akkuspannung:** Teiler 1 MΩ / 1 MΩ auf der Rückplatine, Fußpunkt über 2N7002 abschaltbar (GPIO42).
- **Schlafen:** Modul im Tiefschlaf, LP-GPIOs halten Brücke aus und Selbsthaltung an. Die Panel-Logik bleibt
  versorgt und geht über DISP in Standby: Der 10-kΩ-Pull-up an GPIO36 im Modul hängt an VDD33 und triebe sonst bis
  0,27 mA in das stromlose Panel (PRUEFUNG 2.4). Q5 kann die Panel-Logik trotzdem abschalten, mit sanftem Anlauf
  über ein Gate-RC.
- **Messbrücken:** 0-Ω-Widerstände 0805 in den Zuleitungen von Modul (R70), Panel-Logik (R71) und Wandler (R72).
  Auslöten und ein Strommessgerät anlegen, um die Ruheströme am Muster einzeln zu messen.

Die Rechnung der Ströme "Aus" und im Schlaf steht in `platine/README.md`.

## 6. USB-C, ESD, Stecker, Kabel, Testpunkte

- **USB-C** HRO TYPE-C-31-M-12 (C165948) auf der Rückplatine, bündig in der Rückwand. CC1 und CC2 mit je 5,1 kΩ
  nach GND und über 10 kΩ an GPIO50/51, damit die Firmware die Stromangabe des Netzteils lesen kann.
- **ESD** SRV05-4A (C20615829), Preferred, vier Kanäle für D+, D−, CC1, CC2, VCC an VBUS.
- **VBUS erkennen:** Teiler 100 kΩ / 100 kΩ an GPIO6 (LP, weckt).
- **Wiegezelle:** JST S5B-PH-SM4-TB (C265104), liegend an der Unterkante der Hauptplatine, 5 Pins mit Schirm.
- **Akku:** JST B2B-PH-SM4-TB (C160352), stehend auf der Rückplatine, großes + und − im Druck.
- **Flachkabel zwischen den Platinen:** Stecker Kinghelm KH-FPC1.0-H2.0SMT-24P (C5123103) auf beiden Platinen,
  SYS auf vier, GND auf drei Kontakten (0,4 A je Kontakt bei 1,2 A Spitze, Stecker 0,5 A), EN auf Kontakt 3,
  Kabel Molex 0151670419 (Premo-Flex 15167, 24 Leiter, 1,0 mm, 305 mm, Typ A), Zukaufteil bei DigiKey. JLCPCB
  führt diese Reihe nur bis 200 mm; der Weg im Gerät ist ohne Schlaufe 276,5 mm lang (Gehäusemodell).
- **Testpunkte:** Hauptplatine VSYS, 3V3, 3V3A, LED+, GND, TX, RX, EN, BOOT, SCLK, DOUT, E+, GNDA; Rückplatine
  VBUS, VBAT, SYS, GND.

## 7. Modul

**ESP32-S31-WROOM-3-N16R16V** (C55371223), siehe `docs/modul.md`. JLCPCB bestückt es nur in Standard-Bestückung;
alle Pads liegen unter dem 22 × 24 mm großen Modul, von Hand also nur mit Heißluft oder Heizplatte. Bestand am
2026-12-18: 12 Stück.

## 8. Hintergrundlicht

Das Panel (display.md) hat 8 LEDs in Reihe, 40 mA, 22,4 bis 27,2 V.

### Gewählt: TPS61169 (C71045)

- Überspannungsschutz 36 bis 39 V (S. 6), Strombegrenzung 1,2 bis 2,4 A, Abschaltstrom 1 µA typisch, 2 µA
  höchstens, FB-Spannung 188 bis 220 mV (S. 5). RSET 5,1 Ω: 204 mV / 5,1 Ω = 40 mA.
- Spule SWPA4020S4R7MT (C48427), 4,7 µH, Diode SS210, drei 1 µF 50 V X7R 0805 am Ausgang (bei 27 V je etwa 0,4 µF,
  das Datenblatt verlangt 1 bis 10 µF, S. 4).
- Schaltknoten kurz auf der Bestückungsseite, keine 3,3-V-Fläche unter der Spule.

Verworfen: MT9284 (bis 7 LEDs, Abschaltung bei 28 V ohne Mindestwert), SY7200A (10 µA Abschaltstrom).

## 9. Lautsprecher

### Gewählt: MAX98357AETE+T (C910544) mit FUET FS3020MS0820-H4.7-P2.0-L150 (C20613571)

- I2S-Verstärker Klasse D, mono, auf der Hauptplatine neben der Lautsprecherbuchse, aus SYS (2,5 bis 5,5 V).
  19 928 Stück auf Lager, 1,24 $ einzeln, 0,81 $ ab 100 (2026-12-18). Ruhestrom 2,4 mA, abgeschaltet 0,6 µA,
  ohne Takt aber 340 µA (Datenblatt S. 4); abgeschaltet wird deshalb über SD_MODE, das an BAT_MESS_EN hängt.
- Verstärkung 3 dB: 0,4 W an 8 Ω bei 0 dBFS, ohne Begrenzung bis 3,3 V Akku. Kein Ausgangsfilter (Datenblatt
  Fig. 14: 30 cm Kabel ohne Filter unter EN55022B).
- I2S an GPIO56 (BCLK), GPIO57 (LRCLK), GPIO38 (DIN).
- Lautsprecher 8 Ω, 2 W, 90 dB, 30 × 20 × 4,7 mm, 150 mm Litze mit JST-PH-Stecker; Buchse JST PH 2-polig liegend
  (XYECONN, C54582899). LCSC hat 30 Stück, genug für das Muster.

Verworfen: NS4168 (C910588), weniger Bestand, mindestens 3,0 V und 13 mA Ruhestrom.

## Stückliste und Kosten

Die Stücklisten sind `platine/fab/jlcpcb-order/styr-waage-bom.csv` und
`platine/fab/jlcpcb-order-rueck/styr-waage-rueck-bom.csv`; Preise, Gebühren und Summen für 5 und 100 Geräte stehen
in `platine/README.md` und den Prüfdateien `platine/fab/checks*.txt`.

## Offen

- Rauschen des CS1237 bei 40 Hz und 640 Hz und seine Netzunterdrückung: am Muster messen, mit der 8-kg-Zelle.
- Mindestschaltstrom des EC12D-Tasters (Seite 290 des Alps-Katalogs fehlt).
- Wirkungsgrad des TPS61169 bei 24 V und 40 mA.
- Standby-Strom des Panels und Ruheströme der Platine: an den Messbrücken messen.

## Mit der Metallhaube

Für die Variante mit Haube aus Metall ([metallhaube.md](metallhaube.md))
ändert sich an beiden Platinen nichts.

| Bauteil | Mit Metallhaube | Warum |
|---|---|---|
| Modul ESP32-S31-WROOM-3 (C55371223) | bleibt | Die Haube endet 19 mm hinter dem Knick, das nächste Metall ist 17,5 mm von der Antenne (Espressif: 15 mm) |
| Testpunkt TP4 (GND) der Rückplatine | Lötpunkt der Erdungslitze zur Haube | einziger freiliegender GND-Punkt; die Befestigungslöcher sind nicht durchkontaktiert |
| USB-C J1 (C165948) | Schirm darf die Haube berühren | Haube und Schirm liegen beide an GND |
| Reset-Taster SW1 | bleibt | Zunge und Stege sitzen im Resethalter aus PETG |

Nur wenn die Messung am Muster mehr als 6 dB Verlust zeigt: Modul
ESP32-S31-WROOM-3U mit U.FL und externer FPC-Antenne an der linken
Schürze der Front. Dafür braucht die Hauptplatine einen Footprint für
den WROOM-3U nach Datenblatt (Pad 91 ist dort ANT2); Bestand und
LCSC-Nummer sind nicht geprüft.
