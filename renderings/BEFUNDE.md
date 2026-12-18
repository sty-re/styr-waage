# Befunde am Modell der Styr-Waage

Sichtprüfung der unveränderten Geometrie aus `gehaeuse\` (Variante `blende`, Stand 37 Teile) anhand der gerenderten 2400-px-Bilder. Am Modell selbst wurde nichts verändert.

## 1. Durchstochene Kernlöcher in der sichtbaren Frontfläche

![Nahaufnahme Display und Knopf](bilder/nah-display-knopf.png)
![Ansicht von vorn Graphit](bilder/studio-vorn-graphit.png)
![Nahaufnahme Drehknopf](bilder/nah-drehknopf.png)

Auf der Vorderseite der schwarzen Front-Haube sind rund um das Display mehrere kleine runde Löcher sichtbar (links, unten, rechts unten und oben rechts neben dem Displayausschnitt). Die Kernlöcher der rückseitigen Klemmrahmen-Dome (`RAHMEN_DOME`) scheinen bis durch die Außenhaut der Front zu reichen. Auf einer glatten, geschlossenen Bedienfläche in der Küche können dort Feuchtigkeit und Mehl eindringen.

## 2. Scharfe Kante und seitliche Stufe an der oberen Decklippe

![Nahaufnahme Fuge zwischen Wiegeplatte und Gehäuse](bilder/nah-fuge-platte.png)
![Seitenansicht Graphit](bilder/studio-seite-graphit.png)

Die 1,2 mm dünne Dachziegel-Lippe am Knick zwischen Gehäuse und Haube endet nach vorn als dünne, spitze Kante und erzeugt am seitlichen Übergang zur Front-Schürze eine kleine Kerbe bzw. Stufe. Beim Drucken und im Küchenalltag ist diese dünne Kante anfällig für Abplatzen oder Schmutzansatz.

## 3. Eng beieinander liegende Bohrungen an den vorderen Bodenecken

![Unterseite Graphit](bilder/studio-hinten-unten-graphit.png)
![Unterseite Weiß](bilder/studio-hinten-unten-weiss.png)

An den vorderen Ecken der Bodenplatte liegen jeweils zwei kleine Senkungen bzw. Bohrungen sehr dicht nebeneinander nah am Außenrand. Der Steg dazwischen ist schmal. Daneben liegen die beiden offenen M6-Durchbrüche für die Wiegezelle sowie die umlaufenden M3-Senkungen sichtbar in der Bodenfläche.

## 4. Kantige Zahnübergänge am Drehknopf

![Nahaufnahme Drehknopf](bilder/nah-drehknopf.png)

Die 30 rechteckig geschnittenen Griffrillen treffen ohne eigene Verrundung auf die obere 45°-Fase des Knopfs. In der Makroansicht entstehen dadurch kleine spitze Zähne am oberen Rand.

## 5. Schmaler Querschlitz unter der hinteren USB-C-Öffnung

![Unterseite Graphit](bilder/studio-hinten-unten-graphit.png)

Die Verlegung der USB-C-Buchse auf die Rückwand wirkt wesentlich ruhiger als die frühere seitliche Öffnung. Direkt unterhalb des ovalen USB-C-Durchbruchs ist in der Rückwand eine schmale waagerechte Linie bzw. kleine Schattenfuge sichtbar.

## 6. Schematische Kabelgeometrie im Explosionsbild

![Explosionsbild](bilder/explosion.png)

Die Platzhalterkabel (`kabel_zelle`, `kabel_akku`, `kabel_rueck`) sind als gerade Zylinder-Kugel-Segmente mit Knicken modelliert. Im zusammengebauten Zustand liegen sie vollständig verdeckt im Inneren, im Explosionsbild sind sie als vereinfachte Platzhalter erkennbar.

## Geprüft ohne Beanstandung

- Fuge zwischen Wiegeplatte und Gehäuse: gleichmäßiger, sauberer Schattenspalt ohne Versatz ([nah-fuge-platte.png](bilder/nah-fuge-platte.png), [studio-seite-graphit.png](bilder/studio-seite-graphit.png)).
- Display-Ausschnitt in der Frontblende: aktive Fläche sitzt exakt mittig hinter der Fase, kein ungewollter Spalt ([nah-display-knopf.png](bilder/nah-display-knopf.png)).
- Stand auf den vier Gummifüßen: alle vier Füße stehen eben auf `z = 0`, keine schwebenden Teile ([studio-seite-graphit.png](bilder/studio-seite-graphit.png)).
