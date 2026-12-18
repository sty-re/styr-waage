# Schnittstelle zwischen Waage und Styr

Fassung 1, Stand 2026-12-18. Dieses Dokument ist die gemeinsame Vorlage
für die Firmware (`firmware/`) und für die Serverseite im Styr-Repo
(eigener Pull Request). Wer eine Seite ändert, ändert zuerst hier.

## Grundsätze

- Die Waage spricht nur mit dem Styr-Server, über WLAN, mit HTTP und JSON
  (UTF-8). Kein Bluetooth, kein fremder Dienst.
- Die Waage bucht nichts. Sie meldet Gewichte und Tastendrücke. Was
  daraus im Vorrat wird, entscheidet Styr und bucht es über `buchen()`
  in `lib/server/vorrat.ts`, im Namen der Person, die es am Telefon
  bestätigt.
- Die Waage wiegt auch ohne Styr. Fällt die Verbindung weg, bleibt sie
  eine Küchenwaage mit Tara. Sie hebt keine Meldungen für später auf:
  Ein Gewicht von vor fünf Minuten ist wertlos.
- Zeiten gehen als Rest in Millisekunden über die Leitung, nie als
  Uhrzeit, wie im Mitkochen (`lib/server/kochen.ts`). Die Waage hat
  keine gestellte Uhr; nur um nachts zu aktualisieren, liest sie den
  `Date`-Kopf der Antworten (siehe Aktualisieren).
- Styr rechnet keine Einheiten um. Ein Ziel bekommt die Waage nur für
  Zutaten in g oder kg (kg wird als g übertragen, das ist dieselbe
  Größe). Für "2 EL" oder "200 ml" gibt es kein Ziel.
- Alle Wege liegen unter `/waage/v1/`. Fehler kommen wie unter `/api/`
  als `{ "fehler": "Text für den Menschen" }` mit passendem Status.

## Erreichbarkeit: offen, vor dem Einbau zu entscheiden

Styr hängt heute nur im Tailnet (`styr.goose-stonecat.ts.net`,
Sidecar `styr-ts`, kein Port im LAN). Ein ESP32 kann dem Tailnet nicht
beitreten. Die Waage braucht deshalb eine Adresse im Hausnetz.

Vorschlag: ein vierter Container `styr-waage-tor` (Caddy) auf
`docker-b`, der im LAN einen Port öffnet und **nur** `/waage/v1/*` an
`styr:3000` weiterreicht. Alles andere beantwortet er mit 404. Damit ist
aus dem LAN nichts erreichbar außer dieser Schnittstelle, und die
verlangt den Geräteschlüssel.

- Mit TLS: Caddy stellt ein Zertifikat seiner eigenen CA aus. Die Waage
  lässt sich die CA beim Einrichten von einem Menschen bestätigen und
  verlangt sie danach bei jeder Verbindung (siehe Zertifikat). Der
  Schlüssel der Waage ist so im WLAN nicht mitzulesen. Das ist der
  Vorschlag.
- Ohne TLS: einfacher, aber der Schlüssel geht im Klartext durchs WLAN.

Voraussetzung ist, dass `docker-b` vom WLAN der Küche aus erreichbar
ist. Steht `docker-b` in einem anderen Netz als die Küche, braucht es
eine Route oder das Tor auf einem Rechner im Küchennetz. Das weiß das
HomeLab-Repo, nicht dieses.

Die Firmware nimmt jede Adresse der Form `http://host:port` oder
`https://host:port`.

## Zertifikat

Gilt nur für `https://`. Eine Kette, die gegen den öffentlichen Bestand
(ESP-IDF-Zertifikatsbündel) gilt, braucht nichts davon: Die Waage
koppelt gleich und speichert keine CA.

```
GET /waage/v1/ca   → das Wurzelzertifikat der CA als PEM, ohne Schlüssel
```

