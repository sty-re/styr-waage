#include "oberflaeche.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "tastatur.h"

#define UEBERBLENDEN_MS 140
#define LISTEN_ZEILEN 4
#define WERKZEUG_ZEILEN 8
#define DOPPELDIPP_MS 280

typedef struct {
	seite_t seite;
	bool gebaut;
	bool mit_bild;
	bool mit_angebot;
	bool wert_modus;
	bool mit_ziel_frei;
	bool mit_stueck;
	bool mit_baecker;
	bool mit_timer_laeuft;
	bool mit_kochen_skala;
	int anzahl_netze;
	int liste_erste;
	int tastatur_klicks;
	int entdecken_modus;
	int entdecken_schritt_nr;
	bool entdecken_hat_schritte;
	char zahl_text[32];
	char einheit_text[16];

	lv_obj_t *kopf_titel;
	lv_obj_t *kopf_rechts;
	lv_obj_t *kopf_timer;
	lv_obj_t *kopf_gewicht;
	lv_obj_t *meldung;
	lv_obj_t *akku;
	lv_obj_t *stumm_symbol;
	lv_obj_t *zahl;
	lv_obj_t *einheit;
	lv_obj_t *zusatz;
	lv_obj_t *zusatz2;
	lv_obj_t *ziel_soll;
	lv_obj_t *ziel_rest;
	lv_obj_t *text;
	lv_obj_t *text_box;
	lv_obj_t *bild;
	lv_obj_t *feld;
	lv_obj_t *fehler;
	lv_obj_t *knopf;
	lv_obj_t *nebenknopf;
	lv_obj_t *drittknopf;
	lv_obj_t *viertknopf;
	lv_obj_t *fuenftknopf;
	lv_obj_t *scroll_daumen;
	balken_t balken;
	listen_zeile_t zeilen[10];
	lv_obj_t *wahl_knoepfe[5];
} ansicht_t;

static ansicht_t v;
static bool ueberblenden = true;
static const lv_image_dsc_t *bild_dsc;
static lv_timer_t *doppel_timer;

/* --- Allgemeine Helfer --------------------------------------------------- */

static void beruehrt(lv_event_t *ev)
{
	(void)ev;
	stil_ereignis(EINGABE_BERUEHRT, 0, NULL);
}

static void doppel_timer_weg(void)
{
	if (doppel_timer) {
		lv_timer_delete(doppel_timer);
		doppel_timer = NULL;
	}
}

static void doppel_abgelaufen(lv_timer_t *t)
{
	(void)t;
	doppel_timer = NULL;
	stil_ereignis(EINGABE_TARA, 0, NULL);
}

static void seite_geloescht(lv_event_t *ev)
{
	(void)ev;
	doppel_timer_weg();
}

static void zahl_getippt_wiegen(lv_event_t *ev)
{
	(void)ev;
	if (gesten_war_wischen()) return;
	if (doppel_timer) {
		doppel_timer_weg();
		stil_ereignis(EINGABE_DOPPELDIPP, 0, NULL);
	} else {
		doppel_timer = lv_timer_create(doppel_abgelaufen, DOPPELDIPP_MS, NULL);
		lv_timer_set_repeat_count(doppel_timer, 1);
	}
}

static void mittig(lv_obj_t *l, int32_t mitte_x, int32_t basis)
{
	const lv_font_t *f = lv_obj_get_style_text_font(l, 0);
	lv_obj_set_pos(l, mitte_x - textbreite(lv_label_get_text(l), f) / 2, basis - grundlinie(f));
}

static void links(lv_obj_t *l, int32_t x, int32_t basis)
{
	lv_obj_set_pos(l, x, basis - grundlinie(lv_obj_get_style_text_font(l, 0)));
}

static void rechts(lv_obj_t *l, int32_t rechts_x, int32_t basis)
{
	const lv_font_t *f = lv_obj_get_style_text_font(l, 0);
	lv_obj_set_pos(l, rechts_x - textbreite(lv_label_get_text(l), f), basis - grundlinie(f));
}

/* Zahl und Einheit gemeinsam mittig auf einer Grundlinie. */
static void zahl_einheit_mittig(lv_obj_t *zahl, lv_obj_t *einheit, const char *z, const char *e, int32_t mitte_x,
                                int32_t basis)
{
	if (strcmp(v.zahl_text, z) == 0 && strcmp(v.einheit_text, e) == 0 && v.gebaut) return;
	snprintf(v.zahl_text, sizeof(v.zahl_text), "%s", z);
	snprintf(v.einheit_text, sizeof(v.einheit_text), "%s", e);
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
static void zahl_einheit_links(lv_obj_t *zahl, lv_obj_t *einheit, const char *z, const char *e, int32_t x, int32_t basis)
{
	if (strcmp(v.zahl_text, z) == 0 && strcmp(v.einheit_text, e) == 0 && v.gebaut) return;
	snprintf(v.zahl_text, sizeof(v.zahl_text), "%s", z);
	snprintf(v.einheit_text, sizeof(v.einheit_text), "%s", e);
	text_setzen(zahl, z);
	text_setzen(einheit, e);
	const lv_font_t *fz = lv_obj_get_style_text_font(zahl, 0);
	const lv_font_t *fe = lv_obj_get_style_text_font(einheit, 0);
	int32_t bz = textbreite(z, fz);
	lv_obj_set_pos(zahl, x, basis - grundlinie(fz));
	lv_obj_set_pos(einheit, x + bz + 12, basis - grundlinie(fe));
}

static const char *meldung_text(const sicht_t *s)
{
	switch (s->meldung) {
	case MELDUNG_STYR_ANTWORTET_NICHT: return "Styr antwortet nicht";
	case MELDUNG_NICHT_GEKOPPELT: return "Nicht mehr gekoppelt";
	case MELDUNG_ZERTIFIKAT: return zertifikat_titel(s->zertifikat);
	default: return "";
	}
}

static void scroll_leiste_bauen(lv_obj_t *s)
{
	lv_obj_t *spur = flaeche_neu(s, BREITE - 14, INHALT_Y + 8, 4, INHALT_H - 16, FARBE_SPUR, 2);
	lv_obj_set_clickable(spur, false);
	v.scroll_daumen = flaeche_neu(spur, 0, 0, 4, 60, FARBE_AKZENT, 2);
	lv_obj_set_clickable(v.scroll_daumen, false);
}

static void scroll_leiste_setzen(int erste, int sichtbar, int gesamt)
{
	if (!v.scroll_daumen || gesamt <= sichtbar) {
		if (v.scroll_daumen) sichtbar_setzen(lv_obj_get_parent(v.scroll_daumen), false);
		return;
	}
	sichtbar_setzen(lv_obj_get_parent(v.scroll_daumen), true);
	int32_t spur_h = INHALT_H - 16;
	int32_t h = spur_h * sichtbar / gesamt;
	if (h < 28) h = 28;
	int32_t y = (spur_h - h) * erste / (gesamt - sichtbar);
	lv_obj_set_size(v.scroll_daumen, 4, h);
	lv_obj_set_y(v.scroll_daumen, y);
}

static void kopf_meta_zeigen(const sicht_t *s, const char *rechts_text)
{
	int32_t rx = BREITE - RAND;
	if (v.kopf_timer) {
		if (s->timer) {
			char tm[24], t[16];
			zeit_text(t, sizeof(t), s->timer_rest_ms);
			snprintf(tm, sizeof(tm), LV_SYMBOL_BELL " %s", s->timer_abgelaufen ? "Fertig" : t);
			text_setzen(v.kopf_timer, tm);
			farbe_setzen(v.kopf_timer, s->timer_abgelaufen ? FARBE_WARNUNG
			                           : s->timer_laeuft   ? FARBE_AKZENT
			                                               : FARBE_DRITT);
			int32_t w = textbreite(tm, &styr_aktion_34);
			lv_obj_set_pos(v.kopf_timer, rx - w, (KOPF_H - styr_aktion_34.line_height) / 2);
			sichtbar_setzen(v.kopf_timer, true);
			rx -= w + 24;
		} else {
			sichtbar_setzen(v.kopf_timer, false);
		}
	}
	if (v.kopf_rechts) {
		text_setzen(v.kopf_rechts, rechts_text ? rechts_text : "");
		int32_t w = textbreite(rechts_text ? rechts_text : "", &styr_aktion_34);
		lv_obj_set_pos(v.kopf_rechts, rx - w, (KOPF_H - styr_aktion_34.line_height) / 2);
		sichtbar_setzen(v.kopf_rechts, rechts_text && rechts_text[0]);
	}
}

static void fuss_primaer(lv_obj_t *s, const char *text, int32_t min_b, eingabe_t e, int wert)
{
	v.knopf = knopf_primaer(s, text, min_b, e, wert);
	lv_obj_set_pos(v.knopf, BREITE - RAND - lv_obj_get_style_width(v.knopf, 0), FUSS_Y);
}

static void fuss_sekundaer(lv_obj_t *s, const char *text, int32_t min_b, uint32_t farbe, eingabe_t e, int wert)
{
	v.nebenknopf = knopf_sekundaer(s, text, min_b, farbe, e, wert);
	lv_obj_set_pos(v.nebenknopf, RAND, FUSS_Y);
}

/* --- 1. Wiegen (Ruhezustand & Live-Modi) --------------------------------- */

static void wiegen_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.mit_ziel_frei = si->ziel_frei_g > 0;
	v.mit_stueck = si->stueck_aktiv;
	v.mit_baecker = si->baecker_aktiv;

	/* Kopfzeile: links leise Statusmeldung oder aktiver Timer, rechts Akku + Zahnrad. */
	v.meldung = text_neu(s, &styr_klein_28, FARBE_DRITT, "");
	lv_obj_set_pos(v.meldung, RAND, 24);

	v.kopf_timer = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
	lv_obj_set_pos(v.kopf_timer, RAND, 20);
	lv_obj_set_ext_click_area(v.kopf_timer, 20);
	antippbar(v.kopf_timer, EINGABE_AKTION, AKTION_TIMER);

	/* Zahnrad mit großzügiger 76 x 76 px Trefffläche oben rechts. */
	lv_obj_t *z_flaeche = flaeche_neu(s, BREITE - RAND - 64, 8, 76, 76, FARBE_GRUND, KNOPF_R);
	lv_obj_set_style_bg_opa(z_flaeche, LV_OPA_TRANSP, 0);
	lv_obj_t *z = text_neu(z_flaeche, &styr_aktion_34, FARBE_DRITT, LV_SYMBOL_SETTINGS);
	lv_obj_align(z, LV_ALIGN_RIGHT_MID, -12, 0);
	antippbar(z_flaeche, EINGABE_EINSTELLUNGEN, 0);

	v.akku = text_neu(s, &styr_aktion_34, FARBE_WARNUNG, LV_SYMBOL_BATTERY_1);
	lv_obj_set_pos(v.akku, BREITE - RAND - 112, 22);

	v.stumm_symbol = text_neu(s, &styr_aktion_34, FARBE_DRITT, LV_SYMBOL_MUTE);
	lv_obj_set_pos(v.stumm_symbol, BREITE - RAND - 112, 22);
	lv_obj_set_ext_click_area(v.stumm_symbol, 18);
	antippbar(v.stumm_symbol, EINGABE_AKTION, AKTION_STUMM);

	/* Große Tipfläche auf die Zahl (Einfachtipp = Tara, Doppeltipp = Kürzel). */
	lv_obj_t *zahl_zone = flaeche_neu(s, 80, 96, BREITE - 160, 260, FARBE_GRUND, 0);
	lv_obj_set_style_bg_opa(zahl_zone, LV_OPA_TRANSP, 0);
	lv_obj_set_clickable(zahl_zone, true);
	lv_obj_add_event_cb(zahl_zone, zahl_getippt_wiegen, LV_EVENT_CLICKED, NULL);

	v.zahl = text_neu(s, &styr_zahl_200, FARBE_TEXT, "");
	lv_obj_set_clickable(v.zahl, false);
	v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	lv_obj_set_clickable(v.einheit, false);

	if (v.mit_ziel_frei) {
		balken_bauen(s, &v.balken, RAND, 294, INHALT_B, 14, true);
		v.ziel_soll = text_neu(s, &styr_klein_28, FARBE_ZWEIT, "");
		v.ziel_rest = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
		lv_obj_set_ext_click_area(v.ziel_soll, 16);
		antippbar(v.ziel_soll, EINGABE_AKTION, AKTION_ZIEL);
	}

	/* Ruhige Zusatzzeile unter dem Messwert (Tara, Gehalten, Milch, Stück, Bäcker%). */
	v.zusatz = text_neu(s, v.mit_baecker ? &styr_text_36 : &styr_klein_28, FARBE_AKZENT, "");
	v.zusatz2 = text_neu(s, &styr_klein_28, FARBE_ZWEIT, "");
	lv_obj_set_ext_click_area(v.zusatz2, 16);
	antippbar(v.zusatz2, EINGABE_AKTION, AKTION_ZUWIEGEN);

	/* Einstieg "Entdecken" unten links: mit einem Griff erreichbar, auch für Kinder. */
	v.drittknopf = knopf_sekundaer(s, LV_SYMBOL_IMAGE "  Entdecken", 216, FARBE_ZWEIT, EINGABE_ENTDECKEN, 0);
	lv_obj_set_pos(v.drittknopf, RAND, FUSS_Y);

	/* "An Styr" unten rechts, nur sichtbar wenn verbunden und Last >= 1 g. */
	v.nebenknopf = knopf_sekundaer(s, LV_SYMBOL_UPLOAD "  An Styr", 200, FARBE_AKZENT, EINGABE_ANBIETEN, 0);
	lv_obj_set_pos(v.nebenknopf, BREITE - RAND - lv_obj_get_style_width(v.nebenknopf, 0), FUSS_Y);

	/* Dezenter Griff unten mittig (260 x 72 px Trefffläche). */
	lv_obj_t *griff_zone = flaeche_neu(s, (BREITE - 260) / 2, HOEHE - 72, 260, 72, FARBE_GRUND, 0);
	lv_obj_set_style_bg_opa(griff_zone, LV_OPA_TRANSP, 0);
	lv_obj_t *strich = flaeche_neu(griff_zone, (260 - 56) / 2, 54, 56, 5, 0x48484a, 3);
	lv_obj_set_clickable(strich, false);
	antippbar(griff_zone, EINGABE_WERKZEUGE, 0);
}

