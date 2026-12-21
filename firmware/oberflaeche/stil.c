#include "stil.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static oberflaeche_ereignis_fn ereignis_fn;
static void *ereignis_ctx;

/* Wischgesten-Zustand (ein Zeiger auf dem Touchpanel). */
static lv_point_t wisch_start;
static bool wisch_aktiv;
static bool wisch_erkannt;

void stil_ziel(oberflaeche_ereignis_fn fn, void *ctx)
{
	ereignis_fn = fn;
	ereignis_ctx = ctx;
}

void stil_ereignis(eingabe_t e, int wert, const char *text)
{
	if (ereignis_fn) ereignis_fn(ereignis_ctx, e, wert, text);
}

lv_obj_t *seite_neu(void)
{
	lv_obj_t *s = lv_obj_create(NULL);
	lv_obj_remove_style_all(s);
	lv_obj_set_size(s, BREITE, HOEHE);
	lv_obj_set_style_bg_color(s, lv_color_hex(FARBE_GRUND), 0);
	lv_obj_set_style_bg_opa(s, LV_OPA_COVER, 0);
	lv_obj_set_scrollable(s, false);
	lv_obj_set_clickable(s, true);
	return s;
}

lv_obj_t *flaeche_neu(lv_obj_t *eltern, int32_t x, int32_t y, int32_t b, int32_t h, uint32_t farbe, int32_t radius)
{
	lv_obj_t *o = lv_obj_create(eltern);
	lv_obj_remove_style_all(o);
	lv_obj_set_pos(o, x, y);
	lv_obj_set_size(o, b, h);
	lv_obj_set_style_bg_color(o, lv_color_hex(farbe), 0);
	lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
	lv_obj_set_style_radius(o, radius, 0);
	lv_obj_set_scrollable(o, false);
	return o;
}

lv_obj_t *linie_neu(lv_obj_t *eltern, int32_t x, int32_t y, int32_t b, int32_t h)
{
	return flaeche_neu(eltern, x, y, b, h, FARBE_LINIE, 0);
}

/* Prüfsumme des zuletzt gesetzten Textes, im user_data des Labels. Mit
 * LV_LABEL_LONG_MODE_DOTS schreibt LVGL die Punkte in den Text selbst;
 * ein Vergleich mit lv_label_get_text() fände dann nie Gleichheit, und das
 * Label würde mit jedem Zeigen neu gezeichnet. */
static uintptr_t text_summe(const char *text)
{
	uint32_t h = 2166136261u;
	for (const unsigned char *p = (const unsigned char *)text; *p; p++) h = (h ^ *p) * 16777619u;
	return (uintptr_t)h | 1u;
}

lv_obj_t *text_neu(lv_obj_t *eltern, const lv_font_t *schrift, uint32_t farbe, const char *text)
{
	lv_obj_t *l = lv_label_create(eltern);
	lv_obj_set_style_text_font(l, schrift, 0);
	lv_obj_set_style_text_color(l, lv_color_hex(farbe), 0);
	if (!text) text = "";
	lv_label_set_text(l, text);
	lv_obj_set_user_data(l, (void *)text_summe(text));
	return l;
}

void text_setzen(lv_obj_t *l, const char *text)
{
	if (!l) return;
	if (!text) text = "";
	uintptr_t summe = text_summe(text);
	if ((uintptr_t)lv_obj_get_user_data(l) == summe && lv_label_get_long_mode(l) == LV_LABEL_LONG_MODE_DOTS) return;
	if (strcmp(lv_label_get_text(l), text) == 0) {
		lv_obj_set_user_data(l, (void *)summe);
		return;
	}
	lv_label_set_text(l, text);
	lv_obj_set_user_data(l, (void *)summe);
}

void farbe_setzen(lv_obj_t *l, uint32_t farbe)
{
	if (!l) return;
	lv_color_t c = lv_color_hex(farbe);
	if (!lv_color_eq(lv_obj_get_style_text_color(l, 0), c)) lv_obj_set_style_text_color(l, c, 0);
}

