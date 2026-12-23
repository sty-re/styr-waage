/*
 * Aufnehmen: das Feld im Stand, die Meldungen, die Regel fürs Tarieren und
 * die Seiten, mit simulierter Waage und einem Styr aus JSON-Ständen.
 */
#include "../ablauf.h"
#include "../json.h"
#include "../sse.h"
#include "pruefen.h"

#include <stdlib.h>

#define TAKT 80.0
#define SIGMA 0.12

/* --- Gerät ------------------------------------------------------------ */

typedef struct {
	waage_t w;
	postausgang_t p;
	ablauf_t a;
	zufall_t z;
	uint32_t zufall;
	uint32_t jetzt;
	double last;
	int befehle[64];
	int anzahl_befehle;
	int gewicht_g[256];
	int gewicht_nr[256];    /* tara_nr, -1: fehlt */
	bool gewicht_stabil[256];
	int gewichte;
	bool geschlafen;
} geraet_t;

static geraet_t g;
static uint32_t nr;

static uint32_t zufall(void *ctx)
{
	uint32_t *z = ctx;
	*z = *z * 1664525u + 1013904223u;
	return *z;
}

static void starten(void)
{
	memset(&g, 0, sizeof(g));
	nr = 1;
	abgleich_t a = {.null_roh = 100000, .faktor = WAAGE_FAKTOR_NENN, .gueltig = true};
	waage_start(&g.w, &a, (float)TAKT);
	post_start(&g.p, zufall, &g.zufall);
	zufall_start(&g.z, 7);
	einstellungen_t e = {.helligkeit = 60, .schlaf_min = 3};
	ablauf_start(&g.a, &g.w, &g.p, &e, "1.0.0", "testboard", true, "http://styr.lan:8080", 0);
	ablauf_zustand(&g.a, 80, false, false, false, -60);
}

static void warten(double sekunden)
{
	int n = (int)(sekunden * TAKT + 0.5);
	for (int i = 0; i < n; i++) {
		g.jetzt += 12 + (i % 2);
		if (g.a.schlaeft) {
			/* Wie im Schlaf auf dem Gerät: eine Prüfmessung je Sekunde. */
			g.jetzt += 988;
			ablauf_schlafmessung(&g.a, (float)g.last, g.jetzt);
			g.geschlafen = true;
			continue;
		}
		if (g.geschlafen) waage_aufwachen(&g.w);
		g.geschlafen = false;
		double roh = 100000 + (g.last + SIGMA * zufall_normal(&g.z)) / WAAGE_FAKTOR_NENN;
		waage_messung(&g.w, (int32_t)lround(roh), false);
		ablauf_takt(&g.a, g.jetzt);
		char m[128];
		size_t k;
		if (ablauf_gewicht_abholen(&g.a, m, sizeof(m), &k) && g.gewichte < 256) {
			const char *t = strstr(m, "\"tara_nr\":");
			g.gewicht_nr[g.gewichte] = t ? atoi(t + 10) : -1;
			g.gewicht_g[g.gewichte] = atoi(strstr(m, "\"g\":") + 4);
			g.gewicht_stabil[g.gewichte++] = strstr(m, "\"stabil\":true") != NULL;
		}
		befehl_t b;
		while (ablauf_befehl(&g.a, &b))
			if (g.anzahl_befehle < 64) g.befehle[g.anzahl_befehle++] = b;
	}
}

static bool befehl_kam(befehl_t b)
{
	for (int i = 0; i < g.anzahl_befehle; i++)
		if (g.befehle[i] == (int)b) return true;
	return false;
}

/* Die älteste Meldung, ohne sie zu beantworten. Leer: keine. */
static const char *meldung(void)
{
	const post_eintrag_t *e = post_faellig(&g.p, g.jetzt);
	return e ? e->koerper : "";
}

static void antworten(int status, const char *json)
{
	char id[MELDUNG_ID_LAENGE + 1];
	snprintf(id, sizeof(id), "%s", g.p.e[g.p.kopf].id);
	ablauf_meldung_antwort(&g.a, id, status, json, json ? strlen(json) : 0);
}

static bool enthaelt(const char *text, const char *teil) { return strstr(text, teil) != NULL; }

static void verbinden(void)
{
	ablauf_kanal(&g.a, true);
	warten(0.1);
	while (meldung()[0]) antworten(200, NULL); /* "zustand" */
}

/* --- Stände ------------------------------------------------------------- */

typedef struct {
	const char *id, *art, *ansicht, *schritt, *zutaten, *nebenbei, *zuletzt, *vorschlaege, *verben, *titel, *mehr;
	int nr;
	int tara_nr, tara_g;
	bool ohne_zurueck;
} bild_t;

static stand_t stand;

static const char *stand_json(const bild_t *b)
{
	static char t[8192];
	snprintf(t, sizeof(t),
	         "{\"nr\":%u,\"kochen\":null,\"vorrat\":null,\"fassungen\":{\"testboard\":\"1.0.0\"},\"aufnahme\":{"
	         "\"id\":\"%s\",\"rezept\":\"r-1\",\"art\":\"%s\",\"titel\":\"%s\",\"ansicht\":\"%s\",\"nr\":%d,"
	         "\"schritt\":%s,\"zutaten\":[%s],\"nebenbei\":[%s],\"zuletzt\":%s,\"vorschlaege\":[%s],\"verben\":[%s],"
	         "\"zurueck\":%s,\"tara\":{\"nr\":%d,\"g\":%d}%s}}",
	         (unsigned)nr++, b->id ? b->id : "a-1", b->art ? b->art : "neu", b->titel ? b->titel : "",
	         b->ansicht ? b->ansicht : "wiegen", b->nr ? b->nr : 1, b->schritt ? b->schritt : "null",
	         b->zutaten ? b->zutaten : "", b->nebenbei ? b->nebenbei : "", b->zuletzt ? b->zuletzt : "null",
	         b->vorschlaege ? b->vorschlaege : "\"Hackfleisch\",\"Mehl\",\"Zucker\",\"Tomaten\",\"K\xC3\xA4se\"",
	         b->verben ? b->verben : "\"Anbraten\",\"K\xC3\xB6" "cheln\",\"Schneiden\"", b->ohne_zurueck ? "false" : "true",
	         b->tara_nr, b->tara_g, b->mehr ? b->mehr : "");
	return t;
}

static void zeigen_json(const char *t)
{
	PRUEFE_GLEICH(stand_lesen(t, strlen(t), "testboard", &stand), STAND_OK);
	g.a.jetzt_ms = g.jetzt;
	ablauf_stand(&g.a, &stand);
}

static void zeigen(bild_t b) { zeigen_json(stand_json(&b)); }

static void ohne_aufnahme(void)
{
	char t[64];
	snprintf(t, sizeof(t), "{\"nr\":%u,\"kochen\":null,\"vorrat\":null}", (unsigned)nr++);
	zeigen_json(t);
}

static sicht_t sicht(void)
{
	sicht_t s;
	ablauf_sicht(&g.a, &s);
	return s;
}

/* Eingabe, nachdem die Seite lange genug dasteht. */
static void tun(eingabe_t e, int wert, const char *text)
{
	warten(0.5);
	ablauf_eingabe(&g.a, e, wert, text);
}
static void knopf(void) { tun(EINGABE_KNOPF, 0, NULL); }

/* Angenommen, zu sehen ab dem Stand mit dieser Nummer. */
static void antworten_nr(uint32_t ab)
{
	char t[32];
	snprintf(t, sizeof(t), "{\"nr\":%u}", (unsigned)ab);
	antworten(200, t);
}

/* Styr nimmt die Meldung an und schickt den Stand dazu. */
static void angenommen(bild_t b)
{
	zeigen(b);
	antworten_nr(nr - 1);
	warten(0.1);
}

static void auflegen(double last)
{
	g.last = last;
	warten(1.5);
}

static void beginnen(void)
{
	starten();
	warten(1.0);
	verbinden();
	zeigen((bild_t){.ohne_zurueck = true});
	warten(0.6);
}

#define SCHRITT(id, verb, allein, ms) \
	"{\"id\":\"" id "\",\"verb\":\"" verb "\",\"text\":\"Satz.\",\"laeuft\":true,\"gelaufen_ms\":" #ms ",\"allein\":" allein "}"
#define HACK "{\"id\":\"z-1\",\"name\":\"Hackfleisch\",\"menge\":503,\"einheit\":\"g\",\"gemessen\":true}"
#define OEL "{\"id\":\"z-2\",\"name\":\"Oliven\xC3\xB6l\",\"menge\":2,\"einheit\":\"EL\",\"gemessen\":false}"

static const bild_t UHR = {.ansicht = "uhr", .schritt = SCHRITT("s-1", "Anbraten", "false", 492000), .zutaten = HACK "," OEL, .zuletzt = "\"z-2\""};
static const bild_t ALLEIN = {.ansicht = "uhr", .schritt = SCHRITT("s-1", "K\xC3\xB6" "cheln", "true", 60000), .zutaten = HACK};

/* --- Lesen ----------------------------------------------------------------- */

static void feld_aus_der_schnittstelle(void)
{
	/* Das Beispiel aus docs/schnittstelle.md. */
	starten();
	zeigen_json(stand_json(&(bild_t){
		.ansicht = "uhr", .nr = 2, .schritt = SCHRITT("c1d2", "Anbraten", "false", 492000), .zutaten = HACK "," OEL,
		.nebenbei = "{\"id\":\"e4f5\",\"verb\":\"K\xC3\xB6" "cheln\",\"gelaufen_ms\":2850000}", .zuletzt = "\"z-2\"", .tara_nr = 4, .tara_g = 503}));
	const stand_aufnahme_t *a = &stand.aufnahme;
	PRUEFE(stand.aufnahme_da);
	PRUEFE_GLEICH(a->ansicht, ANSICHT_UHR);
	PRUEFE_GLEICH(a->nr, 2);
	PRUEFE_TEXT(a->schritt.verb, "Anbraten");
	PRUEFE_GLEICH(a->schritt.gelaufen_ms, 492000);
	PRUEFE_GLEICH(a->dauer_ms, 0);
	PRUEFE_GLEICH(a->anzahl_zutaten, 2);
	PRUEFE_NAHE(a->zutaten[1].menge, 2, 0);
	PRUEFE_TEXT(a->zutaten[1].einheit, "EL");
	PRUEFE(a->zutaten[0].gemessen && !a->zutaten[1].gemessen);
	PRUEFE_TEXT(a->nebenbei[0].verb, "K\xC3\xB6" "cheln");
	PRUEFE_GLEICH(a->anzahl_vorschlaege, 5);
	PRUEFE_GLEICH(a->tara_nr, 4);
	PRUEFE_GLEICH(a->tara_g, 503);
	PRUEFE_GLEICH(a->anders, -1);
}

static void unbekanntes_ist_harmlos(void)
{
	starten();
	warten(1.0);
	verbinden();
	/* Falsche Typen, fremde Ansicht, fehlende Felder, Neues daneben. */
	zeigen_json("{\"nr\":1,\"aufnahme\":{\"id\":\"x\",\"ansicht\":\"tanzen\",\"art\":7,\"nr\":-3,\"schritt\":\"nein\","
	            "\"zutaten\":{\"a\":1},\"nebenbei\":[1,null,{\"verb\":\"ohne Id\"}],\"vorschlaege\":[null,\"\",\"Mehl\",3],"
	            "\"verben\":null,\"tara\":[],\"neu\":{\"tief\":[1,{\"x\":[]}]}}}");
	const stand_aufnahme_t *a = &stand.aufnahme;
	PRUEFE(stand.aufnahme_da);
	PRUEFE_GLEICH(a->ansicht, ANSICHT_WIEGEN);
	PRUEFE(!a->nachkochen);
	PRUEFE_GLEICH(a->nr, 0);
	PRUEFE(!a->schritt_da);
	PRUEFE_GLEICH(a->anzahl_zutaten, 0);
	PRUEFE_GLEICH(a->anzahl_nebenbei, 0);
	PRUEFE_GLEICH(a->anzahl_vorschlaege, 1);
	PRUEFE_TEXT(a->vorschlaege[0], "Mehl");
	PRUEFE(!a->tara_da);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
	/* Eine Uhr ohne Schritt, eine Aufnahme ohne Id. */
	zeigen_json("{\"nr\":2,\"aufnahme\":{\"id\":\"x\",\"ansicht\":\"uhr\",\"schritt\":null}}");
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
	zeigen_json("{\"nr\":3,\"aufnahme\":{\"ansicht\":\"uhr\"}}");
	PRUEFE(!stand.aufnahme_da);
	PRUEFE_GLEICH(sicht().seite, SEITE_WIEGEN);
	zeigen_json("{\"nr\":4,\"aufnahme\":null}");
	PRUEFE(!stand.aufnahme_da);
}

/* Der größte Stand, den Styr schickt: alles voll, neben einem Kochschritt.
 * Er passt in die Puffer, und nichts läuft über. */
