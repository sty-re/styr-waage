/*
 * Aufträge aus Styr: Kochschritt mit Ziel, Kochschritt ohne Wiegen,
 * Rückfrage vor dem Beenden, Vorratsauftrag.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

/* --- 2. Kochschritt mit Ziel --------------------------------------------- */

static void ziel_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = kopf_titel(s, "", 510, true);
	ansicht.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");
	ansicht.kopf_timer = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");

	/* Tipp auf die Zahl = Tara */
	lv_obj_t *zone = flaeche_neu(s, RAND, 108, 360, 160, FARBE_GRUND, 0);
	lv_obj_set_style_bg_opa(zone, LV_OPA_TRANSP, 0);
	antippbar(zone, EINGABE_TARA, 0);

	ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	lv_obj_set_clickable(ansicht.zahl, false);
	ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	lv_obj_set_clickable(ansicht.einheit, false);

	ansicht.ziel_soll = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
	ansicht.ziel_rest = text_neu(s, &styr_titel_48, FARBE_AKZENT, "");

	balken_bauen(s, &ansicht.balken, RAND, 286, INHALT_B, 18, true);

	ansicht.meldung = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");
	text_links(ansicht.meldung, RAND, 356);

	ansicht.nebenknopf = knopf_sekundaer(s, LV_SYMBOL_LEFT "  Zur\xC3\xBC" "ck", 172, FARBE_TEXT, EINGABE_ZURUECK, 0);
	lv_obj_set_width(ansicht.nebenknopf, 172);
	lv_obj_set_pos(ansicht.nebenknopf, RAND, FUSS_Y);
	ansicht.drittknopf = knopf_sekundaer(s, "Tara", 128, FARBE_ZWEIT, EINGABE_TARA, 0);
	lv_obj_set_width(ansicht.drittknopf, 128);
	lv_obj_set_pos(ansicht.drittknopf, RAND + 172 + KNOPF_ABSTAND, FUSS_Y);
	ansicht.viertknopf = knopf_sekundaer(s, "Beenden", 172, FARBE_ZWEIT, EINGABE_KOCHEN_BEENDEN, 0);
	lv_obj_set_width(ansicht.viertknopf, 172);
	lv_obj_set_pos(ansicht.viertknopf, RAND + 172 + KNOPF_ABSTAND + 128 + KNOPF_ABSTAND, FUSS_Y);
	ansicht.knopf = knopf_primaer(s, "Weiter  " LV_SYMBOL_RIGHT, 216, EINGABE_WEITER, 0);
	lv_obj_set_width(ansicht.knopf, 216);
	lv_obj_set_pos(ansicht.knopf, BREITE - RAND - 216, FUSS_Y);
}

static void ziel_zeigen(const sicht_t *s)
{
	char meta[40] = "";
	if (s->koch_skalierung != 100 && s->koch_skalierung > 0) {
		int zehntel = s->koch_skalierung / 10;
		if (s->zutaten > 1)
			snprintf(meta, sizeof(meta), "%d,%d" MAL "  %d / %d", zehntel / 10, zehntel % 10, s->zutat_nr, s->zutaten);
		else snprintf(meta, sizeof(meta), "%d,%d" MAL, zehntel / 10, zehntel % 10);
	} else if (s->zutaten > 1) {
		snprintf(meta, sizeof(meta), "%d / %d", s->zutat_nr, s->zutaten);
	}
	kopf_meta_zeigen(s, meta);

	int32_t titel_b = INHALT_B - 16;
	if (s->timer) titel_b -= textbreite(lv_label_get_text(ansicht.kopf_timer), &styr_aktion_34) + 24;
	if (meta[0]) titel_b -= textbreite(meta, &styr_aktion_34) + 24;
	if (titel_b < 260) titel_b = 260;
	kopf_titel_setzen(ansicht.kopf_titel, s->zutat ? s->zutat : "", titel_b);

	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	zahl_einheit_links(ansicht.zahl, ansicht.einheit, z, "g", RAND, 244);

	float anteil = ablauf_anteil((float)s->gramm, s->ziel_g);
	int lage = ablauf_ziel_lage((float)s->gramm, s->ziel_g);
	balken_setzen(&ansicht.balken, anteil, lage > 0);
	farbe_setzen(ansicht.zahl, lage > 0 ? FARBE_WARNUNG : lage == 0 ? FARBE_AKZENT : FARBE_TEXT);

	char soll[40], rest[40];
	ziel_gramm_text(soll, sizeof(soll), "von ", s->ziel_g);
	text_setzen(ansicht.ziel_soll, soll);
	text_rechts(ansicht.ziel_soll, BREITE - RAND, 178);

	float diff = (float)s->gramm - s->ziel_g;
	if (lage == 0) snprintf(rest, sizeof(rest), "Getroffen");
	else if (lage > 0) ziel_gramm_text(rest, sizeof(rest), "+", diff);
	else ziel_gramm_text(rest, sizeof(rest), "noch ", -diff);
	text_setzen(ansicht.ziel_rest, rest);
	farbe_setzen(ansicht.ziel_rest, lage > 0 ? FARBE_WARNUNG : FARBE_AKZENT);
	text_rechts(ansicht.ziel_rest, BREITE - RAND, 244);

	const char *m = meldung_text(s);
	text_setzen(ansicht.meldung, m);
	sichtbar_setzen(ansicht.meldung, m[0] != '\0');
}

/* --- 3. Kochschritt ohne Wiegen ------------------------------------------ */