void bg_setzen(lv_obj_t *o, uint32_t farbe)
{
	if (!o) return;
	lv_color_t c = lv_color_hex(farbe);
	if (!lv_color_eq(lv_obj_get_style_bg_color(o, 0), c)) lv_obj_set_style_bg_color(o, c, 0);
}

void sichtbar_setzen(lv_obj_t *o, bool ja)
{
	if (!o) return;
	if (lv_obj_is_hidden(o) == ja) lv_obj_set_hidden(o, !ja);
}

void schrift_setzen(lv_obj_t *l, const lv_font_t *schrift)
{
	if (l && lv_obj_get_style_text_font(l, 0) != schrift) lv_obj_set_style_text_font(l, schrift, 0);
}

void zeilenabstand_setzen(lv_obj_t *l, int32_t px)
{
	if (l && lv_obj_get_style_text_line_space(l, 0) != px) lv_obj_set_style_text_line_space(l, px, 0);
}

void foto_setzen(lv_obj_t *bild, const lv_image_dsc_t *foto)
{
	if (bild && foto && lv_image_get_src(bild) != foto) lv_image_set_src(bild, foto);
}

static void geklickt(lv_event_t *ev)
{
	if (wisch_erkannt) return;
	intptr_t pack = (intptr_t)lv_event_get_user_data(ev);
	eingabe_t e = (eingabe_t)(pack & 0xFF);
	int wert = (int)(pack >> 8);
	stil_ereignis(e, wert, NULL);
}

void antippbar(lv_obj_t *o, eingabe_t e, int wert)
{
	lv_obj_set_clickable(o, true);
	lv_obj_add_event_cb(o, geklickt, LV_EVENT_CLICKED, (void *)(((intptr_t)wert << 8) | (intptr_t)(e & 0xFF)));
}

/* --- Kopfzeile ----------------------------------------------------------- */

lv_obj_t *kopf_titel(lv_obj_t *seite, const char *text, int32_t max_breite, bool mit_linie)
{
	lv_obj_t *l = text_neu(seite, &styr_titel_48, FARBE_TEXT, "");
	lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
	kopf_titel_setzen(l, text, max_breite);
	if (mit_linie) linie_neu(seite, RAND, KOPF_H, INHALT_B, 1);
	return l;
}

void kopf_titel_setzen(lv_obj_t *titel, const char *text, int32_t max_breite)
{
	if (!titel) return;
	if (!text) text = "";
	const lv_font_t *f = textbreite(text, &styr_titel_48) > max_breite ? &styr_aktion_34 : &styr_titel_48;
	if (lv_obj_get_style_text_font(titel, 0) != f) lv_obj_set_style_text_font(titel, f, 0);
	lv_obj_set_size(titel, max_breite, f->line_height);
	int32_t y = (KOPF_H - f->line_height) / 2;
	lv_obj_set_pos(titel, RAND, y);
	text_setzen(titel, text);
}

/* --- Schaltflächen ------------------------------------------------------- */

static lv_obj_t *knopf_grund(lv_obj_t *eltern, const char *text, int32_t min_breite, uint32_t bg, uint32_t bg_akt,
                             uint32_t fg, eingabe_t e, int wert)
{
	lv_obj_t *k = lv_button_create(eltern);
	lv_obj_remove_style_all(k);
	int32_t b = textbreite(text, &styr_aktion_34) + 56;
	if (b < min_breite) b = min_breite;
	lv_obj_set_size(k, b, KNOPF_H);
	lv_obj_set_style_radius(k, KNOPF_R, 0);
	lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0);
	lv_obj_set_style_bg_color(k, lv_color_hex(bg), 0);
	lv_obj_set_style_bg_color(k, lv_color_hex(bg_akt), LV_STATE_PRESSED);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_RUHEND), LV_STATE_DISABLED);
	lv_obj_set_style_text_color(k, lv_color_hex(fg), 0);
	lv_obj_set_style_text_color(k, lv_color_hex(FARBE_RUHEND_INHALT), LV_STATE_DISABLED);
	lv_obj_set_style_text_font(k, &styr_aktion_34, 0);
	lv_obj_set_scrollable(k, false);

	lv_obj_t *l = lv_label_create(k);
	lv_label_set_text(l, text);
	lv_obj_center(l);

	/* Unterer 3-px-Fokusstrich für Drehknopf-Auswahl, standardmäßig verborgen. */
	lv_obj_t *f = flaeche_neu(k, 16, KNOPF_H - 5, b - 32, 3, FARBE_AKZENT, 2);
	lv_obj_set_clickable(f, false);
	lv_obj_set_hidden(f, true);

	antippbar(k, e, wert);
	return k;
}

