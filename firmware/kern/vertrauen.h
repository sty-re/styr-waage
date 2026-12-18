/*
 * Vertrauen in Styr über https (docs/schnittstelle.md › Zertifikat).
 *
 * Styr steht im Hausnetz hinter Caddy mit einer eigenen CA. Die Waage
 * holt deren Wurzelzertifikat beim Einrichten, aber sie glaubt ihm erst,
 * wenn ein Mensch den Fingerabdruck mit dem auf der Koppelseite in Styr
 * verglichen und mit dem Knopf bestätigt hat. Danach verlangt sie genau
 * diese CA für jede Verbindung: Kanal, Melden, Fotos, Firmware.
 *
 * - Prüfbar gegen den öffentlichen Bestand: keine Frage, kein Speichern.
 * - Eigene CA: Fingerabdruck zeigen. Bestätigt wird sie mit dem
 *   Schlüssel nach dem Koppeln gespeichert, abgelehnt wird sie vergessen.
 * - Im Betrieb lehnt TLS das Zertifikat ab: Fehlerseite mit Grund und
 *   dem Weg zum neuen Koppeln, nie still weiter.
 *
 * Hier nur die Entscheidungen. Verbinden, Hash und Speichern macht die
 * Plattform (main/netz.c, main/speicher.c).
 */
#ifndef STYR_VERTRAUEN_H
#define STYR_VERTRAUEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ABDRUCK_LAENGE 32   /* SHA-256 */
/* 16 Gruppen zu vier Zeichen, vier Zeilen: 64 + 12 Leerzeichen + 3
 * Zeilenumbrüche + Ende. */
#define ABDRUCK_TEXT 80

/* Was die Plattform beim Einrichten über die https-Adresse herausfand. */
typedef enum {
	PRUEFUNG_KEINE_VERBINDUNG,
	PRUEFUNG_OEFFENTLICH,   /* Kette gegen den öffentlichen Bestand gültig */
	PRUEFUNG_EIGENE_CA,     /* Styr liefert eine CA, unter der die Kette gilt */
	PRUEFUNG_OHNE_CA,       /* weder öffentlich noch mit einer gelieferten CA prüfbar */
} pruefung_t;

typedef enum {
	EINRICHTEN_KOPPELN,     /* weiter zum Koppelcode */
	EINRICHTEN_FRAGEN,      /* Fingerabdruck zeigen, der Mensch entscheidet */
	EINRICHTEN_FEHLER,      /* auf der Adresse bleiben, mit Grund */
} einrichten_urteil_t;

/* grund: Text für die Fehlerzeile, nur bei EINRICHTEN_FEHLER gesetzt. */
einrichten_urteil_t vertrauen_einrichten(pruefung_t p, const char **grund);

/* Im Betrieb: Eine Verbindung zu Styr wurde vom TLS abgelehnt, weil das
 * Zertifikat nicht passt. */
typedef enum {
	ZERTIFIKAT_GUT,
	ZERTIFIKAT_GEAENDERT,   /* bestätigte CA, Styr zeigt eine andere */
	ZERTIFIKAT_UNGUELTIG,   /* ohne eigene CA: das öffentliche Zertifikat gilt nicht */
} zertifikat_lage_t;

zertifikat_lage_t vertrauen_abgelehnt(bool ca_gespeichert);

/* Überschrift und Grund für die Fehlerseite. */
const char *zertifikat_titel(zertifikat_lage_t l);
const char *zertifikat_grund(zertifikat_lage_t l);

/* "3F2A 9C11 07BE D4E0\n..." in Großbuchstaben, vier Zeilen zu vier
 * Gruppen. Styr zeigt auf der Koppelseite dieselbe Zeichenfolge. */
void abdruck_text(const uint8_t abdruck[ABDRUCK_LAENGE], char *aus, size_t groesse);

#endif
