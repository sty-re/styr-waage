# Gehäuse der Styr-Waage

Parametrisches CadQuery-Modell des Gehäuses. Alle Maße von Display,
Platinen, Wiegezelle, Akku und Kleinteilen kommen aus `masse.toml` im
Repo-Stamm. In `masse.py` stehen nur Maße, die allein das Gehäuse
betreffen: Spiele, Wandstärken, die Lage der Dome.

`masse.toml` zählt y zum Benutzer hin (linkshändig). Beim Export und
beim Rendern wird y gespiegelt, deshalb sitzt das Display in den
Dateien links, wie im Konzept.

## Skripte

Alles läuft mit der Python-Umgebung in `gehaeuse/.venv` (CadQuery 2.8,
trimesh, vtk). Sie ist nicht eingecheckt.

```sh
python zusammenbau.py            # STEP und 3MF nach ausgabe/
python pruefen.py                # Zusammenbau und Druckteile prüfen
python pruefen.py --selbsttest lippe     # Gegentests: müssen scheitern
python pruefen.py --selbsttest traeger
python pruefen.py --selbsttest bohrung
python regen.py                  # Regentest von oben
python regen.py --selbsttest     # mit den alten Kernlöchern: muss scheitern
python slicen.py                 # Druckzeit und Filament mit PrusaSlicer
python bilder.py                 # Renderings nach bilder/
python bilder.py --schnitte      # Schnittbilder durch jede Fuge
```

`slicen.py` erwartet die tragbare PrusaSlicer-Fassung unter
`.werkzeug/prusaslicer/` im Repo. Der G-Code bleibt in
`ausgabe/slicer/` und wird nicht eingecheckt.

| Datei | Inhalt |
|---|---|
| `masse.py` | Maße aus `masse.toml`, Spiele, Bezugssysteme Gerät und Front |
| `geometrie.py` | Grundformen, Scheren der Schräge, Frontsystem |
| `teile.py` | alle Druckteile |
| `zusammenbau.py` | Zukaufteile, Zusammenbau, Drucklage, Export. `baue(variante)` und `farbe(...)` nutzt auch das Render-Skript in `renderings/` |
| `fugen.py` | misst jede Fuge, die Lage von Glas und Knopf und die Außenhaut |
| `pruefen.py` | Kollisionen, Luft, 120 % Last, USB-Stecker, Fugen, Druckbarkeit |
| `regen.py` | Strahlen von oben, gerade und bis 30° geneigt |
| `slicen.py` | PrusaSlicer über die Kommandozeile |
| `bilder.py` | Renderings und Schnittbilder |
| `werkzeug/masse_aendern.py` | trägt Änderungen in `masse.toml` ein und committet nur diese |

## Teile

Gerechnet mit PrusaSlicer 2.9.8: PETG, Düse 0,4, Schicht 0,2 mm, drei
Perimeter, Gyroid 20 % (Platte 40 %, Träger 25 %, Knopf 30 %), ohne
Stützen. Alle Teile passen auf ein Bett von 300 × 300 mm.

| Teil | Drucklage | Druckzeit | Filament |
|---|---|---|---|
| `gehaeuse` | kopfüber, Deck auf dem Bett | 12 h 17 min | 135,8 g |
| `boden` | Unterseite auf dem Bett | 21 h 47 min | 203,4 g |
| `front` | Sichtfläche auf dem Bett | 4 h 37 min | 42,9 g |
| `platte` | Oberseite auf dem Bett | 13 h 2 min | 121,4 g |
| `traeger` | Haut auf dem Bett | 24 h 41 min | 218,9 g |
| `kragen` | Flansch auf dem Bett | 1 h 2 min | 12,2 g |
| `drehknopf` | Stirnseite auf dem Bett | 40 min | 5,5 g |
| `achsbund` | Flansch auf dem Bett | 7 min | 0,7 g |
| `klemmrahmen` | Displayseite auf dem Bett | 20 min | 3,0 g |
| `akkudeckel` | Oberseite auf dem Bett | 44 min | 6,2 g |
| `kappen` | flach | 10 min | 1,1 g |
| zusammen | | 79 h 27 min | 751 g |

