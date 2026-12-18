/*
 * BAT_MESS_EN als gemeinsamer Ausgang (kern/anforderung.h): Akkumessung
 * (components/akku) und Lautsprecher (main/ton_i2s.c) fordern ihn an und
 * geben ihn frei. Hoch, solange mindestens einer ihn braucht; sonst tief,
 * dann ist der Verstärker abgeschaltet (0,6 µA statt 340 µA im Standby,
 * MAX98357A S. 4). Ohne Pin (-1, Testboard) tut nichts etwas.
 */
#ifndef STYR_FREIGABE_H
#define STYR_FREIGABE_H

#include <stdbool.h>

void freigabe_start(int pin);
void freigabe_an(void);
void freigabe_aus(void);
int freigabe_pin(void);

#endif
