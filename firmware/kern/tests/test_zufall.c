/*
 * Zufallslauf: Stände, Eingaben, Antworten, Gewichte und Abrisse in
 * beliebiger Reihenfolge, dazu beschädigte Texte an alle Leser. Er prüft
 * keine Abläufe, sondern dass nichts über einen Rand liest oder schreibt
 * und ein paar Sätze immer gelten (pruefen_was_immer_gilt()).
 *
 * Der Startwert steht fest, jeder Lauf ist derselbe. Mehr findet er mit
 * AddressSanitizer und UBSan (cmake -DSTYR_SANITIZER=ON, so in der CI) und
 * mit anderen Startwerten: test_zufall <startwert> <schritte>.
 */
#include "../ablauf.h"
#include "../json.h"
#include "../sse.h"
#include "pruefen.h"

#include <stdlib.h>

#define SCHRITTE 200000
#define TEXTE 40000

static uint32_t saat = 20261223;
static int schritte = SCHRITTE;

static uint32_t wuerfel(void)
{
	saat ^= saat << 13;
	saat ^= saat >> 17;
	saat ^= saat << 5;
	return saat;
}
static int bis(int n) { return (int)(wuerfel() % (uint32_t)n); }
static bool eins_von(int n) { return bis(n) == 0; }
static uint32_t zufall_id(void *ctx)
{
	(void)ctx;
	return wuerfel();
}

#define WAEHLE(feld) (feld)[bis((int)(sizeof(feld) / sizeof((feld)[0])))]

/* --- Texte ----------------------------------------------------------------- */

typedef struct {
	char t[SSE_DATEN_MAX];
	size_t n;
} text_t;

static void an(text_t *x, const char *t)
{
	size_t n = strlen(t);
	if (x->n + n >= sizeof(x->t)) return;
	memcpy(x->t + x->n, t, n + 1);
	x->n += n;
}
static void zahl(text_t *x, long z)
{
	char t[24];
	snprintf(t, sizeof(t), "%ld", z);
	an(x, t);
}

static const char *const NAMEN[] = {
	"Mehl", "Zucker", "Salz", "K\xC3\xA4se", "Hackfleisch", "", "m", "Weizenvollkornmehl Type 1050 aus der Region, frisch gemahlen und gesiebt",
	"\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C\xC3\x9C",
	"\\ud83c\\udf55", "\\u00e4", "\xC3", "1", "2", "3"};
static const char *const EINHEITEN[] = {"g", "ml", "EL", "St\xC3\xBC" "ck", "", "Scheiben", "kg"};

static void id(text_t *x, const char *art)
{
	an(x, "\"");
	an(x, art);
	zahl(x, bis(9));
	an(x, "\"");
}

/* Eine Liste aus höchstens max Einträgen, mitunter mehr, als passen. */
static void liste(text_t *x, const char *feld, int max, void (*eintrag)(text_t *))
{
	an(x, ",\"");
	an(x, feld);
	an(x, "\":[");
	int n = bis(max + 1);
	if (eins_von(20)) n += 4;
	for (int i = 0; i < n; i++) {
		if (i) an(x, ",");
		eintrag(x);
	}
	an(x, "]");
}

static void name(text_t *x)
{
	an(x, "\"");
	an(x, WAEHLE(NAMEN));
	an(x, "\"");
}
static void verb(text_t *x)
{
	static const char *const VERBEN[] = {"Anbraten", "K\xC3\xB6" "cheln", "", "Zugedeckt auf ganz kleiner Flamme schmoren, dabei umr\xC3\xBChren", "1", "2"};
	an(x, "\"");
	an(x, WAEHLE(VERBEN));
	an(x, "\"");
}
static void zutat(text_t *x)
{
	an(x, "{\"id\":");
	id(x, "z");
	an(x, ",\"name\":");
	name(x);
	an(x, ",\"menge\":");
	if (eins_von(4)) an(x, "null");
	else zahl(x, bis(2000));
	an(x, ",\"einheit\":\"");
	an(x, WAEHLE(EINHEITEN));
	an(x, eins_von(2) ? "\",\"gemessen\":true}" : "\",\"gemessen\":false}");
}
static void nebenbei(text_t *x)
{
	an(x, "{\"id\":");
	id(x, "s");
	an(x, ",\"verb\":");
	name(x);
	an(x, ",\"gelaufen_ms\":");
	zahl(x, bis(9000000));
	an(x, "}");
}
static void wiegen(text_t *x)
{
	an(x, "{\"id\":");
	id(x, "z");
	an(x, ",\"name\":");
	name(x);
	an(x, ",\"ziel_g\":");
	zahl(x, bis(900));
	an(x, eins_von(3) ? ",\"erledigt\":true}" : ",\"erledigt\":false}");
}
static void timer(text_t *x)
{
	an(x, "{\"id\":");
	id(x, "t");
	an(x, ",\"rest_ms\":");
	zahl(x, bis(3000));
	an(x, eins_von(2) ? ",\"laeuft\":true}" : ",\"laeuft\":false}");
}

