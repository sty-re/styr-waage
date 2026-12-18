/*
 * Aktualisieren über Styr (docs/schnittstelle.md › Aktualisieren). Wann
 * geladen wird und der Download stehen im Kern (kern/ota.h), das Laden
 * auf dem Gerät in netz.c. Hier der Teil um den Neustart.
 *
 * Eine neue Fassung startet als PENDING_VERIFY. Sie gilt erst, wenn die
 * Anzeige das erste Bild gezeichnet, der Wandler Werte geliefert und der
 * Kanal zu Styr gestanden hat (ablauf: BEFEHL_FASSUNG_BESTAETIGEN). Bis
 * dahin wacht der Task-Watchdog mit Neustart über die Aufgaben messen,
 * bedienung und bildschirm; nach fünf Minuten ohne Bestätigung startet
 * die Waage selbst neu (BEFEHL_NEUSTART). Jeder Neustart vor dem
 * Bestätigen lässt den Bootloader die alte Fassung nehmen
 * (CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE), und die alte sperrt die neue
 * für 24 h.
 */
#ifndef STYR_AKTUALISIEREN_H
#define STYR_AKTUALISIEREN_H

#include <stdbool.h>

/* Beim Start: Gab es eine zurückgerollte Fassung, sperrt der Ablauf sie. */
void aktualisieren_beim_start(void);

/* Läuft die Fassung zum ersten Mal und ist noch nicht bestätigt? Schaltet
 * dann den Watchdog mit Neustart ein. */
bool aktualisieren_neu(void);

/* In jeder Schleife von messen, bedienung und bildschirm. Tut nichts,
 * solange keine neue Fassung auf Probe läuft. */
void aktualisieren_wachhund(void);

/* Die neue Fassung läuft nachweislich: Rückfall abschalten. */
void aktualisieren_bestaetigen(void);

/* Die neue Fassung kam nicht durch: Neustart, der Bootloader nimmt die alte. */
void aktualisieren_zurueck(void);

void aktualisieren_neustart(void);

#endif
