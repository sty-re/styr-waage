/*
 * Bausteine der Gestaltung "Füllstand" (stil.h): Text in festen Kästen,
 * Titel im Kopf, Textaktionen mit Fokus, der gefüllte Knopf, die große
 * Zahl mit festen Ziffernzellen, der Füllstand und die Listenzeile.
 *
 * Jeder Baustein legt seine Lage beim Bauen fest. Die Setzer ändern nur
 * Text, Farbe und Sichtbarkeit und nur, wenn sich etwas ändert; so zeichnet
 * LVGL nichts neu, was gleich bleibt, und nichts verschiebt sich.
 */
#include <stdio.h>
#include <string.h>

#include "stil.h"

/* --- Helfer ---------------------------------------------------------------- */

void breite_setzen(lv_obj_t *o, int32_t b)
{
	if (o && lv_obj_get_style_width(o, 0) != b) lv_obj_set_width(o, b);
}

static void opa_setzen(lv_obj_t *o, lv_opa_t opa)
{
	if (o && lv_obj_get_style_bg_opa(o, 0) != opa) lv_obj_set_style_bg_opa(o, opa, 0);
}

/* Oberkante eines Labels, dessen Grundlinie bei basis liegen soll. */
static int32_t oben(const lv_font_t *f, int32_t basis)
{
	return basis - (f->line_height - f->base_line);
}

int32_t z_grundlinie_mittig(const lv_font_t *f, int32_t mitte)
{
	/* Großbuchstaben (0,705 em) mittig um mitte. */
	return mitte + (f->line_height - f->base_line) * 7 / 20;
}

lv_obj_t *z_text(lv_obj_t *eltern, const lv_font_t *f, uint32_t farbe, int32_t x, int32_t breite, int32_t basis,
                 lv_text_align_t ausrichtung)
{
	lv_obj_t *l = text_neu(eltern, f, farbe, "");
	lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_align(l, ausrichtung, 0);
	lv_obj_set_pos(l, x, oben(f, basis));
	lv_obj_set_size(l, breite, f->line_height);
	lv_obj_set_clickable(l, false);
	return l;
}

/* --- Kopf ------------------------------------------------------------------- */