static void groesster_stand(void)
{
	static char t[SSE_DATEN_MAX + 2048];
	char lang[120];
	memset(lang, 'W', sizeof(lang));
	lang[90] = '\0';
	const char *uuid = "9a71c0de-1111-4222-8333-444455556666";
	int n = snprintf(t, sizeof(t), "{\"nr\":9,\"aufnahme\":{\"id\":\"%s\",\"rezept\":\"%s\",\"art\":\"nachkochen\",\"titel\":\"%s\","
	                 "\"ansicht\":\"uhr\",\"nr\":99,\"schritt\":{\"id\":\"%s\",\"verb\":\"%.60s\",\"text\":\"%s%s%.60s\",\"laeuft\":true,"
	                 "\"gelaufen_ms\":492000,\"dauer_ms\":600000,\"allein\":false},\"zuletzt\":\"%s\",\"zurueck\":true,"
	                 "\"tara\":{\"nr\":40,\"g\":-503},\"anders\":3", uuid, uuid, lang, uuid, lang, lang, lang, lang, uuid);
	for (int l = 0; l < 4; l++) {
		static const char *const FELD[] = {"zutaten", "nebenbei", "vorschlaege", "verben"};
		static const int ZAHL[] = {8, 3, 8, 12};
		n += snprintf(t + n, sizeof(t) - (size_t)n, ",\"%s\":[", FELD[l]);
		for (int i = 0; i < ZAHL[l]; i++) {
			if (i) t[n++] = ',';
			if (l == 0)
				n += snprintf(t + n, sizeof(t) - (size_t)n, "{\"id\":\"%s\",\"name\":\"%s\",\"menge\":1234.5,\"einheit\":\"Packung\",\"gemessen\":true}", uuid, lang);
			else if (l == 1) n += snprintf(t + n, sizeof(t) - (size_t)n, "{\"id\":\"%s\",\"verb\":\"%.60s\",\"gelaufen_ms\":1}", uuid, lang);
			else n += snprintf(t + n, sizeof(t) - (size_t)n, "\"%.*s\"", l == 2 ? 90 : 60, lang);
		}
		n += snprintf(t + n, sizeof(t) - (size_t)n, "]");
	}
	n += snprintf(t + n, sizeof(t) - (size_t)n, "}}");
	pruef_wert("gr\xC3\xB6\xC3\x9Ftes Feld aufnahme", n, "Byte");
	PRUEFE(n < SSE_DATEN_MAX);
	PRUEFE_GLEICH(stand_lesen(t, (size_t)n, "testboard", &stand), STAND_OK);
	PRUEFE_GLEICH(stand.aufnahme.anzahl_zutaten, 8);
	PRUEFE_GLEICH(stand.aufnahme.anzahl_verben, 12);
	PRUEFE_GLEICH(strlen(stand.aufnahme.vorschlaege[7]), 90);
	PRUEFE_GLEICH(strlen(stand.aufnahme.text), 240);
	PRUEFE_GLEICH(stand.aufnahme.anders, 3);
	static json_t j;
	json_lesen(&j, t, (size_t)n);
	pruef_wert("Marken", j.anzahl, "");
	pruef_wert("stand_t", sizeof(stand_t), "Byte");
	pruef_wert("davon stand_aufnahme_t", sizeof(stand_aufnahme_t), "Byte");
	pruef_wert("auf_lage_t im Ablauf", sizeof(auf_lage_t), "Byte");
}

/* --- Meldungen ----------------------------------------------------------------- */

static void meldungen_wie_in_der_schnittstelle(void)
{
	char m[MELDUNG_MAX];
	meldung_aufnahme(m, sizeof(m), "8f3a", "5b0c", &(aufnahme_meldung_t){.art = "wiegen", .g = 503, .name = "Hackfleisch"});
	PRUEFE_TEXT(m, "{\"art\":\"aufnahme_wiegen\",\"id\":\"8f3a\",\"aufnahme\":\"5b0c\",\"g\":503,\"name\":\"Hackfleisch\"}");
	meldung_aufnahme(m, sizeof(m), "8f3b", "5b0c", &(aufnahme_meldung_t){.art = "verb", .verb = "Anbraten"});
	PRUEFE_TEXT(m, "{\"art\":\"aufnahme_verb\",\"id\":\"8f3b\",\"aufnahme\":\"5b0c\",\"verb\":\"Anbraten\"}");
	meldung_aufnahme(m, sizeof(m), "1", "5b0c", &(aufnahme_meldung_t){.art = "zutat", .name = "\xC3\x96l", .mit_menge = true, .menge = 2.5f, .einheit = "EL", .dazu = true});
	PRUEFE_TEXT(m, "{\"art\":\"aufnahme_zutat\",\"id\":\"1\",\"aufnahme\":\"5b0c\",\"name\":\"\xC3\x96l\",\"menge\":2.5,\"einheit\":\"EL\",\"dazu\":true}");
	meldung_aufnahme(m, sizeof(m), "1", "a", &(aufnahme_meldung_t){.art = "menge", .zutat = "z", .mit_menge = true, .menge = -1});
	PRUEFE(enthaelt(m, "\"menge\":null"));
	meldung_aufnahme(m, sizeof(m), "1", "a", &(aufnahme_meldung_t){.art = "menge", .zutat = "z", .mit_menge = true, .menge = 0.1f});
	PRUEFE(enthaelt(m, "\"menge\":0.1"));
	meldung_aufnahme(m, sizeof(m), "1", "a", &(aufnahme_meldung_t){.art = "zeit", .schritt = "s", .mit_sekunden = true});
	PRUEFE(enthaelt(m, "\"sekunden\":0"));
	meldung_aufnahme(m, sizeof(m), "1", "a", &(aufnahme_meldung_t){.art = "fertig", .mit_runden = true, .runden = false});
	PRUEFE(enthaelt(m, "\"runden\":false"));
	meldung_aufnahme(m, sizeof(m), "1", NULL, &(aufnahme_meldung_t){.art = "beginnen"});
	PRUEFE_TEXT(m, "{\"art\":\"aufnahme_beginnen\",\"id\":\"1\"}");

	/* Die längste passt: Name mit 95 Byte, fremde Einheit mit 63. */
	char name[STAND_NAME_MAX], einheit[STAND_EINHEIT_MAX];
	memset(name, 'x', sizeof(name));
	name[sizeof(name) - 1] = '\0';
	memset(einheit, 'y', sizeof(einheit));
	einheit[sizeof(einheit) - 1] = '\0';
	const char *uuid = "9a71c0de-1111-4222-8333-444455556666";
	size_t n = meldung_aufnahme(m, sizeof(m), "0123456789abcdef", uuid,
	                            &(aufnahme_meldung_t){.art = "zutat", .name = name, .mit_menge = true, .menge = 9999, .einheit = einheit, .dazu = true});
	PRUEFE(n > 0);
	pruef_wert("l\xC3\xA4ngste Meldung", (double)n, "Byte");
}

static void mengen_und_einheiten(void)
{
	PRUEFE_NAHE(aufnahme_menge_drehen(503, "g", 1), 510, 0.01);
	PRUEFE_NAHE(aufnahme_menge_drehen(503, "g", -1), 500, 0.01);
	PRUEFE_NAHE(aufnahme_menge_drehen(200, "g", -1), 195, 0.01);
	PRUEFE_NAHE(aufnahme_menge_drehen(20, "g", -1), 19, 0.01);
	PRUEFE_NAHE(aufnahme_menge_drehen(19, "g", 2), 25, 0.01);
	PRUEFE_NAHE(aufnahme_menge_drehen(3, "g", -9), 1, 0.01);
	PRUEFE_NAHE(aufnahme_menge_drehen(2, "EL", 1), 2.5, 0.01);
	PRUEFE_NAHE(aufnahme_menge_drehen(1, "St\xC3\xBC" "ck", -5), 0.5, 0.01);
	PRUEFE_NAHE(aufnahme_menge_drehen(2, "Prise", 1), 3, 0.01);
	PRUEFE_NAHE(aufnahme_menge_drehen(1.5f, "kg", 1), 1.6, 0.01);
	/* Ohne Menge: nach rechts beginnt sie bei 1, nach links bleibt es dabei. */
	PRUEFE_NAHE(aufnahme_menge_drehen(-1, "EL", 1), 1, 0.01);
	PRUEFE(aufnahme_menge_drehen(-1, "EL", -3) < 0);

	char t[STAND_NAME_MAX + 32];
	aufnahme_menge_text(t, sizeof(t), 2.5f);
	PRUEFE_TEXT(t, "2,5");
	aufnahme_menge_text(t, sizeof(t), 0.25f);
	PRUEFE_TEXT(t, "0,25");
	aufnahme_zutat_text(t, sizeof(t), &(stand_aufnahme_zutat_t){.name = "Zwiebeln", .menge = 2, .einheit = "St\xC3\xBC" "ck"});
	PRUEFE_TEXT(t, "2 Zwiebeln");
	aufnahme_zutat_text(t, sizeof(t), &(stand_aufnahme_zutat_t){.name = "Salz", .menge = -1});
	PRUEFE_TEXT(t, "Salz");

	PRUEFE_TEXT(aufnahme_einheit_naechste("g", "g"), "ml");
	PRUEFE_TEXT(aufnahme_einheit_naechste("Bund", "g"), "g");
	/* Eine fremde Einheit steht vorn und kommt nach einer Runde wieder. */
	PRUEFE_TEXT(aufnahme_einheit_naechste("Scheiben", "Scheiben"), "g");
	PRUEFE_TEXT(aufnahme_einheit_naechste("Bund", "Scheiben"), "Scheiben");

	PRUEFE_GLEICH(aufnahme_minuten_drehen(1, -1), 1);
	PRUEFE_GLEICH(aufnahme_minuten_drehen(19, 2), 25);
	PRUEFE_GLEICH(aufnahme_minuten_drehen(47, -1), 45);
}

static void namen_suchen(void)
{
	char p[AUFNAHME_PFAD_MAX];
	PRUEFE(aufnahme_namen_pfad(p, sizeof(p), "K\xC3\xA4s & x"));
	PRUEFE_TEXT(p, "/waage/v1/namen?q=K%C3%A4s%20%26%20x");
	char lang[STAND_NAME_MAX];
	memset(lang, 0xC3, sizeof(lang));
	lang[sizeof(lang) - 1] = '\0';
	PRUEFE(aufnahme_namen_pfad(p, sizeof(p), lang));
	PRUEFE(!aufnahme_namen_pfad(p, 40, lang));

	aufnahme_namen_t n;
	const char *j = "{\"namen\":[\"Milch\",\"Buttermilch\",\"Kokosmilch\",\"Hafermilch\"],\"eigener\":\"Mil\"}";
	PRUEFE(aufnahme_namen_lesen(j, strlen(j), &n));
	PRUEFE_GLEICH(n.anzahl, 3);
	PRUEFE_TEXT(n.eigener, "Mil");
	j = "{\"namen\":[],\"eigener\":null}";
	PRUEFE(aufnahme_namen_lesen(j, strlen(j), &n));
	PRUEFE_GLEICH(n.anzahl, 0);
	PRUEFE_TEXT(n.eigener, "");
	PRUEFE(!aufnahme_namen_lesen("<html>", 6, &n));

	stand_aufnahme_t a = {.anzahl_verben = 4, .verben = {"K\xC3\xB6" "cheln", "Kochen lassen", "\xC3\x9C" "berbacken", "Kochen"}};
	aufnahme_verben_suchen(&a, "k\xC3\x96", &n);
	PRUEFE_GLEICH(n.anzahl, 1);
	PRUEFE_TEXT(n.treffer[0], "K\xC3\xB6" "cheln");
	PRUEFE_TEXT(n.eigener, "k\xC3\x96");
	aufnahme_verben_suchen(&a, "\xC3\xBC" "ber", &n);
	PRUEFE_GLEICH(n.anzahl, 1);
	/* Das ganze Wort steht vorn und ist kein eigenes mehr. */
	aufnahme_verben_suchen(&a, "kochen", &n);
	PRUEFE_TEXT(n.treffer[0], "Kochen");
	PRUEFE_TEXT(n.treffer[1], "Kochen lassen");
	PRUEFE_TEXT(n.eigener, "");
}

/* --- Ein Ablauf --------------------------------------------------------------------- */

static void ein_rezept_von_anfang_bis_ende(void)
{
	starten();
	warten(1.0);
	verbinden();
	/* Werkzeuge › Aufnehmen */
	ablauf_eingabe(&g.a, EINGABE_WERKZEUGE, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, WERKZEUG_AUFNEHMEN, NULL);
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_beginnen\""));
	PRUEFE(!enthaelt(meldung(), "rezept"));
	PRUEFE(sicht().aufnehmen_startet);
	angenommen((bild_t){.ohne_zurueck = true});
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);

	/* 503 g liegen still: Was ist das? */
	auflegen(503);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	PRUEFE_TEXT(sicht().auf.knopf, "Hackfleisch");
	PRUEFE_GLEICH(sicht().auf.schritt_nr, 1);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_wiegen\""));
	PRUEFE(enthaelt(meldung(), "\"aufnahme\":\"a-1\",\"tara_nr\":0,\"g\":503,\"name\":\"Hackfleisch\"}"));
	/* Nichts im Voraus: Die Seite wartet auf den Stand. */
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	PRUEFE(sicht().auf.wartet);
	angenommen((bild_t){.ansicht = "verb", .zutaten = HACK, .zuletzt = "\"z-1\"", .tara_nr = 1, .tara_g = 503});
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	PRUEFE_GLEICH(g.w.gramm, 0);
	PRUEFE(!sicht().auf.wartet);
	PRUEFE_TEXT(sicht().auf.zuletzt->name, "Hackfleisch");

	/* Drehen wählt, Drücken nimmt */
	tun(EINGABE_DREHEN, 1, NULL);
	PRUEFE_TEXT(sicht().auf.knopf, "K\xC3\xB6" "cheln");
	tun(EINGABE_DREHEN, -1, NULL);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_verb\""));
	PRUEFE(enthaelt(meldung(), "\"verb\":\"Anbraten\"}"));
	bild_t uhr = UHR;
	uhr.tara_nr = 1;
	uhr.tara_g = 503;
	angenommen(uhr);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_schritt_fertig\""));
	PRUEFE(enthaelt(meldung(), "\"schritt\":\"s-1\"}"));
	angenommen((bild_t){.nr = 2, .tara_nr = 1, .tara_g = 503});
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_beenden\""));
	angenommen((bild_t){.ansicht = "durchsehen", .titel = "Hackfleisch", .tara_nr = 1, .tara_g = 503});
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_DURCHSEHEN);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_fertig\""));
	PRUEFE(enthaelt(meldung(), "\"runden\":true"));
	g.a.entdecken.geladen = true;
	ohne_aufnahme();
	antworten(200, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_WIEGEN);
	/* Das neue Rezept steht in Entdecken, ohne Neustart. */
	g.anzahl_befehle = 0;
	tun(EINGABE_ENTDECKEN, 0, NULL);
	warten(0.1);
	PRUEFE(befehl_kam(BEFEHL_REZEPTE_LADEN));
}

/* --- Tara -------------------------------------------------------------------------------- */

