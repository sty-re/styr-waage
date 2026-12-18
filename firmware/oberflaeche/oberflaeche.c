#include "oberflaeche.h"

#include <stdio.h>
#include <string.h>

#include "tastatur.h"

#define UEBERBLENDEN_MS 180
#define ZEILEN_MAX 5
#define ZEILE_Y 118
#define ZEILE_HOEHE 64
#define WLAN_ZEILEN 4

/* Ring im Kochschritt, Lage wie im Konzept (konzept-druckbar.html). */
#define RING_MITTE_X 232
#define RING_MITTE_Y 240
#define RING_AUSSEN 164
#define RING_BREITE 28
#define SPALTE_X 462
#define SPALTE_BREITE (BREITE - RAND - SPALTE_X)

typedef struct {
	seite_t seite;
	bool gebaut;
	bool mit_bild;
	bool mit_angebot;    /* Einstellungen: Zeile "Fassung" lädt */
	int anzahl_netze;
	int wlan_erste;      /* oberste gezeigte Zeile der WLAN-Liste */
	char zahl_text[24];

	lv_obj_t *meldung;
	lv_obj_t *zahl, *einheit, *zusatz;
	lv_obj_t *ring, *ring_ueber;
	lv_obj_t *titel, *unter;
	lv_obj_t *knopf, *nebenknopf;
	lv_obj_t *timer, *akku;
	lv_obj_t *bild, *text;
	lv_obj_t *feld, *fehler;
	lv_obj_t *zeilen[ZEILEN_MAX], *namen[ZEILEN_MAX], *werte[ZEILEN_MAX];
} ansicht_t;

static ansicht_t v;
static bool ueberblenden = true;
static const lv_image_dsc_t *bild_dsc;

static void sichtbar(lv_obj_t *o, bool ja)
{
	if (!o) return;
	if (lv_obj_is_hidden(o) == ja) lv_obj_set_hidden(o, !ja);
}

static void beruehrt(lv_event_t *ev)
{
	(void)ev;
	stil_ereignis(EINGABE_BERUEHRT, 0, NULL);
}

/* Zahl und Einheit nebeneinander, gemeinsam mittig, auf einer Grundlinie. */
static void zahl_neben(lv_obj_t *zahl, lv_obj_t *einheit, const char *t, int32_t mitte_x, int32_t basis)
{
	if (strcmp(v.zahl_text, t) == 0 && v.gebaut) return;
	snprintf(v.zahl_text, sizeof(v.zahl_text), "%s", t);
	text_setzen(zahl, t);
	const lv_font_t *fz = lv_obj_get_style_text_font(zahl, 0);
	const lv_font_t *fe = lv_obj_get_style_text_font(einheit, 0);
	int32_t bz = textbreite(t, fz), be = textbreite(lv_label_get_text(einheit), fe);
	int32_t luecke = t[0] ? 14 : 0;
	int32_t x = mitte_x - (bz + luecke + be) / 2;
	lv_obj_set_pos(zahl, x, basis - grundlinie(fz));
	lv_obj_set_pos(einheit, x + bz + luecke, basis - grundlinie(fe));
}

/* Ein Text mittig über einer Grundlinie. */
static void mittig(lv_obj_t *l, int32_t mitte_x, int32_t basis)
{
	const lv_font_t *f = lv_obj_get_style_text_font(l, 0);
	lv_obj_set_pos(l, mitte_x - textbreite(lv_label_get_text(l), f) / 2, basis - grundlinie(f));
}

/* Ein Text links bündig über einer Grundlinie. */
static void links(lv_obj_t *l, int32_t x, int32_t basis)
{
	lv_obj_set_pos(l, x, basis - grundlinie(lv_obj_get_style_text_font(l, 0)));
}

static void meldung_neu(lv_obj_t *s)
{
	v.meldung = text_neu(s, &styr_klein_32, FARBE_DRITT, "");
	links(v.meldung, RAND, RAND_OBEN + 26);
}

static void meldung_zeigen(const sicht_t *s)
{
	const char *t = s->meldung == MELDUNG_STYR_ANTWORTET_NICHT ? "Styr antwortet nicht"
	                : s->meldung == MELDUNG_NICHT_GEKOPPELT     ? "Nicht mehr gekoppelt"
	                : s->meldung == MELDUNG_ZERTIFIKAT          ? zertifikat_titel(s->zertifikat)
	                                                            : "";
	text_setzen(v.meldung, t);
}

static void timer_neu(lv_obj_t *s)
{
	v.timer = text_neu(s, &styr_knopf_40, FARBE_AKZENT, "");
}

static void timer_zeigen(const sicht_t *s)
{
	char t[16] = "";
	if (s->timer) zeit_text(t, sizeof(t), s->timer_rest_ms);
	if (strcmp(lv_label_get_text(v.timer), t) != 0) {
		text_setzen(v.timer, t);
		lv_obj_set_pos(v.timer, BREITE - RAND - textbreite(t, &styr_knopf_40), RAND_OBEN - 4);
	}
	farbe_setzen(v.timer, s->timer_laeuft ? FARBE_AKZENT : FARBE_DRITT);
}

