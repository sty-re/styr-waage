/*
 * Der Ablauf des Geräts: Kochschritt, Vorrat, Schlafen, Aktualisieren,
 * Einrichten und Abgleich, mit simulierter Waage und ohne Netz.
 */
#include "../ablauf.h"
#include "../knopf.h"
#include "pruefen.h"

#define TAKT 80.0
#define SIGMA 0.17

typedef struct {
	waage_t w;
	postausgang_t p;
	ablauf_t a;
	zufall_t z;
	uint32_t zufall;
	uint32_t jetzt;
	double last;          /* was auf der Platte liegt */
	double faktor_wahr;
	befehl_t befehle[64];
	int anzahl_befehle;
	int gewichte;         /* gesendete "gewicht" */
} geraet_t;

static geraet_t g;

static uint32_t zufall(void *ctx)
{
	uint32_t *z = ctx;
	*z = *z * 1664525u + 1013904223u;
	return *z;
}

static void befehle_holen(void)
{
	befehl_t b;
	while (ablauf_befehl(&g.a, &b))
		if (g.anzahl_befehle < 64) g.befehle[g.anzahl_befehle++] = b;
}

static bool befehl_kam(befehl_t b)
{
	befehle_holen();
	for (int i = 0; i < g.anzahl_befehle; i++)
		if (g.befehle[i] == b) return true;
	return false;
}

static void befehle_vergessen(void)
{
	befehle_holen();
	g.anzahl_befehle = 0;
}

static void starten(bool gekoppelt)
{
	memset(&g, 0, sizeof(g));
	abgleich_t a = {.null_roh = 100000, .faktor = WAAGE_FAKTOR_NENN, .gueltig = true};
	g.faktor_wahr = WAAGE_FAKTOR_NENN;
	waage_start(&g.w, &a, (float)TAKT);
	post_start(&g.p, zufall, &g.zufall);
	zufall_start(&g.z, 42);
	einstellungen_t e = {.helligkeit = 60, .schlaf_min = 3};
	ablauf_start(&g.a, &g.w, &g.p, &e, "1.0.0", "testboard", gekoppelt, "http://styr.lan:8080", 0);
	ablauf_zustand(&g.a, 80, false, false, false, -60);
}

/* Läuft die Zeit weiter, mit 80 Messungen je Sekunde. */
static void warten(double sekunden)
{
	int n = (int)(sekunden * TAKT + 0.5);
	for (int i = 0; i < n; i++) {
		g.jetzt += 12 + (i % 2); /* 12,5 ms im Mittel */
		if (g.a.schlaeft) {
			ablauf_schlafmessung(&g.a, (float)g.last, g.jetzt);
			continue;
		}
		double roh = 100000 + (g.last + SIGMA * zufall_normal(&g.z)) / g.faktor_wahr;
		waage_messung(&g.w, (int32_t)lround(roh), false);
		ablauf_takt(&g.a, g.jetzt);
		char m[128];
		size_t n2;
		if (ablauf_gewicht_abholen(&g.a, m, sizeof(m), &n2)) g.gewichte++;
	}
}

/* Schüttet bis zur Last, mit 50 g/s. */
static void schuetten(double bis)
{
	while (g.last < bis - 0.6) {
		g.last += 50.0 / TAKT;
		warten(1.0 / TAKT);
	}
	g.last = bis;
	warten(1.0);
}

/* Holt die Meldungen aus dem Postausgang, als hätte Styr sie bestätigt. */
static int post_abholen(char liste[][MELDUNG_MAX], int max)
{
	int n = 0;
	const post_eintrag_t *e;
	while ((e = post_faellig(&g.p, g.jetzt)) != NULL) {
		if (n < max) snprintf(liste[n++], MELDUNG_MAX, "%s", e->koerper);
		post_ergebnis(&g.p, 200, g.jetzt);
	}
	return n;
}

static void verbinden(void)
{
	ablauf_kanal(&g.a, true);
	warten(0.1);
	char m[4][MELDUNG_MAX];
	post_abholen(m, 4); /* "zustand" nach dem Verbinden */
}

/* "laedt" an Styr kommt vom Lader, nicht davon, ob USB steckt: Ein voller
 * Akku am Netzteil lädt nicht. */
static void laedt_nur_beim_laden(void)
{
	starten(true);
	ablauf_zustand(&g.a, 100, true, false, false, -60);
	ablauf_kanal(&g.a, true);
	warten(0.1);
	char m[4][MELDUNG_MAX];
	int n = post_abholen(m, 4);
	bool gefunden = false;
	for (int i = 0; i < n; i++)
		if (strstr(m[i], "\"art\":\"zustand\"")) {
			PRUEFE(strstr(m[i], "\"laedt\":false") != NULL);
			gefunden = true;
		}
	PRUEFE(gefunden);

	ablauf_zustand(&g.a, 90, true, true, false, -60);
	warten(61);
	n = post_abholen(m, 4);
	gefunden = false;
	for (int i = 0; i < n; i++)
		if (strstr(m[i], "\"art\":\"zustand\"")) {
			PRUEFE(strstr(m[i], "\"laedt\":true") != NULL);
			gefunden = true;
		}
	PRUEFE(gefunden);
}

static uint32_t nr = 1;

static void stand_kochen(int seite, int zutaten, const char *text)
{
	stand_t s;
	memset(&s, 0, sizeof(s));
	s.nr = nr++;
	s.kochen_da = true;
	snprintf(s.kochen.rezept_id, sizeof(s.kochen.rezept_id), "r-1");
	snprintf(s.kochen.titel, sizeof(s.kochen.titel), "Pizzateig");
	s.kochen.seite = seite;
	s.kochen.seiten = 9;
	snprintf(s.kochen.text, sizeof(s.kochen.text), "%s", text);
	const char *namen[] = {"Mehl", "Salz", "Hefe"}, *ids[] = {"z-mehl", "z-salz", "z-hefe"};
	const float ziele[] = {500, 10, 7};
	for (int i = 0; i < zutaten; i++) {
		snprintf(s.kochen.wiegen[i].id, STAND_ID_MAX, "%s", ids[i]);
		snprintf(s.kochen.wiegen[i].name, STAND_NAME_MAX, "%s", namen[i]);
		s.kochen.wiegen[i].ziel_g = ziele[i];
	}
	s.kochen.anzahl_wiegen = zutaten;
	snprintf(s.fassung, sizeof(s.fassung), "1.0.0");
	ablauf_stand(&g.a, &s);
}

static void stand_leer(const char *fassung)
{
	stand_t s;
	memset(&s, 0, sizeof(s));
	s.nr = nr++;
	snprintf(s.fassung, sizeof(s.fassung), "%s", fassung);
	ablauf_stand(&g.a, &s);
}

/* --- Kochschritt ----------------------------------------------------- */

