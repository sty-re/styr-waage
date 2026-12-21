# Platinen der Styr-Waage bestellen

Bestelldateien und Kosten der beiden Platinen. Aufbau, Pinbelegung und Bauteile stehen in [README.md](README.md).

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
