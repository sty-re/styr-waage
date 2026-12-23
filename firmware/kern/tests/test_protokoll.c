/*
 * SSE-Leser, Stand, Meldungen, Drossel, Postausgang und Kanal nach
 * docs/schnittstelle.md.
 */
#include "../json.h"
#include "../ablauf.h"
#include "../protokoll.h"
#include "../sse.h"
#include "../stand.h"
#include "pruefen.h"

/* --- SSE ------------------------------------------------------------ */

typedef struct {
	int ereignisse;
	int kommentare;
	char art[32];
	char daten[SSE_DATEN_MAX];
	char kommentar[64];
} empfang_t;

static void bei_ereignis(void *ctx, const char *art, const char *daten, size_t n)
{
	empfang_t *e = ctx;
	e->ereignisse++;
	snprintf(e->art, sizeof(e->art), "%s", art);
	memcpy(e->daten, daten, n + 1);
}

static void bei_kommentar(void *ctx, const char *text)
{
	empfang_t *e = ctx;
	e->kommentare++;
	snprintf(e->kommentar, sizeof(e->kommentar), "%s", text);
}

static sse_t sse;

static void sse_in_stuecken(void)
{
	/* Bytes kommen in beliebigen Stücken, auch mitten in CRLF. */
	empfang_t e = {0};
	sse_start(&sse, bei_ereignis, bei_kommentar, &e);
	const char *strom = "event: stand\r\ndata: {\"nr\":1}\r\n\r\n: da\r\nevent: stand\ndata: {\"nr\":2}\n\n";
	for (const char *p = strom; *p; p++) sse_lesen(&sse, p, 1);
	PRUEFE_GLEICH(e.ereignisse, 2);
	PRUEFE_TEXT(e.art, "stand");
	PRUEFE_TEXT(e.daten, "{\"nr\":2}");
	PRUEFE_GLEICH(e.kommentare, 1);
	PRUEFE_TEXT(e.kommentar, "da");
}

static void sse_nur_cr_und_mehrere_datenzeilen(void)
{
	empfang_t e = {0};
	sse_start(&sse, bei_ereignis, bei_kommentar, &e);
	const char *strom = "data:eins\rdata: zwei\r\r";
	sse_lesen(&sse, strom, strlen(strom));
	PRUEFE_GLEICH(e.ereignisse, 1);
	PRUEFE_TEXT(e.art, "message");
	PRUEFE_TEXT(e.daten, "eins\nzwei");
}

static void sse_ohne_daten_kein_ereignis(void)
{
	empfang_t e = {0};
	sse_start(&sse, bei_ereignis, bei_kommentar, &e);
	const char *strom = "event: stand\n\nid: 7\nretry: 100\n\n";
	sse_lesen(&sse, strom, strlen(strom));
	PRUEFE_GLEICH(e.ereignisse, 0);
	/* Die Art gilt nur für ihr Ereignis. */
	sse_lesen(&sse, "data: x\n\n", 9);
	PRUEFE_TEXT(e.art, "message");
}

static void sse_bom_am_anfang(void)
{
	empfang_t e = {0};
	sse_start(&sse, bei_ereignis, bei_kommentar, &e);
	const char strom[] = "\xEF\xBB\xBF" "event: stand\ndata: a\n\n";
	sse_lesen(&sse, strom, sizeof(strom) - 1);
	PRUEFE_GLEICH(e.ereignisse, 1);
	PRUEFE_TEXT(e.art, "stand");
}

static void sse_zu_langes_ereignis_wird_verworfen(void)
{
	empfang_t e = {0};
	sse_start(&sse, bei_ereignis, bei_kommentar, &e);
	sse_lesen(&sse, "event: stand\ndata: ", 19);
	static char lang[SSE_ZEILE_MAX + 100];
	memset(lang, 'x', sizeof(lang));
	sse_lesen(&sse, lang, sizeof(lang));
	sse_lesen(&sse, "\n\n", 2);
	PRUEFE_GLEICH(e.ereignisse, 0);
	/* Das nächste kommt wieder an. */
	sse_lesen(&sse, "event: stand\ndata: {}\n\n", 23);
	PRUEFE_GLEICH(e.ereignisse, 1);
}

/* --- JSON und Stand --------------------------------------------------- */

static json_t j;