static uint32_t stand_nr;
static int tara_nr, ansicht, schritt;

static void stand_schreiben(text_t *x, int gramm)
{
	static const char *const ANSICHT[] = {"wiegen", "verb", "uhr", "uhr", "durchsehen"};
	an(x, "{\"nr\":");
	zahl(x, (long)++stand_nr);
	if (eins_von(5)) {
		an(x, ",\"kochen\":{\"rezept\":{\"id\":");
		id(x, "r");
		an(x, ",\"titel\":");
		name(x);
		an(x, "},\"seite\":");
		zahl(x, bis(3));
		an(x, ",\"seiten\":3,\"text\":");
		name(x);
		if (eins_von(2)) an(x, ",\"bild\":\"/waage/v1/bild/schritt/b7\"");
		liste(x, "wiegen", 5, wiegen);
		liste(x, "timer", 3, timer);
		an(x, "}");
	}
	if (eins_von(12)) {
		an(x, ",\"vorrat\":{\"auftrag\":");
		id(x, "v");
		an(x, ",\"name\":\"Mehl\",\"bisher_g\":1000,\"rest_ms\":");
		zahl(x, bis(4000));
		an(x, "}");
	}
	if (!eins_von(12)) {
		an(x, ",\"aufnahme\":{\"id\":\"");
		an(x, eins_von(30) ? "a-2" : "a-1");
		an(x, eins_von(6) ? "\",\"art\":\"nachkochen\"" : "\",\"art\":\"neu\"");
		an(x, ",\"titel\":");
		name(x);
		an(x, ",\"ansicht\":\"");
		/* Meist geht es bei demselben Schritt weiter, sonst bliebe keine
		 * Seite darüber lange offen. */
		if (eins_von(5)) ansicht = bis(5);
		if (eins_von(6)) schritt = bis(9);
		an(x, ANSICHT[ansicht]);
		an(x, "\",\"nr\":");
		zahl(x, bis(5));
		if (!eins_von(9)) {
			an(x, ",\"schritt\":{\"id\":\"s");
			zahl(x, schritt);
			an(x, "\",\"verb\":");
			name(x);
			an(x, ",\"text\":");
			name(x);
			an(x, ",\"laeuft\":true,\"gelaufen_ms\":");
			zahl(x, bis(900000));
			an(x, eins_von(2) ? ",\"allein\":true}" : ",\"allein\":false}");
		}
		liste(x, "zutaten", 8, zutat);
		liste(x, "nebenbei", 3, nebenbei);
		liste(x, "vorschlaege", 8, name);
		liste(x, "verben", 12, verb);
		an(x, eins_von(3) ? ",\"zurueck\":false" : ",\"zurueck\":true");
		if (eins_von(3)) tara_nr += eins_von(8) ? bis(4) : 1;
		an(x, ",\"tara\":{\"nr\":");
		zahl(x, tara_nr);
		an(x, ",\"g\":");
		zahl(x, eins_von(3) ? -bis(600) : gramm + bis(9) - 4);
		an(x, "}}");
	}
	an(x, "}");
}

