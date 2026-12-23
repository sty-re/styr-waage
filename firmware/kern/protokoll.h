/*
 * Der Weg von der Waage zu Styr (docs/schnittstelle.md):
 *
 * - Meldungen bauen (POST /waage/v1/melden), Koppeln, Antworten lesen.
 * - Drossel für "gewicht": höchstens viermal je Sekunde, nur bei einer
 *   Änderung um 1 g oder einem Wechsel von stabil, nur während gekocht
 *   wird oder ein Vorratsauftrag offen ist.
 * - Postausgang: jede andere Meldung wird höchstens dreimal im Abstand
 *   von 1 s wiederholt, der Reihe nach, mit derselben id (außer
 *   "zustand", das keine trägt). Danach gilt "Styr antwortet nicht".
 *   Ein 4xx wie 409 (fremde Zutat, abgelaufener Auftrag) wird nicht
 *   wiederholt. Nichts wird für später aufgehoben.
 * - Kanal: Neuverbinden nach 1 s, verdoppelt bis 30 s. Stände mit
 *   kleinerer oder gleicher Nummer werden verworfen.
 */
#ifndef STYR_PROTOKOLL_H
#define STYR_PROTOKOLL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MELDUNG_MAX 384
#define MELDUNG_ID_LAENGE 16

/* --- Meldungen ------------------------------------------------------ */

/* tara_nr: die Nummer, zu der die Messung gehört, < 0: keine Aufnahme. */
size_t meldung_gewicht(char *aus, size_t n, int32_t g, bool stabil, bool ueberlast, int64_t tara_nr);
size_t meldung_weiter(char *aus, size_t n, const char *id, int seite);
size_t meldung_zurueck(char *aus, size_t n, const char *id, int seite);
size_t meldung_gewogen(char *aus, size_t n, const char *id, const char *zutat, int32_t g);
/* auftrag darf NULL oder leer sein: Angebot ohne Bitte vom Telefon.
 * Styr nimmt nur g ab 0. */
size_t meldung_angebot(char *aus, size_t n, const char *id, int32_t g, const char *auftrag);
/* Kochen für ein Rezept aus Entdecken starten oder beenden. */
size_t meldung_kochen(char *aus, size_t n, const char *id, const char *rezept);
size_t meldung_beenden(char *aus, size_t n, const char *id, const char *rezept);
/* Ohne id: Styr merkt sich nur den letzten Zustand. akku < 0: unbekannt,
 * das Feld fehlt dann. */
size_t meldung_zustand(char *aus, size_t n, int akku, bool laedt, const char *fassung, const char *platine, int rssi);

/* POST /waage/v1/koppeln */
size_t meldung_koppeln(char *aus, size_t n, const char *code, const char *fassung, const char *platine,
                       const char *geraet);

/* Kennzeichen der Platine aus dem Projektnamen im Abbild
 * ("styr-waage-testboard" → "testboard", firmware/CMakeLists.txt). Leer,
 * wenn der Name nicht so beginnt. */
#define PLATINE_VORSATZ "styr-waage-"
const char *platine_aus_projekt(const char *projekt);

/* Koppelcode wie getippt ("abcde-fgh23") in die Form für die Leitung
 * ("ABCDEFGH23"). false, wenn er nicht aus zehn Zeichen des Alphabets
 * ABCDEFGHJKLMNPQRSTUVWX23456789 besteht. */
bool koppelcode_normalisieren(const char *eingabe, char aus[11]);
bool koppelcode_zeichen_gueltig(char c);

/* Antwort auf Koppeln: Schlüssel und Name der Waage in Styr. */
bool antwort_koppeln(const char *json, size_t n, char *schluessel, size_t s_groesse, char *name, size_t n_groesse);
/* { "fehler": "..." } */
bool antwort_fehler(const char *json, size_t n, char *text, size_t groesse);
/* GET /waage/v1/firmware/<platine> */
typedef struct {
	char fassung[24];
	uint32_t groesse;
	char sha256[65];
} firmware_info_t;
bool antwort_firmware(const char *json, size_t n, firmware_info_t *aus);

/* Adresse, wie am Gerät eingegeben, prüfen und in Teile zerlegen. Nimmt
 * http://host:port und https://host:port, ohne Port 80 bzw. 443. */
typedef struct {
	bool tls;
	char host[96];
	uint16_t port;
} adresse_t;
bool adresse_lesen(const char *eingabe, adresse_t *aus);

/* Fassungen vergleichen ("1.0.10" > "1.0.9"). <0, 0, >0. */
int fassung_vergleichen(const char *a, const char *b);

