/*
 * Aufnehmen: die Seiten, während ein Rezept beim Kochen entsteht
 * (docs/schnittstelle.md › Aufnehmen).
 *
 * Alle haben denselben Kopf: links der Titel, rechts ein Wert, der das Menü
 * der Aufnahme öffnet. Ging etwas nicht, steht der Grund für 3 s an seiner
 * Stelle. Rückgängig steht im Fuß immer ganz links, der gefüllte Knopf
 * rechts. Was sonst noch dazugehört (nebenbei laufende Schritte, der zweite
 * und dritte Name), steht klein über der Zahl, die Zahl bleibt, wo sie ist.
 */
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"
#include "tastatur.h"

/* Fuß, x von links */
#define F_ZURUECK_B 188
#define F_A_X 248
#define F_DAZU_B 172
#define F_ANDERE_B 120
#define F_WEITER_X 444
#define F_WEITER_B 112
/* Oben im Inhalt zwei Plätze, der Strich darunter endet über der Zahl. */
#define O_MITTE 132
#define O_PLATZ_B 344
#define O_RECHTS_X (Z_RECHTS - O_PLATZ_B)

/* Der Wert rechts im Kopf steht auf der Grundlinie des Titels. */
#define K_MITTE 65

#define ZURUECK_TEXT "R\xC3\xBC" "ckg\xC3\xA4ngig"
#define ZURUECK_KURZ "Zur\xC3\xBC" "ck"

/* --- Kopf -------------------------------------------------------------------- */

static void kopf_bauen(lv_obj_t *s, int32_t titel_b)
{
	ansicht.kopf_titel = z_titel(s, titel_b);
	int32_t x = Z_RAND + titel_b + 16;
	ansicht.kopf_menue = z_aktion(s, "", x, Z_RECHTS - x, K_MITTE, true, EINGABE_AUF_MENUE, 0);
	hinweis_kopf_bauen(s);
}

static void kopf_zeigen(const sicht_t *s, const char *titel, const char *rechts, uint32_t farbe, bool fokus)
{
	hinweis_kopf_zeigen(s);
	z_titel_setzen(ansicht.kopf_titel, titel);
	z_aktion_zeigen(ansicht.kopf_menue, rechts, farbe, fokus);
}

static void schritt_text(char *aus, size_t n, int nr)
{
	snprintf(aus, n, "Schritt %d", nr);
}

static const char *titel_oder_neu(const stand_aufnahme_t *a)
{
	return a->titel[0] ? a->titel : "Neues Rezept";
}

/* --- Gemeinsames ----------------------------------------------------------------- */

static bool da(const sicht_t *s, int f) { return (s->auf.da >> f) & 1u; }

static void zurueck_bauen(lv_obj_t *s)
{
	ansicht.nebenknopf = z_aktion(s, ZURUECK_TEXT, Z_RAND, F_ZURUECK_B, Z_FUSS_MITTE, false, EINGABE_AUF_ZURUECK, 0);
}

static void zurueck_zeigen(const sicht_t *s)
{
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, s->fokus_knopf == FOKUS_AUF_ZURUECK);
	sichtbar_setzen(ansicht.nebenknopf, da(s, FOKUS_AUF_ZURUECK));
}

static void oben_bauen(lv_obj_t *s, int32_t mitte)
{
	ansicht.fuss_links = z_aktion(s, "", Z_RAND, O_PLATZ_B, mitte, false, EINGABE_AUF_LINKS, 0);
	ansicht.fuss_rechts = z_aktion(s, "", O_RECHTS_X, O_PLATZ_B, mitte, true, EINGABE_AUF_RECHTS, 0);
}

static void oben_zeigen(const sicht_t *s, const char *links, const char *rechts, uint32_t farbe)
{
	bool l = da(s, FOKUS_AUF_LINKS), r = da(s, FOKUS_AUF_RECHTS);
	if (l) z_aktion_zeigen(ansicht.fuss_links, links, farbe, s->fokus_knopf == FOKUS_AUF_LINKS);
	if (r) z_aktion_zeigen(ansicht.fuss_rechts, rechts, farbe, s->fokus_knopf == FOKUS_AUF_RECHTS);
	sichtbar_setzen(ansicht.fuss_links, l);
	sichtbar_setzen(ansicht.fuss_rechts, r);
}

/* "Köcheln 47:30", links der ältere der beiden neuesten. */
static void nebenbei_zeigen(const sicht_t *s)
{
	const stand_aufnahme_t *a = s->auf.a;
	char t[2][STAND_AUFNAHME_VERB_MAX + 16] = {"", ""};
	int n = a->anzahl_nebenbei, erste = n > 2 ? n - 2 : 0;
	for (int i = 0; i < 2 && erste + i < n; i++) {
		char z[16];
		laufzeit_text(z, sizeof(z), s->auf.nebenbei_ms[erste + i]);
		snprintf(t[i], sizeof(t[i]), "%s %s", a->nebenbei[erste + i].verb, z);
	}
	oben_zeigen(s, t[0], t[1], FARBE_AKZENT);
}

static void gewicht_zeigen(const sicht_t *s)
{
	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	z_zahl_setzen(ansicht.gross, s->bereit ? z : "", "g");
	z_zahl_fokus(ansicht.gross, s->fokus_knopf == FOKUS_AUF_ZAHL);
}

/* --- Bereit: wartet auf das Nächste -------------------------------------------------- */

#define B_VERB_X 246
#define B_VERB_B 80
#define B_DAZU_X 346

static void bereit_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	kopf_bauen(s, 480);
	oben_bauen(s, O_MITTE);
	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
	zahl_tippbar(ansicht.gross, false);
	zurueck_bauen(s);
	ansicht.drittknopf = z_aktion(s, "Verb", B_VERB_X, B_VERB_B, Z_FUSS_MITTE, false, EINGABE_AUF_A, 0);
	ansicht.viertknopf = z_aktion(s, "Zutat dazu", B_DAZU_X, F_DAZU_B, Z_FUSS_MITTE, false, EINGABE_AUF_B, 0);
	ansicht.knopf = z_knopf(s, "Beenden", NULL, EINGABE_WEITER, 0);
}