static void rezepte_schreiben(text_t *x)
{
	an(x, "{\"gesamt\":");
	zahl(x, bis(80));
	an(x, ",\"rezepte\":[");
	int n = bis(25);
	for (int i = 0; i < n; i++) {
		if (i) an(x, ",");
		an(x, "{\"id\":\"r");
		zahl(x, bis(70));
		an(x, "\",\"titel\":");
		name(x);
		an(x, ",\"minuten\":5,\"bild\":\"/b\"}");
	}
	an(x, "]}");
}

static void schritt_text(text_t *x)
{
	an(x, "{\"text\":");
	name(x);
	an(x, ",\"minuten\":3}");
}
static void menge(text_t *x)
{
	an(x, "{\"name\":");
	name(x);
	an(x, ",\"menge\":\"2 EL\"}");
}
static void rezept_schreiben(text_t *x, const char *rid)
{
	an(x, "{\"id\":\"");
	an(x, rid);
	an(x, "\",\"titel\":\"Brot\"");
	liste(x, "zutaten", 26, menge);
	liste(x, "schritte", 18, schritt_text);
	an(x, "}");
}
static void namen_schreiben(text_t *x)
{
	an(x, "{\"eigener\":");
	if (eins_von(2)) an(x, "null");
	else name(x);
	liste(x, "namen", 3, name);
	an(x, "}");
}

/* Ändert, löscht oder verdoppelt ein paar Bytes. */
static void beschaedigen(text_t *x)
{
	static const char SONDER[] = "\\\"{}[],:u0\xC3\xE2\xF0\x80\n\r-9e.";
	for (int k = 1 + bis(4); k > 0 && x->n > 2; k--) {
		size_t p = (size_t)bis((int)x->n);
		switch (bis(4)) {
		case 0: x->t[p] = (char)wuerfel(); break;
		case 1: x->t[p] = SONDER[bis((int)sizeof(SONDER) - 1)]; break;
		case 2: x->n = p; break;
		default:
			memmove(x->t + p, x->t + p + 1, x->n - p - 1);
			x->n--;
			break;
		}
	}
	x->t[x->n] = '\0';
}

/* --- Die Waage ------------------------------------------------------------------ */

static waage_t w;
static postausgang_t post;
static ablauf_t a;
static kanal_t kanal;
static sse_t sse;
static stand_t stand;
static text_t x;
static uint32_t jetzt;
static double last;
static bool sucht, laedt_liste, laedt_rezept;

static void ereignis(void *ctx, const char *art, const char *daten, size_t n)
{
	(void)ctx;
	(void)art;
	if (stand_lesen(daten, n, "testboard", &stand) != STAND_OK || !kanal_stand_annehmen(&kanal, stand.nr)) return;
	a.jetzt_ms = jetzt;
	ablauf_stand(&a, &stand);
}
static void kommentar(void *ctx, const char *t)
{
	(void)ctx;
	(void)t;
}

static void einschalten(void)
{
	abgleich_t ab = {.null_roh = 100000, .faktor = WAAGE_FAKTOR_NENN, .gueltig = true};
	waage_start(&w, &ab, 40.0f);
	post_start(&post, zufall_id, NULL);
	kanal_start(&kanal);
	sse_start(&sse, ereignis, kommentar, NULL);
	einstellungen_t e = {.helligkeit = 60, .schlaf_min = (uint8_t)(1 + bis(3))};
	ablauf_start(&a, &w, &post, &e, "1.0.0", "testboard", true, "http://styr", jetzt);
	ablauf_zustand(&a, 80, eins_von(3), false, false, -60);
	stand_nr = 0;
	sucht = laedt_liste = laedt_rezept = false;
}

static void styr_schickt(void)
{
	x.n = 0;
	an(&x, "event: stand\ndata: ");
	stand_schreiben(&x, w.gramm);
	if (eins_von(15)) beschaedigen(&x);
	an(&x, "\n\n");
	/* In Stücken, wie sie aus dem Netz kommen */
	for (size_t p = 0; p < x.n;) {
		size_t n = 1 + (size_t)bis(700);
		if (n > x.n - p) n = x.n - p;
		sse_lesen(&sse, x.t + p, n);
		p += n;
	}
}