Caddy schickt seine Wurzel nicht in der Kette mit, nur Blatt und
Zwischenzertifikat. Das Zwischenzertifikat lebt bei `tls internal` nur
sieben Tage, die Wurzel zehn Jahre. Deshalb hängt die Waage an der
Wurzel und holt sie über diesen Weg. Styr beantwortet ihn aus der Datei
in `WAAGE_CA_DATEI`, das ist Caddys `pki/authorities/local/root.crt`,
schreibgeschützt eingebunden; das Tor reicht ihn durch wie jeden Weg
unter `/waage/v1/`. Genau ein Zertifikat, selbst signiert,
`Content-Type: application/x-pem-file`. Ohne Schlüssel offen wie das
Koppeln. Ohne `WAAGE_CA_DATEI` antwortet Styr `404`.

Beim Einrichten, nach der Adresse und vor dem Koppelcode:

1. Die Waage ruft `/waage/v1/ca` mit dem öffentlichen Bestand auf. Kommt
   der Handschlag zustande, ist die Kette öffentlich: weiter zum
   Koppelcode.
2. Sonst holt sie `/waage/v1/ca` ohne Prüfung. Über diese Verbindung
   geht nichts außer diesem Abruf, kein Schlüssel, kein Koppelcode.
3. Sie ruft `/waage/v1/ca` noch einmal auf, jetzt mit der geholten
   Wurzel als einziger CA und mit Prüfung des Namens aus der Adresse.
   Scheitert das, zeigt sie "Zertifikat nicht prüfbar" und bleibt auf
   der Adresse.
4. Sie zeigt den Fingerabdruck der Wurzel: SHA-256 über die DER-Form,
   64 Zeichen in Großbuchstaben, in 16 Gruppen zu vier, vier Zeilen zu
   vier Gruppen:

   ```
   3F2A 9C11 07BE D4E0
   5B88 61C3 FA02 4D97
   19E6 70AB 33C8 5E04
   8D21 B76F 920C E54A
   ```

5. Der Mensch vergleicht mit der Koppelseite in Styr. Der Knopf
   bestätigt, "Abbrechen" verwirft die CA und führt zurück zur Adresse.
6. Gekoppelt wird über eine Verbindung, die nur diese CA gelten lässt.
   Gelingt das Koppeln, legt die Waage die CA zusammen mit dem
   Schlüssel im NVS ab. Eine bestätigte CA ohne gelungenes Koppeln
   ändert an einer bestehenden Kopplung nichts.

Danach verlangt die Waage genau diese CA für jede Verbindung: Kanal,
Melden, Fotos, Firmware. Der öffentliche Bestand zählt dann nicht mehr.
Lehnt TLS das Zertifikat ab, zeigt die Waage einmal die Seite
"Zertifikat geändert" mit "Neu koppeln" (führt zur Adresse) und
"Wiegen". Danach steht "Zertifikat geändert" über der Zahl, bis eine
Verbindung wieder durchkommt oder neu gekoppelt ist. An Styr geht in
der Zeit nichts. Ohne eigene CA heißt dieselbe Lage "Zertifikat
ungültig". Neues Koppeln über `http://` oder mit öffentlichem
Zertifikat löscht die gespeicherte CA.

Was Styr dafür zeigt: Auf der Koppelseite (Einstellungen › Waagen ›
Koppeln) steht unter dem Code "Fingerabdruck" mit derselben
Zeichenfolge in derselben Aufteilung, berechnet aus derselben Datei, die
`/waage/v1/ca` ausliefert. Ohne `WAAGE_CA_DATEI` zeigt Styr keinen
Fingerabdruck. Das Zertifikat des Tors muss
den Namen oder die IP aus der Adresse tragen, mit der die Waage
eingerichtet wird.

Erneuert Caddy seine Wurzel (alle zehn Jahre, oder wenn sein
Datenordner verloren geht), muss jede Waage neu gekoppelt werden.

## Koppeln

Wie bei der Scanstation (`lib/server/station_geraet.ts`), mit eigenem
Schlüssel statt Cookie.

1. Styr › Einstellungen › **Waagen** › "Neue Waage" (Name). Jede
   angemeldete Person darf das.
2. **Koppeln** zeigt einen Code aus zehn Zeichen in zwei Gruppen
   (`ABCDE-FGH23`), Alphabet `ABCDEFGHJKLMNPQRSTUVWX23456789`. Er gilt
   einmal und zehn Minuten. Gespeichert ist nur sein Hash.