static void bereit_zeigen(const sicht_t *s)
{
	const stand_aufnahme_t *a = s->auf.a;
	if (!a) return;
	int f = s->fokus_knopf;
	char nr[24];
	schritt_text(nr, sizeof(nr), a->nr);
	kopf_zeigen(s, titel_oder_neu(a), nr, FARBE_AKZENT, f == FOKUS_AUF_MENUE);
	nebenbei_zeigen(s);
	gewicht_zeigen(s);
	zurueck_zeigen(s);
	z_aktion_zustand(ansicht.drittknopf, FARBE_ZWEIT, f == FOKUS_AUF_A);
	z_aktion_zustand(ansicht.viertknopf, FARBE_ZWEIT, f == FOKUS_AUF_B);
	knopf_fokus(ansicht.knopf, f == FOKUS_AUF_KNOPF);
	knopf_gedrueckt(ansicht.knopf, s->auf.wartet);
}

/* --- Was ist das? ---------------------------------------------------------------------- */

#define W_KNOPF_MIN 200
#define W_KNOPF_MAX 368

static void was_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	kopf_bauen(s, 480);
	oben_bauen(s, O_MITTE);
	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
	zahl_tippbar(ansicht.gross, false);
	zurueck_bauen(s);
	ansicht.drittknopf = z_aktion(s, "Andere", F_A_X, F_ANDERE_B, Z_FUSS_MITTE, false, EINGABE_AUF_A, 0);
	ansicht.knopf = z_knopf_wechselnd(s, EINGABE_WEITER, 0);
}

static void was_zeigen(const sicht_t *s)
{
	const stand_aufnahme_t *a = s->auf.a;
	if (!a) return;
	int f = s->fokus_knopf;
	char nr[24];
	schritt_text(nr, sizeof(nr), s->auf.schritt_nr);
	kopf_zeigen(s, "Was ist das?", nr, FARBE_AKZENT, f == FOKUS_AUF_MENUE);
	oben_zeigen(s, a->vorschlaege[1], a->vorschlaege[2], FARBE_ZWEIT);
	gewicht_zeigen(s);
	zurueck_zeigen(s);
	z_aktion_zustand(ansicht.drittknopf, FARBE_ZWEIT, f == FOKUS_AUF_A);
	z_knopf_wechseln(ansicht.knopf, s->auf.knopf, W_KNOPF_MIN, W_KNOPF_MAX);
	knopf_fokus(ansicht.knopf, f == FOKUS_AUF_KNOPF);
	knopf_gedrueckt(ansicht.knopf, s->auf.wartet);
}

/* --- Namen: links die Vorschläge, rechts Eingeben, Später, Schüssel ----------------------- */

#define N_LINKS_B 512
#define N_KNOPF_MAX 480

static void namen_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.auf_zeilen = si->auf.zeilen;
	ansicht.kopf_titel = z_titel(s, 480);
	ansicht.kopf_rechts = z_text(s, &styr_aktion_34, FARBE_AKZENT, 536, Z_RECHTS - 536, Z_KOPF_GRUNDLINIE, LV_TEXT_ALIGN_RIGHT);
	hinweis_kopf_bauen(s);
	for (int i = 0; i < Z_ZEILEN; i++) {
		z_zeile_bauen_bei(s, &ansicht.z_zeilen[i], 0, Z_ZEILE_Y + i * Z_ZEILE_H, N_LINKS_B, Z_ZEILE_H, EINGABE_BERUEHRT, 0);
		zeile_tippbar(&ansicht.z_zeilen[i], i);
	}
	for (int i = 0; i < ansicht.auf_zeilen; i++)
		z_zeile_bauen_bei(s, &ansicht.z_zeilen[Z_ZEILEN + i], N_LINKS_B, Z_ZEILE_Y + i * Z_ZEILE_H, BREITE - N_LINKS_B,
		                  Z_ZEILE_H, EINGABE_ZEILE, si->auf.namen + i);
	ansicht.scroll_daumen = flaeche_neu(s, 8, Z_ZEILE_Y, 4, 0, FARBE_GRIFF, 2);
	lv_obj_set_clickable(ansicht.scroll_daumen, false);
	ansicht.liste_n = si->auf.namen;
	ansicht.nebenknopf = z_aktion(s, ZURUECK_KURZ, Z_RAND, F_ZURUECK_B, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	ansicht.knopf = z_knopf_wechselnd(s, EINGABE_WEITER, 0);
}

