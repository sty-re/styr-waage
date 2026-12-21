/*
 * Aufträge aus Styr: Kochschritt mit Ziel, Kochschritt ohne Wiegen,
 * Rückfrage vor dem Beenden, Vorratsauftrag.
 *
 * Kochschritt und Vorrat: Titel links im Kopf, rechts was noch fehlt (bzw.
 * der bisherige Vorrat), die Zahl, darunter Zurück und Beenden als Text und
 * Weiter als der eine gefüllte Knopf. Die Seite füllt sich von unten bis
 * zum Ziel.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

/* Fuß der Kochschritte */
#define F_ZURUECK_B 148
#define F_BEENDEN_X 196
#define F_BEENDEN_B 160
#define F_TIMER_X 364
#define F_TIMER_B 184

/* Zweitangaben oben im Inhalt: Meldung links, Skalierung und Zutat rechts. */
#define S_MELDUNG_B 400
#define S_SKALA_X 448
#define S_SKALA_B 120
#define S_NR_X 584

static void kopf_rechts_bauen(lv_obj_t *s, const lv_font_t *f, uint32_t farbe)
{
	ansicht.kopf_rechts =
		z_text(s, f, farbe, Z_KOPF_RECHTS_X, Z_RECHTS - Z_KOPF_RECHTS_X, Z_KOPF_GRUNDLINIE, LV_TEXT_ALIGN_RIGHT);
}

/* Zurück, Beenden, der Timer in der Mitte und Weiter. */
static void koch_fuss_bauen(lv_obj_t *s)
{
	ansicht.nebenknopf = z_aktion(s, "Zur\xC3\xBC" "ck", Z_RAND, F_ZURUECK_B, Z_FUSS_MITTE, false, EINGABE_ZURUECK, 0);
	ansicht.drittknopf = z_aktion(s, "Beenden", F_BEENDEN_X, F_BEENDEN_B, Z_FUSS_MITTE, false, EINGABE_KOCHEN_BEENDEN, 0);
	const lv_font_t *f = &styr_aktion_34;
	ansicht.kopf_timer =
		z_text(s, f, FARBE_AKZENT, F_TIMER_X, F_TIMER_B, z_grundlinie_mittig(f, Z_FUSS_MITTE), LV_TEXT_ALIGN_CENTER);
	ansicht.knopf = z_knopf(s, "Weiter", NULL, EINGABE_WEITER, 0);
}

static void koch_fuss_zeigen(const sicht_t *s)
{
	int f = s->fokus_knopf;
	knopf_fokus(ansicht.knopf, f == FOKUS_KOCHEN_WEITER, true);
	z_aktion_zeigen(ansicht.nebenknopf, "Zur\xC3\xBC" "ck", FARBE_ZWEIT, f == FOKUS_KOCHEN_ZURUECK);
	z_aktion_zeigen(ansicht.drittknopf, "Beenden", FARBE_ZWEIT, f == FOKUS_KOCHEN_BEENDEN);
	if (s->timer) {
		char tm[28], ts[16];
		zeit_text(ts, sizeof(ts), s->timer_rest_ms);
		snprintf(tm, sizeof(tm), LV_SYMBOL_BELL " %s", s->timer_abgelaufen ? "Fertig" : ts);
		text_setzen(ansicht.kopf_timer, tm);
		farbe_setzen(ansicht.kopf_timer, s->timer_abgelaufen ? FARBE_WARNUNG
		                                 : s->timer_laeuft   ? FARBE_AKZENT
		                                                     : FARBE_DRITT);
	}
	sichtbar_setzen(ansicht.kopf_timer, s->timer);
}

/* --- 2. Kochschritt mit Ziel --------------------------------------------- */

static void ziel_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.fuellung = z_fuellung_bauen(s);
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	kopf_rechts_bauen(s, &styr_zeile_44_fett, FARBE_AKZENT);

	const lv_font_t *f = &styr_aktion_34;
	ansicht.meldung = z_text(s, f, FARBE_WARNUNG, Z_RAND, S_MELDUNG_B, Z_STATUS_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
	ansicht.zusatz = z_text(s, f, FARBE_DRITT, S_SKALA_X, S_SKALA_B, Z_STATUS_GRUNDLINIE, LV_TEXT_ALIGN_RIGHT);
	ansicht.status_rechts =
		z_text(s, f, FARBE_DRITT, S_NR_X, Z_RECHTS - S_NR_X, Z_STATUS_GRUNDLINIE, LV_TEXT_ALIGN_RIGHT);

	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
	zahl_tippbar(ansicht.gross, false);
	koch_fuss_bauen(s);
}