static void text_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.mit_bild = si->bild && aktuelles_foto;
	ansicht.kopf_titel = kopf_titel(s, si->rezept_titel && si->rezept_titel[0] ? si->rezept_titel : "Rezept", 460, true);
	ansicht.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");
	ansicht.kopf_timer = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");

	int32_t tx = RAND, tb = INHALT_B, ty = 112, th = 248;
	if (ansicht.mit_bild) {
		lv_obj_t *rahmen = flaeche_neu(s, RAND, 112, BILD_B, BILD_H, FARBE_GRUND, KNOPF_R);
		lv_obj_set_style_clip_corner(rahmen, true, 0);
		ansicht.bild = lv_image_create(rahmen);
		lv_image_set_src(ansicht.bild, aktuelles_foto);
		lv_obj_set_size(ansicht.bild, BILD_B, BILD_H);
		lv_image_set_inner_align(ansicht.bild, LV_IMAGE_ALIGN_COVER);
		tx = RAND + BILD_B + 32;
		tb = BREITE - RAND - tx;
	}
	ansicht.text = text_neu(s, &styr_text_36, FARBE_TEXT, "");
	lv_label_set_long_mode(ansicht.text, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_line_space(ansicht.text, 8, 0);
	lv_obj_set_pos(ansicht.text, tx, ty);
	lv_obj_set_size(ansicht.text, tb, th);

	ansicht.meldung = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");
	text_links(ansicht.meldung, RAND, 366);

	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Zur\xC3\xBC" "ck", 188, FARBE_TEXT, EINGABE_ZURUECK, 0);
	ansicht.drittknopf = knopf_sekundaer(s, "Beenden", 176, FARBE_ZWEIT, EINGABE_KOCHEN_BEENDEN, 0);
	lv_obj_set_pos(ansicht.drittknopf, RAND + lv_obj_get_style_width(ansicht.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, "Weiter  " LV_SYMBOL_RIGHT, 240, EINGABE_WEITER, 0);
}

static void text_zeigen(const sicht_t *s)
{
	char seiten[24] = "";
	if (s->seiten > 0) snprintf(seiten, sizeof(seiten), "%d / %d", s->seite_nr, s->seiten);
	kopf_meta_zeigen(s, seiten);
	kopf_titel_setzen(ansicht.kopf_titel, s->rezept_titel && s->rezept_titel[0] ? s->rezept_titel : "Rezept", 460);

	const char *t = s->text ? s->text : "";
	if (strcmp(lv_label_get_text(ansicht.text), t) != 0) {
		int32_t tx = ansicht.mit_bild ? RAND + BILD_B + 32 : RAND;
		int32_t tb = BREITE - RAND - tx;
		bool gross = !ansicht.mit_bild && textbreite(t, &styr_titel_48) <= 2 * tb - 100;
		lv_obj_set_style_text_font(ansicht.text, gross ? &styr_titel_48 : &styr_text_36, 0);
		lv_obj_set_pos(ansicht.text, tx, gross ? 156 : 112);
		lv_obj_set_size(ansicht.text, tb, gross ? 200 : 248);
		text_setzen(ansicht.text, t);
	}
	knopf_fokus(ansicht.knopf, s->fokus_knopf == 0, true);
	knopf_fokus(ansicht.nebenknopf, s->fokus_knopf == 1, false);
	const char *m = meldung_text(s);
	text_setzen(ansicht.meldung, m);
	sichtbar_setzen(ansicht.meldung, m[0] != '\0');
}

/* --- 4. Vorratsauftrag --------------------------------------------------- */

static void vorrat_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = kopf_titel(s, "", 560, true);
	ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Vorrat");
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("Vorrat", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	lv_obj_t *zone = flaeche_neu(s, 80, 104, BREITE - 160, 240, FARBE_GRUND, 0);
	lv_obj_set_style_bg_opa(zone, LV_OPA_TRANSP, 0);
	antippbar(zone, EINGABE_TARA, 0);

	ansicht.zahl = text_neu(s, &styr_zahl_200, FARBE_TEXT, "");
	lv_obj_set_clickable(ansicht.zahl, false);
	ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	lv_obj_set_clickable(ansicht.einheit, false);

	ansicht.zusatz = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
	fuss_primaer(s, "\xC3\x9C" "bernehmen", 268, EINGABE_WEITER, 0);
}

static void vorrat_zeigen(const sicht_t *s)
{
	kopf_titel_setzen(ansicht.kopf_titel, s->vorrat_name ? s->vorrat_name : "Vorrat", 560);
	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, "g", BREITE / 2, 316);
	char b[40];
	ziel_gramm_text(b, sizeof(b), "bisher ", s->bisher_g);
	text_setzen(ansicht.zusatz, b);
	lv_obj_set_pos(ansicht.zusatz, RAND, FUSS_Y + (KNOPF_H - styr_text_36.line_height) / 2);
	knopf_aktiv(ansicht.knopf, !s->angebot_gesendet);
	knopf_text_setzen(ansicht.knopf, s->angebot_gesendet ? LV_SYMBOL_OK "  Gesendet" : "\xC3\x9C" "bernehmen");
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

static bool text_neu_bauen(const sicht_t *s)
{
	return ansicht.mit_bild != (s->bild && aktuelles_foto);
}

const seitenart_t seite_kochen_ziel = {ziel_bauen, ziel_zeigen, NULL, false};
const seitenart_t seite_kochen_text = {text_bauen, text_zeigen, text_neu_bauen, true};
const seitenart_t seite_vorrat = {vorrat_bauen, vorrat_zeigen, NULL, false};
const seitenart_t seite_kochen_beenden = {kochen_beenden_bauen, kochen_beenden_zeigen, NULL, false};