/* Überschrift oben links, eine Zeile. Rechts daneben bleibt Platz für
 * "Abbrechen" oder "Fertig", wenn die Seite das hat. */
static void titel_neu(lv_obj_t *s, const char *t, bool rechts_frei)
{
	v.titel = text_neu(s, &styr_titel_64, FARBE_TEXT, t);
	lv_label_set_long_mode(v.titel, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_size(v.titel, BREITE - 2 * RAND - (rechts_frei ? 0 : 240), styr_titel_64.line_height);
	links(v.titel, RAND, RAND_OBEN + 56);
}

static void fertig_oben(lv_obj_t *s, const char *t, eingabe_t e)
{
	lv_obj_t *k = knopf_text(s, t, e, 0);
	lv_obj_set_pos(k, BREITE - RAND - textbreite(t, &styr_knopf_40), RAND_OBEN + 8);
}

static void knopf_unten_rechts(lv_obj_t *s, const char *t, eingabe_t e)
{
	v.knopf = knopf_voll(s, t, e, 0);
	lv_obj_set_pos(v.knopf, BREITE - RAND - lv_obj_get_style_width(v.knopf, 0), HOEHE - RAND_OBEN - 84);
}

static void text_unten_links(lv_obj_t *s, const char *t, eingabe_t e)
{
	v.nebenknopf = knopf_text(s, t, e, 0);
	links(v.nebenknopf, RAND, HOEHE - RAND_OBEN - 28);
}

static void fehler_neu(lv_obj_t *s, int32_t basis)
{
	v.fehler = text_neu(s, &styr_klein_32, FARBE_WARNUNG, "");
	links(v.fehler, RAND, basis);
}

static void ring_neu(lv_obj_t *s, eingabe_t tipp)
{
	for (int i = 0; i < 2; i++) {
		lv_obj_t *r = lv_arc_create(s);
		lv_obj_remove_style(r, NULL, LV_PART_KNOB);
		lv_obj_set_clickable(r, false);
		lv_obj_set_size(r, 2 * RING_AUSSEN, 2 * RING_AUSSEN);
		lv_obj_set_pos(r, RING_MITTE_X - RING_AUSSEN, RING_MITTE_Y - RING_AUSSEN);
		lv_arc_set_rotation(r, 270);
		lv_arc_set_bg_angles(r, 0, 360);
		lv_arc_set_range(r, 0, 1000);
		lv_arc_set_value(r, 0);
		lv_obj_set_style_pad_all(r, 0, 0);
		lv_obj_set_style_arc_width(r, RING_BREITE, LV_PART_MAIN);
		lv_obj_set_style_arc_width(r, RING_BREITE, LV_PART_INDICATOR);
		lv_obj_set_style_arc_rounded(r, true, LV_PART_INDICATOR);
		lv_obj_set_style_arc_color(r, lv_color_hex(FARBE_SPUR), LV_PART_MAIN);
		lv_obj_set_style_arc_opa(r, i == 0 ? LV_OPA_COVER : LV_OPA_TRANSP, LV_PART_MAIN);
		lv_obj_set_style_arc_color(r, lv_color_hex(i == 0 ? FARBE_AKZENT : FARBE_WARNUNG), LV_PART_INDICATOR);
		if (i == 0) v.ring = r;
		else v.ring_ueber = r;
	}
	/* Der Ring selbst ist die Fläche für Tara. */
	lv_obj_t *t = lv_obj_create(s);
	lv_obj_remove_style_all(t);
	lv_obj_set_size(t, 2 * RING_AUSSEN, 2 * RING_AUSSEN);
	lv_obj_set_pos(t, RING_MITTE_X - RING_AUSSEN, RING_MITTE_Y - RING_AUSSEN);
	antippbar(t, tipp, 0);
}

static void ring_setzen(lv_obj_t *r, float anteil)
{
	int32_t w = (int32_t)(anteil * 1000.0f + 0.5f);
	if (w < 0) w = 0;
	if (w > 1000) w = 1000;
	if (lv_arc_get_value(r) != w) lv_arc_set_value(r, w);
}

static void ziel_text(char *aus, size_t n, const char *vor, float g)
{
	int ganz = (int)(g + 0.5f);
	if (g - (float)ganz > 0.05f || (float)ganz - g > 0.05f) {
		int zehntel = (int)(g * 10.0f + 0.5f);
		snprintf(aus, n, "%s%d,%d g", vor, zehntel / 10, zehntel % 10);
	} else {
		snprintf(aus, n, "%s%d g", vor, ganz);
	}
}

/* --- Wiegen ------------------------------------------------------------ */

#define WIEGEN_BASIS 300

static void wiegen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.zahl = text_neu(s, &styr_zahl_200, FARBE_TEXT, "");
	lv_obj_set_ext_click_area(v.zahl, 60);
	antippbar(v.zahl, EINGABE_TARA, 0);
	v.einheit = text_neu(s, &styr_text_44, FARBE_ZWEIT, "g");
	v.zusatz = text_neu(s, &styr_klein_32, FARBE_AKZENT, "Tara");
	mittig(v.zusatz, BREITE / 2, WIEGEN_BASIS + 70);

	lv_obj_t *z = text_neu(s, &styr_knopf_40, FARBE_DRITT, LV_SYMBOL_SETTINGS);
	lv_obj_set_pos(z, BREITE - RAND - textbreite(LV_SYMBOL_SETTINGS, &styr_knopf_40), RAND_OBEN - 4);
	lv_obj_set_ext_click_area(z, 28);
	antippbar(z, EINGABE_EINSTELLUNGEN, 0);
	v.akku = text_neu(s, &styr_knopf_40, FARBE_WARNUNG, LV_SYMBOL_BATTERY_1);
	lv_obj_set_pos(v.akku, BREITE - RAND - 140, RAND_OBEN - 4);

	v.nebenknopf = knopf_text(s, "An Styr", EINGABE_ANBIETEN, 0);
	lv_obj_set_pos(v.nebenknopf, BREITE - RAND - textbreite("Gesendet", &styr_knopf_40), HOEHE - RAND_OBEN - 56);
	meldung_neu(s);
}