static void json_umlaute_und_escapes(void)
{
	const char *t = "{\"a\":\"K\\u00fcche \\\"Zwei\\\"\",\"b\":\"Gr\xC3\xBC\xC3\x9F" "e\",\"c\":\"\\ud83c\\udf55\",\"n\":-12.5e1}";
	PRUEFE_GLEICH(json_lesen(&j, t, strlen(t)), 0);
	char s[64];
	PRUEFE(json_feld_text(&j, 0, "a", s, sizeof(s)));
	PRUEFE_TEXT(s, "K\xC3\xBC" "che \"Zwei\"");
	PRUEFE(json_feld_text(&j, 0, "b", s, sizeof(s)));
	PRUEFE_TEXT(s, "Gr\xC3\xBC\xC3\x9F" "e");
	PRUEFE(json_feld_text(&j, 0, "c", s, sizeof(s)));
	PRUEFE_TEXT(s, "\xF0\x9F\x8D\x95");
	PRUEFE_NAHE(json_feld_zahl(&j, 0, "n", 0), -125.0, 1e-9);
}

static void json_kuerzt_an_zeichengrenze(void)
{
	const char *t = "{\"a\":\"\xC3\xA4\xC3\xB6\xC3\xBC\"}";
	PRUEFE_GLEICH(json_lesen(&j, t, strlen(t)), 0);
	char s[4];
	json_feld_text(&j, 0, "a", s, sizeof(s));
	PRUEFE_TEXT(s, "\xC3\xA4");
}

static void json_abgebrochenes_utf8(void)
{
	/* Vor dem Rückstrich fehlt das zweite Byte. Er bleibt der Anfang einer
	 * Escape-Folge, sonst liefe das Lesen über das Ende hinaus. */
	const char *t = "{\"a\":\"x\xC3\\u0041\",\"b\":\"\xE2\x82\\n\",\"c\":\"\xF0\"}";
	PRUEFE_GLEICH(json_lesen(&j, t, strlen(t)), 0);
	char s[16];
	json_feld_text(&j, 0, "a", s, sizeof(s));
	PRUEFE_TEXT(s, "x\xC3" "A");
	json_feld_text(&j, 0, "b", s, sizeof(s));
	PRUEFE_TEXT(s, "\xE2\x82\n");
	json_feld_text(&j, 0, "c", s, sizeof(s));
	PRUEFE_TEXT(s, "\xF0");
}

static void json_kaputt(void)
{
	const char *falsch[] = {"{", "{\"a\":}", "{\"a\":1,}", "[1 2]", "{\"a\":tru}", "{\"a\":\"x}", "{} x", "-", "{\"a\":01.}"};
	for (unsigned i = 0; i < sizeof(falsch) / sizeof(falsch[0]); i++)
		PRUEFE(json_lesen(&j, falsch[i], strlen(falsch[i])) != 0);
}

static const char *BEISPIEL =
	"{\"nr\":418,\"kochen\":{\"rezept\":{\"id\":\"r-1\",\"titel\":\"Pizzateig\"},\"seite\":3,\"seiten\":9,"
	"\"text\":\"Mehl und Salz in die Sch\xC3\xBCssel geben.\",\"bild\":\"/waage/v1/bild/schritt/b7?b=800&h=480\","
	"\"wiegen\":[{\"id\":\"z-mehl\",\"name\":\"Mehl\",\"ziel_g\":500,\"erledigt\":false},"
	"{\"id\":\"z-salz\",\"name\":\"Salz\",\"ziel_g\":10,\"erledigt\":true,\"gewogen_g\":11},"
	"{\"id\":\"z-ohne\",\"name\":\"Wasser\",\"ziel_g\":null,\"erledigt\":false}],"
	"\"timer\":[{\"id\":\"t1\",\"rest_ms\":532000,\"laeuft\":true}]},"
	"\"vorrat\":{\"auftrag\":\"a-9\",\"name\":\"Mehl Type 405\",\"bisher_g\":1000,\"rest_ms\":110000},"
	"\"fassungen\":{\"platine-a\":\"1.1.0\",\"testboard\":\"1.0.1\"}}";