static void namen_zeigen(const sicht_t *s)
{
	static const char *const RECHTS[] = {"Eingeben", "Sp\xC3\xA4ter", "Sch\xC3\xBCssel"};
	const stand_aufnahme_t *a = s->auf.a;
	if (!a) return;
	int n = s->auf.namen, wahl = s->auswahl;
	hinweis_kopf_zeigen(s);
	char rechts[32] = "";
	if (s->auf.zweck == ZWECK_WIEGEN) {
		char g[24];
		gramm_text(g, sizeof(g), s->gramm);
		snprintf(rechts, sizeof(rechts), "%s g", g);
	} else if (s->auf.zweck == ZWECK_ZUTAT) {
		schritt_text(rechts, sizeof(rechts), s->auf.schritt_nr);
	}
	z_titel_setzen(ansicht.kopf_titel, s->auf.zweck == ZWECK_ZUTAT ? "Was kommt dazu?" : "Was ist das?");
	text_setzen(ansicht.kopf_rechts, rechts);

	if (wahl < n) ansicht.liste_erste = wahl - wahl % Z_ZEILEN;
	if (ansicht.liste_erste >= n) ansicht.liste_erste = 0;
	for (int i = 0; i < Z_ZEILEN; i++) {
		int k = ansicht.liste_erste + i;
		if (k < n) z_zeile_setzen(&ansicht.z_zeilen[i], a->vorschlaege[s->auf.ab + k], "", k == wahl, -1.0f, false, FARBE_ZWEIT);
		sichtbar_setzen(ansicht.z_zeilen[i].zeile, k < n);
	}
	int seiten = (n + Z_ZEILEN - 1) / Z_ZEILEN;
	daumen_zeigen(Z_ZEILE_Y, Z_ZEILEN * Z_ZEILE_H, ansicht.liste_erste / Z_ZEILEN, 1, seiten);
	for (int i = 0; i < ansicht.auf_zeilen; i++)
		z_zeile_setzen(&ansicht.z_zeilen[Z_ZEILEN + i], RECHTS[i], "", n + i == wahl, -1.0f, false, FARBE_ZWEIT);

	bool zurueck = wahl >= n + ansicht.auf_zeilen;
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, zurueck);
	z_knopf_wechseln(ansicht.knopf, s->auf.knopf, W_KNOPF_MIN, N_KNOPF_MAX);
	knopf_fokus(ansicht.knopf, !zurueck);
	knopf_gedrueckt(ansicht.knopf, s->auf.wartet);
}

static bool namen_neu(const sicht_t *s)
{
	return s->auf.zeilen != ansicht.auf_zeilen || s->auf.namen != ansicht.liste_n;
}

/* --- Eingeben: Feld im Kopf, darunter die Treffer, die Tastatur --------------------------------- */

#define E_FELD_Y 24
#define E_ABSTAND 32
#define E_TREFFER_MAX 240

static void feld_geaendert(lv_event_t *ev)
{
	stil_ereignis(EINGABE_AUF_SUCHE, 0, lv_textarea_get_text(lv_event_get_target_obj(ev)));
}

static void eingeben_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.feld = tastatur_neu(s, TASTATUR_NAME, "");
	lv_obj_set_y(ansicht.feld, E_FELD_Y);
	lv_obj_set_clickable(ansicht.feld, false);
	lv_textarea_set_placeholder_text(ansicht.feld, si->auf.zweck == ZWECK_VERB ? "Was wird getan?" : "Was ist das?");
	lv_obj_add_event_cb(ansicht.feld, feld_geaendert, LV_EVENT_VALUE_CHANGED, NULL);
	lv_obj_t **t[] = {&ansicht.nebenknopf, &ansicht.drittknopf, &ansicht.viertknopf, &ansicht.fuenftknopf};
	for (int i = 0; i <= AUFNAHME_TREFFER_MAX; i++)
		*t[i] = z_aktion(s, "", Z_RAND, E_TREFFER_MAX, Z_FELD_Y + Z_FELD_H / 2, false, EINGABE_ZEILE, i);
	const lv_font_t *f = &styr_aktion_34;
	ansicht.meldung = z_text(s, f, FARBE_WARNUNG, Z_RAND, Z_INHALT_B, z_grundlinie_mittig(f, Z_FELD_Y + Z_FELD_H / 2),
	                         LV_TEXT_ALIGN_LEFT);
}

/* Die Treffer der Reihe nach, dahinter das Getippte selbst mit einem Plus.
 * Es bekommt seinen Platz zuerst; was nicht mehr passt, fällt weg. */
static void treffer_zeigen(const sicht_t *s, bool zeigen, int fokus)
{
	const aufnahme_namen_t *n = s->auf.treffer;
	lv_obj_t *t[] = {ansicht.nebenknopf, ansicht.drittknopf, ansicht.viertknopf, ansicht.fuenftknopf};
	const lv_font_t *f = &styr_aktion_34;
	char eigen[STAND_NAME_MAX + 4] = "";
	int32_t eigen_b = 0, x = Z_RAND;
	if (n && n->eigener[0]) {
		snprintf(eigen, sizeof(eigen), "+ %s", n->eigener);
		eigen_b = textbreite(eigen, f);
		if (eigen_b > E_TREFFER_MAX) eigen_b = E_TREFFER_MAX;
	}
	for (int i = 0; i <= AUFNAHME_TREFFER_MAX; i++) {
		bool letzte = i == AUFNAHME_TREFFER_MAX;
		bool an = zeigen && n && (letzte ? eigen_b > 0 : i < n->anzahl);
		const char *text = letzte ? eigen : an ? n->treffer[i] : "";
		int32_t b = letzte ? eigen_b : textbreite(text, f);
		if (b > E_TREFFER_MAX) b = E_TREFFER_MAX;
		if (!letzte && x + b + (eigen_b ? E_ABSTAND + eigen_b : 0) > Z_RECHTS) an = false;
		sichtbar_setzen(t[i], an);
		if (!an) continue;
		if (lv_obj_get_style_x(t[i], 0) != x) lv_obj_set_x(t[i], x);
		breite_setzen(t[i], b);
		breite_setzen(z_aktion_label(t[i]), b);
		z_aktion_zeigen(t[i], text, letzte ? FARBE_DRITT : FARBE_TEXT, i == fokus);
		x += b + E_ABSTAND;
	}
}

