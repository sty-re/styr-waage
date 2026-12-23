# Schnittstelle zwischen Waage und Styr

Fassung 1, Stand 2026-12-23. Dieses Dokument ist die gemeinsame Vorlage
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

## Erreichbarkeit

Styr läuft oft nur in einem VPN wie Tailscale und hat dann keinen Port
im Hausnetz. Ein ESP32 kann so einem VPN nicht beitreten. Die Waage
braucht deshalb eine Adresse, die sie im WLAN erreicht.

Vorschlag: ein kleiner Reverse Proxy (zum Beispiel Caddy) neben Styr,
der im LAN einen Port öffnet und **nur** `/waage/v1/*` an Styr
weiterreicht. Alles andere beantwortet er mit 404. Damit ist aus dem
LAN nichts erreichbar außer dieser Schnittstelle, und die verlangt den
Geräteschlüssel.

- Mit TLS: Caddy stellt ein Zertifikat seiner eigenen CA aus. Die Waage
  lässt sich die CA beim Einrichten von einem Menschen bestätigen und
  verlangt sie danach bei jeder Verbindung (siehe Zertifikat). Der
  Schlüssel der Waage ist so im WLAN nicht mitzulesen. Das ist der
  Vorschlag.
- Ohne TLS: einfacher, aber der Schlüssel geht im Klartext durchs WLAN.

Der Proxy muss vom WLAN der Küche aus erreichbar sein. Steht der
Rechner mit Styr in einem anderen Netz, braucht es eine Route dorthin
oder den Proxy auf einem Rechner im Netz der Küche.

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
- `aufnahme` fehlt, solange niemand ein Rezept aufnimmt. Sonst steht dort
  alles für die Seiten aus dem Abschnitt Aufnehmen. Eine Firmware, die das
  Feld nicht kennt, überliest es: `kochen`, `vorrat` und `fassungen`
  stehen daneben wie immer.
- Ein Stand ist höchstens 8000 Byte lang und hat höchstens 700
  JSON-Marken, auch mit `aufnahme` neben `kochen`. Das passt in
  `SSE_DATEN_MAX` (8192) und `JSON_MARKEN_MAX` (768). Wird es zu viel,
  kürzt Styr `kochen` auf das, was die Firmware ohnehin behält
  (`kern/stand.h`): 12 Zutaten, 6 Timer, 760 Byte Text.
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
| `gewicht` | `g` (ganze Zahl, netto nach Tara), `stabil` (bool), `ueberlast` (bool), `tara_nr` (optional, nur während einer Aufnahme) | Nur gemerkt, im Speicher. Der Kochmodus und das Vorratsblatt am Telefon zeigen es live. Passt `tara_nr` nicht mehr, zählt die Meldung nicht (siehe Tara). |
| `weiter` | `id`, `seite` (die Seite, die die Waage gerade zeigt) | Blättert die Kochsitzung auf `seite + 1`. Zeigt Styr schon eine andere Seite, passiert nichts. |
| `zurueck` | `id`, `seite` | Blättert auf `seite - 1`. |
| `gewogen` | `id`, `zutat` (die `id` aus `wiegen`), `g` | Hakt die Zutat in der Kochsitzung ab. Das Gewicht steht im Stand, gebucht wird nichts. |
| `kochen` | `id`, `rezept` (die `id` aus Entdecken) | Beginnt die Kochsitzung für dieses Rezept wie "Kochen" im Kochmodus, auf Seite 0. Läuft schon eine für dasselbe Rezept, geht sie dort weiter, wo sie steht. Danach trägt der Stand sie unter `kochen`. Ein unbekanntes Rezept bekommt `404`. |
| `beenden` | `id`, `rezept` | Beendet die Kochsitzung dieses Rezepts für alle, wie "Beenden" im Kochmodus. Offene Telefone zeigen "Die Waage „Küche“ hat das Kochen beendet." Anders als am Telefon fragt Styr danach nicht nach "Verbraucht" und bucht nichts. Läuft keine Sitzung für das Rezept, passiert nichts (`200`). Danach ist `kochen` im Stand `null`, wenn sonst niemand kocht. |
| `angebot` | `id`, `g`, `auftrag` (optional) | Bietet ein Gewicht für den Vorrat an. Mit `auftrag` gehört es zu der Bitte vom Telefon, ohne steht es fünf Minuten als "Auf der Waage: 412 g" auf der Vorratsseite bereit. |
| `aufnahme_…` | siehe Aufnehmen | Ein Rezept beim Kochen aufnehmen und berichtigen. |
| `zustand` | `akku` (0 bis 100), `laedt` (bool), `fassung`, `platine`, `rssi` | Für die Anzeige unter Einstellungen › Waagen. Alle 60 s und nach dem Verbinden. |