static void stand_wie_in_der_schnittstelle(void)
{
	stand_t s;
	PRUEFE_GLEICH(stand_lesen(BEISPIEL, strlen(BEISPIEL), "testboard", &s), STAND_OK);
	PRUEFE_GLEICH(s.nr, 418);
	PRUEFE(s.kochen_da);
	PRUEFE_TEXT(s.kochen.rezept_id, "r-1");
	PRUEFE_TEXT(s.kochen.titel, "Pizzateig");
	PRUEFE_GLEICH(s.kochen.seite, 3);
	PRUEFE_GLEICH(s.kochen.seiten, 9);
	PRUEFE_TEXT(s.kochen.text, "Mehl und Salz in die Sch\xC3\xBCssel geben.");
	PRUEFE_TEXT(s.kochen.bild, "/waage/v1/bild/schritt/b7?b=800&h=480");
	/* Zutaten ohne Ziel sind nichts zum Wiegen. */
	PRUEFE_GLEICH(s.kochen.anzahl_wiegen, 2);
	PRUEFE_TEXT(s.kochen.wiegen[0].name, "Mehl");
	PRUEFE_NAHE(s.kochen.wiegen[0].ziel_g, 500, 0);
	PRUEFE(!s.kochen.wiegen[0].erledigt);
	PRUEFE(s.kochen.wiegen[1].erledigt);
	PRUEFE_NAHE(s.kochen.wiegen[1].gewogen_g, 11, 0);
	PRUEFE(s.kochen.wiegen[0].gewogen_g < 0);
	PRUEFE_GLEICH(s.kochen.anzahl_timer, 1);
	PRUEFE_GLEICH(s.kochen.timer[0].rest_ms, 532000);
	PRUEFE(s.kochen.timer[0].laeuft);
	PRUEFE(s.vorrat_da);
	PRUEFE_TEXT(s.vorrat.auftrag, "a-9");
	PRUEFE_NAHE(s.vorrat.bisher_g, 1000, 0);
	PRUEFE_GLEICH(s.vorrat.rest_ms, 110000);
	PRUEFE_TEXT(s.fassung, "1.0.1");
}

/* Jede Waage liest nur die Fassung ihrer Platine. */
static void stand_fassung_je_platine(void)
{
	stand_t s;
	PRUEFE_GLEICH(stand_lesen(BEISPIEL, strlen(BEISPIEL), "platine-a", &s), STAND_OK);
	PRUEFE_TEXT(s.fassung, "1.1.0");
	PRUEFE_GLEICH(stand_lesen(BEISPIEL, strlen(BEISPIEL), "platine-b", &s), STAND_OK);
	PRUEFE_TEXT(s.fassung, "");
	PRUEFE_GLEICH(stand_lesen(BEISPIEL, strlen(BEISPIEL), "", &s), STAND_OK);
	PRUEFE_TEXT(s.fassung, "");
	/* Die alte Form mit einer Fassung für alle gilt nicht mehr. */
	const char *alt = "{\"nr\":5,\"fassung\":\"1.0.0\"}";
	PRUEFE_GLEICH(stand_lesen(alt, strlen(alt), "testboard", &s), STAND_OK);
	PRUEFE_TEXT(s.fassung, "");
	PRUEFE_TEXT(platine_aus_projekt("styr-waage-testboard"), "testboard");
	PRUEFE_TEXT(platine_aus_projekt("styr-waage"), "");
	PRUEFE_TEXT(platine_aus_projekt("anderes"), "");
}

static void stand_ohne_kochen_und_vorrat(void)
{
	const char *t = "{\"nr\":5,\"kochen\":null,\"vorrat\":null,\"fassungen\":{}}";
	stand_t s;
	PRUEFE_GLEICH(stand_lesen(t, strlen(t), "testboard", &s), STAND_OK);
	PRUEFE(!s.kochen_da);
	PRUEFE(!s.vorrat_da);
	PRUEFE_GLEICH(stand_lesen("{\"kochen\":null}", 15, "testboard", &s), STAND_OHNE_NR);
	PRUEFE_GLEICH(stand_lesen("{\"nr\":", 6, "testboard", &s), STAND_KEIN_JSON);
}

/* --- Meldungen ------------------------------------------------------- */

