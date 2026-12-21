/*
 * Entdecken: Rezepte aus Styr durchblättern, ein Rezept ansehen, seine
 * Schritte lesen. Mit Foto oder rein typografisch.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

/* --- 17. Entdecken (Übersicht, Rezept, Schritte) ------------------------- */

static int entdecken_liste_modus(const sicht_t *s)
{
	if (!s->gekoppelt) return 0;
	if (s->entdecken_laedt) return 2;
	if (s->entdecken_offline) return 1;
	if (s->entdecken_leer || !s->entdecken_eintrag) return 3;
	return (s->bild && aktuelles_foto) ? 5 : 4;
}

static int entdecken_rezept_modus(const sicht_t *s)
{
	if (s->entdecken_laedt) return 0;
	if (s->entdecken_offline || !s->entdecken_rezept) return 1;
	return (s->bild && aktuelles_foto) ? 3 : 2;
}

static void rezept_meta_text(char *aus, size_t n, int16_t minuten, int16_t portionen, const char *trenner)
{
	if (minuten > 0 && portionen > 0)
		snprintf(aus, n, "%d Min.%s%d %s", minuten, trenner, portionen, portionen == 1 ? "Portion" : "Portionen");
	else if (minuten > 0)
		snprintf(aus, n, "%d Min.", minuten);
	else if (portionen > 0)
		snprintf(aus, n, "%d %s", portionen, portionen == 1 ? "Portion" : "Portionen");
	else
		aus[0] = '\0';
}

static int32_t entdecken_kopf_gewicht(const sicht_t *s, int32_t rechts_x)
{
	if (!ansicht.kopf_gewicht) return rechts_x;
	if (s->bereit && (s->gramm >= 2 || s->gramm <= -2)) {
		char g[24], t[32];
		gramm_text(g, sizeof(g), s->gramm);
		snprintf(t, sizeof(t), "%s g", g);
		text_setzen(ansicht.kopf_gewicht, t);
		int32_t w = textbreite(t, &styr_aktion_34);
		lv_obj_set_pos(ansicht.kopf_gewicht, rechts_x - w, (KOPF_H - styr_aktion_34.line_height) / 2);
		sichtbar_setzen(ansicht.kopf_gewicht, true);
		return rechts_x - w - 24;
	}
	sichtbar_setzen(ansicht.kopf_gewicht, false);
	return rechts_x;
}

