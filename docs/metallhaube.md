# Metallhaube

Stand 2026-12-21. Eine Variante der Haube (im Gehäusemodell das Teil
`gehaeuse`: Deck, Seitenwände, Rückwand) aus Metall, im
Laserschmelzen gedruckt. Die gedruckte PETG-Haube bleibt der Standard.
Nichts davon ist gebaut oder bestellt. Modell und Prüfungen stehen in
`gehaeuse/metallhaube.py` und `gehaeuse/metallpruefung.py`, die Maße im
Abschnitt `[metallhaube]` von `masse.toml`.

![Metallhaube mit Aluplatte](../renderings/bilder/metall-studio-dreiviertel-alu.png)

## Empfehlung

**Laserschmelzen (SLM) in Edelstahl 316L bei JLC3DP, glasperlgestrahlt
und passiviert.** Etwa 152 $ je Haube für den Druck, gerechnet aus dem
veröffentlichten Grammpreis und dem Druckmodell (725 g); ein Angebot
gibt es erst nach dem Hochladen. Dazu kommen das Fräsen der Passflächen
und das Gewindeschneiden, dafür gibt es noch keinen Preis.

- **Preis:** JLC3DP nennt als einziger Anbieter einen Grammpreis für
  Metall, 0,21 $/g für SLM 316L. Damit ist 316L nicht teurer als
  Aluminium, obwohl die Haube dreimal so schwer wird.
- **Oberfläche:** Gestrahlter und passivierter 316L ist schon die
  fertige Sichtfläche: matt, rostfrei, unempfindlich gegen Essig, Salz
  und Spülmittel, ohne Schicht, die abplatzt. AlSi10Mg lässt sich wegen
  seines Siliziums nur fleckig grau eloxieren. SLM-6061 bei JLC3DP ist
  eloxierbar, hat laut Anbieter aber Poren und Grübchen in der
  Oberfläche.
- **Bauraum:** Die Haube ist im Druckmodell 208 × 169 × 46 mm und passt
  liegend in die 390 × 390 × 290 mm von JLC3DP.
- **Wand:** 2,5 mm, nach der Design-Richtlinie von JLC3DP für SLM-Teile
  der Größe 200 × 200 mm (Abschnitt Wandstärke).
- **Gewicht:** 681 g statt 135 g. Die Haube liegt auf dem Boden, nicht
  auf der Wiegezelle; am Messbereich ändert sich nichts.

Der Nachteil: 316L verzieht sich beim Laserschmelzen mehr als
AlSi10Mg. Dagegen helfen Spannungsarmglühen auf der Bauplatte, ein
Opfersteg über der offenen Vorderseite und gefräste Passflächen
(Abschnitt Nacharbeit).

## Verfahren und Werkstoffe

Abgefragt am 2026-12-21. Gewichte und Preise je Haube rechnet
`metallpruefung.py` aus dem Modell: fertig 85,4 cm³, Druckmodell mit
Aufmaß 90,8 cm³.

| | SLM 316L | SLM AlSi10Mg | SLM Ti6Al4V | Binder Jetting 316L |
|---|---|---|---|---|
| Preis je Haube | 152 $ (gerechnet) | 119 bis 261 $ (geschätzt) | 434 bis 965 $ (geschätzt) | nicht möglich, siehe unten |
| Grundlage | 0,21 $/g, JLC3DP [1] | 0,49 bis 1,08 je g, Unionfab [6] | 1,08 bis 2,40 je g, Unionfab [7] | |
| Bauraum | 390 × 390 × 290 (JLC3DP) [2] | 400 × 300 × 400 (Unionfab), 450 × 420 × 420 (PCBWay) [6][8] | 390 × 390 × 290 (JLC3DP) [4] | 100 × 100 × 100 (JLC3DP) [5] |
| Mindestwand | 1,5, empfohlen 2,0 [2], ab 200 × 200 mm 2,5 [3]; 1,0 bei Materialise [11] | 1,0 (PCBWay, Rapidobject) [8][13] | 1,5 [4] | 1,5 bis 2,0 [3] |
| Maßhaltigkeit | ±0,3 bis 100 mm, ±0,4 % darüber [3] | ±0,2 % (Unionfab) [6] | ±0,3 / ±0,4 % [4] | ±1,3 % über 50 mm [3] |
| Verzug flache Schale | größer, Glühen nötig | klein | mittel | Sintern schrumpft 15 bis 20 %, flache Teile sacken [14] |
| Oberfläche | gestrahlt, passiviert, gebürstet | gestrahlt; eloxiert fleckig grau | gestrahlt, farbig anodisiert | gestrahlt |
| Gewicht Haube | 681 g | 228 g | 378 g | 681 g |