static void wiegen_zeigen(const sicht_t *s)
{
	char t[24] = "";
	if (s->bereit) gramm_text(t, sizeof(t), s->gramm);
	sichtbar(v.einheit, s->bereit);
	zahl_neben(v.zahl, v.einheit, t, BREITE / 2, WIEGEN_BASIS);
	sichtbar(v.zusatz, s->tara && s->bereit);
	sichtbar(v.akku, s->akku <= 15 && !s->usb);
	sichtbar(v.nebenknopf, s->anbieten || s->angeboten);
	text_setzen(v.nebenknopf, s->angeboten ? "Gesendet" : "An Styr");
	farbe_setzen(v.nebenknopf, s->angeboten ? FARBE_DRITT : FARBE_AKZENT);
	meldung_zeigen(s);
}

/* --- Kochschritt mit Ziel ----------------------------------------------- */

static void ziel_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ring_neu(s, EINGABE_TARA);
	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_text_44, FARBE_ZWEIT, "g");
	mittig(v.einheit, RING_MITTE_X, RING_MITTE_Y + 86);

	v.titel = text_neu(s, &styr_titel_64, FARBE_TEXT, "");
	lv_label_set_long_mode(v.titel, LV_LABEL_LONG_MODE_WRAP);
	lv_obj_set_width(v.titel, SPALTE_BREITE);
	v.unter = text_neu(s, &styr_text_44, FARBE_ZWEIT, "");

	v.knopf = knopf_voll(s, "Weiter", EINGABE_WEITER, 0);
	lv_obj_set_pos(v.knopf, SPALTE_X, 300);
	v.nebenknopf = knopf_text(s, "Zur\xC3\xBC" "ck", EINGABE_ZURUECK, 0);
	links(v.nebenknopf, SPALTE_X + 4, 440);
	timer_neu(s);
	meldung_neu(s);
}

static void ziel_zeigen(const sicht_t *s)
{
	char t[24];
	gramm_text(t, sizeof(t), s->gramm);
	if (strcmp(v.zahl_text, t) != 0) {
		snprintf(v.zahl_text, sizeof(v.zahl_text), "%s", t);
		text_setzen(v.zahl, t);
		mittig(v.zahl, RING_MITTE_X, RING_MITTE_Y + 30);
	}
	float anteil = ablauf_anteil((float)s->gramm, s->ziel_g);
	int lage = ablauf_ziel_lage((float)s->gramm, s->ziel_g);
	ring_setzen(v.ring, anteil);
	ring_setzen(v.ring_ueber, lage > 0 ? anteil - 1.0f : 0.0f);
	farbe_setzen(v.zahl, lage > 0 ? FARBE_WARNUNG : lage == 0 ? FARBE_AKZENT : FARBE_TEXT);

	/* Lange Namen in kleinerer Schrift, damit "von …" und der Knopf passen. */
	const char *name = s->zutat ? s->zutat : "";
	if (strcmp(lv_label_get_text(v.titel), name) != 0) {
		bool lang = textbreite(name, &styr_titel_64) > SPALTE_BREITE;
		lv_obj_set_style_text_font(v.titel, lang ? &styr_knopf_40 : &styr_titel_64, 0);
		text_setzen(v.titel, name);
	}
	char z[40];
	ziel_text(z, sizeof(z), "von ", s->ziel_g);
	text_setzen(v.unter, z);
	/* "von …" steht fest, der Name darüber wächst nach oben. */
	lv_obj_update_layout(v.titel);
	int32_t h = lv_obj_get_height(v.titel);
	links(v.unter, SPALTE_X, 258);
	lv_obj_set_pos(v.titel, SPALTE_X, 258 - grundlinie(&styr_text_44) - h + 8);
	timer_zeigen(s);
	meldung_zeigen(s);
}

/* --- Kochschritt ohne Wiegen ------------------------------------------- */

#define BILD_B 296
#define BILD_H 222