static void kochschritt_zutat_fuer_zutat(void)
{
	starten(true);
	verbinden();
	g.last = 320.0; /* die Schüssel steht schon da */
	warten(2.0);
	stand_kochen(3, 2, "Mehl und Salz in die Schüssel geben.");
	warten(1.0);
	PRUEFE_GLEICH(g.a.seite, SEITE_KOCHEN_ZIEL);
	sicht_t s;
	ablauf_sicht(&g.a, &s);
	PRUEFE_TEXT(s.zutat, "Mehl");
	PRUEFE_GLEICH(s.seite_nr, 4); /* Styr zählt ab 0, die Waage zeigt ab 1 */
	PRUEFE_NAHE(s.ziel_g, 500, 0);
	PRUEFE_GLEICH(s.gramm, 0); /* Tara beim Betreten */

	schuetten(320.0 + 498.0);
	ablauf_sicht(&g.a, &s);
	PRUEFE_GLEICH(s.gramm, 498);
	PRUEFE_GLEICH(ablauf_ziel_lage(498, 500), 0);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	warten(1.0);
	ablauf_sicht(&g.a, &s);
	PRUEFE_TEXT(s.zutat, "Salz");
	PRUEFE_GLEICH(s.gramm, 0); /* Tara dazwischen */

	schuetten(320.0 + 498.0 + 10.0);
	ablauf_eingabe(&g.a, EINGABE_WEITER, 0, NULL);
	warten(0.1);

	char m[8][MELDUNG_MAX];
	int n = post_abholen(m, 8);
	int gewogen = 0, weiter = 0;
	for (int i = 0; i < n; i++) {
		if (strstr(m[i], "\"art\":\"gewogen\"")) {
			gewogen++;
			if (gewogen == 1) PRUEFE(strstr(m[i], "\"zutat\":\"z-mehl\",\"g\":498") != NULL);
			if (gewogen == 2) PRUEFE(strstr(m[i], "\"zutat\":\"z-salz\",\"g\":10") != NULL);
		}
		if (strstr(m[i], "\"art\":\"weiter\"")) {
			weiter++;
			PRUEFE(gewogen == 2); /* erst gewogen, dann weiter */
			PRUEFE(strstr(m[i], "\"seite\":3") != NULL);
		}
	}
	PRUEFE_GLEICH(gewogen, 2);
	PRUEFE_GLEICH(weiter, 1);
	/* Bis Styr blättert, bleibt die Seite stehen. */
	PRUEFE_GLEICH(g.a.seite, SEITE_KOCHEN_ZIEL);

	stand_kochen(4, 0, "Wasser dazugeben und kneten.");
	warten(0.1);
	PRUEFE_GLEICH(g.a.seite, SEITE_KOCHEN_TEXT);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	n = post_abholen(m, 8);
	PRUEFE_GLEICH(n, 1);
	PRUEFE(strstr(m[0], "\"art\":\"weiter\"") && strstr(m[0], "\"seite\":4"));
}

static void kochschritt_drehen_waehlt_zutat(void)
{
	starten(true);
	verbinden();
	warten(1.0);
	stand_kochen(2, 3, "Mehl, Salz und Hefe abwiegen.");
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);
	sicht_t s;
	ablauf_sicht(&g.a, &s);
	PRUEFE_TEXT(s.zutat, "Salz");
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);
	ablauf_sicht(&g.a, &s);
	PRUEFE_TEXT(s.zutat, "Hefe");
	PRUEFE_GLEICH(s.fokus_knopf, FOKUS_KOCHEN_WEITER);
	/* Hinter der letzten Zutat: Zurück, Beenden, die Zahl. Die Zutat bleibt. */
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 2, NULL);
	ablauf_sicht(&g.a, &s);
	PRUEFE_TEXT(s.zutat, "Hefe");
	PRUEFE_GLEICH(s.fokus_knopf, FOKUS_KOCHEN_BEENDEN);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_KOCHEN_BEENDEN);
}

/* Drehen auf Wiegen bewegt den Fokus (Kürzel "Auswahl"), Drücken löst das
 * Element aus; nach FOKUS_RUHE_MS tariert der Knopf wieder. */
static void wiegen_drehen_bewegt_den_fokus(void)
{
	starten(false);
	g.last = 120;
	warten(1.5);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);
	PRUEFE_GLEICH(g.a.fokus_knopf, FOKUS_WIEGEN_ENTDECKEN);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL); /* ohne Timer und stumm: Zahnrad */
	PRUEFE_GLEICH(g.a.fokus_knopf, FOKUS_WIEGEN_EINSTELLUNGEN);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_EINSTELLUNGEN);
	PRUEFE(!g.w.tara_aktiv);
	ablauf_eingabe(&g.a, EINGABE_KNOPF_LANG, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_WIEGEN);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, -1, NULL);
	PRUEFE_GLEICH(g.a.fokus_knopf, FOKUS_WIEGEN_ZAHL);
	warten(FOKUS_RUHE_MS / 1000.0 + 0.5);
	PRUEFE_GLEICH(g.a.fokus_knopf, FOKUS_WIEGEN_RUHE);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	warten(1.0);
	PRUEFE(g.w.tara_aktiv);
}

static void kochschritt_am_telefon_abgehakt(void)
{
	starten(true);
	verbinden();
	warten(1.0);
	stand_kochen(2, 2, "Mehl und Salz.");
	stand_t s = g.a.stand;
	s.nr = nr++;
	s.kochen.wiegen[0].erledigt = true;
	ablauf_stand(&g.a, &s);
	sicht_t v;
	ablauf_sicht(&g.a, &v);
	PRUEFE_TEXT(v.zutat, "Salz");
}

static void gewicht_nur_waehrend_gekocht_wird(void)
{
	starten(true);
	verbinden();
	g.last = 0;
	warten(2.0);
	schuetten(200.0);
	PRUEFE_GLEICH(g.gewichte, 0);
	stand_kochen(2, 1, "Mehl.");
	g.gewichte = 0;
	schuetten(700.0); /* 10 s Schütten */
	pruef_wert("gewicht-Meldungen in 11 s Schütten", g.gewichte, "");
	PRUEFE_HOECHSTENS(g.gewichte, 4 * 11);
	PRUEFE(g.gewichte > 10);
}

/* --- Vorrat ---------------------------------------------------------- */

static void vorrat_auftrag_wird_angeboten(void)
{
	starten(true);
	verbinden();
	warten(2.0);
	stand_t s;
	memset(&s, 0, sizeof(s));
	s.nr = nr++;
	s.vorrat_da = true;
	snprintf(s.vorrat.auftrag, STAND_ID_MAX, "a-9");
	snprintf(s.vorrat.name, STAND_NAME_MAX, "Mehl Type 405");
	s.vorrat.bisher_g = 1000;
	s.vorrat.rest_ms = 110000;
	ablauf_stand(&g.a, &s);
	warten(0.5);
	PRUEFE_GLEICH(g.a.seite, SEITE_VORRAT);
	/* Gedrückt, während die Packung noch wackelt: gesendet wird in Ruhe. */
	g.last = 812.0;
	warten(0.05);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	char m[8][MELDUNG_MAX];
	int n = 0, angebot = -1;
	for (int i = 0; i < 160 && angebot < 0; i++) {
		warten(1.0 / TAKT);
		int k = post_abholen(m + n, 8 - n);
		for (int j = n; j < n + k; j++)
			if (strstr(m[j], "\"art\":\"angebot\"")) angebot = j;
		n += k;
	}
	PRUEFE(angebot >= 0);
	if (angebot >= 0) PRUEFE(strstr(m[angebot], "\"g\":812,\"auftrag\":\"a-9\"") != NULL);
}

static void vorrat_verfaellt(void)
{
	starten(true);
	verbinden();
	stand_t s;
	memset(&s, 0, sizeof(s));
	s.nr = nr++;
	s.vorrat_da = true;
	snprintf(s.vorrat.auftrag, STAND_ID_MAX, "a-1");
	s.vorrat.rest_ms = 2000;
	ablauf_stand(&g.a, &s);
	warten(0.5);
	PRUEFE_GLEICH(g.a.seite, SEITE_VORRAT);
	warten(2.0);
	PRUEFE_GLEICH(g.a.seite, SEITE_WIEGEN);
}

static void angebot_ohne_auftrag(void)
{
	starten(true);
	verbinden();
	g.last = 412.0;
	warten(2.0);
	ablauf_eingabe(&g.a, EINGABE_KNOPF_LANG, 0, NULL);
	char m[4][MELDUNG_MAX];
	int n = post_abholen(m, 4);
	PRUEFE_GLEICH(n, 1);
	PRUEFE(strstr(m[0], "\"art\":\"angebot\"") && strstr(m[0], "\"g\":412}"));
	/* Ohne Styr gibt es nichts anzubieten. */
	starten(false);
	g.last = 412.0;
	warten(2.0);
	ablauf_eingabe(&g.a, EINGABE_KNOPF_LANG, 0, NULL);
	PRUEFE_GLEICH(g.p.anzahl, 0);
}

/* --- Ohne Styr ---------------------------------------------------------- */