- **Binder Jetting** geht bei JLC3DP nur bis 100 mm. Woanders wäre die
  Haube möglich, aber mit ±1,3 % stehen 208 mm auf ±2,7 mm, und eine
  dünne, flache Schale verzieht sich beim Sintern. Verworfen.
- **Titan** bringt gegenüber 316L nur weniger Gewicht und kostet das
  Drei- bis Sechsfache.
- **AlSi10Mg** ist leichter und verzieht sich weniger. Wer die Haube in
  Graphit will, nimmt SLM-6061 bei JLC3DP und lässt schwarz oder grau
  eloxieren; einen Grammpreis dafür nennt JLC3DP nicht [9].
- **Zum Vergleich CNC:** Aus einem Aluminiumblock gefräst ginge die
  Haube in einem Stück auf ±0,05 mm ohne Stützen und Verzug, aber mit
  einer 46 mm tiefen Tasche, Innenradien an den R22-Ecken und rund 5 kg
  Block für 0,2 kg Teil; ein Preis kommt nur über ein Angebot.

Europäische Anbieter liegen deutlich höher: 3DDRUCKLIFE nennt für
Aluminium 5 bis 10 €/cm³ [12], das wären 450 bis 900 € je Haube
(geschätzt). Für ein 316L-Vergleichsteil von 74,6 cm³, etwas kleiner
als die Haube, nennt
Unionfab Angebote von 45 $ (Unionfab) bis 584 $ (Rapidobject) und
575 $ (Xometry) [10]. Craftcloud und Protolabs zeigen Preise nur nach
dem Hochladen; Craftcloud verlangte in einem Test von All3DP für eine
kleine Halterung aus AlSi10Mg 361 $ [15]. Protolabs baut DMLS bis
245 × 245 × 330 mm [16], Xometry bis 250 × 250 × 325 mm [17]; beides
reicht für die Haube.

Hochgeladen wurde nichts. Alle Preise außer dem von JLC3DP für 316L
sind aus Spannen je Gramm oder je cm³ geschätzt.

## Aufbau

![Metallhaube in der Nahaufnahme: Trennfuge zum Stirnteil](../renderings/bilder/metall-nah-fuge.png)

| Teil | Werkstoff | Was es ist |
|---|---|---|
| `gehaeuse` | 316L | Rückwand, Seitenwände und Deck, endet 19 mm hinter dem Knick |
| `stirnteil` | PETG, schwarz wie die Front | das vordere Stück der PETG-Haube: Deckstreifen vor der Platte, Leiste und Dichtband am Knick, Zungen in die Schürzen der Front, die beiden vorderen Dome |
| `resethalter` | PETG | Zunge und Stege des Resets, von innen an die Rückwand geklebt |
| `erdung` | Kupfer | Ringöse M3 unter dem Dom hinten mittig, Litze zu TP4 auf der Rückplatine |

Die Trennung bei y = 39 mm folgt aus der Antenne (Abschnitt WLAN). Das
schwarze Stirnteil setzt die Front über den Knick hinweg aufs Deck fort.
Seine Zungen, die Leiste mit Dichtband und die Fuge am Knick sind
dieselben wie bei der PETG-Haube, nur das Material dahinter wechselt.

**Wand:** 2,5 mm in Deck und Wänden. Unten wird die Wand innen auf
4 mm Höhe auf 2,4 mm gefräst wie bei der PETG-Haube (Passleiste), damit
die Lippe des Bodens mit 0,2 mm Luft sitzt; an den Domen bleibt sie
stehen. Rippen braucht die Haube nicht: 2,5 mm 316L sind in der Biegung
rund 100-mal so steif wie 2,4 mm PETG.

### Wandstärke

