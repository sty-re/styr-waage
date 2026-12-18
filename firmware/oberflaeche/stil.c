#include "stil.h"

#include <stdio.h>
#include <string.h>

static oberflaeche_ereignis_fn ereignis_fn;
static void *ereignis_ctx;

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
	/* Jede Berührung hält die Waage wach. */
	lv_obj_set_clickable(s, true);
	return s;
}

lv_obj_t *text_neu(lv_obj_t *eltern, const lv_font_t *schrift, uint32_t farbe, const char *text)
{
	lv_obj_t *l = lv_label_create(eltern);
	lv_obj_set_style_text_font(l, schrift, 0);
	lv_obj_set_style_text_color(l, lv_color_hex(farbe), 0);
	lv_label_set_text(l, text ? text : "");
	return l;
}

void text_setzen(lv_obj_t *l, const char *text)
{
	if (!l) return;
	if (!text) text = "";
	if (strcmp(lv_label_get_text(l), text) != 0) lv_label_set_text(l, text);
}

void farbe_setzen(lv_obj_t *l, uint32_t farbe)
{
	lv_color_t c = lv_color_hex(farbe);
	if (!lv_color_eq(lv_obj_get_style_text_color(l, 0), c)) lv_obj_set_style_text_color(l, c, 0);
}

static void geklickt(lv_event_t *ev)
{
	uintptr_t pack = (uintptr_t)lv_event_get_user_data(ev);
	stil_ereignis((eingabe_t)(pack & 0xFF), (int)(pack >> 8), NULL);
}

void antippbar(lv_obj_t *o, eingabe_t e, int wert)
{
	lv_obj_set_clickable(o, true);
	lv_obj_add_event_cb(o, geklickt, LV_EVENT_CLICKED, (void *)(((uintptr_t)wert << 8) | (uintptr_t)e));
}

lv_obj_t *knopf_voll(lv_obj_t *eltern, const char *text, eingabe_t e, int wert)
{
	lv_obj_t *k = lv_button_create(eltern);
	lv_obj_remove_style_all(k);
	lv_obj_set_size(k, 280, 84);
	lv_obj_set_style_radius(k, 42, 0);
	lv_obj_set_style_bg_opa(k, LV_OPA_COVER, 0);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_AKZENT), 0);
	lv_obj_set_style_bg_color(k, lv_color_hex(0x5ab7c4), LV_STATE_PRESSED);
	lv_obj_set_style_bg_color(k, lv_color_hex(FARBE_RUHEND), LV_STATE_DISABLED);
	lv_obj_set_style_text_color(k, lv_color_hex(FARBE_AUF_AKZENT), 0);
	lv_obj_set_style_text_color(k, lv_color_hex(FARBE_RUHEND_INHALT), LV_STATE_DISABLED);
	lv_obj_set_style_text_font(k, &styr_knopf_40, 0);
	lv_obj_t *l = lv_label_create(k);
	lv_label_set_text(l, text);
	lv_obj_center(l);
	/* Lange Beschriftungen ("Übernehmen") bekommen Luft an den Seiten. */
	int32_t b = textbreite(text, &styr_knopf_40) + 96;
	if (b > 280) lv_obj_set_width(k, b);
	antippbar(k, e, wert);
	return k;
}

void knopf_aktiv(lv_obj_t *knopf, bool aktiv)
{
	if (aktiv == !lv_obj_has_state(knopf, LV_STATE_DISABLED)) return;
	if (aktiv) lv_obj_remove_state(knopf, LV_STATE_DISABLED);
	else lv_obj_add_state(knopf, LV_STATE_DISABLED);
}

lv_obj_t *knopf_text(lv_obj_t *eltern, const char *text, eingabe_t e, int wert)
{
	lv_obj_t *l = text_neu(eltern, &styr_knopf_40, FARBE_AKZENT, text);
	/* Die Schrift bleibt, wo sie steht; die Trefffläche wächst nach außen. */
	lv_obj_set_ext_click_area(l, 16);
	lv_obj_set_style_text_color(l, lv_color_hex(0x5ab7c4), LV_STATE_PRESSED);
	antippbar(l, e, wert);
	return l;
}

void gramm_text(char *aus, size_t n, int32_t g)
{
	if (g < 0) snprintf(aus, n, MINUS "%ld", (long)-g);
	else snprintf(aus, n, "%ld", (long)g);
}

void zeit_text(char *aus, size_t n, int32_t ms)
{
	int32_t s = (ms + 999) / 1000;
	if (s >= 3600) snprintf(aus, n, "%ld:%02ld:%02ld", (long)(s / 3600), (long)(s / 60 % 60), (long)(s % 60));
	else snprintf(aus, n, "%ld:%02ld", (long)(s / 60), (long)(s % 60));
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