3. An der Waage: Einstellungen › WLAN, dann die Adresse, bei einer
   eigenen CA den Fingerabdruck bestätigen (siehe Zertifikat), dann den
   Code.
4. Die Waage schickt:

   ```
   POST /waage/v1/koppeln
   { "code": "ABCDEFGH23", "fassung": "1.0.0", "platine": "testboard", "geraet": "a1b2c3d4e5f6" }
   ```

   `geraet` ist die MAC des Moduls in Hex, nur zur Anzeige in Styr.
   `platine` ist das Kennzeichen der Platine (siehe Aktualisieren).
   Antwort `200`:

   ```
   { "schluessel": "styrw_<32 Zeichen base64url>", "waage": { "id": "<uuid>", "name": "Küche" } }
   ```

   `404` mit `fehler`, wenn der Code nicht (mehr) gilt. Höchstens fünf
   Versuche je Minute und Absender, danach `429`.
5. Die Waage legt den Schlüssel im verschlüsselten NVS ab und schickt
   ihn ab jetzt bei jedem Aufruf als `Authorization: Bearer styrw_…`.
   In Styr liegt nur der Hash (SHA-256), wie bei der Station.

Der Schlüssel gilt nur unter `/waage/v1/`. Neu koppeln ersetzt ihn,
sobald der neue Code benutzt ist. Entfernen wirkt beim nächsten Aufruf:
`401`, die Waage zeigt dann "Nicht mehr gekoppelt" und wiegt weiter.

## Von Styr zur Waage: der Kanal

```
GET /waage/v1/live
Accept: text/event-stream
```

Server-Sent Events. Anders als `/live` für Browser trägt dieser Kanal
den Inhalt selbst: Die Waage ist keine Seite, die danach etwas laden
könnte, und ein zweiter Abruf kostet auf dem Gerät Zeit und Strom.

Gleich nach dem Verbinden und nach jeder Änderung kommt ein Ereignis
`stand` mit dem ganzen Stand. Alle 20 Sekunden kommt eine Kommentarzeile
(`: da`), damit beide Seiten einen toten Kanal bemerken. Die Waage
verbindet nach einem Abriss neu, erst nach 1 s, dann verdoppelt bis
30 s.

```
event: stand
data: {
  "nr": 418,
  "kochen": {
    "rezept": { "id": "<uuid>", "titel": "Pizzateig" },
    "seite": 3,
    "seiten": 9,
    "text": "Mehl und Salz in die Schüssel geben.",
    "bild": "/waage/v1/bild/schritt/<id>?b=800&h=480",
    "wiegen": [
      { "id": "<zutat-id>", "name": "Mehl", "ziel_g": 500, "erledigt": false },
      { "id": "<zutat-id>", "name": "Salz", "ziel_g": 10, "erledigt": false }
    ],
    "timer": [ { "id": "t1", "rest_ms": 532000, "laeuft": true } ]
  },
  "vorrat": null,
  "fassungen": { "testboard": "1.0.1", "platine-a": "1.1.0" }
}
```

- `nr` zählt bei jeder Änderung hoch. Die Waage verwirft einen Stand mit
  kleinerer oder gleicher Nummer. Ausnahme: Der erste Stand nach jedem
  Verbinden gilt immer, auch mit kleinerer Nummer. Styr kann neu
  gestartet sein und wieder bei 1 zählen.
- `kochen` ist `null`, wenn niemand kocht. Kochen mehrere Rezepte
  gleichzeitig, gilt das zuletzt geänderte.
- `seite` zählt ab 0 wie die Kochsitzung, die Zutatenseite ist Seite 0.
  Die Waage zeigt `seite + 1` von `seiten`. `text` ist der Satz der
  Seite, auf der Zutatenseite der Titel.
- Es gibt einen Stand und einen Vorratsauftrag für alle Waagen im Haus,
  nicht je Waage.
- `wiegen` sind die Zutaten dieser Seite in g, in der Reihenfolge des
  Rezepts. Leer, wenn die Seite nichts zu wiegen hat. `id` ist der
  Schlüssel, unter dem der Kochmodus die Zutat abhakt (`haken`).
  `erledigt` spiegelt den Haken. Hat eine Waage die Zutat mit `gewogen`
  abgehakt, trägt der Eintrag zusätzlich `gewogen_g`.