static void entdecken_liste_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.entdecken_modus = entdecken_liste_modus(si);
	ansicht.kopf_titel = kopf_titel(s, "Entdecken", 380, true);
	ansicht.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");
	ansicht.kopf_gewicht = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
	lv_obj_set_ext_click_area(ansicht.kopf_gewicht, 18);
	antippbar(ansicht.kopf_gewicht, EINGABE_WIEGEN, 0);
	ansicht.meldung = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");

	if (ansicht.entdecken_modus == 0) {
		lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_TEXT, "Nicht gekoppelt");
		lv_obj_set_pos(a, RAND, 152);
		lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT,
		                       "Verbinde die Waage unter Einstellungen mit Styr.");
		lv_label_set_long_mode(b, LV_LABEL_LONG_MODE_WRAP);
		lv_obj_set_width(b, INHALT_B);
		lv_obj_set_pos(b, RAND, 224);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 196, FARBE_TEXT, EINGABE_WIEGEN, 0);
		fuss_primaer(s, "Einrichten", 240, EINGABE_WEITER, 0);
	} else if (ansicht.entdecken_modus == 1) {
		lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_TEXT, "Styr nicht erreichbar");
		lv_obj_set_pos(a, RAND, 152);
		lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT,
		                       "Rezepte erscheinen, sobald Styr verbunden ist.");
		lv_label_set_long_mode(b, LV_LABEL_LONG_MODE_WRAP);
		lv_obj_set_width(b, INHALT_B);
		lv_obj_set_pos(b, RAND, 224);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 196, FARBE_TEXT, EINGABE_WIEGEN, 0);
		ansicht.knopf = knopf_sekundaer(s, LV_SYMBOL_REFRESH "  Erneut", 220, FARBE_AKZENT, EINGABE_NEU_SUCHEN, 0);
		lv_obj_set_pos(ansicht.knopf, BREITE - RAND - lv_obj_get_style_width(ansicht.knopf, 0), FUSS_Y);
	} else if (ansicht.entdecken_modus == 2) {
		lv_obj_t *a = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Rezepte werden geladen");
		text_mittig(a, BREITE / 2, 240);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 196, FARBE_TEXT, EINGABE_WIEGEN, 0);
	} else if (ansicht.entdecken_modus == 3) {
		lv_obj_t *a = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Noch keine Rezepte in Styr.");
		text_mittig(a, BREITE / 2, 240);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 196, FARBE_TEXT, EINGABE_WIEGEN, 0);
	} else {
		/* Rezept mit Foto (5) oder reine Typografie ohne Platzhalterbild (4). */
		lv_obj_t *zone = flaeche_neu(s, RAND, 96, INHALT_B, 272, FARBE_GRUND, 0);
		lv_obj_set_style_bg_opa(zone, LV_OPA_TRANSP, 0);
		antippbar(zone, EINGABE_WEITER, 0);

		if (ansicht.entdecken_modus == 5) {
			lv_obj_t *rahmen = flaeche_neu(s, RAND, 110, 400, 240, FARBE_GRUND, KNOPF_R);
			lv_obj_set_style_clip_corner(rahmen, true, 0);
			lv_obj_set_clickable(rahmen, false);
			ansicht.bild = lv_image_create(rahmen);
			lv_image_set_src(ansicht.bild, aktuelles_foto);
			lv_obj_set_size(ansicht.bild, 400, 240);
			lv_image_set_inner_align(ansicht.bild, LV_IMAGE_ALIGN_COVER);
			lv_obj_set_clickable(ansicht.bild, false);

			ansicht.text = text_neu(s, &styr_titel_48, FARBE_TEXT, "");
			lv_label_set_long_mode(ansicht.text, LV_LABEL_LONG_MODE_DOTS);
			lv_obj_set_style_text_line_space(ansicht.text, 6, 0);
			lv_obj_set_pos(ansicht.text, 460, 112);
			lv_obj_set_size(ansicht.text, 308, 176);
			lv_obj_set_clickable(ansicht.text, false);

			ansicht.zusatz = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
			lv_obj_set_style_text_line_space(ansicht.zusatz, 6, 0);
			lv_obj_set_pos(ansicht.zusatz, 460, 270);
			lv_obj_set_clickable(ansicht.zusatz, false);
		} else {
			/* Ohne Foto: klare, großzügige Typografie über volle Breite. */
			ansicht.text = text_neu(s, &styr_titel_48, FARBE_TEXT, "");
			lv_label_set_long_mode(ansicht.text, LV_LABEL_LONG_MODE_DOTS);
			lv_obj_set_style_text_line_space(ansicht.text, 8, 0);
			lv_obj_set_pos(ansicht.text, RAND, 134);
			lv_obj_set_size(ansicht.text, INHALT_B, 148);
			lv_obj_set_clickable(ansicht.text, false);

			ansicht.zusatz = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
			lv_obj_set_pos(ansicht.zusatz, RAND, 294);
			lv_obj_set_clickable(ansicht.zusatz, false);
		}

		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 196, FARBE_TEXT, EINGABE_WIEGEN, 0);
		ansicht.drittknopf = knopf_sekundaer(s, LV_SYMBOL_LEFT, 84, FARBE_TEXT, EINGABE_MINUS, 0);
		lv_obj_set_width(ansicht.drittknopf, 84);
		lv_obj_set_pos(ansicht.drittknopf, 320, FUSS_Y);
		ansicht.viertknopf = knopf_sekundaer(s, LV_SYMBOL_RIGHT, 84, FARBE_TEXT, EINGABE_PLUS, 0);
		lv_obj_set_width(ansicht.viertknopf, 84);
		lv_obj_set_pos(ansicht.viertknopf, 420, FUSS_Y);
		fuss_primaer(s, "Ansehen", 240, EINGABE_WEITER, 0);
	}
}