static void meldungen_wie_in_der_schnittstelle(void)
{
	char m[MELDUNG_MAX];
	meldung_gewicht(m, sizeof(m), 412, true, false, -1);
	PRUEFE_TEXT(m, "{\"art\":\"gewicht\",\"g\":412,\"stabil\":true,\"ueberlast\":false}");
	meldung_gewicht(m, sizeof(m), 412, true, false, 0);
	PRUEFE_TEXT(m, "{\"art\":\"gewicht\",\"g\":412,\"stabil\":true,\"ueberlast\":false,\"tara_nr\":0}");
	/* Auch die längste passt in ablauf_t.gewicht. */
	PRUEFE(meldung_gewicht(m, sizeof(((ablauf_t *)0)->gewicht), -100000, false, false, UINT32_MAX) > 0);
	meldung_weiter(m, sizeof(m), "0123456789abcdef", 3);
	PRUEFE_TEXT(m, "{\"art\":\"weiter\",\"id\":\"0123456789abcdef\",\"seite\":3}");
	meldung_zurueck(m, sizeof(m), "0123456789abcdef", 3);
	PRUEFE_TEXT(m, "{\"art\":\"zurueck\",\"id\":\"0123456789abcdef\",\"seite\":3}");
	meldung_gewogen(m, sizeof(m), "0123456789abcdef", "z-mehl", 503);
	PRUEFE_TEXT(m, "{\"art\":\"gewogen\",\"id\":\"0123456789abcdef\",\"zutat\":\"z-mehl\",\"g\":503}");
	meldung_angebot(m, sizeof(m), "0123456789abcdef", 412, NULL);
	PRUEFE_TEXT(m, "{\"art\":\"angebot\",\"id\":\"0123456789abcdef\",\"g\":412}");
	meldung_angebot(m, sizeof(m), "0123456789abcdef", 1412, "a-9");
	PRUEFE_TEXT(m, "{\"art\":\"angebot\",\"id\":\"0123456789abcdef\",\"g\":1412,\"auftrag\":\"a-9\"}");
	meldung_zustand(m, sizeof(m), 87, true, "1.0.0", "testboard", -61);
	PRUEFE_TEXT(m, "{\"art\":\"zustand\",\"akku\":87,\"laedt\":true,\"fassung\":\"1.0.0\",\"platine\":\"testboard\",\"rssi\":-61}");
	/* Akku unbekannt: das Feld fehlt; rssi bleibt im Bereich von Styr. */
	meldung_zustand(m, sizeof(m), -1, false, "1.0.0", "testboard", 3);
	PRUEFE_TEXT(m, "{\"art\":\"zustand\",\"laedt\":false,\"fassung\":\"1.0.0\",\"platine\":\"testboard\",\"rssi\":0}");
	/* Styr nimmt beim Angebot nur g ab 0. */
	meldung_angebot(m, sizeof(m), "0123456789abcdef", -12, "a-9");
	PRUEFE_TEXT(m, "{\"art\":\"angebot\",\"id\":\"0123456789abcdef\",\"g\":0,\"auftrag\":\"a-9\"}");
	meldung_koppeln(m, sizeof(m), "ABCDEFGH23", "1.0.0", "testboard", "a1b2c3d4e5f6");
	PRUEFE_TEXT(m, "{\"code\":\"ABCDEFGH23\",\"fassung\":\"1.0.0\",\"platine\":\"testboard\",\"geraet\":\"a1b2c3d4e5f6\"}");
	/* Zu kleiner Puffer: nichts Halbes. */
	PRUEFE_GLEICH(meldung_gewicht(m, 20, 412, true, false, -1), 0);
}

static void meldung_maskiert_text(void)
{
	char m[MELDUNG_MAX];
	meldung_gewogen(m, sizeof(m), "0123456789abcdef", "a\"b\\c\n", 1);
	PRUEFE_TEXT(m, "{\"art\":\"gewogen\",\"id\":\"0123456789abcdef\",\"zutat\":\"a\\\"b\\\\c\\n\",\"g\":1}");
}

static void koppelcode(void)
{
	char c[11];
	PRUEFE(koppelcode_normalisieren("abcde-fgh23", c));
	PRUEFE_TEXT(c, "ABCDEFGH23");
	PRUEFE(koppelcode_normalisieren("ABCDE FGH23", c));
	PRUEFE(!koppelcode_normalisieren("ABCDE-FGH2", c));     /* zu kurz */
	PRUEFE(!koppelcode_normalisieren("ABCDE-FGH234", c));   /* zu lang */
	PRUEFE(!koppelcode_normalisieren("ABCDE-FGH01", c));    /* 0 und 1 gibt es nicht */
	PRUEFE(!koppelcode_normalisieren("ABCDE-FGHIO", c));    /* I und O auch nicht */
}