static void text_bauen(lv_obj_t *s, const sicht_t *si)
{
	bool mit_bild = si->bild && bild_dsc;
	v.mit_bild = mit_bild;
	int32_t x = RAND, b = BREITE - 2 * RAND;
	if (mit_bild) {
		/* Der Rahmen rundet die Ecken ab, das Foto füllt ihn. */
		lv_obj_t *rahmen = lv_obj_create(s);
		lv_obj_remove_style_all(rahmen);
		lv_obj_set_size(rahmen, BILD_B, BILD_H);
		lv_obj_set_pos(rahmen, RAND, 96);
		lv_obj_set_style_radius(rahmen, 18, 0);
		lv_obj_set_style_clip_corner(rahmen, true, 0);
		lv_obj_set_scrollable(rahmen, false);
		v.bild = lv_image_create(rahmen);
		lv_image_set_src(v.bild, bild_dsc);
		lv_obj_set_size(v.bild, BILD_B, BILD_H);
		lv_image_set_inner_align(v.bild, LV_IMAGE_ALIGN_COVER);
		x = RAND + BILD_B + 32;
		b = BREITE - RAND - x;
	}
	v.text = text_neu(s, &styr_text_44, FARBE_TEXT, "");
	lv_label_set_long_mode(v.text, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_line_space(v.text, 4, 0);
	lv_obj_set_pos(v.text, x, 82);
	lv_obj_set_size(v.text, b, 268);
	knopf_unten_rechts(s, "Weiter", EINGABE_WEITER);
	text_unten_links(s, "Zur\xC3\xBC" "ck", EINGABE_ZURUECK);
	timer_neu(s);
	meldung_neu(s);
}

static void text_zeigen(const sicht_t *s)
{
	const char *t = s->text ? s->text : "";
	if (strcmp(lv_label_get_text(v.text), t) != 0) {
		/* Kurze Sätze ohne Foto groß, lange in Textgröße. */
		int32_t breite = lv_obj_get_width(v.text);
		bool gross = !v.mit_bild && textbreite(t, &styr_titel_64) <= 2 * breite - 120;
		lv_obj_set_style_text_font(v.text, gross ? &styr_titel_64 : &styr_text_44, 0);
		text_setzen(v.text, t);
	}
	timer_zeigen(s);
	meldung_zeigen(s);
}

/* --- Vorrat ------------------------------------------------------------- */

static void vorrat_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	titel_neu(s, "", true);
	v.zahl = text_neu(s, &styr_zahl_200, FARBE_TEXT, "");
	lv_obj_set_ext_click_area(v.zahl, 40);
	antippbar(v.zahl, EINGABE_TARA, 0);
	v.einheit = text_neu(s, &styr_text_44, FARBE_ZWEIT, "g");
	v.zusatz = text_neu(s, &styr_text_44, FARBE_ZWEIT, "");
	knopf_unten_rechts(s, "\xC3\x9C" "bernehmen", EINGABE_WEITER);
}

static void vorrat_zeigen(const sicht_t *s)
{
	text_setzen(v.titel, s->vorrat_name);
	char t[24];
	gramm_text(t, sizeof(t), s->gramm);
	zahl_neben(v.zahl, v.einheit, t, BREITE / 2, 318);
	char b[40];
	ziel_text(b, sizeof(b), "bisher ", s->bisher_g);
	text_setzen(v.zusatz, b);
	links(v.zusatz, RAND, HOEHE - RAND_OBEN - 28);
	knopf_aktiv(v.knopf, !s->angebot_gesendet);
	text_setzen(lv_obj_get_child(v.knopf, 0), s->angebot_gesendet ? "Gesendet" : "\xC3\x9C" "bernehmen");
}

/* --- Zu schwer ------------------------------------------------------------ */

static void schwer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	lv_obj_t *l = text_neu(s, &styr_titel_64, FARBE_WARNUNG, "Zu schwer");
	mittig(l, BREITE / 2, HOEHE / 2 + 22);
}

/* --- Laden und Akku leer ------------------------------------------------- */

/* Ladezustand am Kabel: eine Zahl wie beim Wiegen, "voll", wenn der Lader
 * fertig ist. */
static void laden_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.zahl = text_neu(s, &styr_zahl_200, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_text_44, FARBE_ZWEIT, "%");
	v.titel = text_neu(s, &styr_zahl_200, FARBE_TEXT, "voll");
	mittig(v.titel, BREITE / 2, WIEGEN_BASIS);
}

static void laden_zeigen(const sicht_t *s)
{
	bool zahl = !s->voll && s->akku >= 0;
	char t[16] = "";
	if (zahl) snprintf(t, sizeof(t), "%d", s->akku);
	sichtbar(v.zahl, zahl);
	sichtbar(v.einheit, zahl);
	sichtbar(v.titel, s->voll);
	if (zahl) zahl_neben(v.zahl, v.einheit, t, BREITE / 2, WIEGEN_BASIS);
}

static void akku_leer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	lv_obj_t *l = text_neu(s, &styr_titel_64, FARBE_WARNUNG, "Akku leer");
	mittig(l, BREITE / 2, HOEHE / 2 + 22);
}