static void ohne_styr_eine_kuechenwaage(void)
{
	starten(true);
	verbinden();
	warten(1.0);
	stand_kochen(2, 1, "Mehl.");
	PRUEFE_GLEICH(g.a.seite, SEITE_KOCHEN_ZIEL);
	ablauf_kanal(&g.a, false);
	warten(6.0);
	/* Der alte Stand ist nichts mehr wert: zurück zum Wiegen. */
	PRUEFE_GLEICH(g.a.seite, SEITE_WIEGEN);
	PRUEFE_GLEICH(g.a.meldung, MELDUNG_KEINE);
	warten(5.0);
	PRUEFE_GLEICH(g.a.meldung, MELDUNG_STYR_ANTWORTET_NICHT);
	/* Tara geht weiter. */
	g.last = 250;
	warten(1.0);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	warten(0.3);
	PRUEFE_GLEICH(g.w.gramm, 0);
	ablauf_kanal(&g.a, true);
	warten(0.1);
	PRUEFE_GLEICH(g.a.meldung, MELDUNG_KEINE);
}

static void nicht_mehr_gekoppelt(void)
{
	starten(true);
	verbinden();
	g.last = 100;
	warten(2.0);
	ablauf_eingabe(&g.a, EINGABE_ANBIETEN, 0, NULL);
	post_faellig(&g.p, g.jetzt);
	post_ergebnis(&g.p, 401, g.jetzt);
	warten(0.1);
	PRUEFE_GLEICH(g.a.meldung, MELDUNG_NICHT_GEKOPPELT);
}

/* --- Überlast ------------------------------------------------------------ */

static void zu_schwer_vor_allem(void)
{
	starten(true);
	verbinden();
	warten(1.0);
	stand_kochen(2, 1, "Mehl.");
	g.last = 5200;
	warten(1.0);
	PRUEFE_GLEICH(g.a.seite, SEITE_ZU_SCHWER);
	g.last = 300;
	warten(1.0);
	PRUEFE_GLEICH(g.a.seite, SEITE_KOCHEN_ZIEL);
}

/* --- Schlafen ------------------------------------------------------------- */

static void schlaeft_nach_drei_minuten(void)
{
	starten(false);
	warten(179.0);
	PRUEFE(!befehl_kam(BEFEHL_SCHLAFEN));
	warten(2.0);
	PRUEFE(befehl_kam(BEFEHL_SCHLAFEN));
	PRUEFE(g.a.schlaeft);
}

/* --- Aus, am Kabel, Akku leer -------------------------------------- */

static void knopf_aus_ohne_usb(void)
{
	starten(false);
	warten(1.0);
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_KNOPF_AUS, 0, NULL);
	PRUEFE(befehl_kam(BEFEHL_SICHERN_NULLPUNKT));
	PRUEFE(befehl_kam(BEFEHL_AUSSCHALTEN));
}

static void knopf_aus_am_kabel_zeigt_laden(void)
{
	starten(false);
	ablauf_zustand(&g.a, 64, true, true, false, -60);
	warten(1.0);
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_KNOPF_AUS, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_LADEN);
	warten(LADEN_ZEIGEN_MS / 1000.0 - 0.5);
	PRUEFE(!g.a.schlaeft);
	warten(1.0);
	PRUEFE(g.a.schlaeft);
	PRUEFE(g.a.am_kabel);
	PRUEFE(befehl_kam(BEFEHL_SCHLAFEN));
	PRUEFE(!befehl_kam(BEFEHL_AUSSCHALTEN));

	/* Last weckt am Kabel nicht, Berühren auch nicht, der Knopf schon. */
	g.last = 500;
	warten(5.0);
	PRUEFE(g.a.schlaeft);
	ablauf_eingabe(&g.a, EINGABE_BERUEHRT, 0, NULL);
	PRUEFE(g.a.schlaeft);
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(!g.a.schlaeft);
	PRUEFE(!g.a.am_kabel);
	PRUEFE(befehl_kam(BEFEHL_WECKEN));
}

static void kabel_weg_am_kabel_ist_aus(void)
{
	starten(false);
	ablauf_zustand(&g.a, 64, true, true, false, -60);
	ablauf_am_kabel_gestartet(&g.a);
	PRUEFE_GLEICH(g.a.seite, SEITE_LADEN);
	warten(LADEN_ZEIGEN_MS / 1000.0 + 0.5);
	PRUEFE(g.a.am_kabel);
	befehle_vergessen();
	ablauf_zustand(&g.a, 64, true, false, true, -60);
	PRUEFE(!befehl_kam(BEFEHL_AUSSCHALTEN));
	ablauf_zustand(&g.a, 64, false, false, false, -60);
	PRUEFE(befehl_kam(BEFEHL_AUSSCHALTEN));
}

static void kabel_weg_waehrend_der_ladeanzeige(void)
{
	starten(false);
	ablauf_zustand(&g.a, 64, true, true, false, -60);
	ablauf_am_kabel_gestartet(&g.a);
	warten(1.0);
	befehle_vergessen();
	ablauf_zustand(&g.a, 64, false, false, false, -60);
	PRUEFE(befehl_kam(BEFEHL_AUSSCHALTEN));
}

static void voll_in_der_sicht(void)
{
	starten(false);
	ablauf_zustand(&g.a, 100, true, false, true, -60);
	ablauf_am_kabel_gestartet(&g.a);
	sicht_t s;
	ablauf_sicht(&g.a, &s);
	PRUEFE_GLEICH(s.seite, SEITE_LADEN);
	PRUEFE(s.voll);
	PRUEFE_GLEICH(s.akku, 100);
}

static void zwoelf_stunden_am_kabel_schlafen_weiter(void)
{
	starten(false);
	ablauf_zustand(&g.a, 64, true, true, false, -60);
	warten(181.0);
	PRUEFE(g.a.schlaeft);
	befehle_vergessen();
	g.jetzt += SCHLAF_AUS_MS;
	ablauf_schlafmessung(&g.a, 0, g.jetzt);
	PRUEFE(!befehl_kam(BEFEHL_AUSSCHALTEN));
	PRUEFE(g.a.am_kabel);
}

static void akku_leer_sichert_und_geht_aus(void)
{
	starten(false);
	warten(1.0);
	befehle_vergessen();
	for (int i = 0; i < AKKU_LEER_FOLGE - 1; i++) ablauf_zustand(&g.a, 0, false, false, false, -60);
	ablauf_zustand(&g.a, 3, false, false, false, -60); /* Erholung: zählt von vorn */
	for (int i = 0; i < AKKU_LEER_FOLGE - 1; i++) ablauf_zustand(&g.a, 0, false, false, false, -60);
	PRUEFE_GLEICH(g.a.seite, SEITE_WIEGEN);
	ablauf_zustand(&g.a, 0, false, false, false, -60);
	PRUEFE_GLEICH(g.a.seite, SEITE_AKKU_LEER);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL); /* lässt sich nicht wegdrücken */
	PRUEFE_GLEICH(g.a.seite, SEITE_AKKU_LEER);
	warten(AKKU_LEER_ZEIGEN_MS / 1000.0 - 0.5);
	PRUEFE(!befehl_kam(BEFEHL_AUSSCHALTEN));
	warten(1.0);
	PRUEFE(befehl_kam(BEFEHL_SICHERN_NULLPUNKT));
	PRUEFE(befehl_kam(BEFEHL_AUSSCHALTEN));
}

static void akku_leer_am_kabel_nie(void)
{
	starten(false);
	for (int i = 0; i < 2 * AKKU_LEER_FOLGE; i++) ablauf_zustand(&g.a, 0, true, true, false, -60);
	PRUEFE_GLEICH(g.a.seite, SEITE_WIEGEN);
	PRUEFE(!befehl_kam(BEFEHL_AUSSCHALTEN));
}

static int befehle_zaehlen(befehl_t b)
{
	befehle_holen();
	int n = 0;
	for (int i = 0; i < g.anzahl_befehle; i++) n += g.befehle[i] == b;
	return n;
}

