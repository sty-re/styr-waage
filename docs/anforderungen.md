# Anforderungen

Stand 2026-12-21. Jede Zahl hier ist eine Forderung an das Gerät. Ob die
gewählten Teile sie erreichen, rechnen [bauteile.md](bauteile.md) und
[zukaufteile.md](zukaufteile.md) vor. Was davon gemessen ist, steht im
Bericht der jeweiligen Baustufe, nicht hier.

## Wiegen

| Größe | Forderung | Warum dieser Wert |
|---|---|---|
| Bereich | 0 bis 5000 g | Eine Rührschüssel mit Teig wiegt 2 bis 3 kg, ein Topf mit Wasser mehr. |
| Anzeige | Schritte von 1 g | Salz und Hefe werden in Gramm angegeben. Feiner zeigt keine Haushaltswaage dieser Bauart ehrlich an. |
| Ruhe der Anzeige | Die letzte Stelle steht. Rauschen Spitze zu Spitze höchstens 0,3 g bei ruhender Last | Erst unter einem Drittel der Stufe springt die Anzeige nicht mehr zwischen zwei Werten. |
| Genauigkeit bei 20 °C nach Abgleich | ±2,5 g bis 2,5 kg, ±0,1 % des Werts darüber (±5 g bei 5 kg) | Backrezepte vertragen 1 % Abweichung. Die Forderung liegt darunter und ist mit einer 8-kg-Zelle der Klasse C2 erreichbar: Gesamtfehler und Kriechen ergeben bei 2 kg 2,0 bis 2,3 g ([zukaufteile.md](zukaufteile.md)). |
| Temperatur | 15 bis 35 °C: Nullpunkt wandert höchstens 4 g, Kennwert höchstens 0,1 % (5 g bei 5 kg) | Küche im Winter bis neben dem Herd. Die 8-kg-Zelle der Standardbestückung wandert bis 3,6 g, der Wandler 0,4 g. Der Nullpunkt wird bei jedem Einschalten und in Ruhe nachgeführt, beim Wiegen zählt die Wanderung deshalb kaum. |
| Eckenlast | 1 kg, 60 mm neben der Mitte: Abweichung höchstens 2 g | Niemand stellt die Schüssel genau in die Mitte einer 192 × 174 mm großen Platte. |
| Kriechen | höchstens 2 g in 10 min bei 2 kg | Teig steht beim Abwiegen der nächsten Zutat auf der Waage. |
| Einschütten | Die Zahl folgt dem Gewicht mit höchstens 150 ms Verzug | Sonst schüttet man über das Ziel hinaus. Braucht mindestens 40 Messungen je Sekunde. |
| Einschwingen | 0,5 s nach dem Ende einer Laständerung steht die Zahl innerhalb ±1 g des Endwerts | Bis dahin hat man den Löffel abgelegt. |
| Überlast | Anzeige "Zu schwer" ab 5100 g und sobald die Zelle mehr als 7200 g über dem leeren Träger trägt (90 % der Nennlast). Anschlag nach unten bei 7,6 kg Last auf der Zelle (95 % der Nennlast von 8 kg, Platte und Träger eingerechnet), nach oben bei 0,5 mm Weg (77 %), beide im Stahlbügel unter der Zelle; Fangbolzen gegen Kippen, Abheben und zur Seite. In jedem Lastfall unten bleibt die Zelle mit jeder Platte unter 120 % ihrer Nennlast, nach unten wie nach oben | Mit der schwersten Platte trägt die Zelle bei 5100 g netto 6,44 kg, darüber muss der Anschlag liegen. Die Standardzelle verträgt 120 % (9,6 kg) ohne bleibenden Fehler, die C3-Zellen 150 %. |
| Tara | Jederzeit, auf jedes Gewicht im Bereich, mit einem Druck auf den Knopf | Zutat für Zutat in dieselbe Schüssel. |
| Nullpunkt | Die Waage lernt das Gewicht jeder Platte einmal, bis zu drei Platten. Beim Einschalten gilt das aufliegende Gewicht als null, wenn es ruht und höchstens 100 g von einer gelernten Platte abweicht. Sonst gilt der gespeicherte Nullpunkt der zuletzt erkannten Platte. Eine Platte wählt niemand aus | Wer mit Schüssel einschaltet, will die Schüssel sehen können. Die drei Platten wiegen 121, 477 und 1130 g, mindestens 356 g auseinander: Die Fenster von ±100 g überlappen nicht. |
| Abgleich | Mit einem bekannten Gewicht zwischen 500 g und 5 kg, am Gerät, ohne Rechner | Wiegezellen streuen im Kennwert um einige Prozent. |
| Platte lernen | Am Gerät, ohne Rechner: Platte abnehmen, der leere Träger gilt als Bezug, dann jede Platte einmal auflegen. Liegt eine neue Platte weniger als 200 g neben einer gelernten, lehnt die Waage sie ab | Die Waage erkennt die Platte am Gewicht. Fenster von ±100 g dürfen sich nicht überlappen. |

