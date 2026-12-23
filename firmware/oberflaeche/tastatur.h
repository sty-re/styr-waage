/*
 * Bildschirmtastatur für Kennwort, Styr-Adresse, Koppelcode und Namen.
 *
 * Eingabefeld mit feiner Akzent-Unterlinie (Zone Feld, stil.h) und darunter
 * die Tasten bis zum unteren Rand. Die Taste mit dem Kreuz bricht ab. Deutsche Belegung (QWERTZ mit Umlauten und ß); Adresse mit
 * Doppelpunkt und Schrägstrich, Koppelcode mit dem Styr-Alphabet und
 * automatischem Bindestrich. Vollständig per Touch und per Drehknopf
 * (Fokus auf der aktuellen Taste) bedienbar.
 */
#ifndef STYR_TASTATUR_H
#define STYR_TASTATUR_H

#include "stil.h"

typedef enum {
	TASTATUR_KENNWORT,
	TASTATUR_ADRESSE,
	TASTATUR_CODE,
	TASTATUR_NAME,      /* Zutat oder Verb: wie Kennwort, aber lesbar und mit großem Anfang */
} tastatur_art_t;

/* Gibt das Eingabefeld zurück. Wurde das Tippen gerade unterbrochen, steht
 * statt der Vorbelegung das Getippte darin. */
lv_obj_t *tastatur_neu(lv_obj_t *seite, tastatur_art_t art, const char *vorbelegung);
/* Nach jedem Seitenwechsel: Nur während eine Seite unterbricht, die von
 * selbst kommt und wieder geht, bleibt das Getippte aufgehoben. */
void tastatur_seite(seite_t seite);
/* Häkchen-Taste sperren, solange gearbeitet wird. */
void tastatur_bereit(lv_obj_t *feld, bool bereit);
/* Der Drehknopf geht reihum durch die Tasten und danach durch n Elemente
 * dahinter (Treffer). rasten zählt der Ablauf, von 0 an beim Bauen; ändert
 * sich n oder die Belegung, bleibt der Fokus auf seiner Taste. Zurück kommt
 * das Element dahinter, das den Fokus hat, sonst -1. */
int tastatur_drehen(lv_obj_t *feld, int rasten, int n);
/* Setzt den Fokus auf das Element dahinter. */
void tastatur_dahinter(lv_obj_t *feld, int element);
/* Bestätigt die aktuell fokussierte Taste per Drehknopf. */
void tastatur_ausloesen(lv_obj_t *feld);

#endif
