/*
 * Der Stand, den Styr über /waage/v1/live schickt (docs/schnittstelle.md).
 * Feste Größen, kein Heap. Zu lange Texte werden an einer Zeichengrenze
 * gekürzt, zu viele Zutaten oder Timer abgeschnitten.
 */
#ifndef STYR_STAND_H
#define STYR_STAND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define STAND_ID_MAX 48
#define STAND_NAME_MAX 96
#define STAND_TITEL_MAX 128
#define STAND_TEXT_MAX 768
#define STAND_BILD_MAX 192
#define STAND_FASSUNG_MAX 24
/* Kennzeichen der Platine, "testboard": der Projektname im Abbild ohne
 * "styr-waage-" (32 Byte in esp_app_desc_t, also höchstens 20 Zeichen). */
#define STAND_PLATINE_MAX 24
#define STAND_WIEGEN_MAX 12
#define STAND_TIMER_MAX 6

typedef struct {
	char id[STAND_ID_MAX];
	char name[STAND_NAME_MAX];
	float ziel_g;
	bool erledigt;
	float gewogen_g;     /* von einer Waage gemeldet, sonst -1 */
} stand_zutat_t;

typedef struct {
	char id[STAND_ID_MAX];
	int32_t rest_ms;
	bool laeuft;
} stand_timer_t;

typedef struct {
	char rezept_id[STAND_ID_MAX];
	char titel[STAND_TITEL_MAX];
	int seite;           /* ab 0, die Zutatenseite ist 0 */
	int seiten;
	char text[STAND_TEXT_MAX];
	char bild[STAND_BILD_MAX];   /* leer: kein Foto */
	int anzahl_wiegen;
	stand_zutat_t wiegen[STAND_WIEGEN_MAX];
	int anzahl_timer;
	stand_timer_t timer[STAND_TIMER_MAX];
} stand_kochen_t;

typedef struct {
	char auftrag[STAND_ID_MAX];
	char name[STAND_NAME_MAX];
	float bisher_g;
	int32_t rest_ms;
} stand_vorrat_t;

typedef struct {
	uint32_t nr;
	bool kochen_da;
	stand_kochen_t kochen;
	bool vorrat_da;
	stand_vorrat_t vorrat;
	/* Die Fassung, die Styr für diese Platine bereithält, aus "fassungen";
	 * leer, wenn es keine gibt. */
	char fassung[STAND_FASSUNG_MAX];
} stand_t;

typedef enum {
	STAND_OK = 0,
	STAND_KEIN_JSON = -1,
	STAND_OHNE_NR = -2,
} stand_fehler_t;

/* platine: das eigene Kennzeichen, für "fassungen". */
int stand_lesen(const char *json, size_t laenge, const char *platine, stand_t *aus);

#endif