`gewicht` schickt die Waage nur, solange `kochen` oder `vorrat` nicht
`null` ist oder `aufnahme` da ist, höchstens viermal je Sekunde, und nur, wenn sich der Wert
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

## Aufnehmen

Jemand kocht nach Gefühl, und am Ende steht ein Rezept da. Etwas liegt
still auf der Platte, die Waage zeigt das Gewicht und schlägt Namen vor,
ein Druck auf den Knopf nimmt den ersten. Dann sagt man, was damit
passiert, und die Uhr läuft mit. Fotos und lange Texte kommen vom
Telefon, das denselben Stand zeigt.

Alles liegt in Styr, die Waage merkt sich nichts: Sie zeigt den Stand und
meldet Handgriffe. Eine Aufnahme übersteht Abrisse und Neustarts auf
beiden Seiten. Was am Telefon geschieht, kommt als neuer Stand.

**Vorrang:** Ist `aufnahme` da, zeigt die Waage sie, auch wenn `kochen`
nicht `null` ist. Ein Vorratsauftrag (`vorrat`) geht beiden vor, wie
bisher. Der eigene Küchentimer läuft weiter.

### Beginnen

- Werkzeuge › **Aufnehmen**, und als belegbares Kürzel: `aufnahme_beginnen`
  ohne `rezept`. Es entsteht ein neues Rezept als Entwurf.
- Entdecken › Rezept › **Aufnehmen** neben **Kochen**: `aufnahme_beginnen`
  mit `rezept`. Das Rezept wird nachgekocht, und Styr merkt, was anders
  war. Es selbst ändert sich dabei nicht. Nimmt schon jemand auf, wie er
  dieses Rezept kocht, steigt die Waage dort ein.
- Am Telefon: Die Waage bekommt einen Stand mit `aufnahme` und zeigt sie.

Danach kommt der Stand mit `aufnahme`. Ein Rezept, das es nicht (mehr)
gibt, bekommt `404`, eins ohne Schritte `409`.

### Das Feld `aufnahme`

```
"aufnahme": {
  "id": "5b0c…", "rezept": "9a71…", "art": "neu", "titel": "",
  "ansicht": "uhr",
  "nr": 2,
  "schritt": {
    "id": "c1d2…", "verb": "Anbraten", "text": "Hackfleisch und Olivenöl anbraten.",
    "laeuft": true, "gelaufen_ms": 492000, "allein": false
  },
  "zutaten": [
    { "id": "77e0…", "name": "Hackfleisch", "menge": 503, "einheit": "g", "gemessen": true },
    { "id": "a90b…", "name": "Olivenöl", "menge": 2, "einheit": "EL", "gemessen": false }
  ],
  "nebenbei": [ { "id": "e4f5…", "verb": "Köcheln", "gelaufen_ms": 2850000 } ],
  "zuletzt": "a90b…",
  "vorschlaege": ["Tomaten", "Mehl", "Zwiebeln", "Käse"],
  "verben": ["Dazugeben", "Köcheln", "Schneiden", "Mischen", "Kneten", "Backen", "…"],
  "zurueck": true,
  "tara": { "nr": 4, "g": 503 }
}
```

