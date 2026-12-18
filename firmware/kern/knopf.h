/*
 * Der Knopf im Drehgeber: entprellen und Druckdauer einordnen.
 *
 * Derselbe Taster schaltet auf der eigenen Platine auch die Hardware
 * (platine/README.md, Versorgung): Ein Druck schaltet den 3,3-V-Wandler
 * ein, nach dem Loslassen hält ihn ein RC-Glied noch 2,3 bis 5,2 s, bis die
 * Firmware PWR_HOLD setzt. Nach 6 bis 9 s Halten setzt der TPS3422 das
 * Modul zurück, unabhängig von der Firmware. Die Zeiten der Firmware
 * müssen dazwischen passen; test_knopf.c prüft das.
 *
 *   kurz     unter 0,8 s, zählt beim Loslassen    Tara, Weiter, Übernehmen
 *   lang     0,8 bis 3 s, zählt beim Loslassen    Gewicht an Styr anbieten
 *   aus      ab 3 s, zählt sofort beim Halten     Ausschalten
 */
#ifndef STYR_KNOPF_H
#define STYR_KNOPF_H

#include <stdbool.h>
#include <stdint.h>

#define KNOPF_ENTPRELLEN_MS 30u
#define KNOPF_LANG_MS 800u
#define KNOPF_AUS_MS 3000u

/* Was die Firmware nach "aus" höchstens braucht, bis das Licht aus, der
 * Nullpunkt gesichert und PWR_HOLD losgelassen ist (main/schlafen.c
 * meldet eine Überschreitung). */
#define KNOPF_AUS_DAUER_MAX_MS 1000u
/* Bis dahin muss "aus" fertig sein, mit Abstand zum Reset. */
#define KNOPF_AUS_FERTIG_MS 5000u

/* Hardware, aus platine/README.md (Versorgung). */
#define HW_RESET_MIN_MS 6000u        /* TPS3422: 6 bis 9 s */
#define HW_HALTEN_MIN_MS 2300u       /* R7/C6 nach dem Loslassen: 2,3 bis 5,2 s */
#define HW_WAECHTER_MS 200u          /* TLV803EA30 hält das Modul nach dem Anlauf im Reset */
/* Budget vom Anlauf des Moduls bis PWR_HOLD in app_main (ROM, Bootloader,
 * PSRAM ohne Speichertest). Am Muster messen. */
#define START_HALTEN_MAX_MS 1000u

typedef enum {
	KNOPF_NICHTS,
	KNOPF_KURZ,
	KNOPF_LANG,
	KNOPF_AUS,
} knopf_ereignis_t;

typedef struct {
	bool unten;          /* entprellt */
	bool roh;
	uint32_t roh_seit_ms;
	uint32_t unten_seit_ms;
	bool verbraucht;     /* dieser Druck hat schon gezählt oder wird verworfen */
	bool gestartet;
} knopf_t;

void knopf_start(knopf_t *k);

/* Mindestens alle 10 ms: Pegel (true = gedrückt) und Zeit. */
knopf_ereignis_t knopf_takt(knopf_t *k, bool unten, uint32_t jetzt_ms);

/* Der laufende Druck zählt nicht (er hat die Waage geweckt). */
void knopf_verwerfen(knopf_t *k);

#endif
