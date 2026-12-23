/*
 * Innenleben des Ablaufs, nur für ablauf.c und ablauf_aufnahme.c.
 */
#ifndef STYR_ABLAUF_INTERN_H
#define STYR_ABLAUF_INTERN_H

#include "ablauf.h"
#include "json.h"

/* --- ablauf.c --------------------------------------------------------- */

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
/* Nach jedem Bestimmen der Seite: Hat sie, ihr Inhalt oder die Auswahl von
 * selbst gewechselt? */
void auf_kennung(ablauf_t *a);
/* "Aufnehmen" aus Werkzeugen, Kürzel oder Entdecken (dann mit Rezept).
 * Läuft schon eine, führt es ohne Rezept zu ihr zurück. */
void auf_beginnen(ablauf_t *a, const char *rezept);
void auf_eingabe(ablauf_t *a, eingabe_t e, int wert, const char *text);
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