/* Der Drehknopf geht durch die Tasten und dahinter durch die Treffer. */
static void eingeben_zeigen(const sicht_t *s)
{
	lv_obj_t *t[] = {ansicht.nebenknopf, ansicht.drittknopf, ansicht.viertknopf, ansicht.fuenftknopf};
	tastatur_bereit(ansicht.feld, lv_textarea_get_text(ansicht.feld)[0] && !s->auf.wartet);
	bool hinweis = s->hinweis && s->hinweis[0];
	text_setzen(ansicht.meldung, hinweis ? s->hinweis : "");
	treffer_zeigen(s, !hinweis, -1);
	int tasten = tastatur_anzahl(ansicht.feld), da[AUFNAHME_TREFFER_MAX + 1], k = 0, wahl = -1;
	for (int i = 0; i <= AUFNAHME_TREFFER_MAX; i++)
		if (!lv_obj_is_hidden(t[i])) da[k++] = i;
	if (s->auswahl != 0) {
		int m = tasten + k, p = (s->auswahl % m + m) % m;
		if (p >= tasten) wahl = da[p - tasten];
		else tastatur_fokus(ansicht.feld, p);
		tastatur_ohne_fokus(ansicht.feld, p >= tasten);
		if (wahl >= 0) z_aktion_zustand(t[wahl], FARBE_TEXT, true);
	}
	if (s->fokus_knopf != ansicht.tastatur_klicks) {
		ansicht.tastatur_klicks = s->fokus_knopf;
		if (wahl >= 0) stil_ereignis(EINGABE_ZEILE, wahl, NULL);
		else tastatur_ausloesen(ansicht.feld);
	}
}

/* --- Und jetzt?: sechs Felder, das letzte überhaupt ist Eingeben ---------------------------------- */

#define V_ZELLE_B (BREITE / 2)
#define V_KNOPF_B 304

static void verb_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.auf_neben = si->auf.offen;
	kopf_bauen(s, 296);
	for (int i = 0; i < AUFNAHME_FELDER; i++) {
		z_zeile_bauen_bei(s, &ansicht.z_zeilen[i], (i / 3) * V_ZELLE_B, Z_ZEILE_Y + (i % 3) * Z_ZEILE_H, V_ZELLE_B, Z_ZEILE_H,
		                  EINGABE_BERUEHRT, 0);
		zeile_tippbar(&ansicht.z_zeilen[i], i);
	}
	ansicht.scroll_daumen = flaeche_neu(s, BREITE - 8, Z_ZEILE_Y, 4, 0, FARBE_GRIFF, 2);
	lv_obj_set_clickable(ansicht.scroll_daumen, false);
	ansicht.nebenknopf = z_aktion(s, si->auf.offen ? ZURUECK_KURZ : ZURUECK_TEXT, Z_RAND, F_ZURUECK_B, Z_FUSS_MITTE, false,
	                              EINGABE_AUF_ZURUECK, 0);
	ansicht.viertknopf = z_aktion(s, "Zutat dazu", F_A_X, F_DAZU_B, Z_FUSS_MITTE, false, EINGABE_AUF_B, 0);
	ansicht.knopf = z_knopf_wechselnd(s, EINGABE_WEITER, 0);
}

static void verb_zeigen(const sicht_t *s)
{
	const stand_aufnahme_t *a = s->auf.a;
	if (!a) return;
	int n = s->auf.verben, felder = n + 1, wahl = s->auswahl;
	/* Rechts, wofür das Verb ist: die letzte Zutat oder der Schritt. */
	char rechts[STAND_NAME_MAX + 32];
	if (s->auf.zuletzt && !s->auf.offen) aufnahme_zutat_text(rechts, sizeof(rechts), s->auf.zuletzt);
	else schritt_text(rechts, sizeof(rechts), s->auf.verb_aendern ? a->nr : s->auf.schritt_nr);
	kopf_zeigen(s, "Und jetzt?", rechts, FARBE_AKZENT, wahl == felder + 2);

	if (wahl < felder) ansicht.liste_erste = wahl < AUFNAHME_FELDER ? 0 : AUFNAHME_FELDER;
	if (ansicht.liste_erste >= felder) ansicht.liste_erste = 0;
	ansicht.liste_n = felder;
	for (int i = 0; i < AUFNAHME_FELDER; i++) {
		int k = ansicht.liste_erste + i;
		if (k < felder)
			z_zeile_setzen(&ansicht.z_zeilen[i], k < n ? a->verben[k] : "Eingeben", "", k == wahl, -1.0f, false, FARBE_ZWEIT);
		if (k == n) farbe_setzen(ansicht.z_zeilen[i].name, FARBE_ZWEIT);
		sichtbar_setzen(ansicht.z_zeilen[i].zeile, k < felder);
	}
	daumen_zeigen(Z_ZEILE_Y, 3 * Z_ZEILE_H, ansicht.liste_erste / AUFNAHME_FELDER, 1, felder > AUFNAHME_FELDER ? 2 : 1);

	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, wahl == felder);
	sichtbar_setzen(ansicht.nebenknopf, s->auf.offen || a->zurueck);
	z_aktion_zustand(ansicht.viertknopf, FARBE_ZWEIT, wahl == felder + 1);
	sichtbar_setzen(ansicht.viertknopf, !s->auf.verb_aendern);
	z_knopf_wechseln(ansicht.knopf, s->auf.knopf, V_KNOPF_B, V_KNOPF_B);
	knopf_fokus(ansicht.knopf, wahl < felder);
	knopf_gedrueckt(ansicht.knopf, s->auf.wartet);
}

static bool verb_neu(const sicht_t *s)
{
	return s->auf.offen != ansicht.auf_neben;
}

/* --- Uhr: der Schritt, der gerade läuft --------------------------------------------------------- */

/* Beim Nachkochen steht der Satz über der Zahl, die Zahl ist dafür kleiner:
 * Text 106..192, Ziffern ab 214. */
#define U_ZAHL_RECHTS 720
#define U_TEXT_Y 106
#define U_NEBEN_MITTE 172
#define U_TITEL_B 440

static void titel_getippt(lv_event_t *ev)
{
	(void)ev;
	if (!gesten_war_wischen()) stil_ereignis(EINGABE_AUF_LISTE, 0, NULL);
}

