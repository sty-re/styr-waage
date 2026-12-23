/*
 * Aufnehmen: ein Rezept beim Kochen aufnehmen (docs/schnittstelle.md ›
 * Aufnehmen). Hier steht, was ohne den Ablauf auskommt: die Meldungen
 * aufnahme_…, die Regel fürs Tarieren, Mengen und Einheiten zum Drehen
 * und die Suche nach Namen. Die Seiten und Eingaben dazu stehen in
 * ablauf_aufnahme.c.
 *
 * Alles liegt in Styr. Die Waage merkt sich nur, bis zu welcher Nummer sie
 * dem Tarieren gefolgt ist.
 */
#ifndef STYR_AUFNAHME_H
#define STYR_AUFNAHME_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stand.h"
#include "waage.h"

/* --- Meldungen ------------------------------------------------------ */

/* Eine Meldung "aufnahme_<art>". Was NULL, false oder 0 ist, fehlt darin. */
typedef struct {
	const char *art;        /* "wiegen", "verb" ... */
	const char *rezept;     /* nur beginnen */
	const char *zutat;
	const char *schritt;
	const char *name;
	const char *verb;
	const char *einheit;
	int32_t g;              /* nur wiegen */
	bool mit_tara_nr;       /* wiegen: tara.nr aus dem Stand, dem der Druck galt */
	uint32_t tara_nr;
	bool mit_menge;
	float menge;            /* < 0: null */
	bool mit_sekunden;
	int32_t sekunden;
	bool mit_runden;
	bool runden;
	bool nur_leer;          /* verwerfen: nur, wenn wirklich nichts eingetragen ist */
	bool dazu;
} aufnahme_meldung_t;

/* aufnahme: die id aus dem Stand, NULL beim Beginnen. */
size_t meldung_aufnahme(char *aus, size_t n, const char *id, const char *aufnahme, const aufnahme_meldung_t *m);

/* --- Tara -------------------------------------------------------------
 *
 * Jede angenommene Zutat zählt tara.nr hoch, gleich wer sie genommen hat.
 * Steigt sie um eins und zeigt die Waage dieses Gewicht, geht sie auf null.
 * Wird das Wiegen zurückgenommen (g kleiner als 0), schiebt sie ihre Null
 * zurück, aber nur, wenn sie selbst dafür tariert hat und ihre Null
 * seitdem niemand verändert hat. Nach dem ersten Stand und nach einem
 * Sprung merkt sie sich nur die Nummer.
 *
 * Nimmt jemand herunter, was steht, wird das die neue Null. War ein Gefäß
 * dabei (mehr als die Zutaten, die hier gewogen wurden) und ist die Platte
 * danach leer, merkt sich die Waage sein Gewicht samt Inhalt. Kommt es
 * zurück, gilt wieder die alte Null: Gleich viel ist nichts Neues, von mehr
 * zählt nur der Unterschied. Weniger bleibt stehen, das kann alles sein.
 * Eine Tara von Hand vergisst das Gefäß. */

#define AUFNAHME_TARA_NAH_G 5
#define AUFNAHME_TARA_STAPEL 8
/* Das Gefäß gilt als dasselbe bis 5 g oder 1 % daneben. */
#define AUFNAHME_GEFAESS_NAH_G 5.0f
#define AUFNAHME_GEFAESS_NAH_ANTEIL 0.01f
/* Leichter ist es keins, und bis hierhin ist die Platte leer. */
#define AUFNAHME_GEFAESS_MIN_G 10.0f

typedef struct {
	char id[STAND_ID_MAX];      /* leer: noch keine Aufnahme gesehen */
	uint32_t nr;
	float null_g;               /* waage.tara_g nach dem letzten eigenen Schritt */
	float vorher_g;             /* vor der Tara, die gerade auf Ruhe wartet */
	bool wartet;
	int anzahl;
	float g[AUFNAHME_TARA_STAPEL];  /* 0: das hat eine andere Waage gewogen */
	float zutaten_g;            /* davon steht auf der Platte */
	float gefaess_g;            /* heruntergenommen, mit Inhalt; 0: keins */
	float gefaess_zutaten_g;
	int im_gefaess;             /* so viele aus g[] sind mit weg */
} aufnahme_tara_t;

