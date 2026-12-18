/*
 * Adaptiver Gewichtsfilter.
 *
 * Drei Stufen je Messung:
 *
 * 1. Median über die letzten fünf Werte (ab 60 Messungen/s) oder drei
 *    (darunter, etwa 40 Hz beim CS1237). Er nimmt einzelne, bei fünf auch
 *    doppelte Ausreißer heraus (Stoß gegen den Tisch, Störung auf der
 *    Leitung) und verzögert eine Rampe nur um die Hälfte seiner Länge.
 * 2. Exponentielle Glättung, deren Stärke von der Änderung abhängt. Zwei
 *    Maße zählen: die Abweichung zwischen Median und geglättetem Wert
 *    (schnelle, große Änderungen) und ihr gleitendes Mittel über etwa
 *    zehn Messungen (Trend: langsames Rieseln, das im Rauschen der
 *    einzelnen Messung untergeht). Liegen beide im Rauschband, glättet
 *    der Filter stark (ruhige Anzeige). Wachsen sie, folgt er fast
 *    ungeglättet (kein Verzug beim Einschütten). Nach einer Bewegung
 *    klingt die Stärke über einige Messungen ab, damit der Wert schnell
 *    einschwingt.
 * 3. Stabilität: Der geglättete Wert hat sich über 0,5 s um weniger als
 *    1 g bewegt.
 *
 * Die Anzeige-Hysterese (anzeige_t) sitzt hinter dem Filter und rundet
 * auf ganze Gramm. Steht der Wert (stabil), springt die letzte Stelle
 * erst, wenn er die angezeigte Zahl um mehr als 0,5 g plus Hysterese
 * verlässt. In Bewegung wird nur gerundet, damit die Zahl beim
 * Einschütten nicht zusätzlich hinterherhinkt.
 *
 * Alle Werte in Gramm. Reines C11, keine Abhängigkeit von ESP-IDF.
 */
#ifndef STYR_FILTER_H
#define STYR_FILTER_H

#include <stdbool.h>
#include <stdint.h>

#define FILTER_MEDIAN 5
#define FILTER_FENSTER_MAX 128 /* Stabilitätsfenster, reicht bis 256 Messungen/s */

typedef struct {
	float takt_hz;       /* Messungen je Sekunde */
	int median;          /* 3 oder 5 */
	float band_g;        /* Abweichung, bis zu der stark geglättet wird */
	float voll_g;        /* ab dieser Abweichung folgt der Filter ungeglättet */
	float trend_band_g;  /* dasselbe für das gleitende Mittel der Abweichung */
	float trend_voll_g;
	float trend_mittel;  /* Gewicht der alten Werte im gleitenden Mittel, je Messung */
	float alpha_ruhe;    /* Glättung im Stand */
	float nachlauf;      /* Abklingfaktor der Stärke nach einer Bewegung, je Messung */
	float stabil_g;      /* Bewegung, unter der der Wert als stabil gilt */
	float stabil_s;      /* Dauer, über die der Wert ruhig sein muss */
} filter_param_t;

typedef struct {
	filter_param_t p;
	float median_puffer[FILTER_MEDIAN];
	int median_pos;
	float wert;          /* geglätteter Wert */
	float trend;         /* gleitendes Mittel der Abweichung */
	float alpha_nach;    /* abklingende Mindeststärke nach Bewegung */
	bool bereit;
	float fenster[FILTER_FENSTER_MAX];
	int fenster_laenge;
	int fenster_pos;
	int fenster_anzahl;
	bool stabil;
} filter_t;

/* Werte, die die Zahlen aus docs/anforderungen.md bei 80 Messungen/s
 * erreichen. Die Tests in tests/test_filter.c prüfen genau diese. */
filter_param_t filter_standard(float takt_hz);

void filter_start(filter_t *f, const filter_param_t *p);

/* Eine Messung hinein, der geglättete Wert heraus. */
float filter_messung(filter_t *f, float g);

/* Setzt alle Stufen auf einen Wert, etwa nach dem Aufwachen oder einem
 * Abgleich. Danach gilt der Wert noch nicht als stabil. */
void filter_neustart(filter_t *f, float g);

/* Verschiebt alle Stufen um denselben Betrag, ohne die Stabilität zu
 * verlieren. Für Nullsetzen beim Einschalten. */
void filter_verschieben(filter_t *f, float delta_g);

static inline float filter_wert(const filter_t *f) { return f->wert; }
static inline bool filter_stabil(const filter_t *f) { return f->stabil; }

/* --- Anzeige auf ganze Gramm mit Hysterese --------------------------- */

typedef struct {
	float hysterese_g;
	int32_t gramm;
	bool gesetzt;
} anzeige_t;

void anzeige_start(anzeige_t *a, float hysterese_g);
int32_t anzeige_runden(anzeige_t *a, float g, bool stabil);

#endif