JLC3DP nennt zwei Werte. Die Seite zum Werkstoff 316L [2] gibt 2,0 mm
an, 1,5 mm als Minimum, ohne Bezug zur Größe des Teils. Die allgemeine
Design-Richtlinie [3] ist neuer (2026-11-04 gegen 2026-09-08) und staffelt
die Wand nach der Größe: für SLM 1,5 mm bis 50 × 50 mm, 2,0 mm bei
100 × 100 mm und 2,5 mm bei 200 × 200 mm, begründet mit Entpulvern,
Abtrennen der Stützen, Schleifen und Strahlen. Die Haube ist 208 ×
169 mm groß und eine dünne, flache Schale, die sich beim Laserschmelzen
eher verzieht. Deshalb gilt die Größenregel: 2,5 mm.
`metallpruefung.py` scheitert, wenn die Haut eines Teils, dessen
größtes Maß 200 mm erreicht, darunter liegt. Gemessen bleiben an den
Fasen 2,2 mm (1. Perzentil).

**Gewinde:** Einschmelzgewinde gehen in Metall nicht. Die acht Dome der
Metallhaube (Ø 7 mm) haben ein Kernloch, gedruckt Ø 2,0, gebohrt Ø 2,5,
M3 geschnitten, 6,6 mm tragend. Der Boden wird selten geöffnet, nur für
den Akku; geschnittenes M3 in 316L hält das aus. Die beiden vorderen
Dome sitzen im Stirnteil und behalten ihre Einsätze.

**Was in Metall nicht federt:** Die Haube hat keine Schnappnasen. Die
Zungen der Seitenwände sitzen im Stirnteil (PETG). Die Zunge des Resets
wäre in 316L rund hundertmal so steif wie in PETG; sie sitzt deshalb im
Resethalter aus PETG. Ihre Ruheluft zum Stößel ist 0,4 statt 0,1 mm,
weil die Rückwand im Druck ±0,3 mm steht; der Weg bis zum Anschlag der
Stege wird damit 0,6 mm, die Nadel steckt 2,6 mm tief.

**Stirnteil an der Haube:** Eine Zunge (Falz) an jeder Seite greift
1,6 mm stark und 6 mm tief innen in die Metallwand, mit 0,2 mm Luft.
Auf dem Deck geht keine Lippe unter der Fuge: Sie ließe sich am
Stirnteil nicht ohne Stützen drucken, und am Metall käme sie der
Antenne zu nah. Das Stirnteil wird deshalb mit Fix ALL Flexi an die
Haube geklebt; der Kleber füllt die Trennfuge bis 0,8 mm unter der
Oberfläche, wie die Kleberfuge der Platten. Haube und Stirnteil sind
danach eine Einheit und werden montiert wie die PETG-Haube. Der
Kleber gleicht aus, dass PETG sich viermal so stark dehnt wie 316L:
Über die Breite von 208 mm sind das bei 15 K Unterschied 0,08 mm je
Seite.

### Fugen

| Fuge | PETG-Haube | Metallhaube | Warum |
|---|---|---|---|
| Haube/Boden, Lippe | 0,2 mm | 0,2 mm, Passleiste gefräst | ±0,3 mm aus dem Druck wären mehr als die Fuge |
| Haube/Boden, Kante außen | Kantenbruch 0,25 | Fase 0,5 am Metall | ein Versatz bis 0,3 mm verschwindet in der Fase |
| Haube/Stirnteil (neu) | | 0,4 mm, Stirnfläche gefräst, Kleber 0,8 mm unter der Oberfläche | Metall gegen PETG, Fase 0,5 am Metall, 0,25 am PETG |
| Falz in der Seitenwand (neu) | | 0,2 mm | richtet Stirnteil und Haube zueinander aus |
| Kragen/Deck | 0,2 mm | 0,5 mm, ungefräst | der Kleber füllt; der Flansch des Kragens deckt die Fuge |
| Platte/Deck | 1,5 mm | 1,5 mm | |
| Knick, Zungen, Seitenwand vorn | wie gehabt | wie gehabt | liegen im Stirnteil |

`pruefen.py --haube metall` misst jede Zeile nach.

![Schnitt durch die Trennfuge im Deck](../gehaeuse/bilder/metall-schnitt-trennfuge-deck.png)
![Schnitt waagerecht durch die Seitenwand: Fuge, Falz und Kleber](../gehaeuse/bilder/metall-schnitt-falz.png)

### Baulage, Stützen, Pulver

Gedruckt wird die Haube wie eingebaut: Unterkante der Wände auf der
Bauplatte, Deck oben. So zeigt keine Sichtfläche nach unten, und Stützen
stehen nur innen: unter dem Deck (zusammen etwa 4000 mm²), unter den
Rippen neben der USB-Buchse und in den Dächern von Langloch und
Nadelloch, die ohnehin nachgearbeitet werden. `metallpruefung.py` prüft
jede Fläche, die flacher als 45° nach unten zeigt, und meldet sie als
sichtbar, sobald sie auf der Außenhaut liegt; es gibt keine.

