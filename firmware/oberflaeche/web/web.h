/*
 * Web-Demo: Kern und Oberfläche der Waage, mit Emscripten nach
 * WebAssembly übersetzt. haupt.c ist die Plattform (Anzeige, Berührung,
 * Drehknopf, Wandler, Ton, Speicher), styr.c spielt Styr dahinter.
 * Kein Netz: Antworten kommen mit kurzer Verzögerung aus dem Speicher.
 */
#ifndef STYR_WEB_H
#define STYR_WEB_H

#include <stdbool.h>
#include <stdint.h>

#include "ablauf.h"
#include "json.h"

extern ablauf_t ablauf;
extern waage_t waage;
extern postausgang_t postausgang;

/* Millisekunden seit dem Laden der Seite. */
uint32_t web_ms(void);
/* Dasselbe in Mikrosekunden, für das Messen. */
uint64_t web_us(void);

/* Später ausführen, wie eine Antwort aus dem Netz. text wird kopiert. */
typedef void (*spaeter_fn)(const char *text, int wert);
void spaeter(uint32_t in_ms, spaeter_fn fn, const char *text, int wert);

/* --- Gespielter Styr (styr.c) -------------------------------------- */

void styr_start(void);
void styr_erreichbar(bool ja);
bool styr_ist_erreichbar(void);
/* Je Bild der Seite: Kanal, Postausgang, Timer. */
void styr_takt(uint32_t jetzt_ms);
void styr_rezepte_laden(int ab);
void styr_rezept_laden(const char *id);
void styr_bild_laden(const char *pfad);
/* Eine Bitte vom Telefon, etwas für den Vorrat zu wiegen. */
void styr_vorrat_auftrag(void);
/* Suche nach Namen beim Aufnehmen, GET /waage/v1/namen. */
void styr_namen_suchen(const char *q);
/* Die Waage hat geschlafen oder wurde neu gestartet: Kanal neu. */
void styr_kanal_neu(void);

/* JSON in einen festen Puffer schreiben. */
typedef struct {
	char *p;
	size_t n, laenge;
} puffer_t;
void anhaengen(puffer_t *b, const char *fmt, ...);
void text_anhaengen(puffer_t *b, const char *t);
int minuten_im_schritt(const char *t);

/* --- Aufnehmen beim gespielten Styr (aufnahme.c) ----------------------- */

void auf_styr_start(void);
/* Hängt ,"aufnahme":{…} an, wenn gerade jemand aufnimmt. */
void auf_styr_schreiben(puffer_t *b, uint32_t jetzt);
/* Eine Meldung aufnahme_<art>. Gibt den HTTP-Status zurück. */
int auf_styr_melden(const json_t *j, const char *art, uint32_t jetzt, const char **fehler);
/* true: Es liegt etwas anderes da, die Vorschläge passen nicht mehr. */
bool auf_styr_gewicht(int g, bool stabil, int tara_nr);
void auf_styr_namen(puffer_t *b, const char *q);

/* --- Beispielrezepte (rezepte.c) ------------------------------------ */

#define BSP_ZUTATEN_MAX 12
#define BSP_SCHRITTE_MAX 6

typedef struct {
	const char *name;
	const char *menge;   /* fertiger Text, NULL ohne Menge */
	float g;             /* > 0: wird gewogen */
	int seite;           /* auf dieser Kochseite (ab 1, ein Satz je Seite) */
} bsp_zutat_t;

/* Ein Schritt der Zubereitung. Die Kochseiten sind seine Sätze (". "),
 * "10 Minuten" in einem Satz stellt dort einen Timer. */
typedef struct {
	const char *text;
	const char *foto;    /* Id des Fotos oder NULL */
} bsp_schritt_t;

typedef struct {
	const char *id;
	const char *titel;
	int minuten;
	int portionen;
	const char *foto;
	bsp_zutat_t zutaten[BSP_ZUTATEN_MAX];
	int anzahl_zutaten;
	bsp_schritt_t schritte[BSP_SCHRITTE_MAX];
	int anzahl_schritte;
} bsp_rezept_t;

extern const bsp_rezept_t BSP_REZEPTE[];
extern const int BSP_ANZAHL;
/* Die Beispiele und dahinter, was in dieser Sitzung aufgenommen wurde. */
int bsp_anzahl(void);
const bsp_rezept_t *bsp_rezept(int i);
const bsp_rezept_t *rezept_suchen(const char *id);
/* Ein aufgenommenes Rezept; das älteste fällt weg, wenn es zu viele sind. */
bsp_rezept_t *bsp_eigenes_neu(const char *titel);
void bsp_eigene_zutat(bsp_rezept_t *r, const char *name, const char *menge, float g, int seite);
void bsp_eigener_schritt(bsp_rezept_t *r, const char *text);

/* Datei unter /beispiele zur Id eines Fotos, NULL wenn unbekannt. */
const char *bsp_foto_datei(const char *foto_id);

#endif
