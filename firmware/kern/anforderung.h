/*
 * Ein Ausgang, den mehrere Nutzer brauchen: hoch, solange mindestens einer
 * ihn angefordert hat.
 *
 * Auf der eigenen Platine schaltet BAT_MESS_EN (GPIO42) zugleich den
 * Akkuteiler und über 10 k SD_MODE des Lautsprecherverstärkers
 * (platine/README.md, Lautsprecher). Die Akkumessung darf den Verstärker
 * nicht mitten im Ton abschalten; das zählt dieser Zähler.
 */
#ifndef STYR_ANFORDERUNG_H
#define STYR_ANFORDERUNG_H

#include <stdbool.h>

typedef struct {
	int anzahl;
} anforderung_t;

/* Ein Nutzer braucht den Ausgang. true: Er war tief und muss jetzt hoch. */
bool anforderung_an(anforderung_t *a);

/* Ein Nutzer braucht ihn nicht mehr. true: Es war der letzte, der Ausgang
 * muss jetzt tief. Ein überzähliges "aus" zählt nicht. */
bool anforderung_aus(anforderung_t *a);

#endif