/* --- Einstellungen -------------------------------------------------------- */

static void zeile_neu(lv_obj_t *s, int i, const char *name, bool mit_werten, bool antippbar_)
{
	lv_obj_t *z = lv_obj_create(s);
	lv_obj_remove_style_all(z);
	lv_obj_set_pos(z, RAND, ZEILE_Y + i * ZEILE_HOEHE);
	lv_obj_set_size(z, BREITE - 2 * RAND, ZEILE_HOEHE);
	lv_obj_set_style_border_side(z, LV_BORDER_SIDE_TOP, 0);
	lv_obj_set_style_border_width(z, 1, 0);
	lv_obj_set_style_border_color(z, lv_color_hex(0x38383a), 0);
	lv_obj_set_scrollable(z, false);
	if (antippbar_) antippbar(z, EINGABE_ZEILE, i);
	v.zeilen[i] = z;
	v.namen[i] = text_neu(z, &styr_text_44, FARBE_TEXT, name);
	lv_obj_align(v.namen[i], LV_ALIGN_LEFT_MID, 0, 0);
	v.werte[i] = text_neu(z, &styr_text_44, FARBE_ZWEIT, "");
	if (antippbar_ && !mit_werten) {
		/* Zeilen, die eine Unterseite öffnen, enden mit einem Winkel. */
		lv_obj_t *w = text_neu(z, &styr_knopf_40, FARBE_DRITT, LV_SYMBOL_RIGHT);
		lv_obj_align(w, LV_ALIGN_RIGHT_MID, 0, 0);
	}
	if (mit_werten) {
		lv_obj_t *minus = knopf_text(z, MINUS, EINGABE_MINUS, i);
		lv_obj_set_style_text_font(minus, &styr_titel_64, 0);
		lv_obj_align(minus, LV_ALIGN_RIGHT_MID, -220, -4);
		lv_obj_t *plus = knopf_text(z, "+", EINGABE_PLUS, i);
		lv_obj_set_style_text_font(plus, &styr_titel_64, 0);
		lv_obj_align(plus, LV_ALIGN_RIGHT_MID, 0, -4);
	}
}

static void wert_rechts(int i, const char *t, int32_t abstand)
{
	text_setzen(v.werte[i], t);
	lv_obj_align(v.werte[i], LV_ALIGN_RIGHT_MID, -abstand, 0);
}

static void einstellungen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	titel_neu(s, "Einstellungen", false);
	v.knopf = knopf_voll(s, "Fertig", EINGABE_SCHLIESSEN, 0);
	lv_obj_set_size(v.knopf, 200, 72);
	lv_obj_set_style_radius(v.knopf, 36, 0);
	lv_obj_set_pos(v.knopf, BREITE - RAND - 200, RAND_OBEN);
	zeile_neu(s, 0, "Helligkeit", true, true);
	zeile_neu(s, 1, "Schlafen nach", true, true);
	zeile_neu(s, 2, "WLAN und Styr", false, true);
	zeile_neu(s, 3, "Abgleich", false, true);
	zeile_neu(s, 4, "Fassung", false, false);
	/* Liegt bei Styr eine neuere bereit, lädt ein Tipp sie. */
	v.mit_angebot = si->ota_angebot != NULL;
	if (v.mit_angebot) antippbar(v.zeilen[4], EINGABE_ZEILE, 4);
}

static const char *ota_grund_text(ota_grund_t g)
{
	switch (g) {
	case OTA_GRUND_STYR: return "Styr fehlt";
	case OTA_GRUND_AKKU: return "Akku unter 30 %";
	case OTA_GRUND_KOCHT: return "Nach dem Kochen";
	case OTA_GRUND_PLATTE: return "Platte leeren";
	default: return "";
	}
}

static void einstellungen_zeigen(const sicht_t *s)
{
	char t[48];
	snprintf(t, sizeof(t), "%u %%", (unsigned)s->einst->helligkeit);
	wert_rechts(0, t, 64);
	snprintf(t, sizeof(t), "%u min", (unsigned)s->einst->schlaf_min);
	wert_rechts(1, t, 64);
	wert_rechts(2, s->gekoppelt && s->waage_name ? s->waage_name : "", 44);
	char fassung[48];
	if (s->ota_angebot && s->ota_gewuenscht && s->ota_grund != OTA_GRUND_KEINER)
		snprintf(fassung, sizeof(fassung), "%s", ota_grund_text(s->ota_grund));
	else if (s->ota_angebot) snprintf(fassung, sizeof(fassung), "%s laden", s->ota_angebot);
	else snprintf(fassung, sizeof(fassung), "%s", s->fassung);
	wert_rechts(4, fassung, 0);
	for (int i = 0; i < 5; i++) {
		farbe_setzen(v.namen[i], i == s->auswahl ? FARBE_AKZENT : FARBE_TEXT);
		farbe_setzen(v.werte[i], i == s->auswahl && s->wert_aendern ? FARBE_AKZENT
		                         : i == 4 && s->ota_angebot     ? FARBE_AKZENT
		                         : i == 4                       ? FARBE_DRITT
		                                                        : FARBE_ZWEIT);
	}
}