static void uhr_bauen(lv_obj_t *s, const sicht_t *si)
{
	const stand_aufnahme_t *a = si->auf.a;
	ansicht.auf_nachkochen = a && a->nachkochen;
	ansicht.auf_neben = a && a->anzahl_nebenbei > 0;
	ansicht.auf_allein = da(si, FOKUS_AUF_B);
	ansicht.fuellung = z_fuellung_bauen(s);
	kopf_bauen(s, U_TITEL_B);
	/* Der Titel öffnet die Zutaten, der Pfeil dahinter sagt es. */
	lv_obj_set_clickable(ansicht.kopf_titel, true);
	lv_obj_add_event_cb(ansicht.kopf_titel, titel_getippt, LV_EVENT_CLICKED, NULL);
	const lv_font_t *f = &styr_aktion_34;
	ansicht.kopf_pfeil = z_text(s, f, FARBE_DRITT, Z_RAND, 24, z_grundlinie_mittig(f, Z_KOPF_MITTE + 4), LV_TEXT_ALIGN_LEFT);
	text_setzen(ansicht.kopf_pfeil, LV_SYMBOL_RIGHT);
	ansicht.kopf_strich = flaeche_neu(s, Z_RAND, Z_KOPF_GRUNDLINIE + Z_STRICH_ABSTAND, 0, Z_STRICH, FARBE_AKZENT, 2);
	lv_obj_set_clickable(ansicht.kopf_strich, false);

	oben_bauen(s, ansicht.auf_nachkochen ? U_NEBEN_MITTE : O_MITTE);
	ansicht.gross = z_zahl_bauen_bei(s, Z_ZAHL_GRUNDLINIE, Z_RAND, U_ZAHL_RECHTS, false);
	ansicht.gross->klein = ansicht.auf_nachkochen;
	if (ansicht.auf_nachkochen) {
		const lv_font_t *ft = &styr_text_36;
		ansicht.text = text_neu(s, ft, FARBE_TEXT, "");
		lv_label_set_long_mode(ansicht.text, LV_LABEL_LONG_MODE_DOTS);
		lv_obj_set_pos(ansicht.text, Z_RAND, U_TEXT_Y);
		lv_obj_set_size(ansicht.text, Z_INHALT_B, (ansicht.auf_neben ? 1 : 2) * ft->line_height);
		lv_obj_set_clickable(ansicht.text, false);
	}
	zurueck_bauen(s);
	ansicht.drittknopf = z_aktion(s, "Zutat dazu", F_A_X, F_DAZU_B, Z_FUSS_MITTE, false, EINGABE_AUF_A, 0);
	if (ansicht.auf_allein)
		ansicht.viertknopf = z_aktion(s, "Weiter", F_WEITER_X, F_WEITER_B, Z_FUSS_MITTE, false, EINGABE_AUF_B, 0);
	ansicht.knopf = z_knopf(s, ansicht.auf_allein ? "Fertig" : "Schritt fertig", NULL, EINGABE_WEITER, 0);
}

static void uhr_zeigen(const sicht_t *s)
{
	const stand_aufnahme_t *a = s->auf.a;
	if (!a) return;
	int f = s->fokus_knopf;
	bool ueber = a->dauer_ms > 0 && s->auf.gelaufen_ms > a->dauer_ms;

	/* Titel: das Verb; beim Nachkochen, was als Nächstes hineinkommt, denn
	 * der Satz steht darunter. */
	char titel[STAND_NAME_MAX + 32], rechts[32];
	if (!a->nachkochen) snprintf(titel, sizeof(titel), "%s", a->schritt.verb);
	else if (s->auf.naechste) aufnahme_zutat_text(titel, sizeof(titel), s->auf.naechste);
	else schritt_text(titel, sizeof(titel), a->nr);
	if (a->dauer_ms > 0) {
		char z[16];
		laufzeit_text(z, sizeof(z), a->dauer_ms);
		snprintf(rechts, sizeof(rechts), "von %s", z);
	} else {
		snprintf(rechts, sizeof(rechts), "%s", !a->laeuft ? "steht" : a->allein ? "l\xC3\xA4uft allein" : "l\xC3\xA4uft mit");
	}
	kopf_zeigen(s, titel, rechts, ueber ? FARBE_WARNUNG : FARBE_AKZENT, f == FOKUS_AUF_MENUE);
	int32_t tb = textbreite(titel, lv_obj_get_style_text_font(ansicht.kopf_titel, 0));
	if (tb > U_TITEL_B) tb = U_TITEL_B;
	if (lv_obj_get_style_x(ansicht.kopf_pfeil, 0) != Z_RAND + tb + 12) lv_obj_set_x(ansicht.kopf_pfeil, Z_RAND + tb + 12);
	bool auf_titel = f == FOKUS_AUF_TITEL;
	farbe_setzen(ansicht.kopf_titel, auf_titel ? FARBE_AKZENT : FARBE_TEXT);
	farbe_setzen(ansicht.kopf_pfeil, auf_titel ? FARBE_AKZENT : FARBE_DRITT);
	breite_setzen(ansicht.kopf_strich, tb);
	sichtbar_setzen(ansicht.kopf_strich, auf_titel && !(s->hinweis && s->hinweis[0]));

	if (ansicht.text) text_setzen(ansicht.text, a->text[0] ? a->text : a->schritt.verb);
	nebenbei_zeigen(s);

	char z[16];
	laufzeit_text(z, sizeof(z), s->auf.gelaufen_ms);
	z_zahl_setzen(ansicht.gross, z, NULL);
	z_zahl_farbe(ansicht.gross, ueber ? FARBE_WARNUNG : a->laeuft ? FARBE_TEXT : FARBE_DRITT);
	z_fuellung_setzen(ansicht.fuellung, a->dauer_ms > 0 ? (float)s->auf.gelaufen_ms / (float)a->dauer_ms : 0.0f, ueber);

	zurueck_zeigen(s);
	z_aktion_zustand(ansicht.drittknopf, FARBE_ZWEIT, f == FOKUS_AUF_A);
	z_aktion_zustand(ansicht.viertknopf, FARBE_ZWEIT, f == FOKUS_AUF_B);
	knopf_fokus(ansicht.knopf, f == FOKUS_AUF_KNOPF);
	knopf_gedrueckt(ansicht.knopf, s->auf.wartet);
}

