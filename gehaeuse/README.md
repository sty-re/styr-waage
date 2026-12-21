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
python zusammenbau.py            # STEP und 3MF nach ausgabe/, alle Fronten und Platten
python slicen.py                 # Druckzeit und Filament mit PrusaSlicer (vor pruefen.py: Gewichte)
python pruefen.py                # Zusammenbau und Druckteile prüfen, mit PETG-, Alu- und Steinplatte
python pruefen.py --platte stein # nur eine Platte
python pruefen.py --platte petg --selbsttest lippe   # Gegentests: müssen scheitern
python pruefen.py --platte petg --selbsttest traeger
python pruefen.py --platte petg --selbsttest bohrung
python pruefen.py --platte petg --selbsttest band
python pruefen.py --platte petg --selbsttest reset
python pruefen.py --selbsttest deckplatte            # Steinplatte 0,5 mm tiefer
python pruefen.py --platte petg --selbsttest anschlag  # Madenschrauben 0,3 mm tiefer
python pruefen.py --platte petg --selbsttest zugang    # Boden unter dem Lastende zu
python regen.py                  # Regentest von oben, alle drei Platten
python regen.py --selbsttest     # mit den alten Kernlöchern: muss scheitern
python stoss.py                  # Lastfälle für Stöße: Zelle unter 120 %?
python stoss.py --vergleich      # dazu die verworfenen Bügel, Elastomer, weichere Füße
python stoss.py --selbsttest     # Anschlag im gedruckten Boden wie früher: muss scheitern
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
| `pruefen.py` | Kollisionen, Luft leer, mit 5 kg und an beiden Anschlägen, Zugang zu den Anschlägen, USB-Stecker, Fugen, Druckbarkeit, Antenne, Gewichte; je Platte |
| `stoss.py` | Lastfälle für Stöße aus docs/anforderungen.md: Last der Zelle nach unten und oben, Kräfte an den Anschlägen |
| `regen.py` | Strahlen von oben, gerade und bis 30° geneigt |
| `slicen.py` | PrusaSlicer über die Kommandozeile |
| `bilder.py` | Renderings und Schnittbilder |
| `werkzeug/masse_aendern.py` | trägt Änderungen in `masse.toml` ein und committet nur diese |

## Teile

Gerechnet mit PrusaSlicer 2.9.8: PETG, Düse 0,4, Schicht 0,2 mm, drei
Perimeter, Gyroid 20 % (Platte 40 %, Träger 25 %, Knopf 30 %), ohne
Stützen. Alle Teile passen auf ein Bett von 300 × 300 mm. Für die Alu- oder
Steinplatte wird statt der Platte der Unterrahmen gedruckt.

| Teil | Drucklage | Druckzeit | Filament |
|---|---|---|---|
| `gehaeuse` | kopfüber, Deck auf dem Bett | 12 h 19 min | 135,2 g |
| `boden` | Unterseite auf dem Bett | 21 h 27 min | 198,7 g |
| `front` | Sichtfläche auf dem Bett | 4 h 37 min | 42,9 g |
| `platte` | Oberseite auf dem Bett | 13 h 2 min | 121,4 g |
| `unterrahmen` (statt `platte`, für Alu und Stein) | Oberseite auf dem Bett | 10 h 13 min | 87,5 g |
| `traeger` | Haut auf dem Bett | 24 h 7 min | 210,3 g |
| `kragen` | Flansch auf dem Bett | 1 h 2 min | 12,2 g |
| `drehknopf` | Stirnseite auf dem Bett | 40 min | 5,3 g |
| `achsbund` | Flansch auf dem Bett | 7 min | 0,7 g |
| `klemmrahmen` | Displayseite auf dem Bett | 20 min | 3,0 g |
| `akkudeckel` | Oberseite auf dem Bett | 44 min | 6,2 g |
| `kappen` | flach | 6 min | 0,7 g |
| zusammen, mit PETG-Platte | | 78 h 32 min | 737 g |

Die Frontvarianten `front-tasche` (4 h 35 min, 42,7 g) und
`front-fenster` (4 h 59 min, 44,8 g) liegen mit ihrem Klemmrahmen
daneben in `ausgabe/`.