static void wiegen_zeigen(const sicht_t *s)
{
	char z[32] = "", e[16] = "";
	int32_t basis = v.mit_ziel_frei ? 256 : 300;
	uint32_t zahl_farbe = FARBE_TEXT;

	if (s->bereit) {
		if (s->stueck_aktiv) {
			snprintf(z, sizeof(z), "%ld", (long)s->stueck_anzahl);
			snprintf(e, sizeof(e), "Stk");
		} else {
			einheit_format(s->einheit, s->gramm, z, sizeof(z), e, sizeof(e));
		}
	}
	if (s->halten) zahl_farbe = FARBE_AKZENT;
	else if (s->ziel_frei_g > 0 && s->bereit) {
		int lage = ablauf_ziel_lage((float)s->gramm, (float)s->ziel_frei_g);
		if (lage == 0) zahl_farbe = FARBE_AKZENT;
		else if (lage > 0) zahl_farbe = FARBE_WARNUNG;
	}

	sichtbar_setzen(v.einheit, s->bereit);
	zahl_einheit_mittig(v.zahl, v.einheit, z, e, BREITE / 2, basis);
	farbe_setzen(v.zahl, zahl_farbe);

	/* Kopf links: Timer hat Vorrang vor leiser Meldung, außer bei Warnung. */
	const char *meld = meldung_text(s);
	bool zeig_timer = s->timer;
	if (zeig_timer) {
		char tm[28], ts[16];
		zeit_text(ts, sizeof(ts), s->timer_rest_ms);
		snprintf(tm, sizeof(tm), LV_SYMBOL_BELL " %s", s->timer_abgelaufen ? "0:00 Fertig" : ts);
		text_setzen(v.kopf_timer, tm);
		farbe_setzen(v.kopf_timer, s->timer_abgelaufen ? FARBE_WARNUNG
		                           : s->timer_laeuft   ? FARBE_AKZENT
		                                               : FARBE_DRITT);
	}
	sichtbar_setzen(v.kopf_timer, zeig_timer);
	if (meld[0]) {
		text_setzen(v.meldung, meld);
		farbe_setzen(v.meldung, s->meldung == MELDUNG_ZERTIFIKAT ? FARBE_WARNUNG : FARBE_DRITT);
		lv_obj_set_pos(v.meldung, zeig_timer ? RAND + textbreite(lv_label_get_text(v.kopf_timer), &styr_aktion_34) + 28 : RAND, 25);
	}
	sichtbar_setzen(v.meldung, meld[0] != '\0');
	bool akku_warn = s->akku <= 15 && !s->usb;
	sichtbar_setzen(v.akku, akku_warn);
	if (v.stumm_symbol) {
		lv_obj_set_pos(v.stumm_symbol, BREITE - RAND - (akku_warn ? 168 : 112), 22);
		sichtbar_setzen(v.stumm_symbol, s->stumm);
	}

	/* Freies Zielgewicht */
	if (v.mit_ziel_frei && s->ziel_frei_g > 0) {
		float anteil = ablauf_anteil((float)s->gramm, (float)s->ziel_frei_g);
		int lage = ablauf_ziel_lage((float)s->gramm, (float)s->ziel_frei_g);
		balken_setzen(&v.balken, anteil, lage > 0);
		char sb[32], rb[32];
		snprintf(sb, sizeof(sb), "Ziel %ld g", (long)s->ziel_frei_g);
		int32_t diff = s->gramm - s->ziel_frei_g;
		if (lage == 0) snprintf(rb, sizeof(rb), "Getroffen");
		else if (lage > 0) snprintf(rb, sizeof(rb), "+%ld g", (long)diff);
		else snprintf(rb, sizeof(rb), "noch %ld g", (long)-diff);
		text_setzen(v.ziel_soll, sb);
		links(v.ziel_soll, RAND, 356);
		text_setzen(v.ziel_rest, rb);
		farbe_setzen(v.ziel_rest, lage > 0 ? FARBE_WARNUNG : FARBE_AKZENT);
		rechts(v.ziel_rest, BREITE - RAND, 356);
	}

	/* Zusatzzeile unter der Zahl */
	char sub[80] = "";
	uint32_t sub_farbe = FARBE_DRITT;
	if (s->bereit && !v.mit_ziel_frei) {
		if (s->stueck_aktiv) {
			int zehntel = (int)(s->stueck_einzel_g * 10.0f + 0.5f);
			snprintf(sub, sizeof(sub), "je %d,%d g  " MITTELPUNKT "  %ld g", zehntel / 10, zehntel % 10, (long)s->gramm);
			sub_farbe = FARBE_ZWEIT;
		} else if (s->baecker_aktiv) {
			int zehntel = (int)lroundf(s->baecker_prozent * 10.0f);
			if (zehntel < 0) zehntel = 0;
			snprintf(sub, sizeof(sub), "%d,%d %%  " MITTELPUNKT "  Basis %ld g", zehntel / 10, zehntel % 10,
			         (long)s->baecker_basis_g);
			sub_farbe = FARBE_AKZENT;
		} else if (s->halten) {
			snprintf(sub, sizeof(sub), LV_SYMBOL_PAUSE "  Gehalten");
			sub_farbe = FARBE_AKZENT;
		} else {
			const char *ez = einheit_zusatz(s->einheit);
			if (ez[0] && s->tara) snprintf(sub, sizeof(sub), "%s  " MITTELPUNKT "  Tara", ez);
			else if (ez[0]) snprintf(sub, sizeof(sub), "%s", ez);
			else if (s->tara) snprintf(sub, sizeof(sub), "Tara");
			sub_farbe = s->tara ? FARBE_AKZENT : FARBE_DRITT;
		}
	}
	text_setzen(v.zusatz, sub);
	farbe_setzen(v.zusatz, sub_farbe);
	mittig(v.zusatz, BREITE / 2, 356);
	sichtbar_setzen(v.zusatz, sub[0] != '\0');

	/* Zuwiegen-Zeile, wenn aktiv und nicht durch Ziel verdeckt */
	if (s->zuwiegen_aktiv && !v.mit_ziel_frei) {
		char zw[64];
		snprintf(zw, sizeof(zw), LV_SYMBOL_LIST "  %d Posten  " MITTELPUNKT "  Gesamt %ld g", s->zuwiegen_anzahl,
		         (long)s->zuwiegen_gesamt_g);
		text_setzen(v.zusatz2, zw);
		mittig(v.zusatz2, BREITE / 2, sub[0] ? 374 : 356);
		sichtbar_setzen(v.zusatz2, true);
	} else {
		sichtbar_setzen(v.zusatz2, false);
	}

	/* An Styr */
	bool zeig_anbieten = s->anbieten || s->angeboten;
	sichtbar_setzen(v.nebenknopf, zeig_anbieten);
	if (zeig_anbieten) {
		knopf_text_setzen(v.nebenknopf, s->angeboten ? LV_SYMBOL_OK "  Gesendet" : LV_SYMBOL_UPLOAD "  An Styr");
		lv_obj_set_style_text_color(v.nebenknopf, lv_color_hex(s->angeboten ? FARBE_DRITT : FARBE_AKZENT), 0);
	}
}

/* --- 2. Kochschritt mit Ziel --------------------------------------------- */

static void ziel_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.kopf_titel = kopf_titel(s, "", 510, true);
	v.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");
	v.kopf_timer = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");

	/* Tipp auf die Zahl = Tara */
	lv_obj_t *zone = flaeche_neu(s, RAND, 108, 360, 160, FARBE_GRUND, 0);
	lv_obj_set_style_bg_opa(zone, LV_OPA_TRANSP, 0);
	antippbar(zone, EINGABE_TARA, 0);

	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	lv_obj_set_clickable(v.zahl, false);
	v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	lv_obj_set_clickable(v.einheit, false);

	v.ziel_soll = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
	v.ziel_rest = text_neu(s, &styr_titel_48, FARBE_AKZENT, "");

	balken_bauen(s, &v.balken, RAND, 286, INHALT_B, 18, true);

	v.meldung = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");
	links(v.meldung, RAND, 356);

	v.nebenknopf = knopf_sekundaer(s, LV_SYMBOL_LEFT "  Zur\xC3\xBC" "ck", 172, FARBE_TEXT, EINGABE_ZURUECK, 0);
	lv_obj_set_width(v.nebenknopf, 172);
	lv_obj_set_pos(v.nebenknopf, RAND, FUSS_Y);
	v.drittknopf = knopf_sekundaer(s, "Tara", 128, FARBE_ZWEIT, EINGABE_TARA, 0);
	lv_obj_set_width(v.drittknopf, 128);
	lv_obj_set_pos(v.drittknopf, RAND + 172 + KNOPF_ABSTAND, FUSS_Y);
	v.viertknopf = knopf_sekundaer(s, "Beenden", 172, FARBE_ZWEIT, EINGABE_KOCHEN_BEENDEN, 0);
	lv_obj_set_width(v.viertknopf, 172);
	lv_obj_set_pos(v.viertknopf, RAND + 172 + KNOPF_ABSTAND + 128 + KNOPF_ABSTAND, FUSS_Y);
	v.knopf = knopf_primaer(s, "Weiter  " LV_SYMBOL_RIGHT, 216, EINGABE_WEITER, 0);
	lv_obj_set_width(v.knopf, 216);
	lv_obj_set_pos(v.knopf, BREITE - RAND - 216, FUSS_Y);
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
	if (s->timer) titel_b -= textbreite(lv_label_get_text(v.kopf_timer), &styr_aktion_34) + 24;
	if (meta[0]) titel_b -= textbreite(meta, &styr_aktion_34) + 24;
	if (titel_b < 260) titel_b = 260;
	kopf_titel_setzen(v.kopf_titel, s->zutat ? s->zutat : "", titel_b);

	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	zahl_einheit_links(v.zahl, v.einheit, z, "g", RAND, 244);

	float anteil = ablauf_anteil((float)s->gramm, s->ziel_g);
	int lage = ablauf_ziel_lage((float)s->gramm, s->ziel_g);
	balken_setzen(&v.balken, anteil, lage > 0);
	farbe_setzen(v.zahl, lage > 0 ? FARBE_WARNUNG : lage == 0 ? FARBE_AKZENT : FARBE_TEXT);

	char soll[40], rest[40];
	ziel_gramm_text(soll, sizeof(soll), "von ", s->ziel_g);
	text_setzen(v.ziel_soll, soll);
	rechts(v.ziel_soll, BREITE - RAND, 178);

	float diff = (float)s->gramm - s->ziel_g;
	if (lage == 0) snprintf(rest, sizeof(rest), "Getroffen");
	else if (lage > 0) ziel_gramm_text(rest, sizeof(rest), "+", diff);
	else ziel_gramm_text(rest, sizeof(rest), "noch ", -diff);
	text_setzen(v.ziel_rest, rest);
	farbe_setzen(v.ziel_rest, lage > 0 ? FARBE_WARNUNG : FARBE_AKZENT);
	rechts(v.ziel_rest, BREITE - RAND, 244);

	const char *m = meldung_text(s);
	text_setzen(v.meldung, m);
	sichtbar_setzen(v.meldung, m[0] != '\0');
}

/* --- 3. Kochschritt ohne Wiegen ------------------------------------------ */

#define BILD_B 320
#define BILD_H 240