static bool uhr_neu(const sicht_t *s)
{
	const stand_aufnahme_t *a = s->auf.a;
	return a && (a->nachkochen != ansicht.auf_nachkochen || (a->anzahl_nebenbei > 0) != ansicht.auf_neben ||
	             da(s, FOKUS_AUF_B) != ansicht.auf_allein);
}

/* --- Zutat und Zeit: ein Wert am Drehknopf ---------------------------------------------------------- */

/* Einheiten sind hier Wörter ("Packung"): Die Zahl endet weiter links. */
#define Z_WERT_RECHTS 552
#define Z_WERT_EINHEIT_X 568
#define Z_WERT_EINHEIT_B (Z_RECHTS - Z_WERT_EINHEIT_X)

static void einheit_bauen(lv_obj_t *s)
{
	ansicht.zusatz = z_text(s, &styr_titel_56, FARBE_ZWEIT, Z_WERT_EINHEIT_X, Z_WERT_EINHEIT_B, Z_ZAHL_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
}

/* Passt das Wort nicht in 56 px, steht es in 44 auf derselben Grundlinie. */
static void einheit_zeigen(const char *text, uint32_t farbe)
{
	const lv_font_t *gross = &styr_titel_56, *klein = &styr_zeile_44;
	const lv_font_t *f = textbreite(text, gross) <= Z_WERT_EINHEIT_B ? gross : klein;
	if (lv_obj_get_style_text_font(ansicht.zusatz, 0) != f) {
		schrift_setzen(ansicht.zusatz, f);
		lv_obj_set_style_pad_top(ansicht.zusatz,
		                         f == gross ? 0 : (gross->line_height - gross->base_line) - (klein->line_height - klein->base_line), 0);
	}
	text_setzen(ansicht.zusatz, text);
	farbe_setzen(ansicht.zusatz, farbe);
}

#define ZU_EINHEIT_X 200
#define ZU_EINHEIT_B 112
#define ZU_NAME_X 344
#define ZU_NAME_B 100
#define ZU_MINUS_X 568
#define ZU_PLUS_X 672
#define ZU_SCHRITT_B 88
#define ZU_MITTE 136

static void zutat_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	kopf_bauen(s, 480);
	/* Hier ist der Wert rechts nur eine Angabe. */
	lv_obj_set_clickable(ansicht.kopf_menue, false);
	/* Minus und Plus über der Einheit, für den Finger */
	ansicht.fuss_links = z_aktion(s, MINUS, ZU_MINUS_X, ZU_SCHRITT_B, ZU_MITTE, false, EINGABE_MINUS, 0);
	ansicht.fuss_rechts = z_aktion(s, "+", ZU_PLUS_X, ZU_SCHRITT_B, ZU_MITTE, true, EINGABE_PLUS, 0);
	z_aktion_schrift(ansicht.fuss_links, &styr_zeile_44_fett);
	z_aktion_schrift(ansicht.fuss_rechts, &styr_zeile_44_fett);
	ansicht.gross = z_zahl_bauen_bei(s, Z_ZAHL_GRUNDLINIE, Z_RAND, Z_WERT_RECHTS, false);
	einheit_bauen(s);
	ansicht.nebenknopf = z_aktion(s, "", Z_RAND, 136, Z_FUSS_MITTE, false, EINGABE_AUF_LOESCHEN, 0);
	ansicht.drittknopf = z_aktion(s, "Einheit", ZU_EINHEIT_X, ZU_EINHEIT_B, Z_FUSS_MITTE, false, EINGABE_AUF_EINHEIT, 0);
	ansicht.viertknopf = z_aktion(s, "Name", ZU_NAME_X, ZU_NAME_B, Z_FUSS_MITTE, false, EINGABE_AUF_NAME, 0);
	ansicht.knopf = z_knopf(s, "\xC3\x9C" "bernehmen", NULL, EINGABE_WEITER, 0);
}

static void zutat_zeigen(const sicht_t *s)
{
	int f = s->fokus_knopf;
	char nr[24], m[24];
	schritt_text(nr, sizeof(nr), s->auf.schritt_nr);
	kopf_zeigen(s, s->auf.zutat && s->auf.zutat[0] ? s->auf.zutat : "Ohne Namen", nr, FARBE_AKZENT, false);
	bool menge = s->auf.menge >= 0, dreht = f == FOKUS_ZUTAT_MENGE;
	aufnahme_menge_text(m, sizeof(m), s->auf.menge);
	z_zahl_setzen(ansicht.gross, m, NULL);
	z_zahl_farbe(ansicht.gross, menge ? FARBE_TEXT : FARBE_GRIFF);
	z_zahl_fokus(ansicht.gross, dreht);
	einheit_zeigen(s->auf.einheit ? s->auf.einheit : "", f == FOKUS_ZUTAT_EINHEIT ? FARBE_AKZENT : menge ? FARBE_ZWEIT : FARBE_GRIFF);
	z_aktion_zustand(ansicht.fuss_links, dreht ? FARBE_AKZENT : FARBE_ZWEIT, false);
	z_aktion_zustand(ansicht.fuss_rechts, dreht ? FARBE_AKZENT : FARBE_ZWEIT, false);
	z_aktion_zeigen(ansicht.nebenknopf, s->auf.zutat_neu ? ZURUECK_KURZ : "L\xC3\xB6schen", FARBE_ZWEIT, f == FOKUS_ZUTAT_LOESCHEN);
	z_aktion_zustand(ansicht.drittknopf, FARBE_ZWEIT, f == FOKUS_ZUTAT_EINHEIT);
	z_aktion_zustand(ansicht.viertknopf, FARBE_ZWEIT, f == FOKUS_ZUTAT_NAME);
	knopf_fokus(ansicht.knopf, f == FOKUS_ZUTAT_KNOPF);
	knopf_gedrueckt(ansicht.knopf, s->auf.wartet);
}