static void styr_antwortet(void)
{
	static char unterwegs[MELDUNG_ID_LAENGE + 1];
	static bool da;
	a.jetzt_ms = jetzt;
	if (!da) {
		const post_eintrag_t *e = post_faellig(&post, jetzt);
		if (!e) return;
		memcpy(unterwegs, e->id, sizeof(unterwegs));
		da = true;
		return;
	}
	if (!eins_von(4)) return; /* lässt sich Zeit */
	da = false;
	static const int STATUS[] = {200, 200, 200, 200, 200, 200, 409, 400, 500, 0};
	int status = eins_von(300) ? 401 : WAEHLE(STATUS);
	char t[80] = "";
	if (status == 200 && !eins_von(5)) snprintf(t, sizeof(t), "{\"nr\":%u}", (unsigned)stand_nr + (unsigned)bis(3));
	else if (status == 409) snprintf(t, sizeof(t), "{\"fehler\":\"%.40s\"}", WAEHLE(NAMEN));
	ablauf_meldung_antwort(&a, unterwegs, status, t, strlen(t));
}

static void wlan_gefunden(void)
{
	wlan_netz_t n[ABLAUF_WLAN_MAX + 2];
	for (int i = 0; i < ABLAUF_WLAN_MAX + 2; i++) {
		snprintf(n[i].ssid, sizeof(n[i].ssid), "Netz %d", bis(20));
		n[i].rssi = -50;
		n[i].offen = eins_von(2);
	}
	ablauf_wlan_liste(&a, n, bis(ABLAUF_WLAN_MAX + 3));
}

static void befehle_ausfuehren(void)
{
	befehl_t b;
	while (ablauf_befehl(&a, &b)) {
		if (b == BEFEHL_NAMEN_SUCHEN) {
			PRUEFE(!sucht); /* eine zugleich */
			sucht = true;
		} else if (b == BEFEHL_REZEPTE_LADEN) laedt_liste = true;
		else if (b == BEFEHL_REZEPT_LADEN) laedt_rezept = true;
		else if (b == BEFEHL_WECKEN || b == BEFEHL_NACHTS_WECKEN) waage_aufwachen(&w);
	}
	if (a.menue == SEITE_WLAN && eins_von(8)) wlan_gefunden();
	if (a.menue == SEITE_VERBINDEN && eins_von(8)) ablauf_wlan_ergebnis(&a, eins_von(2), "Falsches Kennwort");
	x.n = 0;
	bool ok = !eins_von(5);
	if (sucht && eins_von(6)) {
		sucht = false;
		namen_schreiben(&x);
		ablauf_namen_antwort(&a, ok, a.auf.gesucht, x.t, x.n);
	} else if (laedt_liste && eins_von(6)) {
		laedt_liste = false;
		rezepte_schreiben(&x);
		ablauf_rezepte_antwort(&a, ok, a.entdecken.angefragt_ab, x.t, x.n);
	} else if (laedt_rezept && eins_von(6)) {
		laedt_rezept = false;
		char rid[STAND_ID_MAX];
		snprintf(rid, sizeof(rid), "%s", a.entdecken_rezept_id);
		rezept_schreiben(&x, rid);
		ablauf_rezept_antwort(&a, ok, rid, x.t, x.n);
	}
}

static bool meldung_stimmt(const char *k);

static void zeit_vergeht(void)
{
	if (eins_von(12)) {
		static const double LAST[] = {0, 0, 3, 100, 320, 823, 503, 7000};
		last = WAEHLE(LAST);
	} else if (eins_von(12)) last += bis(60) - 20;
	uint32_t ms = eins_von(400) ? (uint32_t)bis(1500000) : 25;
	jetzt += ms;
	if (a.schlaeft) {
		jetzt += 1000;
		ablauf_schlafmessung(&a, (float)last, jetzt);
		return;
	}
	waage_messung(&w, (int32_t)lround(100000 + (last + 0.001 * (bis(200) - 100)) / WAAGE_FAKTOR_NENN), eins_von(500));
	ablauf_takt(&a, jetzt);
	char m[128];
	size_t n;
	if (!ablauf_gewicht_abholen(&a, m, sizeof(m), &n)) return;
	const char *t = strstr(m, "\"tara_nr\":");
	bool mit = a.stand_da && a.stand.aufnahme_da && a.stand.aufnahme.tara_da;
	if (meldung_stimmt(m) && (t != NULL) == mit && (!t || strtoul(t + 10, NULL, 10) == a.stand.aufnahme.tara_nr)) return;
	printf("    %s\n", m);
	PRUEFE(!"gewicht mit falscher Nummer");
}

