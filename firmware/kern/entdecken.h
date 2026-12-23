/*
 * Modus "Entdecken": Rezepte aus Styr durchblättern, ansehen und das
 * Kochen starten, ohne Hardware.
 *
 * Schnittstelle (docs/schnittstelle.md, Abschnitt Entdecken):
 * - GET /waage/v1/rezepte?ab=<n>&anzahl=20
 * - GET /waage/v1/rezept/<id>
 * - POST /waage/v1/melden { "art": "kochen", "id": "...", "rezept": "<id>" }
 */
#ifndef STYR_ENTDECKEN_H
#define STYR_ENTDECKEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "stand.h"

#define ENTDECKEN_SEITE_ANZAHL 20
#define ENTDECKEN_CACHE_MAX 60
#define ENTDECKEN_ZUTATEN_MAX 24
#define ENTDECKEN_SCHRITTE_MAX 16
#define ENTDECKEN_SCHRITT_TEXT_MAX 640
#define ENTDECKEN_MENGE_MAX 40
#define ENTDECKEN_NACHLADEN_VORLAUF 3

typedef struct {
	char id[STAND_ID_MAX];
	char titel[STAND_TITEL_MAX];
	int16_t minuten;            /* < 0 wenn nicht angegeben */
	int16_t portionen;          /* 0 wenn nicht angegeben */
	char bild[STAND_BILD_MAX];  /* leer wenn kein Foto */
} entdecken_eintrag_t;

typedef struct {
	char name[STAND_NAME_MAX];
	char menge[ENTDECKEN_MENGE_MAX];
} entdecken_zutat_t;

typedef struct {
	char text[ENTDECKEN_SCHRITT_TEXT_MAX];
	int16_t minuten;            /* < 0 wenn nicht angegeben */
	char bild[STAND_BILD_MAX];
} entdecken_schritt_t;

typedef struct {
	char id[STAND_ID_MAX];
	char titel[STAND_TITEL_MAX];
	int16_t minuten;
	int16_t portionen;
	char bild[STAND_BILD_MAX];
	entdecken_zutat_t zutaten[ENTDECKEN_ZUTATEN_MAX];
	int anzahl_zutaten;
	entdecken_schritt_t schritte[ENTDECKEN_SCHRITTE_MAX];
	int anzahl_schritte;
	bool geladen;
} entdecken_rezept_t;

typedef struct {
	entdecken_eintrag_t eintraege[ENTDECKEN_CACHE_MAX];
	int anzahl;                 /* geladene Einträge im Speicher */
	int gesamt;                 /* Gesamtanzahl laut Styr */
	bool geladen;               /* mindestens eine Liste erfolgreich geladen */
	bool laden_laeuft;
	int angefragt_ab;
	bool fehler;                /* letzter Abruf fehlgeschlagen */
	bool veraltet;              /* ein Rezept kam dazu: beim nächsten Öffnen neu laden */
} entdecken_liste_t;

void entdecken_liste_init(entdecken_liste_t *l);
void entdecken_rezept_init(entdecken_rezept_t *r);

/* Liest eine Seite aus GET /waage/v1/rezepte?ab=<ab>&anzahl=20 in den
 * Speicher. Bei ab == 0 wird die Liste ersetzt, bei ab > 0 angehängt.
 * Bei ungültigem JSON bleibt ein vorhandener Speicherstand erhalten. */
bool entdecken_liste_lesen(const char *json, size_t n, int ab, entdecken_liste_t *l);

/* Liest ein einzelnes Rezept aus GET /waage/v1/rezept/<id>. */
bool entdecken_rezept_lesen(const char *json, size_t n, entdecken_rezept_t *r);

/* true, wenn die nächste Seite ab l->anzahl nachgeladen werden soll. */
bool entdecken_nachladen_noetig(const entdecken_liste_t *l, int auswahl);

#endif