Die Haube ist eine nach unten offene Schale ohne geschlossenen Hohlraum
(ein Körper, eine Hülle). Das Pulver fällt beim Abtrennen heraus; die
Kernlöcher öffnen nach unten. Entpulverungsöffnungen braucht es nicht.

Über der offenen Vorderseite liegt im Druckmodell ein Opfersteg
(6 × 3 mm, quer über 206 mm), der die Seitenwände beim Glühen und
Abtrennen gerade hält. Er wird beim Fräsen der Unterkante entfernt.

### Nacharbeit

1. Spannungsarmglühen auf der Bauplatte, dann abtrennen.
2. Stützen innen entfernen.
3. In einer Aufspannung (Deck nach unten) fräsen: Unterkante plan,
   Passleiste innen auf 2,4 mm Wand, Stirnflächen an der Trennfuge,
   Opfersteg weg. Aufmaß im Druckmodell 0,3 mm.
4. Langloch der USB-Buchse auf 9,4 × 3,7 mm fräsen (gedruckt 0,3 mm
   kleiner), Nadelloch auf Ø 2,0 bohren, Kernlöcher auf Ø 2,5 bohren, M3
   schneiden.
5. Glasperlstrahlen, entgraten, passivieren.

`ausgabe/haube-metall-druck.stl` ist das Druckmodell mit Aufmaß und
Opfersteg in Baulage, `ausgabe/haube-metall.step` das fertige Teil.

## WLAN

Die Antenne des Moduls sitzt über der Oberkante der Hauptplatine unter
dem Knick (x 70 bis 92, y 54 bis 61, z 38 bis 44 mm). Mit einer ganzen
Haube aus Metall wäre die Leiste am Knick 2,4 mm von ihr entfernt, das
Deck darüber 6 mm. Espressif verlangt 15 mm Freiraum im Gehäuse
(docs/modul.md, Antenne). Die Antenne wäre verstimmt und nach oben und
hinten abgeschirmt.

**Lösung ohne Änderung an den Platinen:** Die Metallhaube endet bei
y = 38,8 mm. Davor ist alles PETG: Stirnteil, Front und Boden. Der
kleinste Abstand von der Antenne zum Metall ist **17,4 mm** (zur
Vorderkante des Decks rechts neben dem Durchbruch, gemessen von
`pruefen.py`). Mit der Aluplatte
bleiben es 16,6 mm zur Platte wie bisher. Durch die Front strahlt die
Antenne nach vorn und oben wie bei der PETG-Haube; nach hinten schattet
jetzt außer der Aluplatte auch die Haube ab.

Der Gegentest `--selbsttest metallkante` zieht das Metall bis 6 mm vor
den Knick und muss scheitern.

**Am Muster zu messen:** RSSI am Router und an der Waage, PETG-Haube
gegen Metallhaube, je mit PETG- und Aluplatte, in vier Drehlagen und in
3 m Abstand sowie durch eine Wand, dazu der Durchsatz. Verstimmung und
Strahlungsbild lassen sich nicht rechnen.

**Wenn mehr als 6 dB fehlen,** geht es nur mit einer Änderung an der
Hauptplatine: das Modul ESP32-S31-WROOM-3U statt WROOM-3, mit U.FL und
externer Antenne. Das Datenblatt [M] in docs/modul.md beschreibt beide;
bei der U-Fassung ist Pad 91 ANT2. Einen Footprint für den WROOM-3U hat
Espressifs KiCad-Bibliothek 4.0.0 nicht, er wäre aus dem Datenblatt zu
bauen und der Bestand bei LCSC zu prüfen. Die Antenne, eine FPC-Antenne
für 2,4 GHz, klebt dann innen an der linken Schürze der Front (x = −101,
y 75 bis 115, z 8 bis 25 mm): 36 mm vom Metall, 16 mm vom Display,
26 mm von der Hauptplatine. Das Koaxkabel (1,13 mm, etwa 250 mm) läuft
an der Unterkante der Platine entlang.

## Folgen für das Gerät

