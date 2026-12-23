/*
 * Die Waage ohne Hardware: aus Rohwerten des Wandlers wird das angezeigte
 * Gewicht.
 *
 *   brutto = gefiltert((roh - null_roh) * faktor) - null_fein
 *   netto  = brutto - tara
 *
 * - null_roh und faktor kommen aus dem Abgleich und liegen im NVS.
 * - null_fein ist der Nullpunkt dieser Sitzung in Gramm: beim Einschalten
 *   gesetzt (ruhig und unter 100 g über dem gespeicherten Nullpunkt oder
 *   einer gelernten Platte) und danach in Ruhe langsam nachgeführt, nur
 *   nahe null.
 * - Tara gilt für jedes Gewicht im Bereich. Ist die Platte gerade in
 *   Bewegung, wartet die Tara bis zu 1,5 s auf Ruhe.
 * - Überlast ("Zu schwer"): ab 5100 g brutto, wenn die Zelle mehr als
 *   ZELLE_GRENZE_G trägt (gerechnet ab dem leeren Träger, ohne ihn ab dem
 *   leichtesten bekannten Nullpunkt) oder wenn der Wandler anschlägt.
 *
 * Auflageplatten (anforderungen.md, Nullpunkt und Platte lernen): Die
 * Waage kennt bis zu drei Platten (Kunststoff, Aluminium, Stein) mit ihrem
 * Nullpunkt in Zählschritten, dazu den leeren Träger als Bezug. Gelernt
 * wird nur ausdrücklich: Platte abnehmen, waage_traeger_lernen(), dann
 * jede Platte auflegen und waage_platte_lernen(); außerdem die leere
 * Platte im Abgleich. Beim Einschalten gilt die ruhende Last als null,
 * wenn sie höchstens 100 g von einer gelernten Platte oder vom
 * gespeicherten Nullpunkt entfernt ist; der nächste gewinnt. Liegt sie
 * dicht an einer Platte, wandert deren Nullpunkt mit (Temperatur). Eine
 * Regel, die eine Platte von selbst lernt, gibt es nicht: Eine Schüssel
 * beim Einschalten sähe genauso aus (firmware/README.md, Wägezelle und
 * Auflageplatten).
 *
 * Alle Zeiten ergeben sich aus der Zahl der Messungen und dem Takt.
 */
#ifndef STYR_WAAGE_H
#define STYR_WAAGE_H

#include <stdbool.h>
#include <stdint.h>

#include "filter.h"

/* --- Wägezelle und Wandler -------------------------------------------------
 *
 * Eine Zahl bestimmt die Zelle: ZELLE_NENNLAST_G. Kennwert 2 mV/V, Brücke
 * mit 3,3 V gespeist, CS1237 mit PGA 128 und der Brückenspeisung als
 * Referenz (ratiometrisch, docs/bauteile.md). Der Eingangsbereich ist
 * ±0,5 × VREF / PGA für ±2^23 Zählschritte (Datenblatt S. 8). */
#define ZELLE_NENNLAST_G 8000.0f
#define ZELLE_KENNWERT_MV_V 2.0f
#define ZELLE_SPEISUNG_V 3.3f
#define WANDLER_PGA 128.0f
#define WANDLER_ZAEHLER_VOLL 8388608.0f
/* Mikrovolt je Gramm (0,825 bei 8 kg) und Zählschritte je Mikrovolt (651). */
#define ZELLE_UV_JE_G (ZELLE_SPEISUNG_V * ZELLE_KENNWERT_MV_V * 1000.0f / ZELLE_NENNLAST_G)
#define WANDLER_ZAEHLER_JE_UV (WANDLER_ZAEHLER_VOLL * WANDLER_PGA / (0.5f * ZELLE_SPEISUNG_V * 1.0e6f))
/* Gramm je Zählschritt vor dem Abgleich (0,00186): Nennwert, die Zelle
 * streut um einige Prozent. */
#define WAAGE_FAKTOR_NENN (1.0f / (ZELLE_UV_JE_G * WANDLER_ZAEHLER_JE_UV))
/* Rauschen des CS1237, eingangsbezogen Spitze-Spitze: 180 nV bei 10 Hz
 * (S. 8). Bei 40 Hz und 640 Hz nennt das Datenblatt nichts; geschätzt mit
 * der Wurzel der Datenrate (docs/bauteile.md, offen bis zur Messung). */