- `bild` fehlt, wenn der Schritt kein Foto hat oder das Foto kein JPEG
  ist. Ein progressives JPEG beantwortet der Server mit `415`. Die Adresse liefert ein
  JPEG, vom Server auf höchstens `b` × `h` verkleinert, Baseline (kein
  progressives JPEG, das kann der Dekoder der Waage nicht), höchstens
  150 kB. Die Adresse ändert sich, wenn sich das Foto ändert.
- `timer` sind die laufenden und angehaltenen Timer der Sitzung. Die
  Waage zeigt sie nur an, sie startet keine.
- `vorrat` ist `null` oder eine Bitte vom Telefon, etwas zu wiegen:

  ```
  "vorrat": { "auftrag": "<uuid>", "name": "Mehl Type 405", "bisher_g": 1000, "rest_ms": 110000 }
  ```

  Sie verfällt nach zwei Minuten ohne Gewicht.
- `fassungen` sind die Fassungen, die Styr bereithält, je Kennzeichen
  der Platine. Jede Waage liest nur ihre; fehlt ihr Kennzeichen, liegt
  für sie nichts bereit (siehe Aktualisieren).

## Von der Waage zu Styr: Meldungen

```
POST /waage/v1/melden
Content-Type: application/json
```

Eine Meldung je Aufruf, die Verbindung bleibt offen (Keep-Alive).
Antwort `200` mit `{ "nr": 419 }` (die Nummer des Stands danach) oder
`4xx` mit `fehler`. `gewogen` mit einer Zutat, die nicht zur Seite
gehört, und `angebot` mit einem abgelaufenen Auftrag bekommen `409`.
`weiter` und `zurueck` ohne Kochsitzung bekommen `200` und bewirken
nichts. Jede Meldung außer `gewicht` und `zustand` trägt eine `id` (zufällig, 16 Hex-Zeichen): Kommt sie zweimal an, zählt sie einmal. Die
Waage wiederholt eine Meldung höchstens dreimal im Abstand von 1 s und
zeigt dann "Styr antwortet nicht".

| `art` | Felder | Wirkung in Styr |
|---|---|---|
| `gewicht` | `g` (ganze Zahl, netto nach Tara), `stabil` (bool), `ueberlast` (bool) | Nur gemerkt, im Speicher. Der Kochmodus und das Vorratsblatt am Telefon zeigen es live. |
| `weiter` | `id`, `seite` (die Seite, die die Waage gerade zeigt) | Blättert die Kochsitzung auf `seite + 1`. Zeigt Styr schon eine andere Seite, passiert nichts. |
| `zurueck` | `id`, `seite` | Blättert auf `seite - 1`. |
| `gewogen` | `id`, `zutat` (die `id` aus `wiegen`), `g` | Hakt die Zutat in der Kochsitzung ab. Das Gewicht steht im Stand, gebucht wird nichts. |
| `kochen` | `id`, `rezept` (die `id` aus Entdecken) | Beginnt die Kochsitzung für dieses Rezept wie "Kochen" im Kochmodus, auf Seite 0. Läuft schon eine für dasselbe Rezept, geht sie dort weiter, wo sie steht. Danach trägt der Stand sie unter `kochen`. Ein unbekanntes Rezept bekommt `404`. |
| `beenden` | `id`, `rezept` | Beendet die Kochsitzung dieses Rezepts für alle, wie "Beenden" im Kochmodus. Offene Telefone zeigen "Die Waage „Küche“ hat das Kochen beendet." Anders als am Telefon fragt Styr danach nicht nach "Verbraucht" und bucht nichts. Läuft keine Sitzung für das Rezept, passiert nichts (`200`). Danach ist `kochen` im Stand `null`, wenn sonst niemand kocht. |
| `angebot` | `id`, `g`, `auftrag` (optional) | Bietet ein Gewicht für den Vorrat an. Mit `auftrag` gehört es zu der Bitte vom Telefon, ohne steht es fünf Minuten als "Auf der Waage: 412 g" auf der Vorratsseite bereit. |
| `zustand` | `akku` (0 bis 100), `laedt` (bool), `fassung`, `platine`, `rssi` | Für die Anzeige unter Einstellungen › Waagen. Alle 60 s und nach dem Verbinden. |

