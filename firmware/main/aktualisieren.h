/*
 * Aktualisieren über Styr (docs/schnittstelle.md, Abschnitt
 * Aktualisieren). Laden, Prüfen und Schreiben stehen in netz.c; hier der
 * Teil um den Neustart: Eine neue Fassung gilt erst, wenn sie das erste
 * Gewicht gemessen hat. Startet sie nicht so weit, nimmt der Bootloader
 * die alte (CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE), und die Waage
 * versucht dieselbe Fassung erst nach 24 h wieder.
 */
#ifndef STYR_AKTUALISIEREN_H
#define STYR_AKTUALISIEREN_H

/* Beim Start: Gab es eine zurückgerollte Fassung, sperrt der Ablauf sie. */
void aktualisieren_beim_start(void);

/* Nach dem ersten gemessenen Gewicht: die laufende Fassung gilt. */
void aktualisieren_bestaetigen(void);

void aktualisieren_neustart(void);

#endif