static void text_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.mit_bild = si->bild && bild_dsc;
	v.kopf_titel = kopf_titel(s, si->rezept_titel && si->rezept_titel[0] ? si->rezept_titel : "Rezept", 460, true);
	v.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");
	v.kopf_timer = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");

	int32_t tx = RAND, tb = INHALT_B, ty = 112, th = 248;
	if (v.mit_bild) {
		lv_obj_t *rahmen = flaeche_neu(s, RAND, 112, BILD_B, BILD_H, FARBE_GRUND, KNOPF_R);
		lv_obj_set_style_clip_corner(rahmen, true, 0);
		v.bild = lv_image_create(rahmen);
		lv_image_set_src(v.bild, bild_dsc);
		lv_obj_set_size(v.bild, BILD_B, BILD_H);
		lv_image_set_inner_align(v.bild, LV_IMAGE_ALIGN_COVER);
		tx = RAND + BILD_B + 32;
		tb = BREITE - RAND - tx;
	}
	v.text = text_neu(s, &styr_text_36, FARBE_TEXT, "");
	lv_label_set_long_mode(v.text, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_line_space(v.text, 8, 0);
	lv_obj_set_pos(v.text, tx, ty);
	lv_obj_set_size(v.text, tb, th);

	v.meldung = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");
	links(v.meldung, RAND, 366);

	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Zur\xC3\xBC" "ck", 188, FARBE_TEXT, EINGABE_ZURUECK, 0);
	v.drittknopf = knopf_sekundaer(s, "Beenden", 176, FARBE_ZWEIT, EINGABE_KOCHEN_BEENDEN, 0);
	lv_obj_set_pos(v.drittknopf, RAND + lv_obj_get_style_width(v.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, "Weiter  " LV_SYMBOL_RIGHT, 240, EINGABE_WEITER, 0);
}

static void text_zeigen(const sicht_t *s)
{
	char seiten[24] = "";
	if (s->seiten > 0) snprintf(seiten, sizeof(seiten), "%d / %d", s->seite_nr, s->seiten);
	kopf_meta_zeigen(s, seiten);
	kopf_titel_setzen(v.kopf_titel, s->rezept_titel && s->rezept_titel[0] ? s->rezept_titel : "Rezept", 460);

	const char *t = s->text ? s->text : "";
	if (strcmp(lv_label_get_text(v.text), t) != 0) {
		int32_t tx = v.mit_bild ? RAND + BILD_B + 32 : RAND;
		int32_t tb = BREITE - RAND - tx;
		bool gross = !v.mit_bild && textbreite(t, &styr_titel_48) <= 2 * tb - 100;
		lv_obj_set_style_text_font(v.text, gross ? &styr_titel_48 : &styr_text_36, 0);
		lv_obj_set_pos(v.text, tx, gross ? 156 : 112);
		lv_obj_set_size(v.text, tb, gross ? 200 : 248);
		text_setzen(v.text, t);
	}
	knopf_fokus(v.knopf, s->fokus_knopf == 0, true);
	knopf_fokus(v.nebenknopf, s->fokus_knopf == 1, false);
	const char *m = meldung_text(s);
	text_setzen(v.meldung, m);
	sichtbar_setzen(v.meldung, m[0] != '\0');
}

/* --- 4. Vorratsauftrag --------------------------------------------------- */

static void vorrat_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.kopf_titel = kopf_titel(s, "", 560, true);
	v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Vorrat");
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("Vorrat", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	lv_obj_t *zone = flaeche_neu(s, 80, 104, BREITE - 160, 240, FARBE_GRUND, 0);
	lv_obj_set_style_bg_opa(zone, LV_OPA_TRANSP, 0);
	antippbar(zone, EINGABE_TARA, 0);

	v.zahl = text_neu(s, &styr_zahl_200, FARBE_TEXT, "");
	lv_obj_set_clickable(v.zahl, false);
	v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	lv_obj_set_clickable(v.einheit, false);

	v.zusatz = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
	fuss_primaer(s, "\xC3\x9C" "bernehmen", 268, EINGABE_WEITER, 0);
}

static void vorrat_zeigen(const sicht_t *s)
{
	kopf_titel_setzen(v.kopf_titel, s->vorrat_name ? s->vorrat_name : "Vorrat", 560);
	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	zahl_einheit_mittig(v.zahl, v.einheit, z, "g", BREITE / 2, 316);
	char b[40];
	ziel_gramm_text(b, sizeof(b), "bisher ", s->bisher_g);
	text_setzen(v.zusatz, b);
	lv_obj_set_pos(v.zusatz, RAND, FUSS_Y + (KNOPF_H - styr_text_36.line_height) / 2);
	knopf_aktiv(v.knopf, !s->angebot_gesendet);
	knopf_text_setzen(v.knopf, s->angebot_gesendet ? LV_SYMBOL_OK "  Gesendet" : "\xC3\x9C" "bernehmen");
}

/* --- 5. Überlast, Laden, Akku leer --------------------------------------- */

static void schwer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	lv_obj_t *ic = text_neu(s, &styr_aktion_34, FARBE_WARNUNG, LV_SYMBOL_WARNING);
	mittig(ic, BREITE / 2, 184);
	lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_WARNUNG, "Zu schwer");
	mittig(a, BREITE / 2, 250);
	lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT, "H\xC3\xB6" "chstlast 5 kg \xC3\xBC" "berschritten");
	mittig(b, BREITE / 2, 308);
}

static void laden_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.zusatz = text_neu(s, &styr_aktion_34, FARBE_AKZENT, LV_SYMBOL_CHARGE);
	mittig(v.zusatz, BREITE / 2, 92);
	v.zahl = text_neu(s, &styr_zahl_200, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "%");
	v.kopf_titel = text_neu(s, &styr_zahl_200, FARBE_TEXT, "voll");
	mittig(v.kopf_titel, BREITE / 2, 308);
	balken_bauen(s, &v.balken, 160, 368, BREITE - 320, 12, false);
	/* Statt "lädt" oder "voll", wenn der Lader wegen der Temperatur anhält. */
	v.zusatz2 = text_neu(s, &styr_text_36, FARBE_WARNUNG, "Zu warm oder zu kalt zum Laden");
	mittig(v.zusatz2, BREITE / 2, 440);
}

static void laden_zeigen(const sicht_t *s)
{
	bool zahl = !s->voll && s->akku >= 0;
	char z[16] = "";
	if (zahl) snprintf(z, sizeof(z), "%d", s->akku);
	sichtbar_setzen(v.zahl, zahl);
	sichtbar_setzen(v.einheit, zahl);
	sichtbar_setzen(v.kopf_titel, s->voll);
	sichtbar_setzen(v.zusatz, !s->ladepause);
	sichtbar_setzen(v.zusatz2, s->ladepause);
	if (zahl) zahl_einheit_mittig(v.zahl, v.einheit, z, "%", BREITE / 2, 308);
	balken_setzen(&v.balken, s->voll ? 1.0f : (float)(s->akku > 0 ? s->akku : 0) / 100.0f, false);
}

static void akku_leer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	lv_obj_t *ic = text_neu(s, &styr_aktion_34, FARBE_WARNUNG, LV_SYMBOL_BATTERY_EMPTY);
	mittig(ic, BREITE / 2, 184);
	lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_WARNUNG, "Akku leer");
	mittig(a, BREITE / 2, 250);
	lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Bitte \xC3\xBC" "ber USB-C laden");
	mittig(b, BREITE / 2, 308);
}

/* --- 6. Werkzeuge (8 Funktionen auf einer Seite, 2 Spalten x 4 Zeilen) --- */