#define WANDLER_RAUSCHEN_SS_UV_10HZ 0.18f
#define ZELLE_RAUSCHEN_SS_G_40HZ (2.0f * WANDLER_RAUSCHEN_SS_UV_10HZ / ZELLE_UV_JE_G)  /* 0,44 g */
#define ZELLE_RAUSCHEN_SS_G_640HZ (8.0f * WANDLER_RAUSCHEN_SS_UV_10HZ / ZELLE_UV_JE_G) /* 1,75 g */

/* --- Bereich ------------------------------------------------------------- */

#define WAAGE_BEREICH_G 5000.0f                      /* netto, unabhängig von der Zelle */
#define WAAGE_UEBERLAST_G (WAAGE_BEREICH_G + 100.0f) /* "Zu schwer" ab 5100 g brutto */
#define WAAGE_EINSCHALTNULL_G 100.0f
#define WAAGE_ABGLEICH_MIN_G 500.0f
#define WAAGE_ABGLEICH_MAX_G WAAGE_BEREICH_G
/* Absolute Grenze der Zelle ab dem leeren Träger. Der Anschlag sitzt bei
 * 95 % der Nennlast, Platte und Träger eingerechnet (anforderungen.md,
 * Überlast); darüber steigt die Anzeige nicht mehr. Die Grenze liegt
 * deshalb unter dem Anschlag statt bei der Nennlast, mit Platz für einen
 * Träger bis 400 g. */
#define ZELLE_GRENZE_G (0.9f * ZELLE_NENNLAST_G)

/* --- Auflageplatten ---------------------------------------------------- */

#define PLATTEN_MAX 3
/* Beim Einschalten: so weit darf die ruhende Last von einer Platte
 * entfernt sein, damit sie als null gilt (wie beim gespeicherten Nullpunkt). */
#define PLATTE_FENSTER_G WAAGE_EINSCHALTNULL_G
/* So nah muss sie liegen, damit der Nullpunkt der Platte mitwandert: die
 * Wanderung zwischen zwei Einschaltungen, 4 g über 15 bis 35 °C
 * (anforderungen.md) und etwas Reserve. Mehr ist etwas, das aufliegt. */
#define PLATTE_WANDERN_G 6.0f
/* Beim Lernen gilt eine Platte als dieselbe, wenn sie so nah liegt. */
#define PLATTE_GLEICH_G 20.0f
/* Eine neue Platte liegt mindestens so weit neben jeder gelernten, sonst
 * überlappen die Fenster beim Einschalten (anforderungen.md). */
#define PLATTE_ABSTAND_MIN_G 200.0f
/* Gewicht einer Platte über dem leeren Träger. Ohne gelernten Träger gilt
 * die Obergrenze ab der leichtesten Platte. */
#define PLATTE_MIN_G 50.0f
#define PLATTE_MEHR_MAX_G 1500.0f

typedef struct {
	int32_t null_roh;  /* Zählschritte mit dieser Platte, leer */
	uint8_t alter;     /* Einschaltungen, seit sie zuletzt erkannt wurde */
	bool da;
} platte_t;

/* Was im NVS liegt. */
typedef struct {
	int32_t null_roh;  /* Zählschritte bei leerer Platte */
	float faktor;      /* Gramm je Zählschritt */
	bool gueltig;      /* false: nie abgeglichen */
	platte_t platten[PLATTEN_MAX];
	int32_t traeger_roh; /* Zählschritte mit leerem Träger, ohne Platte */
	bool traeger_da;
} abgleich_t;

typedef enum {
	ABGLEICH_OK = 0,
	ABGLEICH_UNRUHIG,      /* Wert nicht stabil */
	ABGLEICH_BEREICH,      /* Gewicht außerhalb 500 g bis 5 kg */
	ABGLEICH_ZU_LEICHT,    /* aufgelegtes Gewicht passt nicht zur Angabe */
	ABGLEICH_OHNE_NULL,    /* erst die leere Platte messen */
} abgleich_ergebnis_t;

