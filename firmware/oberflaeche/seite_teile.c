/*
 * Bausteine, die mehrere Seiten teilen: Text an einer Grundlinie
 * ausrichten, Zahl mit Einheit, Meldung im Kopf, Bildlaufleiste,
 * Kopfzeile rechts, Knöpfe der Fußzeile, Bestätigung "fertig".
 */
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

void text_mittig(lv_obj_t *l, int32_t mitte_x, int32_t basis)
{
	const lv_font_t *f = lv_obj_get_style_text_font(l, 0);
	lv_obj_set_pos(l, mitte_x - textbreite(lv_label_get_text(l), f) / 2, basis - grundlinie(f));
}

void text_links(lv_obj_t *l, int32_t x, int32_t basis)
{
	lv_obj_set_pos(l, x, basis - grundlinie(lv_obj_get_style_text_font(l, 0)));
}

void text_rechts(lv_obj_t *l, int32_t rechts_x, int32_t basis)
{
	const lv_font_t *f = lv_obj_get_style_text_font(l, 0);
	lv_obj_set_pos(l, rechts_x - textbreite(lv_label_get_text(l), f), basis - grundlinie(f));
}

/* Zahl und Einheit gemeinsam mittig auf einer Grundlinie. */
void zahl_einheit_mittig(lv_obj_t *zahl, lv_obj_t *einheit, const char *z, const char *e, int32_t mitte_x,
                         int32_t basis)
{
	if (strcmp(ansicht.zahl_text, z) == 0 && strcmp(ansicht.einheit_text, e) == 0 && ansicht.gebaut) return;
	snprintf(ansicht.zahl_text, sizeof(ansicht.zahl_text), "%s", z);
	snprintf(ansicht.einheit_text, sizeof(ansicht.einheit_text), "%s", e);
	text_setzen(zahl, z);
	text_setzen(einheit, e);
	const lv_font_t *fz = lv_obj_get_style_text_font(zahl, 0);
	const lv_font_t *fe = lv_obj_get_style_text_font(einheit, 0);
	int32_t bz = textbreite(z, fz);
	int32_t be = textbreite(e, fe);
	int32_t luecke = (z[0] && e[0]) ? 14 : 0;
	int32_t x = mitte_x - (bz + luecke + be) / 2;
	lv_obj_set_pos(zahl, x, basis - grundlinie(fz));
	lv_obj_set_pos(einheit, x + bz + luecke, basis - grundlinie(fe));
}

/* Zahl und Einheit linksbündig auf einer Grundlinie. */
void zahl_einheit_links(lv_obj_t *zahl, lv_obj_t *einheit, const char *z, const char *e, int32_t x, int32_t basis)
{
	if (strcmp(ansicht.zahl_text, z) == 0 && strcmp(ansicht.einheit_text, e) == 0 && ansicht.gebaut) return;
	snprintf(ansicht.zahl_text, sizeof(ansicht.zahl_text), "%s", z);
	snprintf(ansicht.einheit_text, sizeof(ansicht.einheit_text), "%s", e);
	text_setzen(zahl, z);
	text_setzen(einheit, e);
	const lv_font_t *fz = lv_obj_get_style_text_font(zahl, 0);
	const lv_font_t *fe = lv_obj_get_style_text_font(einheit, 0);
	int32_t bz = textbreite(z, fz);
	lv_obj_set_pos(zahl, x, basis - grundlinie(fz));
	lv_obj_set_pos(einheit, x + bz + 12, basis - grundlinie(fe));
}

const char *meldung_text(const sicht_t *s)
{
	switch (s->meldung) {
	case MELDUNG_STYR_ANTWORTET_NICHT: return "Styr antwortet nicht";
	case MELDUNG_NICHT_GEKOPPELT: return "Nicht mehr gekoppelt";
	case MELDUNG_ZERTIFIKAT: return zertifikat_titel(s->zertifikat);
	default: return "";
	}
}