static void werkzeuge_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.mit_kochen_skala = si->kochen_aktiv;
	v.kopf_titel = kopf_titel(s, "Werkzeuge", 440, true);
	v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Drehen oder tippen");
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("Drehen oder tippen", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	int32_t spalte_b = 352;
	linie_neu(s, BREITE / 2, INHALT_Y + 8, 1, INHALT_H - 16);

	for (int i = 0; i < 8; i++) {
		int col = i / 4;
		int row = i % 4;
		int32_t x = col == 0 ? RAND : BREITE - RAND - spalte_b;
		int32_t y = INHALT_Y + 1 + row * ZEILE_H;
		zeile_bauen(s, &v.zeilen[i], x, y, spalte_b, false, EINGABE_ZEILE, i);
		lv_obj_set_style_text_font(v.zeilen[i].name, &styr_aktion_34, 0);
		lv_obj_set_pos(v.zeilen[i].name, 12, (ZEILE_H - styr_aktion_34.line_height) / 2);
		lv_obj_set_size(v.zeilen[i].name, i == 7 ? 296 : 248, styr_aktion_34.line_height);
		lv_obj_set_style_text_font(v.zeilen[i].wert, &styr_klein_28, 0);
		lv_obj_align(v.zeilen[i].wert, LV_ALIGN_RIGHT_MID, -6, 0);
	}

	fuss_sekundaer(s, LV_SYMBOL_CLOSE "  Schlie\xC3\x9F" "en", 210, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	if (v.mit_kochen_skala) {
		fuss_primaer(s, "Skalieren 100 %", 268, EINGABE_ZEILE, 8);
	} else {
		fuss_primaer(s, "Tara", 200, EINGABE_AKTION, AKTION_TARA);
	}
}

static void werkzeuge_zeigen(const sicht_t *s)
{
	static const char *const NAMEN[8] = {
		LV_SYMBOL_REFRESH "  Einheit",
		LV_SYMBOL_OK "  Ziel",
		LV_SYMBOL_LIST "  Zuwiegen",
		LV_SYMBOL_BELL "  Timer",
		"%  B\xC3\xA4" "cker %",
		LV_SYMBOL_PLUS "  St\xC3\xBC" "ck",
		LV_SYMBOL_PAUSE "  Halten",
		LV_SYMBOL_SETTINGS "  Einstellungen",
	};
	char werte[8][24];
	const char *ez = einheit_zusatz(s->einheit);
	if (ez[0]) snprintf(werte[0], sizeof(werte[0]), "%s %s", einheit_kurz(s->einheit), ez);
	else snprintf(werte[0], sizeof(werte[0]), "%s", einheit_kurz(s->einheit));

	if (s->ziel_frei_g > 0) snprintf(werte[1], sizeof(werte[1]), "%ld g", (long)s->ziel_frei_g);
	else snprintf(werte[1], sizeof(werte[1]), "Aus");

	if (s->zuwiegen_aktiv) snprintf(werte[2], sizeof(werte[2]), "%d", s->zuwiegen_anzahl);
	else snprintf(werte[2], sizeof(werte[2]), "Aus");

	if (s->timer && s->timer_lokal) {
		if (s->timer_abgelaufen) snprintf(werte[3], sizeof(werte[3]), "Fertig");
		else zeit_text(werte[3], sizeof(werte[3]), s->timer_rest_ms);
	} else snprintf(werte[3], sizeof(werte[3]), "Aus");

	if (s->baecker_aktiv) snprintf(werte[4], sizeof(werte[4]), "%ld g", (long)s->baecker_basis_g);
	else snprintf(werte[4], sizeof(werte[4]), "Aus");

	if (s->stueck_aktiv) snprintf(werte[5], sizeof(werte[5]), "%ld Stk", (long)s->stueck_anzahl);
	else snprintf(werte[5], sizeof(werte[5]), "Aus");

	snprintf(werte[6], sizeof(werte[6]), "%s", s->halten ? "An" : "Aus");
	snprintf(werte[7], sizeof(werte[7]), LV_SYMBOL_RIGHT);

	bool aktiv[8] = {
		s->einheit != EINHEIT_G,
		s->ziel_frei_g > 0,
		s->zuwiegen_aktiv,
		s->timer && s->timer_lokal,
		s->baecker_aktiv,
		s->stueck_aktiv,
		s->halten,
		false,
	};

	for (int i = 0; i < 8; i++) {
		text_setzen(v.zeilen[i].name, NAMEN[i]);
		text_setzen(v.zeilen[i].wert, werte[i]);
		bool fok = (s->auswahl == i);
		uint32_t wf = (i == 3 && s->timer_abgelaufen) ? FARBE_WARNUNG
		              : (aktiv[i] || fok)              ? FARBE_AKZENT
		                                               : FARBE_DRITT;
		zeile_fokus(&v.zeilen[i], fok, wf);
	}
	if (v.mit_kochen_skala && v.knopf) {
		char sk[28];
		snprintf(sk, sizeof(sk), "Skalieren %d %%", s->koch_skalierung);
		knopf_text_setzen(v.knopf, sk);
		knopf_fokus(v.knopf, s->auswahl == 8, true);
	}
}

/* --- 7. Zielgewicht stellen ---------------------------------------------- */

static void ziel_stellen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.kopf_titel = kopf_titel(s, "Zielgewicht", 440, true);
	v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Drehknopf oder tippen");
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("Drehknopf oder tippen", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");

	static const char *const SCHRITTE_T[4] = {MINUS "100", MINUS "10", "+10", "+100"};
	static const int SCHRITTE_W[4] = {-100, -10, 10, 100};
	for (int i = 0; i < 4; i++) {
		lv_obj_t *b = knopf_sekundaer(s, SCHRITTE_T[i], 172, FARBE_TEXT, EINGABE_WERT_SCHRITT, SCHRITTE_W[i]);
		lv_obj_set_width(b, 172);
		lv_obj_set_pos(b, RAND + i * (172 + 16), 270);
	}

	fuss_sekundaer(s, "Abbrechen", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	v.drittknopf = knopf_sekundaer(s, "L\xC3\xB6schen", 168, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(v.drittknopf, RAND + lv_obj_get_style_width(v.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, "Setzen", 220, EINGABE_WEITER, 0);
}

static void ziel_stellen_zeigen(const sicht_t *s)
{
	char z[24];
	snprintf(z, sizeof(z), "%ld", (long)s->ziel_entwurf_g);
	zahl_einheit_mittig(v.zahl, v.einheit, z, "g", BREITE / 2, 226);
	sichtbar_setzen(v.drittknopf, s->ziel_frei_g > 0);
}

/* --- 8. Zuwiegen mit Zwischensummen -------------------------------------- */

static void zuwiegen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.kopf_titel = kopf_titel(s, "Zuwiegen", 420, true);
	v.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");

	/* Linke Hälfte: letzte 4 Posten als klare Zeilen. */
	for (int i = 0; i < 4; i++) {
		zeile_bauen(s, &v.zeilen[i], RAND, INHALT_Y + 1 + i * ZEILE_H, 356, false, EINGABE_BERUEHRT, 0);
		lv_obj_set_size(v.zeilen[i].name, 190, styr_text_36.line_height);
	}
	linie_neu(s, 412, INHALT_Y + 12, 1, INHALT_H - 24);

	/* Rechte Hälfte: aktuelles Gewicht auf der Waage. */
	lv_obj_t *hin = text_neu(s, &styr_klein_28, FARBE_DRITT, "Aktuelle Zutat");
	links(hin, 444, 152);
	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	v.zusatz = text_neu(s, &styr_klein_28, FARBE_ZWEIT, "");

	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 180, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	v.drittknopf = knopf_sekundaer(s, LV_SYMBOL_TRASH "  Leeren", 180, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(v.drittknopf, RAND + lv_obj_get_style_width(v.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, LV_SYMBOL_PLUS "  Merken", 268, EINGABE_WEITER, 0);
}

static void zuwiegen_zeigen(const sicht_t *s)
{
	char ges[32];
	snprintf(ges, sizeof(ges), "Gesamt %ld g", (long)s->zuwiegen_gesamt_g);
	text_setzen(v.kopf_rechts, ges);
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite(ges, &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	int n = s->zuwiegen_anzahl;
	int start = n > 4 ? n - 4 : 0;
	for (int i = 0; i < 4; i++) {
		int k = start + i;
		if (k < n && s->zuwiegen_posten) {
			char nbuf[24], wbuf[24];
			snprintf(nbuf, sizeof(nbuf), "Zutat %d", k + 1);
			snprintf(wbuf, sizeof(wbuf), "%ld g", (long)s->zuwiegen_posten[k]);
			text_setzen(v.zeilen[i].name, nbuf);
			text_setzen(v.zeilen[i].wert, wbuf);
			zeile_fokus(&v.zeilen[i], false, FARBE_TEXT);
			sichtbar_setzen(v.zeilen[i].zeile, true);
		} else if (i == 0 && n == 0) {
			text_setzen(v.zeilen[0].name, "Noch leer");
			text_setzen(v.zeilen[0].wert, "");
			zeile_fokus(&v.zeilen[0], false, FARBE_DRITT);
			farbe_setzen(v.zeilen[0].name, FARBE_DRITT);
			sichtbar_setzen(v.zeilen[0].zeile, true);
		} else {
			sichtbar_setzen(v.zeilen[i].zeile, false);
		}
	}

	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	zahl_einheit_links(v.zahl, v.einheit, z, "g", 444, 274);

	char info[48];
	snprintf(info, sizeof(info), "%d %s gespeichert", n, n == 1 ? "Zutat" : "Zutaten");
	text_setzen(v.zusatz, info);
	links(v.zusatz, 444, 336);

	knopf_text_setzen(v.knopf, s->gramm > 0 ? LV_SYMBOL_PLUS "  Merken" : "Weiter");
	knopf_fokus(v.knopf, s->fokus_knopf == 0, true);
	knopf_fokus(v.drittknopf, s->fokus_knopf == 1, false);
	knopf_fokus(v.nebenknopf, s->fokus_knopf == 2, false);
	sichtbar_setzen(v.drittknopf, n > 0);
}

/* --- 9. Lokaler Küchentimer ---------------------------------------------- */

static void timer_seite_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.mit_timer_laeuft = si->timer_laeuft;
	v.kopf_titel = kopf_titel(s, "K\xC3\xBC" "chentimer", 460, true);
	v.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");

	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");

	if (v.mit_timer_laeuft) {
		balken_bauen(s, &v.balken, RAND, 286, INHALT_B, 16, false);
		v.zusatz = text_neu(s, &styr_klein_28, FARBE_DRITT, "L\xC3\xA4uft im Hintergrund beim Wiegen weiter");
		mittig(v.zusatz, BREITE / 2, 346);
	} else {
		static const char *const PRESETS_T[5] = {"1 min", "3 min", "5 min", "10 min", "15 min"};
		static const int PRESETS_S[5] = {60, 180, 300, 600, 900};
		for (int i = 0; i < 5; i++) {
			lv_obj_t *b = knopf_sekundaer(s, PRESETS_T[i], 136, FARBE_TEXT, EINGABE_WERT_SCHRITT, PRESETS_S[i]);
			lv_obj_set_width(b, 136);
			lv_obj_set_pos(b, RAND + i * (136 + 14), 270);
			v.wahl_knoepfe[i] = b;
		}
	}

	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Zur\xC3\xBC" "ck", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	v.drittknopf = knopf_sekundaer(s, "L\xC3\xB6schen", 168, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(v.drittknopf, RAND + lv_obj_get_style_width(v.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, LV_SYMBOL_PLAY "  Start", 240, EINGABE_WEITER, 0);
}

static void timer_seite_zeigen(const sicht_t *s)
{
	const char *st = s->timer_abgelaufen ? "Fertig" : s->timer_laeuft ? "L\xC3\xA4uft" : "Bereit";
	text_setzen(v.kopf_rechts, st);
	farbe_setzen(v.kopf_rechts, s->timer_abgelaufen ? FARBE_WARNUNG : s->timer_laeuft ? FARBE_AKZENT : FARBE_DRITT);
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite(st, &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	char t[16];
	zeit_text(t, sizeof(t), s->timer_rest_ms);
	text_setzen(v.zahl, t);
	farbe_setzen(v.zahl, s->timer_abgelaufen ? FARBE_WARNUNG : s->timer_laeuft ? FARBE_AKZENT : FARBE_TEXT);
	mittig(v.zahl, BREITE / 2, 224);

	if (v.mit_timer_laeuft && s->timer_dauer_ms > 0) {
		float anteil = (float)s->timer_rest_ms / (float)s->timer_dauer_ms;
		balken_setzen(&v.balken, anteil, false);
	}
	knopf_text_setzen(v.knopf, s->timer_laeuft ? LV_SYMBOL_PAUSE "  Pause"
	                           : s->timer_abgelaufen ? LV_SYMBOL_REFRESH "  Neu"
	                                                 : LV_SYMBOL_PLAY "  Start");
	sichtbar_setzen(v.drittknopf, s->timer_laeuft || s->timer_abgelaufen || s->timer_rest_ms != s->timer_dauer_ms);
}

/* --- 10. Stückzählen ----------------------------------------------------- */

static void stueck_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.kopf_titel = kopf_titel(s, "St\xC3\xBC" "ckz\xC3\xA4hlen", 420, true);
	v.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");

	lv_obj_t *hin = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Referenzmenge w\xC3\xA4hlen und auflegen");
	links(hin, RAND, 152);

	static const char *const REFS[4] = {"5 Stk", "10 Stk", "20 Stk", "50 Stk"};
	for (int i = 0; i < 4; i++) {
		lv_obj_t *b = knopf_sekundaer(s, REFS[i], 172, FARBE_TEXT, EINGABE_ZEILE, i);
		lv_obj_set_size(b, 172, 84);
		lv_obj_set_pos(b, RAND + i * (172 + 16), 192);
		v.wahl_knoepfe[i] = b;
	}

	v.zusatz = text_neu(s, &styr_text_36, FARBE_AKZENT, "");
	v.fehler = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");

	fuss_sekundaer(s, "Abbrechen", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	v.drittknopf = knopf_sekundaer(s, "Beenden", 168, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(v.drittknopf, RAND + lv_obj_get_style_width(v.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, "Einmessen", 240, EINGABE_WEITER, 0);
}

static void stueck_zeigen(const sicht_t *s)
{
	char auf[32];
	snprintf(auf, sizeof(auf), "Waage %ld g", (long)s->gramm);
	text_setzen(v.kopf_rechts, auf);
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite(auf, &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	for (int i = 0; i < 4; i++) {
		bool gew = (i == s->stueck_ref_idx);
		knopf_fokus(v.wahl_knoepfe[i], gew, false);
		lv_obj_set_style_text_color(v.wahl_knoepfe[i], lv_color_hex(gew ? FARBE_AKZENT : FARBE_TEXT), 0);
	}

	int ref = STUECK_REFERENZEN[s->stueck_ref_idx >= 0 && s->stueck_ref_idx < 4 ? s->stueck_ref_idx : 1];
	if (s->fehler && s->fehler[0]) {
		sichtbar_setzen(v.zusatz, false);
		text_setzen(v.fehler, s->fehler);
		links(v.fehler, RAND, 338);
		sichtbar_setzen(v.fehler, true);
	} else if (s->gramm >= 1) {
		int zehntel = (int)lroundf(((float)s->gramm / (float)ref) * 10.0f);
		char pre[64];
		snprintf(pre, sizeof(pre), "%d St\xC3\xBC" "ck = %ld g  " MITTELPUNKT "  je %d,%d g", ref, (long)s->gramm,
		         zehntel / 10, zehntel % 10);
		text_setzen(v.zusatz, pre);
		links(v.zusatz, RAND, 338);
		sichtbar_setzen(v.zusatz, true);
		sichtbar_setzen(v.fehler, false);
	} else {
		sichtbar_setzen(v.zusatz, false);
		sichtbar_setzen(v.fehler, false);
	}
	sichtbar_setzen(v.drittknopf, s->stueck_aktiv);
}

/* --- 11. Bäckerprozente -------------------------------------------------- */

static void baecker_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.kopf_titel = kopf_titel(s, "B\xC3\xA4" "ckerprozente", 460, true);
	v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Basis = 100 %");
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("Basis = 100 %", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");

	static const char *const SCHRITTE_T[4] = {MINUS "100", MINUS "10", "+10", "+100"};
	static const int SCHRITTE_W[4] = {-100, -10, 10, 100};
	for (int i = 0; i < 4; i++) {
		lv_obj_t *b = knopf_sekundaer(s, SCHRITTE_T[i], 172, FARBE_TEXT, EINGABE_WERT_SCHRITT, SCHRITTE_W[i]);
		lv_obj_set_width(b, 172);
		lv_obj_set_pos(b, RAND + i * (172 + 16), 270);
	}

	fuss_sekundaer(s, "Abbrechen", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	v.drittknopf = knopf_sekundaer(s, "Aus", 148, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(v.drittknopf, RAND + lv_obj_get_style_width(v.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, "Aktivieren", 240, EINGABE_WEITER, 0);
}

static void baecker_zeigen(const sicht_t *s)
{
	char z[24];
	snprintf(z, sizeof(z), "%ld", (long)s->baecker_entwurf_g);
	zahl_einheit_mittig(v.zahl, v.einheit, z, "g", BREITE / 2, 226);
	sichtbar_setzen(v.drittknopf, s->baecker_aktiv);
}

/* --- 12. Einstellungen (Liste & großer Wert-Regler) ---------------------- */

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

static void einstellung_zeile_getippt(lv_event_t *ev)
{
	if (gesten_war_wischen()) return;
	int i = (int)(intptr_t)lv_event_get_user_data(ev);
	int idx = v.liste_erste + i;
	if (idx >= 0 && idx < 8) stil_ereignis(EINGABE_ZEILE, idx, NULL);
}

static void einstellungen_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.mit_angebot = si->ota_angebot != NULL;
	v.wert_modus = si->wert_aendern;

	if (v.wert_modus) {
		const char *titel = si->auswahl == 0 ? "Helligkeit"
		                    : si->auswahl == 1 ? "Schlafen nach"
		                                       : "Standardeinheit";
		v.kopf_titel = kopf_titel(s, titel, 440, true);
		v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Drehknopf oder tippen");
		lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("Drehknopf oder tippen", &styr_klein_28),
		               (KOPF_H - styr_klein_28.line_height) / 2);

		if (si->auswahl == 6) {
			v.zahl = text_neu(s, &styr_titel_48, FARBE_AKZENT, "");
		} else {
			v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
			v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, si->auswahl == 0 ? "%" : "min");
		}
		/* Große 120 x 80 px Flächen links und rechts neben dem Balken (keine winzigen +/-!). */
		lv_obj_t *m = knopf_sekundaer(s, MINUS, 120, FARBE_TEXT, EINGABE_WERT_SCHRITT, -1);
		lv_obj_set_size(m, 120, 80);
		lv_obj_set_pos(m, RAND, 266);
		lv_obj_t *p = knopf_sekundaer(s, "+", 120, FARBE_TEXT, EINGABE_WERT_SCHRITT, 1);
		lv_obj_set_size(p, 120, 80);
		lv_obj_set_pos(p, BREITE - RAND - 120, 266);
		balken_bauen(s, &v.balken, RAND + 144, 298, INHALT_B - 288, 16, false);

		fuss_primaer(s, "Fertig", 220, EINGABE_WEITER, 0);
		return;
	}

	v.kopf_titel = kopf_titel(s, "Einstellungen", 500, true);
	v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "");

	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		zeile_bauen(s, &v.zeilen[i], RAND, INHALT_Y + 1 + i * ZEILE_H, INHALT_B - 12, true, EINGABE_BERUEHRT, 0);
		lv_obj_set_clickable(v.zeilen[i].zeile, true);
		lv_obj_add_event_cb(v.zeilen[i].zeile, einstellung_zeile_getippt, LV_EVENT_CLICKED, (void *)(intptr_t)i);
	}
	scroll_leiste_bauen(s);

	/* Große Touch-Blätterknöpfe links + Fertig rechts. */
	lv_obj_t *hoch = knopf_sekundaer(s, LV_SYMBOL_UP, 84, FARBE_TEXT, EINGABE_DREHEN, -3);
	lv_obj_set_width(hoch, 84);
	lv_obj_set_pos(hoch, RAND, FUSS_Y);
	lv_obj_t *runter = knopf_sekundaer(s, LV_SYMBOL_DOWN, 84, FARBE_TEXT, EINGABE_DREHEN, 3);
	lv_obj_set_width(runter, 84);
	lv_obj_set_pos(runter, RAND + 84 + 12, FUSS_Y);
	fuss_primaer(s, "Fertig", 220, EINGABE_SCHLIESSEN, 0);
}

static void einstellungen_zeigen(const sicht_t *s)
{
	if (v.wert_modus) {
		if (s->auswahl == 0) {
			char z[16];
			snprintf(z, sizeof(z), "%u", (unsigned)s->einst->helligkeit);
			zahl_einheit_mittig(v.zahl, v.einheit, z, "%", BREITE / 2, 224);
			balken_setzen(&v.balken, (float)(s->einst->helligkeit - 10) / 90.0f, false);
		} else if (s->auswahl == 1) {
			char z[16];
			snprintf(z, sizeof(z), "%u", (unsigned)s->einst->schlaf_min);
			zahl_einheit_mittig(v.zahl, v.einheit, z, "min", BREITE / 2, 224);
			balken_setzen(&v.balken, (float)(s->einst->schlaf_min - 1) / 29.0f, false);
		} else {
			const char *en = einheit_name((einheit_t)s->einst->standard_einheit);
			text_setzen(v.zahl, en);
			mittig(v.zahl, BREITE / 2, 210);
			balken_setzen(&v.balken, (float)(s->einst->standard_einheit + 1) / (float)EINHEIT_ANZAHL, false);
		}
		return;
	}

	static const char *const NAMEN[8] = {
		"Helligkeit",
		"Schlafen nach",
		"WLAN und Styr",
		"Abgleich",
		"Fassung",
		"K\xC3\xBCrzel und Gesten",
		"Standardeinheit",
		"Ton und Lautst\xC3\xA4rke",
	};
	char werte[8][48];
	snprintf(werte[0], sizeof(werte[0]), "%u %%", (unsigned)s->einst->helligkeit);
	snprintf(werte[1], sizeof(werte[1]), "%u min", (unsigned)s->einst->schlaf_min);
	snprintf(werte[2], sizeof(werte[2]), "%s", s->gekoppelt && s->waage_name ? s->waage_name : "Einrichten");
	werte[3][0] = '\0';
	if (s->ota_angebot && s->ota_gewuenscht && s->ota_grund != OTA_GRUND_KEINER)
		snprintf(werte[4], sizeof(werte[4]), "%s", ota_grund_text(s->ota_grund));
	else if (s->ota_angebot) snprintf(werte[4], sizeof(werte[4]), "%s laden", s->ota_angebot);
	else snprintf(werte[4], sizeof(werte[4]), "%s", s->fassung ? s->fassung : "");
	snprintf(werte[5], sizeof(werte[5]), "8 Ausl\xC3\xB6ser");
	snprintf(werte[6], sizeof(werte[6]), "%s", einheit_name((einheit_t)s->einst->standard_einheit));
	if (s->stumm) snprintf(werte[7], sizeof(werte[7]), "Stumm");
	else snprintf(werte[7], sizeof(werte[7]), "%u %%", (unsigned)s->einst->lautstaerke);

	int erste = v.liste_erste;
	if (s->auswahl < erste) erste = s->auswahl;
	if (s->auswahl >= erste + LISTEN_ZEILEN) erste = s->auswahl - LISTEN_ZEILEN + 1;
	if (erste > 8 - LISTEN_ZEILEN) erste = 8 - LISTEN_ZEILEN;
	if (erste < 0) erste = 0;
	v.liste_erste = erste;

	char pos[16];
	snprintf(pos, sizeof(pos), "%d / 8", s->auswahl + 1);
	text_setzen(v.kopf_rechts, pos);
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite(pos, &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		int k = erste + i;
		text_setzen(v.zeilen[i].name, NAMEN[k]);
		text_setzen(v.zeilen[i].wert, werte[k]);
		bool fok = (k == s->auswahl);
		bool mit_pfeil = (k != 4 || s->ota_angebot != NULL);
		sichtbar_setzen(v.zeilen[i].winkel, mit_pfeil);
		uint32_t wf = (k == 4 && s->ota_angebot) ? FARBE_AKZENT : fok ? FARBE_AKZENT : (k == 4 ? FARBE_DRITT : FARBE_ZWEIT);
		zeile_fokus(&v.zeilen[i], fok, wf);
	}
	scroll_leiste_setzen(erste, LISTEN_ZEILEN, 8);
}

/* --- 13. Belegbare Kürzel und Gesten ------------------------------------- */

static void kuerzel_zeile_getippt(lv_event_t *ev)
{
	if (gesten_war_wischen()) return;
	int i = (int)(intptr_t)lv_event_get_user_data(ev);
	int idx = v.liste_erste + i;
	if (idx >= 0 && idx < AUSLOESER_ANZAHL) stil_ereignis(EINGABE_ZEILE, idx, NULL);
}

static void kuerzel_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.wert_modus = si->wert_aendern;
	if (v.wert_modus) {
		v.kopf_titel = kopf_titel(s, ausloeser_name((ausloeser_t)si->auswahl), 460, true);
		v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Aktion w\xC3\xA4hlen");
		lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("Aktion w\xC3\xA4hlen", &styr_klein_28),
		               (KOPF_H - styr_klein_28.line_height) / 2);

		v.zahl = text_neu(s, &styr_titel_48, FARBE_AKZENT, "");
		lv_obj_t *m = knopf_sekundaer(s, LV_SYMBOL_LEFT, 120, FARBE_TEXT, EINGABE_MINUS, si->auswahl);
		lv_obj_set_size(m, 120, 80);
		lv_obj_set_pos(m, RAND, 168);
		lv_obj_t *p = knopf_sekundaer(s, LV_SYMBOL_RIGHT, 120, FARBE_TEXT, EINGABE_PLUS, si->auswahl);
		lv_obj_set_size(p, 120, 80);
		lv_obj_set_pos(p, BREITE - RAND - 120, 168);

		v.zusatz = text_neu(s, &styr_klein_28, FARBE_DRITT, "3 s halten bleibt fest Aus");
		mittig(v.zusatz, BREITE / 2, 320);

		fuss_primaer(s, "\xC3\x9C" "bernehmen", 240, EINGABE_WEITER, 0);
		return;
	}

	v.kopf_titel = kopf_titel(s, "K\xC3\xBCrzel und Gesten", 460, true);
	v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "3 s halten: Aus");
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("3 s halten: Aus", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		zeile_bauen(s, &v.zeilen[i], RAND, INHALT_Y + 1 + i * ZEILE_H, INHALT_B - 12, true, EINGABE_BERUEHRT, 0);
		lv_obj_set_clickable(v.zeilen[i].zeile, true);
		lv_obj_add_event_cb(v.zeilen[i].zeile, kuerzel_zeile_getippt, LV_EVENT_CLICKED, (void *)(intptr_t)i);
	}
	scroll_leiste_bauen(s);

	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Zur\xC3\xBC" "ck", 180, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	int32_t x_hoch = RAND + lv_obj_get_style_width(v.nebenknopf, 0) + KNOPF_ABSTAND;
	lv_obj_t *hoch = knopf_sekundaer(s, LV_SYMBOL_UP, 80, FARBE_TEXT, EINGABE_DREHEN, -4);
	lv_obj_set_width(hoch, 80);
	lv_obj_set_pos(hoch, x_hoch, FUSS_Y);
	lv_obj_t *runter = knopf_sekundaer(s, LV_SYMBOL_DOWN, 80, FARBE_TEXT, EINGABE_DREHEN, 4);
	lv_obj_set_width(runter, 80);
	lv_obj_set_pos(runter, x_hoch + 80 + 12, FUSS_Y);
	v.drittknopf = knopf_sekundaer(s, "Standard", 176, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(v.drittknopf, BREITE - RAND - lv_obj_get_style_width(v.drittknopf, 0), FUSS_Y);
}

static void kuerzel_zeigen(const sicht_t *s)
{
	if (v.wert_modus) {
		aktion_t akt = (aktion_t)s->einst->kuerzel[s->auswahl];
		text_setzen(v.zahl, aktion_name(akt));
		mittig(v.zahl, BREITE / 2, 224);
		return;
	}
	int erste = v.liste_erste;
	if (s->auswahl < erste) erste = s->auswahl;
	if (s->auswahl >= erste + LISTEN_ZEILEN) erste = s->auswahl - LISTEN_ZEILEN + 1;
	if (erste > AUSLOESER_ANZAHL - LISTEN_ZEILEN) erste = AUSLOESER_ANZAHL - LISTEN_ZEILEN;
	if (erste < 0) erste = 0;
	v.liste_erste = erste;

	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		int k = erste + i;
		text_setzen(v.zeilen[i].name, ausloeser_name((ausloeser_t)k));
		aktion_t akt = (aktion_t)s->einst->kuerzel[k];
		text_setzen(v.zeilen[i].wert, aktion_name(akt));
		bool fok = (k == s->auswahl);
		zeile_fokus(&v.zeilen[i], fok, fok ? FARBE_AKZENT : (akt == AKTION_KEINE ? FARBE_DRITT : FARBE_ZWEIT));
	}
	scroll_leiste_setzen(erste, LISTEN_ZEILEN, AUSLOESER_ANZAHL);
}

/* --- 14. WLAN, Einrichten, Tastatur, Zertifikat -------------------------- */

static void netz_getippt(lv_event_t *ev)
{
	if (gesten_war_wischen()) return;
	int i = (int)(intptr_t)lv_event_get_user_data(ev);
	if (v.liste_erste + i < v.anzahl_netze) stil_ereignis(EINGABE_ZEILE, v.liste_erste + i, NULL);
}

static void wlan_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.kopf_titel = kopf_titel(s, "WLAN", 480, true);
	v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "2,4 GHz");
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("2,4 GHz", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);
	v.anzahl_netze = si->anzahl_netze;
	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		zeile_bauen(s, &v.zeilen[i], RAND, INHALT_Y + 1 + i * ZEILE_H, INHALT_B - 12, true, EINGABE_BERUEHRT, 0);
		lv_obj_set_clickable(v.zeilen[i].zeile, true);
		lv_obj_add_event_cb(v.zeilen[i].zeile, netz_getippt, LV_EVENT_CLICKED, (void *)(intptr_t)i);
	}
	scroll_leiste_bauen(s);
	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Abbrechen", 204, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, LV_SYMBOL_REFRESH "  Neu suchen", 248, EINGABE_NEU_SUCHEN, 0);
}

static void wlan_zeigen(const sicht_t *s)
{
	int n = s->anzahl_netze;
	int erste = v.liste_erste;
	if (s->auswahl < erste) erste = s->auswahl;
	if (s->auswahl >= erste + LISTEN_ZEILEN) erste = s->auswahl - LISTEN_ZEILEN + 1;
	if (erste > n - LISTEN_ZEILEN) erste = n - LISTEN_ZEILEN;
	if (erste < 0) erste = 0;
	v.liste_erste = erste;

	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		int k = erste + i;
		if (k < n) {
			text_setzen(v.zeilen[i].name, s->netze[k].ssid);
			text_setzen(v.zeilen[i].wert, s->netze[k].offen ? "Offen" : LV_SYMBOL_WIFI);
			lv_obj_set_style_text_font(v.zeilen[i].wert, s->netze[k].offen ? &styr_klein_28 : &styr_aktion_34, 0);
			sichtbar_setzen(v.zeilen[i].winkel, true);
			zeile_fokus(&v.zeilen[i], k == s->auswahl, k == s->auswahl ? FARBE_AKZENT : FARBE_DRITT);
			sichtbar_setzen(v.zeilen[i].zeile, true);
		} else if (i == 0) {
			text_setzen(v.zeilen[0].name, s->suche_laeuft ? "Suche l\xC3\xA4uft" : "Kein WLAN gefunden");
			text_setzen(v.zeilen[0].wert, "");
			sichtbar_setzen(v.zeilen[0].winkel, false);
			zeile_fokus(&v.zeilen[0], false, FARBE_DRITT);
			farbe_setzen(v.zeilen[0].name, FARBE_DRITT);
			sichtbar_setzen(v.zeilen[0].zeile, true);
		} else {
			sichtbar_setzen(v.zeilen[i].zeile, false);
		}
	}
	scroll_leiste_setzen(erste, LISTEN_ZEILEN, n);
}