typedef enum {
	AUFNAHME_TARA_NICHTS,
	AUFNAHME_TARA_NEUE_NR,      /* gemerkt, die Null bleibt */
	AUFNAHME_TARA_GESETZT,
	AUFNAHME_TARA_ZURUECK,
} aufnahme_tara_tat_t;

/* Nach jedem Stand mit einer Aufnahme. */
aufnahme_tara_tat_t aufnahme_tara_folgen(aufnahme_tara_t *t, const stand_aufnahme_t *a, waage_t *w);
/* Nach jeder Messung: Eine Tara, die auf Ruhe gewartet hat, ist gesetzt. */
void aufnahme_tara_takt(aufnahme_tara_t *t, const waage_t *w);
/* Danach, wenn die Platte ruhig ist: etwas heruntergenommen oder das Gefäß
 * zurück? true, wenn die Null jetzt woanders liegt. */
bool aufnahme_gefaess_takt(aufnahme_tara_t *t, waage_t *w);
/* Dieselbe Last zeigt nach dem Schlafen etwas anderes: Null nachziehen. */
void aufnahme_tara_nachziehen(aufnahme_tara_t *t, waage_t *w, float g);

/* --- Mengen und Einheiten --------------------------------------------- */

#define AUFNAHME_MENGE_MAX 9999.0f

/* Eine Rastung weiter, auf das Raster gerundet: g und ml in 1 (unter 20),
 * 5 (unter 200) und 10, kg und l in 0,1, EL, TL und Stück in halben, alles
 * andere in 1. Nach unten bis zum ersten Schritt über 0. Ohne Menge
 * (< 0) beginnt Drehen nach rechts bei 1. */
float aufnahme_menge_drehen(float menge, const char *einheit, int schritte);
/* "500", "2,5". */
void aufnahme_menge_text(char *aus, size_t n, float menge);
/* "500 g Hackfleisch", "2 Zwiebeln" (Stück wird nicht genannt), "Salz". */
void aufnahme_zutat_text(char *aus, size_t n, const stand_aufnahme_zutat_t *z);
/* Die nächste Einheit reihum. eigene: die der Zutat; steht sie nicht in
 * der Liste, kommt sie davor. */
const char *aufnahme_einheit_naechste(const char *jetzt, const char *eigene);
/* Minuten: unter 20 in 1, unter 120 in 5, darüber in 15, höchstens 48 h. */
int aufnahme_minuten_drehen(int minuten, int schritte);

/* --- Suche nach Namen --------------------------------------------------- */

#define AUFNAHME_TREFFER_MAX 3
/* Mehr Zeichen nimmt die Tastatur nicht; mit Umlauten 80 Byte. */
#define AUFNAHME_EINGABE_ZEICHEN 40
#define AUFNAHME_NAMEN_JSON_MAX 1536

typedef struct {
	int anzahl;
	char treffer[AUFNAHME_TREFFER_MAX][STAND_NAME_MAX];
	char eigener[STAND_NAME_MAX];   /* leer: steht schon unter den Treffern */
} aufnahme_namen_t;

/* "/waage/v1/namen?q=k%C3%A4". false, wenn der Platz nicht reicht. */
#define AUFNAHME_PFAD_MAX (32 + 3 * STAND_NAME_MAX)
bool aufnahme_namen_pfad(char *aus, size_t n, const char *q);
/* Antwort darauf. Nur unter der Sperre des Ablaufs aufrufen (json.h). */
bool aufnahme_namen_lesen(const char *json, size_t n, aufnahme_namen_t *aus);
/* Dasselbe für Verben aus dem Stand: was mit q beginnt. */
void aufnahme_verben_suchen(const stand_aufnahme_t *a, const char *q, aufnahme_namen_t *aus);

#endif
