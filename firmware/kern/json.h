/*
 * Kleiner JSON-Leser und -Schreiber für die Schnittstelle zu Styr.
 *
 * Der Leser zerlegt den Text in eine feste Liste von Marken (kein
 * Speicher vom Heap). Jede Marke kennt ihre Art, ihre Stelle im Text und
 * den Index hinter ihrem Inhalt, so lassen sich Objekte durchsuchen, ohne
 * sie zu kopieren. Zeichenketten werden erst beim Abholen entschlüsselt
 * (auch \uXXXX mit Ersatzpaaren), als UTF-8.
 *
 * Der Schreiber baut ein Objekt in einen festen Puffer und merkt sich,
 * wenn er überläuft.
 */
#ifndef STYR_JSON_H
#define STYR_JSON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define JSON_MARKEN_MAX 768

typedef enum {
	JSON_OBJEKT,
	JSON_LISTE,
	JSON_TEXT,
	JSON_ZAHL,
	JSON_WAHR,
	JSON_FALSCH,
	JSON_NULL,
} json_art_t;

typedef struct {
	json_art_t art;
	uint32_t anfang;   /* bei Text: nach dem Anführungszeichen */
	uint32_t ende;     /* bei Text: auf dem schließenden Anführungszeichen */
	uint16_t kinder;   /* Objekt: Zahl der Paare, Liste: Zahl der Werte */
	uint16_t danach;   /* Index der ersten Marke hinter diesem Wert */
} json_marke_t;

typedef struct {
	const char *text;
	size_t laenge;
	json_marke_t marken[JSON_MARKEN_MAX];
	int anzahl;
} json_t;

/* Eine Arbeitsfläche (12 kB) für alles, was unter der Sperre des Ablaufs
 * gelesen wird: Entdecken, die Suche nach Namen, Fehlertexte. Gilt bis zum
 * nächsten Lesen. */
json_t *json_unter_sperre(void);

/* 0 bei Erfolg, sonst negativ. Der Text muss bis zum Ende gültig sein. */
int json_lesen(json_t *j, const char *text, size_t laenge);

/* Wert zu einem Schlüssel in einem Objekt, -1 wenn er fehlt. */
int json_feld(const json_t *j, int objekt, const char *schluessel);

/* i-tes Element einer Liste, -1 wenn es fehlt. */
int json_element(const json_t *j, int liste, int i);

static inline bool json_ist(const json_t *j, int i, json_art_t art)
{
	return i >= 0 && i < j->anzahl && j->marken[i].art == art;
}

/* Text entschlüsselt nach aus (UTF-8, mit Null am Ende). Zu Langes wird
 * an einer Zeichengrenze gekürzt. false, wenn i kein Text ist. */
bool json_text(const json_t *j, int i, char *aus, size_t groesse);
bool json_zahl(const json_t *j, int i, double *aus);
bool json_bool(const json_t *j, int i, bool *aus);

/* Bequemlichkeit: Feld lesen, sonst Vorgabe. */
bool json_feld_text(const json_t *j, int objekt, const char *schluessel, char *aus, size_t groesse);
double json_feld_zahl(const json_t *j, int objekt, const char *schluessel, double vorgabe);
bool json_feld_bool(const json_t *j, int objekt, const char *schluessel, bool vorgabe);

/* --- Schreiber ----------------------------------------------------- */

typedef struct {
	char *puffer;
	size_t groesse;
	size_t laenge;
	bool voll;
	bool erstes;    /* nächstes Feld ohne Komma davor */
} json_schreiber_t;

void json_schreiben_start(json_schreiber_t *s, char *puffer, size_t groesse);
void json_objekt_auf(json_schreiber_t *s);
void json_objekt_zu(json_schreiber_t *s);
void json_feld_text_schreiben(json_schreiber_t *s, const char *schluessel, const char *wert);
void json_feld_ganz_schreiben(json_schreiber_t *s, const char *schluessel, int64_t wert);
void json_feld_bool_schreiben(json_schreiber_t *s, const char *schluessel, bool wert);
void json_feld_null_schreiben(json_schreiber_t *s, const char *schluessel);
/* 2500 wird 2.5: Kommazahlen ohne Locale und ohne Rundungsreste. Ab 0. */
void json_feld_tausendstel_schreiben(json_schreiber_t *s, const char *schluessel, int64_t tausendstel);
/* Länge ohne Null, oder 0 wenn der Puffer nicht gereicht hat. */
size_t json_schreiben_ende(json_schreiber_t *s);

/* Kürzt UTF-8 so, dass höchstens max Bytes bleiben und kein Zeichen
 * halbiert wird. Gibt die neue Länge zurück. */
size_t utf8_kuerzen(const char *s, size_t laenge, size_t max);

#endif