static void ziel_zeigen(const sicht_t *s)
{
	z_titel_setzen(ansicht.kopf_titel, s->zutat ? s->zutat : "");

	char nr[16] = "", skala[16] = "";
	if (s->zutaten > 1) snprintf(nr, sizeof(nr), "%d / %d", s->zutat_nr, s->zutaten);
	if (s->koch_skalierung != 100 && s->koch_skalierung > 0) {
		int zehntel = s->koch_skalierung / 10;
		snprintf(skala, sizeof(skala), "%d,%d" MAL, zehntel / 10, zehntel % 10);
	}
	text_setzen(ansicht.status_rechts, nr);
	text_setzen(ansicht.zusatz, skala);
	text_setzen(ansicht.meldung, meldung_text(s));

	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	z_zahl_setzen(ansicht.gross, z, "g");
	z_zahl_fokus(ansicht.gross, s->fokus_knopf == FOKUS_KOCHEN_ZAHL);

	float anteil = ablauf_anteil((float)s->gramm, s->ziel_g);
	int lage = ablauf_ziel_lage((float)s->gramm, s->ziel_g);
	z_fuellung_setzen(ansicht.fuellung, anteil, lage > 0);
	z_zahl_farbe(ansicht.gross, lage > 0 ? FARBE_WARNUNG : lage == 0 ? FARBE_AKZENT : FARBE_TEXT);

	char rest[40];
	float diff = (float)s->gramm - s->ziel_g;
	if (lage == 0) snprintf(rest, sizeof(rest), "Getroffen");
	else if (lage > 0) ziel_gramm_text(rest, sizeof(rest), "zu viel ", diff);
	else ziel_gramm_text(rest, sizeof(rest), "noch ", -diff);
	text_setzen(ansicht.kopf_rechts, rest);
	farbe_setzen(ansicht.kopf_rechts, lage > 0 ? FARBE_WARNUNG : FARBE_AKZENT);

	koch_fuss_zeigen(s);
}

/* --- 3. Kochschritt ohne Wiegen ------------------------------------------ */

/* Text 120..360. Mit Foto (auch wenn es noch lädt) steht es links und der
 * Text rechts daneben; so springt nichts, wenn es spät oder nie kommt. */
#define T_Y 120
#define T_H 240
#define T_BILD_X Z_RAND
#define T_TEXT_MIT_BILD_X (Z_RAND + BILD_B + 32)

static void text_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.mit_bild_platz = si->bild_erwartet;
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	kopf_rechts_bauen(s, &styr_text_36, FARBE_DRITT);

	int32_t tx = Z_RAND;
	if (ansicht.mit_bild_platz) {
		lv_obj_t *rahmen = flaeche_neu(s, T_BILD_X, T_Y, BILD_B, BILD_H, FARBE_GRUND, KNOPF_R);
		lv_obj_set_style_clip_corner(rahmen, true, 0);
		ansicht.bild = lv_image_create(rahmen);
		lv_obj_set_size(ansicht.bild, BILD_B, BILD_H);
		lv_image_set_inner_align(ansicht.bild, LV_IMAGE_ALIGN_COVER);
		lv_obj_set_hidden(ansicht.bild, true);
		tx = T_TEXT_MIT_BILD_X;
	}
	ansicht.text = text_neu(s, &styr_zeile_44, FARBE_TEXT, "");
	lv_label_set_long_mode(ansicht.text, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_line_space(ansicht.text, 8, 0);
	lv_obj_set_pos(ansicht.text, tx, T_Y);
	lv_obj_set_size(ansicht.text, Z_RECHTS - tx, T_H);
	koch_fuss_bauen(s);
}

static void text_zeigen(const sicht_t *s)
{
	z_titel_setzen(ansicht.kopf_titel, s->rezept_titel && s->rezept_titel[0] ? s->rezept_titel : "Rezept");
	char seiten[24] = "";
	if (s->seiten > 0) snprintf(seiten, sizeof(seiten), "%d / %d", s->seite_nr, s->seiten);
	text_setzen(ansicht.kopf_rechts, seiten);

	if (ansicht.bild) {
		bool da = s->bild && aktuelles_foto;
		if (da) foto_setzen(ansicht.bild, aktuelles_foto);
		sichtbar_setzen(ansicht.bild, da);
	}

	/* Groß, wenn der Text so passt, sonst 36 px; die Lage bleibt. */
	const char *t = s->text ? s->text : "";
	uint32_t k = 2166136261u;
	for (const unsigned char *c = (const unsigned char *)t; *c; c++) k = (k ^ *c) * 16777619u;
	if (k != ansicht.text_kennung) {
		ansicht.text_kennung = k;
		int32_t breite = lv_obj_get_style_width(ansicht.text, 0);
		lv_point_t p;
		lv_text_get_size(&p, t, &styr_zeile_44, 0, 8, breite, LV_TEXT_FLAG_NONE);
		schrift_setzen(ansicht.text, p.y <= T_H ? &styr_zeile_44 : &styr_text_36);
		text_setzen(ansicht.text, t);
	}

	koch_fuss_zeigen(s);
}