`gewicht` schickt die Waage nur, solange `kochen` oder `vorrat` nicht
`null` ist, höchstens viermal je Sekunde, und nur, wenn sich der Wert
um mindestens 1 g geändert hat oder `stabil` wechselt. `stabil` heißt:
Der Wert hat sich 0,5 s lang um weniger als 1 g bewegt.

### Was Styr mit einem Angebot macht

Das Telefon zeigt im Blatt einer Vorratszeile mit der Einheit g oder kg
"Mit der Waage wiegen". Das legt den Auftrag an, die Waage zeigt den
Namen und das Gewicht. Drückt jemand den Knopf (oder tippt am Telefon
"Übernehmen"), wird das Gewicht zum neuen Bestand der Zeile: Styr bucht
den Unterschied über `buchen()` mit der Quelle `waage` und der
angemeldeten Person, danach `vorrat_geaendert()`. Die Packung wird mit
ihrer Verpackung gewogen. Ein Leergewicht kann das Telefon vor dem
Übernehmen abziehen, die Waage kennt keines.

Ein Angebot ohne Auftrag bucht nichts. Es steht nur bereit, bis jemand
am Telefon eine Zeile dafür wählt.

## Entdecken

Am Gerät durch die Rezepte blättern, eins ansehen und das Kochen
beginnen. Auch für Kinder gedacht, deshalb nur lesen: Über diese Wege
lässt sich kein Rezept ändern oder löschen, und gebucht wird nichts.

```
GET /waage/v1/rezepte?ab=0&anzahl=20
```

```
{
  "gesamt": 42,
  "rezepte": [
    { "id": "<uuid>", "titel": "Pizzateig", "minuten": 45, "portionen": 4,
      "bild": "/waage/v1/bild/rezept/<id>?b=400&h=240" }
  ]
}
```

- Reihenfolge wie die Rezeptübersicht in Styr: nach dem Titel, bei
  gleichem Titel nach der `id`, damit die Seiten nicht springen.
- `ab` zählt ab 0, Standard 0. `anzahl` ist Standard 20 und höchstens
  50; mehr gilt als 50. Keine ganze Zahl ab 0 bekommt `400`.
- `gesamt` ist die Zahl aller Rezepte, für "Seite 2 von 3".
- `minuten` ist die Dauer, die im Rezept eingetragen ist, und fehlt ohne
  sie. `bild` fehlt, wenn das Rezept kein Foto hat oder das Foto kein
  JPEG ist.

```
GET /waage/v1/rezept/<id>
```

```
{
  "id": "<uuid>", "titel": "Pizzateig", "minuten": 45, "portionen": 4,
  "bild": "/waage/v1/bild/rezept/<id>?b=800&h=480",
  "zutaten": [ { "name": "Mehl", "menge": "500 g" }, { "name": "Salz" } ],
  "schritte": [
    { "text": "Teig 10 Minuten kneten.", "minuten": 10,
      "bild": "/waage/v1/bild/schritt/<id>?b=800&h=480" }
  ]
}
```

- `zutaten` in der Reihenfolge des Rezepts. `menge` ist fertiger Text,
  geschrieben wie in Styr ("500 g", "1,5 kg", "2 Dosen", "3"), und fehlt,
  wenn keine Menge steht.
- `schritte` sind die Schritte der Zubereitung, nicht die einzelnen
  Sätze der Kochseiten: An ihnen hängen die Fotos. `minuten` ist die
  Summe der Zeiten, die Styr im Text erkennt ("10 Minuten", "1 Stunde"),
  auf ganze Minuten gerundet; ohne Zeit fehlt es. Bei "10 bis 15
  Minuten" zählt die erste Zahl.
- Ein unbekanntes Rezept bekommt `404`.

```
GET /waage/v1/bild/rezept/<id>?b=800&h=480
```