static void entdecken_liste_zeigen(const sicht_t *s)
{
	int32_t rx = BREITE - RAND;
	if (s->entdecken_eintrag && s->entdecken_anzahl > 0) {
		char idx[24];
		int gesamt = s->entdecken_gesamt > s->entdecken_anzahl ? s->entdecken_gesamt : s->entdecken_anzahl;
		snprintf(idx, sizeof(idx), "%d / %d", s->entdecken_index, gesamt);
		text_setzen(ansicht.kopf_rechts, idx);
		int32_t w = textbreite(idx, &styr_aktion_34);
		lv_obj_set_pos(ansicht.kopf_rechts, rx - w, (KOPF_H - styr_aktion_34.line_height) / 2);
		sichtbar_setzen(ansicht.kopf_rechts, true);
		rx -= w + 24;
	} else {
		sichtbar_setzen(ansicht.kopf_rechts, false);
	}

	rx = entdecken_kopf_gewicht(s, rx);

	if (s->entdecken_cache) {
		text_setzen(ansicht.meldung, "Offline");
		int32_t w = textbreite("Offline", &styr_klein_28);
		lv_obj_set_pos(ansicht.meldung, rx - w, (KOPF_H - styr_klein_28.line_height) / 2);
		sichtbar_setzen(ansicht.meldung, true);
	} else {
		sichtbar_setzen(ansicht.meldung, false);
	}

	if (!s->entdecken_eintrag || !ansicht.text) return;
	const entdecken_eintrag_t *e = s->entdecken_eintrag;
	if (ansicht.entdecken_modus == 5) {
		if (ansicht.bild && aktuelles_foto) lv_image_set_src(ansicht.bild, aktuelles_foto);
		bool lang = textbreite(e->titel, &styr_titel_48) > 308 * 2 - 40;
		lv_obj_set_style_text_font(ansicht.text, lang ? &styr_text_36 : &styr_titel_48, 0);
		lv_obj_set_style_text_line_space(ansicht.text, lang ? 2 : 6, 0);
		lv_obj_set_pos(ansicht.text, 460, lang ? 104 : 122);
		lv_obj_set_size(ansicht.text, 308, lang ? 204 : 140);
		text_setzen(ansicht.text, e->titel);

		char meta[48];
		rezept_meta_text(meta, sizeof(meta), e->minuten, e->portionen, "\n");
		if (lang) rezept_meta_text(meta, sizeof(meta), e->minuten, e->portionen, "  " MITTELPUNKT "  ");
		lv_obj_set_style_text_font(ansicht.zusatz, lang ? &styr_klein_28 : &styr_text_36, 0);
		lv_obj_set_pos(ansicht.zusatz, 460, lang ? 316 : (textbreite(e->titel, &styr_titel_48) > 308 ? 256 : 206));
		text_setzen(ansicht.zusatz, meta);
		sichtbar_setzen(ansicht.zusatz, meta[0] != '\0');
	} else {
		text_setzen(ansicht.text, e->titel);
		char meta[48];
		rezept_meta_text(meta, sizeof(meta), e->minuten, e->portionen, "  " MITTELPUNKT "  ");
		text_setzen(ansicht.zusatz, meta);
		sichtbar_setzen(ansicht.zusatz, meta[0] != '\0');
	}

	if (ansicht.drittknopf) knopf_aktiv(ansicht.drittknopf, s->entdecken_index > 1);
	if (ansicht.viertknopf) knopf_aktiv(ansicht.viertknopf, s->entdecken_index < s->entdecken_anzahl);
}