static bool text_neu_bauen(const sicht_t *s)
{
	return ansicht.mit_bild_platz != s->bild_erwartet;
}

/* --- 4. Vorratsauftrag --------------------------------------------------- */

static void vorrat_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.fuellung = z_fuellung_bauen(s);
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	kopf_rechts_bauen(s, &styr_text_36, FARBE_DRITT);
	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
	zahl_tippbar(ansicht.gross, false);
	ansicht.knopf = z_knopf(s, "\xC3\x9C" "bernehmen", NULL, EINGABE_WEITER, 0);
	const lv_font_t *f = &styr_aktion_34;
	ansicht.fuss_rechts = z_text(s, f, FARBE_AKZENT, Z_RAND, Z_INHALT_B, z_grundlinie_mittig(f, Z_FUSS_MITTE),
	                             LV_TEXT_ALIGN_RIGHT);
	text_setzen(ansicht.fuss_rechts, LV_SYMBOL_OK " Gesendet");
}

static void vorrat_zeigen(const sicht_t *s)
{
	z_titel_setzen(ansicht.kopf_titel, s->vorrat_name ? s->vorrat_name : "Vorrat");
	char b[40];
	ziel_gramm_text(b, sizeof(b), "bisher ", s->bisher_g);
	text_setzen(ansicht.kopf_rechts, b);

	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	z_zahl_setzen(ansicht.gross, z, "g");
	z_zahl_fokus(ansicht.gross, s->fokus_knopf == FOKUS_VORRAT_ZAHL);
	/* Gegen den bisherigen Vorrat; mehr als bisher ist keine Warnung. */
	z_fuellung_setzen(ansicht.fuellung, s->bisher_g > 0 ? (float)s->gramm / s->bisher_g : 0.0f, false);

	/* Gesendet: kein Knopf mehr, nur die Bestätigung an seiner Stelle. */
	sichtbar_setzen(ansicht.knopf, !s->angebot_gesendet);
	sichtbar_setzen(ansicht.fuss_rechts, s->angebot_gesendet);
	knopf_fokus(ansicht.knopf, s->fokus_knopf == FOKUS_VORRAT_UEBERNEHMEN, true);
}

/* --- 18. Kochen beenden (Rückfrage) -------------------------------------- */

static void kochen_beenden_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = kopf_titel(s, "Kochen beenden?", 640, true);
	ansicht.text = text_neu(s, &styr_titel_48, FARBE_TEXT, "");
	lv_label_set_long_mode(ansicht.text, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_size(ansicht.text, INHALT_B, styr_titel_48.line_height);
	lv_obj_set_pos(ansicht.text, RAND, 150);

	lv_obj_t *hinw = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Die Kochsitzung wird in Styr beendet.");
	lv_obj_set_pos(hinw, RAND, 226);

	ansicht.nebenknopf = knopf_primaer(s, "Weiterkochen", 268, EINGABE_SCHLIESSEN, 0);
	lv_obj_set_pos(ansicht.nebenknopf, RAND, FUSS_Y);
	ansicht.knopf = knopf_sekundaer(s, "Beenden", 220, FARBE_WARNUNG, EINGABE_WEITER, 0);
	lv_obj_set_pos(ansicht.knopf, BREITE - RAND - lv_obj_get_style_width(ansicht.knopf, 0), FUSS_Y);
}

static void kochen_beenden_zeigen(const sicht_t *s)
{
	text_setzen(ansicht.text, s->rezept_titel && s->rezept_titel[0] ? s->rezept_titel : "Aktives Rezept");
	knopf_fokus(ansicht.nebenknopf, s->fokus_knopf == 0, true);
	knopf_fokus(ansicht.knopf, s->fokus_knopf == 1, false);
}

const seitenart_t seite_kochen_ziel = {ziel_bauen, ziel_zeigen, NULL, false};
const seitenart_t seite_kochen_text = {text_bauen, text_zeigen, text_neu_bauen, true};
const seitenart_t seite_vorrat = {vorrat_bauen, vorrat_zeigen, NULL, false};
const seitenart_t seite_kochen_beenden = {kochen_beenden_bauen, kochen_beenden_zeigen, NULL, false};