/* Etwas lehnt eine Minute am Knopf, wie die Plattform es weitergibt
 * (main/geraet.c): Ereignisse des Knopfs werden Eingaben. */
static void knopf_halten(double sekunden)
{
	knopf_t k;
	knopf_start(&k);
	int n = (int)(sekunden * TAKT + 0.5);
	for (int i = 0; i < n; i++) {
		warten(1.0 / TAKT);
		knopf_ereignis_t e = knopf_takt(&k, true, g.jetzt);
		if (e == KNOPF_AUS) ablauf_eingabe(&g.a, EINGABE_KNOPF_AUS, 0, NULL);
		else if (e != KNOPF_NICHTS) ablauf_eingabe(&g.a, e == KNOPF_LANG ? EINGABE_KNOPF_LANG : EINGABE_KNOPF, 0, NULL);
	}
}

static void dauerdruck_ohne_usb_einmal_aus(void)
{
	starten(false);
	warten(1.0);
	befehle_vergessen();
	knopf_halten(60.0);
	PRUEFE_GLEICH(befehle_zaehlen(BEFEHL_AUSSCHALTEN), 1);
	PRUEFE_GLEICH(befehle_zaehlen(BEFEHL_WECKEN), 0);
}

static void dauerdruck_am_kabel_schlaeft_durch(void)
{
	starten(false);
	ablauf_zustand(&g.a, 64, true, true, false, -60);
	warten(1.0);
	befehle_vergessen();
	knopf_halten(60.0);
	PRUEFE_GLEICH(befehle_zaehlen(BEFEHL_AUSSCHALTEN), 0);
	PRUEFE_GLEICH(befehle_zaehlen(BEFEHL_SCHLAFEN), 1);
	PRUEFE_GLEICH(befehle_zaehlen(BEFEHL_WECKEN), 0);
	PRUEFE(g.a.schlaeft);
	PRUEFE(g.a.am_kabel);
}

static void laststaenderung_haelt_wach(void)
{
	starten(false);
	warten(150.0);
	g.last = 50;
	warten(150.0);
	PRUEFE(!befehl_kam(BEFEHL_SCHLAFEN));
}

static void kochen_haelt_wach(void)
{
	starten(true);
	verbinden();
	stand_kochen(2, 0, "Teig ruhen lassen.");
	warten(600.0);
	PRUEFE(!befehl_kam(BEFEHL_SCHLAFEN));
}

static void wacht_ab_20g_auf(void)
{
	starten(false);
	warten(181.0);
	PRUEFE(g.a.schlaeft);
	befehle_vergessen();
	/* Unter der Schwelle schläft sie weiter; die Schwelle liegt um
	 * Rauschen und Wanderung unter 20 g. */
	PRUEFE(SCHLAF_WECKEN_G > 10.0f && SCHLAF_WECKEN_G < SCHLAF_WECKEN_AB_G - 2.0f);
	g.last = SCHLAF_WECKEN_G - 3.0f;
	warten(5.0);
	PRUEFE(!befehl_kam(BEFEHL_WECKEN));
	/* 20 g wecken auch, wenn der eine Wert der Prüfmessung nach unten
	 * rauscht und der Nullpunkt gewandert ist. */
	g.last = SCHLAF_WECKEN_AB_G - ZELLE_RAUSCHEN_SS_G_640HZ / 2.0f - SCHLAF_WANDERUNG_G;
	warten(1.0);
	PRUEFE(befehl_kam(BEFEHL_WECKEN));
	PRUEFE(!g.a.schlaeft);
}

/* Platte lernen über die Einstellungen: Träger, dann die Platte. Beides
 * wird gesichert; eine unruhige Platte nicht. */
static void platte_lernen_in_den_einstellungen(void)
{
	starten(false);
	warten(2.0);
	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_TRAEGER_LERNEN, 0, NULL);
	PRUEFE(befehl_kam(BEFEHL_SICHERN_ABGLEICH));
	g.last = 477.0;
	warten(1.5);
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_PLATTE_LERNEN, 0, NULL);
	PRUEFE(befehl_kam(BEFEHL_SICHERN_ABGLEICH));
	PRUEFE_GLEICH(waage_platten(&g.w), 1);
	/* Ein Stoß gegen die Platte: Unruhig wird nichts gelernt. */
	for (int i = 0; i < 6; i++)
		waage_messung(&g.w, 100000 + (int32_t)lround((477.0 + 80.0 * sin(i * 2.0)) / WAAGE_FAKTOR_NENN), false);
	PRUEFE(!g.w.stabil);
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_PLATTE_LERNEN, 0, NULL);
	PRUEFE(!befehl_kam(BEFEHL_SICHERN_ABGLEICH));
	PRUEFE_GLEICH(waage_platten(&g.w), 1);
}

/* Die Seite Platten lernen in den Einstellungen: erst der Träger, dann die
 * Platten; eine Platte 100 g neben einer gelernten lehnt sie ab und sagt es
 * in der Sicht. */
static void platten_lernen_seite(void)
{
	starten(false);
	warten(2.0);
	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 4, NULL);
	sicht_t s;
	ablauf_sicht(&g.a, &s);
	PRUEFE(s.platten_lernen);
	PRUEFE_GLEICH(s.platten_schritt, 0);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	ablauf_sicht(&g.a, &s);
	PRUEFE_GLEICH(s.platten_schritt, 1);
	g.last = 477.0;
	warten(1.5);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	ablauf_sicht(&g.a, &s);
	PRUEFE_GLEICH(s.platte_ergebnis, PLATTE_NEU);
	PRUEFE_GLEICH(s.platten_anzahl, 1);
	PRUEFE(s.platten_g[0] >= 476 && s.platten_g[0] <= 478);
	g.last = 577.0;
	warten(1.5);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	ablauf_sicht(&g.a, &s);
	PRUEFE_GLEICH(s.platte_ergebnis, PLATTE_ZU_NAH);
	PRUEFE_GLEICH(s.platten_anzahl, 1);
	/* Drehen auf "Fertig", Drücken: zurück zur Liste. */
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	ablauf_sicht(&g.a, &s);
	PRUEFE(!s.platten_lernen);
	PRUEFE_GLEICH(s.seite, SEITE_EINSTELLUNGEN);
}

static void knopf_weckt_ohne_tara(void)
{
	starten(false);
	g.last = 300;
	warten(181.0);
	PRUEFE(g.a.schlaeft);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(befehl_kam(BEFEHL_WECKEN));
	PRUEFE(!g.w.tara_aktiv);
}

static void nach_zwoelf_stunden_aus(void)
{
	starten(false);
	warten(181.0);
	befehle_vergessen();
	for (int i = 0; i < 12 * 3600; i++) {
		g.jetzt += 1000;
		ablauf_schlafmessung(&g.a, 0.0f, g.jetzt);
		if (i == 11 * 3600) PRUEFE(!befehl_kam(BEFEHL_AUSSCHALTEN));
	}
	PRUEFE(befehl_kam(BEFEHL_AUSSCHALTEN));
}

/* --- Aktualisieren --------------------------------------------------------- */

/* Verbunden, Styr hält 1.0.1 bereit, seit 61 s hat niemand gedrückt. */
static void neue_fassung_bereit(void)
{
	starten(true);
	verbinden();
	ablauf_zustand(&g.a, 80, false, false, false, -60);
	stand_leer("1.0.1");
	g.a.beruehrt_ms = g.jetzt;
	warten(61.0);
}

/* Einstellungen › Fassung antippen. */
static void am_geraet_bestaetigen(void)
{
	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 5, NULL);
	warten(0.1);
}

/* 02:30 Uhr in Mitteleuropa, im Winter. */
static void nachts(void)
{
	int64_t s;
	http_datum_lesen("Fri, 18 Dec 2026 01:30:00 GMT", &s);
	ablauf_uhr(&g.a, s);
}