Farben: Gehäuse, Boden und Platte in Graphit, wie im Konzept (#3a3a3e),
zum Beispiel Prusament PETG Anthracite Grey oder ein Filament nahe
RAL 7021. Die Front ist im Konzept dunkler (#161618): PETG Jet Black.
Für die weiße Fassung Signalweiß (RAL 9003).

## Zukaufteile

| Teil | Anzahl | Wo |
|---|---|---|
| Wiegezelle YZC-1B 8 kg (130 × 30 × 22, 4 × M6), Ersatz L6D-C3-8kg oder CP 8-3P1 | 1 | auf dem Bügel |
| Bügel: U-Baustahl 40 × 40 × 3, S235JR, 156 mm lang, Schenkel abgesägt, gebohrt, mit Zinkspray lackiert (Abschnitt Bügel) | 1 | unter der Zelle, auf dem Boden |
| Zwischenlage AlMg3 1,5 mm, 25 × 27 mm, zwei Löcher 6,6 mm | 1 | zwischen festem Ende und Bügel |
| Aluplatte AlMg3 4 mm, 26 × 31 mm, gesägt, gebohrt, M6 90° gesenkt, M3-Gewinde | 1 | über dem Lastende |
| ISO 10642 M6x16 10.9 (Senkschraube) | 4 | Zelle an Bügel und Aluplatte |
| ISO 4026 M6x6 A2 (Madenschraube) | 2 | Anschlag nach unten, im Bügel |
| ISO 7380 M6x12 10.9 (Linsenkopf) | 2 | Anschlag nach oben, von unten in das Lastende |
| Loctite 243 (mittelfest) | 1 Tropfen je Schraube | Madenschrauben und Linsenköpfe |
| ISO 14583 M3x8 A2 | 33 | alle übrigen Schrauben |
| Scheibe ISO 7093-1 M3, 9 × 0,8 mm | 4 | unter den Fangbolzen |
| Gewindeeinsatz ruthex RX-M3x5.7 | 14 | Dome für den Boden, Akkufach |
| Gewindeeinsatz ruthex RX-M3Sx4.0 | 2 | kurze Dome vorn in der Haube |
| Scheibenmagnet NdFeB N42, 10 × 3 mm | 2 | Träger |
| Scheibe 1.4016, 12 × 1 mm | 2 | Platte oder Unterrahmen |
| Aluplatte AlMg3 4 mm, 192 × 174 mm, R 15, eloxiert | 1 | auf dem Unterrahmen (Variante Alu) |
| Granit 10 mm, 192 × 174 mm, R 15, Fase 2 mm | 1 | auf dem Unterrahmen (Variante Stein) |
| Soudal Fix ALL Flexi, etwa 25 ml | 1 | Kleber zwischen Unterrahmen und Deckplatte |
| PE-Schaumband doppelseitig 1,5 × 9 mm | 2 × 160 mm | Fixierband, setzt die Kleberfuge |
| 3M Bumpon, 19,1 × 4,1 mm | 4 | Füße |
| Schaumband PE 1,5 mm, geschlossenzellig, einseitig klebend | ca. 0,5 m | ums Display, an der Lippe am Knick |
| Schaumstoff PE 30 × 20 × 2 mm | 1 | auf dem Akku |
| Akku LiPo 103450, 2000 mAh, **mit Schutzplatine (Pflicht)**, JST PH 2-polig | 1 | Fach links neben der Rückplatine |
| Lautsprecher FUET FS3020MS0820-H4.7-P2.0-L150, 30 × 20 × 4,7 mm, Litze 150 mm mit JST-PH-Stecker | 1 | Tasche vorn rechts im Boden, an J6 der Hauptplatine |
| Kabelbinder 2,5 mm | 3 | Brücken im Boden |
| Flachkabel Molex 0151670419, 24 Leiter, 1,0 mm, 304,8 mm | 1 | Rückplatine zur Hauptplatine (steht in der Stückliste der Platinen) |

Die 33 M3x8 verteilen sich so: 14 Boden an Gehäuse und Front, 4
Fangbolzen, 4 Rückplatine, 3 Hauptplatine, 2 Akkudeckel, 4 Bügel am
Boden, 2 Träger an der Aluplatte am Lastende. Gewindeeinsätze
sitzen nur dort, wo der Boden angeschraubt wird, und im Akkufach.
Platinen und Fangbolzen schrauben in Kernlöcher
von 2,5 mm mit mindestens 6 mm tragender Länge, die Fangbolzen mit
7,2 mm. In Bügel und Aluplatte werden die Gewinde geschnitten.

## Zusammenbau

1. Gewindeeinsätze mit dem Lötkolben setzen: zehn in die Dome des
   Gehäuses, zwei lange und zwei kurze in die Dome der Haube und zwei in
   die Dome des Akkufachs.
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
5. Rückplatine mit der Buchse nach hinten auf ihre vier Dome legen
   und mit vier M3x8 festschrauben. Die Rippe vor ihr nimmt die
   Steckkraft.
6. Flachkabel vorbereiten und legen (Abschnitt Flachkabel): Falten
   vorformen, Ende mit "KONTAKTE OBEN" in J3 der Rückplatine stecken,
   Kontakte oben, Riegel schließen. Das Band liegt flach in der Rinne
   bei x = 64 unter den Haken; die Schlaufe steht über der niedrigen
   Stelle der vorderen Rippe, die Falten liegen davor.
7. Zwischenlage auf den Steg des Bügels legen, am Ende mit den
   gesenkten Löchern. Zelle mit dem festen Ende (Kabel) darauf, zwei
   M6-Senkschrauben von unten durch Steg und Zwischenlage. Die Aluplatte
   mit zwei M6-Senkschrauben von oben auf das Lastende. Bügel mit Zelle
   auf die beiden Auflagen im Boden setzen, über das Band. Vier M3x8 von
   unten durch den Boden in den Steg. Die Schrauben der Anschläge kommen
   erst in Schritt 14.
8. Akku mit dem Schaumstoff in sein Fach links neben der Rückplatine,
   Kabel durch den Auslass rechts zur Akkubuchse J2 der Rückplatine.
   Polung vorher mit dem Messgerät gegen den Druck auf der Platine
   prüfen. Deckel mit zwei M3x8.
9. Kabel der Zelle an den drei Brücken mit Kabelbindern festlegen: am
    festen Ende rechts, dann vor der Spinne quer über das Band nach
    links und durch das Loch in der vorderen Rippe nach vorn.
10. Träger auf die Aluplatte am Lastende setzen, dabei greifen seine
    vier Zapfen in die Löcher der Brücken im Boden. Mit zwei M3x8 von
    oben an die Aluplatte schrauben. Dann von unten in jeden Zapfen
    eine M3x8 mit großer Scheibe fest anziehen. Die Wege der Fangbolzen
    legt der Druck fest, an ihnen gibt es nichts einzustellen.
11. Schaumband auf die Lippe am Knick kleben. Haube mit der
    Hauptplatine schräg vor den Boden halten, das Flachkabel mit
    "KONTAKTE ZUR PLATINE" zur Platine in J1 an ihrer Unterkante
    stecken und den Riegel schließen, dann das Kabel der Zelle in seine
    Buchse. Haube auf den Boden setzen; das Flachkabel legt sich dabei
    im Bogen unter die Unterkante der Platine. Die Schlaufe über der
    Rippe nimmt auf, was übrig ist.
12. Lautsprecher mit der Membran nach unten in seine Tasche vorn rechts
    im Boden drücken, bis er auf der Auflage liegt; die Klemmrippen der
    vier Pfosten halten ihn. Seinen Stecker in J6 der Hauptplatine, die
    Buchse rechts neben der Buchse der Wiegezelle. **Nie den Akku an J6
    stecken und nie den Lautsprecher an J2:** Alle drei sind JST PH
    2-polig. Die Litze läuft von J6 nach rechts auf den Lautsprecher und
    in Reihen hin und her; die hinteren Reihen unter die beiden Haken.
13. Gehäuse von oben über den Träger senken, die Zungen der
    Seitenwände greifen in die Schürzen der Haube. Vierzehn M3x8 von
    unten in Gehäuse und Haube schrauben. Die Schrauben ziehen die
    Lippen des Bodens in die Wände.
14. Anschläge einstellen (unten), dann die Kappen über die Fangbolzen
    drücken und die vier Bumpons kleben.
15. Knopf auf die Achse drücken, bis der Grund seiner Bohrung auf dem
    Achsende sitzt. Er schlägt dabei am Achsbund an; die Kraft geht in
    die Front.
16. Platte auflegen. Kegelstift und Stift im Langloch lassen nur eine
    Lage zu, die Magnete ziehen sie spürbar hinein. Alu- oder Steinplatte
    vorher auf den Unterrahmen kleben (Abschnitt Platten).

Fotos vom Zusammenbau gibt es nicht. Es ist noch kein Teil gedruckt.

### Reset mit der Büroklammer

Das Nadelloch (Ø 2 mm) sitzt in der Rückwand 18 mm links der USB-C-Buchse,
von hinten gesehen rechts von ihr. Eine aufgebogene Büroklammer (1 mm)
waagerecht hineinstecken und kurz drücken: Das Gerät startet neu.

Hinter dem Loch hängt in einer Tasche der Wand eine Zunge, die mit dem
Gehäuse gedruckt ist. Die Nadel drückt die Zunge, die Zunge den Stößel des
Tasters; die Nadel muss den Stößel also nicht selbst treffen und kann nicht
auf die Platine abrutschen. Die Zunge hat 0,1 mm Luft zum Stößel. Nach
0,3 mm, also am Ende des Hubs von 0,2 mm, liegen zwei Stege der Zunge links
und rechts des Stößels am Gehäuse des Tasters an. Mehr Kraft geht dorthin
und über die Rückplatine in die Rippe des Bodens, nicht in den Stößel. Die
Nadel steckt dann 2,6 mm tief. Die Zunge ist 1,0 mm dick und 6,6 mm lang;
sie braucht etwa 2 N zusätzlich zu den 1,6 N des Tasters.

### Endprüfung

- [ ] Abgleich mit einem bekannten Gewicht, dann Anschläge wie unten
- [ ] Jede Platte, die zum Gerät gehört, einmal lernen lassen; danach mit
      jeder Platte einschalten: Die Anzeige steht auf 0
- [ ] Knopf: drehen in Rasten, Druck schaltet, Rand streift nicht
- [ ] Touch: ganze Fläche bis in die Ecken
- [ ] Ton aus dem Lautsprecher, ohne Schnarren
- [ ] Akku lädt am USB-C, die Anzeige zeigt es
- [ ] Reset mit der Büroklammer startet neu

### Bügel

![Bügel quer durch die Madenschrauben unter dem Lastblock](bilder/schnitt-anschlag-quer.png)
![Bügel längs durch eine M6 der Zelle](bilder/schnitt-buegel-laengs.png)
![Bügel längs durch einen Schenkel](bilder/schnitt-buegel-schenkel.png)

Der Bügel ist ein U-Profil aus Stahl unter der Zelle. Am festen Ende ist
die Zelle auf seinen Steg geschraubt, unter dem Lastende trägt er die
Anschläge nach unten und nach oben. Kraft, die über die Anschläge geht,
läuft so durch Stahl zurück zum festen Ende und nicht durch den
gedruckten Boden. Der Boden trägt nur den Bügel. Warum ein U aus Stahl
und kein flaches Blech: Abschnitt Steifigkeit.

Anfertigen aus U-Baustahl 40 × 40 × 3 (Steg 40 mm, Schenkel 40 mm hoch),
Maße längs ab dem Ende am Lastende:

| Was | Wo | Maß |
|---|---|---|
| Länge | | 156 mm |
| Schenkel auf 27 mm Höhe absägen | 0 bis 34,5 mm | darüber sitzt der Fuß des Trägers |
| Schenkel bis auf den Steg absägen | 138 bis 156 mm | Lasche, darüber läuft das Kabel der Zelle |
| M3-Gewinde (Kernloch 2,5 mm) | 3 und 152,5 mm, je 12 mm neben der Mitte | Bügel am Boden |
| Loch 9 mm | 19 mm, je 7,5 mm neben der Mitte | Linsenköpfe des Anschlags oben |
| M6-Gewinde (Kernloch 5,0 mm) | 29 mm, je 10,5 mm neben der Mitte | Madenschrauben des Anschlags unten |
| Loch 6,4 mm, 90° gesenkt auf 12 mm | 125 mm, je 7,5 mm neben der Mitte | festes Ende der Zelle |

Die Löcher für die Zelle folgen ihrem Lochbild (106 × 15 mm, am
gelieferten Teil nachmessen). Kanten entgraten, dann mit Zinkspray
lackieren, Gewinde vorher nachschneiden. Der Biegeradius innen ist mit
3 mm gerechnet; bei mehr als 3,5 mm streift die Kante des Lastblocks den
Radius (pruefen.py, am gelieferten Profil nachmessen).

### Anschläge einstellen

Beide Anschläge werden von unten eingestellt, durch die Öffnungen im
Boden unter dem Lastende: zwei kleine Löcher für den Inbus 3 mm der
Madenschrauben, ein Langloch für die Köpfe der Linsenkopfschrauben
(Inbus 4 mm). Auf jede Schraube vorher einen Tropfen Loctite 243.

**Nach unten.** Der Anschlag soll bei 7,6 kg Last auf der Zelle
berühren, 95 % der Nennlast von 8 kg. Das Gewicht von Platte und Träger
zählt mit, der Anschlag gilt deshalb für alle Platten gleich. Im Modell
ist das ein Weg von 0,62 mm. Die Anzeige zeigt über 5100 g nur "Zu
schwer", deshalb wird bei 5 kg angetastet und der Rest über die Steigung
der Schraube eingestellt (M6: 1 mm je Umdrehung):

1. PETG-Platte auflegen, tarieren, 5000 g mitten auf die Platte stellen.
   Auf der Zelle liegen 5,33 kg, sie biegt sich 0,43 mm. Den Wert merken.
2. Eine Madenschraube von unten hineindrehen, bis die Anzeige um etwa
   5 g fällt. Dann berührt sie.
3. Um 67° zurückdrehen, knapp ein Fünftel einer Umdrehung (0,19 mm).
   Der Anschlag berührt jetzt bei etwa 7,6 kg. Die Anzeige muss wieder
   den gemerkten Wert zeigen.
4. Die zweite Madenschraube genauso.

Die 67° gelten für 0,65 mm Durchbiegung bei Nennlast (Datenblatt der
L6D). Biegt sich die gelieferte Zelle anders, ist der Winkel
(7,6 kg − 5,33 kg) × Durchbiegung je kg × 360° je mm. 30° daneben
verschieben den Anschlag um 1 kg, er bleibt dann zwischen 6,6 und
8,6 kg: über dem Messbereich (6,44 kg mit der Steinplatte) und unter der
sicheren Überlast (9,6 kg).

**Nach oben.** Platte auflegen, nichts darauf.

1. Eine Linsenkopfschraube M6x12 von unten durch das 9-mm-Loch im Steg in
   das Lastende drehen, bis ihr Kopf am Steg anliegt: Die Anzeige steigt.
2. Eine halbe Umdrehung zurück (0,5 mm). Die Anzeige muss wieder auf dem
   alten Wert stehen.
3. Die zweite genauso.

Nach oben biegt sich die Zelle damit höchstens 0,5 mm, 77 % ihrer
Nennlast. Loctite 243 hält beide Einstellungen und lässt sich mit dem
Inbus wieder lösen.

## Flachkabel zur Rückplatine

![Weg des Flachkabels von oben, ohne Gehäuse, Haube, Träger und Platte](bilder/kabelweg-oben.png)
![Weg des Flachkabels von rechts, ohne Boden](bilder/kabelweg-seite.png)

Molex Premo-Flex 0151670419: 24 Leiter im Raster 1,0 mm, 304,8 mm lang,
25 mm breit, Typ A. Es verbindet J3 an der Vorderkante der Rückplatine
(x = 64) mit J1 an der Unterkante der Hauptplatine (u = 82). Das Modell
führt es als Band von 0,3 mm Dicke (`band.py`).

1. Aus J3 kommt es mit den Kontakten oben, läuft über die Rippe vor der
   Rückplatine und in einer S-Biegung auf den Boden.
2. Am Boden liegt es flach in einer Rinne bei x = 64, zwischen den
   Fangbolzen links und dem Kabel der Wiegezelle rechts. Drei Paare
   Haken halten seine Ränder, mit 0,3 mm Luft am Rand und 1,8 mm an der
   Spitze der Nase; ein weiteres Paar sitzt vorn vor J1. Unter dem festen
   Ende der Zelle läuft es unter dem Steg des Bügels durch, der dort auf
   zwei Auflagen liegt. Die M6-Senkköpfe stehen 0,3 mm unter dem Steg
   vor, 0,95 mm über dem Band.
3. Vor der Spinne steht es als Schlaufe über der vorderen Rippe, die
   unter dem Band nur 6 mm hoch ist. Die Schlaufe nimmt die Überlänge
   auf.
4. Davor nehmen zwei gegensinnige Falten den Versatz von 18 mm auf: die
   erste legt das Band nach rechts und obenauf, die zweite wieder nach
   vorn und nach unten, auf die erste Lage. Kontaktseite und Richtung
   sind danach wie vorher.
5. Bei x = 82 läuft es nach vorn und im Bogen unter der Unterkante der
   Hauptplatine nach oben in J1, Kontakte zur Platine.

| Maß | mm |
|---|---|
| Weg von Steckermund zu Steckermund, ohne Schlaufe | 276,5 |
| nutzbare Kabellänge (304,8 minus 2 × 3,5 im Stecker) | 297,8 |
| Reserve, steht in der Schlaufe | 21,3 |
| Höhe der Schlaufe über dem Boden | 19 |
| kleinster Biegeradius (Falten und Bögen) | 4,0 |
| Luft zu Fangbolzen und Träger | 7,0 und 7,8 |
| Luft zur Zelle (festes Ende, Messteil) | 5,8 und 12,9 |

Den Biegeradius gibt das Datenblatt der Premo-Flex-Reihe nur als
Prüfung an: 20-mal um 180° über 4,00 mm gefaltet. Darunter geht das
Modell nicht; die Produktspezifikation PS-15167-001 war nicht
erreichbar. Die Falten werden deshalb über einen Dorn von 8 mm gelegt,
nicht scharf geknickt.

Falten vorformen, gemessen an der Mittellinie vom Ende, das in J1
steckt. Beide Faltlinien laufen unter 45° von hinten links nach vorn
rechts (von oben gesehen, die Front vorn):

- Falte 1 bei 83 mm: das Kabel nach rechts über sich selbst legen.
- Falte 2 bei 47 mm: das Ende wieder nach vorn legen, diesmal nach
  unten, auf die erste Lage.

Zwischen den beiden Falten liegt nur ein kurzes Stück von 18 mm, die
beiden Lagen decken sich teilweise. `pruefen.py` prüft das Band auf
Kollisionen, 1,5 mm Luft zu allen bewegten Teilen auch am Anschlagpunkt,
die Reserve von mindestens 10 mm und den Radius. Der Gegentest
(`--selbsttest band`) schiebt das Band 8 mm nach links und muss
scheitern.

### Lautsprecher

![Lautsprecher in seiner Tasche, Schnitt quer](bilder/schnitt-lautsprecher.png)

Der Lautsprecher liegt vorn rechts im Boden, die Membran nach unten, in
einer Tasche von 1 mm Tiefe. Ihr Rand ist die Auflage ringsum: Er trennt
die Vorderseite, die durch fünf Schlitze (1,6 × 12 mm, zusammen 93 mm²)
nach unten abstrahlt, von der Rückseite, die ins Gehäuse abstrahlt. Vier
Pfosten mit je einer oder zwei Klemmrippen (0,15 mm Übermaß) halten ihn
ohne Kleber. Die Schlitze liegen 3,6 mm über der Arbeitsplatte; die Füße
halten den Spalt frei, Schall kommt seitlich heraus. Von oben läuft nichts
hinein, der Lautsprecher deckt sie ab.

Die Litze geht von J6 nach rechts, weg vom Kabel der Wiegezelle (11,5 mm
an der engsten Stelle, an den Buchsen), und liegt in vier Reihen auf dem
Lautsprecher, die hinteren unter zwei Haken. So bleiben ihre 150 mm an
einer Stelle, statt im Gerät zu liegen.

### Knopf

Der Taster im Drehgeber hat 0,5 mm Hub bei 3 N (Alps EC12D1524403).
Der Knopf sitzt auf dem Grund seiner Bohrung fest auf der Achse. Nach
0,5 mm Druck schaltet der Taster, nach 0,7 mm liegt die Decke des
Knopfs auf dem Achsbund. Mehr Kraft geht dann über den Bund in die
Front und nicht über Achse und Platine. Der Rand des Knopfs steht in
Ruhe 1,0 mm, gedrückt 0,3 mm vor der Front. Geführt wird er von der
D-Bohrung auf der Achse und von der Nabe im Bund.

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
| Knopf/Achsbund | Schirm, 2,5 mm Überdeckung | 0,50 | 0,4–0,8 |
| Aluplatte am Lastende im Fuß des Trägers | Rand 1,0 mm | 0,20 | 0,15–0,25 |
| Deckplatte/Unterrahmen, Kleberfuge | Fixierband und Kleber | 1,50 | 1,49–1,51 |
| Deckplatte über Unterrahmen, ringsum | Tropfkante | 0,50 | 0,49–0,51 |

Unterrahmen und PETG-Platte haben dieselbe Schnittstelle zum Träger; die
Zeilen Platte/Träger, Platte/Kragen und Platte/Deck messen mit jeder der
drei Platten dieselben Werte.

Glas: Fuge 0,25 mm je Seite. Mit der Toleranz des Moduls aus dem
Datenblatt (±0,2 mm auf Breite und Höhe) bleiben 0,15 bis 0,35 mm.
Dahinter sitzt das Schaumband in einem Spalt von 0,6 mm. Knopf:
1,0 mm Spalt zur Front, 0,5 mm Ringspalt zwischen Schirm und Bund. USB-C: Langloch 9,4 × 3,7 mm um die Buchse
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

Vier Fangbolzen nahe den Ecken halten den Träger, wenn jemand auf eine
Ecke der Platte drückt oder sie schief anhebt. Ein Zapfen am Träger reicht
durch ein Loch in einer Brücke des Bodens, darunter klemmt die Schraube
eine Scheibe gegen das Zapfenende.

| Richtung | Weg bis zum Anschlag |
|---|---|
| nach unten (Dom auf Brücke) | 1,4 mm |
| nach oben (Scheibe an Brücke) | 0,9 mm |
| seitlich (Zapfen im Loch) | 0,5 mm |

Die Wege gelten ab der unbelasteten Zelle. Nach unten sind es 1,4 mm:
Die Steinplatte biegt die Zelle um 0,11 mm, 5 kg ganz an der Ecke um
weitere 0,41 mm und den Träger um bis 0,6 mm, zusammen 1,12 mm. Der
Fangbolzen setzt damit erst über 5 kg auf und verfälscht das Wiegen mit
keiner Platte. Am Anschlag in der Mitte (0,62 mm) haben die Fangbolzen
noch 0,78 mm. Nach oben hält der Bügel bei 0,5 mm; die Fangbolzen haben
dann noch 0,4 mm und fangen nur Kippen und Abheben.

## Steifigkeit

Gerechnet mit E = 2000 MPa für PETG, 5 kg an der Ecke der Platte,
drei Füße tragend.

| Stelle | Durchbiegung |
|---|---|
| Seitenrippe über den Füßen, 60 N | ca. 0,19 mm |
| Platte auf dem Gitter des Trägers | vernachlässigbar |
| Ecke des Trägers, 5 kg ganz außen | ca. 0,6 mm |

Zelle und Ecke des Trägers zusammen geben bei 5 kg ganz außen mit
Steinplatte etwa 1,12 mm, der Fangbolzen hat 1,4 mm. Die Steinplatte ist
etwa dreimal so biegesteif wie das Rippengitter des Trägers und nimmt
ihm einen Teil der Ecklast ab; gerechnet ist trotzdem mit 0,6 mm. Ihr
Eigengewicht (11 N, über die Fläche verteilt) biegt die Ecke des Trägers
um weniger als 0,05 mm. Über dem Bügel sind die Querrippen des Trägers
mit der Haut nur 7 mm hoch, darunter stehen die Schenkel. Gegen Verdrehen ist der
Boden mit drei tragenden Füßen schwach, weil sein Querschnitt offen ist.
Beides muss am gedruckten Teil geprüft werden.

Auf der Zelle liegen mit Träger 331 g (PETG), 687 g (Alu) oder 1340 g
(Stein). Bei 5100 g netto sind das 68, 72 und 81 % der Nennlast von 8 kg.

**Stoß:** `stoss.py` rechnet die Lastfälle aus docs/anforderungen.md
(Überlast) für jede Platte, nach unten und nach oben, und scheitert, wenn
die Zelle in einem davon 120 % ihrer Nennlast erreicht. Der Weg vom
Lastblock über die Madenschrauben und den Bügel zum festen Ende hat nach
unten rund 42 000 N/mm, nach oben rund 28 000 N/mm, die Zelle 121 N/mm.
Nach dem Anschlag geht damit nur noch ein Dreihundertfünfzigstel jeder
weiteren Kraft durch die Zelle. Höchstwert ist 114 % beim harten Absetzen
mit der Steinplatte. Der frühere Anschlag im gedruckten Boden hatte rund
250 N/mm, die Zelle sah dort bis 280 %. Vergleich der Varianten, Annahmen
und Zahlen in docs/zukaufteile.md, Abschnitt 7.

## Platten

Drei Platten, alle 192 × 174 mm mit 15 mm Eckradius, auf demselben
Träger. Die Wahl der Werkstoffe und des Klebers steht in
docs/zukaufteile.md, Abschnitt 6.

| | PETG | Alu | Stein |
|---|---|---|---|
| Aufbau | gedruckt, 4 mm | Unterrahmen 2,4 mm, Kleber 1,5 mm, AlMg3 4 mm | Unterrahmen 2,4 mm, Kleber 1,5 mm, Granit 10 mm |
| Gewicht | 121 g | 477 g | 1130 g (Granit 3,04 g/cm³; Nero Assoluto India 2,96 g/cm³: 1104 g) |
| Höhe des Geräts | 60,0 mm | 63,9 mm | 69,9 mm |
| Antenne bis zur Platte | 10,9 mm (PETG) | 16,6 mm (Metall) | 16,6 mm |
| Regentest | dicht | dicht | dicht |

Der Unterrahmen hat unten dieselbe Schnittstelle wie die PETG-Platte:
Kegelstift, Stift im Langloch, zwei Taschen für die Stahlscheiben,
Schürze des Labyrinths mit Tropfkante. Er ist 0,5 mm kleiner als die
Deckplatte. Deren Unterkante steht so ringsum frei und wird zur
Tropfkante; die Kleberfuge liegt im Schatten. 2,4 mm Dicke lassen über den
Scheiben 1,4 mm Wand (pruefen.py fordert 1,2 mm).

Kleben, einmal je Platte:

1. Stahlscheiben in die Taschen des Unterrahmens drücken (wie bei der
   PETG-Platte).
2. Klebeflächen reinigen: Stein und Alu mit Isopropanol, den Unterrahmen
   ebenso. Granit nicht ölen oder imprägnieren, bevor er geklebt ist.
3. Zwei Streifen PE-Schaumband 1,5 × 9 mm quer auf den Unterrahmen kleben,
   bei y = −80 und +8 mm (Plattenmitte bei y = −36), Schutzfolie noch drauf.
4. Fix ALL Flexi in Raupen zwischen die Streifen legen, 3 mm Abstand zur
   Kante.
5. Folie abziehen. Deckplatte mit der Oberseite nach unten auf eine ebene
   Unterlage legen, Unterrahmen darauf setzen und ringsum 0,5 mm Überstand
   einmitten. Mit 2 kg beschweren, 24 h aushärten.

Die Waage erkennt die Platte am Gewicht: Sie lernt jede Platte einmal und
nimmt beim Einschalten die aufliegende Platte als null
(docs/anforderungen.md, Nullpunkt). Ausgewählt wird nichts.

## Küche

`regen.py` schießt Strahlen senkrecht und bis 30° geneigt von oben auf
das Gerät, im Raster von 1,5 mm. Ein Strahl, der zuerst ein inneres
Teil trifft, ist ein Leck. Ein Strahl, der ein Außenteil mehr als
1 mm unter der Hülle trifft, steckt in einer Öffnung: Liegt dort
innerhalb von 0,7 mm ein zweites Außenteil oder eine Dichtung, ist es
eine Fuge mit Lippe oder Dichtung dahinter, sonst ein Loch und damit
ein Leck. Der Gegentest mit den früheren Kernlöchern in der Front muss
Lecks finden.

Geprüft wird mit jeder der drei Platten. Mit Alu und Stein zählen
Unterrahmen, Deckplatte und Kleberfuge zur Außenhaut.

Geschützt sind Spritzer und übergelaufene Flüssigkeit auf der Platte:
Sie läuft über den Kragen nach außen, die Schürze der Platte liegt
darüber, und alle Fugen haben innen eine Lippe ohne geraden Weg. Nicht
geschützt ist das Gerät unter dem Wasserhahn oder in einer Pfütze: Die
Fugen sind 0,2 mm offen und nicht gedichtet, nur Glas und Knick haben
Schaumband. Die USB-Buchse ist offen, sie liegt 13,4 mm über dem Tisch.
Das Nadelloch für den Reset liegt waagerecht in der Rückwand, Mitte
15,3 mm über dem Tisch; Treffer darin zählt der Regentest als gewollte
Öffnung, wie bei der Buchse. Die Schlitze des Lautsprechers liegen unten,
3,6 mm über dem Tisch; Wasser, das unter das Gerät läuft, erreicht die
Membran.

Unter dem Lastende hat der Boden ein Langloch (Ø 13,5 mm Enden) und zwei
Löcher (Ø 7 mm) für den Inbus der Anschläge. Durch sie kommt Wasser, das
unter dem Gerät steht, ins Innere, wie bei den Schlitzen des
Lautsprechers.

Der Akku sitzt in einem Fach innen auf dem Boden. Um ihn zu tauschen,
wird der Boden abgeschraubt. Ein Deckel in der Unterseite wäre schneller
erreichbar, hätte aber eine Fuge ins Innere genau dort, wo Wasser auf
der Arbeitsplatte steht.

## Offene Punkte

- Flachkabel am Muster: ob die Falten über 4 mm Radius flach genug
  liegen und die Schlaufe stehen bleibt, ob die 3,5 mm im Stecker
  stimmen, und ob das Kabel beim Aufsetzen der Haube in den Bogen
  unter der Platine findet.
- Reset am Muster: ob die Zunge den Stößel trifft und schaltet, bevor die
  Stege anliegen. Ruheluft 0,1 mm und Hub 0,2 mm liegen in der
  Größenordnung der Toleranzen von Druck, Domen und Lötlage. Mit
  Büroklammer und SIM-Nadel probieren.
- Lautsprecher am Muster: ob die Klemmrippen ihn ohne Schnarren halten,
  ob die Auflage dicht ist und wie laut er durch die Schlitze ist.
- Am gedruckten Teil zu prüfen: Maßhaltigkeit der 0,2-mm-Fugen,
  Haltekraft der Magnete, Sitz des Displays ohne Druck aufs Glas,
  Pressung der Schaumbänder, Durchbiegung an der Ecke, Verdrehen des
  Bodens, Steckkraft an der USB-Buchse, Halt der Gewindeeinsätze.
- Lochbild und Durchbiegung der Zelle am gelieferten Teil nachmessen.
  Die Durchbiegung bestimmt den Winkel beim Einstellen des Anschlags.
- Bügel am gelieferten Profil: Biegeradius innen (gerechnet 3 mm), ob
  "40 × 40 × 3" Steg 40 und Schenkel 40 bedeutet, Steifigkeit mit
  Messuhr unter Last am Anschlag (gerechnet 42 000 N/mm).
- Boden bei Stößen: Mit Anschlag aus Stahl geht die Kraft eines Stoßes
  (gerechnet bis 5 kN, mit starrem Boden als Obergrenze) über den Boden
  in die Füße. Ob der gedruckte Boden das aushält, zeigt erst ein
  Fallversuch.
- Kleber auf PETG: Abziehversuch an einem gedruckten Probestück.
- Magnete: Hält die Steinplatte über Kopf (Ziel 17 N Abzugskraft)?
- Funk mit Aluplatte gegen PETG-Platte messen (RSSI, Durchsatz).

## Metallhaube (Variante)

![Metallhaube mit Steinplatte](../renderings/bilder/metall-studio-dreiviertel-stein.png)

Statt der gedruckten Haube (`gehaeuse`) eine aus Edelstahl 316L, im
Laserschmelzen gedruckt, glasperlgestrahlt und passiviert. Die
PETG-Haube bleibt der Standard. Verfahren, Preise, Antenne und alle
Folgen für das Gerät stehen in [docs/metallhaube.md](../docs/metallhaube.md),
die Maße im Abschnitt `[metallhaube]` von `masse.toml`.

```sh
python metallhaube.py                     # STEP und STL der Metallhaube, Stirnteil, Resethalter, Zusammenbau
python pruefen.py --haube metall          # wie oben, dazu die Regeln des Verfahrens
python pruefen.py --haube metall --platte petg --selbsttest reset        # muss scheitern
python pruefen.py --haube metall --platte petg --selbsttest metallkante  # muss scheitern
python regen.py --haube metall
python stoss.py --haube metall            # Stöße mit dem schwereren Gehäuse
python bilder.py --haube metall
```

| Datei | Inhalt |
|---|---|
| `metallhaube.py` | Metallhaube, Stirnteil, Resethalter, Erdung, Kleber in der Trennfuge; `baue()` wie in `zusammenbau.py` |
| `metallpruefung.py` | Regeln des Verfahrens und die Prüfungen, die mit der Metallhaube anders gelten |

| Teil | Herstellung | Gewicht |
|---|---|---|
| `gehaeuse` aus 316L | SLM, Deck oben auf der Bauplatte, 208 × 169 × 46 mm, Wand 2,5 mm | 681 g |
| `stirnteil` | PETG, kopfüber, Deck auf dem Bett, 2 h 40 min | 24,1 g |
| `resethalter` | PETG, Platte auf dem Bett, 1 min | 0,05 g |

In `ausgabe/`: `haube-metall.step` (fertig), `haube-metall-druck.stl` und
`.step` (mit 0,3 mm Aufmaß auf den Frässflächen, kleineren Bohrungen und
Opfersteg, in Baulage), `stirnteil.step/.3mf`, `resethalter.step/.3mf`,
`zusammenbau-blende[-alu|-stein]-metall.step` und die Prüfberichte
`pruefung-*-metall.json`, `pruefung-metallhaube-verfahren.json`.

Zusammenbau, wo er von oben abweicht:

1. Haube nacharbeiten (docs/metallhaube.md, Nacharbeit).
2. Stirnteil an die Haube kleben: Fix ALL Flexi dünn auf die Stirnfläche
   der Haube und in den Falz, Stirnteil mit seinen Zungen innen an die
   Seitenwände schieben, Fuge 0,4 mm mit einer Fühlerlehre setzen.
   Überschuss abziehen, die Fuge bleibt oben 0,8 mm offen. 24 h
   aushärten.
3. Resethalter mit Sekundenkleber innen an die Rückwand kleben, die
   Zunge mittig hinter dem Nadelloch.
4. Polyimidband innen auf die Rückwand hinter der Rückplatine.
5. Litze (0,25 mm², 120 mm) an TP4 der Rückplatine und an eine Ringöse
   M3 löten. Beim Aufsetzen der Haube die Öse unter den Dom hinten
   mittig legen; die Schraube von unten klemmt sie.
6. Sonst wie oben. In Schritt 1 kommen von den zehn Einsätzen des
   Gehäuses nur die zwei in die vorderen Dome des Stirnteils, die acht
   Dome der Metallhaube haben geschnittenes M3. In Schritt 13 wird die
   Metallhaube mit angeklebtem Stirnteil gesetzt.