static void tara_folgt_der_nummer(void)
{
	beginnen();
	auflegen(300);
	/* Das Telefon nimmt schneller: tariert, ohne dass hier jemand drückt. */
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 303});
	warten(0.1);
	PRUEFE_GLEICH(g.w.gramm, 0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	/* Derselbe Stand noch einmal tut nichts. */
	auflegen(500);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 303});
	warten(0.1);
	PRUEFE_GLEICH(g.w.gramm, 200);
	/* Mehr als 5 g daneben: Jemand hat etwas verändert, die Zahl bleibt. */
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 2, .tara_g = 194});
	warten(0.1);
	PRUEFE_GLEICH(g.w.gramm, 200);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 3, .tara_g = 195});
	warten(0.1);
	PRUEFE_GLEICH(g.w.gramm, 0);
	/* Ein Sprung: nur merken, danach geht es normal weiter. */
	auflegen(600);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 7, .tara_g = 100});
	warten(0.1);
	PRUEFE_GLEICH(g.w.gramm, 100);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 8, .tara_g = 100});
	warten(0.1);
	PRUEFE_GLEICH(g.w.gramm, 0);
}

static void sprung_bricht_wartende_tara_ab(void)
{
	beginnen();
	auflegen(503);
	g.last = 507;
	warten(0.05);
	PRUEFE(!g.w.stabil);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 503});
	/* Bevor es ruhig ist, fehlen zwei Stände. Was dazwischen geschah, weiß
	 * die Waage nicht, also bleibt die Zahl. */
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 4, .tara_g = 90});
	warten(2.0);
	PRUEFE_GLEICH(g.w.gramm, 507);
	/* Wer selbst tariert, wird davon nicht gestört. */
	g.last = 520;
	warten(0.05);
	ablauf_eingabe(&g.a, EINGABE_TARA, 0, NULL);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 9, .tara_g = 90});
	warten(2.0);
	PRUEFE_GLEICH(g.w.gramm, 0);
}

static void erster_stand_tariert_nicht(void)
{
	/* Nach einem Neustart steht die Schüssel da, und die Nummer ist schon
	 * weit. */
	starten();
	g.last = 503;
	warten(1.5);
	verbinden();
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 4, .tara_g = 503});
	warten(0.5);
	PRUEFE_GLEICH(g.w.gramm, 503);
	/* Eine andere Aufnahme beginnt neu zu zählen. */
	zeigen((bild_t){.id = "a-2", .tara_nr = 5, .tara_g = 503});
	warten(0.5);
	PRUEFE_GLEICH(g.w.gramm, 503);
}

static void zuruecknehmen_schiebt_die_null(void)
{
	beginnen();
	auflegen(320);
	tun(EINGABE_TARA, 0, NULL); /* die Schüssel */
	auflegen(320 + 503);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 503});
	warten(0.2);
	auflegen(320 + 503 + 100);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 2, .tara_g = 100});
	warten(0.2);
	PRUEFE_GLEICH(g.w.gramm, 0);
	/* Beide nacheinander zurück: Das Gewicht steht wieder da. */
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 3, .tara_g = -100});
	warten(1.0);
	PRUEFE_GLEICH(g.w.gramm, 100);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	zeigen((bild_t){.tara_nr = 4, .tara_g = -503});
	warten(1.0);
	PRUEFE_GLEICH(g.w.gramm, 603);
	/* Mehr hat diese Waage nicht tariert. */
	zeigen((bild_t){.tara_nr = 5, .tara_g = -200});
	warten(0.2);
	PRUEFE_GLEICH(g.w.gramm, 603);
}

static void zuruecknehmen_nur_mit_eigener_null(void)
{
	beginnen();
	auflegen(500);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 500});
	warten(0.2);
	/* Danach tariert jemand von Hand: Die alte Null gilt nicht mehr. */
	auflegen(540);
	tun(EINGABE_TARA, 0, NULL);
	warten(0.2);
	zeigen((bild_t){.tara_nr = 2, .tara_g = -500});
	warten(0.2);
	PRUEFE_GLEICH(g.w.gramm, 0);
}

static void zwei_waagen(void)
{
	/* Diese hier steht leer daneben, die andere hat 503 g gewogen. */
	beginnen();
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 503});
	warten(0.2);
	PRUEFE_NAHE(g.w.tara_g, 0, 0.6);
	/* Jetzt wiegt diese 200 g, dann nimmt jemand beides zurück. */
	auflegen(200);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 2, .tara_g = 200});
	warten(0.2);
	PRUEFE_GLEICH(g.w.gramm, 0);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 3, .tara_g = -200});
	warten(0.2);
	PRUEFE_GLEICH(g.w.gramm, 200);
	zeigen((bild_t){.tara_nr = 4, .tara_g = -503});
	warten(0.2);
	PRUEFE_GLEICH(g.w.gramm, 200); /* das war die andere */
	/* Erst wiegt diese, dann die andere gleich viel, und das wird
	 * zurückgenommen: Hier bleibt es bei null. */
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 5, .tara_g = 200});
	warten(0.2);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 6, .tara_g = 200});
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 7, .tara_g = -200});
	warten(0.2);
	PRUEFE_GLEICH(g.w.gramm, 0);
}

/* Eine Schüssel von 320 g, von Hand tariert, darin 503 g Hackfleisch. */
static void schuessel_mit_fleisch(void)
{
	beginnen();
	auflegen(320);
	tun(EINGABE_TARA, 0, NULL);
	auflegen(823);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 503});
	warten(0.5);
	PRUEFE_GLEICH(g.w.gramm, 0);
}

/* Legt auf und merkt, ob "Was ist das?" zwischendurch erscheint. */
static bool gefragt_beim_auflegen(double last)
{
	bool gefragt = false;
	g.last = last;
	for (int i = 0; i < 20; i++) {
		warten(0.1);
		gefragt |= sicht().seite == SEITE_AUFNAHME_WAS;
	}
	return gefragt;
}

static void schuessel_herunter(void)
{
	schuessel_mit_fleisch();
	/* Alles weg: −823 g werden null, nicht "Was ist das?". */
	auflegen(0);
	PRUEFE_GLEICH(g.w.gramm, 0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	/* Wird das Wiegen jetzt zurückgenommen, liegt hier nichts. */
	zeigen((bild_t){.tara_nr = 2, .tara_g = -503});
	warten(1.0);
	PRUEFE_GLEICH(g.w.gramm, 0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
	/* Aber in der Schüssel ist es wieder ohne Namen. */
	auflegen(823);
	PRUEFE_GLEICH(g.w.gramm, 503);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	/* Auf Wiegen bleibt eine negative Zahl stehen. */
	tun(EINGABE_KNOPF_LANG, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 2, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_WIEGEN);
	ablauf_eingabe(&g.a, EINGABE_TARA, 0, NULL);
	auflegen(0);
	PRUEFE_GLEICH(g.w.gramm, -823);
}

static void schuessel_kommt_zurueck(void)
{
	schuessel_mit_fleisch();
	auflegen(0);
	/* Umgerührt, zurückgestellt, 4 g am Löffel geblieben: keine Frage. */
	PRUEFE(!gefragt_beim_auflegen(819));
	PRUEFE_GLEICH(g.w.gramm, 0);
	PRUEFE_TEXT(meldung(), "");
	/* Danach wiegt sie weiter wie vorher. */
	auflegen(819 + 40);
	PRUEFE_GLEICH(g.w.gramm, 40);
	auflegen(819);
	/* Und noch einmal, jetzt 1 % einer schweren Schüssel daneben. */
	auflegen(3000);
	tun(EINGABE_TARA, 0, NULL);
	auflegen(0);
	PRUEFE(!gefragt_beim_auflegen(3025));
	PRUEFE_GLEICH(g.w.gramm, 0);
	/* Rückgängig gilt auch danach noch für das, was in der Schüssel ist. */
	schuessel_mit_fleisch();
	auflegen(0);
	auflegen(823);
	zeigen((bild_t){.tara_nr = 2, .tara_g = -503});
	warten(0.5);
	PRUEFE_GLEICH(g.w.gramm, 503);
}

static void schuessel_mit_mehr(void)
{
	schuessel_mit_fleisch();
	auflegen(0);
	/* Neben der Waage kamen 120 g dazu: Nur die sind neu. */
	auflegen(823 + 120);
	PRUEFE_GLEICH(g.w.gramm, 120);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	/* Noch nicht benannt und wieder heruntergenommen: Es bleiben 120 g. */
	auflegen(0);
	auflegen(823 + 120);
	PRUEFE_GLEICH(g.w.gramm, 120);
}

static void andere_schuessel(void)
{
	/* Eine leichtere kann alles sein: Die Waage fragt. */
	schuessel_mit_fleisch();
	auflegen(0);
	PRUEFE(gefragt_beim_auflegen(500));
	PRUEFE_GLEICH(g.w.gramm, 500);
	/* Von Hand tariert ist sie die neue; die alte ist vergessen. */
	tun(EINGABE_TARA, 0, NULL);
	auflegen(500 + 823);
	PRUEFE_GLEICH(g.w.gramm, 823);
	/* Ab jetzt gilt die Regel für die neue. */
	auflegen(500);
	auflegen(0);
	PRUEFE(!gefragt_beim_auflegen(500));
	PRUEFE_GLEICH(g.w.gramm, 0);
}

static void schuessel_in_zwei_schritten(void)
{
	/* Erst die Schüssel, dann das Sieb mit dem Rest dazu. */
	schuessel_mit_fleisch();
	auflegen(0);
	auflegen(600);
	PRUEFE_GLEICH(g.w.gramm, 600);
	auflegen(823);
	PRUEFE_GLEICH(g.w.gramm, 0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	/* Auch heruntergenommen in zwei Schritten: Es zählt, was zuletzt ging. */
	auflegen(320);
	PRUEFE_GLEICH(g.w.gramm, 0);
	auflegen(0);
	PRUEFE(!gefragt_beim_auflegen(320));
}

static void zutat_herausgenommen(void)
{
	/* 50 g mit dem Löffel heraus: neue Null, die Schüssel steht ja noch da. */
	schuessel_mit_fleisch();
	auflegen(773);
	PRUEFE_GLEICH(g.w.gramm, 0);
	/* 50 g von etwas anderem sind eine neue Zutat, nicht die Schüssel. */
	PRUEFE(gefragt_beim_auflegen(823));
	PRUEFE_GLEICH(g.w.gramm, 50);
	/* Ebenso, wenn alles von Hand tariert war. */
	beginnen();
	auflegen(823);
	tun(EINGABE_TARA, 0, NULL);
	auflegen(773);
	PRUEFE(gefragt_beim_auflegen(823));
	PRUEFE_GLEICH(g.w.gramm, 50);
	/* Neben der Waage geleert: Die leere Schüssel ist leichter, also fragt
	 * sie; der Rest dazu, und alles ist wie vorher. */
	schuessel_mit_fleisch();
	auflegen(0);
	auflegen(320);
	PRUEFE_GLEICH(g.w.gramm, 320);
	auflegen(823);
	PRUEFE_GLEICH(g.w.gramm, 0);
}

static void zutaten_ohne_schuessel(void)
{
	/* Direkt auf die Platte gelegt und wieder weg, wie Butter: Das nächste
	 * Stück ist eine neue Zutat, auch wenn es gleich viel wiegt. */
	beginnen();
	auflegen(200);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 200});
	warten(0.5);
	auflegen(0);
	PRUEFE(gefragt_beim_auflegen(202));
	PRUEFE_GLEICH(g.w.gramm, 202);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 2, .tara_g = 202});
	auflegen(0);
	auflegen(260);
	PRUEFE_GLEICH(g.w.gramm, 260);
	/* Dazwischen gewogen, während die Schüssel daneben steht: Sie wird
	 * trotzdem erkannt. */
	schuessel_mit_fleisch();
	auflegen(0);
	auflegen(90);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 2, .tara_g = 90});
	warten(0.5);
	auflegen(0);
	PRUEFE(!gefragt_beim_auflegen(823));
	PRUEFE_GLEICH(g.w.gramm, 0);
}

static void tara_wartet_auf_ruhe(void)
{
	beginnen();
	auflegen(503);
	/* Es wackelt noch, als der Stand kommt. */
	g.last = 507;
	warten(0.05);
	PRUEFE(!g.w.stabil);
	g.gewichte = 0;
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 503});
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	warten(2.0);
	PRUEFE_GLEICH(g.w.gramm, 0);
	/* Bis dahin geht kein Gewicht hinaus: Sonst läge es noch einmal da. */
	PRUEFE(g.gewichte > 0);
	for (int i = 0; i < g.gewichte; i++) PRUEFE_HOECHSTENS(abs(g.gewicht_g[i]), 2);
	/* Zurückgenommen, bevor es ruhig war: Die Null hat sich nie bewegt. */
	auflegen(607);
	g.last = 610;
	warten(0.05);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 2, .tara_g = 100});
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 3, .tara_g = -100});
	warten(1.5);
	PRUEFE_NAHE(g.w.gramm, 103, 1);
}

static void neues_gewicht_nach_dem_tarieren(void)
{
	/* Styr vergisst das Gewicht mit jeder Nummer. Auch wenn die Zahl
	 * dieselbe bleibt, muss sie noch einmal hin. */
	beginnen();
	auflegen(100);
	g.gewichte = 0;
	warten(0.5);
	PRUEFE_GLEICH(g.gewichte, 0);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 400}); /* andere Waage */
	warten(0.2);
	PRUEFE_GLEICH(g.gewichte, 1);
	PRUEFE_GLEICH(g.gewicht_g[0], 100);
}

