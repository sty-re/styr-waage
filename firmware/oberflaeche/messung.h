/*
 * Messen der Oberfläche: Bildzeit, neu gezeichnete Pixel und die Zeit in
 * oberflaeche_zeigen(), je Abschnitt (Seite oder Szenario).
 *
 * Die Plattform meldet ihre Uhr in Mikrosekunden an, messung_start()
 * hängt sich an die Ereignisse der Anzeige (REFR_START, FLUSH_START,
 * REFR_READY). Ein Bild ist ein Durchlauf von LVGL, der Pixel ausgibt;
 * Durchläufe ohne Ausgabe zählen nicht.
 *
 * Benutzt von simulator/ (Messmodus), web/ (Web-Demo) und auf dem Gerät
 * mit CONFIG_STYR_MESSEN_OBERFLAECHE. Ohne messung_start() kostet nichts
 * davon Zeit.
 */
#ifndef STYR_MESSUNG_H
#define STYR_MESSUNG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lvgl.h"

#ifndef MESSUNG_ABSCHNITTE
#define MESSUNG_ABSCHNITTE 128
#endif
#ifndef MESSUNG_WERTE
#define MESSUNG_WERTE 256 /* Bilder je Abschnitt, ältere werden überschrieben */
#endif

typedef uint64_t (*messung_uhr_fn)(void);

/* Das zuletzt ausgegebene Bild. */
typedef struct {
	uint32_t nr;          /* zählt ab 1 */
	uint64_t start_us;    /* REFR_START */
	uint64_t ende_us;     /* REFR_READY */
	uint32_t pixel;       /* ausgegeben, Summe der Flächen */
	uint32_t teile;       /* Aufrufe von flush */
	lv_area_t huelle;     /* umschließendes Rechteck aller Flächen */
} messung_bild_t;

void messung_start(lv_display_t *d, messung_uhr_fn uhr_us);
bool messung_laeuft(void);

/* Folgende Bilder zählen zu diesem Abschnitt. Gleiche Namen sammeln
 * zusammen. Der Text muss gültig bleiben. */
void messung_abschnitt(const char *name);

/* Um oberflaeche_zeigen() herum: misst das Bauen und Auffrischen. */
void messung_zeigen_start(void);
void messung_zeigen_ende(void);

/* Eine gemessene Dauer, die nicht zu einem Bild gehört (Dekodieren,
 * Speichern, Warten auf eine Sperre). Zählt wie "zeigen" im Abschnitt
 * name. */
void messung_dauer(const char *name, uint64_t dauer_us);

/* Kurzer Name einer Seite (seite_t) für Abschnitte. */
const char *messung_seite_name(int seite);

const messung_bild_t *messung_letztes_bild(void);

/* Alle Abschnitte als Markdown-Tabelle (Bildzeit Mittel, p95, Maximum,
 * Pixel je Bild, Zeit in oberflaeche_zeigen oder messung_dauer). Gibt
 * die Länge zurück. */
size_t messung_bericht(char *aus, size_t n);

/* Kennzahlen eines Abschnitts, für eigene Tabellen. false: unbekannt. */
typedef struct {
	uint32_t bilder;
	double mittel_ms, p95_ms, max_ms;
	double pixel_mittel;
	uint32_t pixel_max;
	uint32_t zeigen_anzahl;
	double zeigen_mittel_ms, zeigen_max_ms;
} messung_werte_t;

bool messung_werte(const char *name, messung_werte_t *w);

void messung_leeren(void);

#endif