lv_obj_t *z_titel(lv_obj_t *s, int32_t breite)
{
	return z_text(s, &styr_titel_56, FARBE_TEXT, Z_RAND, breite, Z_KOPF_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
}

void z_titel_setzen(lv_obj_t *titel, const char *text)
{
	if (!titel) return;
	if (!text) text = "";
	int32_t breite = lv_obj_get_style_width(titel, 0);
	const lv_font_t *f = textbreite(text, &styr_titel_56) > breite ? &styr_zeile_44_fett : &styr_titel_56;
	if (lv_obj_get_style_text_font(titel, 0) != f) {
		/* Die zweite Größe steht im selben Kasten auf derselben Grundlinie. */
		lv_obj_set_style_text_font(titel, f, 0);
		lv_obj_set_style_pad_top(titel, oben(f, Z_KOPF_GRUNDLINIE) - oben(&styr_titel_56, Z_KOPF_GRUNDLINIE), 0);
	}
	text_setzen(titel, text);
}

/* --- Textaktion ------------------------------------------------------------- */

static void aktion_druck(lv_event_t *ev)
{
	lv_obj_t *o = lv_event_get_target_obj(ev);
	lv_obj_t *l = lv_obj_get_child(o, 0);
	bool unten = lv_event_get_code(ev) == LV_EVENT_PRESSED;
	lv_obj_set_style_text_opa(l, unten ? LV_OPA_50 : LV_OPA_COVER, 0);
}

lv_obj_t *z_aktion(lv_obj_t *eltern, const char *text, int32_t x, int32_t breite, int32_t mitte_y, bool rechts,
                   eingabe_t e, int wert)
{
	const lv_font_t *f = &styr_aktion_34;
	int32_t hoehe = Z_FUSS_H;
	lv_obj_t *o = lv_obj_create(eltern);
	lv_obj_remove_style_all(o);
	lv_obj_set_pos(o, x, mitte_y - hoehe / 2);
	lv_obj_set_size(o, breite, hoehe);
	lv_obj_set_scrollable(o, false);

	int32_t basis = z_grundlinie_mittig(f, hoehe / 2);
	lv_obj_t *l = text_neu(o, f, FARBE_ZWEIT, text);
	lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_align(l, rechts ? LV_TEXT_ALIGN_RIGHT : LV_TEXT_ALIGN_LEFT, 0);
	lv_obj_set_pos(l, 0, oben(f, basis));
	lv_obj_set_size(l, breite, f->line_height);
	lv_obj_set_clickable(l, false);

	lv_obj_t *strich = flaeche_neu(o, 0, basis + Z_STRICH_ABSTAND, 0, Z_STRICH, FARBE_AKZENT, 2);
	lv_obj_set_clickable(strich, false);
	lv_obj_set_hidden(strich, true);

	lv_obj_add_event_cb(o, aktion_druck, LV_EVENT_PRESSED, NULL);
	lv_obj_add_event_cb(o, aktion_druck, LV_EVENT_RELEASED, NULL);
	lv_obj_add_event_cb(o, aktion_druck, LV_EVENT_PRESS_LOST, NULL);
	lv_obj_set_user_data(o, (void *)(intptr_t)(rechts ? 1 : 0));
	/* EINGABE_BERUEHRT: antippbar, die Seite hängt ihre Meldung selbst an. */
	if (e == EINGABE_BERUEHRT) lv_obj_set_clickable(o, true);
	else antippbar(o, e, wert);
	return o;
}

void z_aktion_schrift(lv_obj_t *aktion, const lv_font_t *f)
{
	lv_obj_t *l = lv_obj_get_child(aktion, 0);
	lv_obj_t *strich = lv_obj_get_child(aktion, 1);
	int32_t basis = z_grundlinie_mittig(f, lv_obj_get_style_height(aktion, 0) / 2);
	lv_obj_set_style_text_font(l, f, 0);
	lv_obj_set_y(l, oben(f, basis));
	lv_obj_set_height(l, f->line_height);
	lv_obj_set_y(strich, basis + Z_STRICH_ABSTAND);
}

lv_obj_t *z_aktion_label(lv_obj_t *aktion)
{
	return aktion ? lv_obj_get_child(aktion, 0) : NULL;
}

/* Der Strich ist so breit wie der Text und steht unter ihm. */
static void strich_anpassen(lv_obj_t *aktion)
{
	lv_obj_t *l = lv_obj_get_child(aktion, 0);
	lv_obj_t *strich = lv_obj_get_child(aktion, 1);
	int32_t b = textbreite(lv_label_get_text(l), lv_obj_get_style_text_font(l, 0));
	int32_t breite = lv_obj_get_style_width(aktion, 0);
	if (b > breite) b = breite;
	bool rechts = (intptr_t)lv_obj_get_user_data(aktion) != 0;
	int32_t x = rechts ? breite - b : 0;
	if (lv_obj_get_style_x(strich, 0) != x) lv_obj_set_x(strich, x);
	breite_setzen(strich, b);
}

void z_aktion_text(lv_obj_t *aktion, const char *text)
{
	if (!aktion) return;
	lv_obj_t *l = lv_obj_get_child(aktion, 0);
	text_setzen(l, text);
	strich_anpassen(aktion);
}

void z_aktion_farbe(lv_obj_t *aktion, uint32_t farbe)
{
	if (aktion) farbe_setzen(lv_obj_get_child(aktion, 0), farbe);
}

void z_aktion_zeigen(lv_obj_t *aktion, const char *text, uint32_t farbe, bool fokus)
{
	if (!aktion) return;
	text_setzen(lv_obj_get_child(aktion, 0), text);
	farbe_setzen(lv_obj_get_child(aktion, 0), fokus ? FARBE_AKZENT : farbe);
	if (fokus) strich_anpassen(aktion);
	sichtbar_setzen(lv_obj_get_child(aktion, 1), fokus);
}

void z_aktion_zustand(lv_obj_t *aktion, uint32_t farbe, bool fokus)
{
	if (!aktion) return;
	farbe_setzen(lv_obj_get_child(aktion, 0), fokus ? FARBE_AKZENT : farbe);
	if (fokus) strich_anpassen(aktion);
	sichtbar_setzen(lv_obj_get_child(aktion, 1), fokus);
}

void z_aktion_fokus(lv_obj_t *aktion, bool fokus)
{
	if (!aktion) return;
	if (fokus) {
		strich_anpassen(aktion);
		farbe_setzen(lv_obj_get_child(aktion, 0), FARBE_AKZENT);
	}
	sichtbar_setzen(lv_obj_get_child(aktion, 1), fokus);
}

/* --- Gefüllter Knopf --------------------------------------------------------- */

lv_obj_t *z_knopf(lv_obj_t *s, const char *text, const char *laengster, eingabe_t e, int wert)
{
	int32_t b = textbreite(laengster ? laengster : text, &styr_aktion_34) + 2 * Z_KNOPF_PAD;
	lv_obj_t *k = knopf_primaer(s, text, b, e, wert);
	lv_obj_set_width(k, b);
	lv_obj_set_pos(k, Z_RECHTS - b, Z_FUSS_Y);
	return k;
}

lv_obj_t *z_knopf_wechselnd(lv_obj_t *s, eingabe_t e, int wert)
{
	lv_obj_t *k = knopf_primaer(s, "", 0, e, wert);
	lv_obj_t *l = lv_obj_get_child(k, 0);
	lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_height(l, styr_aktion_34.line_height);
	return k;
}

void z_knopf_wechseln(lv_obj_t *knopf, const char *text, int32_t min, int32_t max)
{
	if (!knopf) return;
	int32_t b = textbreite(text, &styr_aktion_34) + 2 * Z_KNOPF_PAD;
	if (b < min) b = min;
	if (b > max) b = max;
	lv_obj_t *l = lv_obj_get_child(knopf, 0);
	if (lv_obj_get_style_width(knopf, 0) != b || lv_obj_get_style_x(knopf, 0) != Z_RECHTS - b) {
		lv_obj_set_width(knopf, b);
		lv_obj_set_pos(knopf, Z_RECHTS - b, Z_FUSS_Y);
		/* Ein langer Text darf den Innenabstand halb nutzen. */
		lv_obj_set_width(l, b - Z_KNOPF_PAD);
		lv_obj_center(l);
	}
	text_setzen(l, text);
}

/* --- Minus und Plus ------------------------------------------------------------ */

#define SCHRITT_L 48
#define SCHRITT_D 8

static void schritt_druck(lv_event_t *ev)
{
	lv_obj_t *o = lv_event_get_target_obj(ev);
	bool unten = lv_event_get_code(ev) == LV_EVENT_PRESSED;
	lv_obj_set_style_opa(o, unten ? LV_OPA_50 : LV_OPA_COVER, 0);
}

lv_obj_t *z_schritt(lv_obj_t *s, int32_t x, int32_t mitte_y, bool plus, eingabe_t e)
{
	lv_obj_t *o = lv_obj_create(s);
	lv_obj_remove_style_all(o);
	lv_obj_set_pos(o, x, mitte_y - Z_SCHRITT_H / 2);
	lv_obj_set_size(o, Z_SCHRITT_B, Z_SCHRITT_H);
	lv_obj_set_scrollable(o, false);
	const int32_t mx = Z_SCHRITT_B / 2, my = Z_SCHRITT_H / 2, l = SCHRITT_L / 2, d = SCHRITT_D / 2;
	lv_obj_set_clickable(flaeche_neu(o, mx - l, my - d, SCHRITT_L, SCHRITT_D, FARBE_ZWEIT, d), false);
	if (plus) lv_obj_set_clickable(flaeche_neu(o, mx - d, my - l, SCHRITT_D, SCHRITT_L, FARBE_ZWEIT, d), false);
	lv_obj_add_event_cb(o, schritt_druck, LV_EVENT_PRESSED, NULL);
	lv_obj_add_event_cb(o, schritt_druck, LV_EVENT_RELEASED, NULL);
	lv_obj_add_event_cb(o, schritt_druck, LV_EVENT_PRESS_LOST, NULL);
	antippbar(o, e, 0);
	return o;
}

void z_schritt_zustand(lv_obj_t *schritt, bool aktiv)
{
	for (uint32_t i = 0; schritt && i < lv_obj_get_child_count(schritt); i++)
		bg_setzen(lv_obj_get_child(schritt, (int32_t)i), aktiv ? FARBE_AKZENT : FARBE_ZWEIT);
}

/* --- Die große Zahl ------------------------------------------------------------ */

static uint32_t utf8_naechstes(const char *t, size_t *i)
{
	const unsigned char *p = (const unsigned char *)t + *i;
	if (!p[0]) return 0;
	if (p[0] < 0x80) {
		(*i)++;
		return p[0];
	}
	if ((p[0] & 0xE0) == 0xC0 && p[1]) {
		*i += 2;
		return ((uint32_t)(p[0] & 0x1F) << 6) | (p[1] & 0x3F);
	}
	if ((p[0] & 0xF0) == 0xE0 && p[1] && p[2]) {
		*i += 3;
		return ((uint32_t)(p[0] & 0x0F) << 12) | ((uint32_t)(p[1] & 0x3F) << 6) | (p[2] & 0x3F);
	}
	(*i)++;
	return '?';
}

#define ZELLEN_MAX 12

typedef struct {
	uint32_t zeichen;
	int32_t x1, x2;
} zelle_t;

/* Zellen eines Textes, rechtsbündig bis rechts (ausschließlich). */
/* Rechte Kante der Zahl auf dem Schirm, ausschließlich. */
static int32_t zahl_rechts(const z_zahl_t *z, const char *text, const lv_font_t *f, const lv_area_t *a)
{
	return z->mittig ? a->x2 + 1 - (lv_area_get_width(a) - textbreite(text, f)) / 2 : a->x2 + 1;
}

static int zellen(const char *text, const lv_font_t *f, int32_t rechts, zelle_t *z)
{
	uint32_t zeichen[ZELLEN_MAX];
	int n = 0;
	size_t i = 0;
	uint32_t c;
	while (n < ZELLEN_MAX && (c = utf8_naechstes(text, &i)) != 0) zeichen[n++] = c;
	int32_t breiten[ZELLEN_MAX], summe = 0;
	for (int k = 0; k < n; k++) {
		breiten[k] = lv_font_get_glyph_width(f, zeichen[k], k + 1 < n ? zeichen[k + 1] : 0);
		summe += breiten[k];
	}
	int32_t x = rechts - summe;
	for (int k = 0; k < n; k++) {
		z[k].zeichen = zeichen[k];
		z[k].x1 = x;
		z[k].x2 = x + breiten[k] - 1;
		x += breiten[k];
	}
	return n;
}

static void zahl_zeichnen(lv_event_t *ev)
{
	z_zahl_t *z = lv_event_get_user_data(ev);
	if (!z->text[0]) return;
	lv_obj_t *o = lv_event_get_target_obj(ev);
	lv_area_t a;
	lv_obj_get_coords(o, &a);
	lv_draw_label_dsc_t d;
	lv_draw_label_dsc_init(&d);
	d.font = z->schrift;
	d.color = lv_color_hex(z->gedrueckt ? FARBE_DRITT : z->farbe);
	d.text = z->text;
	d.text_local = 1;
	d.align = LV_TEXT_ALIGN_RIGHT;
	lv_area_t t = a;
	t.x2 = zahl_rechts(z, z->text, z->schrift, &a) - 1;
	t.y1 = oben(z->schrift, z->basis);
	t.y2 = t.y1 + z->schrift->line_height - 1;
	lv_draw_label(lv_event_get_layer(ev), &d, &t);
}

/* Die Zellen, die sich zwischen alt und neu unterscheiden, neu zeichnen. */
static void zellen_auffrischen(z_zahl_t *z, const char *alt, const char *neu)
{
	lv_area_t a;
	lv_obj_get_coords(z->obj, &a);
	zelle_t za[ZELLEN_MAX], zn[ZELLEN_MAX];
	int na = zellen(alt, z->schrift, zahl_rechts(z, alt, z->schrift, &a), za);
	int nn = zellen(neu, z->schrift, zahl_rechts(z, neu, z->schrift, &a), zn);
	for (int pass = 0; pass < 2; pass++) {
		zelle_t *von = pass ? zn : za, *gegen = pass ? za : zn;
		int nv = pass ? nn : na, ng = pass ? na : nn;
		for (int i = 0; i < nv; i++) {
			bool gleich = false;
			for (int k = 0; k < ng && !gleich; k++)
				gleich = gegen[k].zeichen == von[i].zeichen && gegen[k].x1 == von[i].x1 && gegen[k].x2 == von[i].x2;
			if (gleich) continue;
			/* Ein paar Pixel Rand: Glyphen ragen leicht über ihre Zelle. */
			lv_area_t r = {von[i].x1 - 4, a.y1, von[i].x2 + 4, a.y2};
			lv_obj_invalidate_area(z->obj, &r);
		}
	}
}

static void zustand_frei(lv_event_t *ev)
{
	lv_free(lv_event_get_user_data(ev));
}

/* Der Zustand gehört dem Objekt und wird mit ihm freigegeben, nicht mit
 * ansicht, das beim Seitenwechsel geleert wird. */
z_zahl_t *z_zahl_bauen_bei(lv_obj_t *s, int32_t basis, int32_t links, int32_t rechts, bool mit_einheit)
{
	z_zahl_t *z = lv_malloc_zeroed(sizeof(*z));
	LV_ASSERT_MALLOC(z);
	z->basis = basis;
	z->schrift = &styr_zahl_252;
	z->farbe = FARBE_TEXT;
	const lv_font_t *f = &styr_zahl_252;
	z->obj = lv_obj_create(s);
	lv_obj_remove_style_all(z->obj);
	lv_obj_set_pos(z->obj, links, oben(f, basis));
	lv_obj_set_size(z->obj, rechts - links, f->line_height);
	lv_obj_set_scrollable(z->obj, false);
	lv_obj_add_event_cb(z->obj, zahl_zeichnen, LV_EVENT_DRAW_MAIN, z);
	lv_obj_add_event_cb(z->obj, zustand_frei, LV_EVENT_DELETE, z);

	if (mit_einheit) {
		const lv_font_t *fe = &styr_einheit_60;
		z->einheit = z_text(s, fe, FARBE_ZWEIT, Z_EINHEIT_X, Z_RECHTS - Z_EINHEIT_X, basis, LV_TEXT_ALIGN_LEFT);
	}

	/* Fokus: Strich unter der Zahl, so breit wie sie (zahl_strich). */
	z->strich = flaeche_neu(s, rechts, basis + 16, 0, Z_STRICH, FARBE_AKZENT, 2);
	lv_obj_set_clickable(z->strich, false);
	lv_obj_set_hidden(z->strich, true);
	return z;
}

z_zahl_t *z_zahl_bauen(lv_obj_t *s, int32_t basis)
{
	return z_zahl_bauen_bei(s, basis, Z_RAND, Z_ZAHL_RECHTS, true);
}

/* Der Fokusstrich unter der Zahl, mit ihrer rechten Kante. */
static void zahl_strich(z_zahl_t *z)
{
	if (lv_obj_is_hidden(z->strich)) return;
	int32_t b = textbreite(z->text, z->schrift);
	int32_t frei = lv_obj_get_style_width(z->obj, 0) - b;
	int32_t x = lv_obj_get_style_x(z->obj, 0) + (z->mittig ? frei / 2 : frei);
	if (lv_obj_get_style_x(z->strich, 0) != x) lv_obj_set_x(z->strich, x);
	breite_setzen(z->strich, b);
}

void z_zahl_setzen(z_zahl_t *z, const char *text, const char *einheit)
{
	if (!z || !z->obj) return;
	if (!text) text = "";
	if (z->einheit) text_setzen(z->einheit, einheit ? einheit : "");
	if (strcmp(z->text, text) == 0) return;
	int32_t platz = lv_obj_get_style_width(z->obj, 0);
	const lv_font_t *f = !z->klein && textbreite(text, &styr_zahl_252) <= platz ? &styr_zahl_252 : &styr_zahl_184;
	char alt[sizeof(z->text)];
	memcpy(alt, z->text, sizeof(alt));
	snprintf(z->text, sizeof(z->text), "%s", text);
	if (f != z->schrift) {
		z->schrift = f;
		lv_obj_invalidate(z->obj);
	} else {
		zellen_auffrischen(z, alt, z->text);
	}
	zahl_strich(z);
}

void z_zahl_farbe(z_zahl_t *z, uint32_t farbe)
{
	if (!z || !z->obj || z->farbe == farbe) return;
	z->farbe = farbe;
	lv_obj_invalidate(z->obj);
}

void z_zahl_fokus(z_zahl_t *z, bool fokus)
{
	if (!z) return;
	sichtbar_setzen(z->strich, fokus);
	zahl_strich(z);
}

void z_zahl_druck(z_zahl_t *z, bool gedrueckt)
{
	if (!z || !z->obj || z->gedrueckt == gedrueckt) return;
	z->gedrueckt = gedrueckt;
	lv_obj_invalidate(z->obj);
}

/* --- Füllstand ----------------------------------------------------------------- */

#define LINIE_H 3

static void fuellung_zeichnen(lv_event_t *ev)
{
	z_fuellung_t *f = lv_event_get_user_data(ev);
	if (f->y >= HOEHE) return;
	lv_layer_t *layer = lv_event_get_layer(ev);
	lv_draw_rect_dsc_t d;
	lv_draw_rect_dsc_init(&d);
	d.bg_opa = LV_OPA_COVER;
	d.bg_color = lv_color_hex(FARBE_FUELLUNG);
	lv_area_t a = {0, f->y + LINIE_H, BREITE - 1, HOEHE - 1};
	if (a.y1 <= a.y2) lv_draw_rect(layer, &d, &a);
	d.bg_color = lv_color_hex(f->warnung ? FARBE_WARNUNG : FARBE_AKZENT);
	lv_area_t l = {0, f->y - (f->linie - LINIE_H), BREITE - 1, f->y + LINIE_H - 1};
	lv_draw_rect(layer, &d, &l);
}

z_fuellung_t *z_fuellung_bauen(lv_obj_t *s)
{
	z_fuellung_t *f = lv_malloc_zeroed(sizeof(*f));
	LV_ASSERT_MALLOC(f);
	f->y = HOEHE;
	f->linie = LINIE_H;
	f->obj = lv_obj_create(s);
	lv_obj_set_user_data(f->obj, f);
	lv_obj_remove_style_all(f->obj);
	lv_obj_set_pos(f->obj, 0, Z_FUELL_Y);
	lv_obj_set_size(f->obj, BREITE, Z_FUELL_H);
	lv_obj_set_scrollable(f->obj, false);
	lv_obj_set_clickable(f->obj, false);
	lv_obj_add_event_cb(f->obj, fuellung_zeichnen, LV_EVENT_DRAW_MAIN, f);
	lv_obj_add_event_cb(f->obj, zustand_frei, LV_EVENT_DELETE, f);
	return f;
}

void z_fuellung_setzen(z_fuellung_t *f, float anteil, bool warnung)
{
	if (!f || !f->obj) return;
	if (!(anteil > 0.0f)) anteil = 0.0f;
	if (anteil > 1.0f) anteil = 1.0f;
	int32_t y = anteil > 0.0f ? HOEHE - (int32_t)(anteil * (float)Z_FUELL_H + 0.5f) : HOEHE;
	if (y > HOEHE - LINIE_H && anteil > 0.0f) y = HOEHE - LINIE_H;
	if (y == f->y && warnung == f->warnung) return;
	/* Nur der Streifen zwischen altem und neuem Stand samt Linie. */
	int32_t y1 = (y < f->y ? y : f->y) - (f->linie - LINIE_H);
	int32_t y2 = (y > f->y ? y : f->y) + LINIE_H - 1;
	if (y == f->y) {
		y1 = y - (f->linie - LINIE_H);
		y2 = y + LINIE_H - 1;
	}
	if (y2 > HOEHE - 1) y2 = HOEHE - 1;
	f->y = y;
	f->warnung = warnung;
	lv_area_t a = {0, y1, BREITE - 1, y2};
	lv_obj_invalidate_area(f->obj, &a);
}

/* Die Linie wird kurz dicker, wenn das Ziel erreicht ist: 3 px, in
 * PULS_MS auf PULS_H und zurück. Neu gezeichnet wird nur der Streifen der
 * Linie über die volle Breite. */
#define PULS_H 11
#define PULS_MS 120

static void puls_schritt(void *var, int32_t v)
{
	z_fuellung_t *f = lv_obj_get_user_data(var);
	if (!f || f->y >= HOEHE) return;
	int32_t hoch = (v > f->linie ? v : f->linie) - LINIE_H;
	f->linie = v;
	lv_area_t a = {0, f->y - hoch, BREITE - 1, f->y + LINIE_H - 1};
	lv_obj_invalidate_area(f->obj, &a);
}

void z_fuellung_puls(z_fuellung_t *f)
{
	if (!f || !f->obj || f->y >= HOEHE) return;
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, f->obj);
	lv_anim_set_exec_cb(&a, puls_schritt);
	lv_anim_set_values(&a, LINIE_H, PULS_H);
	lv_anim_set_duration(&a, PULS_MS);
	lv_anim_set_reverse_duration(&a, PULS_MS);
	lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
	lv_anim_start(&a);
}