static void gewicht_nennt_seine_nummer(void)
{
	/* Kommt eine alte Messung erst nach dem Nullstellen an, erkennt Styr es
	 * an der Nummer. */
	beginnen();
	g.gewichte = 0;
	auflegen(503);
	PRUEFE(g.gewichte > 0);
	for (int i = 0; i < g.gewichte; i++) PRUEFE_GLEICH(g.gewicht_nr[i], 0);
	/* Es wackelt noch, als die Nummer steigt: Erst was nach dem Tarieren
	 * gemessen ist, trägt die neue. */
	g.last = 507;
	warten(0.05);
	g.gewichte = 0;
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 503});
	warten(2.0);
	PRUEFE(g.gewichte > 0);
	for (int i = 0; i < g.gewichte; i++) {
		PRUEFE_GLEICH(g.gewicht_nr[i], 1);
		PRUEFE_HOECHSTENS(abs(g.gewicht_g[i]), 2);
	}
	/* Zurückgenommen steht das Gewicht unter der nächsten Nummer wieder da. */
	g.gewichte = 0;
	zeigen((bild_t){.tara_nr = 2, .tara_g = -503});
	warten(0.5);
	PRUEFE_GLEICH(g.gewichte, 1);
	PRUEFE_GLEICH(g.gewicht_nr[0], 2);
	PRUEFE_NAHE(g.gewicht_g[0], 503, 5);
}

/* --- Was ist das? ---------------------------------------------------------------------------- */

static void was_ist_das_ab_zwei_gramm(void)
{
	beginnen();
	auflegen(1);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
	auflegen(3);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	/* Dazuschütten lässt die Seite stehen, auch wenn es wackelt. */
	g.last = 50;
	warten(0.1);
	PRUEFE(!g.w.stabil);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	/* Wieder weg, bevor jemand gedrückt hat. */
	auflegen(0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
	/* Auch über der Uhr und über "Und jetzt?", nicht beim Durchsehen. */
	zeigen(UHR);
	auflegen(40);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	auflegen(0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	zeigen((bild_t){.ansicht = "durchsehen"});
	auflegen(40);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_DURCHSEHEN);
}

static void unruhig_gedrueckt_wartet(void)
{
	beginnen();
	auflegen(100);
	warten(0.5);
	g.last = 130;
	warten(0.05);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_TEXT(meldung(), "");
	PRUEFE(sicht().auf.wartet);
	warten(1.5);
	PRUEFE(enthaelt(meldung(), "\"g\":130,\"name\":\"Hackfleisch\""));
}

/* Drückt ms nach dem Wechsel, den der Stand b auslöst. */
static void zeigen_und_druecken(bild_t b, int ms, eingabe_t e, int wert)
{
	warten(1.0);
	zeigen(b);
	g.jetzt += (uint32_t)ms;
	g.a.jetzt_ms = g.jetzt;
	ablauf_eingabe(&g.a, e, wert, NULL);
}

#define ANDERS "\"Mehl\",\"Salz\",\"Hackfleisch\",\"K\xC3\xA4se\",\"Tomaten\""
#define GANZ_ANDERS "\"1\",\"2\",\"3\",\"4\",\"5\""

static void druck_nimmt_den_vorher_gezeigten_namen(void)
{
	/* Nach jeder Gewichtsmeldung schickt Styr neue Vorschläge. Wer in dem
	 * Moment drückt, hat noch die alten gelesen. */
	for (int ms = 0; ms <= 400; ms += 40) {
		bool alt = ms < 400;
		beginnen();
		auflegen(100);
		zeigen_und_druecken((bild_t){.vorschlaege = ANDERS}, ms, EINGABE_KNOPF, 0);
		PRUEFE(enthaelt(meldung(), alt ? "\"name\":\"Hackfleisch\"" : "\"name\":\"Mehl\""));
		antworten(409, NULL);
		/* Auch wenn er gar nicht mehr dabei ist, und für den Finger */
		zeigen((bild_t){0});
		zeigen_und_druecken((bild_t){.vorschlaege = GANZ_ANDERS}, ms, EINGABE_WEITER, 0);
		PRUEFE(enthaelt(meldung(), alt ? "\"name\":\"Hackfleisch\"" : "\"name\":\"1\""));
		antworten(409, NULL);
		zeigen((bild_t){0});
		zeigen_und_druecken((bild_t){.vorschlaege = GANZ_ANDERS}, ms, EINGABE_AUF_RECHTS, 0);
		PRUEFE(enthaelt(meldung(), alt ? "\"name\":\"Zucker\"" : "\"name\":\"3\""));
		antworten(409, NULL);
		/* Was geblieben ist, wirkt sofort. */
		zeigen((bild_t){0});
		zeigen_und_druecken((bild_t){.vorschlaege = ANDERS}, ms, EINGABE_AUF_ZURUECK, 0);
		PRUEFE(enthaelt(meldung(), "aufnahme_zurueck"));
		antworten(409, NULL);
		zeigen((bild_t){0});
		zeigen_und_druecken((bild_t){.vorschlaege = ANDERS}, ms, EINGABE_AUF_A, 0);
		PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_NAMEN);
		/* Ebenso in den übrigen Namen: Dort stand Tomaten an erster Stelle. */
		zeigen((bild_t){0});
		zeigen_und_druecken((bild_t){.vorschlaege = GANZ_ANDERS}, ms, EINGABE_ZEILE, 0);
		PRUEFE(enthaelt(meldung(), alt ? "\"name\":\"Tomaten\"" : "\"name\":\"4\""));
		antworten(409, NULL);
		PRUEFE_TEXT(sicht().hinweis, "Das ging nicht");
	}
	/* Zweimal schnell nacheinander neue: Es zählt, was vor 0,4 s dastand. */
	beginnen();
	auflegen(100);
	warten(1.0);
	zeigen((bild_t){.vorschlaege = ANDERS});
	warten(0.2);
	zeigen((bild_t){.vorschlaege = GANZ_ANDERS});
	warten(0.3);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"name\":\"Mehl\""));
}

static void wiegen_nennt_die_nummer_des_drucks(void)
{
	/* Bestätigen Telefon und Waage im selben Moment, erkennt Styr an
	 * tara_nr, dass das Gewicht schon eingetragen ist. */
	bild_t b = {.tara_nr = 6, .tara_g = 200};
	beginnen();
	zeigen(b);
	auflegen(503);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"tara_nr\":6,\"g\":503"));
	antworten(409, "{\"fehler\":\"Das ist schon eingetragen.\"}");
	PRUEFE_TEXT(sicht().hinweis, "Das ist schon eingetragen.");
	PRUEFE(!sicht().auf.wartet);
	zeigen((bild_t){.ansicht = "verb", .zutaten = HACK, .tara_nr = 7, .tara_g = 503});
	warten(0.2);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	PRUEFE_GLEICH(g.w.gramm, 0);

	/* Der Stand mit der neuen Nummer kommt an, eben bevor jemand drückt.
	 * Hier liegt 9 g mehr, die Seite bleibt stehen, und alles sieht gleich
	 * aus: Der Druck galt trotzdem der alten Nummer. */
	for (int ms = 0; ms <= 400; ms += 100) {
		beginnen();
		zeigen(b);
		auflegen(512);
		zeigen_und_druecken((bild_t){.tara_nr = 7, .tara_g = 503}, ms, EINGABE_KNOPF, 0);
		PRUEFE(enthaelt(meldung(), ms < 400 ? "\"tara_nr\":6," : "\"tara_nr\":7,"));
	}

	/* Auch über die Namen, getippt und ohne Namen */
	beginnen();
	zeigen(b);
	auflegen(100);
	tun(EINGABE_AUF_A, 0, NULL);
	tun(EINGABE_ZEILE, 3, NULL);
	PRUEFE(enthaelt(meldung(), "\"tara_nr\":6,\"g\":100}"));
	antworten(409, NULL);
	tun(EINGABE_ZEILE, 2, NULL);
	tun(EINGABE_TEXT, 0, "Zimt");
	PRUEFE(enthaelt(meldung(), "\"tara_nr\":6,\"g\":100,\"name\":\"Zimt\"}"));
	antworten(409, NULL);

	/* Gedrückt, solange es wackelt: Es zählt die Nummer von da, auch wenn
	 * danach noch jemand dreht. */
	beginnen();
	zeigen(b);
	auflegen(100);
	warten(0.5);
	g.last = 130;
	warten(0.05);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);
	warten(1.5);
	PRUEFE(enthaelt(meldung(), "\"tara_nr\":6,\"g\":130"));
	antworten(409, NULL);
	/* War jemand schneller, bevor es ruhig war, geht nichts hinaus, und
	 * die Waage sagt es. */
	g.last = 150;
	warten(0.05);
	ablauf_eingabe(&g.a, EINGABE_WEITER, 0, NULL);
	PRUEFE(sicht().auf.wartet);
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 7, .tara_g = 130});
	PRUEFE_TEXT(sicht().hinweis, "Das ist schon eingetragen.");
	warten(1.5);
	PRUEFE_TEXT(meldung(), "");
	/* Nur wiegen nennt sie. */
	tun(EINGABE_AUF_ZURUECK, 0, NULL);
	PRUEFE(!enthaelt(meldung(), "tara_nr"));

	/* Ein Styr ohne tara bekommt keine. */
	starten();
	warten(1.0);
	verbinden();
	zeigen_json("{\"nr\":1,\"aufnahme\":{\"id\":\"x\",\"ansicht\":\"wiegen\",\"nr\":1}}");
	auflegen(100);
	knopf();
	PRUEFE(enthaelt(meldung(), "aufnahme_wiegen"));
	PRUEFE(!enthaelt(meldung(), "tara_nr"));
}

static void druck_gilt_der_seite_davor(void)
{
	/* Die Uhr läuft, jemand drückt "Schritt fertig", da steht "Was ist
	 * das?" da. */
	beginnen();
	zeigen(UHR);
	warten(0.6);
	g.last = 80;
	while (sicht().seite != SEITE_AUFNAHME_WAS) warten(1.0 / TAKT);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_schritt_fertig\""));
	PRUEFE(enthaelt(meldung(), "\"schritt\":\"s-1\""));
	antworten(409, NULL);
	/* Umgekehrt: Das Telefon war schneller, und es liegt nichts mehr da. */
	bild_t b = UHR;
	b.ansicht = "verb";
	b.tara_nr = 1;
	b.tara_g = 80;
	warten(1.0);
	zeigen(b);
	warten(0.1);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_TEXT(sicht().hinweis, "Das ist nicht mehr da");
	/* Danach gilt er dem, was dasteht. */
	knopf();
	PRUEFE(enthaelt(meldung(), "aufnahme_verb"));
	antworten(409, NULL);
	/* Die Schüssel ist gerade weg. */
	auflegen(160);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	g.last = 80;
	while (sicht().seite == SEITE_AUFNAHME_WAS) warten(1.0 / TAKT);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_TEXT(sicht().hinweis, "Das ist nicht mehr da");
	/* Hat Styr das Verb schon vom Telefon, beginnt kein zweiter Schritt. */
	zeigen_und_druecken(UHR, 100, EINGABE_KNOPF, 0);
	PRUEFE_TEXT(meldung(), "");
	/* Beenden, während etwas dazukommt, ist kein Beenden. */
	zeigen((bild_t){.nr = 2, .tara_nr = 1, .tara_g = 80});
	warten(1.0);
	g.last = 200;
	while (sicht().seite != SEITE_AUFNAHME_WAS) warten(1.0 / TAKT);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_TEXT(sicht().hinweis, "Da liegt noch etwas");
}

static void doppelter_druck_zaehlt_einmal(void)
{
	/* Der erste hat die Seite gewechselt, der zweite kommt hinterher. */
	beginnen();
	zeigen((bild_t){.ansicht = "verb", .zutaten = HACK});
	knopf();
	PRUEFE(enthaelt(meldung(), "\"verb\":\"Anbraten\""));
	angenommen(UHR);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_TEXT(sicht().hinweis, "");
	/* Rückgängig steht noch da und geht zweimal. */
	tun(EINGABE_AUF_ZURUECK, 0, NULL);
	angenommen((bild_t){.ansicht = "verb", .zutaten = HACK});
	ablauf_eingabe(&g.a, EINGABE_AUF_ZURUECK, 0, NULL);
	PRUEFE(enthaelt(meldung(), "aufnahme_zurueck"));
	antworten(409, NULL);
	/* Eine Menge zweimal übernommen */
	zeigen(UHR);
	tun(EINGABE_AUF_LISTE, 0, NULL);
	tun(EINGABE_ZEILE, 0, NULL);
	tun(EINGABE_PLUS, 0, NULL);
	tun(EINGABE_WEITER, 0, NULL);
	angenommen(UHR);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	ablauf_eingabe(&g.a, EINGABE_WEITER, 0, NULL);
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_TEXT(sicht().hinweis, "");
}

static void druck_neben_dem_timer(void)
{
	/* Der Alarm geht los, während jemand einen Namen antippt: Der Name
	 * zählt, und der Alarm bleibt, bis ihn jemand meint. */
	beginnen();
	auflegen(100);
	warten(1.0);
	timer_stellen(&g.a.timer, 1);
	timer_start_pause(&g.a.timer, g.jetzt);
	while (sicht().seite != SEITE_TIMER_ALARM) warten(0.1);
	ablauf_eingabe(&g.a, EINGABE_WEITER, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"name\":\"Hackfleisch\""));
	PRUEFE_GLEICH(sicht().seite, SEITE_TIMER_ALARM);
	antworten(409, NULL);
	knopf();
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	/* Wer ihn abgestellt hat, kann gleich weitermachen. */
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"name\":\"Hackfleisch\""));
}

static void andere_namen(void)
{
	beginnen();
	auflegen(100);
	/* Die beiden nächsten stehen gleich da. */
	PRUEFE(sicht().auf.da & (1u << FOKUS_AUF_LINKS));
	tun(EINGABE_AUF_LINKS, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"name\":\"Mehl\""));
	antworten(409, "{\"fehler\":\"Geht nicht.\"}");
	/* Andere: die übrigen, dahinter Eingeben, Später, Schüssel, Zurück */
	tun(EINGABE_AUF_A, 0, NULL);
	sicht_t s = sicht();
	PRUEFE_GLEICH(s.seite, SEITE_AUFNAHME_NAMEN);
	PRUEFE_GLEICH(s.auf.namen, 2);
	PRUEFE_GLEICH(s.auf.zeilen, 3);
	PRUEFE_TEXT(s.auf.knopf, "Tomaten");
	tun(EINGABE_DREHEN, 1, NULL);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"name\":\"K\xC3\xA4se\""));
	antworten(409, NULL);
	/* Später nimmt sie ohne Namen. */
	tun(EINGABE_ZEILE, 3, NULL);
	PRUEFE(enthaelt(meldung(), "\"g\":100}"));
	antworten(409, NULL);
	/* Zurück mit dem Drehknopf */
	tun(EINGABE_DREHEN, 99, NULL);
	knopf();
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	/* Schüssel: Tara, keine Zutat */
	tun(EINGABE_AUF_A, 0, NULL);
	tun(EINGABE_ZEILE, 4, NULL);
	warten(0.2);
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_GLEICH(g.w.gramm, 0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
	/* Wird es heruntergenommen, geht die Auswahl zu. */
	auflegen(200);
	tun(EINGABE_AUF_A, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_NAMEN);
	auflegen(100);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
}