static void entdecken_rezept_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.entdecken_modus = entdecken_rezept_modus(si);
	ansicht.entdecken_hat_schritte = si->entdecken_schritte > 0;
	const char *titel = si->entdecken_rezept ? si->entdecken_rezept->titel : "Rezept";
	ansicht.kopf_titel = kopf_titel(s, titel, 480, true);
	ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_ZWEIT, "");
	ansicht.kopf_gewicht = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
	lv_obj_set_ext_click_area(ansicht.kopf_gewicht, 18);
	antippbar(ansicht.kopf_gewicht, EINGABE_WIEGEN, 0);

	if (ansicht.entdecken_modus == 0) {
		lv_obj_t *a = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Rezept wird geladen");
		text_mittig(a, BREITE / 2, 240);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Liste", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	} else if (ansicht.entdecken_modus == 1) {
		lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_TEXT, "Styr nicht erreichbar");
		lv_obj_set_pos(a, RAND, 152);
		lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Das Rezept konnte nicht geladen werden.");
		lv_obj_set_pos(b, RAND, 224);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Liste", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
		ansicht.drittknopf = knopf_sekundaer(s, "Wiegen", 156, FARBE_ZWEIT, EINGABE_WIEGEN, 0);
		lv_obj_set_pos(ansicht.drittknopf, RAND + 184 + KNOPF_ABSTAND, FUSS_Y);
	} else {
		bool mit_foto = (ansicht.entdecken_modus == 3);
		if (mit_foto) {
			lv_obj_t *rahmen = flaeche_neu(s, RAND, 102, 300, 224, FARBE_GRUND, KNOPF_R);
			lv_obj_set_style_clip_corner(rahmen, true, 0);
			ansicht.bild = lv_image_create(rahmen);
			lv_image_set_src(ansicht.bild, aktuelles_foto);
			lv_obj_set_size(ansicht.bild, 300, 224);
			lv_image_set_inner_align(ansicht.bild, LV_IMAGE_ALIGN_COVER);

			ansicht.zusatz = text_neu(s, &styr_klein_28, FARBE_ZWEIT, "");
			lv_obj_set_pos(ansicht.zusatz, RAND, 338);

			/* Rechts: 5 Zutatenzeilen à 52 px */
			for (int i = 0; i < 5; i++) {
				int32_t y = 100 + i * 52;
				lv_obj_t *z = flaeche_neu(s, 356, y, 412, 52, FARBE_GRUND, 0);
				lv_obj_set_style_bg_opa(z, LV_OPA_TRANSP, 0);
				ansicht.zeilen[i].zeile = z;
				ansicht.zeilen[i].name = text_neu(z, &styr_klein_28, FARBE_TEXT, "");
				lv_label_set_long_mode(ansicht.zeilen[i].name, LV_LABEL_LONG_MODE_DOTS);
				lv_obj_set_pos(ansicht.zeilen[i].name, 0, (52 - styr_klein_28.line_height) / 2);
				lv_obj_set_size(ansicht.zeilen[i].name, 276, styr_klein_28.line_height);
				ansicht.zeilen[i].wert = text_neu(z, &styr_klein_28, FARBE_AKZENT, "");
				lv_obj_align(ansicht.zeilen[i].wert, LV_ALIGN_RIGHT_MID, 0, 0);
				if (i < 4) linie_neu(z, 0, 51, 412, 1);
				antippbar(z, EINGABE_PLUS, 0);
			}
			scroll_leiste_bauen(s);
		} else {
			/* Ohne Foto: 2 Spalten x 5 Zeilen = 10 Zutaten gleichzeitig sichtbar. */
			linie_neu(s, BREITE / 2, 104, 1, 254);
			for (int i = 0; i < 10; i++) {
				int col = i / 5;
				int row = i % 5;
				int32_t x = col == 0 ? RAND : 420;
				int32_t w = 348;
				int32_t y = 100 + row * 52;
				lv_obj_t *z = flaeche_neu(s, x, y, w, 52, FARBE_GRUND, 0);
				lv_obj_set_style_bg_opa(z, LV_OPA_TRANSP, 0);
				ansicht.zeilen[i].zeile = z;
				ansicht.zeilen[i].name = text_neu(z, &styr_klein_28, FARBE_TEXT, "");
				lv_label_set_long_mode(ansicht.zeilen[i].name, LV_LABEL_LONG_MODE_DOTS);
				lv_obj_set_pos(ansicht.zeilen[i].name, 0, (52 - styr_klein_28.line_height) / 2);
				lv_obj_set_size(ansicht.zeilen[i].name, 232, styr_klein_28.line_height);
				ansicht.zeilen[i].wert = text_neu(z, &styr_klein_28, FARBE_AKZENT, "");
				lv_obj_align(ansicht.zeilen[i].wert, LV_ALIGN_RIGHT_MID, 0, 0);
				if (row < 4) linie_neu(z, 0, 51, w, 1);
				antippbar(z, EINGABE_PLUS, 0);
			}
			scroll_leiste_bauen(s);
		}

		ansicht.fehler = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");

		/* Fußzeile exakt 736 px: Liste (168) + Wiegen (148) + Schritte (180) + Kochen (192) */
		ansicht.nebenknopf = knopf_sekundaer(s, LV_SYMBOL_LEFT "  Liste", 168, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
		lv_obj_set_width(ansicht.nebenknopf, 168);
		lv_obj_set_pos(ansicht.nebenknopf, RAND, FUSS_Y);

		ansicht.viertknopf = knopf_sekundaer(s, "Wiegen", 148, FARBE_ZWEIT, EINGABE_WIEGEN, 0);
		lv_obj_set_width(ansicht.viertknopf, 148);
		lv_obj_set_pos(ansicht.viertknopf, RAND + 168 + KNOPF_ABSTAND, FUSS_Y);

		if (ansicht.entdecken_hat_schritte) {
			ansicht.drittknopf = knopf_sekundaer(s, "Schritte", 180, FARBE_TEXT, EINGABE_WEITER, 0);
			lv_obj_set_width(ansicht.drittknopf, 180);
			lv_obj_set_pos(ansicht.drittknopf, RAND + 168 + KNOPF_ABSTAND + 148 + KNOPF_ABSTAND, FUSS_Y);
		}

		ansicht.knopf = knopf_primaer(s, "Kochen", 192, EINGABE_KOCHEN_STARTEN, 0);
		lv_obj_set_width(ansicht.knopf, 192);
		lv_obj_set_pos(ansicht.knopf, BREITE - RAND - 192, FUSS_Y);
	}
}