Das Rezeptfoto unter denselben Regeln wie das Schrittfoto: Baseline-JPEG,
auf höchstens `b` × `h` verkleinert, höchstens 150 kB. `<id>` ist die
Id des Fotos, nicht die des Rezepts, die Adresse ändert sich also mit
dem Foto, und die Waage darf es behalten.

Kochen beginnt die Waage mit der Meldung `kochen` (siehe Meldungen).
Danach kommt der Stand mit `kochen` wie bei einer Sitzung, die am
Telefon begonnen wurde. Die Waage ist dabei keine Person: Mitteilungen
und "Ich mach das" hängen weiter nur an Menschen. Eine an der Waage
begonnene Sitzung bleibt zwei Stunden nach der letzten Handlung
bestehen, auch ohne Telefon. Beenden kann die Waage sie mit der Meldung
`beenden`, jedes Telefon mit "Beenden" im Kochmodus.

## Aktualisieren

```
GET /waage/v1/firmware/testboard            → { "fassung": "1.0.1", "groesse": 1482752, "sha256": "<hex>" }
GET /waage/v1/firmware/testboard/1.0.1.bin  → das Abbild, application/octet-stream, mit Range
```

Testboard und eigene Platine brauchen verschiedene Abbilder. Jede
Platine hat deshalb ein Kennzeichen: `testboard` (Waveshare) und
`platine-a` (die Platine aus `platine/`). Es steht als Projektname
`styr-waage-<kennzeichen>` in der App-Beschreibung des Abbilds
(`esp_app_desc_t`, `firmware/CMakeLists.txt`), höchstens 20 Zeichen aus
`a-z`, `0-9` und `-`. Die Waage liest es zur Laufzeit von dort und nennt
es beim Koppeln, im `zustand` und im Pfad der Firmware.

Die Firmware lädt eine angemeldete Person unter Einstellungen › Waagen
hoch. Platine und Fassung liest Styr aus dem Abbild: das Magic Byte
`0xE9`, das Magic Word `0xABCD5432` der App-Beschreibung bei Byte 32,
`version` bei 48 und `project_name` bei 80 (je 32 Byte mit Null am
Ende). Ein Abbild ohne bekanntes Kennzeichen oder mit einer Fassung, die
nicht aus drei Zahlen besteht, lehnt Styr ab. Sie liegt in der
Datenbank, wie die Rezeptbilder, damit sie im täglichen Dump steckt.
Styr hält je Platine genau eine Fassung bereit, höchstens 4 MB; ein
neues Abbild ersetzt die Fassung derselben Platine. Eine Fassung lässt
sich zurückziehen, danach antwortet die Auskunft für diese Platine `404`
und `fassungen` nennt sie nicht mehr.

Das Abbild antwortet mit `ETag: "<sha256>"` und versteht
`Range: bytes=<von>-` (206 mit `Content-Range`, 416 außerhalb). Styr
komprimiert keine Antwort. Das Tor darf diesen Weg auch nicht
komprimieren, sonst passen Größe und Bereiche nicht mehr.

### Wann die Waage lädt

Nur eine neuere Fassung als die eigene (drei Zahlen, `1.0.10` nach
`1.0.9`). Eine gleiche oder ältere lädt sie nie. Danach entweder:

- Jemand bestätigt es am Gerät: Einstellungen › Fassung zeigt
  "1.0.1 laden", ein Tipp lädt, sobald es passt.
- Oder es ist Nacht (2 bis 5 Uhr Ortszeit, Mitteleuropa mit Sommerzeit)
  und seit 60 s hat niemand die Waage berührt. Die Uhrzeit nimmt die
  Waage aus dem `Date`-Kopf der Antworten von Styr, für nichts anderes.
  Schläft sie, weckt sie nachts nur das WLAN (die Anzeige bleibt aus),
  höchstens alle drei Stunden, und schläft nach drei Minuten wieder,
  wenn es nichts zu laden gab.

Und immer: Kanal zu Styr steht, niemand kocht, kein Vorratsauftrag ist
offen, die Platte ist leer (unter 2 g), kein Menü ist offen, und sie
hängt am USB-Netzteil oder der Akku hat mindestens 30 %. Fehlt etwas
davon nach einer Bestätigung, steht der Grund in der Zeile "Fassung".