/* --- WLAN ------------------------------------------------------------------- */

/* Eine Zeile der Liste meldet ihren Platz in der ganzen Liste. */
static void netz_getippt(lv_event_t *ev)
{
	int i = (int)(intptr_t)lv_event_get_user_data(ev);
	if (v.wlan_erste + i < v.anzahl_netze) stil_ereignis(EINGABE_ZEILE, v.wlan_erste + i, NULL);
}

static void wlan_bauen(lv_obj_t *s, const sicht_t *si)
{
	titel_neu(s, "WLAN", false);
	fertig_oben(s, "Abbrechen", EINGABE_SCHLIESSEN);
	v.anzahl_netze = si->anzahl_netze;
	for (int i = 0; i < WLAN_ZEILEN; i++) {
		zeile_neu(s, i, "", false, false);
		lv_obj_set_clickable(v.zeilen[i], true);
		lv_obj_add_event_cb(v.zeilen[i], netz_getippt, LV_EVENT_CLICKED, (void *)(intptr_t)i);
	}
	lv_obj_t *n = knopf_text(s, "Neu suchen", EINGABE_NEU_SUCHEN, 0);
	links(n, RAND, HOEHE - RAND_OBEN - 28);
}

static void wlan_zeigen(const sicht_t *s)
{
	int n = s->anzahl_netze;
	int erste = s->auswahl - (WLAN_ZEILEN - 1);
	if (erste > n - WLAN_ZEILEN) erste = n - WLAN_ZEILEN;
	if (erste < 0) erste = 0;
	v.wlan_erste = erste;
	for (int i = 0; i < WLAN_ZEILEN; i++) {
		int k = erste + i;
		lv_obj_t *z = v.zeilen[i];
		if (k < n) {
			text_setzen(v.namen[i], s->netze[k].ssid);
			farbe_setzen(v.namen[i], k == s->auswahl ? FARBE_AKZENT : FARBE_TEXT);
			sichtbar(z, true);
		} else if (i == 0) {
			text_setzen(v.namen[0], s->suche_laeuft ? "Suche l\xC3\xA4uft" : "Kein WLAN gefunden");
			farbe_setzen(v.namen[0], FARBE_DRITT);
			sichtbar(z, true);
		} else {
			sichtbar(z, false);
		}
	}
}

/* --- Eingaben mit Tastatur ---------------------------------------------------- */

static void eingabe_bauen(lv_obj_t *s, const char *titel, tastatur_art_t art, const char *vorbelegung)
{
	titel_neu(s, titel, false);
	fertig_oben(s, "Abbrechen", EINGABE_SCHLIESSEN);
	v.feld = tastatur_neu(s, art, vorbelegung, 108);
	fehler_neu(s, 172 + 20);
}

static void eingabe_zeigen(const sicht_t *s)
{
	if (s->beschaeftigt) {
		text_setzen(v.fehler, s->seite == SEITE_KOPPELCODE ? "Koppelt"
		                      : s->seite == SEITE_ADRESSE  ? "Pr\xC3\xBC" "ft"
		                                                   : "");
		farbe_setzen(v.fehler, FARBE_DRITT);
	} else {
		text_setzen(v.fehler, s->fehler);
		farbe_setzen(v.fehler, FARBE_WARNUNG);
	}
	tastatur_bereit(v.feld, !s->beschaeftigt);
}

static void kennwort_bauen(lv_obj_t *s, const sicht_t *si)
{
	eingabe_bauen(s, si->ssid, TASTATUR_KENNWORT, "");
}

static void adresse_bauen(lv_obj_t *s, const sicht_t *si)
{
	eingabe_bauen(s, "Styr-Adresse", TASTATUR_ADRESSE, si->eingabe);
}

static void code_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	eingabe_bauen(s, "Koppelcode", TASTATUR_CODE, "");
}

static void verbinden_bauen(lv_obj_t *s, const sicht_t *si)
{
	lv_obj_t *a = text_neu(s, &styr_text_44, FARBE_ZWEIT, "Verbinde mit");
	mittig(a, BREITE / 2, 200);
	lv_obj_t *b = text_neu(s, &styr_titel_64, FARBE_TEXT, si->ssid);
	mittig(b, BREITE / 2, 280);
	text_unten_links(s, "Abbrechen", EINGABE_SCHLIESSEN);
}

static void fertig_bauen(lv_obj_t *s, const char *was, const char *name)
{
	lv_obj_t *a = text_neu(s, &styr_titel_64, FARBE_TEXT, was);
	mittig(a, BREITE / 2, name && name[0] ? 228 : 262);
	if (name && name[0]) {
		lv_obj_t *b = text_neu(s, &styr_text_44, FARBE_ZWEIT, name);
		mittig(b, BREITE / 2, 300);
	}
}

static void gekoppelt_bauen(lv_obj_t *s, const sicht_t *si)
{
	fertig_bauen(s, "Gekoppelt", si->waage_name);
}

