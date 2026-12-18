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