/* --- Drossel für "gewicht" ----------------------------------------- */

#define DROSSEL_ABSTAND_MS 250

typedef struct {
	bool aktiv;
	bool gesendet;
	int32_t g;
	bool stabil;
	bool ueberlast;
	uint32_t zeit_ms;
} gewicht_drossel_t;

void drossel_start(gewicht_drossel_t *d);
/* true: jetzt senden (und als gesendet merken). aktiv: kochen oder
 * vorrat ist nicht null. */
bool drossel_pruefen(gewicht_drossel_t *d, uint32_t jetzt_ms, bool aktiv, int32_t g, bool stabil, bool ueberlast);

/* --- Postausgang ---------------------------------------------------- */

#define POST_PLAETZE 8
#define POST_WIEDERHOLUNGEN 3
#define POST_ABSTAND_MS 1000

typedef struct {
	bool belegt;
	char id[MELDUNG_ID_LAENGE + 1];
	char koerper[MELDUNG_MAX];
	size_t laenge;
	uint8_t versuche;
	uint32_t faellig_ms;
} post_eintrag_t;

typedef enum {
	POST_GUT,
	POST_ANTWORTET_NICHT,   /* nach drei Wiederholungen aufgegeben */
	POST_NICHT_GEKOPPELT,   /* 401 */
	POST_ABGELEHNT,         /* anderer 4xx-Status, nicht wiederholt */
	POST_WIEDERHOLEN,
} post_ergebnis_t;

typedef uint32_t (*zufall_fn)(void *ctx);

typedef struct {
	post_eintrag_t e[POST_PLAETZE];
	int kopf;
	int anzahl;
	zufall_fn zufall;
	void *zufall_ctx;
	bool antwortet_nicht;
	bool nicht_gekoppelt;
} postausgang_t;

void post_start(postausgang_t *p, zufall_fn zufall, void *ctx);
/* Neue id aus 16 Hex-Zeichen. */
void post_id(postausgang_t *p, char id[MELDUNG_ID_LAENGE + 1]);
/* Hängt eine fertige Meldung an. false, wenn kein Platz ist. */
bool post_anhaengen(postausgang_t *p, const char *id, const char *koerper, size_t laenge, uint32_t jetzt_ms);
/* Die Meldung, die jetzt dran ist, oder NULL. Immer die älteste. */
const post_eintrag_t *post_faellig(const postausgang_t *p, uint32_t jetzt_ms);
/* Ergebnis des Versuchs mit der ältesten Meldung. status: HTTP-Status,
 * 0 für keine Antwort. */
/* Nimmt eine Meldung heraus, auf deren Antwort niemand mehr wartet. Sie kann
 * gerade unterwegs sein: Die Antwort darauf gilt dann keiner anderen. */
void post_entfernen(postausgang_t *p, const char *id);
post_ergebnis_t post_ergebnis(postausgang_t *p, int status, uint32_t jetzt_ms);
void post_leeren(postausgang_t *p);

/* --- Kanal ------------------------------------------------------------ */

#define KANAL_ERSTE_WARTE_MS 1000
#define KANAL_LAENGSTE_WARTE_MS 30000
/* Zwei Lebenszeichen (20 s) verpasst: der Kanal ist tot. */
#define KANAL_STILLE_MS 45000

typedef struct {
	bool verbunden;
	uint32_t warte_ms;
	uint32_t naechster_ms;
	uint32_t zuletzt_ms;       /* letztes Byte vom Server */
	uint32_t letzte_nr;
	bool nr_da;
} kanal_t;

void kanal_start(kanal_t *k);
/* Darf jetzt ein Verbindungsversuch starten? */
bool kanal_versuchen(const kanal_t *k, uint32_t jetzt_ms);
void kanal_verbunden(kanal_t *k, uint32_t jetzt_ms);
/* Verbindung gescheitert oder abgerissen: nächster Versuch nach der
 * Wartezeit, die sich bis 30 s verdoppelt. */
void kanal_abriss(kanal_t *k, uint32_t jetzt_ms);
/* Etwas kam an (Ereignis oder Kommentar). */
void kanal_lebenszeichen(kanal_t *k, uint32_t jetzt_ms);
bool kanal_still(const kanal_t *k, uint32_t jetzt_ms);
/* Nimmt die Nummer eines Stands an oder verwirft sie. Der erste Stand
 * nach dem Verbinden gilt immer: Styr kann neu gestartet sein und wieder
 * bei 1 zählen. Ein angenommener Stand setzt die Wartezeit zurück. */
bool kanal_stand_annehmen(kanal_t *k, uint32_t nr);

#endif