| Feld | Bedeutung | Höchstens |
|---|---|---|
| `id` | Id der Aufnahme. Jede Meldung außer `aufnahme_beginnen` nennt sie. | 36 Zeichen |
| `rezept` | Id des Entwurfs in Styr, nur zur Anzeige am Telefon | 36 |
| `art` | `neu` oder `nachkochen` | |
| `titel` | Name des Rezepts. Leer, solange es keinen hat: Dann zeigt die Waage "Neues Rezept". Bei `durchsehen` steht hier Styrs Vorschlag. | 90 Byte |
| `ansicht` | was die Waage zeigt: `wiegen`, `verb`, `uhr`, `durchsehen` (siehe Seiten) | |
| `nr` | Nummer des Schritts, an dem gearbeitet wird, ab 1 | |
| `schritt` | dieser Schritt, oder `null`. `verb` ist kurz und für den Kopf, beim Nachkochen steht dort der Satz. `gelaufen_ms` ist die Laufzeit beim Absenden, sie zählt die Waage selbst weiter, solange `laeuft`. `dauer_ms` steht nur beim Nachkochen da, wenn das Rezept eine Zeit nennt: das Ziel für den Füllstand. `allein`: läuft ohne einen weiter (köcheln, backen, ruhen). | `verb` 60, `text` 240 Byte |
| `zutaten` | die Zutaten dieses Schritts, die neueste zuletzt. `menge` und `einheit` können `null` sein ("Salz"). `gemessen`: gewogen. Beim Nachkochen stehen hier von Anfang an die Zutaten des Rezepts mit ihrer Menge; mit `gemessen: true` steht da, was hineinkam. | 8 Einträge, Name 90 Byte |
| `nebenbei` | was allein weiterläuft, das Neueste zuletzt, mit eigener Laufzeit | 3 Einträge |
| `zuletzt` | Id der zuletzt eingetragenen Zutat, oder `null`. Sie steht nicht immer in `zutaten`. | |
| `vorschlaege` | Namen für das, was gerade liegt, der wahrscheinlichste zuerst. Kann leer sein. | 8 Einträge, je 90 Byte |
| `verben` | was als Nächstes getan werden könnte, das wahrscheinlichste zuerst | 12 Einträge |
| `zurueck` | ob es etwas zurückzunehmen gibt | |
| `tara` | siehe Tara | |
| `anders` | nur beim Nachkochen in `durchsehen`: so viel war anders als im Rezept | |

Zusammen sind das selten mehr als 1,5 kB, im ungünstigsten Fall 3,5 kB
und 200 Marken. Für `stand_t` reicht:

```c
#define STAND_AUFNAHME_ZUTATEN_MAX 8
#define STAND_AUFNAHME_NAMEN_MAX 8
#define STAND_AUFNAHME_VERBEN_MAX 12
#define STAND_AUFNAHME_VERB_MAX 64
#define STAND_AUFNAHME_NEBENBEI_MAX 3
```

Namen wie bisher `STAND_NAME_MAX` (96), der Satz 256, Einheiten 64 Byte.
Fehlt ein Feld oder kennt die Firmware einen Wert von `ansicht` nicht,
gilt `wiegen`. `rezept` liest die Waage nicht. Ein Feld `aufnahme` ohne
`id` zählt wie keins.

Der Stand kommt neu, sobald sich etwas ändert, nicht, wenn nur Uhren
laufen. Legt jemand etwas anderes auf, schickt Styr nach der Meldung
`gewicht` mit `stabil` passende `vorschlaege` nach. Bis dahin zeigt die
Waage die alten. Über 3 % Unterschied (mindestens 2 g) lösen das aus.

Eine laufende Aufnahme verschwindet zwölf Stunden nach dem letzten
Handgriff aus dem Stand, eine beendete nach 15 Minuten oder sobald sie
jemand fertigstellt oder verwirft. Am Telefon geht beides danach weiter.

### Tara

Gewogen wird von selbst nacheinander in dieselbe Schüssel. Jede
angenommene Zutat zählt `tara.nr` um eins hoch, gleich ob der Knopf an
der Waage oder jemand am Telefon sie genommen hat. `tara.g` ist, was
dabei gewogen wurde.

- Steigt `nr` um genau eins und ist `g` größer als 0: Liegt die angezeigte
  Zahl höchstens 5 g neben `g`, tariert die Waage. Sonst hat inzwischen
  jemand etwas verändert, dann bleibt die Zahl.
- Steigt `nr` um eins und ist `g` kleiner als 0, wurde das Wiegen
  zurückgenommen. `g` ist dabei immer das Gewicht der Zutat, die
  zurückgenommen wird, auch beim zweiten Rückgängig hintereinander. Hat
  diese Waage für diese Zutat tariert, schiebt sie ihre Null um so viel
  zurück. Das Gewicht steht dann wieder da und lässt sich anders
  benennen. Sie merkt sich dafür ihre letzten acht Taras; hat inzwischen
  jemand von Hand tariert oder die Schüssel heruntergenommen, gelten sie
  nicht mehr.