static void tagsueber(void)
{
	int64_t s;
	http_datum_lesen("Fri, 18 Dec 2026 11:30:00 GMT", &s);
	ablauf_uhr(&g.a, s);
}

static void aktualisieren_nur_auf_wunsch(void)
{
	neue_fassung_bereit();
	tagsueber();
	warten(5.0);
	/* Tagsüber lädt die Waage nicht von selbst, sie bietet an. */
	PRUEFE(!befehl_kam(BEFEHL_AKTUALISIEREN));
	sicht_t s;
	ablauf_sicht(&g.a, &s);
	PRUEFE(s.ota_angebot != NULL && strcmp(s.ota_angebot, "1.0.1") == 0);
	am_geraet_bestaetigen();
	PRUEFE(befehl_kam(BEFEHL_AKTUALISIEREN));
	PRUEFE_GLEICH(g.a.seite, SEITE_AKTUALISIEREN);
}

static void aktualisieren_nachts_im_leerlauf(void)
{
	neue_fassung_bereit();
	nachts();
	warten(0.1);
	PRUEFE(befehl_kam(BEFEHL_AKTUALISIEREN));
	/* Nachts, aber jemand hat eben gedrückt. */
	neue_fassung_bereit();
	nachts();
	ablauf_eingabe(&g.a, EINGABE_BERUEHRT, 0, NULL);
	warten(30.0);
	PRUEFE(!g.a.ota_laeuft);
	warten(31.0);
	PRUEFE(g.a.ota_laeuft);
}

static void aktualisieren_nicht_wenn(void)
{
	/* Gewünscht, je eine Bedingung verletzt. */
	neue_fassung_bereit();
	g.a.ota_gewuenscht = true;
	PRUEFE(ablauf_aktualisieren_erlaubt(&g.a));

	stand_leer("1.0.0");
	warten(0.1);
	PRUEFE(!ablauf_aktualisieren_erlaubt(&g.a)); /* gleiche Fassung */
	PRUEFE(!g.a.ota_gewuenscht);
	stand_leer("0.9.9");
	g.a.ota_gewuenscht = true;
	PRUEFE(!ablauf_aktualisieren_erlaubt(&g.a)); /* ältere Fassung */
	stand_leer("1.0.1");
	g.a.ota_gewuenscht = true;
	PRUEFE(ablauf_aktualisieren_erlaubt(&g.a));

	stand_kochen(1, 0, "Pizzateig");
	PRUEFE(!ablauf_aktualisieren_erlaubt(&g.a)); /* jemand kocht */
	stand_leer("1.0.1");
	g.a.ota_gewuenscht = true;

	g.last = 2.5;
	warten(1.0);
	g.a.ota_laeuft = false;
	PRUEFE(!ablauf_aktualisieren_erlaubt(&g.a)); /* Platte nicht leer */
	PRUEFE_GLEICH(g.a.ota_grund, OTA_GRUND_PLATTE);
	g.last = 0;
	warten(1.0);
	g.a.ota_laeuft = false;

	ablauf_zustand(&g.a, OTA_AKKU_MIN - 1, false, false, false, -60);
	PRUEFE(!ablauf_aktualisieren_erlaubt(&g.a)); /* Akku zu schwach */
	ablauf_zustand(&g.a, OTA_AKKU_MIN - 1, true, false, false, -60);
	PRUEFE(ablauf_aktualisieren_erlaubt(&g.a)); /* am Netzteil */
	ablauf_zustand(&g.a, OTA_AKKU_MIN, false, false, false, -60);
	PRUEFE(ablauf_aktualisieren_erlaubt(&g.a));

	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	PRUEFE(!ablauf_aktualisieren_erlaubt(&g.a)); /* ein Menü ist offen */
	ablauf_eingabe(&g.a, EINGABE_SCHLIESSEN, 0, NULL);

	ablauf_kanal(&g.a, false);
	PRUEFE(!ablauf_aktualisieren_erlaubt(&g.a)); /* kein Styr */
}

static void aktualisieren_bricht_ab(void)
{
	neue_fassung_bereit();
	am_geraet_bestaetigen();
	PRUEFE(g.a.ota_laeuft);
	g.last = 150;
	warten(0.5);
	PRUEFE(befehl_kam(BEFEHL_AKTUALISIEREN_ABBRECHEN));
	PRUEFE(!g.a.ota_laeuft);

	neue_fassung_bereit();
	am_geraet_bestaetigen();
	PRUEFE(g.a.ota_laeuft);
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(befehl_kam(BEFEHL_AKTUALISIEREN_ABBRECHEN));
	PRUEFE(!g.w.tara_aktiv);
	/* Wer abbricht, will nicht gleich wieder. */
	warten(70.0);
	PRUEFE(!g.a.ota_laeuft);

	/* Jemand fängt am Telefon zu kochen an. */
	neue_fassung_bereit();
	am_geraet_bestaetigen();
	befehle_vergessen();
	stand_kochen(1, 0, "Pizzateig");
	warten(0.1);
	PRUEFE(befehl_kam(BEFEHL_AKTUALISIEREN_ABBRECHEN));
}

static void abriss_spaeter_wieder(void)
{
	neue_fassung_bereit();
	am_geraet_bestaetigen();
	ablauf_ota_spaeter(&g.a);
	befehle_vergessen();
	/* Jemand benutzt die Waage weiter, sie schläft nicht ein. */
	for (int i = 0; i < 9; i++) {
		warten(60.0);
		ablauf_eingabe(&g.a, EINGABE_BERUEHRT, 0, NULL);
	}
	PRUEFE(!befehl_kam(BEFEHL_AKTUALISIEREN));
	warten(61.0);
	PRUEFE(befehl_kam(BEFEHL_AKTUALISIEREN));
}

static void gescheiterte_fassung_erst_nach_24h(void)
{
	neue_fassung_bereit();
	nachts();
	ablauf_ota_gescheitert(&g.a, "1.0.1");
	PRUEFE(!ablauf_aktualisieren_erlaubt(&g.a));
	/* Die Waage war wach und unberührt, nur die Zeit ist vergangen. */
	g.jetzt += 23u * 3600u * 1000u;
	nachts();
	g.a.beruehrt_ms = g.jetzt - 61000u;
	g.a.aktiv_ms = g.jetzt;
	warten(1.0);
	PRUEFE(!g.a.ota_laeuft);
	g.jetzt += 3600u * 1000u;
	nachts();
	g.a.beruehrt_ms = g.jetzt - 61000u;
	g.a.aktiv_ms = g.jetzt;
	warten(0.1);
	PRUEFE(g.a.ota_laeuft);
	/* Eine neuere Fassung gleich. */
	neue_fassung_bereit();
	ablauf_ota_gescheitert(&g.a, "1.0.1");
	stand_leer("1.0.2");
	g.a.ota_gewuenscht = true;
	PRUEFE(ablauf_aktualisieren_erlaubt(&g.a));
}

