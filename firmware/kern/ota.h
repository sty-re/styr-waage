/*
 * Aktualisieren über Styr (docs/schnittstelle.md › Aktualisieren), ohne
 * Hardware: wann geladen wird, und der Download selbst.
 *
 * Wann: Nur eine neuere Fassung, nie eine gleiche oder ältere. Geladen
 * wird, wenn jemand es am Gerät bestätigt hat (Einstellungen › Fassung)
 * oder nachts (2 bis 5 Uhr Ortszeit) im Leerlauf. Nie, während gekocht
 * wird, ein Vorratsauftrag offen ist oder etwas auf der Platte liegt.
 * Nur am USB-Netzteil oder ab OTA_AKKU_MIN Prozent. Eine Fassung, die
 * nicht gestartet ist oder nicht durchlief, ist 24 h gesperrt.
 *
 * Der Download (ota_holen()) spricht über ota_io_t mit der Plattform: auf
 * dem Gerät esp_http_client, esp_ota und PSA (main/netz.c), auf dem PC
 * Sockets, eine Datei und eine eigene SHA-256 (firmware/pc/ota_holen.c).
 */
#ifndef STYR_OTA_H
#define STYR_OTA_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "protokoll.h"

/* Laden und Neustart brauchen etwa 2,5 % des Akkus (7,4 Wh, 1,5 W über
 * höchstens 7 min mit Prüfen nach dem Start). Die Schwelle liegt höher,
 * weil die Prozentzahl aus der Spannung kommt (bis 10 Punkte daneben)
 * und der Akku unter WLAN-Last einsackt. 30 % sind etwa 3,70 V in Ruhe,
 * weit über den 3,0 V, bei denen die Schutzplatine trennt. */
#define OTA_AKKU_MIN 30
#define OTA_SPERRE_MS (24u * 3600u * 1000u)
#define OTA_RUHE_MS 60000u          /* nachts: so lange niemand berührt */
#define OTA_LEER_G 2.0f
#define OTA_VERSUCHE 3              /* Abrisse je Download, dann aufgeben */
#define OTA_PAUSE_MS 1000u
/* So lange darf eine neue Fassung brauchen, bis Anzeige, Wandler und Styr
 * laufen. Danach Neustart, und der Bootloader nimmt die alte. */
#define OTA_BESTAETIGEN_MS (5u * 60u * 1000u)
#define OTA_NACHT_VON 2
#define OTA_NACHT_BIS 5

/* --- Wann ------------------------------------------------------------- */

typedef struct {
	const char *eigen;          /* laufende Fassung */
	const char *angebot;        /* Fassung im Stand, NULL oder leer: keine */
	const char *gesperrt;       /* gesperrte Fassung oder leer */
	uint32_t gesperrt_ms;
	uint32_t jetzt_ms;
	bool verbunden;             /* Kanal zu Styr steht, Zertifikat gut */
	bool gewuenscht;            /* am Gerät bestätigt */
	bool nacht;
	bool kocht;                 /* Kochsitzung oder Vorratsauftrag */
	bool platte_leer;           /* weniger als 2 g, keine Überlast */
	bool unberuehrt;            /* 60 s keine Eingabe, kein Menü offen */
	bool usb;
	int akku;                   /* Prozent, <0 unbekannt */
} ota_lage_t;

typedef enum {
	OTA_NICHTS,     /* keine neuere Fassung, oder gesperrt */
	OTA_ANBIETEN,   /* neuere Fassung da, wartet auf Bestätigung oder die Nacht */
	OTA_WARTEN,     /* gewünscht oder Nacht, aber es passt gerade nicht (grund) */
	OTA_LADEN,
} ota_urteil_t;

typedef enum {
	OTA_GRUND_KEINER,
	OTA_GRUND_STYR,     /* keine Verbindung */
	OTA_GRUND_AKKU,
	OTA_GRUND_KOCHT,
	OTA_GRUND_PLATTE,
} ota_grund_t;