- Beim ersten Stand einer Aufnahme und nach einem Sprung um mehr als eins
  merkt sie sich die Nummer und tut nichts.

Nach jeder neuen Nummer meldet sie das `gewicht` noch einmal, auch wenn
es gleich geblieben ist. Wartet die Tara noch auf Ruhe, meldet sie so
lange keins. Bis dahin zeigt auch das
Telefon keins, sonst läge dieselbe Zutat noch einmal da.

Während einer Aufnahme trägt `gewicht` als `tara_nr` die Nummer, zu der die
Messung gehört. Kommt eine alte Messung erst nach dem Nullstellen an, passt
sie nicht mehr zu `tara.nr`, und Styr übergeht sie (`200`). Ohne laufende
Aufnahme und ohne `tara` im Stand fehlt das Feld.

**Schüssel herunter und zurück:** Nimmt jemand etwas herunter (stabil unter
−2 g), nimmt die Waage diesen Wert als neue Null. Ist die Platte danach
leer und war ein Gefäß dabei, merkt sie sich, wie viel weg ist. Ein Gefäß
ist, was über die Zutaten hinausgeht, die hier gewogen wurden, ab 10 g.
Was danach auf der Platte liegt, zählt so:

- Gleich viel (höchstens 5 g oder 1 % daneben, das Größere gilt): Die
  Schüssel ist zurück, die Waage geht still auf null.
- Mehr: Nur der Unterschied ist neu.
- Weniger: Das kann alles sein, eine andere Schüssel oder die geleerte. Die
  Waage fragt "Was ist das?". Kommt der Rest dazu, ist die Schüssel wieder
  ganz, und die Frage verschwindet. Auch Zutaten lassen sich dazwischen
  direkt auf der Platte wiegen.

Tariert jemand von Hand, vergisst sie das Gefäß. Eine schwerere andere
Schüssel erkennt sie nicht, dort steht dann der Unterschied; ein Tipp auf
die Zahl tariert. Wird eine Zutat zurückgenommen, während die Schüssel
daneben steht, ist sie nach dem Zurückstellen wieder ohne Namen. Butter,
die ohne Gefäß auf der Platte lag, ist keins: Das nächste Stück ist eine
neue Zutat, auch wenn es gleich viel wiegt.

Eine leere Schüssel ist keine Zutat: Ein Tipp auf die Zahl tariert wie auf
der Seite Wiegen, und **Schüssel** in der Auswahl der Namen auch.

### Seiten

Alle nach `stil.h`: Titel links, ein Wert rechts, höchstens ein gefüllter
Knopf. Der Knopf (Drücken) löst den gefüllten Knopf aus, Drehen wandert
durch die übrigen Elemente. Rückgängig steht im Fuß ganz links, wenn
`zurueck` wahr ist. Ein langer Druck (0,8 bis 3 s) öffnet auf allen Seiten
das Menü der Aufnahme, für den Finger ein Tipp auf den Wert rechts im Kopf
oder Wischen nach oben: **Beenden**, **Verwerfen** (mit Rückfrage),
**Wiegen** (verlässt die Seiten, die Aufnahme läuft weiter und steht als
"Aufnahme" im Kopf von Wiegen, wo ein Tipp zurückführt).

Etwas Neues auf der Platte geht vor: Sobald `stabil` ist und mindestens
2 g mehr als null liegen, zeigt die Waage **Was ist das?**, in `wiegen`,
`verb` und `uhr`. Ist es wieder weg, bevor jemand gedrückt hat, geht sie
zu der Seite zurück, die `ansicht` nennt.

**Drücken, während sich etwas ändert:** Jeder Stand und jedes Gewicht kann
die Seite ändern, und nach jeder Gewichtsmeldung kommen neue
`vorschlaege`. Wechselt etwas von selbst, gilt ein Druck oder Tipp noch
0,4 s lang dem, was vorher an der Stelle stand:

- Stand dort ein Name, meldet die Waage `aufnahme_wiegen` mit diesem
  Namen. Styr nimmt ihn an, auch wenn er nicht mehr unter `vorschlaege`
  steht. Ebenso ein Verb, "Schritt fertig" oder eine Zeile der Zutaten.