Lastfälle für Stöße, gerechnet von `gehaeuse/stoss.py`, Ergebnisse in
[zukaufteile.md](zukaufteile.md), Abschnitt 7:

| Lastfall | Zahlen |
|---|---|
| Mehlpaket fällt aus der Hand | 1 kg aus 10 cm auf die Platte |
| Topf wird hart abgesetzt | 3 kg, 0,3 m/s beim Aufsetzen (wie 5 mm freier Fall) |
| Glas oder Dose fällt | 0,5 kg aus 5 cm |
| Platte wird achtlos aufgelegt | Platte fällt aus 2 cm auf den Träger |
| Gerät wird hart abgesetzt | 2 cm freier Fall auf die Arbeitsplatte |
| Hand stützt sich auf die Platte | 300 N, ruhend |
| Gerät wird an der Platte getragen | Gehäuse hängt an der Platte, Ruck mit 3 g |

Nicht gefordert: Das Gerät fällt vom Tisch, harte Gegenstände fallen aus
mehr als 5 cm, jemand steht oder kniet auf der Waage oder klopft Fleisch
auf der Platte.

## Bedienung

| Größe | Forderung |
|---|---|
| Einschalten bis zur ersten Gewichtsanzeige | höchstens 1,5 s nach dem Druck auf den Knopf. Das WLAN verbindet sich danach im Hintergrund |
| Aufwachen durch Auflegen | ab 20 g, die Anzeige steht höchstens 2 s nach dem Auflegen. Die Firmware weckt ab 15 g, damit 20 g sicher wecken ([bauteile.md](bauteile.md)) |
| Display | hell (mindestens 500 cd/m²), aus 1,5 m Abstand lesbar, kapazitiver Touch, zeigt Fotos und Animationen |
| Drehknopf | Drücken ist Tara, im Kochschritt "weiter". Drehen wählt der Reihe nach jedes Element der Seite aus, das sich antippen lässt, Drücken löst es aus; nach 8 s ohne Drehen tariert der Knopf wieder. Bedienbar mit nassen oder bemehlten Händen |
| Ohne WLAN oder ohne Styr | Wiegt wie eine normale Küchenwaage: Gewicht, Tara, Abgleich. Nichts blockiert, nichts wartet auf das Netz |
| Einrichten | WLAN, Styr-Adresse und Koppelcode am Display, ohne App und ohne Rechner |
| Aktualisieren | Über WLAN, nie während gewogen oder gekocht wird ([schnittstelle.md](schnittstelle.md)) |

## Strom

| Größe | Forderung | Rechnung |
|---|---|---|
| Betrieb am Akku, Display an | mindestens 4 h bei 60 % Helligkeit | Der Akku hat 7,4 Wh. Display, Rechner und WLAN brauchen zusammen etwa 1,2 bis 1,5 W. 4 h sind rund acht Kochabende ohne Laden |
| Schlafen (weckt durch Knopf oder Last) | mindestens 3 Monate | Mittlerer Strom unter 0,9 mA. Die Waage misst im Schlaf einmal je Sekunde kurz nach |
| Aus (weckt nur der Knopf) | unter 20 µA aus dem Akku | Dann entlädt sich der Akku schneller selbst als die Platine ihn leert |
| Laden | über USB-C mit 5 V, voll in etwa 4,5 bis 5,5 h, Betrieb dabei möglich | 2000 mAh mit 0,5 A, Rechnung unten |
| Tiefentladung | Die Platine trennt den Akku unter 3,0 V. Der Akku hat zusätzlich seine eigene Schutzplatine | |