static void nachts_aus_dem_schlaf(void)
{
	neue_fassung_bereit();
	tagsueber();
	ablauf_kanal(&g.a, false);
	warten(3 * 60.0);
	PRUEFE(g.a.schlaeft);
	befehle_vergessen();
	/* Am Tag weckt die neue Fassung niemanden. */
	for (int i = 0; i < 10; i++) {
		g.jetzt += 1000;
		ablauf_schlafmessung(&g.a, 0.0f, g.jetzt);
	}
	PRUEFE(!befehl_kam(BEFEHL_NACHTS_WECKEN));
	nachts();
	g.jetzt += 1000;
	ablauf_schlafmessung(&g.a, 0.0f, g.jetzt);
	PRUEFE(befehl_kam(BEFEHL_NACHTS_WECKEN));
	PRUEFE(!befehl_kam(BEFEHL_WECKEN)); /* Anzeige bleibt aus */
	PRUEFE(!g.a.schlaeft);
	/* Styr kommt, die Fassung wird geladen. */
	verbinden();
	stand_leer("1.0.1");
	warten(0.1);
	PRUEFE(g.a.ota_laeuft);
	/* Ein Druck weckt die Anzeige und bricht ab. */
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(befehl_kam(BEFEHL_WECKEN));
	PRUEFE(befehl_kam(BEFEHL_AKTUALISIEREN_ABBRECHEN));

	/* Ohne Styr schläft sie nach drei Minuten wieder ein und versucht es
	 * frühestens drei Stunden später noch einmal. */
	neue_fassung_bereit();
	ablauf_kanal(&g.a, false);
	nachts();
	warten(3 * 60.0);
	g.jetzt += 1000;
	ablauf_schlafmessung(&g.a, 0.0f, g.jetzt);
	PRUEFE(g.a.nachts_wach);
	warten(3 * 60.0 + 1);
	PRUEFE(g.a.schlaeft);
	befehle_vergessen();
	for (int i = 0; i < 60; i++) {
		g.jetzt += 1000;
		ablauf_schlafmessung(&g.a, 0.0f, g.jetzt);
	}
	PRUEFE(!befehl_kam(BEFEHL_NACHTS_WECKEN));
}

static void neue_fassung_erst_bestaetigen_wenn_alles_laeuft(void)
{
	starten(true);
	ablauf_neue_fassung(&g.a);
	warten(1.0);
	PRUEFE(!befehl_kam(BEFEHL_FASSUNG_BESTAETIGEN));
	ablauf_anzeige_laeuft(&g.a);
	warten(1.0);
	PRUEFE(!befehl_kam(BEFEHL_FASSUNG_BESTAETIGEN)); /* Wandler ja, Styr fehlt */
	verbinden();
	warten(0.1);
	PRUEFE(befehl_kam(BEFEHL_FASSUNG_BESTAETIGEN));
	PRUEFE(!befehl_kam(BEFEHL_NEUSTART));

	/* Styr kommt nicht: nach fünf Minuten Neustart, der Bootloader nimmt
	 * die alte. Bis dahin schläft die Waage nicht ein. */
	starten(true);
	ablauf_neue_fassung(&g.a);
	ablauf_anzeige_laeuft(&g.a);
	warten(4 * 60.0);
	PRUEFE(!g.a.schlaeft);
	PRUEFE(!befehl_kam(BEFEHL_NEUSTART));
	warten(61.0);
	PRUEFE(befehl_kam(BEFEHL_NEUSTART));
	PRUEFE(!befehl_kam(BEFEHL_FASSUNG_BESTAETIGEN));
}

/* --- Listen, die sich von selbst ändern -------------------------------------- */

static void kochen_zutat_am_telefon_gestrichen(void)
{
	starten(true);
	verbinden();
	warten(1.0);
	stand_kochen(2, 3, "Mehl, Salz und Hefe abwiegen.");
	warten(1.0);
	/* Mehl gewogen, Hefe gewählt. Dann streicht jemand das Mehl. */
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);
	stand_t s = g.a.stand;
	s.nr = nr++;
	s.kochen.anzahl_wiegen = 2;
	memmove(&s.kochen.wiegen[0], &s.kochen.wiegen[1], 2 * sizeof(s.kochen.wiegen[0]));
	ablauf_stand(&g.a, &s);
	sicht_t v;
	ablauf_sicht(&g.a, &v);
	PRUEFE_TEXT(v.zutat, "Hefe");
	PRUEFE(!g.a.lokal_erledigt[0] && !g.a.lokal_erledigt[1]);
	/* Fällt auch die Hefe weg, ist Salz dran, und der Druck von eben zählt
	 * nicht dafür. */
	warten(1.0);
	char m[8][MELDUNG_MAX];
	post_abholen(m, 8);
	s.nr = nr++;
	s.kochen.anzahl_wiegen = 1;
	ablauf_stand(&g.a, &s);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	ablauf_sicht(&g.a, &v);
	PRUEFE_TEXT(v.zutat, "Salz");
	PRUEFE_TEXT(v.hinweis, "Das ist nicht mehr da");
	PRUEFE_GLEICH(post_abholen(m, 8), 0);
	warten(1.0);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(post_abholen(m, 8) >= 1 && strstr(m[0], "\"zutat\":\"z-salz\"") != NULL);
}

static void kochen_am_telefon_geblaettert(void)
{
	char m[8][MELDUNG_MAX];
	starten(true);
	verbinden();
	warten(1.0);
	stand_kochen(4, 0, "Kneten.");
	warten(1.0);
	post_abholen(m, 8);
	/* Das Telefon blättert auf Seite 5, im selben Moment drückt jemand
	 * hier Weiter: Er meinte Seite 4, und Styr weiß, dass das schon ist. */
	stand_kochen(5, 0, "Ruhen lassen.");
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(post_abholen(m, 8), 1);
	PRUEFE(strstr(m[0], "\"seite\":4") != NULL);
	/* Hier geblättert darf es schnell weitergehen. */
	warten(1.0);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	post_abholen(m, 8);
	stand_kochen(6, 0, "Backen.");
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(post_abholen(m, 8), 1);
	PRUEFE(strstr(m[0], "\"seite\":6") != NULL);
	/* Am Telefon beendet: Der Druck tariert nicht die Küchenwaage. */
	warten(1.0);
	g.last = 100;
	warten(1.5);
	stand_leer("1.0.0");
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	warten(1.0);
	PRUEFE_GLEICH(g.w.gramm, 100);
	sicht_t v;
	ablauf_sicht(&g.a, &v);
	PRUEFE_TEXT(v.hinweis, "Das ist nicht mehr da");
	/* Und umgekehrt: Tara auf Wiegen, da beginnt das Kochen. */
	stand_kochen(4, 0, "Kneten.");
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(post_abholen(m, 8), 0);
	warten(1.0);
	PRUEFE_GLEICH(g.w.gramm, 0);
}

static void werkzeuge_wenn_kochen_beginnt(void)
{
	starten(true);
	verbinden();
	warten(1.0);
	ablauf_eingabe(&g.a, EINGABE_WERKZEUGE, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 20, NULL); /* Fertig */
	stand_kochen(2, 1, "Mehl abwiegen.");
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(g.a.koch_skalierung, 100);
	PRUEFE_GLEICH(g.a.seite, SEITE_KOCHEN_ZIEL);
}

static void wlan_liste_haelt_die_auswahl(void)
{
	starten(false);
	warten(1.0);
	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 2, NULL);
	/* Noch sucht sie, der Fokus steht auf "Abbrechen". Wer es drückt, will
	 * nicht ins erste offene Netz. */
	warten(1.0);
	wlan_netz_t netze[3] = {{"Gast", -50, true}, {"Zuhause", -55, false}, {"Nachbar", -80, false}};
	ablauf_wlan_liste(&g.a, netze, 3);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_EINSTELLUNGEN);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 2, NULL);
	ablauf_wlan_liste(&g.a, netze, 3);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);
	wlan_netz_t neu[3] = {{"Cafe", -40, true}, {"Gast", -50, true}, {"Zuhause", -55, false}};
	ablauf_wlan_liste(&g.a, neu, 3);
	PRUEFE_GLEICH(g.a.auswahl, 2);
	/* Ein Tipp auf die zweite Zeile meinte noch "Zuhause", nicht "Gast". */
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 1, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_KENNWORT);
	PRUEFE_TEXT(g.a.ssid, "Zuhause");
	ablauf_eingabe(&g.a, EINGABE_SCHLIESSEN, 0, NULL);
	/* "Neu suchen" bleibt "Neu suchen". */
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 9, NULL);
	ablauf_wlan_liste(&g.a, neu, 1);
	PRUEFE_GLEICH(g.a.auswahl, 2);
	/* Eine späte Liste verstellt keine andere Seite. */
	ablauf_eingabe(&g.a, EINGABE_SCHLIESSEN, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 5, NULL);
	ablauf_wlan_liste(&g.a, neu, 1);
	PRUEFE_GLEICH(g.a.auswahl, 5);
}