/* --- Listenzeile ---------------------------------------------------------------- */

void z_zeile_bauen_bei(lv_obj_t *s, z_zeile_t *z, int32_t x, int32_t y, int32_t b, int32_t h, eingabe_t e,
                       int wert)
{
	memset(z, 0, sizeof(*z));
	z->breite = b;
	z->zeile = flaeche_neu(s, x, y, b, h, FARBE_BAND, 0);
	lv_obj_set_style_bg_opa(z->zeile, LV_OPA_TRANSP, 0);
	z->fuellung = flaeche_neu(z->zeile, 0, 0, 0, h, FARBE_BAND_FUELLUNG, 0);
	lv_obj_set_clickable(z->fuellung, false);
	lv_obj_set_hidden(z->fuellung, true);

	const lv_font_t *f = &styr_zeile_44;
	int32_t basis = z_grundlinie_mittig(f, h / 2);
	int32_t innen = b - 2 * Z_RAND;
	if (b == BREITE) {
		/* Volle Breite: Name 440, Wert rechts daneben. */
		z->name = z_text(z->zeile, f, FARBE_TEXT, Z_RAND, 440, basis, LV_TEXT_ALIGN_LEFT);
		z->wert = z_text(z->zeile, f, FARBE_ZWEIT, Z_RAND + 448, innen - 448, basis, LV_TEXT_ALIGN_RIGHT);
	} else {
		/* Zelle: Name und Wert teilen sich die Breite, der Wert rechts. */
		z->name = z_text(z->zeile, f, FARBE_TEXT, Z_RAND, innen, basis, LV_TEXT_ALIGN_LEFT);
		z->wert = z_text(z->zeile, f, FARBE_ZWEIT, Z_RAND, innen, basis, LV_TEXT_ALIGN_RIGHT);
	}
	z->strich = flaeche_neu(z->zeile, b - Z_RAND, basis + Z_STRICH_ABSTAND, 0, Z_STRICH, FARBE_AKZENT, 2);
	lv_obj_set_clickable(z->strich, false);
	lv_obj_set_hidden(z->strich, true);
	if (e != EINGABE_BERUEHRT) antippbar(z->zeile, e, wert);
}