static void entdecken_rezept_zeigen(const sicht_t *s)
{
	const entdecken_rezept_t *r = s->entdecken_rezept;
	int32_t rx = BREITE - RAND;
	if (r && ansicht.entdecken_modus == 2) {
		char meta[48];
		rezept_meta_text(meta, sizeof(meta), r->minuten, r->portionen, " " MITTELPUNKT " ");
		text_setzen(ansicht.kopf_rechts, meta);
		if (meta[0]) {
			int32_t w = textbreite(meta, &styr_klein_28);
			lv_obj_set_pos(ansicht.kopf_rechts, rx - w, (KOPF_H - styr_klein_28.line_height) / 2);
			sichtbar_setzen(ansicht.kopf_rechts, true);
			rx -= w + 24;
		} else {
			sichtbar_setzen(ansicht.kopf_rechts, false);
		}
	} else {
		sichtbar_setzen(ansicht.kopf_rechts, false);
	}
	rx = entdecken_kopf_gewicht(s, rx);
	if (r) {
		int32_t tb = rx - RAND - 12;
		if (tb < 240) tb = 240;
		kopf_titel_setzen(ansicht.kopf_titel, r->titel, tb);
	}

	if (!r || ansicht.entdecken_modus < 2) return;

	if (ansicht.entdecken_modus == 3) {
		if (ansicht.bild && aktuelles_foto) lv_image_set_src(ansicht.bild, aktuelles_foto);
		char meta[48];
		rezept_meta_text(meta, sizeof(meta), r->minuten, r->portionen, "  " MITTELPUNKT "  ");
		text_setzen(ansicht.zusatz, meta);
		sichtbar_setzen(ansicht.zusatz, meta[0] != '\0');
	}

	int sichtbar = ansicht.entdecken_modus == 3 ? 5 : 10;
	int32_t zeile_b = ansicht.entdecken_modus == 3 ? 412 : 348;
	for (int i = 0; i < sichtbar; i++) {
		int idx = s->entdecken_zutat_ab + i;
		if (idx < r->anzahl_zutaten) {
			const char *menge = r->zutaten[idx].menge;
			int32_t mw = menge[0] ? textbreite(menge, &styr_klein_28) + 16 : 0;
			int32_t nw = zeile_b - mw;
			if (nw < 120) nw = 120;
			lv_obj_set_width(ansicht.zeilen[i].name, nw);
			text_setzen(ansicht.zeilen[i].name, r->zutaten[idx].name);
			text_setzen(ansicht.zeilen[i].wert, menge);
			sichtbar_setzen(ansicht.zeilen[i].zeile, true);
		} else {
			sichtbar_setzen(ansicht.zeilen[i].zeile, false);
		}
	}
	scroll_leiste_setzen(s->entdecken_zutat_ab, sichtbar, r->anzahl_zutaten);

	if (ansicht.knopf) {
		knopf_aktiv(ansicht.knopf, s->verbunden && !s->entdecken_kochen_gesendet);
		knopf_text_setzen(ansicht.knopf, s->entdecken_kochen_gesendet ? "Startet..." : "Kochen");
		knopf_fokus(ansicht.knopf, s->fokus_knopf == 0 && s->verbunden, true);
	}
	if (ansicht.drittknopf) knopf_fokus(ansicht.drittknopf, s->fokus_knopf == 1 || (s->fokus_knopf == 0 && !s->verbunden), false);
	if (ansicht.nebenknopf) knopf_fokus(ansicht.nebenknopf, s->fokus_knopf == (ansicht.entdecken_hat_schritte ? 2 : 1), false);
}

