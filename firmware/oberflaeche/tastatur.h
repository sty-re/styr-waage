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

/* Gibt das Eingabefeld zurück. */
lv_obj_t *tastatur_neu(lv_obj_t *seite, tastatur_art_t art, const char *vorbelegung);
/* Häkchen-Taste sperren, solange gearbeitet wird. */
void tastatur_bereit(lv_obj_t *feld, bool bereit);
/* Drehknopf-Fokus auf Taste (fokus < 0: kein sichtbarer Tastatur-Fokus). */
void tastatur_fokus(lv_obj_t *feld, int fokus);
/* Ja: Der Fokus des Drehknopfs steht außerhalb der Tasten. */
void tastatur_ohne_fokus(lv_obj_t *feld, bool ja);
/* So viele Tasten kennt der Drehknopf. */
int tastatur_anzahl(lv_obj_t *feld);
/* Bestätigt die aktuell fokussierte Taste per Drehknopf. */
void tastatur_ausloesen(lv_obj_t *feld);

#endif