- Was geblieben ist (Andere, Rückgängig, das Menü), wirkt sofort.
- Gibt es das Gemeinte nicht mehr, etwa weil die Schüssel weg ist oder das
  Telefon den Schritt beendet hat, steht 3 s lang "Das ist nicht mehr da"
  im Kopf.
- Hat der erste Druck die Seite gewechselt, zählt ein zweiter auf dasselbe
  nicht noch einmal.
- "Beenden" zählt nicht mehr, wenn gerade etwas aufgelegt wurde: Dann
  steht "Da liegt noch etwas" im Kopf.

Dasselbe gilt für Wiegen, den Kochschritt, den Vorratsauftrag, den
Timeralarm und die Listen in Entdecken und WLAN.

| Seite | Wann | Kopf | Mitte | Fuß, der gefüllte Knopf zuletzt |
|---|---|---|---|---|
| Bereit | `wiegen` | `titel` / "Schritt 3" | die Zahl, 0 g | Rückgängig, Verb, Zutat dazu, **Beenden** |
| Was ist das? | es liegt etwas | "Was ist das?" / "Schritt 2" | das Gewicht, live, darüber zwei weitere Namen | Rückgängig, Andere, **erster Name** |
| Namen | Andere | "Was ist das?" / Gewicht | links die übrigen `vorschlaege` als Zeilen (drei je Seite), rechts **Eingeben**, **Später**, **Schüssel** | Zurück, **gewählte Zeile** |
| Eingeben | Eingeben | Getipptes, darunter bis zu drei Treffer | Bildschirmtastatur | |
| Und jetzt? | `verb` | "Und jetzt?" / letzte Zutat, "500 g Hackfleisch" | sechs Verben in zwei Spalten, das erste gewählt; Drehen über das sechste hinaus oder Wischen blättert zu den nächsten, das letzte Feld ist **Eingeben** | Rückgängig, Zutat dazu, **gewähltes Verb** |
| Uhr | `uhr` | `schritt.verb` / "läuft mit" | die Laufzeit als `8:12`, ab einer Stunde `1:02:05` | Rückgängig, Zutat dazu, **Schritt fertig** |
| Zutaten | Tipp auf den Titel der Uhr | "Schritt 2" | drei Zeilen je Seite: Zutaten, Verb, Zeit, was nebenbei läuft | Zurück, Schritt löschen |
| Zutat | Tipp auf eine Zutat | Name / "Schritt 2" | Menge und Einheit, Drehen oder Minus und Plus ändern die Menge | Löschen (neu: Zurück), Einheit, Name, **Übernehmen** |
| Durchsehen | `durchsehen`, neu | "Durchsehen" / "3 Schritte" (`nr`) | `titel`, groß: So heißt das Rezept gleich | Rückgängig, Genau lassen, **Alles runden** |
| Verglichen | `durchsehen`, nachkochen | `titel` / "3 anders" | "Weiter am Telefon" | Rückgängig, **Fertig** (nur zurück zu Wiegen, keine Meldung) |

Im Einzelnen:

- **Uhr:** Mit `dauer_ms` füllt sich die Fläche bis dahin, darüber wird sie
  orange, und rechts im Kopf steht "von 10:00". Ohne `dauer_ms` gibt es
  keine Füllung. Über der Zahl stehen, auch auf der Seite Bereit, die zwei
  neuesten aus `nebenbei` mit Verb und Laufzeit, der dritte in der Liste
  der Zutaten. Ein Tipp darauf fragt "Köcheln fertig?" und
  meldet `aufnahme_schritt_fertig` mit dieser `schritt`-Id. Ein Tipp auf
  den Titel öffnet die Zutaten des Schritts als Liste. Dort führt jede
  Zutat zur Seite Zutat, "Verb" zu "Und jetzt?" für diesen Schritt (nur bei
  `neu`) und "Zeit" zum Berichtigen der Zeit in Minuten. **Schritt
  löschen** fragt nach.
- **Neuer Stand, während jemand auswählt:** Die Auswahl bleibt an der
  Sache (Id, Name, "Zurück"), auch wenn sie jetzt an anderer Stelle steht.
  Gibt es sie nicht mehr, steht die Auswahl auf "Zurück" oder beim ersten
  Vorschlag.