static void entdecken_schritt_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.mit_bild = si->bild && aktuelles_foto;
	ansicht.entdecken_schritt_nr = -1;
	const char *titel = si->entdecken_rezept ? si->entdecken_rezept->titel : "Schritte";
	ansicht.kopf_titel = kopf_titel(s, titel, 400, true);
	ansicht.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");
	ansicht.kopf_timer = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
	ansicht.kopf_gewicht = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
	lv_obj_set_ext_click_area(ansicht.kopf_gewicht, 18);
	antippbar(ansicht.kopf_gewicht, EINGABE_WIEGEN, 0);

	int32_t tx = RAND, tb = INHALT_B;
	if (ansicht.mit_bild) {
		lv_obj_t *rahmen = flaeche_neu(s, RAND, 108, BILD_B, BILD_H, FARBE_GRUND, KNOPF_R);
		lv_obj_set_style_clip_corner(rahmen, true, 0);
		ansicht.bild = lv_image_create(rahmen);
		lv_image_set_src(ansicht.bild, aktuelles_foto);
		lv_obj_set_size(ansicht.bild, BILD_B, BILD_H);
		lv_image_set_inner_align(ansicht.bild, LV_IMAGE_ALIGN_COVER);
		tx = RAND + BILD_B + 28;
		tb = BREITE - RAND - tx;
	}

	/* Scrollbarer Textbereich für mehrzeilige Zubereitungsschritte. */
	lv_obj_t *box = lv_obj_create(s);
	lv_obj_remove_style_all(box);
	lv_obj_set_pos(box, tx, 102);
	lv_obj_set_size(box, tb, 262);
	lv_obj_set_scrollable(box, true);
	lv_obj_set_scroll_dir(box, LV_DIR_VER);
	lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_AUTO);
	lv_obj_set_style_bg_color(box, lv_color_hex(FARBE_AKZENT), LV_PART_SCROLLBAR);
	lv_obj_set_style_bg_opa(box, LV_OPA_70, LV_PART_SCROLLBAR);
	lv_obj_set_style_width(box, 4, LV_PART_SCROLLBAR);
	lv_obj_set_style_radius(box, 2, LV_PART_SCROLLBAR);
	ansicht.text_box = box;

	ansicht.text = text_neu(box, &styr_text_36, FARBE_TEXT, "");
	lv_label_set_long_mode(ansicht.text, LV_LABEL_LONG_MODE_WRAP);
	lv_obj_set_style_text_line_space(ansicht.text, 8, 0);
	lv_obj_set_width(ansicht.text, tb - 14);
	lv_obj_set_pos(ansicht.text, 0, 2);

	/* Fußzeile exakt 736 px: Rezept (176) + < (84) + > (84) + Wiegen (148) + Kochen (180) */
	ansicht.nebenknopf = knopf_sekundaer(s, LV_SYMBOL_LEFT "  Rezept", 176, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	lv_obj_set_width(ansicht.nebenknopf, 176);
	lv_obj_set_pos(ansicht.nebenknopf, RAND, FUSS_Y);

	ansicht.drittknopf = knopf_sekundaer(s, LV_SYMBOL_LEFT, 84, FARBE_TEXT, EINGABE_ZURUECK, 0);
	lv_obj_set_width(ansicht.drittknopf, 84);
	lv_obj_set_pos(ansicht.drittknopf, RAND + 176 + KNOPF_ABSTAND, FUSS_Y);

	ansicht.viertknopf = knopf_sekundaer(s, LV_SYMBOL_RIGHT, 84, FARBE_TEXT, EINGABE_WEITER, 0);
	lv_obj_set_width(ansicht.viertknopf, 84);
	lv_obj_set_pos(ansicht.viertknopf, RAND + 176 + KNOPF_ABSTAND + 84 + KNOPF_ABSTAND, FUSS_Y);

	ansicht.fuenftknopf = knopf_sekundaer(s, "Wiegen", 148, FARBE_ZWEIT, EINGABE_WIEGEN, 0);
	lv_obj_set_width(ansicht.fuenftknopf, 148);
	lv_obj_set_pos(ansicht.fuenftknopf, RAND + 176 + KNOPF_ABSTAND + 84 + KNOPF_ABSTAND + 84 + KNOPF_ABSTAND, FUSS_Y);

	ansicht.knopf = knopf_primaer(s, "Kochen", 180, EINGABE_KOCHEN_STARTEN, 0);
	lv_obj_set_width(ansicht.knopf, 180);
	lv_obj_set_pos(ansicht.knopf, BREITE - RAND - 180, FUSS_Y);
}