static void zeit_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.gross = z_zahl_bauen_bei(s, Z_ZAHL_GRUNDLINIE, Z_RAND, Z_WERT_RECHTS, false);
	einheit_bauen(s);
	wert_seite_bauen(s, "Zeit", "Keine", "Setzen", NULL);
	hinweis_kopf_bauen(s);
}

static void zeit_zeigen(const sicht_t *s)
{
	hinweis_kopf_zeigen(s);
	char z[16];
	snprintf(z, sizeof(z), "%d", s->auf.minuten);
	z_zahl_setzen(ansicht.gross, z, NULL);
	einheit_zeigen("Min.", FARBE_ZWEIT);
	wert_seite_zeigen(s, true, !(s->hinweis && s->hinweis[0]));
	knopf_gedrueckt(ansicht.knopf, s->auf.wartet);
}

/* --- Liste: Zutaten, Verb und Zeit des Schritts ------------------------------------------------------- */

#define L_LOESCHEN_B 240

static void liste_bauen_a(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	liste_bauen(s, "");
	ansicht.nebenknopf = z_aktion(s, ZURUECK_KURZ, Z_RAND, F_ZURUECK_B, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	ansicht.drittknopf = z_aktion(s, "Schritt l\xC3\xB6schen", Z_RECHTS - L_LOESCHEN_B, L_LOESCHEN_B, Z_FUSS_MITTE, true,
	                              EINGABE_AUF_LOESCHEN, 0);
	hinweis_kopf_bauen(s);
}

static void liste_zeigen_a(const sicht_t *s)
{
	const stand_aufnahme_t *a = s->auf.a;
	if (!a) return;
	hinweis_kopf_zeigen(s);
	char titel[24];
	schritt_text(titel, sizeof(titel), a->nr);
	z_titel_setzen(ansicht.kopf_titel, titel);
	int n = s->auf.zeilen, erste = liste_fenster(s->auswahl, n);
	for (int i = 0; i < Z_ZEILEN; i++) {
		int k = erste + i, nr;
		const char *name = "";
		char wert[STAND_EINHEIT_MAX + 24] = "";
		uint32_t farbe = FARBE_ZWEIT;
		switch (ablauf_auf_zeile(a, k, &nr)) {
		case AUF_ZEILE_ZUTAT: {
			const stand_aufnahme_zutat_t *z = &a->zutaten[nr];
			name = z->name;
			if (z->menge >= 0) {
				char m[24];
				aufnahme_menge_text(m, sizeof(m), z->menge);
				snprintf(wert, sizeof(wert), "%s%s%s", m, z->einheit[0] ? " " : "", z->einheit);
			}
			if (z->gemessen) farbe = FARBE_AKZENT;
			break;
		}
		case AUF_ZEILE_VERB:
			name = "Verb";
			snprintf(wert, sizeof(wert), "%s", a->schritt.verb);
			break;
		case AUF_ZEILE_ZEIT:
			name = "Zeit";
			laufzeit_text(wert, sizeof(wert), s->auf.gelaufen_ms);
			break;
		case AUF_ZEILE_NEBENBEI:
			name = a->nebenbei[nr].verb;
			laufzeit_text(wert, sizeof(wert), s->auf.nebenbei_ms[nr]);
			break;
		case AUF_ZEILE_KEINE: break;
		}
		if (k < n) z_zeile_setzen(&ansicht.z_zeilen[i], name, wert, k == s->auswahl, -1.0f, false, farbe);
		sichtbar_setzen(ansicht.z_zeilen[i].zeile, k < n);
	}
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, s->auswahl == n);
	z_aktion_zustand(ansicht.drittknopf, FARBE_ZWEIT, s->auswahl == n + 1);
}

/* --- Beendet: Durchsehen und Verglichen ----------------------------------------------------------------- */

/* Der Name groß in der Mitte: Unter ihm wird das Rezept angelegt. */
#define D_NAME_Y 144
#define D_GENAU_X 240
#define D_GENAU_B 216
#define D_TITEL_B 520

static void durchsehen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	kopf_bauen(s, 440);
	ansicht.text = text_neu(s, &styr_titel_56, FARBE_TEXT, "");
	lv_label_set_long_mode(ansicht.text, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_pos(ansicht.text, Z_RAND, D_NAME_Y);
	lv_obj_set_size(ansicht.text, Z_INHALT_B, 3 * styr_titel_56.line_height);
	lv_obj_set_clickable(ansicht.text, false);
	zurueck_bauen(s);
	ansicht.drittknopf = z_aktion(s, "Genau lassen", D_GENAU_X, D_GENAU_B, Z_FUSS_MITTE, false, EINGABE_AUF_A, 0);
	ansicht.knopf = z_knopf(s, "Alles runden", NULL, EINGABE_WEITER, 0);
}

static void durchsehen_zeigen(const sicht_t *s)
{
	const stand_aufnahme_t *a = s->auf.a;
	if (!a) return;
	int f = s->fokus_knopf;
	char schritte[24];
	snprintf(schritte, sizeof(schritte), a->nr == 1 ? "1 Schritt" : "%d Schritte", a->nr);
	kopf_zeigen(s, "Durchsehen", schritte, FARBE_AKZENT, f == FOKUS_AUF_MENUE);
	text_setzen(ansicht.text, titel_oder_neu(a));
	zurueck_zeigen(s);
	z_aktion_zustand(ansicht.drittknopf, FARBE_ZWEIT, f == FOKUS_AUF_A);
	knopf_fokus(ansicht.knopf, f == FOKUS_AUF_KNOPF);
	knopf_gedrueckt(ansicht.knopf, s->auf.wartet);
}