typedef enum {
	PLATTE_NEU,        /* in einen freien Platz */
	PLATTE_ERNEUERT,   /* dieselbe Platte, Nullpunkt aufgefrischt */
	PLATTE_ERSETZT,    /* alle drei belegt: die am längsten unbenutzte ersetzt */
	PLATTE_UNRUHIG,    /* nichts gelernt */
	PLATTE_ZU_SCHWER,  /* mehr als 1500 g über dem Träger bzw. der leichtesten: nichts gelernt */
	PLATTE_ZU_LEICHT,  /* weniger als 50 g über dem Träger: nichts gelernt */
	PLATTE_ZU_NAH,     /* 20 bis 200 g neben einer gelernten Platte: abgelehnt */
} platte_ergebnis_t;

typedef struct {
	filter_t filter;
	anzeige_t anzeige;
	abgleich_t abgleich;
	float takt_hz;

	float null_fein_g;
	float nachgefuehrt_g;   /* Summe der Nachführung dieser Sitzung */
	float tara_g;
	bool tara_aktiv;
	int tara_wartet;        /* Messungen, die eine Tara noch auf Ruhe wartet */

	bool null_entschieden;  /* Einschaltnull gesetzt oder verworfen */
	int platte;             /* beim Einschalten erkannte Platte, -1: keine */
	int messungen;          /* seit Start oder Aufwachen */
	int ruhig;              /* Messungen in Folge mit stabil */

	float brutto_g;
	float netto_g;
	float zelle_g;          /* Last auf der Zelle ab dem leichtesten bekannten Nullpunkt */
	int32_t gramm;          /* angezeigt, netto, ganze Gramm */
	bool stabil;
	bool ueberlast;

	/* Abgleich in zwei Schritten */
	bool abgleich_null_da;
	float abgleich_null_g;  /* gefilterter Wert bei leerer Platte */
} waage_t;

/* faktor 0 oder ungültig: der Nennwert der Zelle (WAAGE_FAKTOR_NENN). */
void waage_start(waage_t *w, const abgleich_t *a, float takt_hz);

/* Eine Messung des Wandlers. gesaettigt: der Wandler meldet Anschlag. */
void waage_messung(waage_t *w, int32_t roh, bool gesaettigt);

/* Nach dem Schlafen: Filter auf den ersten Wert setzen, Tara bleibt. */
void waage_aufwachen(waage_t *w);

/* Rohwert ohne Filter in Gramm brutto, für das Nachmessen im Schlaf. */
float waage_roh_in_gramm(const waage_t *w, int32_t roh);

/* Tara auf das aufliegende Gewicht. Wartet bis zu 1,5 s auf Ruhe. */
void waage_tara(waage_t *w);
void waage_tara_loeschen(waage_t *w);
/* Eine Tara, die noch auf Ruhe wartet, vergessen. */
void waage_tara_abbrechen(waage_t *w);
/* Die Null um g verschieben, ohne zu messen, wenn beim Aufnehmen ein
 * Wiegen zurückgenommen wird. Negativ: Das Gewicht steht wieder da. */
void waage_tara_schieben(waage_t *w, float g);

/* Abgleich: erst die leere Platte, dann das bekannte Gewicht. Gibt beim
 * zweiten Schritt den neuen Abgleich zum Sichern zurück. Die leere Platte
 * aus dem ersten Schritt lernt die Waage dabei als Platte. */
abgleich_ergebnis_t waage_abgleich_null(waage_t *w);
abgleich_ergebnis_t waage_abgleich_gewicht(waage_t *w, float gewicht_g, abgleich_t *neu);

/* Platte lernen, erster Schritt: Die Platte ist abgenommen, der leere
 * Träger wird Bezug und null. false: unruhig. Danach w->abgleich sichern. */
bool waage_traeger_lernen(waage_t *w);

/* Die ruhende Last als leere Platte lernen und null setzen. Danach
 * w->abgleich sichern. */
platte_ergebnis_t waage_platte_lernen(waage_t *w);

/* Gelernte Platten. */
int waage_platten(const waage_t *w);
/* Gewicht der gelernten Platten über dem leeren Träger (ohne gelernten
 * Träger über dem leichtesten Nullpunkt), leichteste zuerst. Gibt die
 * Anzahl zurück, höchstens max. */
int waage_platten_gewichte(const waage_t *w, int32_t *g, int max);

/* Ist das Gewicht bereit zur ersten Anzeige (Einschaltnull entschieden)? */
static inline bool waage_bereit(const waage_t *w) { return w->null_entschieden; }

#endif