static void eingabe_bauen(lv_obj_t *s, const char *titel, tastatur_art_t art, const char *vorbelegung)
{
	v.kopf_titel = text_neu(s, &styr_titel_48, FARBE_TEXT, "");
	lv_label_set_long_mode(v.kopf_titel, LV_LABEL_LONG_MODE_DOTS);
	const lv_font_t *f = textbreite(titel ? titel : "", &styr_titel_48) > 520 ? &styr_aktion_34 : &styr_titel_48;
	lv_obj_set_style_text_font(v.kopf_titel, f, 0);
	lv_obj_set_size(v.kopf_titel, 520, f->line_height);
	lv_obj_set_pos(v.kopf_titel, RAND, (72 - f->line_height) / 2);
	text_setzen(v.kopf_titel, titel);

	lv_obj_t *abb = knopf_sekundaer(s, "Abbrechen", 204, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	lv_obj_set_size(abb, 204, 60);
	lv_obj_set_pos(abb, BREITE - RAND - 204, 8);

	v.feld = tastatur_neu(s, art, vorbelegung, 78);
	v.fehler = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");
	lv_obj_set_pos(v.fehler, RAND, 140);
	v.tastatur_klicks = 0;
}

static void eingabe_zeigen(const sicht_t *s)
{
	if (s->beschaeftigt) {
		text_setzen(v.fehler, s->seite == SEITE_KOPPELCODE ? "Koppelt..."
		                      : s->seite == SEITE_ADRESSE  ? "Pr\xC3\xBC" "ft Zertifikat..."
		                                                   : "");
		farbe_setzen(v.fehler, FARBE_AKZENT);
	} else {
		text_setzen(v.fehler, s->fehler);
		farbe_setzen(v.fehler, FARBE_WARNUNG);
	}
	tastatur_bereit(v.feld, !s->beschaeftigt);
	if (s->auswahl != 0) tastatur_fokus(v.feld, s->auswahl);
	if (s->fokus_knopf != v.tastatur_klicks) {
		v.tastatur_klicks = s->fokus_knopf;
		tastatur_ausloesen(v.feld);
	}
}

static void kennwort_bauen(lv_obj_t *s, const sicht_t *si) { eingabe_bauen(s, si->ssid, TASTATUR_KENNWORT, ""); }
static void adresse_bauen(lv_obj_t *s, const sicht_t *si) { eingabe_bauen(s, "Styr-Adresse", TASTATUR_ADRESSE, si->eingabe); }
static void code_bauen(lv_obj_t *s, const sicht_t *si) { (void)si; eingabe_bauen(s, "Koppelcode", TASTATUR_CODE, ""); }

static void verbinden_bauen(lv_obj_t *s, const sicht_t *si)
{
	lv_obj_t *ic = text_neu(s, &styr_aktion_34, FARBE_AKZENT, LV_SYMBOL_WIFI);
	mittig(ic, BREITE / 2, 168);
	lv_obj_t *a = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Verbinde mit");
	mittig(a, BREITE / 2, 224);
	lv_obj_t *b = text_neu(s, &styr_titel_48, FARBE_TEXT, si->ssid);
	mittig(b, BREITE / 2, 286);
	fuss_sekundaer(s, "Abbrechen", 200, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
}

static void fertig_bauen(lv_obj_t *s, const char *was, const char *name)
{
	lv_obj_t *ic = text_neu(s, &styr_aktion_34, FARBE_AKZENT, LV_SYMBOL_OK);
	mittig(ic, BREITE / 2, 184);
	lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_TEXT, was);
	mittig(a, BREITE / 2, 250);
	if (name && name[0]) {
		lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT, name);
		mittig(b, BREITE / 2, 308);
	}
}

static void gekoppelt_bauen(lv_obj_t *s, const sicht_t *si) { fertig_bauen(s, "Gekoppelt", si->waage_name); }