/* Am häufigsten, was die gezeigte Seite auch schicken kann. */
static eingabe_t druecken(void)
{
	static const eingabe_t OFT[] = {
		EINGABE_KNOPF, EINGABE_KNOPF, EINGABE_KNOPF, EINGABE_DREHEN, EINGABE_DREHEN, EINGABE_DREHEN, EINGABE_ZEILE, EINGABE_ZEILE,
		EINGABE_WEITER, EINGABE_WEITER, EINGABE_SCHLIESSEN, EINGABE_AUF_A, EINGABE_AUF_B, EINGABE_AUF_LISTE, EINGABE_AUF_LINKS,
		EINGABE_AUF_RECHTS, EINGABE_AUF_ZURUECK, EINGABE_AUF_MENUE, EINGABE_AUF_LOESCHEN, EINGABE_AUF_SUCHE, EINGABE_AUF_SUCHE,
		EINGABE_TEXT, EINGABE_PLUS, EINGABE_MINUS, EINGABE_WISCHEN_OBEN, EINGABE_WISCHEN_UNTEN, EINGABE_AUFNEHMEN, EINGABE_ENTDECKEN,
		EINGABE_TARA, EINGABE_WERKZEUGE, EINGABE_EINSTELLUNGEN,
	};
	static const eingabe_t FOKUS[FOKUS_AUF_ANZAHL] = {
		[FOKUS_AUF_KNOPF] = EINGABE_WEITER,          [FOKUS_AUF_TITEL] = EINGABE_AUF_LISTE,  [FOKUS_AUF_MENUE] = EINGABE_AUF_MENUE,
		[FOKUS_AUF_LINKS] = EINGABE_AUF_LINKS,       [FOKUS_AUF_RECHTS] = EINGABE_AUF_RECHTS, [FOKUS_AUF_ZAHL] = EINGABE_TARA,
		[FOKUS_AUF_ZURUECK] = EINGABE_AUF_ZURUECK,   [FOKUS_AUF_A] = EINGABE_AUF_A,          [FOKUS_AUF_B] = EINGABE_AUF_B,
	};
	eingabe_t e = eins_von(4) ? (eingabe_t)bis(EINGABE_AUF_SUCHE + 1) : WAEHLE(OFT);
	/* Ausschalten beendet den Lauf, das darf selten sein. */
	if (e == EINGABE_KNOPF_AUS && !eins_von(20)) e = EINGABE_KNOPF_LANG;
	int wert = e == EINGABE_DREHEN ? bis(9) - 4 : bis(16);
	if (e == EINGABE_AKTION) wert = bis(AKTION_ANZAHL);
	else if (eins_von(30)) wert = bis(2000) - 1000;
	/* Ein Tipp auf etwas, das wirklich dasteht */
	int i = bis(STELLEN_MAX);
	if (eins_von(2) && a.gezeigt[0].ding[i].art != DING_KEINS) {
		bool zeilen = a.seite == SEITE_AUFNAHME_LISTE || a.seite == SEITE_AUFNAHME_NAMEN || a.seite == SEITE_AUFNAHME_VERB ||
		              a.seite == SEITE_AUFNAHME_MENUE || a.seite == SEITE_WLAN;
		e = zeilen ? EINGABE_ZEILE : i < FOKUS_AUF_ANZAHL ? FOKUS[i] : e;
		wert = i;
	}
	a.jetzt_ms = jetzt;
	/* Die Tastatur nimmt höchstens AUFNAHME_EINGABE_ZEICHEN. */
	static const char *const GETIPPT[] = {"m", "mi", "Mehl", " K\xC3\xA4se", "", "  ", "\"Omas\" Mix\\", "\xE2\x82\xAC", "Vierzig Zeichen lang, mehr geht da nicht"};
	ablauf_eingabe(&a, e, wert, eins_von(20) ? NULL : WAEHLE(GETIPPT));
	return e;
}

