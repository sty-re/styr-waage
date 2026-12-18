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
  keine gestellte Uhr.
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
  merkt sich beim Koppeln den Fingerabdruck der CA und prüft ihn danach
  bei jeder Verbindung. Der Schlüssel der Waage ist so im WLAN nicht
  mitzulesen. Das ist der Vorschlag.
- Ohne TLS: einfacher, aber der Schlüssel geht im Klartext durchs WLAN.

Voraussetzung ist, dass `docker-b` vom WLAN der Küche aus erreichbar
ist. Steht `docker-b` in einem anderen Netz als die Küche, braucht es
eine Route oder das Tor auf einem Rechner im Küchennetz. Das weiß das
HomeLab-Repo, nicht dieses.

Die Firmware nimmt jede Adresse der Form `http://host:port` oder
`https://host:port`.

## Koppeln

Wie bei der Scanstation (`lib/server/station_geraet.ts`), mit eigenem
Schlüssel statt Cookie.

1. Styr › Einstellungen › **Waagen** › "Neue Waage" (Name). Jede
   angemeldete Person darf das.
2. **Koppeln** zeigt einen Code aus zehn Zeichen in zwei Gruppen
   (`ABCDE-FGH23`), Alphabet `ABCDEFGHJKLMNPQRSTUVWX23456789`. Er gilt
   einmal und zehn Minuten. Gespeichert ist nur sein Hash.
3. An der Waage: Einstellungen › Styr › Adresse eingeben, dann den Code.
4. Die Waage schickt:

   ```
   POST /waage/v1/koppeln
   { "code": "ABCDEFGH23", "fassung": "1.0.0", "geraet": "a1b2c3d4e5f6" }
   ```

   `geraet` ist die MAC des Moduls in Hex, nur zur Anzeige in Styr.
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
  "fassung": "1.0.1"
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
- `fassung` ist die Firmware, die Styr für diese Waage bereithält
  (siehe Aktualisieren).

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
| `angebot` | `id`, `g`, `auftrag` (optional) | Bietet ein Gewicht für den Vorrat an. Mit `auftrag` gehört es zu der Bitte vom Telefon, ohne steht es fünf Minuten als "Auf der Waage: 412 g" auf der Vorratsseite bereit. |
| `zustand` | `akku` (0 bis 100), `laedt` (bool), `fassung`, `rssi` | Für die Anzeige unter Einstellungen › Waagen. Alle 60 s und nach dem Verbinden. |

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

## Aktualisieren

```
GET /waage/v1/firmware            → { "fassung": "1.0.1", "groesse": 1482752, "sha256": "<hex>" }
GET /waage/v1/firmware/1.0.1.bin  → das Abbild, application/octet-stream, mit Range
```

Die Firmware lädt eine angemeldete Person unter Einstellungen › Waagen
hoch. Sie liegt in der Datenbank, wie die Rezeptbilder, damit sie im
täglichen Dump steckt. Styr hält genau eine Fassung bereit.

Die Waage holt eine neue Fassung nur, wenn alles davon stimmt:

- Die Fassung im Stand weicht von der eigenen ab.
- Niemand kocht, kein Auftrag ist offen, die Platte ist leer (weniger
  als 2 g) und seit 60 s hat niemand etwas berührt.
- Sie hängt am USB-Netzteil oder der Akku hat mehr als 30 %.

Sie schreibt in die zweite OTA-Partition, prüft SHA-256 und startet neu.
Wird während des Ladens etwas aufgelegt oder der Knopf gedrückt, bricht
sie ab und wiegt. Startet die neue Fassung nicht bis zum ersten
gemessenen Gewicht durch, startet der Bootloader die alte (Rollback von
ESP-IDF). Dieselbe Fassung versucht die Waage danach erst nach 24 h
wieder.

## Was die Serverseite braucht

Für den Pull Request im Styr-Repo:

- Tabelle `waage` (Name, Schlüssel-Hash, Koppel-Hash und -Frist,
  gekoppelt am, zuletzt gesehen, Fassung, Akku) und `waage_firmware`
  (Fassung, Abbild als `bytea`, SHA-256).
- `lib/server/waage_geraet.ts` nach dem Muster von `station_geraet.ts`.
  Koppelcode und Hash daraus wiederverwenden, nicht kopieren.
- In `hooks.server.ts`: `/waage/v1/koppeln` offen, alles andere unter
  `/waage/v1/` nur mit Geräteschlüssel, ohne Umleitung (401 als JSON).
  Der Schlüssel öffnet nichts außerhalb von `/waage/v1/`.
- `lib/server/waage.ts`: der Stand je Waage im Speicher, gebaut aus der
  Kochsitzung (`kochen.ts`, `handlungen()`, die Zutaten je Seite wie im
  Kochmodus) und dem Vorratsauftrag. Blättern und Abhaken gehen als
  Handlung in die Kochsitzung, wie von einem Gerät.
- Live-Bereich `waage` für die Telefone (nur das Signal, wie bisher).
- Einstellungen › Waagen: anlegen, koppeln, entfernen, Firmware
  hochladen, zuletzt gesehen, Akku.
- Vorratsblatt: "Mit der Waage wiegen" und "Übernehmen".
- Kochmodus: das Gewicht der Waage auf der Seite, die etwas zu wiegen
  hat.
- Tests: Koppeln (einmal, Frist, falscher Code), Schlüssel gilt nur
  unter `/waage/v1/`, doppelte `id` zählt einmal, `weiter` mit veralteter
  Seite, Übernehmen bucht genau den Unterschied über `buchen()`.