static void zertifikat_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.kopf_titel = kopf_titel(s, "Fingerabdruck", 420, true);
	v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Mit Styr vergleichen");
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("Mit Styr vergleichen", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	const char *t = si->abdruck ? si->abdruck : "";
	int32_t spalte = 156, zeile = 56;
	int32_t links_x = (BREITE - 3 * spalte - textbreite("DDDD", &styr_text_36)) / 2;
	for (int z = 0; z < 4; z++) {
		for (int g = 0; g < 4; g++) {
			char gruppe[5] = "";
			for (int k = 0; k < 4 && *t && *t != ' ' && *t != '\n'; k++) gruppe[k] = *t++;
			if (*t == ' ' || *t == '\n') t++;
			lv_obj_t *l = text_neu(s, &styr_text_36, FARBE_TEXT, gruppe);
			links(l, links_x + g * spalte, 152 + z * zeile);
		}
	}
	fuss_sekundaer(s, "Abbrechen", 196, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, "Best\xC3\xA4tigen", 240, EINGABE_WEITER, 0);
}

static void zertifikat_zeigen(const sicht_t *s)
{
	knopf_fokus(v.knopf, s->fokus_knopf == 0, true);
	knopf_fokus(v.nebenknopf, s->fokus_knopf == 1, false);
}

static void zertifikat_fehler_bauen(lv_obj_t *s, const sicht_t *si)
{
	lv_obj_t *ic = text_neu(s, &styr_aktion_34, FARBE_WARNUNG, LV_SYMBOL_WARNING);
	mittig(ic, BREITE / 2, 156);
	lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_WARNUNG, zertifikat_titel(si->zertifikat));
	mittig(a, BREITE / 2, 224);
	lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT, zertifikat_grund(si->zertifikat));
	mittig(b, BREITE / 2, 282);
	fuss_sekundaer(s, "Wiegen", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, "Neu koppeln", 248, EINGABE_WEITER, 0);
}

/* --- 15. Abgleich -------------------------------------------------------- */

static void abgleich_leer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.kopf_titel = kopf_titel(s, "Platte leeren", 520, true);
	v.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_DRITT, "1 / 2");
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("1 / 2", &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	v.fehler = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");

	fuss_sekundaer(s, "Abbrechen", 196, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, "Weiter  " LV_SYMBOL_RIGHT, 240, EINGABE_WEITER, 0);
}

static void abgleich_leer_zeigen(const sicht_t *s)
{
	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	zahl_einheit_mittig(v.zahl, v.einheit, z, "g", BREITE / 2, 244);
	text_setzen(v.fehler, s->fehler);
	mittig(v.fehler, BREITE / 2, 318);
	knopf_aktiv(v.knopf, s->stabil);
}

static void abgleich_gewicht_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.kopf_titel = kopf_titel(s, "Gewicht auflegen", 520, true);
	v.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_DRITT, "2 / 2");
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("2 / 2", &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	/* Große 112 x 80 px Flächen links und rechts neben dem Referenzgewicht. */
	lv_obj_t *m = knopf_sekundaer(s, MINUS, 112, FARBE_TEXT, EINGABE_MINUS, 0);
	lv_obj_set_size(m, 112, 80);
	lv_obj_set_pos(m, RAND, 152);
	lv_obj_t *p = knopf_sekundaer(s, "+", 112, FARBE_TEXT, EINGABE_PLUS, 0);
	lv_obj_set_size(p, 112, 80);
	lv_obj_set_pos(p, BREITE - RAND - 112, 152);

	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	v.zusatz = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
	v.fehler = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");

	fuss_sekundaer(s, "Abbrechen", 196, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, "Abgleichen", 240, EINGABE_WEITER, 0);
}

static void abgleich_gewicht_zeigen(const sicht_t *s)
{
	char z[24];
	snprintf(z, sizeof(z), "%d", s->abgleich_g);
	zahl_einheit_mittig(v.zahl, v.einheit, z, "g", BREITE / 2, 232);
	char l[48];
	snprintf(l, sizeof(l), "Gemessen: %ld g", (long)s->gramm);
	text_setzen(v.zusatz, l);
	mittig(v.zusatz, BREITE / 2, 318);
	sichtbar_setzen(v.zusatz, !s->fehler || !s->fehler[0]);
	text_setzen(v.fehler, s->fehler);
	mittig(v.fehler, BREITE / 2, 318);
	knopf_aktiv(v.knopf, s->stabil);
}

static void abgleich_fertig_bauen(lv_obj_t *s, const sicht_t *si) { (void)si; fertig_bauen(s, "Abgeglichen", NULL); }

/* --- 16. Aktualisieren (OTA) --------------------------------------------- */

static void ota_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.kopf_titel = kopf_titel(s, "Aktualisieren", 480, true);
	char f[40];
	snprintf(f, sizeof(f), "Fassung %s", si->ota_fassung ? si->ota_fassung : "");
	v.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, f);
	lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite(f, &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "%");
	balken_bauen(s, &v.balken, RAND, 286, INHALT_B, 18, false);

	lv_obj_t *h = text_neu(s, &styr_klein_28, FARBE_DRITT, "Nicht ausschalten  " MITTELPUNKT "  Tippen bricht ab");
	mittig(h, BREITE / 2, 368);
}

static void ota_zeigen(const sicht_t *s)
{
	char z[12];
	snprintf(z, sizeof(z), "%d", s->ota_prozent);
	zahl_einheit_mittig(v.zahl, v.einheit, z, "%", BREITE / 2, 236);
	balken_setzen(&v.balken, (float)s->ota_prozent / 100.0f, false);
}

/* --- 17. Entdecken (Übersicht, Rezept, Schritte) ------------------------- */

static int entdecken_liste_modus(const sicht_t *s)
{
	if (!s->gekoppelt) return 0;
	if (s->entdecken_laedt) return 2;
	if (s->entdecken_offline) return 1;
	if (s->entdecken_leer || !s->entdecken_eintrag) return 3;
	return (s->bild && bild_dsc) ? 5 : 4;
}

static int entdecken_rezept_modus(const sicht_t *s)
{
	if (s->entdecken_laedt) return 0;
	if (s->entdecken_offline || !s->entdecken_rezept) return 1;
	return (s->bild && bild_dsc) ? 3 : 2;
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
	if (!v.kopf_gewicht) return rechts_x;
	if (s->bereit && (s->gramm >= 2 || s->gramm <= -2)) {
		char g[24], t[32];
		gramm_text(g, sizeof(g), s->gramm);
		snprintf(t, sizeof(t), "%s g", g);
		text_setzen(v.kopf_gewicht, t);
		int32_t w = textbreite(t, &styr_aktion_34);
		lv_obj_set_pos(v.kopf_gewicht, rechts_x - w, (KOPF_H - styr_aktion_34.line_height) / 2);
		sichtbar_setzen(v.kopf_gewicht, true);
		return rechts_x - w - 24;
	}
	sichtbar_setzen(v.kopf_gewicht, false);
	return rechts_x;
}

static void entdecken_liste_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.entdecken_modus = entdecken_liste_modus(si);
	v.kopf_titel = kopf_titel(s, "Entdecken", 380, true);
	v.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");
	v.kopf_gewicht = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
	lv_obj_set_ext_click_area(v.kopf_gewicht, 18);
	antippbar(v.kopf_gewicht, EINGABE_WIEGEN, 0);
	v.meldung = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");

	if (v.entdecken_modus == 0) {
		lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_TEXT, "Nicht gekoppelt");
		lv_obj_set_pos(a, RAND, 152);
		lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT,
		                       "Verbinde die Waage unter Einstellungen mit Styr.");
		lv_label_set_long_mode(b, LV_LABEL_LONG_MODE_WRAP);
		lv_obj_set_width(b, INHALT_B);
		lv_obj_set_pos(b, RAND, 224);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 196, FARBE_TEXT, EINGABE_WIEGEN, 0);
		fuss_primaer(s, "Einrichten", 240, EINGABE_WEITER, 0);
	} else if (v.entdecken_modus == 1) {
		lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_TEXT, "Styr nicht erreichbar");
		lv_obj_set_pos(a, RAND, 152);
		lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT,
		                       "Rezepte erscheinen, sobald Styr verbunden ist.");
		lv_label_set_long_mode(b, LV_LABEL_LONG_MODE_WRAP);
		lv_obj_set_width(b, INHALT_B);
		lv_obj_set_pos(b, RAND, 224);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 196, FARBE_TEXT, EINGABE_WIEGEN, 0);
		v.knopf = knopf_sekundaer(s, LV_SYMBOL_REFRESH "  Erneut", 220, FARBE_AKZENT, EINGABE_NEU_SUCHEN, 0);
		lv_obj_set_pos(v.knopf, BREITE - RAND - lv_obj_get_style_width(v.knopf, 0), FUSS_Y);
	} else if (v.entdecken_modus == 2) {
		lv_obj_t *a = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Rezepte werden geladen");
		mittig(a, BREITE / 2, 240);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 196, FARBE_TEXT, EINGABE_WIEGEN, 0);
	} else if (v.entdecken_modus == 3) {
		lv_obj_t *a = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Noch keine Rezepte in Styr.");
		mittig(a, BREITE / 2, 240);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 196, FARBE_TEXT, EINGABE_WIEGEN, 0);
	} else {
		/* Rezept mit Foto (5) oder reine Typografie ohne Platzhalterbild (4). */
		lv_obj_t *zone = flaeche_neu(s, RAND, 96, INHALT_B, 272, FARBE_GRUND, 0);
		lv_obj_set_style_bg_opa(zone, LV_OPA_TRANSP, 0);
		antippbar(zone, EINGABE_WEITER, 0);

		if (v.entdecken_modus == 5) {
			lv_obj_t *rahmen = flaeche_neu(s, RAND, 110, 400, 240, FARBE_GRUND, KNOPF_R);
			lv_obj_set_style_clip_corner(rahmen, true, 0);
			lv_obj_set_clickable(rahmen, false);
			v.bild = lv_image_create(rahmen);
			lv_image_set_src(v.bild, bild_dsc);
			lv_obj_set_size(v.bild, 400, 240);
			lv_image_set_inner_align(v.bild, LV_IMAGE_ALIGN_COVER);
			lv_obj_set_clickable(v.bild, false);

			v.text = text_neu(s, &styr_titel_48, FARBE_TEXT, "");
			lv_label_set_long_mode(v.text, LV_LABEL_LONG_MODE_DOTS);
			lv_obj_set_style_text_line_space(v.text, 6, 0);
			lv_obj_set_pos(v.text, 460, 112);
			lv_obj_set_size(v.text, 308, 176);
			lv_obj_set_clickable(v.text, false);

			v.zusatz = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
			lv_obj_set_style_text_line_space(v.zusatz, 6, 0);
			lv_obj_set_pos(v.zusatz, 460, 270);
			lv_obj_set_clickable(v.zusatz, false);
		} else {
			/* Ohne Foto: klare, großzügige Typografie über volle Breite. */
			v.text = text_neu(s, &styr_titel_48, FARBE_TEXT, "");
			lv_label_set_long_mode(v.text, LV_LABEL_LONG_MODE_DOTS);
			lv_obj_set_style_text_line_space(v.text, 8, 0);
			lv_obj_set_pos(v.text, RAND, 134);
			lv_obj_set_size(v.text, INHALT_B, 148);
			lv_obj_set_clickable(v.text, false);

			v.zusatz = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
			lv_obj_set_pos(v.zusatz, RAND, 294);
			lv_obj_set_clickable(v.zusatz, false);
		}

		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 196, FARBE_TEXT, EINGABE_WIEGEN, 0);
		v.drittknopf = knopf_sekundaer(s, LV_SYMBOL_LEFT, 84, FARBE_TEXT, EINGABE_MINUS, 0);
		lv_obj_set_width(v.drittknopf, 84);
		lv_obj_set_pos(v.drittknopf, 320, FUSS_Y);
		v.viertknopf = knopf_sekundaer(s, LV_SYMBOL_RIGHT, 84, FARBE_TEXT, EINGABE_PLUS, 0);
		lv_obj_set_width(v.viertknopf, 84);
		lv_obj_set_pos(v.viertknopf, 420, FUSS_Y);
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
		text_setzen(v.kopf_rechts, idx);
		int32_t w = textbreite(idx, &styr_aktion_34);
		lv_obj_set_pos(v.kopf_rechts, rx - w, (KOPF_H - styr_aktion_34.line_height) / 2);
		sichtbar_setzen(v.kopf_rechts, true);
		rx -= w + 24;
	} else {
		sichtbar_setzen(v.kopf_rechts, false);
	}

	rx = entdecken_kopf_gewicht(s, rx);

	if (s->entdecken_cache) {
		text_setzen(v.meldung, "Offline");
		int32_t w = textbreite("Offline", &styr_klein_28);
		lv_obj_set_pos(v.meldung, rx - w, (KOPF_H - styr_klein_28.line_height) / 2);
		sichtbar_setzen(v.meldung, true);
	} else {
		sichtbar_setzen(v.meldung, false);
	}

	if (!s->entdecken_eintrag || !v.text) return;
	const entdecken_eintrag_t *e = s->entdecken_eintrag;
	if (v.entdecken_modus == 5) {
		if (v.bild && bild_dsc) lv_image_set_src(v.bild, bild_dsc);
		bool lang = textbreite(e->titel, &styr_titel_48) > 308 * 2 - 40;
		lv_obj_set_style_text_font(v.text, lang ? &styr_text_36 : &styr_titel_48, 0);
		lv_obj_set_style_text_line_space(v.text, lang ? 2 : 6, 0);
		lv_obj_set_pos(v.text, 460, lang ? 104 : 122);
		lv_obj_set_size(v.text, 308, lang ? 204 : 140);
		text_setzen(v.text, e->titel);

		char meta[48];
		rezept_meta_text(meta, sizeof(meta), e->minuten, e->portionen, "\n");
		if (lang) rezept_meta_text(meta, sizeof(meta), e->minuten, e->portionen, "  " MITTELPUNKT "  ");
		lv_obj_set_style_text_font(v.zusatz, lang ? &styr_klein_28 : &styr_text_36, 0);
		lv_obj_set_pos(v.zusatz, 460, lang ? 316 : (textbreite(e->titel, &styr_titel_48) > 308 ? 256 : 206));
		text_setzen(v.zusatz, meta);
		sichtbar_setzen(v.zusatz, meta[0] != '\0');
	} else {
		text_setzen(v.text, e->titel);
		char meta[48];
		rezept_meta_text(meta, sizeof(meta), e->minuten, e->portionen, "  " MITTELPUNKT "  ");
		text_setzen(v.zusatz, meta);
		sichtbar_setzen(v.zusatz, meta[0] != '\0');
	}

	if (v.drittknopf) knopf_aktiv(v.drittknopf, s->entdecken_index > 1);
	if (v.viertknopf) knopf_aktiv(v.viertknopf, s->entdecken_index < s->entdecken_anzahl);
}

