/*
 * Innenleben des Ablaufs, nur für ablauf.c und ablauf_aufnahme.c.
 */
#ifndef STYR_ABLAUF_INTERN_H
#define STYR_ABLAUF_INTERN_H

#include "ablauf.h"
#include "json.h"

typedef struct {
	ding_art_t art;
	const char *name;       /* nie NULL, wenn art gesetzt ist */
	int nr;
} ding_t;

/* --- ablauf.c --------------------------------------------------------- */

/* Ein Druck galt etwas, das es nicht mehr gibt. */
#define NICHT_MEHR_DA "Das ist nicht mehr da"
bool abl_ding_gleich(ding_t x, ding_t y);
/* Prüfsumme weiterführen; fängt mit 0 an. */
uint32_t abl_streuen(uint32_t k, ding_t d);

void abl_befehl(ablauf_t *a, befehl_t b);
bool abl_vorbei(uint32_t jetzt, uint32_t seit, uint32_t dauer);
void abl_kopieren(char *ziel, size_t groesse, const char *quelle);
bool abl_verbunden(const ablauf_t *a);
bool abl_vorrat_aktiv(const ablauf_t *a);
/* Bestimmt die gezeigte Seite neu. */
void abl_seite_setzen(ablauf_t *a);
/* Text im Kopf für 3 s, dazu der Fehlerton. */
void abl_hinweis(ablauf_t *a, const char *text);

/* --- ablauf_aufnahme.c -------------------------------------------------- */

/* Der Stand trägt eine Aufnahme. */
bool auf_da(const ablauf_t *a);
/* Ihre Seiten sind dran, niemand hat sie mit "Wiegen" verlassen. */
bool auf_gezeigt(const ablauf_t *a);
seite_t auf_seite(const ablauf_t *a);
bool auf_ist_seite(seite_t s);
/* Dieselbe seite_t, aber etwas anderes darauf (eine andere Rückfrage,
 * "Und jetzt?" von Hand geöffnet oder von Styr). */
bool auf_andere_seite(const ablauf_t *a);
/* Eine Seite der Aufnahme steht neu da: Auswahl und Fokus vorn. */
void auf_seite_neu(ablauf_t *a);
/* Was auf ihr an Stelle i steht, gezählt wie auswahl oder fokus_knopf. */
ding_t auf_ding(const ablauf_t *a, int i);
/* Das Element mit Fokus. */
int auf_fokus(const ablauf_t *a);
/* "Aufnehmen" aus Werkzeugen, Kürzel oder Entdecken (dann mit Rezept).
 * Läuft schon eine, führt es ohne Rezept zu ihr zurück. */
void auf_beginnen(ablauf_t *a, const char *rezept);
/* g: die Seite, der die Eingabe gilt. eben: Sie ist gerade verschwunden. */
void auf_eingabe(ablauf_t *a, const gezeigt_t *g, bool eben, eingabe_t e, int wert, const char *text);
/* Vor einem neuen Stand: was gerade ausgewählt ist. */
void auf_merken(ablauf_t *a);
/* Nach einem neuen Stand, a->stand gilt schon. */
void auf_stand(ablauf_t *a);
/* Der Kanal steht wieder: Ein neu gestartetes Styr zählt die Stände von vorn. */
void auf_neu_verbunden(ablauf_t *a);
/* Beim Einschlafen und nach dem Wecken, wenn aufgenommen wird. */
void auf_schlafen(ablauf_t *a);
void auf_geweckt(ablauf_t *a);
/* Vor der Drossel für "gewicht". */
void auf_takt(ablauf_t *a);
/* Der Stand gilt nicht mehr (Abriss, nicht gekoppelt). */
void auf_weg(ablauf_t *a);
void auf_sicht(const ablauf_t *a, sicht_t *s);

#endif