static void ohne_vorschlaege(void)
{
	beginnen();
	zeigen((bild_t){.vorschlaege = "\"\"", .verben = "\"\""});
	auflegen(100);
	PRUEFE_TEXT(sicht().auf.knopf, "Sp\xC3\xA4ter");
	PRUEFE(!(sicht().auf.da & (1u << FOKUS_AUF_LINKS)));
	tun(EINGABE_AUF_A, 0, NULL);
	PRUEFE_TEXT(sicht().auf.knopf, "Eingeben");
	ablauf_eingabe(&g.a, EINGABE_SCHLIESSEN, 0, NULL);
	auflegen(0);
	tun(EINGABE_AUF_A, 0, NULL); /* Verb */
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	PRUEFE_TEXT(sicht().auf.knopf, "Eingeben");
	knopf();
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_EINGEBEN);
}

/* --- Eingeben -------------------------------------------------------------------------------- */

static int suchen_kam(void)
{
	int n = 0;
	for (int i = 0; i < g.anzahl_befehle; i++) n += g.befehle[i] == BEFEHL_NAMEN_SUCHEN;
	return n;
}

static void name_tippen(void)
{
	beginnen();
	auflegen(250);
	tun(EINGABE_AUF_A, 0, NULL);
	tun(EINGABE_ZEILE, 2, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_EINGEBEN);
	g.anzahl_befehle = 0;
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "M");
	warten(0.05);
	PRUEFE_GLEICH(suchen_kam(), 1);
	PRUEFE_TEXT(g.a.auf.gesucht, "M");
	/* Weitergetippt, bevor die Antwort da ist: abbrechen, nur eine Suche
	 * zugleich, und die nächste frühestens 200 ms nach der vorigen. */
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "Mi");
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "Mil");
	warten(0.02);
	PRUEFE(befehl_kam(BEFEHL_NAMEN_ABBRECHEN));
	PRUEFE_GLEICH(suchen_kam(), 1);
	const char *alt = "{\"namen\":[\"Mehl\"],\"eigener\":\"M\"}";
	ablauf_namen_antwort(&g.a, true, "M", alt, strlen(alt));
	PRUEFE_GLEICH(sicht().auf.treffer->anzahl, 0); /* überholt */
	warten(0.05);
	PRUEFE_GLEICH(suchen_kam(), 1);
	warten(0.2);
	PRUEFE_GLEICH(suchen_kam(), 2);
	PRUEFE_TEXT(g.a.auf.gesucht, "Mil");
	const char *j = "{\"namen\":[\"Milch\",\"Buttermilch\"],\"eigener\":\"Mil\"}";
	ablauf_namen_antwort(&g.a, true, "Mil", j, strlen(j));
	PRUEFE_GLEICH(sicht().auf.treffer->anzahl, 2);
	/* Kommt ein Timer dazwischen, geht es danach in der Tastatur weiter; das
	 * Getippte hebt die Oberfläche auf (tastatur.c). */
	g.a.timer_alarm = true;
	warten(1.0);
	PRUEFE_GLEICH(sicht().seite, SEITE_TIMER_ALARM);
	ablauf_eingabe(&g.a, EINGABE_BERUEHRT, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_EINGEBEN);
	PRUEFE_GLEICH(sicht().auf.treffer->anzahl, 2);
	/* Schon heruntergenommen, während getippt wurde: Es zählt, was lag. */
	auflegen(0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_EINGEBEN);
	tun(EINGABE_ZEILE, 1, NULL);
	PRUEFE(enthaelt(meldung(), "\"g\":250,\"name\":\"Buttermilch\""));
	angenommen((bild_t){.ansicht = "verb", .tara_nr = 1, .tara_g = 250});
	PRUEFE(befehl_kam(BEFEHL_NAMEN_ENDE));
	PRUEFE_GLEICH(g.w.gramm, 0); /* nichts da: die Null bleibt */
}

static void suche_abgebrochen_ist_kein_fehler(void)
{
	beginnen();
	auflegen(250);
	tun(EINGABE_AUF_A, 0, NULL);
	tun(EINGABE_ZEILE, 2, NULL);
	g.anzahl_befehle = 0;
	/* "m", "mi" und wieder "m", bevor die erste Antwort da ist */
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "m");
	warten(0.05);
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "mi");
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "m");
	warten(0.05);
	ablauf_namen_antwort(&g.a, false, "m", NULL, 0);
	PRUEFE_TEXT(sicht().hinweis, "");
	warten(0.3);
	PRUEFE_GLEICH(suchen_kam(), 2);
	/* Kam sie trotz Abbruch noch durch, gilt sie. */
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "mi");
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "m");
	const char *j = "{\"namen\":[\"Mehl\"],\"eigener\":\"m\"}";
	ablauf_namen_antwort(&g.a, true, "m", j, strlen(j));
	PRUEFE_GLEICH(sicht().auf.treffer->anzahl, 1);
	/* Tastatur zu und wieder auf, dieselben Buchstaben: Die alte Suche ist
	 * abgebrochen, die neue kommt. */
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "z");
	warten(0.3);
	PRUEFE_GLEICH(suchen_kam(), 3);
	tun(EINGABE_SCHLIESSEN, 0, NULL);
	tun(EINGABE_ZEILE, 2, NULL);
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "z");
	ablauf_namen_antwort(&g.a, false, "z", NULL, 0);
	PRUEFE_TEXT(sicht().hinweis, "");
	warten(0.3);
	PRUEFE_GLEICH(suchen_kam(), 4);
}

static void eigener_name(void)
{
	beginnen();
	auflegen(250);
	tun(EINGABE_AUF_A, 0, NULL);
	tun(EINGABE_ZEILE, 2, NULL);
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "omas mix");
	warten(0.05);
	const char *j = "{\"namen\":[],\"eigener\":\"Omas mix\"}";
	ablauf_namen_antwort(&g.a, true, "omas mix", j, strlen(j));
	tun(EINGABE_TEXT, 0, "omas mix");
	PRUEFE(enthaelt(meldung(), "\"name\":\"Omas mix\""));
	antworten(409, NULL);
	/* Kennt Styr das Getippte, gilt seine Schreibweise. */
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "milch");
	warten(0.3);
	j = "{\"namen\":[\"Milch\",\"Buttermilch\"],\"eigener\":null}";
	ablauf_namen_antwort(&g.a, true, "milch", j, strlen(j));
	tun(EINGABE_TEXT, 0, "milch");
	PRUEFE(enthaelt(meldung(), "\"name\":\"Milch\""));
	antworten(409, NULL);
	/* Ohne Antwort der Suche gilt, was dasteht, und es wird gesagt. */
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "Zimt");
	warten(0.3);
	ablauf_namen_antwort(&g.a, false, "Zimt", NULL, 0);
	PRUEFE_TEXT(sicht().hinweis, "Styr antwortet nicht");
	tun(EINGABE_TEXT, 0, "Zimt");
	PRUEFE(enthaelt(meldung(), "\"name\":\"Zimt\""));
	antworten(409, NULL);
	/* Leer nimmt nichts, Abbrechen führt zu den Namen. */
	tun(EINGABE_TEXT, 0, "  ");
	PRUEFE_TEXT(meldung(), "");
	tun(EINGABE_SCHLIESSEN, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_NAMEN);
}

static void verb_tippen(void)
{
	beginnen();
	zeigen((bild_t){.ansicht = "verb", .zutaten = HACK});
	/* Drei Verben, dahinter Eingeben */
	PRUEFE_GLEICH(sicht().auf.verben, 3);
	tun(EINGABE_DREHEN, 3, NULL);
	PRUEFE_TEXT(sicht().auf.knopf, "Eingeben");
	knopf();
	g.anzahl_befehle = 0;
	ablauf_eingabe(&g.a, EINGABE_AUF_SUCHE, 0, "k\xC3\xB6");
	warten(0.5);
	PRUEFE_GLEICH(suchen_kam(), 0); /* Verben stehen im Stand */
	PRUEFE_TEXT(sicht().auf.treffer->treffer[0], "K\xC3\xB6" "cheln");
	tun(EINGABE_TEXT, 0, "Marinieren");
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_verb\""));
	PRUEFE(!enthaelt(meldung(), "schritt"));
	antworten(409, NULL);
	tun(EINGABE_SCHLIESSEN, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
}

/* --- Und jetzt?, Uhr, nebenbei ------------------------------------------------------------------ */

static void verben_blaettern(void)
{
	beginnen();
	zeigen((bild_t){.ansicht = "verb",
	                .verben = "\"1\",\"2\",\"3\",\"4\",\"5\",\"6\",\"7\",\"8\",\"9\",\"10\",\"11\",\"12\""});
	PRUEFE_GLEICH(sicht().auf.verben, 11); /* das zwölfte Feld ist Eingeben */
	tun(EINGABE_WISCHEN_OBEN, 0, NULL);
	PRUEFE_TEXT(sicht().auf.knopf, "7");
	tun(EINGABE_DREHEN, 5, NULL);
	PRUEFE_TEXT(sicht().auf.knopf, "Eingeben");
	/* Dahinter Rückgängig, Zutat dazu und das Menü */
	tun(EINGABE_DREHEN, 1, NULL);
	knopf();
	PRUEFE(enthaelt(meldung(), "aufnahme_zurueck"));
	antworten(409, NULL);
	tun(EINGABE_DREHEN, 1, NULL);
	knopf();
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_NAMEN);
	tun(EINGABE_SCHLIESSEN, 0, NULL);
	/* Ohne etwas zum Zurücknehmen überspringt Drehen es. */
	zeigen((bild_t){.ansicht = "verb", .ohne_zurueck = true});
	tun(EINGABE_DREHEN, 4, NULL);
	knopf();
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_NAMEN);
}

static void uhr_zaehlt_selbst(void)
{
	beginnen();
	bild_t b = UHR;
	b.nebenbei = "{\"id\":\"n-1\",\"verb\":\"K\xC3\xB6" "cheln\",\"gelaufen_ms\":2850000}";
	zeigen(b);
	uint32_t ab = g.jetzt;
	warten(10.0);
	PRUEFE_GLEICH(sicht().auf.gelaufen_ms, 492000 + (int)(g.jetzt - ab));
	PRUEFE_GLEICH(sicht().auf.nebenbei_ms[0], 2850000 + (int)(g.jetzt - ab));
	/* Steht der Schritt, steht die Zahl. */
	b.schritt = "{\"id\":\"s-1\",\"verb\":\"Ruhen\",\"laeuft\":false,\"gelaufen_ms\":5000,\"allein\":false}";
	zeigen(b);
	warten(3.0);
	PRUEFE_GLEICH(sicht().auf.gelaufen_ms, 5000);
}

static void nebenbei_fertig(void)
{
	beginnen();
	bild_t b = {.nr = 3, .nebenbei = "{\"id\":\"n-1\",\"verb\":\"K\xC3\xB6" "cheln\",\"gelaufen_ms\":1},"
	                                 "{\"id\":\"n-2\",\"verb\":\"Ruhen\",\"gelaufen_ms\":1}"};
	zeigen(b);
	tun(EINGABE_AUF_RECHTS, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_FRAGE);
	PRUEFE_TEXT(sicht().auf.frage, "Ruhen");
	/* Der Knopf steht vorn, einmal Drücken reicht. */
	knopf();
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_schritt_fertig\""));
	PRUEFE(enthaelt(meldung(), "\"schritt\":\"n-2\"}"));
	b.nebenbei = "{\"id\":\"n-1\",\"verb\":\"K\xC3\xB6" "cheln\",\"gelaufen_ms\":1}";
	angenommen(b);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
	/* Macht es jemand am Telefon fertig, erledigt sich die Frage. */
	tun(EINGABE_AUF_LINKS, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_FRAGE);
	b.nebenbei = NULL;
	zeigen(b);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
}

static void schritt_laeuft_allein(void)
{
	beginnen();
	zeigen(ALLEIN);
	/* Was jetzt gewogen wird, gehört zu einem neuen Schritt daneben. */
	auflegen(100);
	PRUEFE_GLEICH(sicht().auf.schritt_nr, 2);
	knopf();
	PRUEFE(!enthaelt(meldung(), "dazu"));
	antworten(409, NULL);
	auflegen(0);
	/* Zutat dazu hebt das auf, für genau eine. */
	tun(EINGABE_AUF_A, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_NAMEN);
	auflegen(50);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	PRUEFE_GLEICH(sicht().auf.schritt_nr, 1);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"dazu\":true"));
	bild_t b = ALLEIN;
	b.tara_nr = 1;
	b.tara_g = 50;
	angenommen(b);
	auflegen(100);
	PRUEFE_GLEICH(sicht().auf.schritt_nr, 2);
	auflegen(50);
	/* Weiter: "Und jetzt?", und der Schritt läuft weiter */
	tun(EINGABE_AUF_B, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	PRUEFE(sicht().auf.offen);
	PRUEFE_GLEICH(sicht().auf.schritt_nr, 2);
	tun(EINGABE_AUF_ZURUECK, 0, NULL);
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	/* Nachkochen: Es bleibt immer der Schritt des Rezepts. */
	b.art = "nachkochen";
	zeigen(b);
	PRUEFE_GLEICH(sicht().auf.schritt_nr, 1);
	PRUEFE(!(sicht().auf.da & (1u << FOKUS_AUF_B)));
}

/* --- Zutat, Zeit, Liste --------------------------------------------------------------------------- */

