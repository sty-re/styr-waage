/*
 * Die Waage ohne Hardware: aus Rohwerten des Wandlers wird das angezeigte
 * Gewicht.
 *
 *   brutto = gefiltert((roh - null_roh) * faktor) - null_fein
 *   netto  = brutto - tara
 *
 * - null_roh und faktor kommen aus dem Abgleich und liegen im NVS.
 * - null_fein ist der Nullpunkt dieser Sitzung in Gramm: beim Einschalten
 *   gesetzt (unter 100 g und ruhig) und danach in Ruhe langsam
 *   nachgeführt, nur nahe null.
 * - Tara gilt für jedes Gewicht im Bereich. Ist die Platte gerade in
 *   Bewegung, wartet die Tara bis zu 1,5 s auf Ruhe.
 * - Ab 5100 g brutto oder wenn der Wandler anschlägt: Überlast.
 *
 * Alle Zeiten ergeben sich aus der Zahl der Messungen und dem Takt.
 */
#ifndef STYR_WAAGE_H
#define STYR_WAAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "filter.h"

#define WAAGE_UEBERLAST_G 5100.0f
#define WAAGE_EINSCHALTNULL_G 100.0f
#define WAAGE_ABGLEICH_MIN_G 500.0f
#define WAAGE_ABGLEICH_MAX_G 5000.0f

/* Was im NVS liegt. */
typedef struct {
	int32_t null_roh;  /* Zählschritte bei leerer Platte */
	float faktor;      /* Gramm je Zählschritt */
	bool gueltig;      /* false: nie abgeglichen */
} abgleich_t;

typedef enum {
	ABGLEICH_OK = 0,
	ABGLEICH_UNRUHIG,      /* Wert nicht stabil */
	ABGLEICH_BEREICH,      /* Gewicht außerhalb 500 g bis 5 kg */
	ABGLEICH_ZU_LEICHT,    /* aufgelegtes Gewicht passt nicht zur Angabe */
	ABGLEICH_OHNE_NULL,    /* erst die leere Platte messen */
} abgleich_ergebnis_t;

typedef struct {
	filter_t filter;
	anzeige_t anzeige;
	abgleich_t abgleich;
	float takt_hz;

	float null_fein_g;
	float nachgefuehrt_g;   /* Summe der Nachführung dieser Sitzung */
	float tara_g;
	bool tara_aktiv;
	int tara_wartet;        /* Messungen, die eine Tara noch auf Ruhe wartet */

	bool null_entschieden;  /* Einschaltnull gesetzt oder verworfen */
	int messungen;          /* seit Start oder Aufwachen */
	int ruhig;              /* Messungen in Folge mit stabil */

	float brutto_g;
	float netto_g;
	int32_t gramm;          /* angezeigt, netto, ganze Gramm */
	bool stabil;
	bool ueberlast;

	/* Abgleich in zwei Schritten */
	bool abgleich_null_da;
	float abgleich_null_g;  /* gefilterter Wert bei leerer Platte */
} waage_t;

void waage_start(waage_t *w, const abgleich_t *a, float takt_hz);

/* Eine Messung des Wandlers. gesaettigt: der Wandler meldet Anschlag. */
void waage_messung(waage_t *w, int32_t roh, bool gesaettigt);

/* Nach dem Schlafen: Filter auf den ersten Wert setzen, Tara bleibt. */
void waage_aufwachen(waage_t *w);

/* Rohwert ohne Filter in Gramm brutto, für das Nachmessen im Schlaf. */
float waage_roh_in_gramm(const waage_t *w, int32_t roh);

/* Tara auf das aufliegende Gewicht. Wartet bis zu 1,5 s auf Ruhe. */
void waage_tara(waage_t *w);
void waage_tara_loeschen(waage_t *w);

/* Abgleich: erst die leere Platte, dann das bekannte Gewicht. Gibt beim
 * zweiten Schritt den neuen Abgleich zum Sichern zurück. */
abgleich_ergebnis_t waage_abgleich_null(waage_t *w);
abgleich_ergebnis_t waage_abgleich_gewicht(waage_t *w, float gewicht_g, abgleich_t *neu);

/* Ist das Gewicht bereit zur ersten Anzeige (Einschaltnull entschieden)? */
static inline bool waage_bereit(const waage_t *w) { return w->null_entschieden; }

#endif