static void entdecken_rezept_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.entdecken_modus = entdecken_rezept_modus(si);
	v.entdecken_hat_schritte = si->entdecken_schritte > 0;
	const char *titel = si->entdecken_rezept ? si->entdecken_rezept->titel : "Rezept";
	v.kopf_titel = kopf_titel(s, titel, 480, true);
	v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_ZWEIT, "");
	v.kopf_gewicht = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
	lv_obj_set_ext_click_area(v.kopf_gewicht, 18);
	antippbar(v.kopf_gewicht, EINGABE_WIEGEN, 0);

	if (v.entdecken_modus == 0) {
		lv_obj_t *a = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Rezept wird geladen");
		mittig(a, BREITE / 2, 240);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Liste", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	} else if (v.entdecken_modus == 1) {
		lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_TEXT, "Styr nicht erreichbar");
		lv_obj_set_pos(a, RAND, 152);
		lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Das Rezept konnte nicht geladen werden.");
		lv_obj_set_pos(b, RAND, 224);
		fuss_sekundaer(s, LV_SYMBOL_LEFT "  Liste", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
		v.drittknopf = knopf_sekundaer(s, "Wiegen", 156, FARBE_ZWEIT, EINGABE_WIEGEN, 0);
		lv_obj_set_pos(v.drittknopf, RAND + 184 + KNOPF_ABSTAND, FUSS_Y);
	} else {
		bool mit_foto = (v.entdecken_modus == 3);
		if (mit_foto) {
			lv_obj_t *rahmen = flaeche_neu(s, RAND, 102, 300, 224, FARBE_GRUND, KNOPF_R);
			lv_obj_set_style_clip_corner(rahmen, true, 0);
			v.bild = lv_image_create(rahmen);
			lv_image_set_src(v.bild, bild_dsc);
			lv_obj_set_size(v.bild, 300, 224);
			lv_image_set_inner_align(v.bild, LV_IMAGE_ALIGN_COVER);

			v.zusatz = text_neu(s, &styr_klein_28, FARBE_ZWEIT, "");
			lv_obj_set_pos(v.zusatz, RAND, 338);

			/* Rechts: 5 Zutatenzeilen à 52 px */
			for (int i = 0; i < 5; i++) {
				int32_t y = 100 + i * 52;
				lv_obj_t *z = flaeche_neu(s, 356, y, 412, 52, FARBE_GRUND, 0);
				lv_obj_set_style_bg_opa(z, LV_OPA_TRANSP, 0);
				v.zeilen[i].zeile = z;
				v.zeilen[i].name = text_neu(z, &styr_klein_28, FARBE_TEXT, "");
				lv_label_set_long_mode(v.zeilen[i].name, LV_LABEL_LONG_MODE_DOTS);
				lv_obj_set_pos(v.zeilen[i].name, 0, (52 - styr_klein_28.line_height) / 2);
				lv_obj_set_size(v.zeilen[i].name, 276, styr_klein_28.line_height);
				v.zeilen[i].wert = text_neu(z, &styr_klein_28, FARBE_AKZENT, "");
				lv_obj_align(v.zeilen[i].wert, LV_ALIGN_RIGHT_MID, 0, 0);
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
				v.zeilen[i].zeile = z;
				v.zeilen[i].name = text_neu(z, &styr_klein_28, FARBE_TEXT, "");
				lv_label_set_long_mode(v.zeilen[i].name, LV_LABEL_LONG_MODE_DOTS);
				lv_obj_set_pos(v.zeilen[i].name, 0, (52 - styr_klein_28.line_height) / 2);
				lv_obj_set_size(v.zeilen[i].name, 232, styr_klein_28.line_height);
				v.zeilen[i].wert = text_neu(z, &styr_klein_28, FARBE_AKZENT, "");
				lv_obj_align(v.zeilen[i].wert, LV_ALIGN_RIGHT_MID, 0, 0);
				if (row < 4) linie_neu(z, 0, 51, w, 1);
				antippbar(z, EINGABE_PLUS, 0);
			}
			scroll_leiste_bauen(s);
		}

		v.fehler = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");

		/* Fußzeile exakt 736 px: Liste (168) + Wiegen (148) + Schritte (180) + Kochen (192) */
		v.nebenknopf = knopf_sekundaer(s, LV_SYMBOL_LEFT "  Liste", 168, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
		lv_obj_set_width(v.nebenknopf, 168);
		lv_obj_set_pos(v.nebenknopf, RAND, FUSS_Y);

		v.viertknopf = knopf_sekundaer(s, "Wiegen", 148, FARBE_ZWEIT, EINGABE_WIEGEN, 0);
		lv_obj_set_width(v.viertknopf, 148);
		lv_obj_set_pos(v.viertknopf, RAND + 168 + KNOPF_ABSTAND, FUSS_Y);

		if (v.entdecken_hat_schritte) {
			v.drittknopf = knopf_sekundaer(s, "Schritte", 180, FARBE_TEXT, EINGABE_WEITER, 0);
			lv_obj_set_width(v.drittknopf, 180);
			lv_obj_set_pos(v.drittknopf, RAND + 168 + KNOPF_ABSTAND + 148 + KNOPF_ABSTAND, FUSS_Y);
		}

		v.knopf = knopf_primaer(s, "Kochen", 192, EINGABE_KOCHEN_STARTEN, 0);
		lv_obj_set_width(v.knopf, 192);
		lv_obj_set_pos(v.knopf, BREITE - RAND - 192, FUSS_Y);
	}
}

static void entdecken_rezept_zeigen(const sicht_t *s)
{
	const entdecken_rezept_t *r = s->entdecken_rezept;
	int32_t rx = BREITE - RAND;
	if (r && v.entdecken_modus == 2) {
		char meta[48];
		rezept_meta_text(meta, sizeof(meta), r->minuten, r->portionen, " " MITTELPUNKT " ");
		text_setzen(v.kopf_rechts, meta);
		if (meta[0]) {
			int32_t w = textbreite(meta, &styr_klein_28);
			lv_obj_set_pos(v.kopf_rechts, rx - w, (KOPF_H - styr_klein_28.line_height) / 2);
			sichtbar_setzen(v.kopf_rechts, true);
			rx -= w + 24;
		} else {
			sichtbar_setzen(v.kopf_rechts, false);
		}
	} else {
		sichtbar_setzen(v.kopf_rechts, false);
	}
	rx = entdecken_kopf_gewicht(s, rx);
	if (r) {
		int32_t tb = rx - RAND - 12;
		if (tb < 240) tb = 240;
		kopf_titel_setzen(v.kopf_titel, r->titel, tb);
	}

	if (!r || v.entdecken_modus < 2) return;

	if (v.entdecken_modus == 3) {
		if (v.bild && bild_dsc) lv_image_set_src(v.bild, bild_dsc);
		char meta[48];
		rezept_meta_text(meta, sizeof(meta), r->minuten, r->portionen, "  " MITTELPUNKT "  ");
		text_setzen(v.zusatz, meta);
		sichtbar_setzen(v.zusatz, meta[0] != '\0');
	}

	int sichtbar = v.entdecken_modus == 3 ? 5 : 10;
	int32_t zeile_b = v.entdecken_modus == 3 ? 412 : 348;
	for (int i = 0; i < sichtbar; i++) {
		int idx = s->entdecken_zutat_ab + i;
		if (idx < r->anzahl_zutaten) {
			const char *menge = r->zutaten[idx].menge;
			int32_t mw = menge[0] ? textbreite(menge, &styr_klein_28) + 16 : 0;
			int32_t nw = zeile_b - mw;
			if (nw < 120) nw = 120;
			lv_obj_set_width(v.zeilen[i].name, nw);
			text_setzen(v.zeilen[i].name, r->zutaten[idx].name);
			text_setzen(v.zeilen[i].wert, menge);
			sichtbar_setzen(v.zeilen[i].zeile, true);
		} else {
			sichtbar_setzen(v.zeilen[i].zeile, false);
		}
	}
	scroll_leiste_setzen(s->entdecken_zutat_ab, sichtbar, r->anzahl_zutaten);

	if (v.knopf) {
		knopf_aktiv(v.knopf, s->verbunden && !s->entdecken_kochen_gesendet);
		knopf_text_setzen(v.knopf, s->entdecken_kochen_gesendet ? "Startet..." : "Kochen");
		knopf_fokus(v.knopf, s->fokus_knopf == 0 && s->verbunden, true);
	}
	if (v.drittknopf) knopf_fokus(v.drittknopf, s->fokus_knopf == 1 || (s->fokus_knopf == 0 && !s->verbunden), false);
	if (v.nebenknopf) knopf_fokus(v.nebenknopf, s->fokus_knopf == (v.entdecken_hat_schritte ? 2 : 1), false);
}