/* --- Einrichten und Abgleich ------------------------------------------------- */

static void einrichten_am_geraet(void)
{
	starten(false);
	warten(1.0);
	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_EINSTELLUNGEN);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 2, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_WLAN);
	PRUEFE(befehl_kam(BEFEHL_WLAN_SUCHEN));
	wlan_netz_t netze[2] = {{"Gast", -70, true}, {"Zuhause", -55, false}};
	ablauf_wlan_liste(&g.a, netze, 2);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_KENNWORT);
	PRUEFE_TEXT(g.a.ssid, "Zuhause");
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "geheim");
	PRUEFE_GLEICH(g.a.seite, SEITE_VERBINDEN);
	PRUEFE(befehl_kam(BEFEHL_WLAN_VERBINDEN));
	ablauf_wlan_ergebnis(&g.a, false, "Kennwort falsch");
	PRUEFE_GLEICH(g.a.seite, SEITE_KENNWORT);
	PRUEFE_TEXT(g.a.fehler, "Kennwort falsch");
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "richtig");
	ablauf_wlan_ergebnis(&g.a, true, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_ADRESSE);
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "styr.lan");
	PRUEFE_GLEICH(g.a.seite, SEITE_ADRESSE);
	PRUEFE(g.a.fehler[0] != '\0');
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "http://192.168.1.20:8080");
	PRUEFE_GLEICH(g.a.seite, SEITE_KOPPELCODE);
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "ABC");
	PRUEFE_TEXT(g.a.fehler, "Der Code hat zehn Zeichen");
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "abcde-fgh23");
	PRUEFE(befehl_kam(BEFEHL_KOPPELN));
	PRUEFE_TEXT(g.a.code, "ABCDEFGH23");
	ablauf_koppel_ergebnis(&g.a, false, "Der Code gilt nicht mehr");
	PRUEFE_TEXT(g.a.fehler, "Der Code gilt nicht mehr");
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "abcde-fgh23");
	ablauf_koppel_ergebnis(&g.a, true, "K\xC3\xBC" "che");
	PRUEFE_GLEICH(g.a.seite, SEITE_GEKOPPELT);
	PRUEFE(g.a.gekoppelt);
	warten(3.5);
	PRUEFE_GLEICH(g.a.seite, SEITE_WIEGEN);
}

/* --- Zertifikat ------------------------------------------------------------ */

static const uint8_t ABDRUCK[ABDRUCK_LAENGE] = {
	0x3f, 0x2a, 0x9c, 0x11, 0x07, 0xbe, 0xd4, 0xe0, 0x5b, 0x88, 0x61, 0xc3, 0xfa, 0x02, 0x4d, 0x97,
	0x19, 0xe6, 0x70, 0xab, 0x33, 0xc8, 0x5e, 0x04, 0x8d, 0x21, 0xb7, 0x6f, 0x92, 0x0c, 0xe5, 0x4a,
};

/* Bis zur Adresse eingerichtet, dann eine https-Adresse eingegeben. */
static void bis_zur_pruefung(void)
{
	starten(false);
	warten(1.0);
	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 2, NULL);
	wlan_netz_t netz = {"Zuhause", -55, true};
	ablauf_wlan_liste(&g.a, &netz, 1);
	warten(0.5);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	ablauf_wlan_ergebnis(&g.a, true, NULL);
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "https://styr.lan:8443");
}

static void abdruck_in_gruppen(void)
{
	char t[ABDRUCK_TEXT];
	abdruck_text(ABDRUCK, t, sizeof(t));
	PRUEFE_TEXT(t, "3F2A 9C11 07BE D4E0\n5B88 61C3 FA02 4D97\n19E6 70AB 33C8 5E04\n8D21 B76F 920C E54A");
}

static void eigene_ca_bestaetigt(void)
{
	bis_zur_pruefung();
	/* Erst prüfen, nichts koppeln. */
	PRUEFE(befehl_kam(BEFEHL_ZERTIFIKAT_PRUEFEN));
	PRUEFE(!befehl_kam(BEFEHL_KOPPELN));
	PRUEFE_GLEICH(g.a.seite, SEITE_ADRESSE);
	PRUEFE(g.a.beschaeftigt);
	ablauf_zertifikat_geprueft(&g.a, PRUEFUNG_EIGENE_CA, ABDRUCK);
	PRUEFE_GLEICH(g.a.seite, SEITE_ZERTIFIKAT);
	sicht_t s;
	ablauf_sicht(&g.a, &s);
	PRUEFE(strncmp(s.abdruck, "3F2A 9C11", 9) == 0);
	/* Der Knopf bestätigt. */
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(befehl_kam(BEFEHL_ZERTIFIKAT_ANNEHMEN));
	PRUEFE_GLEICH(g.a.seite, SEITE_KOPPELCODE);
	PRUEFE(!g.a.ca_gespeichert);
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "abcde-fgh23");
	PRUEFE(befehl_kam(BEFEHL_KOPPELN));
	ablauf_koppel_ergebnis(&g.a, true, "K\xC3\xBC" "che");
	/* Erst mit dem Schlüssel gilt die CA für alles Weitere. */
	PRUEFE(g.a.ca_gespeichert);
	PRUEFE_GLEICH(g.a.seite, SEITE_GEKOPPELT);
}

static void eigene_ca_abgelehnt(void)
{
	bis_zur_pruefung();
	ablauf_zertifikat_geprueft(&g.a, PRUEFUNG_EIGENE_CA, ABDRUCK);
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_SCHLIESSEN, 0, NULL);
	PRUEFE(befehl_kam(BEFEHL_ZERTIFIKAT_VERWERFEN));
	PRUEFE(!befehl_kam(BEFEHL_ZERTIFIKAT_ANNEHMEN));
	PRUEFE_GLEICH(g.a.seite, SEITE_ADRESSE);
	PRUEFE(!g.a.ca_bestaetigt);
	PRUEFE(!g.a.ca_gespeichert);
	/* Wer danach doch koppelt, muss neu prüfen lassen. */
	befehle_vergessen();
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "https://styr.lan:8443");
	PRUEFE(befehl_kam(BEFEHL_ZERTIFIKAT_PRUEFEN));
	PRUEFE(!befehl_kam(BEFEHL_KOPPELN));
}

static void oeffentliches_zertifikat_ohne_frage(void)
{
	bis_zur_pruefung();
	ablauf_zertifikat_geprueft(&g.a, PRUEFUNG_OEFFENTLICH, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_KOPPELCODE);
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "abcde-fgh23");
	ablauf_koppel_ergebnis(&g.a, true, "K\xC3\xBC" "che");
	PRUEFE(!g.a.ca_gespeichert);
	/* http fragt gar nicht erst. */
	starten(false);
	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	g.a.menue = SEITE_ADRESSE;
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "http://styr.lan:8080");
	PRUEFE_GLEICH(g.a.seite, SEITE_KOPPELCODE);
	PRUEFE(!befehl_kam(BEFEHL_ZERTIFIKAT_PRUEFEN));
}

static void zertifikat_nicht_pruefbar(void)
{
	bis_zur_pruefung();
	ablauf_zertifikat_geprueft(&g.a, PRUEFUNG_OHNE_CA, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_ADRESSE);
	PRUEFE_TEXT(g.a.fehler, "Zertifikat nicht pr\xC3\xBC" "fbar");
	PRUEFE(!g.a.beschaeftigt);
	/* Eine eigene CA ohne Fingerabdruck gibt es nicht. */
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "https://styr.lan:8443");
	ablauf_zertifikat_geprueft(&g.a, PRUEFUNG_EIGENE_CA, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_ADRESSE);
	ablauf_eingabe(&g.a, EINGABE_TEXT, 0, "https://styr.lan:8443");
	ablauf_zertifikat_geprueft(&g.a, PRUEFUNG_KEINE_VERBINDUNG, NULL);
	PRUEFE_TEXT(g.a.fehler, "Styr antwortet nicht");
}