static void zutat_ohne_waage(void)
{
	beginnen();
	zeigen(UHR);
	tun(EINGABE_AUF_A, 0, NULL);
	tun(EINGABE_ZEILE, 3, NULL); /* Tomaten: Hier stehen alle Vorschläge */
	sicht_t s = sicht();
	PRUEFE_GLEICH(s.seite, SEITE_AUFNAHME_ZUTAT);
	PRUEFE_TEXT(s.auf.zutat, "Tomaten");
	PRUEFE(s.auf.zutat_neu && s.auf.menge < 0);
	PRUEFE_TEXT(s.auf.einheit, "EL");
	/* Drehen ändert die Menge, Drücken geht auf den Knopf. */
	tun(EINGABE_DREHEN, 3, NULL);
	PRUEFE_NAHE(sicht().auf.menge, 2, 0.01);
	knopf();
	PRUEFE_TEXT(meldung(), "");
	knopf();
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_zutat\""));
	PRUEFE(enthaelt(meldung(), "\"name\":\"Tomaten\",\"menge\":2,\"einheit\":\"EL\"}"));
	angenommen(UHR);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	/* "Salz", ohne zu drehen */
	tun(EINGABE_AUF_A, 0, NULL);
	tun(EINGABE_ZEILE, 0, NULL);
	tun(EINGABE_WEITER, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"name\":\"Hackfleisch\"}"));
}

static void zutat_berichtigen(void)
{
	beginnen();
	zeigen(UHR);
	tun(EINGABE_AUF_LISTE, 0, NULL);
	sicht_t s = sicht();
	PRUEFE_GLEICH(s.seite, SEITE_AUFNAHME_LISTE);
	PRUEFE_GLEICH(s.auf.zeilen, 4); /* zwei Zutaten, Verb, Zeit */
	knopf();
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_ZUTAT);
	/* Unverändert übernehmen meldet nichts und führt zur Liste zurück. */
	tun(EINGABE_WEITER, 0, NULL);
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_LISTE);
	knopf();
	tun(EINGABE_MINUS, 0, NULL);
	PRUEFE_NAHE(sicht().auf.menge, 500, 0.01);
	tun(EINGABE_WEITER, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_menge\""));
	PRUEFE(enthaelt(meldung(), "\"zutat\":\"z-1\",\"menge\":500,\"einheit\":\"g\"}"));
	antworten(409, "{\"fehler\":\"Diese Zutat gibt es nicht mehr.\"}");
	PRUEFE_TEXT(sicht().hinweis, "Diese Zutat gibt es nicht mehr.");
	PRUEFE(!sicht().auf.wartet);
	warten(3.1);
	PRUEFE_TEXT(sicht().hinweis, "");

	tun(EINGABE_AUF_EINHEIT, 0, NULL);
	PRUEFE_TEXT(sicht().auf.einheit, "ml");
	tun(EINGABE_AUF_LOESCHEN, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_loeschen\""));
	antworten(409, NULL);
	/* Anderer Name: alle Vorschläge, kein Später */
	tun(EINGABE_AUF_NAME, 0, NULL);
	PRUEFE_GLEICH(sicht().auf.namen, 5);
	PRUEFE_GLEICH(sicht().auf.zeilen, 1);
	tun(EINGABE_ZEILE, 1, NULL);
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_benennen\""));
	PRUEFE(enthaelt(meldung(), "\"zutat\":\"z-1\",\"name\":\"Mehl\"}"));
	antworten(409, NULL);
	/* Am Telefon gelöscht: Die Seite geht zu. */
	bild_t b = UHR;
	b.zutaten = OEL;
	zeigen(b);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
}

static void zeit_und_verb_berichtigen(void)
{
	beginnen();
	zeigen(UHR);
	tun(EINGABE_AUF_LISTE, 0, NULL);
	tun(EINGABE_ZEILE, 3, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_ZEIT);
	PRUEFE_GLEICH(sicht().auf.minuten, 8);
	tun(EINGABE_DREHEN, 2, NULL);
	knopf();
	knopf();
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_zeit\""));
	PRUEFE(enthaelt(meldung(), "\"schritt\":\"s-1\",\"sekunden\":600}"));
	antworten(409, NULL);
	tun(EINGABE_ZURUECKSETZEN, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"sekunden\":0"));
	antworten(409, NULL);
	tun(EINGABE_SCHLIESSEN, 0, NULL);
	/* Verb: dieselbe Auswahl, aber für diesen Schritt */
	tun(EINGABE_ZEILE, 2, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	tun(EINGABE_ZEILE, 1, NULL);
	PRUEFE(enthaelt(meldung(), "\"schritt\":\"s-1\",\"verb\":\"K\xC3\xB6" "cheln\"}"));
	antworten(409, NULL);
	tun(EINGABE_AUF_ZURUECK, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_LISTE);
	/* Schritt löschen fragt nach und steht auf Behalten. */
	tun(EINGABE_AUF_LOESCHEN, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_FRAGE);
	PRUEFE_TEXT(sicht().auf.frage, "Anbraten");
	knopf();
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_LISTE);
	tun(EINGABE_AUF_LOESCHEN, 0, NULL);
	tun(EINGABE_DREHEN, 1, NULL);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_loeschen\""));
	PRUEFE(enthaelt(meldung(), "\"schritt\":\"s-1\"}"));
}

/* --- Ein neuer Stand, während jemand auswählt ------------------------------------------------------ */

#define NEBEN(id, verb) "{\"id\":\"" id "\",\"verb\":\"" verb "\",\"gelaufen_ms\":1}"

static void liste_haelt_die_auswahl(void)
{
	bild_t b = UHR;
	b.nebenbei = NEBEN("n-1", "Ruhen");
	bild_t kurz = b;
	kurz.zutaten = HACK;
	/* zwei Zutaten, Verb, Zeit, Ruhen, dahinter Zurück und Löschen */
	beginnen();
	zeigen(b);
	tun(EINGABE_AUF_LISTE, 0, NULL);
	tun(EINGABE_DREHEN, 5, NULL);
	zeigen(kurz); /* am Telefon fällt eine weg */
	warten(0.5);
	PRUEFE_GLEICH(sicht().auswahl, 4);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	PRUEFE_TEXT(meldung(), "");
	/* Umgekehrt bleibt "Zeit" auch "Zeit", wenn eine dazukommt. */
	zeigen(kurz);
	tun(EINGABE_AUF_LISTE, 0, NULL);
	tun(EINGABE_DREHEN, 2, NULL);
	zeigen(b);
	knopf();
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_ZEIT);
	tun(EINGABE_SCHLIESSEN, 0, NULL);
	/* Die gewählte selbst ist weg: "Zurück", nicht die nächste. Wer sie
	 * in diesem Moment drückt, erfährt es, und ein Tipp auf die zweite
	 * Zeile meint nicht das Verb, das dort jetzt steht. */
	tun(EINGABE_DREHEN, 1, NULL);
	zeigen(kurz);
	PRUEFE_GLEICH(sicht().auswahl, 4);
	warten(0.1);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_LISTE);
	PRUEFE_TEXT(sicht().hinweis, "Das ist nicht mehr da");
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 1, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_LISTE);
	/* "Zeit" stand an vierter Stelle, jetzt an dritter. */
	zeigen(b);
	warten(1.0);
	zeigen(kurz);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 3, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_ZEIT);
}

static void verb_haelt_die_auswahl(void)
{
	bild_t b = {.ansicht = "verb", .zutaten = HACK};
	bild_t kurz = b, um = b;
	kurz.verben = "\"Anbraten\",\"Schneiden\"";
	um.verben = "\"Schneiden\",\"Anbraten\",\"Ruhen\",\"K\xC3\xB6" "cheln\"";
	beginnen();
	zeigen(b);
	/* Rückgängig: hinter den drei Verben und Eingeben */
	tun(EINGABE_DREHEN, 4, NULL);
	zeigen(kurz);
	knopf();
	PRUEFE(enthaelt(meldung(), "aufnahme_zurueck"));
	antworten(409, NULL);
	/* Köcheln bleibt Köcheln, auch wenn die Reihenfolge wechselt. */
	zeigen(b);
	tun(EINGABE_DREHEN, -9, NULL);
	tun(EINGABE_DREHEN, 1, NULL);
	zeigen(um);
	PRUEFE_TEXT(sicht().auf.knopf, "K\xC3\xB6" "cheln");
	/* Ganz vorn steht immer der beste Vorschlag. */
	tun(EINGABE_DREHEN, -9, NULL);
	zeigen(b);
	PRUEFE_TEXT(sicht().auf.knopf, "Anbraten");
	/* Von Hand geöffnet heißt dieselbe Stelle "Zurück". Geht die Seite zu
	 * und Styr zeigt sie selbst, beginnt sie vorn. */
	zeigen(UHR);
	bild_t allein = ALLEIN;
	zeigen(allein);
	tun(EINGABE_AUF_B, 0, NULL);
	tun(EINGABE_DREHEN, 4, NULL);
	zeigen(b);
	knopf();
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	PRUEFE_GLEICH(sicht().auswahl, 0);
	PRUEFE_TEXT(meldung(), "");
}

static void namen_und_fokus_halten_die_auswahl(void)
{
	beginnen();
	auflegen(100);
	/* "Zucker" steht als zweiter neben dem Knopf und rückt nach vorn. */
	tun(EINGABE_DREHEN, FOKUS_AUF_ANZAHL, NULL);
	while (sicht().fokus_knopf != FOKUS_AUF_RECHTS) tun(EINGABE_DREHEN, 1, NULL);
	zeigen((bild_t){.vorschlaege = "\"Hackfleisch\",\"Zucker\",\"Salz\",\"Tomaten\",\"K\xC3\xA4se\""});
	PRUEFE_GLEICH(sicht().fokus_knopf, FOKUS_AUF_LINKS);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"name\":\"Zucker\""));
	antworten(409, NULL);
	/* In den übrigen Namen genauso */
	zeigen((bild_t){0});
	tun(EINGABE_AUF_A, 0, NULL);
	tun(EINGABE_DREHEN, 1, NULL);
	PRUEFE_TEXT(sicht().auf.knopf, "K\xC3\xA4se");
	zeigen((bild_t){.vorschlaege = "\"1\",\"2\",\"3\",\"Salz\",\"Pfeffer\",\"K\xC3\xA4se\""});
	PRUEFE_TEXT(sicht().auf.knopf, "K\xC3\xA4se");
	/* Nebenbei: Der rechte Schritt wird fertig, der Fokus lag links. */
	auflegen(0);
	bild_t b = {.nr = 3, .nebenbei = NEBEN("n-1", "K\xC3\xB6" "cheln") "," NEBEN("n-2", "Ruhen")};
	zeigen(b);
	while (sicht().fokus_knopf != FOKUS_AUF_RECHTS) tun(EINGABE_DREHEN, 1, NULL);
	b.nebenbei = NEBEN("n-2", "Ruhen");
	zeigen(b);
	knopf();
	PRUEFE_TEXT(sicht().auf.frage, "Ruhen");
}

static void menue_haelt_die_auswahl(void)
{
	beginnen();
	zeigen(UHR);
	tun(EINGABE_KNOPF_LANG, 0, NULL);
	tun(EINGABE_DREHEN, 2, NULL); /* Beenden, Verwerfen, Wiegen */
	zeigen((bild_t){.ansicht = "durchsehen"}); /* ohne Beenden */
	knopf();
	PRUEFE_GLEICH(sicht().seite, SEITE_WIEGEN);
}

static void nachkochen(void)
{
	beginnen();
	zeigen((bild_t){.art = "nachkochen", .ansicht = "uhr", .titel = "Rag\xC3\xB9",
	                .schritt = "{\"id\":\"s-1\",\"verb\":\"Hackfleisch anbraten.\",\"text\":\"Hackfleisch anbraten.\",\"laeuft\":true,"
	                           "\"gelaufen_ms\":0,\"dauer_ms\":600000,\"allein\":false}",
	                .zutaten = "{\"id\":\"z-1\",\"name\":\"Hackfleisch\",\"menge\":503,\"einheit\":\"g\",\"gemessen\":true},"
	                           "{\"id\":\"z-3\",\"name\":\"Tomaten\",\"menge\":800,\"einheit\":\"g\",\"gemessen\":false}"});
	sicht_t s = sicht();
	PRUEFE_GLEICH(s.auf.a->dauer_ms, 600000);
	PRUEFE_TEXT(s.auf.naechste->name, "Tomaten");
	/* Unverändert übernehmen heißt hier: So viel kam hinein. */
	tun(EINGABE_AUF_LISTE, 0, NULL);
	PRUEFE_GLEICH(sicht().auf.zeilen, 3); /* kein Verb, das ist ein Satz */
	tun(EINGABE_ZEILE, 1, NULL);
	tun(EINGABE_WEITER, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"zutat\":\"z-3\",\"menge\":800,\"einheit\":\"g\"}"));
	zeigen((bild_t){.art = "nachkochen", .ansicht = "durchsehen", .titel = "Rag\xC3\xB9", .mehr = ",\"anders\":3"});
	antworten(200, NULL);
	warten(0.1);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERGLICHEN);
	PRUEFE_GLEICH(sicht().auf.a->anders, 3);
	/* Fertig führt nur zu Wiegen, ohne Meldung. */
	knopf();
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_GLEICH(sicht().seite, SEITE_WIEGEN);
}

/* --- Menü, Rückgängig, Durchsehen ----------------------------------------------------------------- */