Die Frontvarianten `front-tasche` (4 h 37 min, 42,9 g) und
`front-fenster` (4 h 59 min, 44,9 g) liegen mit ihrem Klemmrahmen
daneben in `ausgabe/`.

Farben: Gehäuse, Boden und Platte in Graphit, wie im Konzept (#3a3a3e),
zum Beispiel Prusament PETG Anthracite Grey oder ein Filament nahe
RAL 7021. Die Front ist im Konzept dunkler (#161618): PETG Jet Black.
Für die weiße Fassung Signalweiß (RAL 9003).

## Zukaufteile

| Teil | Anzahl | Wo |
|---|---|---|
| Wiegezelle CZL601 5 kg (130 × 30 × 22, 4 × M6) | 1 | Boden |
| Aluplatte AlMg3 4 mm, gesägt, gebohrt, M3-Gewinde | 2 | unter beiden Zellenenden |
| ISO 7380-1 M6x16 10.9 | 4 | Zelle |
| ISO 14583 M3x8 A2 | 31 | alle übrigen Schrauben |
| ISO 4026 M3x6 mit Polyamid-Klemmteil | 1 | Überlastanschlag |
| Scheibe ISO 7093-1 M3, 9 × 0,8 mm | 4 | unter den Fangbolzen |
| Gewindeeinsatz ruthex RX-M3x5.7 | 15 | Dome für den Boden, Akkufach, Anschlag |
| Gewindeeinsatz ruthex RX-M3Sx4.0 | 2 | kurze Dome vorn in der Haube |
| Scheibenmagnet NdFeB N42, 10 × 3 mm | 2 | Träger |
| Scheibe 1.4016, 12 × 1 mm | 2 | Platte |
| 3M Bumpon, 19,1 × 4,1 mm | 4 | Füße |
| Schaumband PE 1,5 mm, geschlossenzellig, einseitig klebend | ca. 0,5 m | ums Display, an der Lippe am Knick |
| Schaumstoff PE 30 × 20 × 2 mm | 1 | auf dem Akku |
| Kabelbinder 2,5 mm | 4 | Brücken im Boden |

Die 31 M3x8 verteilen sich so: 14 Boden an Gehäuse und Front, 4
Fangbolzen, 4 Rückplatine, 3 Hauptplatine, 2 Akkudeckel, 2 Aluplatte am
festen Ende, 2 Träger an der Aluplatte am Lastende. Gewindeeinsätze
sitzen nur dort, wo der Boden angeschraubt wird, im Akkufach und unter
dem Anschlag. Platinen und Fangbolzen schrauben in Kernlöcher
von 2,5 mm mit mindestens 6 mm tragender Länge, die Fangbolzen mit
7,2 mm. In die Aluplatten wird ein M3-Gewinde geschnitten.

## Zusammenbau

1. Gewindeeinsätze mit dem Lötkolben setzen: zehn in die Dome des
   Gehäuses, zwei lange und zwei kurze in die Dome der Haube, zwei in
   die Dome des Akkufachs und einen unter dem Lastende im Boden.
2. Achsbund von hinten in die Haube kleben, Kragen von oben in den
   Durchbruch des Decks kleben. Beide sitzen mit 0,2 mm Spiel in ihrem
   Sitz und richten sich selbst aus.
3. Schaumband um die Kante des Displaymoduls kleben. Die Haube mit der
   Sichtfläche auf eine ebene Unterlage legen und das Display von hinten
   einsetzen, bis das Glas auf der Unterlage liegt. So sitzt es bündig.
4. Klemmrahmen mit seinen beiden Stiften in die Platinenlöcher neben
   dem Display stecken, Displaykabel an der Unterkante um 180° legen
   und stecken. Platine auflegen und mit drei M3x8 an der Haube
   festschrauben. Sie klemmt den Rahmen gegen die Rückseite des
   Displays, nicht das Glas.
5. Knopf auf die Achse drücken, bis sein Schirm über dem Achsbund
   sitzt.
6. Aluplatte am festen Ende mit zwei M3x8 von unten an den Boden
   schrauben. Zelle daraufsetzen und mit zwei M6x16 von unten durch
   Boden und Aluplatte festschrauben. Die zweite Aluplatte mit zwei
   M6x16 von oben an das Lastende schrauben.
7. Rückplatine mit der Buchse nach hinten auf ihre vier Dome legen
   und mit vier M3x8 festschrauben. Die Rippe vor ihr nimmt die
   Steckkraft.
8. Akku mit dem Schaumstoff ins Fach, Kabel durch den Auslass nach
   vorn, Deckel mit zwei M3x8.
9. Kabel der Zelle mit Kabelbindern an den Brücken im Boden führen.
   Flachkabel von der Rückplatine zur Hauptplatine legen.
10. Träger auf die Aluplatte am Lastende setzen, dabei greifen seine
    vier Zapfen in die Löcher der Brücken im Boden. Mit zwei M3x8 von
    oben an die Aluplatte schrauben. Dann von unten in jeden Zapfen
    eine M3x8 mit großer Scheibe fest anziehen. Die Wege bis zum
    Anschlag legt der Druck fest, es gibt nichts einzustellen.
11. Schaumband auf die Lippe am Knick kleben. Haube mit der
    Hauptplatine auf den Boden setzen, Kabel der Zelle und das
    Flachkabel stecken. Gehäuse von oben über den Träger senken, die
    Zungen der Seitenwände greifen in die Schürzen der Haube.
12. Vierzehn M3x8 von unten in Gehäuse und Haube schrauben. Die
    Schrauben ziehen die Lippen des Bodens in die Wände.
13. Überlastanschlag einstellen (unten), dann die Kappen über die
    M6-Köpfe und die Fangbolzen drücken und die vier Bumpons kleben.
14. Platte auflegen. Kegelstift und Stift im Langloch lassen nur eine
    Lage zu, die Magnete ziehen sie spürbar hinein.

Fotos vom Zusammenbau gibt es nicht. Es ist noch kein Teil gedruckt.

### Überlastanschlag einstellen

Die Madenschraube unter dem Lastende sitzt im Boden und ist von unten
erreichbar. Der Anschlag soll bei 120 % der Nennlast berühren, also bei
6 kg. Im Modell ist das ein Weg von 0,78 mm (0,65 mm Durchbiegung bei
Nennlast laut Datenblattwert in `masse.toml`, am gelieferten Teil
nachmessen).

1. Waage ohne Last tarieren und 6,0 kg mitten auf die Platte stellen.
2. Madenschraube von unten hineindrehen, bis die Anzeige um etwa 5 g
   fällt. Dann berührt sie.
3. Eine Achteldrehung zurück (M3 hat 0,5 mm Steigung, das sind
   0,06 mm). Die Anzeige muss wieder den alten Wert zeigen.
4. Mit 5,0 kg gegenprüfen: Der Wert darf sich nicht ändern, wenn man
   die Madenschraube eine weitere Achteldrehung zurückdreht.

Das Polyamid-Klemmteil hält die Einstellung.

## Fugen

Jede Fuge hat innen eine Lippe, die die Teile ausrichtet und den Weg
ins Innere verbaut. Außen stehen die Teile bündig mit 0,2 mm Fuge und
0,25 mm Kantenbruch auf beiden Seiten. `pruefen.py` misst jede Zeile
nach.

| Fuge | Lippe | gemessen | Soll |
|---|---|---|---|
| Gehäuse/Boden | 1,6 × 2,8 mm, Einführschräge 0,5 mm | 0,20 | 0,15–0,25 |
| Front/Boden | 1,6 × 2,8 mm, Einführschräge 0,5 mm | 0,20 | 0,15–0,30 |
| Gehäuse/Front, sichtbare Fuge am Knick | bündig | 0,20 | 0,17–0,23 |
| Gehäuse/Front, Lippe unter der Leiste am Knick | 1,6 mm, 45°, Dichtband 1,5 mm | 1,00 | 0,95–1,05 |
| Gehäuse/Front, Zungen in den Schürzen | 1,6 mm, 4 mm lang | 0,20 | 0,15–0,25 |
| Gehäuse/Front, Seitenwand | bündig | 0,20 | 0,17–0,23 |
| Akkudeckel/Fach | 1,6 × 2,5 mm | 0,20 | 0,15–0,25 |
| Kragen/Deck | Zapfen 2,0 × 2,4 mm | 0,20 | 0,15–0,25 |
| Platte/Träger, Kegelstift | Kegel 45° | Anlage | 0–0,05 |
| Platte/Träger, Stift im Langloch | V-Flanke | 0,01 | 0–0,05 |
| Platte/Kragen, Schürze (Labyrinth) | Schürze über Kragen | 1,75 | 1,48–1,8 |
| Platte/Deck | | 1,50 | 1,48–1,8 |
| Träger/Kragen | | 1,50 | 1,48–1,8 |
| Knopf/Achsbund | Schirm, 3 mm Überdeckung | 0,50 | 0,4–0,8 |
| Aluplatten in ihren Rändern | Rand 1,5 und 1,0 mm | 0,20 | 0,15–0,25 |

Glas: Fuge 0,25 mm je Seite. Mit der Toleranz des Moduls aus dem
Datenblatt (±0,2 mm auf Breite und Höhe) bleiben 0,15 bis 0,35 mm.
Dahinter sitzt das Schaumband in einem Spalt von 0,6 mm. Knopf:
Ringspalt 0,5 mm. USB-C: Langloch 9,4 × 3,7 mm um die Buchse
(8,94 × 3,26), der Kragen der Buchse steht 0,3 mm hinter der
Außenfläche.

Die Platte hat ringsum 1,5 mm Luft zum Deck. Weniger geht nicht: Die
Platte muss sich 1,0 mm senken und 0,5 mm seitlich bewegen können, bis
die Fangbolzen anschlagen, und um bewegte Teile gilt 1,5 mm.

## Front

Drei Varianten, alle gerendert:

- `tasche`: Glas bündig in einer Tasche der Front, Front im Gehäuseton.
- `fenster`: Glas 1,5 mm hinter einem Fensterrand mit Fase.
- `blende`: Glas bündig, Front schwarz wie das Glas. **Empfohlen.**
  Glas und Front wirken als eine dunkle Fläche, die Fuge ums Glas
  verschwindet, und der Knopf steht als einziges Bedienteil darin.

Lage von Glas und Knopf auf der sichtbaren Frontfläche (200 × 81,14 mm
zwischen den Fasenkanten):

| Maß | mm |
|---|---|
| Rand oben | 6,97 |
| Rand unten | 6,97 |
| Rand links | 15,37 |
| Glas bis Knopf | 23,76 |
| Knopf bis rechte Kante | 15,37 |
| Knopfdurchmesser | 40 (59,5 % der Glashöhe) |

Glas und Knopf stehen als Gruppe mittig. Die erste Regel (Rand links
gleich oben und unten, Knopf mittig zwischen Glas und rechter Kante)
ergab 6,97 mm links und 15,37 mm Glas bis Knopf. Das wirkte
linkslastig. Vergleich: `bilder/alternative-regel-*-front.png` gegen
`bilder/blende-*-front.png`. Die leuchtende Fläche sitzt 2,4 mm über
der Mitte des Glases, weil das Modul unten mehr schwarzen Rand hat.

### Fangbolzen

Vier Fangbolzen nahe den Ecken halten den Träger, wenn jemand auf die
Platte drückt oder sie anhebt. Ein Zapfen am Träger reicht durch ein
Loch in einer Brücke des Bodens, darunter klemmt die Schraube eine
Scheibe gegen das Zapfenende.

| Richtung | Weg bis zum Anschlag |
|---|---|
| nach unten (Dom auf Brücke) | 1,4 mm |
| nach oben (Scheibe an Brücke) | 0,8 mm |
| seitlich (Zapfen im Loch) | 0,5 mm |

Nach unten sind es 1,4 mm, weil 5 kg ganz an der Ecke die Zelle um
0,65 mm und den Träger um etwa 0,6 mm durchbiegen. Der Fangbolzen
setzt damit erst über 5 kg auf und verfälscht das Wiegen nicht. Bei
120 % Last in der Mitte berührt nur die Madenschraube, die Fangbolzen
haben dann noch 0,62 mm.

## Steifigkeit

Gerechnet mit E = 2000 MPa für PETG, 5 kg an der Ecke der Platte,
drei Füße tragend.

| Stelle | Durchbiegung |
|---|---|
| Längsträger des Bodens neben der Zelle, 60 N | ca. 0,24 mm |
| Seitenrippe über den Füßen, 60 N | ca. 0,19 mm |
| Platte auf dem Gitter des Trägers | vernachlässigbar |
| Ecke des Trägers, 5 kg ganz außen | ca. 0,6 mm |

Zelle und Ecke des Trägers zusammen geben bei 5 kg ganz außen etwa
1,25 mm, der Fangbolzen hat 1,4 mm. Gegen Verdrehen ist der Boden mit
drei tragenden Füßen schwach, weil sein Querschnitt offen ist. Beides
muss am gedruckten Teil geprüft werden.

Träger und Platte wiegen zusammen etwa 350 g. Mit 5 kg Last kommt die
Zelle damit auf 107 % ihrer Nennlast. Eine Zelle mit der nächsten
Nennlast hätte Reserve, kostet aber Auflösung: Das ist eine
Produktentscheidung.

## Küche

`regen.py` schießt Strahlen senkrecht und bis 30° geneigt von oben auf
das Gerät, im Raster von 1,5 mm. Ein Strahl, der zuerst ein inneres
Teil trifft, ist ein Leck. Ein Strahl, der ein Außenteil mehr als
1 mm unter der Hülle trifft, steckt in einer Öffnung: Liegt dort
innerhalb von 0,7 mm ein zweites Außenteil oder eine Dichtung, ist es
eine Fuge mit Lippe oder Dichtung dahinter, sonst ein Loch und damit
ein Leck. Der Gegentest mit den früheren Kernlöchern in der Front muss
Lecks finden.

Geschützt sind Spritzer und übergelaufene Flüssigkeit auf der Platte:
Sie läuft über den Kragen nach außen, die Schürze der Platte liegt
darüber, und alle Fugen haben innen eine Lippe ohne geraden Weg. Nicht
geschützt ist das Gerät unter dem Wasserhahn oder in einer Pfütze: Die
Fugen sind 0,2 mm offen und nicht gedichtet, nur Glas und Knick haben
Schaumband. Die USB-Buchse ist offen, sie liegt 13,4 mm über dem Tisch.

Der Akku sitzt in einem Fach innen auf dem Boden. Um ihn zu tauschen,
wird der Boden abgeschraubt. Ein Deckel in der Unterseite wäre schneller
erreichbar, hätte aber eine Fuge ins Innere genau dort, wo Wasser auf
der Arbeitsplatte steht.

## Offene Punkte

- Das Flachkabel zur Rückplatine verläuft im Modell bei u = 82 an der
  rechten Seite (`KABEL_RUECK_U` in `zusammenbau.py`). Das
  Platinenskript hat in `masse.toml` `kabel_rueck_u = 0.0` eingetragen
  (Mitte der Oberkante). Beide müssen sich auf eine Stelle einigen.
- Am gedruckten Teil zu prüfen: Maßhaltigkeit der 0,2-mm-Fugen,
  Haltekraft der Magnete, Sitz des Displays ohne Druck aufs Glas,
  Pressung der Schaumbänder, Durchbiegung an der Ecke, Verdrehen des
  Bodens, Steckkraft an der USB-Buchse, Halt der Gewindeeinsätze.
- Lochbild und Durchbiegung der Zelle am gelieferten Teil nachmessen.