void scroll_leiste_bauen(lv_obj_t *s)
{
	lv_obj_t *spur = flaeche_neu(s, BREITE - 14, INHALT_Y + 8, 4, INHALT_H - 16, FARBE_SPUR, 2);
	lv_obj_set_clickable(spur, false);
	ansicht.scroll_daumen = flaeche_neu(spur, 0, 0, 4, 60, FARBE_AKZENT, 2);
	lv_obj_set_clickable(ansicht.scroll_daumen, false);
}

void scroll_leiste_setzen(int erste, int sichtbar, int gesamt)
{
	if (!ansicht.scroll_daumen || gesamt <= sichtbar) {
		if (ansicht.scroll_daumen) sichtbar_setzen(lv_obj_get_parent(ansicht.scroll_daumen), false);
		return;
	}
	sichtbar_setzen(lv_obj_get_parent(ansicht.scroll_daumen), true);
	int32_t spur_h = INHALT_H - 16;
	int32_t h = spur_h * sichtbar / gesamt;
	if (h < 28) h = 28;
	int32_t y = (spur_h - h) * erste / (gesamt - sichtbar);
	lv_obj_set_size(ansicht.scroll_daumen, 4, h);
	lv_obj_set_y(ansicht.scroll_daumen, y);
}

void kopf_meta_zeigen(const sicht_t *s, const char *rechts_text)
{
	int32_t rx = BREITE - RAND;
	if (ansicht.kopf_timer) {
		if (s->timer) {
			char tm[24], t[16];
			zeit_text(t, sizeof(t), s->timer_rest_ms);
			snprintf(tm, sizeof(tm), LV_SYMBOL_BELL " %s", s->timer_abgelaufen ? "Fertig" : t);
			text_setzen(ansicht.kopf_timer, tm);
			farbe_setzen(ansicht.kopf_timer, s->timer_abgelaufen ? FARBE_WARNUNG
			                           : s->timer_laeuft   ? FARBE_AKZENT
			                                               : FARBE_DRITT);
			int32_t w = textbreite(tm, &styr_aktion_34);
			lv_obj_set_pos(ansicht.kopf_timer, rx - w, (KOPF_H - styr_aktion_34.line_height) / 2);
			sichtbar_setzen(ansicht.kopf_timer, true);
			rx -= w + 24;
		} else {
			sichtbar_setzen(ansicht.kopf_timer, false);
		}
	}
	if (ansicht.kopf_rechts) {
		text_setzen(ansicht.kopf_rechts, rechts_text ? rechts_text : "");
		int32_t w = textbreite(rechts_text ? rechts_text : "", &styr_aktion_34);
		lv_obj_set_pos(ansicht.kopf_rechts, rx - w, (KOPF_H - styr_aktion_34.line_height) / 2);
		sichtbar_setzen(ansicht.kopf_rechts, rechts_text && rechts_text[0]);
	}
}

void fuss_primaer(lv_obj_t *s, const char *text, int32_t min_b, eingabe_t e, int wert)
{
	ansicht.knopf = knopf_primaer(s, text, min_b, e, wert);
	lv_obj_set_pos(ansicht.knopf, BREITE - RAND - lv_obj_get_style_width(ansicht.knopf, 0), FUSS_Y);
}

void fuss_sekundaer(lv_obj_t *s, const char *text, int32_t min_b, uint32_t farbe, eingabe_t e, int wert)
{
	ansicht.nebenknopf = knopf_sekundaer(s, text, min_b, farbe, e, wert);
	lv_obj_set_pos(ansicht.nebenknopf, RAND, FUSS_Y);
}

void fertig_bauen(lv_obj_t *s, const char *was, const char *name)
{
	lv_obj_t *ic = text_neu(s, &styr_aktion_34, FARBE_AKZENT, LV_SYMBOL_OK);
	text_mittig(ic, BREITE / 2, 184);
	lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_TEXT, was);
	text_mittig(a, BREITE / 2, 250);
	if (name && name[0]) {
		lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT, name);
		text_mittig(b, BREITE / 2, 308);
	}
}