lv_obj_t *knopf_primaer(lv_obj_t *eltern, const char *text, int32_t min_breite, eingabe_t e, int wert)
{
	return knopf_grund(eltern, text, min_breite, FARBE_AKZENT, FARBE_AKZENT_AKTIV, FARBE_AUF_AKZENT, e, wert);
}

lv_obj_t *knopf_sekundaer(lv_obj_t *eltern, const char *text, int32_t min_breite, uint32_t textfarbe, eingabe_t e, int wert)
{
	return knopf_grund(eltern, text, min_breite, FARBE_FLAECHE, FARBE_GEDRUECKT, textfarbe, e, wert);
}

void knopf_text_setzen(lv_obj_t *knopf, const char *text)
{
	if (!knopf) return;
	lv_obj_t *l = lv_obj_get_child(knopf, 0);
	if (l) text_setzen(l, text);
}

void knopf_aktiv(lv_obj_t *knopf, bool aktiv)
{
	if (!knopf) return;
	if (aktiv == !lv_obj_has_state(knopf, LV_STATE_DISABLED)) return;
	if (aktiv) lv_obj_remove_state(knopf, LV_STATE_DISABLED);
	else lv_obj_add_state(knopf, LV_STATE_DISABLED);
}

void knopf_fokus(lv_obj_t *knopf, bool fokus, bool primaer)
{
	if (!knopf) return;
	lv_obj_t *strich = lv_obj_get_child(knopf, 1);
	if (primaer) {
		bg_setzen(knopf, fokus ? FARBE_AKZENT : 0x3b7c87);
		if (strich) sichtbar_setzen(strich, false);
	} else {
		bg_setzen(knopf, fokus ? 0x202628 : FARBE_FLAECHE);
		if (strich) {
			bg_setzen(strich, FARBE_AKZENT);
			sichtbar_setzen(strich, fokus);
		}
	}
}

/* --- Listen-Zeile -------------------------------------------------------- */