**Gewicht:** Die Haube wiegt 681 g statt 135 g, das Stirnteil aus
PETG 24 g (PrusaSlicer). Das Gerät wiegt mit dem Stahlbügel etwa
0,57 kg mehr als mit der PETG-Haube: 2,05 kg mit PETG-Platte, 2,40 kg
mit Alu, 3,05 kg mit Stein (docs/zukaufteile.md, Gewicht). Die Füße
tragen mit Stein und 5 kg Last 79 statt 73 N, je Fuß 20 N. Die Haube
liegt auf dem Boden; was auf der Zelle liegt, bleibt gleich.

**Stöße:** Das schwerere Gehäuse ändert die Lastfälle kaum.
`stoss.py --haube metall` rechnet mit 1,72 statt 1,15 kg Gehäuse;
höchste Last der Zelle bleibt 114 % (Stein, Gerät hart abgesetzt).

**Bügel und Boden:** Die Metallhaube sitzt auf demselben Boden wie die
PETG-Haube und berührt den Stahlbügel nicht; `pruefen.py --haube metall`
findet keine Kollision, und der Zugang von unten zu den Madenschrauben
bleibt frei.

**Erdung und ESD:** Die Haube liegt an GND. Eine Ringöse M3 klemmt
unter dem Dom hinten mittig (x 0, y −123 mm) zwischen Boden und Dom; der
Dom endet dafür 0,6 mm höher. Eine Litze von 0,25 mm² ist an die Öse
und an den Testpunkt TP4 (GND, Ø 1,5 mm) auf der Rückplatine gelötet.
Eine Entladung auf die Haube geht so auf GND und über den Schirm der
USB-Buchse ab, statt quer durch das Gerät zu einer Platine zu
springen. Gefährliche Spannungen gibt es nicht (5 V aus USB, 3,7 V aus
dem Akku).

**Abstände zum Metall:** Rückplatine und USB-Buchse halten 0,2 mm,
dafür ist die Tasche im Metall um Lasche und Unterseite der Buchse
0,2 mm größer als in der PETG-Haube. Weil die gedruckte Tasche ±0,3 mm
steht, kommt Polyimidband (0,06 mm) auf die Innenseite der Rückwand
hinter der Rückplatine. Der Kragen der Buchse hält zur Wand 0,2 mm wie
bisher; berührt er das Metall doch, ist das harmlos, beide liegen an
GND. Der Reset-Taster hat 0,9 mm, alles Übrige mehr als 7 mm.

**Touch:** Die Metallkante liegt 25 mm über der Oberkante des Glases und
an GND. Eine geerdete Fläche in diesem Abstand ändert am Touch
voraussichtlich nichts; am Muster die oberste Zeile des Touch prüfen.

**Wärme:** Der Lader auf der Rückplatine gibt bis 1 W ab. Die Haube
leitet Wärme ab, die Luft im Gerät bleibt kühler. Der Temperaturfühler
TH1 misst die Luft und hält das Laden eher später an.

**Lautsprecher, Knopf, Mikrofon:** Lautsprecher und Schlitze sitzen im
Boden, der Knopf in der Front, beides PETG und unverändert. Ein Mikrofon
hat die Waage nicht.

**Arbeitsplatte:** Die Haube endet 6 mm über dem Tisch, auf der Platte
stehen nur die Füße. Alle Kanten der Metallhaube haben 0,5 mm Fase und
werden entgratet.

**Platten:** Alle drei passen unverändert. Die Schürze der Platte hält
zum Metall 1,5 mm, der Träger 4,0 mm. Seitlich halten die Fangbolzen im
Boden die Platte, nicht die Haube.

## Prüfungen

```sh
python pruefen.py --haube metall                       # alle drei Platten, Druckteile, Regeln des Verfahrens
python pruefen.py --haube metall --platte petg --selbsttest reset        # muss scheitern
python pruefen.py --haube metall --platte petg --selbsttest metallkante  # muss scheitern
python regen.py --haube metall
python stoss.py --haube metall                         # Stöße mit dem schwereren Gehäuse
python metallhaube.py                                  # STEP und STL nach ausgabe/
python bilder.py --haube metall                        # Bilder und Schnitte nach bilder/
```

