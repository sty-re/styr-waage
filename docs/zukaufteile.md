# Zukaufteile der Styr-Waage

Stand 2026-12-18. Gilt für alles, was nicht von JLCPCB kommt. Grundlage ist
das Konzept in `konzept/konzept-druckbar.html`: Wiegeplatte 192 × 174 mm,
Anzeige in 1-g-Schritten, Akku LiPo 103450 mit 2000 mAh.

Zahlen stammen aus Datenblättern oder Händlerseiten. Die Quelle steht dabei.
Was sich nicht belegen ließ, ist als **offen** markiert. Preise mit „netto“
sind ohne Mehrwertsteuer, alle ohne Versand. Die Datenblätter liegen nicht
im Repo. `docs/datenblaetter/LIESMICH.md` nennt jedes mit Quelle.

## Ergebnis

| Teil | Wahl | Quelle 1 | Quelle 2 | Preis 1 / 5 / 100 Stück | Maße |
|---|---|---|---|---|---|
| Wiegezelle | CZL601 / YZC-1B 5 kg (Entscheidung unten); Ersatz in derselben Bauform: Sauter CP 5-3P1, OIML C3 | CZL601: siehe Bezugsquellen | Sauter CP 5-3P1: [kern-waagen.shop](https://kern-waagen.shop/guenstig-kaufen/messzelle-sauter-cp-5-3p1-68982/) 54,00 € netto; Zemic L6D-C3-5kg-0.4B: [Essmann](https://www.essmann-shop.com/en/single-point-load-cell-zemic-l6d-c3-5kg-0.4b/1125049) 56,50 € netto | CZL601 siehe unten; Sauter 54 € / 270 € / offen | 130 × 30 × 22 mm, 4 × M6, Platte bis 250 × 350 mm |
| Akku | PKNERGY LP103450, 2000 mAh, **mit Schutzplatine, Pflicht**, JST-PHR-2 | [Eckstein ZB07009](https://eckstein-shop.de/LiPo-Akku-Lithium-Ion-Polymer-Batterie-37V-2000mAh-mit-JST-PHR-2-Stecker-LP103450-EN): ab 8,75 € brutto | [Amazon.de B0CSSBXFTD](https://www.amazon.de/dp/B0CSSBXFTD) (Uxney): 9,99 € | 8,75 € / 43,75 € / offen | max. 52,5 × 34,5 × 10,3 mm neu |
| Gewindeeinsatz M3 | ruthex RX-M3x5.7 | [ruthex](https://www.ruthex.de/en/products/ruthex-gewindeeinsatz-m3-100-stuck-rx-m3x5-7-messing-gewindebuchsen): 100 Stück ab 8,99 € | [reichelt](https://www.reichelt.com/de/en/shop/product/3d_printing_threaded_inserts_m3x5_7_pack_of_100-332213): 100 Stück 8,99 € | 100 Stück 8,99 € | L 5,7 mm, außen 4,6 mm, Loch 4,0 mm |
| Schraube Gehäuse | ISO 14583 M3 × 8, A2, Torx T10 | [schraubenking](https://www.schraubenking-shop.de/M3-x-8mm-Linsenkopfschrauben-TX-ISO14583-Edelstahl-A2-P004281): 100 Stück 1,89 € | [WEMAG](https://www.wemag.de/de/item/iso-14583-edelstahl-a2-9011313.0330): 100 Stück 3,86 € brutto | 100 Stück 1,89 € | M3 × 8 |
| Schraube Wiegezelle | ISO 10642 M6 × 16, 10.9 (Senkschraube), 4 Stück | siehe Abschnitt Bezugsquellen | | siehe unten | M6 × 16 |
| Füße | 3M Bumpon SJ5744 schwarz, 4 Stück | [Newark](https://www.newark.com/3m/sj-5744-black/bumpon-protective-feet-bumpers/dp/95B2997): 40 Stück 9,56 $ | [eBay](https://www.ebay.com/itm/233202260034): 40 Stück 11,88 $ | Bogen zu 40 Stück | Ø 19,1 × 4,1 mm |
| Lautsprecher | FUET FS3020MS0820-H4.7-P2.0-L150, 8 Ohm, 2 W, Litze 150 mm mit JST-PH-Stecker 2-polig | [LCSC C20613571](https://www.lcsc.com/product-detail/C20613571.html): 1,36 $ | ohne Litze: LCSC C782099, Kabel selbst anlöten | 1,36 $ / 6,80 $ / 0,83 $ je Stück | 30 × 20 × 4,7 mm |
| Filament | Prusament PETG | [prusa3d.com](https://www.prusa3d.com/de/produkt/prusament-petg-prusa-galaxy-black-1kg/): 28,04 € je kg brutto | | | |

## 1 Wiegezelle

### Kurz

Ein billiger 80-mm-Balken (YZC-131, TAL220, Sauter CK 5-0P1) erreicht die
Forderung nach seinen Datenblättern **nicht sicher**. Keines dieser
Datenblätter nennt eine zulässige Plattformgröße oder einen
Eckenlastfehler, und schon Kriechen plus Gesamtfehler liegen bei 20 °C über
±2 g. Über die Temperatur kommen 4 bis 8 g dazu.

Empfohlen ist die **Sauter CP 5-3P1** (130 × 30 × 22 mm, OIML C3, Platte bis
250 × 350 mm) für 54 € netto. Sie hält ±2 g bei 20 °C knapp und ±5 g über
15 bis 35 °C sicher. Zweite Quelle ist die **Zemic L6D-C3-5kg** in derselben
Bauform. Die Sauter hat dieselben Widerstände (409/350 Ω), dieselbe Größe,
dasselbe Lochbild und dieselbe Plattformgröße wie die L6D. Dass es dieselbe
Zelle ist, steht aber nirgends; deshalb rechne ich mit den Werten aus dem
jeweils eigenen Datenblatt und nehme den Eckenlastwert der L6D nur als
Anhalt.

### Datenblattwerte

| | Sauter CP 5-3P1 | Zemic L6D 5 kg C3 | Sauter CK 5-0P1 | TAL220 (HTC) | YZC-131A |
|---|---|---|---|---|---|
| Bauform | Single-Point | Single-Point | Miniatur-Biegebalken | Parallelbalken | Balken |
| Maße mm | 130 × 30 × 22 | 130 × 30 × 22 | 80 × 12,7 × 12,7 | 80 × 12,7 × 12,7 | L × 12,7 × 12,7, L nicht genannt |
| Gewinde | 4 × M6 | 4 × M6-6H durch | 2 × M4 Last, 2 × M5 fest | 2 × M4, 2 × M5 | M5 |
| Kennwert mV/V | 2,0 ± 0,2 | 2,0 ± 0,2 | 1,2 ± 0,15 | 1,0 ± 0,15 | 1,0 ± 0,15 |
| Gesamtfehler %FS | 0,023 | ≤ 0,020 | 0,03 | ± 0,05 | Präzision 0,05 |
| Nichtlinearität %FS | offen | in Gesamtfehler | offen | ± 0,05 | 0,05 |
| Hysterese %FS | offen | in Gesamtfehler | offen | ± 0,05 | 0,03 |
| Kriechen | ≤ 0,0167 %FS in 30 min | ≤ 0,0245 %FS in 30 min | 0,03 %FS in 5 min | ± 0,05 %FS in 3 min | 0,1 %FS in 5 min |
| TK Kennwert %FS/10 K | ≤ 0,0175 | ≤ 0,0175 | 0,05 | 0,05 | 0,05 |
| TK Null %FS/10 K | ≤ 0,02 | ≤ 0,014 | 0,3 | 0,05 | 0,02 |
| Eckenlastfehler | offen | ± 0,002 % der Last je cm | offen | offen | offen |
| Platte max. | 250 × 350 mm | 250 × 350 mm | offen | offen | offen |
| Sichere Überlast | 150 % | 120 % | 150 % | 120 % | 120 % |
| Bruchlast | 300 % | 150 % | 300 % | 150 % | 150 % |
| Durchbiegung bei Nennlast | offen | 0,6 bis 0,7 mm (5 bis 15 kg) | offen | offen | offen |
| Brücke ein/aus Ω | 409 ± 6 / 350 ± 3 | 406 ± 6 / 350 ± 3 | 1055 ± 10 / 1000 ± 10 | 1000 ± 15 / 1000 ± 10 | 1000 ± 50 / 1000 ± 50 |
| Speisung | 5 bis 12 V | 5 bis 12 V, max. 18 V | 5 bis 9 V | 5 bis 10 V | 5 V |
| Kabel | 0,4 m | 0,40 m ± 0,035 m, Ø 3,8 mm, geschirmt | 0,25 m | 220 mm | 210 mm |
| Adern | rot E+, schwarz E−, grün S+, weiß S− | rot E+, schwarz E−, grün S+, weiß S− | rot E+, schwarz E−, grün S+, weiß S− | rot E+, schwarz E−, grün S+, weiß S− | im Datenblatt nicht genannt |
| Datenblatt | `Sauter-CP-5-3P1.pdf` | `Zemic-L6D.pdf` | `Sauter-CK-5-0P1.pdf` | `TAL220-M4M5-SparkFun.pdf` | `YZC-131A-Caldas.pdf` |

Die Zemic L6D-R1 ist die Fassung mit 1000 Ω (Eingang 1065 ± 15 Ω). Ihr
Datenblatt nennt weder Kriechen noch Temperaturgang, und die Adern sind
anders belegt (rot E+, blau S+, weiß E−, grün S−). Sie spart Strom, ist aber
schlechter belegt (`Zemic-L6D-R1.pdf`).

Der TAL220B von SparkFun ist nur 55 mm lang, ebenso die Phidgets CZL635.
Beide passen nicht zum 80-mm-Maß im Konzept.

### Lochbild und Einbaurichtung

**Zemic L6D** (Zeichnung Seite 3 im Datenblatt): je Ende zwei Löcher M6-6H
durchgehend, 15 mm auseinander quer zur Zelle, mittig auf der Breite von
30 mm. Lochmitte 12 mm vom Ende, die beiden Lochpaare 106 mm auseinander.
Die Befestigungsblöcke an den Enden sind je 25 mm lang, dazwischen liegt der
Messteil. Das Kabel kommt am festen Ende heraus. Der Pfeil sitzt am anderen
Ende und zeigt nach unten in Lastrichtung. Das feste Ende wird von unten mit
dem Boden verschraubt, das Lastende von oben mit dem Träger der Platte.
Die Sauter CP 5-3P1 hat laut Datenblatt ebenfalls je 2 × M6 für Kraftein-
und -ausleitung; eine Zeichnung mit Abständen fehlt dort, also vor dem
Konstruieren an der gelieferten Zelle nachmessen.

**TAL220** (zum Vergleich): Löcher 5 mm und 20 mm vom Ende. Kraftseite 2 × M4,
Kabelseite 2 × M5. Die Sauter CK 5-0P1 nennt es genauso: Krafteinleitung
2 × M4, Kraftausleitung 2 × M5.

Interface beschreibt den Einbau so: festes Ende steif mit dem Unterbau
verschrauben, die Plattform berührt nur das Lastende, um den Messteil herum
und darunter Platz lassen, Auflageflächen eben auf 0,012 mm
([Interface](https://www.interfaceforce.com/single-point-load-cells-101/)).
Für gedruckte Teile heißt das: zwischen Zelle und Druckteil je eine
Aluminiumplatte. 6 Nm Anzugsmoment (Zemic, unter 30 kg) hält PETG unter dem
Schraubenkopf nicht dauerhaft. Das ist meine Folgerung, keine Herstellerangabe.

**Schrauben laut Datenblatt:** M6, Festigkeitsklasse 8.8, geölt, 6 Nm
(Zemic). Die Löcher gehen durch die 22 mm hohe Zelle. Die Schraube soll im
Block enden und nicht auf der anderen Seite herausstehen. Mit 4 mm
Aluminiumplatte passt etwa M6 × 16 (12 mm Einschraubtiefe). Das ist meine
Rechnung; die Mindesteinschraubtiefe nennt das Datenblatt nicht. Gebaut wird
mit ISO 10642 M6 × 16, 10.9 (Senkschraube, bündig in der Aluplatte), also
fester als die verlangte 8.8.

### Rechnung: Fehler bei 20 °C, 5 kg

1 %FS bei 5 kg sind 50 g.

| | Gesamtfehler | Kriechen | Summe | Wurzel aus Quadratsumme |
|---|---|---|---|---|
| Sauter CP 5-3P1 | 0,023 % → 1,2 g | 0,0167 % → 0,8 g | 2,0 g | 1,4 g |
| Zemic L6D C3 | 0,020 % → 1,0 g | 0,0245 % → 1,2 g | 2,2 g | 1,6 g |
| Sauter CK 5-0P1 | 0,03 % → 1,5 g | 0,03 % → 1,5 g (nach 5 min) | 3,0 g | 2,1 g |
| TAL220 (HTC) | 0,05 % → 2,5 g | 0,05 % → 2,5 g (nach 3 min) | 5,0 g | 3,5 g |
| YZC-131A | 0,05 % → 2,5 g | 0,1 % → 5,0 g (nach 5 min) | 7,5 g | 5,6 g |

Kriechen zählt, wenn eine Last länger liegt, etwa beim Einwiegen in eine
Schüssel. Eine Mehrpunkt-Kalibrierung nimmt einen Teil der Nichtlinearität
heraus, Hysterese und Kriechen nicht.

### Rechnung: Temperatur 15 bis 35 °C, 5 kg

Angenommen wird Kalibrieren bei 20 °C. Dann ist die größte Abweichung 15 K
bei 35 °C. Fehler = 5000 g × TK × 1,5.

| | TK Kennwert | TK Null | Summe ohne Tara | nur Kennwert (mit Tara) |
|---|---|---|---|---|
| Sauter CP 5-3P1 | 1,3 g | 1,5 g | 2,8 g | 1,3 g |
| Zemic L6D C3 | 1,3 g | 1,1 g | 2,4 g | 1,3 g |
| Sauter CK 5-0P1 | 3,8 g | 22,5 g | 26,3 g | 3,8 g |
| TAL220 (HTC) | 3,8 g | 3,8 g | 7,5 g | 3,8 g |
| YZC-131A | 3,8 g | 1,5 g | 5,3 g | 3,8 g |

Tara oder Nullnachführung beim Einschalten nimmt den Nullfehler heraus, den
Kennwertfehler nicht. Wird bei 25 °C kalibriert, sind es nur 10 K und alle
Werte zwei Drittel davon.

**Gesamt über die Temperatur** (mit Tara, Kennwert-TK plus Summe bei 20 °C):
CP 5-3P1 3,3 g, CK 5-0P1 6,8 g, TAL220 8,8 g. Die Grenze von ±5 g hält nur
die Single-Point-Zelle sicher, auch ohne Tara (4,8 g).

### Rechnung: Eckenlast, 1 kg, 60 mm neben der Mitte

Zemic L6D: ± 0,002 % der Last je cm.
1000 g × 0,00002 × 6 cm = **0,12 g**.

Für die Sauter CP 5-3P1 und alle 80-mm-Balken nennt kein Datenblatt einen
Eckenlastfehler. Das bleibt **offen** und ist am Muster zu messen. Zum
Vergleich, ohne Übertrag auf die Balken: Die kleine Tedea 1004 (bis 3 kg,
Platte bis 200 × 200 mm) gibt 0,0033 % je cm an, das wären 0,2 g
([Datenblatt bei RS](https://docs.rs-online.com/1a3c/0900766b8010f46a.pdf)).

### Plattformgröße

Die Platte ist 192 × 174 mm, ihre Ecke liegt 130 mm von der Mitte. Die
L6D und die CP 5-3P1 sind für 250 × 350 mm ausgelegt, das reicht mit
Reserve. Vergleichbare kleine Zellen anderer Hersteller sind kleiner
freigegeben: Bosche H08A (1 bis 5 kg) 120 × 120 mm
([Bosche](https://www.bosche.eu/en/p/miniature-load-cell-h08a/100-300-50-07)),
Bosche H03A und Tedea 1004 (bis 3 kg) 200 × 200 mm. Interface schreibt, dass
eine zu große Platte den Hebelarm über die Kompensation hinaus verlängert,
mit Eckenlastfehlern und Gefahr bleibender Verformung.

### Nennlast und Vorlast

Platte und Träger wiegen laut Slicer zusammen etwa 340 g. Eine 5-kg-Zelle
zeigt damit netto bis etwa 4,66 kg innerhalb ihrer Nennlast. Darüber ist sie bis 150 % sicher, aber die
Genauigkeit gilt nur bis Nennlast. Soll die Waage volle 5,0 kg netto zeigen,
passt die **Sauter CP 6-3P1** zum selben Preis (54 € netto, gleiche Datenblattwerte in %FS, `Sauter-CP-6-3P1.pdf`,
[kern-waagen.shop](https://kern-waagen.shop/shop/waagen/zubehoer/messzellen/waegezellen)).
Alle Fehler in Gramm steigen dann um den Faktor 1,2; die CP 6-3P1 hält
±5 g über die Temperatur weiter (4,0 g mit Tara), bei 20 °C wird es mit
2,4 g knapp über ±2 g. Das ist eine Produktentscheidung.

### Für die Platine

- Signal bei 3,3 V Speisung: CP 5-3P1 2 mV/V → 6,6 mV bei 5 kg, 1,32 µV je
  Gramm. Bei den 1-mV/V-Balken wäre es die Hälfte.
- Strom der Brücke bei 3,3 V: 409 Ω → 8,1 mA. Die Speisung der Brücke sollte
  im Ruhezustand abschaltbar sein. Ob der LDO des NAU7802 diesen Strom
  liefert, ist auf der Platinenseite zu prüfen.

### Weitere Quellen und Preise

| Teil | Händler | Preis |
|---|---|---|
| Sauter CK 5-0P1, 80 mm | [kern-waagen.shop](https://kern-waagen.shop/guenstig-kaufen/messzelle-sauter-ck-5-0p1-69044/) | 29,70 € netto |
| BCM Sensor 100200, 80 mm | [voelkner](https://www.voelkner.de/products/751132/BCM-Sensor-100200-Waegezelle-1-St.-5kg-max-L-x-B-x-H-80-x-12.7-x-12.7mm.html) | 49,03 € (Suchergebnis), ab 10 Stück 47,06 € |
| Uxcell 5 kg, 80 mm | [Harfington](https://www.harfington.com/products/p-1071794) | 9,15 $ |
| TAL220 10 kg, 80 mm | [SparkFun SEN-13329](https://www.sparkfun.com/load-cell-10kg-straight-bar-tal220.html) | 12,95 $ / ab 25: 12,30 $ / ab 100: 11,66 $ |
| TAL220B 5 kg, 55 mm | [SparkFun SEN-14729](https://www.sparkfun.com/load-cell-5kg-straight-bar-tal220b.html) | 15,50 $ / ab 25: 14,73 $ / ab 100: 13,95 $ |
| Zemic L6D 5 kg, 10 Stück | [eBay](https://www.ebay.com/itm/185056751212) | 349 $ für 10 |
| YZC-131 bei AliExpress und LCSC | | offen: AliExpress war nicht abrufbar, bei LCSC kein Treffer |

## 2 Akku

**Nur ein Akku mit eigener Schutzplatine ist zulässig (Pflicht).** Der
XB5353A auf der Rückplatine schützt nicht das Kabel zwischen Zelle und
Buchse; das tut nur die Schutzplatine an der Zelle (platine/README.md,
Schutz des Akkus).

### Gewählt: PKNERGY LP103450 bei Eckstein

Datenblatt: `LiPo-LP103450-Eckstein-ZB07009.pdf`
([Quelle](https://ecksteinimg.de/Datasheet/PKENERGY/Datasheet/ZB07009.pdf)).

- Kapazität typisch 2000 mAh, mindestens 1900 mAh.
- Laden auf 4,2 V, Entladeschluss 3,0 V. Standardladung 0,2 C.
  Eckstein nennt 1,5 A als größten Lade- und Entladestrom.
- Maße laut Zeichnung: höchstens 52,5 × 34,5 × 10,3 mm, gemessen neu.
  Kabel 100 ± 3 mm, UL1007 AWG 26.
- Schutzplatine: S-8261DAA-M6T1U mit Doppel-MOSFET 8205. Überladung ab
  4,28 ± 0,025 V, Tiefentladung ab 3,0 ± 0,05 V, Überstrom 1 bis 3 A,
  Eigenverbrauch höchstens 8 µA.
- Lebensdauer: 300 Zyklen bis 80 %.

Preis: ab 8,75 € brutto je Stück. Eine Staffel steht nicht auf der Seite,
der Preis für 100 Stück ist offen.

### Zweite Quelle: Amazon.de, Uxney

[B0CSSBXFTD](https://www.amazon.de/dp/B0CSSBXFTD), 9,99 €. Laut Angebot
103450, 2000 mAh, Stecker 2P mit 2,0 mm Raster, Kabel 5 cm, Schutz gegen
Überladung, Tiefentladung und Überstrom. Abschaltspannungen und Polung nennt
das Angebot nicht, ein Datenblatt gibt es nicht. Beides **offen**. Gleiches
gilt für [Hosifiy B0D7WGSF43](https://www.amazon.de/dp/B0D7WGSF43) (9,99 €,
50 × 34 × 10 mm, 34 g).

### Dicke nach Alterung

Das Datenblatt nennt nur die Dicke im Neuzustand (10,3 mm). Renata schreibt
in seinen LiPo-Richtlinien, dass die Dicke zwischen Laden und Entladen um 3
bis 5 % schwankt und nach 300 Zyklen um bis zu 7 % wächst
([Renata](https://www.renata.com/en/downloadfile/renata-rechargeable-lipo-guidelines/?fileid=f871fff174d88fe997723e20ed),
PDF ließ sich nicht laden, Wert aus der Suchvorschau). Das ergibt 11,0 mm.
Ein Zellhersteller empfiehlt, das Fach auf mindestens 112 % auszulegen
([GEB](https://www.geblipo.com/polymer-batteries-powering-the-future/)), also
11,5 mm. Fach deshalb 11,5 × 36 × 54 mm, ohne Druck auf den Akku.

### Polung des Steckers

Die Polung von JST PH ist nicht genormt.

- SparkFun und Adafruit: Pin 1 = Plus (rot), Pin 2 = Minus (schwarz)
  ([SparkFun](https://learn.sparkfun.com/tutorials/single-cell-lipo-battery-care/jst-ph-connectors)).
  Mit Blick auf die Steckseite des Kabelsteckers, Rastnase oben, liegt rot
  rechts ([DigiKey-Forum](https://forum.digikey.com/t/polarity-standard-for-jst-ph-connectors-on-lipo-batteries/64548)).
- Viele chinesische Händler belegen andersherum
  ([Hackaday](https://hackaday.com/2022/10/03/lithium-ion-batteries-are-easy-to-find/)).
- PKNERGY/Eckstein: Die Zeichnung schreibt „JST-PHR-2P Reverse Plug“. Welcher
  Pin rot ist, lässt sich aus der Zeichnung nicht sicher ablesen. **Offen.**
- Uxney und Hosifiy: keine Angabe. **Offen.**

Empfehlung: Die Platine nach SparkFun belegen (Pin 1 = Plus) und Plus und
Minus auf den Bestückungsdruck schreiben. Jede Lieferung vor dem Einstecken
mit dem Messgerät prüfen. Ist sie andersherum, lassen sich die Kontakte im
Gehäuse tauschen
([DigiKey](https://www.digikey.com/en/maker/blogs/2025/reversing-the-polarity-on-lipo-battery-jst-connectors)).

### Alternative 18650 im Halter

Keystone 1042 für eine 18650-Zelle, SMD: Körper 77,05 mm lang, mit Lötfahnen
86 mm, 20,65 mm breit, 14,86 mm hoch
([Future](https://www.futureelectronics.com/p/electromechanical--battery-holders-accessories/1042p-keystone-6068466),
[Conrad](https://www.conrad.com/en/p/keystone-electronics-1042-battery-tray-1x-18650-smd-l-x-w-x-h-86-x-20-65-x-14-86-mm-651326.html)).

- Für: Zelle tauschbar, keine Steckerpolung, kein Fach für das Aufblähen.
- Gegen: Der Halter ist länger als die Platine (76 mm) und braucht ein
  eigenes Teil mit Kabel. Er baut etwa doppelt so hoch wie der 10-mm-Akku.
  Zellen für Halter haben meist keine eigene Schutzplatine; dann schützt nur
  DW01A mit FS8205A auf der Platine.

Für dieses Gerät bleibt der LiPo 103450 die bessere Wahl, weil er flach
unter die Wiegeplatte passt.

## 3 Kleinteile

### Gewindeeinsätze M3

ruthex RX-M3x5.7: Länge 5,7 mm, außen 4,6 mm, Loch 4,0 mm, Wand mindestens
1,6 mm, Sackloch mindestens 6,7 mm tief (Länge plus 1 mm). Händler empfehlen
4,0 bis 4,2 mm; am besten einen Prüfklotz mit 4,0, 4,1 und 4,2 mm drucken
([Ratgeber mit ruthex-Tabelle](https://3d-drucker-lotse.de/ratgeber/nachbearbeitung/gewindeeinsaetze-einschmelzen)).
Das gilt für PLA und PETG gleich; eine eigene Angabe je Werkstoff hat ruthex
nicht veröffentlicht. Für flache Wände gibt es die kurze Form RX-M3Sx4.0
(4 mm lang, Loch 4 mm, Sackloch mindestens 5 mm).

### Schrauben

- Gehäuse, Platine, Display: eine Sorte, ISO 14583 M3 × 8, A2, Torx T10.
  100 Stück 1,89 € bei schraubenking.
- Wiegezelle: 4 × ISO 10642 M6 × 16, 10.9, Senkschrauben bündig in den
  4 mm Aluplatten (gehaeuse/README.md). Preis nicht ermittelt.
- Überlastanschlag: eine Madenschraube ISO 4026 M3 × 6 mit Polyamid-Klemmteil, von
  unten im Boden verstellbar, siehe Abschnitt 4.

### Füße

3M Bumpon SJ5744, schwarz, zylindrisch mit flacher Oberseite, Ø 19,1 mm,
4,1 mm hoch, ± 0,5 mm (`3M-Bumpon-SJ5000-TDS.pdf`). Polyurethan,
Kleber Naturkautschuk. Einsatz bis 66 °C. 5 % Spülmittel in Wasser: kein
sichtbarer Einfluss. 3M warnt, dass Hitze und Feuchte zugleich das
Polyurethan weich machen können. Die Füße kommen nicht in die Spülmaschine,
nur das Abwischen zählt. Klebefläche vorher mit Isopropanol reinigen.
Ob der Kleber auf PETG hält, nennt 3M nicht (geprüft sind PP, PS, ABS, Stahl,
Aluminium); besser eine flache Senkung von 0,5 mm in den Boden drucken.
Lebensmittelkontakt ist für diese Füße nicht angegeben, sie berühren aber
nur die Arbeitsplatte.

### Spalt um die Wiegeplatte

Im Konzept sitzt die Platte über dem Gehäusedeckel. Ins Gehäuse führt nur
die Öffnung von 36 mm um den Pfosten des Trägers (26 mm).

Käufliche Küchenwaagen mit flacher Oberseite nutzen meist vier kleine Zellen
in den Füßen ([Galoce](https://www.galoce.com/Solutions/Load-Cell-for-Kitchen-scale)).
Dann ist das ganze Oberteil die Platte und es gibt keinen offenen Spalt.
Waagen mit abnehmbarem Teil legen eine Schüssel auf, etwa SilverCrest
HG09439B mit spülmaschinenfester Schüssel
([Anleitung](https://manuals.plus/de/silvercrest/hg09439b-digital-kitchen-scales-manual))
oder Smeg KSC01 ([Smeg](https://www.smeg.com/ch-de/produkt/KSC01BLMWW)). Wie
diese Geräte den Spalt innen abdichten, war nicht zu belegen. **Offen.**

Eine berührende Dichtung (Lippe, Schaum) ist ein Kraftnebenschluss und
verfälscht das Gewicht. Bosche fordert, Kraftnebenschlüsse zu vermeiden
(`Bosche-Auswahlhilfe-Waegezellen.pdf`), Interface, dass die Plattform nur
das Lastende berührt. Vorschlag deshalb ohne Berührung:

- Labyrinth: ein Kragen auf dem Deckel um die Öffnung und eine Schürze unter
  der Platte, die darübergreift. Spalt rundum mindestens 1,5 mm.
- Tropfkante am Plattenrand, Deckel fällt von der Öffnung weg nach außen ab.

Diese Maße sind mein Vorschlag, nicht belegt, und am Muster zu prüfen.

### Filament

| | PLA | PETG | ASA |
|---|---|---|---|
| Wärmeformbeständigkeit HDT 0,45 MPa | 55 °C | 68 °C | 93 °C |
| Prusament, Preis | 28,04 € je kg | 28,04 € je kg | 26,34 € je 850 g, also 30,99 € je kg |
| Druck | einfach | einfach | geschlossener Drucker nötig, Styroldämpfe |
| Lebensmittel | | „kann als lebensmittelecht gelten“, Prusa rät trotzdem ab | keine Aussage |

Quellen: Prusament-Datenblätter (`Prusament-*-TDS.pdf`), Prusa-Wissensseiten zu
[PETG](https://help.prusa3d.com/article/petg_2059) und
[ASA](https://help.prusa3d.com/article/asa_1809), Preise brutto von
[prusa3d.com](https://www.prusa3d.com/de/produkt/prusament-petg-prusa-galaxy-black-1kg/).

- **Neben dem Herd:** PLA fällt mit 55 °C weg. Welche Temperatur das Gehäuse
  neben dem Herd erreicht, ist nicht gemessen. **Offen.**
- **Spülmaschine:** Programme laufen mit etwa 40 bis 70 °C
  ([Omnitechs](https://omnitechs.nl/en/knowledge-base/pla-and-petg-in-water-and-dishwasher)),
  die Trocknung mit Hitze erreicht 70 bis 80 °C
  ([Filamentspecs](https://filamentspecs.com/is-filament-dishwasher-safe/)).
  PETG mit 68 °C ist damit nicht sicher spülmaschinenfest; weder Prusa noch
  Bambu Lab noch UltiMaker nennen es so. ASA liegt mit 93 °C darüber.
- **Lebensmittelkontakt:** Prusa schreibt, PETG könne als lebensmittelecht
  gelten, empfiehlt aber kein Filament für Teile mit Lebensmittelkontakt,
  weil in den Rillen zwischen den Schichten Keime wachsen. Eine Erklärung
  nach EU 10/2011 für Prusament war nicht zu finden. **Offen.**

Empfehlung: Gehäuse, Boden, Front und Träger aus PETG. Die Platte ebenfalls
aus PETG und von Hand spülen, Lebensmittel in eine Schüssel oder auf
Backpapier. Soll die Platte in die Spülmaschine, eine Platte aus ASA drucken
und vorher einige Spülgänge testen. Das ist eine Produktentscheidung.

## 4 Überlast, Transport, abnehmbare Platte

### Was die Quellen sagen

- **Überlastanschlag:** Bosche empfiehlt, die Durchbiegung mit einem
  mechanischen Anschlag zu begrenzen
  ([H10A](https://www.bosche.eu/en/p/single-point-load-cell-h10a/100-300-10-05)).
  Schon kurze Überlast beschädigt die Zelle dauerhaft
  (`Bosche-Auswahlhilfe-Waegezellen.pdf`).
- Interface baut in kleine Single-Point-Zellen eine werkseitig eingestellte
  Anschlagschraube unter dem Lastende, bei größeren Anschlagschrauben im
  Boden unter den vier Ecken der Platte
  ([Interface](https://www.interfaceforce.com/single-point-load-cells-101/)).
- Ein Patent für Waagen mit einer Single-Point-Zelle nutzt mehrere
  einstellbare Anschläge am Rand der Platte; die Plattenhalterung kippt bei
  zu großer Verdrehung, damit die Last auf die Anschläge geht
  ([US 4574898](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/4574898)).
- Weil die Zelle sich kaum bewegt, müssen die Anschläge sehr eng sitzen
  ([US 4058179](https://image-ppubs.uspto.gov/dirsearch-public/print/downloadPdf/4058179)).
  Mit üblichen Fertigungstoleranzen ist ein fester Spalt unter 0,13 mm nicht
  verlässlich (Interface).
- Küchenwaagen zeigen Überlast an, etwa „Err“ über 5 kg bei ETA Dori
  ([Anleitung](https://d.otto.de/files/731e476a-e636-50a4-ba79-c9b33ae281a7.pdf)).
- **Transportschutz:** Für Küchenwaagen war keine Quelle zu finden. **Offen.**

### Folgerung für die Styr-Waage

- **Anschlag nach unten:** Die L6D biegt bei 5 kg 0,6 bis 0,7 mm durch. Bei
  120 % (sichere Überlast der L6D) sind das 0,72 bis 0,84 mm. Für die Sauter
  CP 5-3P1 ist die Durchbiegung nicht angegeben, ihre sichere Überlast ist
  150 %. Ein gedruckter fester Spalt hält das nicht: FDM-Drucker schaffen in
  XY etwa ± 0,2 mm
  ([get3dprints](https://www.get3dprints.com/guides/3d-printing-tolerances-and-accuracy)).
  Deshalb eine Madenschraube ISO 4026 M3 × 6 mit Polyamid-Klemmteil in einem
  Gewindeeinsatz im Boden, unter dem Lastende der Zelle; das Klemmteil hält
  die Einstellung (gehaeuse/README.md). Einstellen mit Gewichten: Bei Nennlast plus
  Platte muss Luft bleiben, bei etwa 120 % muss die Schraube tragen.
- **Anschläge an den Ecken:** Gegen einen Schlag auf die Plattenecke. Spalt
  erst am Muster festlegen, weil sich die gedruckte Platte selbst biegt.
  Sie dürfen beim Wiegen nie berühren.
- **Seite und Verdrehen:** Interface warnt vor Verdrehen um die
  Hochachse und vor Querkräften. Ein unrunder Pfosten (etwa quadratisch) in
  der Deckelöffnung begrenzt beides, wenn der Spalt dort kleiner ist als
  überall sonst. Vorschlag 1,0 bis 1,5 mm, am Muster prüfen.
- **Nach oben:** Die Platte steckt nur und geht beim Anheben ab. Der Träger
  bleibt an der Zelle. Damit kann niemand die Zelle über die Platte nach
  oben überlasten.
- **Transport:** Mit den Anschlägen unten, seitlich und gegen Verdrehen ist
  die Zelle gegen Stöße gesichert. Eine eigene Transportsicherung ist nicht
  nötig, solange die Anschläge stimmen. Das ist meine Einschätzung.

### Spaltmaße bei gedruckten Teilen

- Gleitpassung: 0,2 bis 0,3 mm je Seite, also 0,4 bis 0,6 mm auf den
  Durchmesser
  ([PrintPal](https://printpal.io/docs/3d-printing-design-guide),
  [Mandarin3D](https://mandarin3d.com/blog/3d-printing-tolerances-clearance-for-every-fit),
  [Fabrishare](https://fabrishare.com/en/3d-printing-tolerances/)).
  Für ASA 0,25 bis 0,35 mm
  ([Sovol](https://www.sovol3d.com/blogs/news/fdm-3d-printing-tolerances-clearances-how-to-design-parts-that-fit)).
- Gedruckte Löcher fallen zu klein aus; Mandarin3D rät, sie 0,2 mm größer
  anzulegen.
- Für die Platte auf dem Träger heißt das: Eine zylindrische Steckpassung
  mit 0,2 mm Spiel wackelt. Besser ein Kegelsitz, der sich unter dem
  Gewicht der Platte selbst mittig setzt. Das ist mein Vorschlag.

## 5 Lautsprecher

FUET FS3020MS0820-H4.7-P2.0-L150 (LCSC C20613571): 8 Ohm, 2 W, 90 dB,
rechteckig 30 × 20 × 4,7 mm, 150 mm Litze mit JST-PH-Stecker 2-polig. Er
steckt an J6 der Hauptplatine. LCSC hatte am 2026-12-18 30 Stück auf Lager,
1,36 $ einzeln, 0,83 $ ab 100 (platine/README.md, Kosten); für 100 Geräte
reicht das nicht. Ersatz ist die Ausführung ohne Litze (C782099) mit einem
eigenen Kabel.

Der Akku und der Lautsprecher haben beide einen JST-PH-Stecker 2-polig.
Der Lautsprecher gehört an J6 der Hauptplatine, der Akku an J2 der
Rückplatine; nie vertauschen.

## Entscheidung zur Wiegezelle (2026-12-18)

Gebaut wird für die Bauform 130 × 30 × 22 mm mit 4 × M6. In diese Bauform
passen zwei Preisklassen, ohne dass sich am Gehäuse etwas ändert:

| | CZL601 / YZC-1B, 5 kg | Sauter CP 5-3P1 oder Zemic L6D-C3 |
|---|---|---|
| Preis | etwa 6,60 $ einzeln (AliExpress), 3 bis 4,50 $ ab 100 (HLH bei Made-in-China) | 54 € netto |
| Kennwert | 2,0 ± 0,1 mV/V | 2,0 mV/V |
| Gesamtfehler | 0,02 % (C2) oder 0,017 % (C3), also 1,0 g bei 5 kg | C3, 2,0 g bei 5 kg in der Rechnung oben |
| Kriechen in 30 min | unter 0,025 %, also 1,25 g | siehe oben |
| Temperatur, Null und Kennwert | je unter 0,03 % je 10 °C, also 1,5 g je 10 °C | siehe oben |
| Plattform | bis 250 × 350 mm | bis 250 × 350 mm |
| Sichere Überlast | 120 % | 150 % |
| Beleg | Händlerdatenblatt (`CZL601-standardloadcells.pdf`, `CZL-601-D.pdf`), kein Prüfschein | Herstellerdatenblatt, OIML-Klasse |

**Standard ist die CZL601 / YZC-1B.** Nach ihrem Datenblatt erreicht sie
die Forderung (±2 g bei 20 °C, ±5 g über 15 bis 35 °C) bei einem Achtel
des Preises. Die Zahlen stammen von Händlern und sind nicht geprüft.
Deshalb wird die erste Zelle am Testaufbau gemessen (Eckenlast, Kriechen,
Drift), bevor die Platinen bestellt werden. Fällt sie durch, passt die
Sauter CP 5-3P1 in dasselbe Gehäuse.

Folgen für den Bau:

- Der Überlastanschlag wird auf 120 % eingestellt, das ist die Grenze
  der billigeren Zelle.
- Platte und Träger wiegen laut Slicer etwa 340 g. Bei 5000 g netto trägt
  die Zelle 5340 g, also 107 % der Nennlast. Das liegt unter der sicheren
  Überlast von 120 %; die obersten 340 g des Bereichs liegen außerhalb der
  Datenblattgenauigkeit. Die Nennlast bleibt bei 5 kg.
- Der Kennwert ist 2,0 mV/V, doppelt so hoch wie bei den 80-mm-Balken.
  Das halbiert das Rauschen in Gramm gegenüber der Rechnung mit 1 mV/V.
- Das Lochbild wird an der gelieferten Zelle nachgemessen, bevor der
  Boden gedruckt wird. Die Zeichnung der Zemic L6D dient als Ausgang.

## Bezugsquellen (abgefragt 2026-12-18)

Je ein lieferbarer Artikel aus einem deutschen Shop, so wie er an diesem Tag
auf der Händlerseite stand. Preise inklusive Mehrwertsteuer, ohne Versand,
wenn nicht anders angegeben. Wo kein lieferbarer Artikel zu sehen war, steht
**offen**.

| Teil | Händler, Artikel | Preis | Bestand |
|---|---|---|---|
| Gewindeeinsatz ruthex RX-M3Sx4.0 | [igo3D](https://www.igo3d.com/en/ruthex-m3-threaded-insert-short-100-pieces-rx-m3sx40-brass-threaded-bushings-en), SKU ACRT-1001-003 | 100 Stück 8,99 € | sofort verfügbar |
| Senkschraube ISO 10642 M6 × 16, 10.9, verzinkt | [aluxprofil](https://www.aluxprofil.de/senkschraube-innensechskant-m6x16/a3689), Art.-Nr. ISO 10642-M6x16 | 0,11 € je Stück | 100+ auf Lager |
| Madenschraube ISO 4026 M3 × 6 mit Polyamid-Klemmteil | **offen**. Gesehen: [BRW](https://www.brw-tools.de/de-DE/gewindestifte-mit-innensechskant-tuflok-sup-sup-fleck-beschichtet-861426) 861426.0100 (DIN 913 M3 × 6, Tuflok-Nylonfleck, 45H, 100 Stück), Preis und Bestand dort nicht angezeigt; Kipp K0707.203X6 bei [KE](https://www.ke.de/Gewindestifte-mit-Innensechskant-und-Kegelkuppe-DIN-EN-ISO-4026-mit-Gewindesicherung/a72d540e-d661-41e9-9561-b282013347d3), Bestell-Nr. 9200022082 | Kipp 0,71 € netto je Stück | Kipp: auf Anfrage |
| Scheibe ISO 7093-1 M3, 3,2 × 9 × 0,8, A2 | [schraubenbude](https://www.schraubenbude.de/scheiben/grosse-unterlegscheiben-din-9021/grosse-unterlegscheiben-din-9021-a2-edelstahl/grosse-scheiben-din-9021/-iso-7093-a2-edelstahl-m3-32x9x08mm-500-stueck.html), Art.-Nr. 9021100M000032 (DIN 9021 / ISO 7093) | 500 Stück 2,88 € | verfügbar, 2 bis 12 Werktage |
| Scheibenmagnet N42, 10 × 3 mm, vernickelt | [supermagnete](https://www.supermagnete.de/scheibenmagnete-neodym/scheibenmagnet-10mm-3mm_S-10-03-N), S-10-03-N | 10 Stück 5,00 €, Mindestbestellwert 20 € | sofort lieferbar |
| Stahlscheibe 1.4016, 12 × 1 mm | **offen**. Eine fertige Scheibe aus 1.4016 in dieser Größe war in keinem Shop zu finden; Zuschnitt aus 1-mm-Blech 1.4016 nötig. Die Seiten der Zuschnitthändler ließen sich nicht abrufen | | |
| AlMg3-Blech 4 mm | [metallstore24](https://www.metallstore24.de/aluminium-blech-4-mm), Produktnr. 11.10.040Z, Zuschnitt ab 100 × 100 mm; beide Platten (43 × 50 und 26 × 40 mm) werden daraus gesägt | Mindestpreis 4,43 € | sofort verfügbar |
| PE-Schaumband 1,5 mm, einseitig klebend | **offen**. [chem-tec](https://www.chem-tec.de/produkt-kategorie/klebeband-kaufen/klebeband/schaumstoff-einseitig-klebend/) führt einseitiges PE-Schaumband in 1,0 mm (CT-PE-1326) und 2,0 mm (CT-PE-2462.20), 1,5 mm nur auf Anfrage; Preise nicht angezeigt | | |
| Kabelbinder 2,5 × 100 mm, schwarz | [reichelt](https://www.reichelt.com/de/en/shop/product/cable_tie_100_x_2_5_mm_packaging_unit_100_black-361852), IMT46402 (Schneider Electric) | 100 Stück 1,00 € | lieferbar in 3 bis 5 Werktagen |
| Drehgeber Alps EC12D1524403 | [DigiKey](https://www.digikey.de/de/products/detail/alps-alpine/EC12D1524403/19529174), 4809-EC12D1524403-ND | 1,72 € netto (2,05 € brutto), ab 10 Stück 1,384 € netto | 1 255 auf Lager |
| Wiegezelle CZL601, 5 kg | **offen**. Kein deutscher Shop mit eigener Artikelnummer für 5 kg gefunden. [Tinkerforge](https://shop.tinkerforge.com/de/load-cell-100kg-czl601.html) führt die CZL601 nur in 20 und 100 kg (100 kg: SKU 6195, 13,98 €, auf Lager), in 5 kg nur die kleinere CZL635. Hersteller [HLH bei Made-in-China](https://hlhsensor.en.made-in-china.com/product/CXJxgnulabkh/China-Single-Point-Load-Cell-CZL601-.html): CZL601, 3 bis 120 kg, 3,50 $ ab 100 Stück | | |

Zum Drehgeber: JLCPCB lötet ihn nicht (bedrahtet, von Hand gelötet), er kommt
deshalb von DigiKey. DigiKey gibt "Integrierter Schalter: Nein" an; die
Produktseite von Alps nennt einen Push-on-Schalter (einpolig, 3 N), den die
Platine zum Einschalten nutzt. Der Eintrag bei DigiKey ist falsch.

## Offen

- Eckenlastfehler der CP 5-3P1 und der 80-mm-Balken: am Muster messen.
- Durchbiegung der CP 5-3P1: am Muster messen.
- Lochabstände der CP 5-3P1: am Muster messen, keine Zeichnung im Datenblatt.
- Preise für 100 Wiegezellen: Anfrage bei Kern oder Zemic Europe.
- Polung der Akkus von PKNERGY und Uxney: bei Lieferung messen.
- Preis für 100 Akkus.
- Preise AliExpress und LCSC für YZC-131.
- Temperatur am Gehäuse neben dem Herd.
- Lebensmittelrecht für das Filament der Platte.
- Wie käufliche Waagen den Spalt innen abdichten, und ob sie einen
  Transportschutz haben.
- Entscheidung 5 kg oder 6 kg Nennlast der Zelle.
- Entscheidung Platte aus PETG mit Handwäsche oder ASA für die Spülmaschine.