static void antworten(void)
{
	char s[64], n[64];
	const char *gut = "{\"schluessel\":\"styrw_abcdefghijklmnopqrstuvwxyz012345\",\"waage\":{\"id\":\"u\",\"name\":\"K\\u00fcche\"}}";
	PRUEFE(antwort_koppeln(gut, strlen(gut), s, sizeof(s), n, sizeof(n)));
	PRUEFE_TEXT(s, "styrw_abcdefghijklmnopqrstuvwxyz012345");
	PRUEFE_TEXT(n, "K\xC3\xBC" "che");
	const char *fremd = "{\"schluessel\":\"styr_abcdefghijklmnop\"}";
	PRUEFE(!antwort_koppeln(fremd, strlen(fremd), s, sizeof(s), n, sizeof(n)));
	const char *fehler = "{\"fehler\":\"Der Code gilt nicht mehr\"}";
	PRUEFE(antwort_fehler(fehler, strlen(fehler), s, sizeof(s)));
	PRUEFE_TEXT(s, "Der Code gilt nicht mehr");
	firmware_info_t f;
	const char *fw = "{\"fassung\":\"1.0.1\",\"groesse\":1482752,\"sha256\":\"ABCDEF0123456789abcdef0123456789abcdef0123456789abcdef0123456789\"}";
	PRUEFE(antwort_firmware(fw, strlen(fw), &f));
	PRUEFE_GLEICH(f.groesse, 1482752);
	PRUEFE_TEXT(f.sha256, "abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789");
}

static void adressen(void)
{
	adresse_t a;
	PRUEFE(adresse_lesen("http://192.168.1.20:8080", &a));
	PRUEFE(!a.tls);
	PRUEFE_TEXT(a.host, "192.168.1.20");
	PRUEFE_GLEICH(a.port, 8080);
	PRUEFE(adresse_lesen("https://Styr-Tor.lan/", &a));
	PRUEFE(a.tls);
	PRUEFE_TEXT(a.host, "styr-tor.lan");
	PRUEFE_GLEICH(a.port, 443);
	PRUEFE(!adresse_lesen("styr.lan", &a));
	PRUEFE(!adresse_lesen("http://", &a));
	PRUEFE(!adresse_lesen("http://host:0", &a));
	PRUEFE(!adresse_lesen("http://host:70000", &a));
	PRUEFE(!adresse_lesen("http://host/pfad", &a));
}

static void fassungen(void)
{
	PRUEFE(fassung_vergleichen("1.0.10", "1.0.9") > 0);
	PRUEFE(fassung_vergleichen("1.0.1", "1.0.1") == 0);
	PRUEFE(fassung_vergleichen("1.0.0", "1.1.0") < 0);
}

/* --- Drossel ------------------------------------------------------------ */

static void drossel_vier_je_sekunde(void)
{
	/* Beim Einschütten ändert sich jede Messung: höchstens 4 je Sekunde. */
	gewicht_drossel_t d;
	drossel_start(&d);
	int gesendet = 0;
	for (uint32_t t = 0; t < 10000; t += 12) {
		if (drossel_pruefen(&d, t, true, (int32_t)(t / 20), false, false)) gesendet++;
	}
	PRUEFE_HOECHSTENS(gesendet, 40);
	PRUEFE(gesendet >= 38);
}

static void drossel_nur_bei_aenderung(void)
{
	gewicht_drossel_t d;
	drossel_start(&d);
	PRUEFE(drossel_pruefen(&d, 0, true, 100, false, false));
	/* Gleicher Wert: nichts, auch nach Sekunden nicht. */
	PRUEFE(!drossel_pruefen(&d, 3000, true, 100, false, false));
	/* Stabil wechselt: senden. */
	PRUEFE(drossel_pruefen(&d, 3100, true, 100, true, false));
	/* 1 g Änderung, aber zu früh: erst nach 250 ms. */
	PRUEFE(!drossel_pruefen(&d, 3200, true, 101, true, false));
	PRUEFE(drossel_pruefen(&d, 3350, true, 101, true, false));
	/* Überlast wechselt. */
	PRUEFE(drossel_pruefen(&d, 3700, true, 101, true, true));
}