static void menue_der_aufnahme(void)
{
	beginnen();
	zeigen(UHR);
	tun(EINGABE_KNOPF_LANG, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_MENUE);
	/* Verwerfen fragt nach und steht auf Behalten. */
	tun(EINGABE_DREHEN, 1, NULL);
	knopf();
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_FRAGE);
	knopf();
	PRUEFE_TEXT(meldung(), "");
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	tun(EINGABE_AUF_MENUE, 0, NULL);
	tun(EINGABE_ZEILE, 1, NULL);
	tun(EINGABE_DREHEN, 1, NULL);
	knopf();
	PRUEFE(enthaelt(meldung(), "aufnahme_verwerfen"));
	antworten(409, NULL);
	/* Wiegen: Die Aufnahme läuft weiter, ein Tipp führt zurück. */
	tun(EINGABE_KNOPF_LANG, 0, NULL);
	tun(EINGABE_ZEILE, 2, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_WIEGEN);
	PRUEFE(sicht().auf.a != NULL);
	zeigen(UHR); /* ein neuer Stand holt sie nicht hervor */
	PRUEFE_GLEICH(sicht().seite, SEITE_WIEGEN);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	/* Eine andere Aufnahme zeigt sich von selbst. */
	tun(EINGABE_KNOPF_LANG, 0, NULL);
	tun(EINGABE_ZEILE, 2, NULL);
	zeigen((bild_t){.id = "a-9"});
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
	/* Beendet gibt es kein Beenden mehr. */
	zeigen((bild_t){.id = "a-9", .ansicht = "durchsehen"});
	auf_menue_t m[AUF_MENUE_ANZAHL];
	PRUEFE_GLEICH(ablauf_auf_menue(&stand.aufnahme, m), 2);
}

static void rueckgaengig(void)
{
	beginnen();
	PRUEFE(!(sicht().auf.da & (1u << FOKUS_AUF_ZURUECK)));
	tun(EINGABE_AUF_ZURUECK, 0, NULL);
	PRUEFE_TEXT(meldung(), "");
	zeigen(UHR);
	/* Links vom Knopf herum ist es das zweite: Zutat dazu, Rückgängig */
	tun(EINGABE_DREHEN, -2, NULL);
	PRUEFE_GLEICH(sicht().fokus_knopf, FOKUS_AUF_ZURUECK);
	knopf();
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_zurueck\""));
	/* Genau lassen */
	angenommen((bild_t){.ansicht = "durchsehen"});
	tun(EINGABE_AUF_A, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"runden\":false"));
}

static void leere_aufnahme_beenden(void)
{
	/* Nichts aufgenommen: Zum Durchsehen gäbe es nichts. */
	beginnen();
	knopf();
	PRUEFE(enthaelt(meldung(), "aufnahme_verwerfen"));
	PRUEFE(enthaelt(meldung(), "\"nur_leer\":true"));
	/* Am Telefon war jemand schneller: Es bleibt bei der Aufnahme. */
	antworten(409, "{\"fehler\":\"Inzwischen ist etwas eingetragen.\"}");
	PRUEFE_TEXT(sicht().hinweis, "Inzwischen ist etwas eingetragen.");
	zeigen((bild_t){.zutaten = HACK});
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
	/* Mit Rückfrage verworfen gilt es immer. */
	tun(EINGABE_KNOPF_LANG, 0, NULL);
	tun(EINGABE_ZEILE, 1, NULL);
	tun(EINGABE_WEITER, 0, NULL);
	PRUEFE(enthaelt(meldung(), "aufnahme_verwerfen"));
	PRUEFE(!enthaelt(meldung(), "nur_leer"));
}

/* --- Netz ------------------------------------------------------------------------------------------- */

static void wiederholen_mit_derselben_id(void)
{
	beginnen();
	zeigen(UHR);
	knopf();
	char erste[MELDUNG_MAX];
	snprintf(erste, sizeof(erste), "%s", meldung());
	antworten(0, NULL);
	/* Solange die Antwort fehlt, löst kein zweiter Druck etwas aus. */
	knopf();
	PRUEFE_GLEICH(g.p.anzahl, 1);
	warten(1.1);
	PRUEFE_TEXT(meldung(), erste);
	antworten(500, NULL);
	warten(1.1);
	PRUEFE_TEXT(meldung(), erste);
	antworten(0, NULL);
	warten(1.1);
	antworten(0, NULL);
	PRUEFE_TEXT(sicht().hinweis, "Styr antwortet nicht");
	PRUEFE(!sicht().auf.wartet);
	/* 409 wird nicht wiederholt, der Text steht 3 s im Kopf. */
	g.p.antwortet_nicht = false;
	knopf();
	antworten(409, "{\"fehler\":\"Diese Aufnahme l\xC3\xA4uft nicht mehr.\"}");
	PRUEFE_GLEICH(g.p.anzahl, 0);
	PRUEFE_TEXT(sicht().hinweis, "Diese Aufnahme l\xC3\xA4uft nicht mehr.");
}

static void antwort_ohne_neuen_stand(void)
{
	/* Eine Handlung, die nichts ändert, gibt die Seite trotzdem frei. */
	beginnen();
	zeigen(UHR);
	knopf();
	antworten(200, NULL);
	PRUEFE(sicht().auf.wartet);
	warten(1.7);
	PRUEFE(!sicht().auf.wartet);
	/* Der Stand vor der Antwort zählt auch. */
	knopf();
	zeigen((bild_t){.nr = 2});
	PRUEFE(!sicht().auf.wartet);
	antworten(200, NULL);
	PRUEFE(!g.a.auf.wartet);
}

static void fremder_stand_ist_keine_antwort(void)
{
	beginnen();
	auflegen(503);
	knopf();
	/* Styr hat 503 g genommen (Stand nr + 1). Vorher kommt noch einer, weil
	 * am Telefon jemand den Titel ändert. */
	uint32_t meiner = nr + 1;
	antworten_nr(meiner);
	zeigen((bild_t){.titel = "Rag\xC3\xB9"});
	PRUEFE(sicht().auf.wartet);
	warten(3.0);
	knopf();
	PRUEFE_GLEICH(g.p.anzahl, 0); /* nicht noch einmal 503 g */
	zeigen((bild_t){.titel = "Rag\xC3\xB9", .ansicht = "verb", .zutaten = HACK, .tara_nr = 1, .tara_g = 503});
	PRUEFE_GLEICH(nr, meiner + 1);
	PRUEFE(!g.a.auf.wartet);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	/* Der fremde kommt vor der Antwort. */
	knopf();
	meiner = nr + 1;
	zeigen((bild_t){.ansicht = "verb", .zutaten = HACK, .tara_nr = 1, .tara_g = 503});
	antworten_nr(meiner);
	PRUEFE(g.a.auf.wartet);
	zeigen(UHR);
	PRUEFE(!g.a.auf.wartet);
	/* Hat sich nichts geändert, nennt Styr den Stand, der schon da ist. */
	knopf();
	antworten_nr(nr - 1);
	PRUEFE(!g.a.auf.wartet);
	/* Bleibt der Stand aus, ist die Seite irgendwann wieder frei. */
	knopf();
	antworten_nr(nr + 5);
	warten(9.0);
	PRUEFE(!g.a.auf.wartet);
	/* Styr startet neu und zählt von vorn: Der erste Stand danach zählt. */
	knopf();
	antworten_nr(nr + 5);
	ablauf_kanal(&g.a, false);
	ablauf_kanal(&g.a, true);
	PRUEFE(g.a.auf.wartet);
	nr = 1;
	zeigen(UHR);
	PRUEFE(!g.a.auf.wartet);
	/* Dasselbe, und die Antwort kommt schon vom neuen Styr: Der hohe alte
	 * Stand zählt nicht. */
	nr = 500;
	zeigen(UHR);
	warten(0.5);
	while (meldung()[0]) antworten(200, NULL); /* "zustand" */
	knopf();
	ablauf_kanal(&g.a, false);
	ablauf_kanal(&g.a, true);
	nr = 1;
	antworten_nr(2);
	PRUEFE(g.a.auf.wartet);
	zeigen(UHR);
	zeigen(UHR);
	PRUEFE(!g.a.auf.wartet);
}

static void aufgegebene_meldung_kommt_nicht_nach(void)
{
	beginnen();
	auflegen(503);
	knopf();
	char erste[MELDUNG_ID_LAENGE + 1];
	snprintf(erste, sizeof(erste), "%s", g.p.e[g.p.kopf].id);
	/* Styr hängt, und die Meldung ist noch unterwegs. */
	warten(26.0);
	PRUEFE_TEXT(sicht().hinweis, "Styr antwortet nicht");
	for (int i = 0; i < g.p.anzahl; i++)
		PRUEFE(!enthaelt(g.p.e[(g.p.kopf + i) % POST_PLAETZE].koerper, "aufnahme_wiegen"));
	knopf();
	int anzahl = g.p.anzahl, wiegen = 0;
	for (int i = 0; i < anzahl; i++) wiegen += enthaelt(g.p.e[(g.p.kopf + i) % POST_PLAETZE].koerper, "aufnahme_wiegen");
	PRUEFE_GLEICH(wiegen, 1);
	/* Die späte Antwort auf die erste gilt nicht der zweiten. */
	ablauf_meldung_antwort(&g.a, erste, 200, "{\"nr\":1}", 8);
	PRUEFE_GLEICH(g.p.anzahl, anzahl);
	PRUEFE(g.a.auf.wartet);
	ablauf_meldung_antwort(&g.a, erste, 0, NULL, 0);
	PRUEFE_GLEICH(g.p.e[g.p.kopf].versuche, 0);
}

static void abriss_und_wieder_da(void)
{
	beginnen();
	auflegen(100);
	zeigen((bild_t){.ansicht = "uhr", .schritt = SCHRITT("s-1", "Anbraten", "false", 1000), .tara_nr = 1, .tara_g = 100});
	warten(0.5);
	ablauf_kanal(&g.a, false);
	warten(20.0);
	/* Die Uhr läuft weiter; wer etwas will, erfährt, warum es nicht geht. */
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	PRUEFE_NAHE(sicht().auf.gelaufen_ms, 21500, 200);
	knopf();
	PRUEFE_GLEICH(g.p.anzahl, 0);
	PRUEFE_TEXT(sicht().hinweis, "Styr antwortet nicht");
	/* Nach einer Minute bleibt die Küchenwaage. */
	warten(41.0);
	PRUEFE_GLEICH(sicht().seite, SEITE_WIEGEN);
	/* Wieder da: Inzwischen hat das Telefon 40 g genommen, die hier liegen. */
	auflegen(140);
	PRUEFE_GLEICH(g.w.gramm, 40);
	verbinden();
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 2, .tara_g = 40});
	warten(0.2);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
	PRUEFE_GLEICH(g.w.gramm, 0);
	/* Und beim nächsten Mal mehr als eine: nichts tun. */
	ablauf_kanal(&g.a, false);
	warten(1.0);
	auflegen(200);
	verbinden();
	zeigen((bild_t){.ansicht = "verb", .tara_nr = 4, .tara_g = 60});
	warten(0.2);
	PRUEFE_GLEICH(g.w.gramm, 60);
}

static void altes_styr_ohne_das_feld(void)
{
	starten();
	warten(1.0);
	verbinden();
	ohne_aufnahme();
	/* Beginnen lehnt es ab, und die Waage sagt es. */
	ablauf_eingabe(&g.a, EINGABE_WERKZEUGE, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, WERKZEUG_AUFNEHMEN, NULL);
	antworten(400, "{\"fehler\":\"Diese Meldung kennt Styr nicht.\"}");
	PRUEFE_GLEICH(sicht().seite, SEITE_WERKZEUGE);
	PRUEFE_TEXT(sicht().hinweis, "Diese Meldung kennt Styr nicht.");
	PRUEFE(!sicht().aufnehmen_startet);
	/* Ohne Verbindung sagt auch das Kürzel, warum nichts geschieht. */
	ablauf_eingabe(&g.a, EINGABE_SCHLIESSEN, 0, NULL);
	ablauf_kanal(&g.a, false);
	ablauf_eingabe(&g.a, EINGABE_AKTION, AKTION_AUFNEHMEN, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_WERKZEUGE);
	PRUEFE_TEXT(sicht().hinweis, "Styr antwortet nicht");
	PRUEFE_GLEICH(g.p.anzahl, 0);
}

/* --- Vorrang, Schlafen, Aktualisieren ------------------------------------------------------------------ */

#define KOCHEN "\"kochen\":{\"rezept\":{\"id\":\"r-1\",\"titel\":\"Teig\"},\"seite\":%d,\"seiten\":9,\"text\":\"Mehl.\"," \
               "\"wiegen\":[{\"id\":\"z\",\"name\":\"Mehl\",\"ziel_g\":500,\"erledigt\":false}],\"timer\":[]}"
#define VORRAT "\"vorrat\":{\"auftrag\":\"v-1\",\"name\":\"Mehl\",\"bisher_g\":1000,\"rest_ms\":110000}"
#define AUFN "\"aufnahme\":{\"id\":\"a-1\",\"ansicht\":\"wiegen\",\"nr\":1,\"tara\":{\"nr\":0,\"g\":0}}"

static void mit(const char *fmt, int seite)
{
	char t[1024], v[1024];
	snprintf(v, sizeof(v), "{\"nr\":%u,%s}", (unsigned)nr++, fmt);
	snprintf(t, sizeof(t), v, seite);
	zeigen_json(t);
}

static void vorrang(void)
{
	starten();
	g.last = 200;
	warten(1.5);
	verbinden();
	mit(KOCHEN "," AUFN, 1);
	warten(1.0);
	/* Die Aufnahme geht vor, und das Kochen tariert nicht dazwischen. */
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	mit(KOCHEN "," AUFN, 2);
	warten(1.0);
	PRUEFE_GLEICH(g.w.gramm, 200);
	PRUEFE(!sicht().kochen_aktiv);
	/* Der Vorratsauftrag geht beiden vor, danach geht es weiter. */
	mit(KOCHEN "," VORRAT "," AUFN, 2);
	PRUEFE_GLEICH(sicht().seite, SEITE_VORRAT);
	mit(KOCHEN "," AUFN, 2);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	/* Auch mit "Wiegen" kommt der Kochschritt nicht dazwischen. */
	tun(EINGABE_KNOPF_LANG, 0, NULL);
	tun(EINGABE_ZEILE, 2, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_WIEGEN);
	/* Zu Ende: der Kochschritt, neu mit Tara. */
	mit(KOCHEN, 2);
	warten(0.2);
	PRUEFE_GLEICH(sicht().seite, SEITE_KOCHEN_ZIEL);
	PRUEFE_GLEICH(g.w.gramm, 0);
}