void zeile_bauen(lv_obj_t *eltern, listen_zeile_t *z, int32_t x, int32_t y, int32_t breite, bool mit_winkel,
                 eingabe_t e, int wert)
{
	memset(z, 0, sizeof(*z));
	lv_obj_t *r = flaeche_neu(eltern, x, y, breite, ZEILE_H, FARBE_GRUND, 0);
	lv_obj_set_style_bg_color(r, lv_color_hex(FARBE_FLAECHE), LV_STATE_PRESSED);
	/* Feine untere Trennlinie. */
	lv_obj_t *lin = linie_neu(r, 0, ZEILE_H - 1, breite, 1);
	lv_obj_set_clickable(lin, false);

	/* 4 px Akzent-Fokusleiste links. */
	z->balken = flaeche_neu(r, 0, 12, 4, ZEILE_H - 24, FARBE_AKZENT, 2);
	lv_obj_set_clickable(z->balken, false);
	lv_obj_set_hidden(z->balken, true);

	z->name = text_neu(r, &styr_text_36, FARBE_TEXT, "");
	lv_label_set_long_mode(z->name, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_pos(z->name, 16, (ZEILE_H - styr_text_36.line_height) / 2);
	lv_obj_set_size(z->name, breite - 180, styr_text_36.line_height);
	lv_obj_set_clickable(z->name, false);

	z->wert = text_neu(r, &styr_text_36, FARBE_ZWEIT, "");
	lv_obj_set_clickable(z->wert, false);
	lv_obj_align(z->wert, LV_ALIGN_RIGHT_MID, mit_winkel ? -36 : -8, 0);

	if (mit_winkel) {
		z->winkel = text_neu(r, &styr_aktion_34, FARBE_DRITT, LV_SYMBOL_RIGHT);
		lv_obj_set_clickable(z->winkel, false);
		lv_obj_align(z->winkel, LV_ALIGN_RIGHT_MID, -4, 0);
	}
	z->zeile = r;
	if (e != EINGABE_BERUEHRT) antippbar(r, e, wert);
}

void zeile_fokus(listen_zeile_t *z, bool fokus, uint32_t wertfarbe)
{
	if (!z || !z->zeile) return;
	bg_setzen(z->zeile, fokus ? FARBE_ZEILE_AKTIV : FARBE_GRUND);
	sichtbar_setzen(z->balken, fokus);
	farbe_setzen(z->name, fokus ? FARBE_AKZENT : FARBE_TEXT);
	farbe_setzen(z->wert, wertfarbe);
	if (z->winkel) farbe_setzen(z->winkel, fokus ? FARBE_AKZENT : FARBE_DRITT);
}

void zeile_hinweis(listen_zeile_t *z)
{
	if (!z || !z->zeile) return;
	bg_setzen(z->zeile, FARBE_GRUND);
	sichtbar_setzen(z->balken, false);
	farbe_setzen(z->name, FARBE_DRITT);
	farbe_setzen(z->wert, FARBE_DRITT);
	if (z->winkel) farbe_setzen(z->winkel, FARBE_DRITT);
}

/* --- Präzisions-Fortschrittsbalken --------------------------------------- */

void balken_bauen(lv_obj_t *eltern, balken_t *b, int32_t x, int32_t y, int32_t breite, int32_t hoehe, bool mit_skala)
{
	b->breite = breite;
	b->hoehe = hoehe;
	int32_t r = hoehe / 2;
	b->spur = flaeche_neu(eltern, x, y, breite, hoehe, FARBE_SPUR, r);
	lv_obj_set_style_clip_corner(b->spur, true, 0);
	lv_obj_set_clickable(b->spur, false);

	b->fuellung = flaeche_neu(b->spur, 0, 0, 0, hoehe, FARBE_AKZENT, r);
	lv_obj_set_clickable(b->fuellung, false);

	b->ueber = flaeche_neu(b->spur, 0, 0, 0, hoehe, FARBE_WARNUNG, r);
	lv_obj_set_clickable(b->ueber, false);
	lv_obj_set_hidden(b->ueber, true);

	if (mit_skala) {
		for (int i = 1; i <= 3; i++) {
			lv_obj_t *tick = flaeche_neu(eltern, x + breite * i / 4 - 1, y + hoehe + 6, 2, 8, 0x393939, 0);
			lv_obj_set_clickable(tick, false);
		}
	}
}

void balken_setzen(balken_t *b, float anteil, bool ueber_ziel)
{
	if (!b || !b->spur) return;
	if (anteil < 0.0f) anteil = 0.0f;
	float normal = anteil > 1.0f ? 1.0f : anteil;
	int32_t w = (int32_t)(normal * (float)b->breite + 0.5f);
	if (w > 0 && w < b->hoehe) w = b->hoehe;
	if (lv_obj_get_style_width(b->fuellung, 0) != w) lv_obj_set_width(b->fuellung, w);
	sichtbar_setzen(b->fuellung, w > 0);

	if (ueber_ziel && anteil > 1.0f) {
		float u = anteil - 1.0f;
		if (u > 1.0f) u = 1.0f;
		int32_t wu = (int32_t)(u * (float)b->breite + 0.5f);
		if (wu < b->hoehe) wu = b->hoehe;
		lv_obj_set_pos(b->ueber, b->breite - wu, 0);
		lv_obj_set_width(b->ueber, wu);
		sichtbar_setzen(b->ueber, true);
	} else {
		sichtbar_setzen(b->ueber, false);
	}
}

/* --- Text- und Maßhelfer ------------------------------------------------- */

void gramm_text(char *aus, size_t n, int32_t g)
{
	if (g < 0) snprintf(aus, n, MINUS "%ld", (long)-g);
	else snprintf(aus, n, "%ld", (long)g);
}

void zeit_text(char *aus, size_t n, int32_t ms)
{
	if (ms < 0) ms = 0;
	int32_t s = (ms + 999) / 1000;
	if (s >= 3600) snprintf(aus, n, "%ld:%02ld:%02ld", (long)(s / 3600), (long)(s / 60 % 60), (long)(s % 60));
	else snprintf(aus, n, "%ld:%02ld", (long)(s / 60), (long)(s % 60));
}

void ziel_gramm_text(char *aus, size_t n, const char *vor, float g)
{
	int ganz = (int)(g + 0.5f);
	if (g - (float)ganz > 0.05f || (float)ganz - g > 0.05f) {
		int zehntel = (int)(g * 10.0f + 0.5f);
		snprintf(aus, n, "%s%d,%d g", vor, zehntel / 10, zehntel % 10);
	} else {
		snprintf(aus, n, "%s%d g", vor, ganz);
	}
}

int32_t grundlinie(const lv_font_t *f)
{
	return f->line_height - f->base_line;
}

int32_t textbreite(const char *text, const lv_font_t *f)
{
	lv_point_t p;
	lv_text_get_size(&p, text, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
	return p.x;
}

/* --- Wischgesten --------------------------------------------------------- */

static void wisch_ereignis(lv_event_t *ev)
{
	lv_event_code_t code = lv_event_get_code(ev);
	lv_indev_t *indev = lv_indev_active();
	if (!indev) return;
	lv_point_t p;
	lv_indev_get_point(indev, &p);

	if (code == LV_EVENT_PRESSED) {
		wisch_start = p;
		wisch_aktiv = true;
		wisch_erkannt = false;
	} else if (code == LV_EVENT_RELEASED && wisch_aktiv) {
		wisch_aktiv = false;
		/* Wer eine Liste gescrollt hat, hat nicht gewischt. */
		if (lv_indev_get_scroll_obj(indev)) return;
		int32_t dx = p.x - wisch_start.x;
		int32_t dy = p.y - wisch_start.y;
		int32_t adx = dx < 0 ? -dx : dx;
		int32_t ady = dy < 0 ? -dy : dy;
		if (adx >= 72 && adx > ady) {
			wisch_erkannt = true;
			stil_ereignis(dx < 0 ? EINGABE_WISCHEN_LINKS : EINGABE_WISCHEN_RECHTS, 0, NULL);
		} else if (ady >= 64 && ady >= adx) {
			wisch_erkannt = true;
			stil_ereignis(dy < 0 ? EINGABE_WISCHEN_OBEN : EINGABE_WISCHEN_UNTEN, 0, NULL);
		}
	}
}

/* Am Eingabegerät statt an der Seite: Die Seite bekäme Drücken und
 * Loslassen nur, wenn der Finger auf einer leeren Stelle aufsetzt, nicht
 * auf einer Tipfläche wie der großen Zahl. Das Eingabegerät hört beides
 * vor dem Objekt, also vor dessen CLICKED. */
void gesten_aktivieren(lv_obj_t *seite)
{
	(void)seite;
	static bool angemeldet;
	if (angemeldet) return;
	for (lv_indev_t *i = lv_indev_get_next(NULL); i; i = lv_indev_get_next(i)) {
		if (lv_indev_get_type(i) != LV_INDEV_TYPE_POINTER) continue;
		lv_indev_add_event_cb(i, wisch_ereignis, LV_EVENT_PRESSED, NULL);
		lv_indev_add_event_cb(i, wisch_ereignis, LV_EVENT_RELEASED, NULL);
		angemeldet = true;
	}
}

bool gesten_war_wischen(void)
{
	return wisch_erkannt;
}