static void entdecken_schritt_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.mit_bild = si->bild && bild_dsc;
	v.entdecken_schritt_nr = -1;
	const char *titel = si->entdecken_rezept ? si->entdecken_rezept->titel : "Schritte";
	v.kopf_titel = kopf_titel(s, titel, 400, true);
	v.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");
	v.kopf_timer = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
	v.kopf_gewicht = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
	lv_obj_set_ext_click_area(v.kopf_gewicht, 18);
	antippbar(v.kopf_gewicht, EINGABE_WIEGEN, 0);

	int32_t tx = RAND, tb = INHALT_B;
	if (v.mit_bild) {
		lv_obj_t *rahmen = flaeche_neu(s, RAND, 108, BILD_B, BILD_H, FARBE_GRUND, KNOPF_R);
		lv_obj_set_style_clip_corner(rahmen, true, 0);
		v.bild = lv_image_create(rahmen);
		lv_image_set_src(v.bild, bild_dsc);
		lv_obj_set_size(v.bild, BILD_B, BILD_H);
		lv_image_set_inner_align(v.bild, LV_IMAGE_ALIGN_COVER);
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
	v.text_box = box;

	v.text = text_neu(box, &styr_text_36, FARBE_TEXT, "");
	lv_label_set_long_mode(v.text, LV_LABEL_LONG_MODE_WRAP);
	lv_obj_set_style_text_line_space(v.text, 8, 0);
	lv_obj_set_width(v.text, tb - 14);
	lv_obj_set_pos(v.text, 0, 2);

	/* Fußzeile exakt 736 px: Rezept (176) + < (84) + > (84) + Wiegen (148) + Kochen (180) */
	v.nebenknopf = knopf_sekundaer(s, LV_SYMBOL_LEFT "  Rezept", 176, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	lv_obj_set_width(v.nebenknopf, 176);
	lv_obj_set_pos(v.nebenknopf, RAND, FUSS_Y);

	v.drittknopf = knopf_sekundaer(s, LV_SYMBOL_LEFT, 84, FARBE_TEXT, EINGABE_ZURUECK, 0);
	lv_obj_set_width(v.drittknopf, 84);
	lv_obj_set_pos(v.drittknopf, RAND + 176 + KNOPF_ABSTAND, FUSS_Y);

	v.viertknopf = knopf_sekundaer(s, LV_SYMBOL_RIGHT, 84, FARBE_TEXT, EINGABE_WEITER, 0);
	lv_obj_set_width(v.viertknopf, 84);
	lv_obj_set_pos(v.viertknopf, RAND + 176 + KNOPF_ABSTAND + 84 + KNOPF_ABSTAND, FUSS_Y);

	v.fuenftknopf = knopf_sekundaer(s, "Wiegen", 148, FARBE_ZWEIT, EINGABE_WIEGEN, 0);
	lv_obj_set_width(v.fuenftknopf, 148);
	lv_obj_set_pos(v.fuenftknopf, RAND + 176 + KNOPF_ABSTAND + 84 + KNOPF_ABSTAND + 84 + KNOPF_ABSTAND, FUSS_Y);

	v.knopf = knopf_primaer(s, "Kochen", 180, EINGABE_KOCHEN_STARTEN, 0);
	lv_obj_set_width(v.knopf, 180);
	lv_obj_set_pos(v.knopf, BREITE - RAND - 180, FUSS_Y);
}

static void entdecken_schritt_zeigen(const sicht_t *s)
{
	const entdecken_rezept_t *r = s->entdecken_rezept;
	if (!r || s->entdecken_schritt < 1 || s->entdecken_schritt > r->anzahl_schritte) return;
	const entdecken_schritt_t *st = &r->schritte[s->entdecken_schritt - 1];

	int32_t rx = BREITE - RAND;
	char idx[20];
	snprintf(idx, sizeof(idx), "%d / %d", s->entdecken_schritt, r->anzahl_schritte);
	text_setzen(v.kopf_rechts, idx);
	int32_t wi = textbreite(idx, &styr_aktion_34);
	lv_obj_set_pos(v.kopf_rechts, rx - wi, (KOPF_H - styr_aktion_34.line_height) / 2);
	rx -= wi + 24;

	if (st->minuten > 0) {
		char m[24];
		snprintf(m, sizeof(m), LV_SYMBOL_BELL " %d Min.", st->minuten);
		text_setzen(v.kopf_timer, m);
		int32_t wm = textbreite(m, &styr_aktion_34);
		lv_obj_set_pos(v.kopf_timer, rx - wm, (KOPF_H - styr_aktion_34.line_height) / 2);
		sichtbar_setzen(v.kopf_timer, true);
		rx -= wm + 24;
	} else {
		sichtbar_setzen(v.kopf_timer, false);
	}

	rx = entdecken_kopf_gewicht(s, rx);
	int32_t tb = rx - RAND - 12;
	if (tb < 200) tb = 200;
	kopf_titel_setzen(v.kopf_titel, r->titel, tb);

	if (v.bild && bild_dsc) lv_image_set_src(v.bild, bild_dsc);
	if (v.entdecken_schritt_nr != s->entdecken_schritt) {
		v.entdecken_schritt_nr = s->entdecken_schritt;
		text_setzen(v.text, st->text);
		if (v.text_box) lv_obj_scroll_to_y(v.text_box, 0, LV_ANIM_OFF);
	}
	knopf_aktiv(v.viertknopf, s->entdecken_schritt < r->anzahl_schritte);
	knopf_aktiv(v.knopf, s->verbunden && !s->entdecken_kochen_gesendet);
	knopf_text_setzen(v.knopf, s->entdecken_kochen_gesendet ? "Startet..." : "Kochen");
}

/* --- 18. Kochen beenden (Rückfrage) -------------------------------------- */

static void kochen_beenden_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	v.kopf_titel = kopf_titel(s, "Kochen beenden?", 640, true);
	v.text = text_neu(s, &styr_titel_48, FARBE_TEXT, "");
	lv_label_set_long_mode(v.text, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_size(v.text, INHALT_B, styr_titel_48.line_height);
	lv_obj_set_pos(v.text, RAND, 150);

	lv_obj_t *hinw = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Die Kochsitzung wird in Styr beendet.");
	lv_obj_set_pos(hinw, RAND, 226);

	v.nebenknopf = knopf_primaer(s, "Weiterkochen", 268, EINGABE_SCHLIESSEN, 0);
	lv_obj_set_pos(v.nebenknopf, RAND, FUSS_Y);
	v.knopf = knopf_sekundaer(s, "Beenden", 220, FARBE_WARNUNG, EINGABE_WEITER, 0);
	lv_obj_set_pos(v.knopf, BREITE - RAND - lv_obj_get_style_width(v.knopf, 0), FUSS_Y);
}

static void kochen_beenden_zeigen(const sicht_t *s)
{
	text_setzen(v.text, s->rezept_titel && s->rezept_titel[0] ? s->rezept_titel : "Aktives Rezept");
	knopf_fokus(v.nebenknopf, s->fokus_knopf == 0, true);
	knopf_fokus(v.knopf, s->fokus_knopf == 1, false);
}

/* --- 19. Ton und Lautstärke ---------------------------------------------- */

static void ton_seite_bauen(lv_obj_t *s, const sicht_t *si)
{
	v.wert_modus = si->wert_aendern;
	if (v.wert_modus) {
		v.kopf_titel = kopf_titel(s, "Lautst\xC3\xA4rke", 380, true);
		v.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Probeton beim Verstellen");
		lv_obj_set_pos(v.kopf_rechts, BREITE - RAND - textbreite("Probeton beim Verstellen", &styr_klein_28),
		               (KOPF_H - styr_klein_28.line_height) / 2);

		v.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
		v.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "%");

		lv_obj_t *m = knopf_sekundaer(s, MINUS, 120, FARBE_TEXT, EINGABE_WERT_SCHRITT, -1);
		lv_obj_set_size(m, 120, 80);
		lv_obj_set_pos(m, RAND, 266);
		lv_obj_t *p = knopf_sekundaer(s, "+", 120, FARBE_TEXT, EINGABE_WERT_SCHRITT, 1);
		lv_obj_set_size(p, 120, 80);
		lv_obj_set_pos(p, BREITE - RAND - 120, 266);
		balken_bauen(s, &v.balken, RAND + 144, 298, INHALT_B - 288, 16, false);

		fuss_primaer(s, "Fertig", 220, EINGABE_WEITER, 0);
		return;
	}

	v.kopf_titel = kopf_titel(s, "Ton und Lautst\xC3\xA4rke", 520, true);
	for (int i = 0; i < 4; i++) {
		zeile_bauen(s, &v.zeilen[i], RAND, INHALT_Y + 1 + i * ZEILE_H, INHALT_B, i == 0, EINGABE_ZEILE, i);
	}
	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Zur\xC3\xBC" "ck", 188, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, "Fertig", 220, EINGABE_SCHLIESSEN, 0);
}

static void ton_seite_zeigen(const sicht_t *s)
{
	if (v.wert_modus) {
		char z[16];
		snprintf(z, sizeof(z), "%u", (unsigned)s->einst->lautstaerke);
		zahl_einheit_mittig(v.zahl, v.einheit, z, "%", BREITE / 2, 224);
		balken_setzen(&v.balken, (float)s->einst->lautstaerke / 100.0f, false);
		return;
	}

	static const char *const NAMEN[4] = {
		"Lautst\xC3\xA4rke",
		"R\xC3\xBC" "ckmeldungen",
		"Timerton",
		"Stummschaltung",
	};
	char werte[4][32];
	snprintf(werte[0], sizeof(werte[0]), "%u %%", (unsigned)s->einst->lautstaerke);
	snprintf(werte[1], sizeof(werte[1]), "%s", s->einst->ton_rueckmeldung ? "Ein" : "Aus");
	snprintf(werte[2], sizeof(werte[2]), "%s", s->einst->ton_timer ? "Ein" : "Aus");
	snprintf(werte[3], sizeof(werte[3]), "%s", s->einst->ton_stumm ? "Aktiv" : "Aus");

	for (int i = 0; i < 4; i++) {
		text_setzen(v.zeilen[i].name, NAMEN[i]);
		text_setzen(v.zeilen[i].wert, werte[i]);
		bool fok = (s->auswahl == i);
		bool betont = (i == 1 && s->einst->ton_rueckmeldung) || (i == 2 && s->einst->ton_timer);
		uint32_t wf = (i == 3 && s->einst->ton_stumm) ? FARBE_WARNUNG
		              : (fok || betont)               ? FARBE_AKZENT
		                                              : FARBE_ZWEIT;
		zeile_fokus(&v.zeilen[i], fok, wf);
	}
}

/* --- 20. Timeralarm (Vollbild, Tipp irgendwo oder Knopf stellt ab) ------- */

static void timer_alarm_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	/* Tipp überall auf dem Bildschirm bestätigt den Alarm. */
	lv_obj_t *zone = flaeche_neu(s, 0, 0, BREITE, HOEHE, FARBE_GRUND, 0);
	lv_obj_set_style_bg_opa(zone, LV_OPA_TRANSP, 0);
	antippbar(zone, EINGABE_WEITER, 0);

	v.kopf_timer = text_neu(s, &styr_aktion_34, FARBE_WARNUNG, LV_SYMBOL_BELL);
	lv_obj_set_clickable(v.kopf_timer, false);

	v.kopf_titel = text_neu(s, &styr_titel_48, FARBE_TEXT, "");
	lv_label_set_long_mode(v.kopf_titel, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_align(v.kopf_titel, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_size(v.kopf_titel, INHALT_B, styr_titel_48.line_height);
	lv_obj_set_pos(v.kopf_titel, RAND, 106);
	lv_obj_set_clickable(v.kopf_titel, false);

	v.zahl = text_neu(s, &styr_zahl_112, FARBE_WARNUNG, "0:00");
	mittig(v.zahl, BREITE / 2, 278);
	lv_obj_set_clickable(v.zahl, false);

	v.zusatz = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
	lv_obj_set_clickable(v.zusatz, false);

	v.knopf = knopf_primaer(s, "Abstellen", 280, EINGABE_WEITER, 0);
	lv_obj_set_pos(v.knopf, (BREITE - lv_obj_get_style_width(v.knopf, 0)) / 2, FUSS_Y);
}

static void timer_alarm_zeigen(const sicht_t *s)
{
	const char *name = (s->timer_alarm_name && s->timer_alarm_name[0]) ? s->timer_alarm_name : "K\xC3\xBC" "chentimer";
	text_setzen(v.kopf_titel, name);

	bool leise = s->stumm || !s->einst->ton_timer;
	text_setzen(v.kopf_timer, leise ? LV_SYMBOL_MUTE "  " LV_SYMBOL_BELL : LV_SYMBOL_BELL);
	mittig(v.kopf_timer, BREITE / 2, 82);

	text_setzen(v.zusatz, leise ? "Zeit um  " MITTELPUNKT "  Stumm" : "Zeit um");
	mittig(v.zusatz, BREITE / 2, 344);
}

/* --- Seitenverteilung ---------------------------------------------------- */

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
	[SEITE_ZERTIFIKAT] = {zertifikat_bauen, zertifikat_zeigen},
	[SEITE_ZERTIFIKAT_FEHLER] = {zertifikat_fehler_bauen, zertifikat_zeigen},
	[SEITE_ABGLEICH_LEER] = {abgleich_leer_bauen, abgleich_leer_zeigen},
	[SEITE_ABGLEICH_GEWICHT] = {abgleich_gewicht_bauen, abgleich_gewicht_zeigen},
	[SEITE_ABGLEICH_FERTIG] = {abgleich_fertig_bauen, NULL},
	[SEITE_AKTUALISIEREN] = {ota_bauen, ota_zeigen},
	[SEITE_LADEN] = {laden_bauen, laden_zeigen},
	[SEITE_AKKU_LEER] = {akku_leer_bauen, NULL},
	[SEITE_WERKZEUGE] = {werkzeuge_bauen, werkzeuge_zeigen},
	[SEITE_ZIEL_STELLEN] = {ziel_stellen_bauen, ziel_stellen_zeigen},
	[SEITE_ZUWIEGEN] = {zuwiegen_bauen, zuwiegen_zeigen},
	[SEITE_TIMER] = {timer_seite_bauen, timer_seite_zeigen},
	[SEITE_STUECK] = {stueck_bauen, stueck_zeigen},
	[SEITE_BAECKER] = {baecker_bauen, baecker_zeigen},
	[SEITE_KUERZEL] = {kuerzel_bauen, kuerzel_zeigen},
	[SEITE_ENTDECKEN_LISTE] = {entdecken_liste_bauen, entdecken_liste_zeigen},
	[SEITE_ENTDECKEN_REZEPT] = {entdecken_rezept_bauen, entdecken_rezept_zeigen},
	[SEITE_ENTDECKEN_SCHRITT] = {entdecken_schritt_bauen, entdecken_schritt_zeigen},
	[SEITE_KOCHEN_BEENDEN] = {kochen_beenden_bauen, kochen_beenden_zeigen},
	[SEITE_TON] = {ton_seite_bauen, ton_seite_zeigen},
	[SEITE_TIMER_ALARM] = {timer_alarm_bauen, timer_alarm_zeigen},
};

void oberflaeche_start(oberflaeche_ereignis_fn fn, void *ctx)
{
	stil_ziel(fn, ctx);
	doppel_timer_weg();
	memset(&v, 0, sizeof(v));
}

void oberflaeche_bild(const lv_image_dsc_t *bild)
{
	bild_dsc = bild;
	if (v.seite == SEITE_KOCHEN_TEXT || v.seite == SEITE_ENTDECKEN_LISTE || v.seite == SEITE_ENTDECKEN_REZEPT ||
	    v.seite == SEITE_ENTDECKEN_SCHRITT)
		v.gebaut = false;
}

void oberflaeche_ueberblenden(bool an)
{
	ueberblenden = an;
}

static bool neu_bauen(const sicht_t *s)
{
	if (!v.gebaut || s->seite != v.seite) return true;
	if (s->seite == SEITE_WIEGEN &&
	    (v.mit_ziel_frei != (s->ziel_frei_g > 0) || v.mit_stueck != s->stueck_aktiv || v.mit_baecker != s->baecker_aktiv))
		return true;
	if (s->seite == SEITE_KOCHEN_TEXT && v.mit_bild != (s->bild && bild_dsc)) return true;
	if (s->seite == SEITE_WLAN && s->anzahl_netze != v.anzahl_netze) return true;
	if (s->seite == SEITE_EINSTELLUNGEN &&
	    ((s->ota_angebot != NULL) != v.mit_angebot || s->wert_aendern != v.wert_modus))
		return true;
	if (s->seite == SEITE_KUERZEL && s->wert_aendern != v.wert_modus) return true;
	if (s->seite == SEITE_TON && s->wert_aendern != v.wert_modus) return true;
	if (s->seite == SEITE_TIMER && s->timer_laeuft != v.mit_timer_laeuft) return true;
	if (s->seite == SEITE_WERKZEUGE && s->kochen_aktiv != v.mit_kochen_skala) return true;
	if (s->seite == SEITE_ENTDECKEN_LISTE && entdecken_liste_modus(s) != v.entdecken_modus) return true;
	if (s->seite == SEITE_ENTDECKEN_REZEPT &&
	    (entdecken_rezept_modus(s) != v.entdecken_modus || (s->entdecken_schritte > 0) != v.entdecken_hat_schritte))
		return true;
	if (s->seite == SEITE_ENTDECKEN_SCHRITT && v.mit_bild != (s->bild && bild_dsc)) return true;
	return false;
}

void oberflaeche_zeigen(const sicht_t *s)
{
	if (s->seite >= SEITE_ANZAHL || !SEITEN[s->seite].bauen) return;
	if (neu_bauen(s)) {
		lv_obj_t *alt = lv_screen_active();
		int vorher_erste = (s->seite == v.seite) ? v.liste_erste : 0;
		doppel_timer_weg();
		memset(&v, 0, sizeof(v));
		v.liste_erste = vorher_erste;
		lv_obj_t *scr = seite_neu();
		lv_obj_add_event_cb(scr, beruehrt, LV_EVENT_PRESSED, NULL);
		lv_obj_add_event_cb(scr, seite_geloescht, LV_EVENT_DELETE, NULL);
		gesten_aktivieren(scr);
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