/* Fingerabdruck der CA in vier Zeilen zu vier Gruppen, als Raster, damit
 * die Gruppen untereinander stehen wie auf der Koppelseite in Styr. */
#define ABDRUCK_SPALTE 150
#define ABDRUCK_ZEILE 58
#define ABDRUCK_OBEN 168

static void zertifikat_bauen(lv_obj_t *s, const sicht_t *si)
{
	titel_neu(s, "Fingerabdruck", true);
	const char *t = si->abdruck ? si->abdruck : "";
	int32_t links_x = (BREITE - 3 * ABDRUCK_SPALTE - textbreite("DDDD", &styr_text_44)) / 2;
	for (int z = 0; z < 4; z++) {
		for (int g = 0; g < 4; g++) {
			char gruppe[5] = "";
			for (int k = 0; k < 4 && *t && *t != ' ' && *t != '\n'; k++) gruppe[k] = *t++;
			if (*t == ' ' || *t == '\n') t++;
			lv_obj_t *l = text_neu(s, &styr_text_44, FARBE_TEXT, gruppe);
			links(l, links_x + g * ABDRUCK_SPALTE, ABDRUCK_OBEN + z * ABDRUCK_ZEILE);
		}
	}
	knopf_unten_rechts(s, "Best\xC3\xA4tigen", EINGABE_WEITER);
	text_unten_links(s, "Abbrechen", EINGABE_SCHLIESSEN);
}

static void zertifikat_fehler_bauen(lv_obj_t *s, const sicht_t *si)
{
	lv_obj_t *a = text_neu(s, &styr_titel_64, FARBE_WARNUNG, zertifikat_titel(si->zertifikat));
	mittig(a, BREITE / 2, 214);
	lv_obj_t *b = text_neu(s, &styr_text_44, FARBE_ZWEIT, zertifikat_grund(si->zertifikat));
	mittig(b, BREITE / 2, 286);
	knopf_unten_rechts(s, "Neu koppeln", EINGABE_WEITER);
	text_unten_links(s, "Wiegen", EINGABE_SCHLIESSEN);
}

/* --- Abgleich ----------------------------------------------------------- */

static void abgleich_leer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	titel_neu(s, "Platte leeren", true);
	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_text_44, FARBE_ZWEIT, "g");
	knopf_unten_rechts(s, "Weiter", EINGABE_WEITER);
	text_unten_links(s, "Abbrechen", EINGABE_SCHLIESSEN);
	fehler_neu(s, 330);
}

static void abgleich_leer_zeigen(const sicht_t *s)
{
	char t[24];
	gramm_text(t, sizeof(t), s->gramm);
	zahl_neben(v.zahl, v.einheit, t, BREITE / 2, 260);
	text_setzen(v.fehler, s->fehler);
	lv_obj_set_x(v.fehler, (BREITE - textbreite(s->fehler, &styr_klein_32)) / 2);
	knopf_aktiv(v.knopf, s->stabil);
}

static void abgleich_gewicht_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	titel_neu(s, "Gewicht auflegen", true);
	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_text_44, FARBE_ZWEIT, "g");
	lv_obj_t *minus = knopf_text(s, MINUS, EINGABE_MINUS, 0);
	lv_obj_set_style_text_font(minus, &styr_titel_64, 0);
	mittig(minus, 150, 248);
	lv_obj_t *plus = knopf_text(s, "+", EINGABE_PLUS, 0);
	lv_obj_set_style_text_font(plus, &styr_titel_64, 0);
	mittig(plus, BREITE - 150, 248);
	v.zusatz = text_neu(s, &styr_text_44, FARBE_ZWEIT, "");
	knopf_unten_rechts(s, "Abgleichen", EINGABE_WEITER);
	text_unten_links(s, "Abbrechen", EINGABE_SCHLIESSEN);
	fehler_neu(s, 330);
}

static void abgleich_gewicht_zeigen(const sicht_t *s)
{
	char t[24];
	snprintf(t, sizeof(t), "%d", s->abgleich_g);
	zahl_neben(v.zahl, v.einheit, t, BREITE / 2, 260);
	char l[32];
	gramm_text(l, sizeof(l), s->gramm);
	strcat(l, " g");
	text_setzen(v.zusatz, l);
	mittig(v.zusatz, BREITE / 2, 330);
	sichtbar(v.zusatz, !s->fehler[0]);
	text_setzen(v.fehler, s->fehler);
	lv_obj_set_x(v.fehler, (BREITE - textbreite(s->fehler, &styr_klein_32)) / 2);
	knopf_aktiv(v.knopf, s->stabil);
}

static void abgleich_fertig_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	fertig_bauen(s, "Abgeglichen", NULL);
}

/* --- Aktualisieren ------------------------------------------------------ */

static void ota_bauen(lv_obj_t *s, const sicht_t *si)
{
	ring_neu(s, EINGABE_BERUEHRT);
	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_text_44, FARBE_ZWEIT, "%");
	mittig(v.einheit, RING_MITTE_X, RING_MITTE_Y + 86);
	v.titel = text_neu(s, &styr_titel_64, FARBE_TEXT, "Fassung");
	links(v.titel, SPALTE_X, 194);
	v.unter = text_neu(s, &styr_text_44, FARBE_ZWEIT, si->ota_fassung);
	links(v.unter, SPALTE_X, 258);
}

