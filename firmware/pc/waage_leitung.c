/*
 * Die Waage ohne Gerät, zum Prüfen gegen ein echtes Styr: Kern mit
 * simulierter Wägezelle, Netz und Bedienung kommen zeilenweise über
 * stdin, was die Waage senden will und zeigt, geht nach stdout.
 * werkzeuge/aufnahme-pruefen.mjs sitzt dazwischen und spricht HTTP.
 *
 * stdin:
 *   zeit <ms>                 so viel Zeit vergeht, 40 Messungen je Sekunde
 *   last <g>                  liegt auf der Platte
 *   eingabe <nr> <wert> [text]   eingabe_t aus kern/ablauf.h
 *   kanal <0|1>
 *   stand <json>              ein Ereignis "stand"
 *   antwort <status> <json>   auf die letzte Meldung
 *   namen <ok> <json>         auf die letzte Suche
 *   sicht                     Seite, Gramm, gefüllter Knopf, Hinweis
 * stdout:
 *   gewicht <json>  melden <json>  suchen <pfad>  sicht <seite>|<g>|<knopf>|<hinweis>|<schritt>
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ablauf.h"

static waage_t waage;
static postausgang_t post;
static ablauf_t ablauf;
static kanal_t kanal;
static stand_t stand;
static uint32_t jetzt, saat = 7;
static double last;
static bool unterwegs;
static char unterwegs_id[MELDUNG_ID_LAENGE + 1];

static uint32_t zufall(void *ctx)
{
	(void)ctx;
	/* Jeder Lauf braucht andere ids, sonst kennt Styr sie schon. */
	saat = saat * 1664525u + 1013904223u;
	return saat ^ (saat >> 13);
}

static void takt(void)
{
	jetzt += 25;
	double rauschen = 0.1 * ((double)(zufall(NULL) % 2001) / 1000.0 - 1.0);
	waage_messung(&waage, (int32_t)lround(100000 + (last + rauschen) / WAAGE_FAKTOR_NENN), false);
	ablauf_takt(&ablauf, jetzt);
	char m[128];
	size_t n;
	if (ablauf_gewicht_abholen(&ablauf, m, sizeof(m), &n)) printf("gewicht %s\n", m);
	const post_eintrag_t *e = unterwegs ? NULL : post_faellig(&post, jetzt);
	if (e) {
		unterwegs = true;
		memcpy(unterwegs_id, e->id, sizeof(unterwegs_id));
		printf("melden %s\n", e->koerper);
	}
	befehl_t b;
	while (ablauf_befehl(&ablauf, &b)) {
		char pfad[AUFNAHME_PFAD_MAX];
		if (b == BEFEHL_NAMEN_SUCHEN && aufnahme_namen_pfad(pfad, sizeof(pfad), ablauf.auf.gesucht)) printf("suchen %s\n", pfad);
	}
}

int main(int argc, char **argv)
{
	static char z[64 * 1024];
	setvbuf(stdout, NULL, _IOLBF, 4096);
	if (argc > 1) saat = (uint32_t)strtoul(argv[1], NULL, 10);
	abgleich_t a = {.null_roh = 100000, .faktor = WAAGE_FAKTOR_NENN, .gueltig = true};
	waage_start(&waage, &a, 40.0f);
	post_start(&post, zufall, NULL);
	kanal_start(&kanal);
	einstellungen_t e = {.helligkeit = 60, .schlaf_min = 3};
	ablauf_start(&ablauf, &waage, &post, &e, "1.0.0", "testboard", true, "http://styr", 0);
	ablauf_zustand(&ablauf, 80, false, false, false, -60);

	while (fgets(z, sizeof(z), stdin)) {
		z[strcspn(z, "\r\n")] = '\0';
		char *rest = strchr(z, ' ');
		if (rest) *rest++ = '\0';
		else rest = z + strlen(z);
		if (strcmp(z, "zeit") == 0) {
			for (int ms = atoi(rest); ms > 0; ms -= 25) takt();
		} else if (strcmp(z, "last") == 0) {
			last = atof(rest);
		} else if (strcmp(z, "eingabe") == 0) {
			char *p;
			long nr = strtol(rest, &p, 10), wert = strtol(p, &p, 10);
			if (*p == ' ') p++;
			ablauf_eingabe(&ablauf, (eingabe_t)nr, (int)wert, *p ? p : NULL);
		} else if (strcmp(z, "kanal") == 0) {
			bool an = rest[0] == '1';
			if (an) kanal_verbunden(&kanal, jetzt);
			else kanal_abriss(&kanal, jetzt);
			ablauf_kanal(&ablauf, an);
		} else if (strcmp(z, "stand") == 0) {
			int r = stand_lesen(rest, strlen(rest), "testboard", &stand);
			if (r != STAND_OK) printf("fehler Stand nicht lesbar (%d)\n", r);
			else if (kanal_stand_annehmen(&kanal, stand.nr)) ablauf_stand(&ablauf, &stand);
		} else if (strcmp(z, "antwort") == 0) {
			char *p;
			long status = strtol(rest, &p, 10);
			if (*p == ' ') p++;
			unterwegs = false;
			ablauf_meldung_antwort(&ablauf, unterwegs_id, (int)status, p, strlen(p));
		} else if (strcmp(z, "namen") == 0) {
			ablauf_namen_antwort(&ablauf, rest[0] == '1', ablauf.auf.gesucht, rest[0] ? rest + 2 : "", rest[0] ? strlen(rest + 2) : 0);
		} else if (strcmp(z, "sicht") == 0) {
			sicht_t s;
			ablauf_sicht(&ablauf, &s);
			printf("sicht %d|%ld|%s|%s|%d\n", (int)s.seite, (long)s.gramm, s.auf.knopf ? s.auf.knopf : "", s.hinweis, s.auf.schritt_nr);
		} else {
			printf("fehler unbekannt: %s\n", z);
		}
		fflush(stdout);
	}
	return 0;
}