static void gewicht_ohne_aufnahme_ohne_nummer(void)
{
	/* Die Aufnahme endet, während daneben gekocht wird: Ab da fehlt die
	 * Nummer, auch in einer Meldung, die schon bereitlag. */
	starten();
	g.last = 200;
	warten(1.5);
	verbinden();
	mit(KOCHEN "," AUFN, 1);
	warten(1.0);
	g.gewichte = 0;
	snprintf(g.a.gewicht, sizeof(g.a.gewicht), "{\"art\":\"gewicht\",\"g\":200,\"tara_nr\":0}");
	g.a.gewicht_laenge = strlen(g.a.gewicht);
	mit(KOCHEN, 1);
	warten(1.0);
	PRUEFE(g.gewichte > 0);
	for (int i = 0; i < g.gewichte; i++) PRUEFE_GLEICH(g.gewicht_nr[i], -1);

	/* Endet sie, bevor die Tara ruhig war, meldet die Waage trotzdem
	 * weiter. */
	mit(KOCHEN "," AUFN, 1);
	auflegen(300);
	int32_t gramm = g.w.gramm;
	g.last = 304;
	warten(0.05);
	PRUEFE(!g.w.stabil);
	char t[300];
	snprintf(t, sizeof(t), KOCHEN ",\"aufnahme\":{\"id\":\"a-1\",\"ansicht\":\"verb\",\"nr\":1,\"tara\":{\"nr\":1,\"g\":%d}}", 1, (int)gramm);
	char v[340];
	snprintf(v, sizeof(v), "{\"nr\":%u,%s}", (unsigned)nr++, t);
	zeigen_json(v);
	PRUEFE(g.a.auf.tara.wartet);
	mit(KOCHEN, 1);
	g.gewichte = 0;
	warten(2.0);
	auflegen(450);
	PRUEFE(g.gewichte > 0);
}

static void menues_bleiben_offen(void)
{
	/* Wer gerade etwas einstellt, wird nicht unterbrochen. */
	starten();
	warten(1.0);
	verbinden();
	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	zeigen((bild_t){0});
	PRUEFE_GLEICH(sicht().seite, SEITE_EINSTELLUNGEN);
	ablauf_eingabe(&g.a, EINGABE_SCHLIESSEN, 0, NULL);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_BEREIT);
}

static void kein_aktualisieren(void)
{
	beginnen();
	/* Eine neue Fassung wartet, auch wenn sie bestätigt ist. */
	snprintf(g.a.ota_angebot, sizeof(g.a.ota_angebot), "1.0.9");
	g.a.ota_gewuenscht = true;
	PRUEFE(!ablauf_aktualisieren_erlaubt(&g.a));
	ohne_aufnahme();
	snprintf(g.a.ota_angebot, sizeof(g.a.ota_angebot), "1.0.9");
	g.a.ota_gewuenscht = true;
	warten(0.1);
	PRUEFE(g.a.ota_laeuft);
	/* Fängt jemand an aufzunehmen, bricht das Laden ab. */
	g.anzahl_befehle = 0;
	zeigen((bild_t){0});
	warten(0.1);
	PRUEFE(!g.a.ota_laeuft);
	PRUEFE(befehl_kam(BEFEHL_AKTUALISIEREN_ABBRECHEN));
	/* Auch nachts im Schlaf weckt die neue Fassung dann nicht. */
	warten(21 * 60.0);
	PRUEFE(g.a.schlaeft);
	ablauf_uhr(&g.a, 1766455200 + 3600); /* 3 Uhr */
	snprintf(g.a.ota_angebot, sizeof(g.a.ota_angebot), "1.0.9");
	warten(1.0);
	PRUEFE(g.a.schlaeft && !g.a.nachts_wach);
}

/* Schläft mit der Uhr auf 8:12, der Schüssel auf der Platte und einem Namen
 * halb getippt ein. */
static uint32_t einschlafen(void)
{
	schuessel_mit_fleisch();
	bild_t b = UHR;
	b.tara_nr = 1;
	b.tara_g = 503;
	zeigen(b);
	uint32_t ab = g.jetzt;
	tun(EINGABE_AUF_A, 0, NULL);
	warten(19 * 60.0);
	PRUEFE(!g.a.schlaeft);
	warten(2 * 60.0);
	PRUEFE(g.a.schlaeft);
	ablauf_kanal(&g.a, false); /* WLAN aus */
	return ab;
}

static void schlaeft_ohne_netzteil(void)
{
	uint32_t ab = einschlafen();
	/* Zwei Stunden, die Schüssel kriecht um 4 g. */
	g.last += 4;
	warten(2 * 3600 / TAKT); /* im Schlaf ist ein Schritt eine Sekunde */
	PRUEFE(g.a.schlaeft);
	PRUEFE(ablauf_beruehrung_weckt(&g.a));
	g.a.jetzt_ms = g.jetzt;
	ablauf_eingabe(&g.a, EINGABE_BERUEHRT, 0, NULL);
	PRUEFE(!g.a.schlaeft);
	/* Gleich die Uhr, richtig weitergezählt, ohne auf Styr zu warten. */
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	PRUEFE_GLEICH(sicht().auf.gelaufen_ms, 492000 + (int)(g.jetzt - ab));
	bool gefragt = false;
	for (int i = 0; i < 50; i++) {
		warten(0.1);
		gefragt |= sicht().seite != SEITE_AUFNAHME_UHR;
	}
	PRUEFE(!gefragt);
	PRUEFE_GLEICH(g.w.gramm, 0);
	/* Derselbe Stand vom Server ändert daran nichts. */
	verbinden();
	bild_t b = UHR;
	b.tara_nr = 1;
	b.tara_g = 503;
	zeigen(b);
	warten(1.0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	/* Rückgängig gilt noch, die Null ist nur mitgewandert. */
	zeigen((bild_t){.tara_nr = 2, .tara_g = -503});
	warten(0.5);
	PRUEFE_GLEICH(g.w.gramm, 503);
}

static void last_weckt_und_ist_eine_zutat(void)
{
	einschlafen();
	g.last += 30;
	warten(0.1);
	PRUEFE(!g.a.schlaeft);
	warten(2.0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	PRUEFE_GLEICH(g.w.gramm, 30);
	/* Die Schüssel herunterzunehmen weckt auch, und sie kommt still zurück. */
	einschlafen();
	g.last = 0;
	warten(2.0);
	PRUEFE(!g.a.schlaeft);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
	PRUEFE_GLEICH(g.w.gramm, 0);
	PRUEFE(!gefragt_beim_auflegen(823));
}

static void am_kabel_ausgeschaltet(void)
{
	schuessel_mit_fleisch();
	ablauf_zustand(&g.a, 80, true, true, false, -60);
	/* 4 g Salz liegen da, noch ohne Namen. Aus am Kabel ist ein Schlaf. */
	auflegen(827);
	PRUEFE_GLEICH(g.w.gramm, 4);
	ablauf_eingabe(&g.a, EINGABE_KNOPF_AUS, 0, NULL);
	warten(5.0);
	PRUEFE(g.a.am_kabel);
	warten(1.0);
	g.a.jetzt_ms = g.jetzt;
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	warten(2.0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_WAS);
	PRUEFE_GLEICH(g.w.gramm, 4);
	/* Im Schlaf kriecht sie um 3 g, dann schaltet jemand sie noch einmal
	 * aus und wieder ein: Das ist auch dann keine Zutat. */
	auflegen(823);
	ablauf_zustand(&g.a, 80, false, false, false, -60);
	warten(21 * 60.0);
	PRUEFE(g.a.schlaeft);
	g.last += 3;
	warten(1.0);
	ablauf_zustand(&g.a, 80, true, true, false, -60);
	g.a.jetzt_ms = g.jetzt;
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_KNOPF_AUS, 0, NULL);
	warten(5.0);
	PRUEFE(g.a.am_kabel);
	warten(1.0);
	g.a.jetzt_ms = g.jetzt;
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	warten(2.0);
	PRUEFE_GLEICH(g.w.gramm, 0);
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_VERB);
}

static void am_netzteil_wach(void)
{
	beginnen();
	ablauf_zustand(&g.a, 80, true, true, false, -60);
	warten(40 * 60.0);
	PRUEFE(!g.a.schlaeft);
	/* Abgezogen: 20 Minuten ab da. Ein neuer Stand vom Telefon zählt als
	 * Handgriff. */
	ablauf_zustand(&g.a, 80, false, false, false, -60);
	warten(15 * 60.0);
	zeigen(UHR);
	warten(15 * 60.0);
	PRUEFE(!g.a.schlaeft);
	warten(6 * 60.0);
	PRUEFE(g.a.schlaeft);
	/* Ohne Aufnahme weckt der Finger nicht. */
	g.a.stand.aufnahme_da = false;
	PRUEFE(!ablauf_beruehrung_weckt(&g.a));
}

static void gewicht_nur_wenn_jemand_zuhoert(void)
{
	starten();
	warten(1.0);
	verbinden();
	ohne_aufnahme();
	g.gewichte = 0;
	auflegen(300);
	PRUEFE_GLEICH(g.gewichte, 0);
	zeigen((bild_t){0});
	warten(0.5);
	PRUEFE_GLEICH(g.gewichte, 1);
	PRUEFE_GLEICH(g.gewicht_g[0], 300);
	PRUEFE(g.gewicht_stabil[0]);
}

static void beginnen_aus_entdecken(void)
{
	starten();
	warten(1.0);
	verbinden();
	ablauf_eingabe(&g.a, EINGABE_ENTDECKEN, 0, NULL);
	const char *l = "{\"gesamt\":1,\"rezepte\":[{\"id\":\"r-7\",\"titel\":\"Rag\xC3\xB9\"}]}";
	ablauf_rezepte_antwort(&g.a, true, 0, l, strlen(l));
	tun(EINGABE_WEITER, 0, NULL);
	const char *r = "{\"id\":\"r-7\",\"titel\":\"Rag\xC3\xB9\",\"zutaten\":[],\"schritte\":[{\"text\":\"Kochen.\"}]}";
	ablauf_rezept_antwort(&g.a, true, "r-7", r, strlen(r));
	PRUEFE_GLEICH(sicht().seite, SEITE_ENTDECKEN_REZEPT);
	/* Neben Kochen: eine Rastung weiter */
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(enthaelt(meldung(), "\"art\":\"aufnahme_beginnen\""));
	PRUEFE(enthaelt(meldung(), "\"rezept\":\"r-7\"}"));
	PRUEFE(!enthaelt(meldung(), "\"aufnahme\":"));
	angenommen((bild_t){.art = "nachkochen", .ansicht = "uhr", .schritt = SCHRITT("s-1", "Kochen.", "false", 0)});
	PRUEFE_GLEICH(sicht().seite, SEITE_AUFNAHME_UHR);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	LAUF(feld_aus_der_schnittstelle);
	LAUF(unbekanntes_ist_harmlos);
	LAUF(groesster_stand);
	LAUF(meldungen_wie_in_der_schnittstelle);
	LAUF(mengen_und_einheiten);
	LAUF(namen_suchen);
	LAUF(ein_rezept_von_anfang_bis_ende);
	LAUF(tara_folgt_der_nummer);
	LAUF(sprung_bricht_wartende_tara_ab);
	LAUF(erster_stand_tariert_nicht);
	LAUF(zuruecknehmen_schiebt_die_null);
	LAUF(zuruecknehmen_nur_mit_eigener_null);
	LAUF(zwei_waagen);
	LAUF(schuessel_herunter);
	LAUF(schuessel_kommt_zurueck);
	LAUF(schuessel_mit_mehr);
	LAUF(andere_schuessel);
	LAUF(schuessel_in_zwei_schritten);
	LAUF(zutat_herausgenommen);
	LAUF(zutaten_ohne_schuessel);
	LAUF(tara_wartet_auf_ruhe);
	LAUF(neues_gewicht_nach_dem_tarieren);
	LAUF(gewicht_nennt_seine_nummer);
	LAUF(gewicht_ohne_aufnahme_ohne_nummer);
	LAUF(was_ist_das_ab_zwei_gramm);
	LAUF(unruhig_gedrueckt_wartet);
	LAUF(druck_nimmt_den_vorher_gezeigten_namen);
	LAUF(wiegen_nennt_die_nummer_des_drucks);
	LAUF(druck_gilt_der_seite_davor);
	LAUF(doppelter_druck_zaehlt_einmal);
	LAUF(druck_neben_dem_timer);
	LAUF(andere_namen);
	LAUF(ohne_vorschlaege);
	LAUF(name_tippen);
	LAUF(suche_abgebrochen_ist_kein_fehler);
	LAUF(eigener_name);
	LAUF(verb_tippen);
	LAUF(verben_blaettern);
	LAUF(uhr_zaehlt_selbst);
	LAUF(nebenbei_fertig);
	LAUF(schritt_laeuft_allein);
	LAUF(zutat_ohne_waage);
	LAUF(zutat_berichtigen);
	LAUF(zeit_und_verb_berichtigen);
	LAUF(liste_haelt_die_auswahl);
	LAUF(verb_haelt_die_auswahl);
	LAUF(namen_und_fokus_halten_die_auswahl);
	LAUF(menue_haelt_die_auswahl);
	LAUF(nachkochen);
	LAUF(menue_der_aufnahme);
	LAUF(rueckgaengig);
	LAUF(leere_aufnahme_beenden);
	LAUF(wiederholen_mit_derselben_id);
	LAUF(antwort_ohne_neuen_stand);
	LAUF(fremder_stand_ist_keine_antwort);
	LAUF(aufgegebene_meldung_kommt_nicht_nach);
	LAUF(abriss_und_wieder_da);
	LAUF(altes_styr_ohne_das_feld);
	LAUF(vorrang);
	LAUF(menues_bleiben_offen);
	LAUF(kein_aktualisieren);
	LAUF(schlaeft_ohne_netzteil);
	LAUF(last_weckt_und_ist_eine_zutat);
	LAUF(am_kabel_ausgeschaltet);
	LAUF(am_netzteil_wach);
	LAUF(gewicht_nur_wenn_jemand_zuhoert);
	LAUF(beginnen_aus_entdecken);
	return pruef_ende("test_aufnahme");
}