void z_zeile_bauen(lv_obj_t *s, z_zeile_t *z, int32_t y, eingabe_t e, int wert)
{
	z_zeile_bauen_bei(s, z, 0, y, BREITE, Z_ZEILE_H, e, wert);
}

void z_zeile_setzen(z_zeile_t *z, const char *name, const char *wert, bool gewaehlt, float anteil, bool bearbeiten,
                    uint32_t wertfarbe)
{
	if (!z || !z->zeile) return;
	opa_setzen(z->zeile, gewaehlt ? LV_OPA_COVER : LV_OPA_TRANSP);
	const lv_font_t *f = gewaehlt ? &styr_zeile_44_fett : &styr_zeile_44;
	schrift_setzen(z->name, f);
	schrift_setzen(z->wert, f);
	text_setzen(z->name, name);
	text_setzen(z->wert, wert);
	farbe_setzen(z->name, FARBE_TEXT);
	farbe_setzen(z->wert, wertfarbe);
	if (z->breite == BREITE) {
		/* Der Wert bekommt, was er braucht, solange der Name ganz bleibt;
		 * sonst wird der Wert gekürzt, nie unter 160 px. Beide Kanten
		 * bleiben, wo sie sind. */
		int32_t innen = Z_INHALT_B - 32;
		int32_t wb = textbreite(wert ? wert : "", f), nb = textbreite(name ? name : "", f);
		if (wb > innen - nb) wb = innen - nb;
		if (wb < 160) wb = 160;
		breite_setzen(z->name, innen - wb);
		if (lv_obj_get_style_x(z->wert, 0) != Z_RECHTS - wb) lv_obj_set_x(z->wert, Z_RECHTS - wb);
		breite_setzen(z->wert, wb);
	}
	bool mit = gewaehlt && anteil >= 0.0f;
	if (mit) {
		if (anteil > 1.0f) anteil = 1.0f;
		breite_setzen(z->fuellung, (int32_t)(anteil * (float)z->breite + 0.5f));
	}
	sichtbar_setzen(z->fuellung, mit);
	if (bearbeiten) {
		int32_t b = textbreite(wert ? wert : "", f);
		int32_t x = z->breite - Z_RAND - b;
		if (lv_obj_get_style_x(z->strich, 0) != x) lv_obj_set_x(z->strich, x);
		breite_setzen(z->strich, b);
	}
	sichtbar_setzen(z->strich, bearbeiten);
}

