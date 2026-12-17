/*
 * Kleiner Prüfrahmen: ein Programm je Datei, jede Prüfung ein Aufruf von
 * LAUF(). Ein Programm endet mit 1, wenn eine Bedingung nicht hielt.
 */
#ifndef STYR_PRUEFEN_H
#define STYR_PRUEFEN_H

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

extern int pruef_fehler_jetzt;

#define PRUEFE(bed)                                                                   \
	do {                                                                              \
		if (!(bed)) {                                                                 \
			printf("    FEHLER %s:%d: %s\n", __FILE__, __LINE__, #bed);              \
			pruef_fehler_jetzt++;                                                     \
		}                                                                             \
	} while (0)

#define PRUEFE_GLEICH(ist, soll)                                                      \
	do {                                                                              \
		long long _i = (long long)(ist), _s = (long long)(soll);                      \
		if (_i != _s) {                                                               \
			printf("    FEHLER %s:%d: %s ist %lld, soll %lld\n", __FILE__, __LINE__,  \
			       #ist, _i, _s);                                                    \
			pruef_fehler_jetzt++;                                                     \
		}                                                                             \
	} while (0)

#define PRUEFE_HOECHSTENS(ist, grenze)                                                \
	do {                                                                              \
		double _i = (double)(ist), _g = (double)(grenze);                             \
		if (!(_i <= _g)) {                                                            \
			printf("    FEHLER %s:%d: %s ist %.4f, höchstens %.4f\n", __FILE__,       \
			       __LINE__, #ist, _i, _g);                                          \
			pruef_fehler_jetzt++;                                                     \
		}                                                                             \
	} while (0)

#define PRUEFE_NAHE(ist, soll, tol)                                                   \
	do {                                                                              \
		double _i = (double)(ist), _s = (double)(soll);                               \
		if (!(fabs(_i - _s) <= (double)(tol))) {                                      \
			printf("    FEHLER %s:%d: %s ist %.4f, soll %.4f ± %.4f\n", __FILE__,     \
			       __LINE__, #ist, _i, _s, (double)(tol));                           \
			pruef_fehler_jetzt++;                                                     \
		}                                                                             \
	} while (0)

#define PRUEFE_TEXT(ist, soll)                                                        \
	do {                                                                              \
		const char *_i = (ist), *_s = (soll);                                         \
		if (strcmp(_i, _s) != 0) {                                                    \
			printf("    FEHLER %s:%d: %s ist\n      %s\n    soll\n      %s\n",         \
			       __FILE__, __LINE__, #ist, _i, _s);                                \
			pruef_fehler_jetzt++;                                                     \
		}                                                                             \
	} while (0)

#define LAUF(fn) pruef_lauf(#fn, fn)

void pruef_lauf(const char *name, void (*fn)(void));
int pruef_ende(const char *datei);

/* Zahlen, die in den Bericht gehören ("Verzug 54 ms"). */
void pruef_wert(const char *was, double wert, const char *einheit);

/* --- Erzeugte Verläufe ------------------------------------------------ */

typedef struct {
	uint64_t s;
	int hat_zweiten;
	double zweiter;
} zufall_t;

void zufall_start(zufall_t *z, uint64_t saat);
double zufall_gleich(zufall_t *z);   /* [0, 1) */
double zufall_normal(zufall_t *z);   /* Mittel 0, Streuung 1 */

#endif