ota_urteil_t ota_entscheiden(const ota_lage_t *l, ota_grund_t *grund);
bool ota_neuer(const char *angebot, const char *eigen);

/* --- Uhr aus dem Date-Kopf von Styr ------------------------------------ */

/* "Thu, 18 Dec 2026 01:44:37 GMT" → Sekunden seit 1970 (UTC). */
bool http_datum_lesen(const char *text, int64_t *sekunden);
/* Stunde in Mitteleuropa (MEZ, ab letztem Sonntag im März 1 Uhr UTC MESZ). */
int ortszeit_stunde(int64_t sekunden_utc);
bool ota_nacht(int stunde);

/* --- Download -------------------------------------------------------- */

typedef struct {
	void *ctx;
	/* GET des Abbilds. ab > 0: mit "Range: bytes=ab-". Liefert den
	 * HTTP-Status (0 ohne Antwort), den Beginn aus Content-Range (-1, wenn
	 * keiner kam) und den ETag ohne Anführungszeichen ("" ohne). */
	int (*oeffnen)(void *ctx, uint32_t ab, int64_t *bereich_ab, char *etag, size_t etag_groesse);
	/* >0: Bytes, 0: Ende des Körpers, <0: Abriss. */
	int (*lesen)(void *ctx, uint8_t *puffer, size_t groesse);
	void (*schliessen)(void *ctx);
	/* In die freie Partition, der Reihe nach. */
	bool (*schreiben)(void *ctx, const uint8_t *daten, size_t n);
	void (*summe)(void *ctx, const uint8_t *daten, size_t n);
	void (*summe_ende)(void *ctx, uint8_t aus[32]);
	/* Jemand wiegt oder drückt: sofort aufhören. */
	bool (*abbrechen)(void *ctx);
	void (*fortschritt)(void *ctx, int prozent);
	void (*warten)(void *ctx, uint32_t ms);
} ota_io_t;

typedef enum {
	OTA_GUT,
	OTA_ABGEBROCHEN,        /* kein Fehler, später wieder */
	OTA_KEINE_VERBINDUNG,   /* nach OTA_VERSUCHE Abrissen */
	OTA_ZU_GROSS,           /* passt nicht in die Partition */
	OTA_FALSCHE_GROESSE,    /* mehr oder weniger Bytes als angekündigt */
	OTA_FALSCHE_SUMME,
	OTA_FALSCHE_ANTWORT,    /* Status, Bereich oder ETag passen nicht */
	OTA_SCHREIBFEHLER,
} ota_ergebnis_t;

/* Lädt das Abbild nach "info" in die Partition. Ein Abriss wird bis zu
 * OTA_VERSUCHE Mal ab dem letzten Byte mit Range fortgesetzt; der ETag
 * (der SHA-256 bei Styr) muss dabei derselbe bleiben. Antwortet der Server
 * ohne Range mit 200, überliest ota_holen() den schon geschriebenen Teil.
 * GUT heißt: Größe und SHA-256 stimmen, die Plattform darf das Abbild
 * abschließen und als Startpartition setzen. */
ota_ergebnis_t ota_holen(const ota_io_t *io, const firmware_info_t *info, uint32_t partition_groesse,
                         uint8_t *puffer, size_t puffer_groesse);
const char *ota_ergebnis_text(ota_ergebnis_t e);

/* --- Bestätigen nach dem Start ----------------------------------------- */

/* Eine neue Fassung gilt erst, wenn alles davon einmal da war. */
typedef struct {
	bool offen;          /* läuft als PENDING_VERIFY */
	bool anzeige;
	bool wandler;
	bool styr;
	uint32_t start_ms;
} ota_probe_t;

typedef enum { PROBE_WARTEN, PROBE_BESTAETIGEN, PROBE_ZURUECK } probe_urteil_t;
probe_urteil_t ota_probe(const ota_probe_t *p, uint32_t jetzt_ms);

#endif