static void drossel_schweigt_ohne_kochen(void)
{
	gewicht_drossel_t d;
	drossel_start(&d);
	PRUEFE(!drossel_pruefen(&d, 0, false, 100, false, false));
	PRUEFE(!drossel_pruefen(&d, 1000, false, 200, true, false));
	/* Kochen beginnt: sofort der erste Wert, auch wenn er sich nicht geändert hat. */
	PRUEFE(drossel_pruefen(&d, 1010, true, 200, true, false));
	PRUEFE(!drossel_pruefen(&d, 1300, true, 200, true, false));
	PRUEFE(!drossel_pruefen(&d, 1400, false, 200, true, false));
	PRUEFE(drossel_pruefen(&d, 1410, true, 200, true, false));
}

/* --- Postausgang --------------------------------------------------------- */

static uint32_t zaehler_zufall(void *ctx)
{
	uint32_t *z = ctx;
	return (*z += 0x01010101u);
}

static void post_eine(postausgang_t *p, const char *id, uint32_t t)
{
	char m[MELDUNG_MAX];
	size_t n = meldung_weiter(m, sizeof(m), id, 1);
	post_anhaengen(p, id, m, n, t);
}

static void post_wiederholt_dreimal(void)
{
	uint32_t z = 0;
	postausgang_t p;
	post_start(&p, zaehler_zufall, &z);
	post_eine(&p, "aaaaaaaaaaaaaaaa", 0);
	int versuche = 0;
	uint32_t zeiten[8];
	for (uint32_t t = 0; t < 10000; t += 10) {
		const post_eintrag_t *e = post_faellig(&p, t);
		if (!e) continue;
		PRUEFE_TEXT(e->id, "aaaaaaaaaaaaaaaa");
		zeiten[versuche++] = t;
		post_ergebnis(&p, 0, t);
	}
	/* Ein Versuch und drei Wiederholungen im Abstand von 1 s. */
	PRUEFE_GLEICH(versuche, 4);
	PRUEFE_GLEICH(zeiten[1] - zeiten[0], 1000);
	PRUEFE_GLEICH(zeiten[3] - zeiten[2], 1000);
	PRUEFE(p.antwortet_nicht);
	PRUEFE_GLEICH(p.anzahl, 0);
}

static void post_gleiche_id_bei_wiederholung(void)
{
	uint32_t z = 0;
	postausgang_t p;
	post_start(&p, zaehler_zufall, &z);
	char id[MELDUNG_ID_LAENGE + 1];
	post_id(&p, id);
	PRUEFE_GLEICH(strlen(id), 16);
	post_eine(&p, id, 0);
	PRUEFE_GLEICH(post_ergebnis(&p, 503, 0), POST_WIEDERHOLEN);
	const post_eintrag_t *e = post_faellig(&p, 1000);
	PRUEFE(e != NULL);
	if (e) PRUEFE(strstr(e->koerper, id) != NULL);
	PRUEFE_GLEICH(post_ergebnis(&p, 200, 1000), POST_GUT);
	PRUEFE(!p.antwortet_nicht);
	PRUEFE_GLEICH(p.anzahl, 0);
	/* Zwei ids sind verschieden. */
	char id2[MELDUNG_ID_LAENGE + 1];
	post_id(&p, id2);
	PRUEFE(strcmp(id, id2) != 0);
}

static void post_der_reihe_nach(void)
{
	uint32_t z = 0;
	postausgang_t p;
	post_start(&p, zaehler_zufall, &z);
	post_eine(&p, "1111111111111111", 0);
	post_eine(&p, "2222222222222222", 0);
	const post_eintrag_t *e = post_faellig(&p, 0);
	PRUEFE_TEXT(e->id, "1111111111111111");
	post_ergebnis(&p, 0, 0);
	/* Die erste wartet auf ihre Wiederholung, die zweite überholt nicht. */
	PRUEFE(post_faellig(&p, 500) == NULL);
	e = post_faellig(&p, 1000);
	PRUEFE_TEXT(e->id, "1111111111111111");
	post_ergebnis(&p, 200, 1000);
	e = post_faellig(&p, 1000);
	PRUEFE_TEXT(e->id, "2222222222222222");
}