- **Läuft der Schritt allein** (`allein`), heißt es rechts im Kopf "läuft
  allein". Was jetzt gewogen wird, beginnt einen neuen Schritt daneben.
  **Zutat dazu** hebt das auf: Die nächste Zutat geht mit `dazu: true` in
  den laufenden Schritt. Im Fuß kommt **Weiter** dazu und zeigt die Seite
  "Und jetzt?"; ein Verb dort lässt den Schritt weiterlaufen. Der gefüllte
  Knopf heißt dann nur **Fertig**, sonst reicht der Platz nicht.
- **Was ist das?** nennt rechts den Schritt, zu dem es gehören wird: `nr`,
  neben einem Schritt mit `allein` ohne **Zutat dazu** also `nr + 1`. Beim
  Nachkochen bleibt es immer `nr`.
- **Zutat dazu** ist sonst dasselbe wie auflegen. Liegt nichts, öffnet es
  die Namen, und danach die Seite Zutat für Menge und Einheit ("2 EL
  Olivenöl"): `aufnahme_zutat`.
- **Verb** und **Weiter** zeigen "Und jetzt?" auch ohne Zutat.
- **Später** nimmt die Zutat ohne Namen. Sie heißt "Zutat 1", bis jemand
  sie benennt, hier über die Seite Zutat oder am Telefon.
- **Zutat, Menge drehen:** in g und ml unter 20 in Schritten von 1, unter
  200 von 5, darüber von 10, jeweils auf glatte Werte (503 wird 510 oder
  500); kg und l in 0,1; EL, TL und Stück in halben; alles andere von 1.
  Nach unten bis zum ersten Schritt über 0. Eine neue Zutat hat noch keine
  Menge und beginnt bei EL; ohne Drehen gibt es nur den Namen. Gemeldet
  wird erst mit Übernehmen, unverändert gar nicht. Beim Nachkochen heißt
  Übernehmen auch unverändert: So viel kam hinein.
- **Einheiten** zum Durchschalten: g, ml, EL, TL, Prise, Stück, Dose,
  Packung, Zehe, Bund. Steht die Zutat in einer anderen, ist die vorn.
- **Nachkochen:** Titel der Seite Uhr ist die nächste Zutat aus `zutaten`,
  die noch nicht `gemessen` ist, mit ihrer Menge, sonst "Schritt 2".
  Darunter steht `text` in zwei Zeilen, die Zahl ist kleiner. Liegt etwas
  auf, steht die nächste Zutat als erster Name da. `vorschlaege` sortiert
  Styr so.
- **Noch nichts aufgenommen:** Beenden meldet dann `aufnahme_verwerfen`
  mit `nur_leer: true`, zum Durchsehen gäbe es nichts. Trägt im selben
  Moment jemand am Telefon etwas ein, lehnt Styr ab, und die Aufnahme
  geht weiter.
- **Durchsehen:** Alles runden macht aus 503 g 500 g und aus 8:12 acht
  Minuten, Genau lassen übernimmt das Gemessene. Beides stellt das Rezept
  unter `titel` fertig. Anderer Name, Portionen und einzelne Zeilen gehen
  am Telefon.

### Meldungen

Wie alle Meldungen an `POST /waage/v1/melden`, mit `id` (zählt einmal,
hier auch nach einem Neustart von Styr) und außer beim Beginnen mit
`aufnahme`, der `id` aus dem Stand.

| `art` | Felder | Wirkung |
|---|---|---|
| `aufnahme_beginnen` | `rezept` (optional) | siehe Beginnen |
| `aufnahme_wiegen` | `g` (ganze Zahl ab 1), `tara_nr`, `name` (optional), `dazu` (optional) | Nimmt das Gewicht als Zutat. Mit `name` gleich benannt, ohne als "Zutat 1". Passt `tara_nr` nicht mehr, `409` "Das ist schon eingetragen.", und nichts wird eingetragen. |
| `aufnahme_zutat` | `name`, `menge`, `einheit` (alle optional), `dazu` | Eine Zutat, die niemand wiegt. |
| `aufnahme_benennen` | `zutat`, `name` | Gibt ihr einen (anderen) Namen. |
| `aufnahme_menge` | `zutat`, `menge` (Zahl über 0 oder `null`), `einheit` | Berichtigt die Menge. Eine berichtigte rundet Styr später nicht. |
| `aufnahme_verb` | `verb`, `schritt` (optional) | Beginnt mit diesem Verb: den Schritt, dessen Zutaten schon da sind, sonst einen neuen. Was bis dahin lief und Hände braucht, ist damit fertig; was allein läuft, läuft weiter. Mit `schritt` bekommt nur dieser Schritt ein anderes Verb, die Uhr läuft weiter. |
| `aufnahme_zeit` | `schritt`, `sekunden` (0: keine) | Berichtigt die Zeit eines Schritts. |
| `aufnahme_schritt_fertig` | `schritt` (optional) | Hält die Uhr an, ohne `schritt` die auf der Seite Uhr. Beim Nachkochen beginnt der nächste. |
| `aufnahme_loeschen` | `zutat` oder `schritt` | Nimmt sie oder ihn heraus. |
| `aufnahme_zurueck` | | Nimmt den letzten Handgriff zurück, auch einen vom Telefon. Bis zu 40 nacheinander. |
| `aufnahme_beenden` | | Hält alle Uhren an, danach ist `ansicht` `durchsehen`. |
| `aufnahme_fertig` | `runden` (bool, Standard wahr), `titel` (optional) | Macht aus dem Entwurf ein Rezept. Nur bei `neu`, sonst `409`. |
| `aufnahme_verwerfen` | `nur_leer` (bool, optional) | Löscht die Aufnahme. Mit `nur_leer` nur, wenn nichts eingetragen ist, sonst `409` "Inzwischen ist etwas eingetragen." |

`tara_nr` ist die `tara.nr` aus dem Stand, den die Waage zeigte, als
jemand drückte. In den 0,4 s nach einem Wechsel ist das der Stand davor,
und wartet das Gewicht noch auf Ruhe, die Nummer vom Druck. So steht ein
Gewicht nur einmal im Rezept, wenn Waage und Telefon es im selben Moment
bestätigen. Kommt der neue Stand an, bevor die Waage gesendet hat, sagt
sie dasselbe von sich aus. Fehlte `tara` im Stand, fehlt auch `tara_nr`.

Nach einer Meldung bleibt die Seite stehen, bis ein Stand mit mindestens
der `nr` aus der Antwort da ist. Ein Stand, den das Telefon ausgelöst hat,
gilt nicht als Antwort. Kommt 25 s lang keine, gibt die Waage auf, sagt es
im Kopf und schickt die Meldung auch später nicht mehr.

`name` und `verb` dürfen jeder Text sein: Namen höchstens 120 Zeichen,
Verben 60, in der Grundform ("Marinieren"). Mit den Längen aus dem Stand
bleibt jede Meldung unter `MELDUNG_MAX` (384 Byte). Einen gekürzten
Vorschlag (er endet auf "…") schickt die Waage, wie er ist, Styr kennt
den ganzen.

Ein Feld mit falschem Typ bekommt `400`, auch ein freiwilliges. Was es
nicht gibt, lässt die Waage weg; `null` schickt sie nur als `menge`.

```
{ "art": "aufnahme_wiegen", "id": "8f3a…", "aufnahme": "5b0c…", "tara_nr": 0, "g": 503, "name": "Hackfleisch" }
{ "art": "aufnahme_verb", "id": "8f3b…", "aufnahme": "5b0c…", "verb": "Anbraten" }
{ "art": "aufnahme_schritt_fertig", "id": "8f3c…", "aufnahme": "5b0c…", "schritt": "e4f5…" }
```

Antwort wie immer `{ "nr": 420 }`. `400`, wenn ein Feld fehlt oder nicht
passt. `409`, wenn die Aufnahme nicht mehr läuft, die Zutat oder der
Schritt inzwischen gelöscht ist, oder es gerade nicht geht; der Text in
`fehler` sagt, was, und die Waage zeigt ihn im Kopf für 3 s. Danach gilt
der nächste Stand. Wiederholt wird nur ohne Antwort und bei `5xx`.

Die Waage zeigt nach einer Meldung nichts im Voraus an, sie wartet auf den
Stand. Das dauert im Hausnetz unter 200 ms; bis dahin bleibt der Knopf
gedrückt gezeichnet.

Reißt der Kanal ab, zeigt die Waage die Aufnahme noch 60 s, die Uhr läuft
weiter, und jeder Handgriff nennt "Styr antwortet nicht". Danach ist sie
eine Küchenwaage, bis der nächste Stand kommt. Solange eine Aufnahme im
Stand steht, lädt sie keine neue Fassung.

Am Netzteil bleibt die Waage während einer Aufnahme wach. Am Akku schläft
sie, wenn 20 Minuten lang niemand etwas bedient hat, kein neuer Stand kam
und das Gewicht gleich blieb. Knopf, Last und hier auch der Finger wecken
sie. Sie zeigt dann gleich wieder die Seite der Aufnahme mit
weitergezählter Uhr; der Stand vom neuen Kanal berichtigt, was am Telefon
geschehen ist. Zeigt dieselbe Last nach dem Schlafen bis 5 g mehr oder
weniger, zieht sie ihre Null nach, das ist keine Zutat.

### Namen suchen

```
GET /waage/v1/namen?q=mil    → { "namen": ["Milch", "Buttermilch"], "eigener": "Mil" }
```

Für die Bildschirmtastatur, nach jedem Buchstaben, frühestens 200 ms nach
dem vorigen. `namen` sind höchstens acht bekannte Lebensmittel, die
besten zuerst, zusammen unter 1 kB. `eigener` ist das Getippte mit großem
Anfangsbuchstaben, oder `null`, wenn es schon in `namen` steht: Er steht
rechts neben den Treffern und nimmt genau diesen Namen. Ein leeres `q`
gibt eine leere Liste. Über 120 Zeichen kommt `400`. Die Waage lässt 40
Zeichen zu, zeigt drei Treffer und fragt nie zweimal zugleich: Tippt
jemand weiter, bricht sie die laufende Suche ab. Verben sucht sie selbst in
`verben`.

### Ein Ablauf

```
Knopf „Aufnehmen“   → aufnahme_beginnen                 ansicht wiegen, tara.nr 0
503 g liegen still  → gewicht 503 stabil                vorschlaege ["Hackfleisch", …]
Knopf               → aufnahme_wiegen g 503 name …      ansicht verb, tara.nr 1 g 503: tarieren
Drehen, Knopf       → aufnahme_verb Anbraten            ansicht uhr, gelaufen_ms 0
(Telefon: 2 EL Öl)                                      zutaten + Olivenöl
Knopf               → aufnahme_schritt_fertig           ansicht wiegen, nr 2
788 g, Knopf        → aufnahme_wiegen name Tomaten      ansicht verb, tara.nr 2
Knopf               → aufnahme_verb Köcheln             ansicht uhr, allein true
152 g, Knopf        → aufnahme_wiegen name Käse         ansicht verb, nr 3, nebenbei [Köcheln]
Knopf               → aufnahme_verb Reiben              ansicht uhr, nebenbei [Köcheln]
Knopf               → aufnahme_schritt_fertig           ansicht wiegen, nebenbei [Köcheln]
Tipp auf Köcheln    → aufnahme_schritt_fertig schritt … nebenbei []
Knopf „Beenden“     → aufnahme_beenden                  ansicht durchsehen
Knopf               → aufnahme_fertig runden true       aufnahme fehlt, das Rezept ist da
```

Der Kern der Waage spielt es mit `firmware/werkzeuge/aufnahme-pruefen.mjs`
gegen ein laufendes Styr. Ohne Gerät spielt das im Styr-Repo
`app/werkzeuge/waage-spielen.mjs aufnehmen` durch und zeigt dazu die
Seiten als Text.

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

Und immer: Kanal zu Styr steht, niemand kocht, nichts wird aufgenommen,
kein Vorratsauftrag ist offen, die Platte ist leer (unter 2 g), kein Menü ist offen, und sie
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
- Aufnehmen: das Feld `aufnahme` im Stand, die Meldungen `aufnahme_…` und
  `GET /waage/v1/namen` (`lib/server/aufnahme.ts`,
  `lib/server/waage_aufnahme.ts`).
- Entdecken: `GET /waage/v1/rezepte`, `GET /waage/v1/rezept/<id>`,
  `GET /waage/v1/bild/rezept/<id>` und die Meldungen `kochen` und
  `beenden`.
- Tests: Koppeln (einmal, Frist, falscher Code), Schlüssel gilt nur
  unter `/waage/v1/`, doppelte `id` zählt einmal, `weiter` mit veralteter
  Seite, Übernehmen bucht genau den Unterschied über `buchen()`.