### Laden

Sie schreibt der Reihe nach in die freie OTA-Partition und rechnet
dabei SHA-256. Reißt die Verbindung ab, setzt sie bis zu dreimal ab dem
letzten Byte mit `Range` fort; der ETag muss gleich bleiben, sonst
bricht sie ab. Antwortet der Server ohne Range mit 200, überliest sie
den schon geschriebenen Teil. Ein abgebrochenes Laden fängt beim
nächsten Mal von vorn an.

| Was passiert | Was die Waage tut |
|---|---|
| Etwas wird aufgelegt, jemand drückt, jemand fängt zu kochen an | bricht ab, wiegt. Der Wunsch vom Gerät gilt nicht mehr |
| Viermal Abriss, oder keine Auskunft | in 10 min wieder, keine Sperre |
| Größe größer als die Partition (5 MB), mehr oder weniger Bytes als angekündigt, SHA-256 falsch, ETag oder Bereich passen nicht, `esp_ota_end` lehnt das Abbild ab | diese Fassung 24 h gesperrt |

### Nach dem Neustart

Die neue Fassung läuft auf Probe. Sie gilt erst, wenn die Anzeige das
erste Bild gezeichnet, der Wandler Werte geliefert und der Kanal zu
Styr gestanden hat. Bis dahin schläft die Waage nicht, und der
Task-Watchdog startet sie neu, wenn eine Aufgabe 10 s hängt. Kommt
nicht alles innerhalb von 5 min zusammen, startet sie selbst neu. Jeder
Neustart vor dem Bestätigen, auch ein Stromausfall, lässt den
Bootloader die alte Fassung nehmen (Rollback von ESP-IDF), und die alte
sperrt die neue für 24 h.

## Was die Serverseite braucht

Für den Pull Request im Styr-Repo:

- Tabelle `waage` (Name, Schlüssel-Hash, Koppel-Hash und -Frist,
  gekoppelt am, zuletzt gesehen, Fassung, Platine, Akku) und
  `waage_firmware` (Platine, Fassung, Abbild als `bytea`, SHA-256).
- `lib/server/waage_geraet.ts` nach dem Muster von `station_geraet.ts`.
  Koppelcode und Hash daraus wiederverwenden, nicht kopieren.
- In `hooks.server.ts`: `/waage/v1/koppeln` und `/waage/v1/ca` offen, alles andere unter
  `/waage/v1/` nur mit Geräteschlüssel, ohne Umleitung (401 als JSON).
  Der Schlüssel öffnet nichts außerhalb von `/waage/v1/`.
- `lib/server/waage.ts`: der Stand je Waage im Speicher, gebaut aus der
  Kochsitzung (`kochen.ts`, `handlungen()`, die Zutaten je Seite wie im
  Kochmodus) und dem Vorratsauftrag. Blättern und Abhaken gehen als
  Handlung in die Kochsitzung, wie von einem Gerät.
- Live-Bereich `waage` für die Telefone (nur das Signal, wie bisher).
- Einstellungen › Waagen: anlegen, koppeln, entfernen, Firmware je
  Platine hochladen und zurückziehen, zuletzt gesehen, Akku. Die
  Koppelseite zeigt den Fingerabdruck der CA aus `WAAGE_CA_DATEI` (siehe
  Zertifikat).
- `GET /waage/v1/ca` liefert dieselbe Datei als PEM.
- Vorratsblatt: "Mit der Waage wiegen" und "Übernehmen".
- Kochmodus: das Gewicht der Waage auf der Seite, die etwas zu wiegen
  hat.
- Entdecken: `GET /waage/v1/rezepte`, `GET /waage/v1/rezept/<id>`,
  `GET /waage/v1/bild/rezept/<id>` und die Meldungen `kochen` und
  `beenden`.
- Tests: Koppeln (einmal, Frist, falscher Code), Schlüssel gilt nur
  unter `/waage/v1/`, doppelte `id` zählt einmal, `weiter` mit veralteter
  Seite, Übernehmen bucht genau den Unterschied über `buchen()`.