static void entdecken_schritt_zeigen(const sicht_t *s)
{
	const entdecken_rezept_t *r = s->entdecken_rezept;
	if (!r || s->entdecken_schritt < 1 || s->entdecken_schritt > r->anzahl_schritte) return;
	const entdecken_schritt_t *st = &r->schritte[s->entdecken_schritt - 1];

	int32_t rx = BREITE - RAND;
	char idx[20];
	snprintf(idx, sizeof(idx), "%d / %d", s->entdecken_schritt, r->anzahl_schritte);
	text_setzen(ansicht.kopf_rechts, idx);
	int32_t wi = textbreite(idx, &styr_aktion_34);
	lv_obj_set_pos(ansicht.kopf_rechts, rx - wi, (KOPF_H - styr_aktion_34.line_height) / 2);
	rx -= wi + 24;

	if (st->minuten > 0) {
		char m[24];
		snprintf(m, sizeof(m), LV_SYMBOL_BELL " %d Min.", st->minuten);
		text_setzen(ansicht.kopf_timer, m);
		int32_t wm = textbreite(m, &styr_aktion_34);
		lv_obj_set_pos(ansicht.kopf_timer, rx - wm, (KOPF_H - styr_aktion_34.line_height) / 2);
		sichtbar_setzen(ansicht.kopf_timer, true);
		rx -= wm + 24;
	} else {
		sichtbar_setzen(ansicht.kopf_timer, false);
	}

	rx = entdecken_kopf_gewicht(s, rx);
	int32_t tb = rx - RAND - 12;
	if (tb < 200) tb = 200;
	kopf_titel_setzen(ansicht.kopf_titel, r->titel, tb);

	if (ansicht.bild && aktuelles_foto) lv_image_set_src(ansicht.bild, aktuelles_foto);
	if (ansicht.entdecken_schritt_nr != s->entdecken_schritt) {
		ansicht.entdecken_schritt_nr = s->entdecken_schritt;
		text_setzen(ansicht.text, st->text);
		if (ansicht.text_box) lv_obj_scroll_to_y(ansicht.text_box, 0, LV_ANIM_OFF);
	}
	knopf_aktiv(ansicht.viertknopf, s->entdecken_schritt < r->anzahl_schritte);
	knopf_aktiv(ansicht.knopf, s->verbunden && !s->entdecken_kochen_gesendet);
	knopf_text_setzen(ansicht.knopf, s->entdecken_kochen_gesendet ? "Startet..." : "Kochen");
}

static bool liste_neu(const sicht_t *s)
{
	return entdecken_liste_modus(s) != ansicht.entdecken_modus;
}

static bool rezept_neu(const sicht_t *s)
{
	return entdecken_rezept_modus(s) != ansicht.entdecken_modus ||
	       (s->entdecken_schritte > 0) != ansicht.entdecken_hat_schritte;
}

static bool schritt_neu(const sicht_t *s)
{
	return ansicht.mit_bild != (s->bild && aktuelles_foto);
}

const seitenart_t seite_entdecken_liste = {entdecken_liste_bauen, entdecken_liste_zeigen, liste_neu, true};
const seitenart_t seite_entdecken_rezept = {entdecken_rezept_bauen, entdecken_rezept_zeigen, rezept_neu, true};
const seitenart_t seite_entdecken_schritt = {entdecken_schritt_bauen, entdecken_schritt_zeigen, schritt_neu, true};