void z_zeile_hinweis(z_zeile_t *z, const char *text)
{
	if (!z || !z->zeile) return;
	opa_setzen(z->zeile, LV_OPA_TRANSP);
	schrift_setzen(z->name, &styr_zeile_44);
	text_setzen(z->name, text);
	text_setzen(z->wert, "");
	farbe_setzen(z->name, FARBE_DRITT);
	sichtbar_setzen(z->fuellung, false);
	sichtbar_setzen(z->strich, false);
}

/* --- Ring ------------------------------------------------------------------------- */

lv_obj_t *z_ring_bauen(lv_obj_t *s, int32_t x, int32_t y, int32_t durchmesser, int32_t staerke)
{
	lv_obj_t *r = lv_arc_create(s);
	lv_obj_remove_style_all(r);
	lv_obj_set_pos(r, x, y);
	lv_obj_set_size(r, durchmesser, durchmesser);
	lv_arc_set_bg_angles(r, 0, 360);
	lv_arc_set_rotation(r, 270);
	lv_arc_set_range(r, 0, 3600);
	lv_arc_set_value(r, 0);
	lv_obj_set_style_arc_width(r, staerke, LV_PART_MAIN);
	lv_obj_set_style_arc_color(r, lv_color_hex(FARBE_SPUR), LV_PART_MAIN);
	lv_obj_set_style_arc_opa(r, LV_OPA_COVER, LV_PART_MAIN);
	lv_obj_set_style_arc_width(r, staerke, LV_PART_INDICATOR);
	lv_obj_set_style_arc_color(r, lv_color_hex(FARBE_AKZENT), LV_PART_INDICATOR);
	lv_obj_set_style_arc_opa(r, LV_OPA_COVER, LV_PART_INDICATOR);
	lv_obj_set_style_arc_rounded(r, false, LV_PART_INDICATOR);
	lv_obj_set_clickable(r, false);
	return r;
}

void z_ring_setzen(lv_obj_t *ring, float anteil, uint32_t farbe)
{
	if (!ring) return;
	if (!(anteil > 0.0f)) anteil = 0.0f;
	if (anteil > 1.0f) anteil = 1.0f;
	int32_t v = (int32_t)(anteil * 3600.0f + 0.5f);
	if (lv_arc_get_value(ring) != v) lv_arc_set_value(ring, v);
	lv_color_t c = lv_color_hex(farbe);
	if (!lv_color_eq(lv_obj_get_style_arc_color(ring, LV_PART_INDICATOR), c))
		lv_obj_set_style_arc_color(ring, c, LV_PART_INDICATOR);
}
