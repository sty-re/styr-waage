# Befunde am Modell der Styr-Waage

Sichtprüfung der unveränderten Geometrie aus `gehaeuse\` (Variante `blende`, Stand 40 Teile, Commit `f5daea1`) anhand der gerenderten 2400-px-Bilder und 1:1-Ausschnitte. Am Modell selbst wurde nichts verändert.

Die fünf Befunde aus der ersten Runde (durchstochene Kernlöcher in der Frontfläche, scharfe Kante und seitliche Stufe an der Decklippe, eng liegende Bodenbohrungen und offene M6-Durchbrüche, kantige Zahnübergänge am früheren 35-mm-Knopf sowie der schmale Querschlitz unter der USB-C-Öffnung) sind im endgültigen Gehäusestand vollständig behoben und wurden gestrichen.

## 1. Geschlossener Platzhalterkörper der USB-C-Buchse und leicht sichtbare Platinenkante

![Nahaufnahme USB-C ohne Kabel](bilder/nah-usb-offen.png)

Die Gehäuseöffnung in der Rückwand (waagerechtes 9,4 × 3,7 mm Langloch mit umlaufender Fase) ist sauber ausgeformt und nimmt einen regulären USB-C-Stecker mittig ohne Kollision auf ([nah-usb-kabel.png](bilder/nah-usb-kabel.png)).

Das als Zukaufteil modellierte Bauteil `usb_buchse` ist im CAD jedoch als massiver, nach außen geschlossener Extrusionskörper ohne Stecköffnung und Mittelzunge ausgeführt und liegt 0,3 mm hinter der Außenwand (`y = 129,7 mm`). In der Makroaufnahme wirkt die Öffnung dadurch optisch verschlossen. Außerdem blitzt in den beiden unteren Rundungen des Langlochs knapp der grüne Rand der Rückplatine (`rueckplatine`) durch.

## 2. Schematische Kabelgeometrie im Explosionsbild

![Explosionsbild](bilder/explosion.png)

Die Platzhalterkabel (`kabel_zelle`, `kabel_akku`, `kabel_rueck`) sind als geknickte Zylinder-Kugel-Segmente modelliert. Im zusammengebauten Gerät liegen sie vollständig verdeckt im Inneren, im Explosionsbild sind sie am Boden als vereinfachte Platzhalter erkennbar.

## Geprüft ohne Beanstandung

- Glatte, geschlossene Frontfläche ohne Durchstiche; Display und 40-mm-Knopf sitzen als Gruppe mittig ([studio-vorn-graphit.png](bilder/studio-vorn-graphit.png), [nah-display-knopf.png](bilder/nah-display-knopf.png)).
- Bündiger Sitz des Deckglases (`n_glas = 0`) mit gleichmäßigem Spalt und sichtbarem schwarzem Glasrand ([nah-display-knopf.png](bilder/nah-display-knopf.png)).
- Bündige 0,2-mm-Fuge zwischen schwarzer Front und Graphit-Gehäuse ohne Überstände oder Stufen ([nah-fuge-front.png](bilder/nah-fuge-front.png), [studio-seite-graphit.png](bilder/studio-seite-graphit.png)).
- Gleichmäßiger Schattenspalt zwischen Wiegeplatte und Gehäuse ohne Versatz ([nah-fuge-platte.png](bilder/nah-fuge-platte.png)).
- 40-mm-Drehknopf mit sauberer feiner Rändelung und gleichmäßiger oberer Fase ([nah-drehknopf.png](bilder/nah-drehknopf.png)).
- Aufgeräumte Unterseite mit bündigen Kappen, klarem Akkudeckelspalt und vier eben auf `z = 0` stehenden Gummifüßen ([studio-unten-graphit.png](bilder/studio-unten-graphit.png), [studio-hinten-unten-graphit.png](bilder/studio-hinten-unten-graphit.png)).

## Materialabgleich Runde 4 (FDM-PETG, Vorher und Nachher)

Überarbeitung des PETG-Materials in [szene.py](szene.py) nach den realen Drucklagen aus `gehaeuse/README.md`: 0,20-mm-Schichtlinien entlang der jeweiligen `druck_achse` (Gehäuse und Platte waagerecht, Front und Drehknopf parallel zur 30-Grad-Front), Glanzlicht-Anisotropie quer zu den Schichten, dezente Schicht-zu-Schicht-Extrusionsvarianz für moiréfreie Lesbarkeit bei 2400 px, weiche matte PEI-Bettstruktur auf allen Bettflächen (Front, Deck, Plattenoberseite, Knopfstirnseite, Bodenunterseite), dezente 45-Grad-Bahnen auf Top-Layern und eine kaum sichtbare Z-Naht an der hinteren linken Rundung.

### Dreiviertelansicht Graphit (1:1-Ausschnitt, 2400×1600)

| Vorher (Runde 3, Spritzguss-Eindruck) | Nachher (Runde 4, 0,2-mm-FDM-PETG) |
|---|---|
| ![Vorher Graphit](befunde/material-dreiviertel-graphit-vorher.png) | ![Nachher Graphit](befunde/material-dreiviertel-graphit-nachher.png) |

### Dreiviertelansicht Weiß (1:1-Ausschnitt, 2400×1600)

| Vorher (Runde 3) | Nachher (Runde 4, RAL 9003 mit feinen Schichtlinien) |
|---|---|
| ![Vorher Weiß](befunde/material-dreiviertel-weiss-vorher.png) | ![Nachher Weiß](befunde/material-dreiviertel-weiss-nachher.png) |

### Nahaufnahme Fuge Front und Gehäuse (1:1-Ausschnitt, 2400×1600)

| Vorher (Runde 3) | Nachher (Runde 4, unterschiedliche Druckrichtungen an der Fuge) |
|---|---|
| ![Vorher Nahaufnahme](befunde/material-nah-fuge-front-vorher.png) | ![Nachher Nahaufnahme](befunde/material-nah-fuge-front-nachher.png) |

## Alu- und Steinplatte (2026-12-21)

Sieben Bilder mit den Plattenvarianten, Geometrie aus `gehaeuse/` mit `--platte alu` und `--platte stein`. Die Materialien sind in [szene.py](szene.py) neu: `mat_eloxal` (naturfarben eloxiert, gestrahlt, gleichmäßig matt) und `mat_granit` (fast schwarz, feines graues Korn, seidenmatt).

- Erster Versuch: Das Alu zeigte mit anisotroper Spiegelung einen kreisförmigen Drehschliff, den eine gesägte und eloxierte Platte nicht hat. Ohne Anisotropie, mit feinem Rauheitsrauschen, wirkt es wie gestrahltes Eloxal.
- Erster Versuch Granit: grobe weiße Flecken wie Terrazzo. Jetzt feines Korn mit wenig Kontrast; aus der Entfernung wirkt die Platte schwarz, in der Nahaufnahme sieht man das Korn.
- In der Nahaufnahme ([nah-fuge-platte-stein.png](bilder/nah-fuge-platte-stein.png)) sind die 2-mm-Fase, die freistehende Unterkante (0,5 mm über dem Unterrahmen) und die Schürze mit Tropfkante zu sehen. Die Kleberfuge liegt im Schatten.
