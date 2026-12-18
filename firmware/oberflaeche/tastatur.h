/*
 * Bildschirmtastatur für Kennwort, Styr-Adresse und Koppelcode.
 *
 * Ein Eingabefeld mit Unterstrich und darunter die Tasten, unten bündig.
 * Die Taste mit dem Häkchen schickt den Text als EINGABE_TEXT ab. Die
 * Belegung ist deutsch (QWERTZ mit Umlauten und ß); die Adresse hat
 * Doppelpunkt und Schrägstrich in der untersten Reihe, der Koppelcode nur
 * das Alphabet von Styr und setzt den Bindestrich selbst.
 */
#ifndef STYR_TASTATUR_H
#define STYR_TASTATUR_H

#include "stil.h"

typedef enum {
	TASTATUR_KENNWORT,
	TASTATUR_ADRESSE,
	TASTATUR_CODE,
} tastatur_art_t;

#define TASTATUR_HOEHE 280

/* Gibt das Eingabefeld zurück. */
lv_obj_t *tastatur_neu(lv_obj_t *seite, tastatur_art_t art, const char *vorbelegung, int32_t y_feld);
/* Häkchen-Taste sperren, solange gearbeitet wird. */
void tastatur_bereit(lv_obj_t *feld, bool bereit);

#endif