Ladezeit, wie die Platine gebaut ist (platine/README.md): Der Lader TP4056
lädt mit 425 bis 575 mA (2,2 kΩ an PROG) und beendet die Ladung, wenn der
Strom in der Spannungsphase auf ein Zehntel davon gefallen ist. Ein
2000-mAh-Akku ist damit in **etwa 4,5 bis 5,5 Stunden** voll: rund 3 bis
4 h mit konstantem Strom bis 4,2 V, dann 1 bis 1,5 h, bis der Strom unter
etwa 50 mA fällt. Das Gerät läuft dabei aus USB, nicht aus dem Akku, und
verlängert die Ladezeit nicht. Mehr Strom geht nicht sinnvoll: Ein
USB-2-Anschluss am Rechner gibt 500 mA für Lader und Gerät zusammen, und
der Linearlader setzt die Differenz zwischen 5 V und Akkuspannung in
Wärme um, bei 0,5 A schon 0,65 W, bei 1 A 1,3 W im geschlossenen Gehäuse.

Die Waage schläft nach 3 Minuten ohne Laständerung und ohne Berührung
ein (einstellbar). Im Kochmodus bleibt sie wach, solange die
Kochsitzung läuft. Beim Aufnehmen schläft sie am Akku nach 20 Minuten,
dann weckt auch eine Berührung. Nach 12 Stunden Schlaf schaltet sie sich ganz aus.

## Umgebung und Bau

- Küche: 10 bis 40 °C im Betrieb, Mehlstaub, Spritzwasser von oben,
  feuchte Hände. Kein Untertauchen. Die Wiegeplatte geht ohne Werkzeug
  ab und wird von Hand gespült.
- Drei Wiegeplatten mit demselben Umriss (192 × 174 mm) auf demselben
  Träger: gedruckt aus PETG, Aluminium 4 mm eloxiert, Granit 10 mm. Alu
  und Stein sind auf einen gedruckten Unterrahmen geklebt. Jede Platte
  passt ohne Werkzeug und ohne Einstellung.
- Alle Gehäuseteile aus dem FDM-Drucker (Alu- und Steinplatte sind
  Zukaufteile), ohne Stützen, auf einem
  Druckbett ab 300 × 300 mm.
- Zwei Platinen, je einseitig bestückt, nur Teile aus dem Bestand von
  JLCPCB: die Hauptplatine mit Standard-Bestückung (das Modul gibt es nur
  dort), die Rückplatine mit Economic. Von Hand gelötet wird nur, was in der Liste
  "von Hand" steht.
- Zusammenbau mit einer Schraubensorte, soweit die Wiegezelle es
  zulässt. Gewindeeinsätze nur dort, wo mehrfach geöffnet wird (Boden,
  wegen des Akkus).
- Funk: WLAN 2,4 GHz, direkt zum Styr-Server. Kein Bluetooth, kein
  fremder Dienst.

## Was nicht gefordert ist

- Keine Eichfähigkeit. Die Waage ist kein Handelsmessgerät.
- Keine Nährwerte, keine eigene Rezeptdatenbank: Rezepte bleiben in Styr.
- Kein Betrieb unter 10 °C oder im Freien.

## Variante Metallhaube

Mit der Haube aus Edelstahl ([metallhaube.md](metallhaube.md)) gilt
anders als oben:

| Forderung | Bisher | Mit Metallhaube | Warum |
|---|---|---|---|
| Fertigung der Gehäuseteile | alle aus dem FDM-Drucker, ohne Stützen | Haube im Laserschmelzen (316L), Stützen nur innen, Passflächen gefräst; alle übrigen Teile wie bisher | Metall druckt kein Heimdrucker; ±0,3 mm aus dem Druck sind mehr als die Fugen von 0,2 mm |
| Gewinde | Einsätze, wo mehrfach geöffnet wird | in der Haube M3 geschnitten, Einsätze nur im Stirnteil | Einschmelzgewinde gehen in Metall nicht |
| Funk | Antenne mit 15 mm Freiraum zur Aluplatte | 15 mm Freiraum auch zur Haube: Metall endet 19 mm hinter dem Knick, davor PETG | Metall um die Antenne verstimmt und schirmt ab |
| Erdung | keine | Haube an GND über TP4 der Rückplatine | Entladungen auf die Haube gehen definiert ab |
| Gewicht | etwa 1,48 bis 2,48 kg | etwa 2,05 bis 3,05 kg | Haube 681 g und Stirnteil 24 g statt 135 g; die Zelle trägt sie nicht |