static void selten(void)
{
	a.jetzt_ms = jetzt;
	switch (bis(7)) {
	case 0:
		if (kanal.verbunden) kanal_abriss(&kanal, jetzt);
		else {
			kanal_verbunden(&kanal, jetzt);
			if (eins_von(2)) stand_nr = 0; /* Styr ist neu gestartet */
			sse_start(&sse, ereignis, kommentar, NULL);
		}
		ablauf_kanal(&a, kanal.verbunden);
		break;
	case 1: wlan_gefunden(); break;
	case 2: ablauf_wlan_ergebnis(&a, eins_von(2), "Falsches Kennwort"); break;
	case 3: ablauf_koppel_ergebnis(&a, true, "K\xC3\xBC" "che"); break;
	case 4: ablauf_zustand(&a, 5 + bis(95), eins_von(2), eins_von(2), eins_von(9), -60); break;
	case 5: ablauf_uhr(&a, 1766455200 + bis(86400)); break;
	default: ablauf_ota_spaeter(&a); break;
	}
}

/* --- Was immer gilt --------------------------------------------------------------- */

static size_t laengen;

static void lesbar(const char *t)
{
	PRUEFE(t != NULL);
	if (t) laengen += strlen(t);
}

static size_t zeichen(const char *t)
{
	size_t n = 0;
	for (; *t; t++) n += ((unsigned char)*t & 0xC0) != 0x80;
	return n;
}

/* Styr lehnt ein Feld mit falschem Typ mit 400 ab, auch ein freiwilliges.
 * Jedes Feld, das die Waage schickt, steht hier. */
static bool meldung_stimmt(const char *k)
{
	static json_t j;
	static const struct {
		const char *feld;
		size_t zeichen;
	} TEXT[] = {{"art", 40}, {"id", 16}, {"aufnahme", 36}, {"rezept", 36}, {"zutat", 36}, {"schritt", 36}, {"auftrag", 36},
	            {"name", 120}, {"verb", 60}, {"einheit", 40}, {"fassung", 40}, {"platine", 40}};
	static const struct {
		const char *feld;
		int von, bis;
	} GANZ[] = {{"g", -100000, 100000}, {"seite", 0, 999}, {"sekunden", 0, 172800}, {"tara_nr", 0, 100000000}, {"akku", 0, 100}, {"rssi", -127, 0}};
	static const char *const JA_NEIN[] = {"dazu", "runden", "nur_leer", "laedt", "stabil", "ueberlast"};
	if (json_lesen(&j, k, strlen(k)) != 0 || !json_ist(&j, 0, JSON_OBJEKT)) return false;
	int bekannt = 0;
	char t[MELDUNG_MAX];
	for (size_t i = 0; i < sizeof(TEXT) / sizeof(TEXT[0]); i++) {
		int m = json_feld(&j, 0, TEXT[i].feld);
		if (m < 0) continue;
		bekannt++;
		if (!json_text(&j, m, t, sizeof(t)) || !t[strspn(t, " ")] || zeichen(t) > TEXT[i].zeichen) return false;
	}
	for (size_t i = 0; i < sizeof(GANZ) / sizeof(GANZ[0]); i++) {
		int m = json_feld(&j, 0, GANZ[i].feld);
		if (m < 0) continue;
		bekannt++;
		double z;
		if (!json_zahl(&j, m, &z) || z != floor(z) || z < GANZ[i].von || z > GANZ[i].bis) return false;
	}
	for (size_t i = 0; i < sizeof(JA_NEIN) / sizeof(JA_NEIN[0]); i++) {
		int m = json_feld(&j, 0, JA_NEIN[i]);
		if (m < 0) continue;
		bekannt++;
		if (!json_ist(&j, m, JSON_WAHR) && !json_ist(&j, m, JSON_FALSCH)) return false;
	}
	int m = json_feld(&j, 0, "menge");
	if (m >= 0) {
		bekannt++;
		double z;
		if (!json_ist(&j, m, JSON_NULL) && (!json_zahl(&j, m, &z) || !(z > 0) || z > 1000000)) return false;
	}
	if (strstr(k, "\"art\":\"aufnahme_wiegen\"") && (json_feld_zahl(&j, 0, "g", 0) < 1 || json_feld(&j, 0, "tara_nr") < 0)) return false;
	return bekannt == j.marken[0].kinder;
}

