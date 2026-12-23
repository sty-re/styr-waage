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
#define STAND_AUFNAHME_ZUTATEN_MAX 8
#define STAND_AUFNAHME_NAMEN_MAX 8
#define STAND_AUFNAHME_VERBEN_MAX 12
#define STAND_AUFNAHME_VERB_MAX 64
#define STAND_AUFNAHME_NEBENBEI_MAX 3
#define STAND_AUFNAHME_TEXT_MAX 256
#define STAND_EINHEIT_MAX 64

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

/* Was die Waage beim Aufnehmen zeigt, solange nichts Neues auf ihr liegt.
 * Kennt die Firmware den Wert nicht, gilt "wiegen". */
typedef enum {
	ANSICHT_WIEGEN,
	ANSICHT_VERB,
	ANSICHT_UHR,
	ANSICHT_DURCHSEHEN,
} stand_ansicht_t;

typedef struct {
	char id[STAND_ID_MAX];
	char name[STAND_NAME_MAX];
	char einheit[STAND_EINHEIT_MAX];   /* leer: keine */
	float menge;                       /* < 0: keine */
	bool gemessen;
} stand_aufnahme_zutat_t;

typedef struct {
	char id[STAND_ID_MAX];
	char verb[STAND_AUFNAHME_VERB_MAX];
	int32_t gelaufen_ms;               /* beim Absenden, die Waage zählt weiter */
} stand_aufnahme_lauf_t;

/* "rezept" steht nur für das Telefon im Stand und wird nicht gelesen. */
typedef struct {
	char id[STAND_ID_MAX];
	bool nachkochen;
	char titel[STAND_NAME_MAX];
	stand_ansicht_t ansicht;
	int nr;                            /* Schritt, ab 1 */
	bool schritt_da;
	stand_aufnahme_lauf_t schritt;
	char text[STAND_AUFNAHME_TEXT_MAX];
	bool laeuft;
	bool allein;
	int32_t dauer_ms;                  /* Ziel beim Nachkochen, 0: keins */
	int anzahl_zutaten;
	stand_aufnahme_zutat_t zutaten[STAND_AUFNAHME_ZUTATEN_MAX];
	int anzahl_nebenbei;
	stand_aufnahme_lauf_t nebenbei[STAND_AUFNAHME_NEBENBEI_MAX];
	char zuletzt[STAND_ID_MAX];
	int anzahl_vorschlaege;
	char vorschlaege[STAND_AUFNAHME_NAMEN_MAX][STAND_NAME_MAX];
	int anzahl_verben;
	char verben[STAND_AUFNAHME_VERBEN_MAX][STAND_AUFNAHME_VERB_MAX];
	bool zurueck;
	bool tara_da;
	uint32_t tara_nr;
	int32_t tara_g;
	int anders;                        /* < 0: steht nicht da */
} stand_aufnahme_t;

typedef struct {
	uint32_t nr;
	bool kochen_da;
	stand_kochen_t kochen;
	bool vorrat_da;
	stand_vorrat_t vorrat;
	bool aufnahme_da;    /* jemand nimmt ein Rezept auf */
	stand_aufnahme_t aufnahme;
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