static void ota_zeigen(const sicht_t *s)
{
	char t[8];
	snprintf(t, sizeof(t), "%d", s->ota_prozent);
	if (strcmp(v.zahl_text, t) != 0) {
		snprintf(v.zahl_text, sizeof(v.zahl_text), "%s", t);
		text_setzen(v.zahl, t);
		mittig(v.zahl, RING_MITTE_X, RING_MITTE_Y + 30);
	}
	ring_setzen(v.ring, (float)s->ota_prozent / 100.0f);
}

/* --- Verteilung ------------------------------------------------------------ */

typedef struct {
	void (*bauen)(lv_obj_t *s, const sicht_t *si);
	void (*zeigen)(const sicht_t *si);
} seitenart_t;

static const seitenart_t SEITEN[SEITE_ANZAHL] = {
	[SEITE_WIEGEN] = {wiegen_bauen, wiegen_zeigen},
	[SEITE_KOCHEN_ZIEL] = {ziel_bauen, ziel_zeigen},
	[SEITE_KOCHEN_TEXT] = {text_bauen, text_zeigen},
	[SEITE_VORRAT] = {vorrat_bauen, vorrat_zeigen},
	[SEITE_ZU_SCHWER] = {schwer_bauen, NULL},
	[SEITE_EINSTELLUNGEN] = {einstellungen_bauen, einstellungen_zeigen},
	[SEITE_WLAN] = {wlan_bauen, wlan_zeigen},
	[SEITE_KENNWORT] = {kennwort_bauen, eingabe_zeigen},
	[SEITE_VERBINDEN] = {verbinden_bauen, NULL},
	[SEITE_ADRESSE] = {adresse_bauen, eingabe_zeigen},
	[SEITE_KOPPELCODE] = {code_bauen, eingabe_zeigen},
	[SEITE_GEKOPPELT] = {gekoppelt_bauen, NULL},
	[SEITE_ZERTIFIKAT] = {zertifikat_bauen, NULL},
	[SEITE_ZERTIFIKAT_FEHLER] = {zertifikat_fehler_bauen, NULL},
	[SEITE_ABGLEICH_LEER] = {abgleich_leer_bauen, abgleich_leer_zeigen},
	[SEITE_ABGLEICH_GEWICHT] = {abgleich_gewicht_bauen, abgleich_gewicht_zeigen},
	[SEITE_ABGLEICH_FERTIG] = {abgleich_fertig_bauen, NULL},
	[SEITE_AKTUALISIEREN] = {ota_bauen, ota_zeigen},
	[SEITE_LADEN] = {laden_bauen, laden_zeigen},
	[SEITE_AKKU_LEER] = {akku_leer_bauen, NULL},
};

void oberflaeche_start(oberflaeche_ereignis_fn fn, void *ctx)
{
	stil_ziel(fn, ctx);
	memset(&v, 0, sizeof(v));
}

void oberflaeche_bild(const lv_image_dsc_t *bild)
{
	bild_dsc = bild;
	/* Ein neues Foto braucht eine neu gebaute Seite. */
	if (v.seite == SEITE_KOCHEN_TEXT) v.gebaut = false;
}

void oberflaeche_ueberblenden(bool an)
{
	ueberblenden = an;
}

static bool neu_bauen(const sicht_t *s)
{
	if (!v.gebaut || s->seite != v.seite) return true;
	if (s->seite == SEITE_KOCHEN_TEXT && v.mit_bild != (s->bild && bild_dsc)) return true;
	if (s->seite == SEITE_WLAN && s->anzahl_netze != v.anzahl_netze) return true;
	if (s->seite == SEITE_EINSTELLUNGEN && (s->ota_angebot != NULL) != v.mit_angebot) return true;
	return false;
}

void oberflaeche_zeigen(const sicht_t *s)
{
	if (s->seite >= SEITE_ANZAHL || !SEITEN[s->seite].bauen) return;
	if (neu_bauen(s)) {
		lv_obj_t *alt = lv_screen_active();
		memset(&v, 0, sizeof(v));
		lv_obj_t *scr = seite_neu();
		lv_obj_add_event_cb(scr, beruehrt, LV_EVENT_PRESSED, NULL);
		SEITEN[s->seite].bauen(scr, s);
		v.seite = s->seite;
		if (SEITEN[s->seite].zeigen) SEITEN[s->seite].zeigen(s);
		v.gebaut = true;
		if (ueberblenden) {
			lv_screen_load_anim(scr, LV_SCREEN_LOAD_ANIM_FADE_IN, UEBERBLENDEN_MS, 0, true);
		} else {
			lv_screen_load(scr);
			if (alt && alt != scr) lv_obj_delete(alt);
		}
		return;
	}
	if (SEITEN[s->seite].zeigen) SEITEN[s->seite].zeigen(s);
}