Alle Prüfungen der PETG-Haube laufen mit der Metallhaube weiter
(Kollisionen, Luft, Anschlag, USB, Fugen, Knopf, Flachkabel, Regen,
jede Platte). Ersetzt werden die Prüfung des Resets (Resethalter statt
Zunge in der Wand) und die Zählung der Öffnungen im Deck (der
Durchbruch reicht bis zur Trennfuge). Dazu kommen: Abstand der Antenne
zum Metall, die Fugen der Tabelle oben, Erdung, Abstände der Platinen
zum Metall. Statt der Druckbarkeit für FDM prüft `metallpruefung.py`
Bauraum, Mindestwand, Stützen auf Sichtflächen, geschlossene Hohlräume
und rechnet Gewicht und Preis je Werkstoff. Stirnteil und Resethalter
prüft die Druckbarkeit für FDM wie die übrigen Druckteile.

## Offen

- Funk am Muster messen (Abschnitt WLAN).
- Verzug am gedruckten Teil: Wie gerade stehen die Seitenwände nach dem
  Abtrennen, reicht der Opfersteg?
- Ein Angebot für Druck und Nacharbeit, mit dem Druckmodell, bei
  JLC3DP; dort fragen, ob Fräsen der Passflächen und Gewindeschneiden
  dazu gehören.
- Ob der Kleber in der 0,4-mm-Fuge sauber bis 0,8 mm unter die
  Oberfläche zu bringen ist, an einem Probestück.
- Ruheluft des Resets am Muster: 0,1 bis 0,7 mm je nach Lage der
  Rückwand.

## Quellen

Alle abgerufen am 2026-12-21.

1. JLC3DP, Preissenkung SLM-316L auf 0,21 $/g (2025-08-13): https://jlc3dp.com/news/drastic-material-price-cuts-and-adjusted-post-processing-service-fees
2. JLC3DP, 316L: Bauraum 390 × 390 × 290 mm, Wand 2,0 mm (1,5 Minimum): https://jlc3dp.com/help/article/316l-stainless-steel
3. JLC3DP, Design Guidelines (Stand 2026-11-04): Wand nach Größe, SLM ab 200 mm 2,5 mm, Toleranzen SLM und BJ, Entpulverung 2,5 mm: https://jlc3dp.com/help/article/3d-printing-design-guideline
4. JLC3DP, Titan TC4: https://jlc3dp.com/help/article/titanium-tc4
5. JLC3DP, Aluminium und Edelstahl, Bauräume SLM-6061, SLM-316L, BJ-316L (2026-11-13): https://jlc3dp.com/blog/aluminum-vs-stainless-steel
6. Unionfab, AlSi10Mg: Referenzpreis 0,49 bis 1,08 (ohne Einheit), 400 × 300 × 400 mm, ±0,2 %: https://www.unionfab.com/materials/slm/aluminum-alsi10mg
7. Unionfab, TC4: Referenzpreis 1,08 bis 2,40: https://www.unionfab.com/materials/slm/titanium-tc4
8. PCBWay, AlSi10Mg bis 450 × 420 × 420 mm: https://www.pcbway.com/rapid-prototyping/3d-printing/metal/aluminum/Aluminum-0/ ; SLM, Wand 1 mm: https://www.pcbway.com/rapid-prototyping/3D-Printing/3D-Printing-SLM.html
9. JLC3DP, SLM-6061 (2026-11-06): 420 × 380 × 400 mm, ab 5 $, eloxierbar: https://jlc3dp.com/help/article/aluminium6061
10. Unionfab, Vergleichsangebote für ein 316L-Teil von 74,62 cm³ (2026-09-14): https://www.unionfab.com/blog/2025/02/slm-3d-printing
11. Materialise, 316L: Wand 1 mm, Öffnung 3 mm: https://www.materialise.com/en/academy/industrial/design-am/stainless-steel-ss316l
12. 3DDRUCKLIFE, Aluminium 5 bis 10 €/cm³: https://www.3ddrucklife.de/en/materialien/aluminium
13. Rapidobject, AlSi10Mg, Wand 1,0 mm: https://rapidobject.com/wp-content/uploads/2026/09/Rapidobject_Design-Guidelines_SLM-PDF_FBL-K-70_en.pdf
14. Desktop Metal, Binder Jet Design Guide (Schrumpf bis 20 %, Verzug beim Sintern): https://www.desktopmetal.com/uploads/81-00239_Rev01_EN_Binder-Jet-Design-Guide.pdf
15. All3DP, Preisvergleich mit Craftcloud: https://all3dp.com/1/uncover-real-3d-printing-service-costs/
16. Protolabs, Design for 3D Printing: https://www.protolabs.com/resources/design-for-3d-printing-toolkit/
17. Xometry, DMLS: https://xometry.pro/en/articles/dmls-design-tips/
