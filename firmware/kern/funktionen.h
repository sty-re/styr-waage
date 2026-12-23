/*
 * Erweiterte Küchenwaagen-Funktionen ohne Hardware:
 * - Einheiten (g, kg, ml Wasser, ml Milch, oz)
 * - Zuwiegen mit Zwischensummen
 * - Lokaler Küchentimer
 * - Stückzählen über Referenzmenge
 * - Bäckerprozente (Basis = 100 %)
 * - Belegbare Kürzel und Gesten (inkl. Text-Speicherung für den Simulator)
 */
#ifndef STYR_FUNKTIONEN_H
#define STYR_FUNKTIONEN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* --- Einheiten ----------------------------------------------------------- */

typedef enum {
	EINHEIT_G = 0,
	EINHEIT_KG,
	EINHEIT_ML_WASSER,
	EINHEIT_ML_MILCH,
	EINHEIT_OZ,
	EINHEIT_ANZAHL,
} einheit_t;

/* Formatiert ein Gewicht (in ganzen Gramm) in die gewählte Einheit:
 * echtes Minus (U+2212), deutsches Komma. kurz erhält "g", "kg", "ml", "oz". */
void einheit_format(einheit_t e, int32_t gramm, char *zahl, size_t zn, char *kurz, size_t kn);
const char *einheit_name(einheit_t e);
const char *einheit_kurz(einheit_t e);
const char *einheit_zusatz(einheit_t e);
einheit_t einheit_naechste(einheit_t e, int schritt);

/* --- Zuwiegen mit Zwischensummen ----------------------------------------- */

#define ZUWIEGEN_MAX 12

typedef struct {
	bool aktiv;
	int32_t posten[ZUWIEGEN_MAX];
	int anzahl;
	int32_t gesamt_g;
} zuwiegen_t;

void zuwiegen_start(zuwiegen_t *z);
bool zuwiegen_hinzufuegen(zuwiegen_t *z, int32_t gramm);
bool zuwiegen_rueckgaengig(zuwiegen_t *z);
void zuwiegen_beenden(zuwiegen_t *z);
int32_t zuwiegen_summe(const zuwiegen_t *z, int32_t aktuell_g);

/* --- Lokaler Küchentimer ------------------------------------------------- */

#define TIMER_MIN_S 10
#define TIMER_MAX_S (99 * 60)
#define TIMER_STANDARD_S (5 * 60)

typedef struct {
	bool aktiv;        /* sichtbar auf der Waage */
	bool laeuft;
	bool abgelaufen;
	int32_t dauer_ms;
	int32_t rest_ms;
	uint32_t bezug_ms; /* Zeitpunkt des letzten Starts / Fortsetzens */
} kuechentimer_t;

void timer_init(kuechentimer_t *t);
void timer_stellen(kuechentimer_t *t, int32_t sekunden);
void timer_aendern(kuechentimer_t *t, int schritte);
void timer_start_pause(kuechentimer_t *t, uint32_t jetzt_ms);
void timer_takt(kuechentimer_t *t, uint32_t jetzt_ms);
void timer_loeschen(kuechentimer_t *t);
void timer_quittieren(kuechentimer_t *t);

/* --- Stückzählen --------------------------------------------------------- */

typedef struct {
	bool aktiv;
	int referenz;      /* 5, 10, 20 oder 50 */
	float einzel_g;    /* Gewicht eines Stücks in Gramm */
} stueck_t;

extern const int STUECK_REFERENZEN[4];

void stueck_init(stueck_t *s);
bool stueck_einmessen(stueck_t *s, int referenz, float gewicht_g);
int32_t stueck_berechnen(const stueck_t *s, float gewicht_g);
void stueck_beenden(stueck_t *s);

/* --- Bäckerprozente ------------------------------------------------------ */

#define BAECKER_MIN_G 10
#define BAECKER_MAX_G 5000

typedef struct {
	bool aktiv;
	int32_t basis_g;   /* 100-%-Grundgewicht (z. B. Mehl) */
} baecker_t;

void baecker_init(baecker_t *b);
bool baecker_setzen(baecker_t *b, int32_t basis_g);
float baecker_prozent(const baecker_t *b, int32_t gramm);
void baecker_beenden(baecker_t *b);

/* --- Belegbare Kürzel und Gesten ----------------------------------------- */

typedef enum {
	AUSLOESER_KNOPF_KURZ = 0,
	AUSLOESER_KNOPF_LANG,
	AUSLOESER_DREHEN,
	AUSLOESER_DOPPELDIPP,
	AUSLOESER_WISCHEN_LINKS,
	AUSLOESER_WISCHEN_RECHTS,
	AUSLOESER_WISCHEN_OBEN,
	AUSLOESER_WISCHEN_UNTEN,
	AUSLOESER_ANZAHL,
} ausloeser_t;

typedef enum {
	AKTION_KEINE = 0,
	AKTION_TARA,
	AKTION_EINHEIT,
	AKTION_HALTEN,
	AKTION_AN_STYR,
	AKTION_WERKZEUGE,
	AKTION_TIMER,
	AKTION_ZIEL,
	AKTION_ZUWIEGEN,
	AKTION_STUECK,
	AKTION_BAECKER,
	AKTION_ENTDECKEN,
	AKTION_STUMM,
	AKTION_EINSTELLUNGEN,
	AKTION_HELLIGKEIT,
	AKTION_AUSWAHL,     /* nur Drehen: den Fokus auf Wiegen bewegen */
	/* Neue hinten anhängen: Die Zahlen liegen im NVS. */
	AKTION_AUFNEHMEN,
	AKTION_ANZAHL,
} aktion_t;

void kuerzel_standard(uint8_t belegung[AUSLOESER_ANZAHL]);
void kuerzel_pruefen(uint8_t belegung[AUSLOESER_ANZAHL]);
const char *ausloeser_name(ausloeser_t a);
const char *aktion_name(aktion_t a);
const char *ausloeser_schluessel(ausloeser_t a);
const char *aktion_schluessel(aktion_t a);
aktion_t kuerzel_naechste_aktion(ausloeser_t ausloeser, aktion_t aktuell, int schritt);

/* Einfaches Textformat ("knopf_kurz=tara\n...") für Simulator und Tests. */
size_t kuerzel_schreiben(const uint8_t belegung[AUSLOESER_ANZAHL], char *aus, size_t groesse);
void kuerzel_lesen(const char *text, uint8_t belegung[AUSLOESER_ANZAHL]);

#endif