static void verglichen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	kopf_bauen(s, D_TITEL_B);
	ansicht.text = z_text(s, &styr_titel_56, FARBE_ZWEIT, Z_RAND, Z_INHALT_B, 248, LV_TEXT_ALIGN_LEFT);
	text_setzen(ansicht.text, "Weiter am Telefon");
	zurueck_bauen(s);
	ansicht.knopf = z_knopf(s, "Fertig", NULL, EINGABE_WEITER, 0);
}

static void verglichen_zeigen(const sicht_t *s)
{
	const stand_aufnahme_t *a = s->auf.a;
	if (!a) return;
	char anders[24] = "beendet";
	if (a->anders == 0) snprintf(anders, sizeof(anders), "wie im Rezept");
	else if (a->anders > 0) snprintf(anders, sizeof(anders), "%d anders", a->anders);
	kopf_zeigen(s, titel_oder_neu(a), anders, FARBE_AKZENT, s->fokus_knopf == FOKUS_AUF_MENUE);
	zurueck_zeigen(s);
	knopf_fokus(ansicht.knopf, s->fokus_knopf == FOKUS_AUF_KNOPF);
	knopf_gedrueckt(ansicht.knopf, s->auf.wartet);
}

/* --- Menü und Rückfragen ------------------------------------------------------------------------------------ */

static void menue_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	liste_bauen(s, "Aufnahme");
	ansicht.nebenknopf = z_aktion(s, ZURUECK_KURZ, Z_RAND, F_ZURUECK_B, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	hinweis_kopf_bauen(s);
}

static void menue_zeigen(const sicht_t *s)
{
	static const char *const NAMEN[AUF_MENUE_ANZAHL] = {"Beenden", "Verwerfen", "Wiegen"};
	if (!s->auf.a) return;
	hinweis_kopf_zeigen(s);
	auf_menue_t zeilen[AUF_MENUE_ANZAHL];
	int n = ablauf_auf_menue(s->auf.a, zeilen);
	liste_fenster(s->auswahl, n);
	for (int i = 0; i < Z_ZEILEN; i++) {
		if (i < n) z_zeile_setzen(&ansicht.z_zeilen[i], NAMEN[zeilen[i]], "", i == s->auswahl, -1.0f, false, FARBE_ZWEIT);
		sichtbar_setzen(ansicht.z_zeilen[i].zeile, i < n);
	}
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, s->auswahl == n);
}

static void frage_bauen(lv_obj_t *s, const sicht_t *si)
{
	bool weg = si->auf.unter == AUF_VERWERFEN;
	ansicht.auf_unter = si->auf.unter;
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	hinweis_kopf_bauen(s);
	ansicht.text = z_text(s, &styr_titel_56, FARBE_ZWEIT, Z_RAND, Z_INHALT_B, 248, LV_TEXT_ALIGN_LEFT);
	ansicht.nebenknopf = z_aktion(s, weg ? "Behalten" : "L\xC3\xA4uft weiter", Z_RAND, 240, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	ansicht.knopf = z_knopf(s, weg ? "Verwerfen" : "Fertig", NULL, EINGABE_WEITER, 0);
}

static void frage_zeigen(const sicht_t *s)
{
	const stand_aufnahme_t *a = s->auf.a;
	if (!a) return;
	hinweis_kopf_zeigen(s);
	char titel[STAND_AUFNAHME_VERB_MAX + 16], zeit[24] = "";
	if (s->auf.unter == AUF_VERWERFEN) {
		z_titel_setzen(ansicht.kopf_titel, "Aufnahme verwerfen?");
		text_setzen(ansicht.text, titel_oder_neu(a));
	} else {
		snprintf(titel, sizeof(titel), "%s fertig?", s->auf.frage);
		z_titel_setzen(ansicht.kopf_titel, titel);
		laufzeit_text(zeit, sizeof(zeit), s->auf.frage_ms);
		text_setzen(ansicht.text, zeit);
	}
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, s->fokus_knopf == 0);
	knopf_fokus(ansicht.knopf, s->fokus_knopf == 1);
	knopf_gedrueckt(ansicht.knopf, s->auf.wartet);
}

static bool frage_neu(const sicht_t *s)
{
	return (int)s->auf.unter != ansicht.auf_unter;
}

const seitenart_t seite_auf_bereit = {bereit_bauen, bereit_zeigen, NULL, false};
const seitenart_t seite_auf_was = {was_bauen, was_zeigen, NULL, false};
const seitenart_t seite_auf_namen = {namen_bauen, namen_zeigen, namen_neu, false};
const seitenart_t seite_auf_eingeben = {eingeben_bauen, eingeben_zeigen, NULL, false};
const seitenart_t seite_auf_verb = {verb_bauen, verb_zeigen, verb_neu, false};
const seitenart_t seite_auf_uhr = {uhr_bauen, uhr_zeigen, uhr_neu, false};
const seitenart_t seite_auf_zutat = {zutat_bauen, zutat_zeigen, NULL, false};
const seitenart_t seite_auf_zeit = {zeit_bauen, zeit_zeigen, NULL, false};
const seitenart_t seite_auf_liste = {liste_bauen_a, liste_zeigen_a, NULL, false};
const seitenart_t seite_auf_durchsehen = {durchsehen_bauen, durchsehen_zeigen, NULL, false};
const seitenart_t seite_auf_verglichen = {verglichen_bauen, verglichen_zeigen, NULL, false};
const seitenart_t seite_auf_menue = {menue_bauen, menue_zeigen, NULL, false};
const seitenart_t seite_auf_frage = {frage_bauen, frage_zeigen, frage_neu, false};