static void post_401_und_abgelehnt(void)
{
	uint32_t z = 0;
	postausgang_t p;
	post_start(&p, zaehler_zufall, &z);
	post_eine(&p, "1111111111111111", 0);
	post_eine(&p, "2222222222222222", 0);
	/* 409: fremde Zutat oder abgelaufener Auftrag, nicht wiederholen. */
	PRUEFE_GLEICH(post_ergebnis(&p, 409, 0), POST_ABGELEHNT);
	PRUEFE_GLEICH(p.anzahl, 1);
	PRUEFE(!p.antwortet_nicht);
	PRUEFE_GLEICH(post_ergebnis(&p, 401, 0), POST_NICHT_GEKOPPELT);
	PRUEFE(p.nicht_gekoppelt);
	PRUEFE_GLEICH(p.anzahl, 0);
}

/* --- Kanal ------------------------------------------------------------- */

static void kanal_wartet_doppelt_bis_30s(void)
{
	kanal_t k;
	kanal_start(&k);
	PRUEFE(kanal_versuchen(&k, 0));
	uint32_t t = 0, erwartet[] = {1000, 2000, 4000, 8000, 16000, 30000, 30000};
	for (unsigned i = 0; i < sizeof(erwartet) / sizeof(erwartet[0]); i++) {
		kanal_abriss(&k, t);
		PRUEFE(!kanal_versuchen(&k, t + erwartet[i] - 1));
		PRUEFE(kanal_versuchen(&k, t + erwartet[i]));
		t += erwartet[i];
	}
	/* Ein angenommener Stand setzt die Wartezeit zurück. */
	kanal_verbunden(&k, t);
	PRUEFE(kanal_stand_annehmen(&k, 1));
	kanal_abriss(&k, t);
	PRUEFE(kanal_versuchen(&k, t + 1000));
}

static void kanal_verwirft_alte_staende(void)
{
	kanal_t k;
	kanal_start(&k);
	kanal_verbunden(&k, 0);
	PRUEFE(kanal_stand_annehmen(&k, 418));
	PRUEFE(!kanal_stand_annehmen(&k, 418));
	PRUEFE(!kanal_stand_annehmen(&k, 417));
	PRUEFE(kanal_stand_annehmen(&k, 419));
	/* Nach dem Neuverbinden gilt der erste Stand, auch mit kleinerer
	 * Nummer (Styr neu gestartet), danach wieder nur größere. */
	kanal_abriss(&k, 10);
	kanal_verbunden(&k, 2000);
	PRUEFE(kanal_stand_annehmen(&k, 3));
	PRUEFE(!kanal_stand_annehmen(&k, 2));
}

static void kanal_merkt_stille(void)
{
	kanal_t k;
	kanal_start(&k);
	kanal_verbunden(&k, 0);
	kanal_lebenszeichen(&k, 20000);
	PRUEFE(!kanal_still(&k, 60000));
	PRUEFE(kanal_still(&k, 65001));
}

int main(void)
{
	LAUF(sse_in_stuecken);
	LAUF(sse_nur_cr_und_mehrere_datenzeilen);
	LAUF(sse_ohne_daten_kein_ereignis);
	LAUF(sse_bom_am_anfang);
	LAUF(sse_zu_langes_ereignis_wird_verworfen);
	LAUF(json_umlaute_und_escapes);
	LAUF(json_kuerzt_an_zeichengrenze);
	LAUF(json_abgebrochenes_utf8);
	LAUF(json_kaputt);
	LAUF(stand_wie_in_der_schnittstelle);
	LAUF(stand_fassung_je_platine);
	LAUF(stand_ohne_kochen_und_vorrat);
	LAUF(meldungen_wie_in_der_schnittstelle);
	LAUF(meldung_maskiert_text);
	LAUF(koppelcode);
	LAUF(antworten);
	LAUF(adressen);
	LAUF(fassungen);
	LAUF(drossel_vier_je_sekunde);
	LAUF(drossel_nur_bei_aenderung);
	LAUF(drossel_schweigt_ohne_kochen);
	LAUF(post_wiederholt_dreimal);
	LAUF(post_gleiche_id_bei_wiederholung);
	LAUF(post_der_reihe_nach);
	LAUF(post_401_und_abgelehnt);
	LAUF(kanal_wartet_doppelt_bis_30s);
	LAUF(kanal_verwirft_alte_staende);
	LAUF(kanal_merkt_stille);
	return pruef_ende("test_protokoll");
}