static void pruefen_was_immer_gilt(seite_t vorher, eingabe_t e, bool eingabe, int aufnahme_vorher)
{
	static sicht_t s;
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite >= 0 && s.seite < SEITE_ANZAHL);
	lesbar(s.hinweis);
	lesbar(s.fehler);
	lesbar(s.eingabe);
	if (s.auf.a) {
		lesbar(s.auf.knopf);
		lesbar(s.auf.frage);
		lesbar(s.auf.zutat);
		lesbar(s.auf.einheit);
	}
	/* Die Auswahl trifft etwas. */
	int n = s.seite == SEITE_AUFNAHME_LISTE    ? s.auf.zeilen + 2
	        : s.seite == SEITE_AUFNAHME_NAMEN  ? s.auf.namen + s.auf.zeilen + 1
	        : s.seite == SEITE_AUFNAHME_VERB   ? s.auf.verben + 4
	        : s.seite == SEITE_AUFNAHME_MENUE  ? AUF_MENUE_ANZAHL + 1
	        : s.seite == SEITE_WLAN            ? s.anzahl_netze + 2
	        : s.seite == SEITE_WERKZEUGE       ? WERKZEUG_SKALIEREN + 2
	        : s.seite == SEITE_KUERZEL         ? AUSLOESER_ANZAHL + 2
	                                           : 0;
	if (n) PRUEFE(s.auswahl >= 0 && s.auswahl < n);
	if (s.seite == SEITE_KOCHEN_ZIEL && !s.eben) PRUEFE(s.zutat != NULL);
	/* Zur Aufnahme ist höchstens eine Meldung unterwegs, sonst zählt eine
	 * Zutat doppelt. */
	int aufnahme = 0;
	for (int i = 0; i < post.anzahl; i++) {
		const char *k = post.e[(post.kopf + i) % POST_PLAETZE].koerper;
		if (!meldung_stimmt(k)) {
			printf("    %s\n", k);
			PRUEFE(!"Meldung mit falschem Feld");
		}
		if (strstr(k, "\"art\":\"aufnahme_") == NULL) continue;
		aufnahme++;
		/* Ein Schritt geht nur mit Rückfrage weg. */
		if (eingabe && aufnahme_vorher == 0 && strstr(k, "aufnahme_loeschen") && strstr(k, "\"schritt\"")) {
			PRUEFE_GLEICH(vorher, SEITE_AUFNAHME_FRAGE);
			PRUEFE(e == EINGABE_WEITER || e == EINGABE_KNOPF);
		}
	}
	PRUEFE(aufnahme <= 1);
}

static int aufnahme_meldungen(void)
{
	int n = 0;
	for (int i = 0; i < post.anzahl; i++) n += strstr(post.e[(post.kopf + i) % POST_PLAETZE].koerper, "\"art\":\"aufnahme_") != NULL;
	return n;
}

/* --- Läufe ------------------------------------------------------------------------ */