static void gewechseltes_zertifikat(void)
{
	starten(true);
	ablauf_ca_gespeichert(&g.a, true);
	verbinden();
	g.last = 100;
	warten(2.0);
	/* Styr zeigt plötzlich eine andere CA: der Kanal kommt nicht durch. */
	ablauf_kanal(&g.a, false);
	ablauf_zertifikat_abgelehnt(&g.a);
	PRUEFE_GLEICH(g.a.seite, SEITE_ZERTIFIKAT_FEHLER);
	sicht_t s;
	ablauf_sicht(&g.a, &s);
	PRUEFE_GLEICH(s.zertifikat, ZERTIFIKAT_GEAENDERT);
	/* Nichts geht mehr an Styr, auch nicht nach erneutem Verbinden des
	 * Kanals im Ablauf ohne Erfolg. */
	ablauf_eingabe(&g.a, EINGABE_SCHLIESSEN, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_WIEGEN);
	warten(0.2);
	PRUEFE_GLEICH(g.a.meldung, MELDUNG_ZERTIFIKAT);
	ablauf_eingabe(&g.a, EINGABE_ANBIETEN, 0, NULL);
	char m[4][MELDUNG_MAX];
	PRUEFE_GLEICH(post_abholen(m, 4), 0);
	/* Der nächste Versuch des Kanals scheitert genauso: die Seite kommt
	 * nicht bei jedem Versuch wieder. */
	ablauf_zertifikat_abgelehnt(&g.a);
	PRUEFE_GLEICH(g.a.seite, SEITE_WIEGEN);
	/* Der Weg zum neuen Koppeln. */
	g.a.menue = SEITE_ZERTIFIKAT_FEHLER;
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_ADRESSE);

	/* Ohne gespeicherte CA heißt dieselbe Ablehnung: ungültig. */
	starten(true);
	verbinden();
	ablauf_kanal(&g.a, false);
	ablauf_zertifikat_abgelehnt(&g.a);
	ablauf_sicht(&g.a, &s);
	PRUEFE_GLEICH(s.zertifikat, ZERTIFIKAT_UNGUELTIG);
	/* Kommt der Kanal wieder durch, passt das Zertifikat wieder. */
	ablauf_kanal(&g.a, true);
	warten(0.1);
	PRUEFE_GLEICH(g.a.seite, SEITE_WIEGEN);
	PRUEFE_GLEICH(g.a.meldung, MELDUNG_KEINE);
}

static void einstellungen_mit_knopf(void)
{
	starten(false);
	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);       /* Helligkeit ändern */
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 2, NULL);
	PRUEFE_GLEICH(g.a.einst.helligkeit, 80);
	PRUEFE(befehl_kam(BEFEHL_HELLIGKEIT));
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 5, NULL);
	PRUEFE_GLEICH(g.a.einst.helligkeit, 100);
	ablauf_eingabe(&g.a, EINGABE_KNOPF, 0, NULL);       /* fertig mit dem Wert */
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 1, NULL);      /* nächste Zeile */
	ablauf_eingabe(&g.a, EINGABE_PLUS, 1, NULL);
	PRUEFE_GLEICH(g.a.einst.schlaf_min, 4);
	PRUEFE(befehl_kam(BEFEHL_SICHERN_EINSTELLUNGEN));
	ablauf_eingabe(&g.a, EINGABE_SCHLIESSEN, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_WIEGEN);
}

static void abgleich_am_geraet(void)
{
	starten(false);
	g.faktor_wahr = WAAGE_FAKTOR_NENN * 0.97;
	warten(2.0);
	ablauf_eingabe(&g.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	ablauf_eingabe(&g.a, EINGABE_ZEILE, 3, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_ABGLEICH_LEER);
	ablauf_eingabe(&g.a, EINGABE_WEITER, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_ABGLEICH_GEWICHT);
	ablauf_eingabe(&g.a, EINGABE_DREHEN, 10, NULL); /* 1000 + 10 × 100 g */
	PRUEFE_GLEICH(g.a.abgleich_g, 2000);
	g.last = 2000;
	warten(2.0);
	ablauf_eingabe(&g.a, EINGABE_WEITER, 0, NULL);
	PRUEFE_GLEICH(g.a.seite, SEITE_ABGLEICH_FERTIG);
	PRUEFE(befehl_kam(BEFEHL_SICHERN_ABGLEICH));
	g.last = 3000;
	warten(1.5);
	PRUEFE_GLEICH(g.w.gramm, 3000);
}

static void tipp_auf_die_zahl_ist_tara(void)
{
	starten(false);
	g.last = 180;
	warten(2.0);
	ablauf_eingabe(&g.a, EINGABE_TARA, 0, NULL);
	warten(0.2);
	PRUEFE_GLEICH(g.w.gramm, 0);
	PRUEFE(g.w.tara_aktiv);
}

int main(void)
{
	LAUF(kochschritt_zutat_fuer_zutat);
	LAUF(kochschritt_drehen_waehlt_zutat);
	LAUF(wiegen_drehen_bewegt_den_fokus);
	LAUF(kochschritt_am_telefon_abgehakt);
	LAUF(gewicht_nur_waehrend_gekocht_wird);
	LAUF(vorrat_auftrag_wird_angeboten);
	LAUF(vorrat_verfaellt);
	LAUF(angebot_ohne_auftrag);
	LAUF(ohne_styr_eine_kuechenwaage);
	LAUF(nicht_mehr_gekoppelt);
	LAUF(zu_schwer_vor_allem);
	LAUF(schlaeft_nach_drei_minuten);
	LAUF(laststaenderung_haelt_wach);
	LAUF(kochen_haelt_wach);
	LAUF(wacht_ab_20g_auf);
	LAUF(platte_lernen_in_den_einstellungen);
	LAUF(platten_lernen_seite);
	LAUF(knopf_weckt_ohne_tara);
	LAUF(nach_zwoelf_stunden_aus);
	LAUF(aktualisieren_nur_auf_wunsch);
	LAUF(aktualisieren_nachts_im_leerlauf);
	LAUF(aktualisieren_nicht_wenn);
	LAUF(aktualisieren_bricht_ab);
	LAUF(abriss_spaeter_wieder);
	LAUF(gescheiterte_fassung_erst_nach_24h);
	LAUF(nachts_aus_dem_schlaf);
	LAUF(neue_fassung_erst_bestaetigen_wenn_alles_laeuft);
	LAUF(kochen_zutat_am_telefon_gestrichen);
	LAUF(kochen_am_telefon_geblaettert);
	LAUF(werkzeuge_wenn_kochen_beginnt);
	LAUF(wlan_liste_haelt_die_auswahl);
	LAUF(einrichten_am_geraet);
	LAUF(abdruck_in_gruppen);
	LAUF(eigene_ca_bestaetigt);
	LAUF(eigene_ca_abgelehnt);
	LAUF(oeffentliches_zertifikat_ohne_frage);
	LAUF(zertifikat_nicht_pruefbar);
	LAUF(gewechseltes_zertifikat);
	LAUF(einstellungen_mit_knopf);
	LAUF(abgleich_am_geraet);
	LAUF(tipp_auf_die_zahl_ist_tara);
	LAUF(laedt_nur_beim_laden);
	LAUF(knopf_aus_ohne_usb);
	LAUF(knopf_aus_am_kabel_zeigt_laden);
	LAUF(kabel_weg_am_kabel_ist_aus);
	LAUF(kabel_weg_waehrend_der_ladeanzeige);
	LAUF(voll_in_der_sicht);
	LAUF(zwoelf_stunden_am_kabel_schlafen_weiter);
	LAUF(akku_leer_sichert_und_geht_aus);
	LAUF(akku_leer_am_kabel_nie);
	LAUF(dauerdruck_ohne_usb_einmal_aus);
	LAUF(dauerdruck_am_kabel_schlaeft_durch);
	return pruef_ende("test_ablauf");
}