static void spielen(int n)
{
	static int gezeigt[SEITE_ANZAHL];
	einschalten();
	kanal_verbunden(&kanal, jetzt);
	ablauf_kanal(&a, true);
	for (int i = 0; i < n && pruef_fehler_jetzt == 0; i++) {
		seite_t vorher = a.anzahl_gezeigt > 1 ? SEITE_AUFNAHME_FRAGE : a.seite; /* kurz nach einem Wechsel galt es der davor */
		int meldungen = aufnahme_meldungen(), was = bis(100);
		eingabe_t e = EINGABE_BERUEHRT;
		bool eingabe = false;
		if (was < 62) zeit_vergeht();
		else if (was < 72) {
			if (kanal.verbunden) styr_schickt();
		} else if (was < 84) styr_antwortet();
		else if (was < 99) {
			e = druecken();
			eingabe = true;
		} else if (eins_von(4)) selten();
		a.jetzt_ms = jetzt;
		befehle_ausfuehren();
		pruefen_was_immer_gilt(vorher, e, eingabe, meldungen);
		gezeigt[a.seite]++;
		if (a.aus_befohlen) {
			einschalten();
			kanal_verbunden(&kanal, jetzt);
			ablauf_kanal(&a, true);
		} else if (!a.gekoppelt || post.nicht_gekoppelt) {
			a.gekoppelt = true;
			post.nicht_gekoppelt = false;
		}
	}
	if (pruef_fehler_jetzt) {
		printf("    Seite %d, davor Eingabe auf %d, auswahl %d, fokus %d\n", (int)a.seite, (int)a.gezeigt[0].seite, a.auswahl, a.fokus_knopf);
		return;
	}
	/* Sonst prüfte der Lauf nur, was er zufällig noch erreicht. */
	for (int s = SEITE_AUFNAHME_BEREIT; s <= SEITE_AUFNAHME_FRAGE; s++) {
		if (n < SCHRITTE / 2 || gezeigt[s] > 0) continue;
		printf("    Seite %d kam nie dran\n", s);
		pruef_fehler_jetzt++;
	}
}

static void stoerungen(void)
{
	jetzt = 0;
	spielen(schritte / 2);
}

static void stoerungen_am_ueberlauf_der_uhr(void)
{
	/* Nach 49,7 Tagen beginnt die Uhr von vorn, mitten im Lauf. */
	jetzt = UINT32_MAX - 200000u;
	spielen(schritte / 2);
	PRUEFE(jetzt < UINT32_MAX / 2 || schritte < SCHRITTE);
}

/* Der Text liegt in einem Stück Speicher, das genau so groß ist: Ein Byte zu
 * weit fällt AddressSanitizer auf. */
static void beschaedigte_texte(void)
{
	static entdecken_liste_t l;
	static entdecken_rezept_t r;
	static aufnahme_namen_t namen;
	entdecken_liste_init(&l);
	entdecken_rezept_init(&r);
	int lesbare = 0;
	for (int i = 0; i < TEXTE; i++) {
		x.n = 0;
		int art = bis(5);
		if (art < 2) stand_schreiben(&x, 100);
		else if (art == 2) rezepte_schreiben(&x);
		else if (art == 3) rezept_schreiben(&x, "r1");
		else namen_schreiben(&x);
		if (!eins_von(10)) beschaedigen(&x);
		char *t = malloc(x.n ? x.n : 1);
		if (!t) return;
		memcpy(t, x.t, x.n);
		if (art < 2) lesbare += stand_lesen(t, x.n, "testboard", &stand) == STAND_OK;
		else if (art == 2) lesbare += entdecken_liste_lesen(t, x.n, bis(ENTDECKEN_CACHE_MAX + 5), &l);
		else if (art == 3) lesbare += entdecken_rezept_lesen(t, x.n, &r);
		else lesbare += aufnahme_namen_lesen(t, x.n, &namen);
		free(t);
		PRUEFE(l.anzahl >= 0 && l.anzahl <= ENTDECKEN_CACHE_MAX);
		PRUEFE(r.anzahl_zutaten <= ENTDECKEN_ZUTATEN_MAX && r.anzahl_schritte <= ENTDECKEN_SCHRITTE_MAX);
		PRUEFE(namen.anzahl >= 0 && namen.anzahl <= AUFNAHME_TREFFER_MAX);
	}
	/* Sind alle unlesbar, prüft es nur noch den Anfang des Lesers. */
	PRUEFE(lesbare > TEXTE / 20);
	pruef_wert("trotz Schaden lesbar", 100.0 * lesbare / TEXTE, "%");
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	if (argc > 1) saat = (uint32_t)strtoul(argv[1], NULL, 10) | 1u;
	if (argc > 2) schritte = atoi(argv[2]);
	LAUF(stoerungen);
	LAUF(stoerungen_am_ueberlauf_der_uhr);
	LAUF(beschaedigte_texte);
	return pruef_ende("test_zufall");
}
