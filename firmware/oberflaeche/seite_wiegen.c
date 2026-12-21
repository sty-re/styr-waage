/*
 * Wiegen: die große Zahl, Ruhezustand und Live-Modi (Ziel, Stück,
 * Bäckerprozente, Zuwiegen, Halten), Kopf mit Timer und Meldung.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

/* --- 1. Wiegen (Ruhezustand & Live-Modi) --------------------------------- */

static void wiegen_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.mit_ziel_frei = si->ziel_frei_g > 0;
	ansicht.mit_stueck = si->stueck_aktiv;
	ansicht.mit_baecker = si->baecker_aktiv;

	/* Kopfzeile: links leise Statusmeldung oder aktiver Timer, rechts Akku + Zahnrad. */
	ansicht.meldung = text_neu(s, &styr_klein_28, FARBE_DRITT, "");
	lv_obj_set_pos(ansicht.meldung, RAND, 24);

	ansicht.kopf_timer = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
	lv_obj_set_pos(ansicht.kopf_timer, RAND, 20);
	lv_obj_set_ext_click_area(ansicht.kopf_timer, 20);
	antippbar(ansicht.kopf_timer, EINGABE_AKTION, AKTION_TIMER);

	/* Zahnrad mit großzügiger 76 x 76 px Trefffläche oben rechts. */
	lv_obj_t *z_flaeche = flaeche_neu(s, BREITE - RAND - 64, 8, 76, 76, FARBE_GRUND, KNOPF_R);
	lv_obj_set_style_bg_opa(z_flaeche, LV_OPA_TRANSP, 0);
	lv_obj_t *z = text_neu(z_flaeche, &styr_aktion_34, FARBE_DRITT, LV_SYMBOL_SETTINGS);
	lv_obj_align(z, LV_ALIGN_RIGHT_MID, -12, 0);
	antippbar(z_flaeche, EINGABE_EINSTELLUNGEN, 0);

	ansicht.akku = text_neu(s, &styr_aktion_34, FARBE_WARNUNG, LV_SYMBOL_BATTERY_1);
	lv_obj_set_pos(ansicht.akku, BREITE - RAND - 112, 22);

	ansicht.stumm_symbol = text_neu(s, &styr_aktion_34, FARBE_DRITT, LV_SYMBOL_MUTE);
	lv_obj_set_pos(ansicht.stumm_symbol, BREITE - RAND - 112, 22);
	lv_obj_set_ext_click_area(ansicht.stumm_symbol, 18);
	antippbar(ansicht.stumm_symbol, EINGABE_AKTION, AKTION_STUMM);

	/* Große Tipfläche auf die Zahl (Einfachtipp = Tara, Doppeltipp = Kürzel). */
	lv_obj_t *zahl_zone = flaeche_neu(s, 80, 96, BREITE - 160, 260, FARBE_GRUND, 0);
	lv_obj_set_style_bg_opa(zahl_zone, LV_OPA_TRANSP, 0);
	lv_obj_set_clickable(zahl_zone, true);
	lv_obj_add_event_cb(zahl_zone, zahl_getippt_wiegen, LV_EVENT_CLICKED, NULL);

	ansicht.zahl = text_neu(s, &styr_zahl_200, FARBE_TEXT, "");
	lv_obj_set_clickable(ansicht.zahl, false);
	ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	lv_obj_set_clickable(ansicht.einheit, false);

	if (ansicht.mit_ziel_frei) {
		balken_bauen(s, &ansicht.balken, RAND, 294, INHALT_B, 14, true);
		ansicht.ziel_soll = text_neu(s, &styr_klein_28, FARBE_ZWEIT, "");
		ansicht.ziel_rest = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");
		lv_obj_set_ext_click_area(ansicht.ziel_soll, 16);
		antippbar(ansicht.ziel_soll, EINGABE_AKTION, AKTION_ZIEL);
	}

	/* Ruhige Zusatzzeile unter dem Messwert (Tara, Gehalten, Milch, Stück, Bäcker%). */
	ansicht.zusatz = text_neu(s, ansicht.mit_baecker ? &styr_text_36 : &styr_klein_28, FARBE_AKZENT, "");
	ansicht.zusatz2 = text_neu(s, &styr_klein_28, FARBE_ZWEIT, "");
	lv_obj_set_ext_click_area(ansicht.zusatz2, 16);
	antippbar(ansicht.zusatz2, EINGABE_AKTION, AKTION_ZUWIEGEN);

	/* Einstieg "Entdecken" unten links: mit einem Griff erreichbar, auch für Kinder. */
	ansicht.drittknopf = knopf_sekundaer(s, LV_SYMBOL_IMAGE "  Entdecken", 216, FARBE_ZWEIT, EINGABE_ENTDECKEN, 0);
	lv_obj_set_pos(ansicht.drittknopf, RAND, FUSS_Y);

	/* "An Styr" unten rechts, nur sichtbar wenn verbunden und Last >= 1 g. */
	ansicht.nebenknopf = knopf_sekundaer(s, LV_SYMBOL_UPLOAD "  An Styr", 200, FARBE_AKZENT, EINGABE_ANBIETEN, 0);
	lv_obj_set_pos(ansicht.nebenknopf, BREITE - RAND - lv_obj_get_style_width(ansicht.nebenknopf, 0), FUSS_Y);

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
	int32_t basis = ansicht.mit_ziel_frei ? 256 : 300;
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

	sichtbar_setzen(ansicht.einheit, s->bereit);
	zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, e, BREITE / 2, basis);
	farbe_setzen(ansicht.zahl, zahl_farbe);

	/* Kopf links: Timer hat Vorrang vor leiser Meldung, außer bei Warnung. */
	const char *meld = meldung_text(s);
	bool zeig_timer = s->timer;
	if (zeig_timer) {
		char tm[28], ts[16];
		zeit_text(ts, sizeof(ts), s->timer_rest_ms);
		snprintf(tm, sizeof(tm), LV_SYMBOL_BELL " %s", s->timer_abgelaufen ? "0:00 Fertig" : ts);
		text_setzen(ansicht.kopf_timer, tm);
		farbe_setzen(ansicht.kopf_timer, s->timer_abgelaufen ? FARBE_WARNUNG
		                           : s->timer_laeuft   ? FARBE_AKZENT
		                                               : FARBE_DRITT);
	}
	sichtbar_setzen(ansicht.kopf_timer, zeig_timer);
	if (meld[0]) {
		text_setzen(ansicht.meldung, meld);
		farbe_setzen(ansicht.meldung, s->meldung == MELDUNG_ZERTIFIKAT ? FARBE_WARNUNG : FARBE_DRITT);
		lv_obj_set_pos(ansicht.meldung, zeig_timer ? RAND + textbreite(lv_label_get_text(ansicht.kopf_timer), &styr_aktion_34) + 28 : RAND, 25);
	}
	sichtbar_setzen(ansicht.meldung, meld[0] != '\0');
	bool akku_warn = s->akku <= 15 && !s->usb;
	sichtbar_setzen(ansicht.akku, akku_warn);
	if (ansicht.stumm_symbol) {
		lv_obj_set_pos(ansicht.stumm_symbol, BREITE - RAND - (akku_warn ? 168 : 112), 22);
		sichtbar_setzen(ansicht.stumm_symbol, s->stumm);
	}

	/* Freies Zielgewicht */
	if (ansicht.mit_ziel_frei && s->ziel_frei_g > 0) {
		float anteil = ablauf_anteil((float)s->gramm, (float)s->ziel_frei_g);
		int lage = ablauf_ziel_lage((float)s->gramm, (float)s->ziel_frei_g);
		balken_setzen(&ansicht.balken, anteil, lage > 0);
		char sb[32], rb[32];
		snprintf(sb, sizeof(sb), "Ziel %ld g", (long)s->ziel_frei_g);
		int32_t diff = s->gramm - s->ziel_frei_g;
		if (lage == 0) snprintf(rb, sizeof(rb), "Getroffen");
		else if (lage > 0) snprintf(rb, sizeof(rb), "+%ld g", (long)diff);
		else snprintf(rb, sizeof(rb), "noch %ld g", (long)-diff);
		text_setzen(ansicht.ziel_soll, sb);
		text_links(ansicht.ziel_soll, RAND, 356);
		text_setzen(ansicht.ziel_rest, rb);
		farbe_setzen(ansicht.ziel_rest, lage > 0 ? FARBE_WARNUNG : FARBE_AKZENT);
		text_rechts(ansicht.ziel_rest, BREITE - RAND, 356);
	}

	/* Zusatzzeile unter der Zahl */
	char sub[80] = "";
	uint32_t sub_farbe = FARBE_DRITT;
	if (s->bereit && !ansicht.mit_ziel_frei) {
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
	text_setzen(ansicht.zusatz, sub);
	farbe_setzen(ansicht.zusatz, sub_farbe);
	text_mittig(ansicht.zusatz, BREITE / 2, 356);
	sichtbar_setzen(ansicht.zusatz, sub[0] != '\0');

	/* Zuwiegen-Zeile, wenn aktiv und nicht durch Ziel verdeckt */
	if (s->zuwiegen_aktiv && !ansicht.mit_ziel_frei) {
		char zw[64];
		snprintf(zw, sizeof(zw), LV_SYMBOL_LIST "  %d Posten  " MITTELPUNKT "  Gesamt %ld g", s->zuwiegen_anzahl,
		         (long)s->zuwiegen_gesamt_g);
		text_setzen(ansicht.zusatz2, zw);
		text_mittig(ansicht.zusatz2, BREITE / 2, sub[0] ? 374 : 356);
		sichtbar_setzen(ansicht.zusatz2, true);
	} else {
		sichtbar_setzen(ansicht.zusatz2, false);
	}

	/* An Styr */
	bool zeig_anbieten = s->anbieten || s->angeboten;
	sichtbar_setzen(ansicht.nebenknopf, zeig_anbieten);
	if (zeig_anbieten) {
		knopf_text_setzen(ansicht.nebenknopf, s->angeboten ? LV_SYMBOL_OK "  Gesendet" : LV_SYMBOL_UPLOAD "  An Styr");
		lv_obj_set_style_text_color(ansicht.nebenknopf, lv_color_hex(s->angeboten ? FARBE_DRITT : FARBE_AKZENT), 0);
	}
}

static bool wiegen_neu(const sicht_t *s)
{
	return ansicht.mit_ziel_frei != (s->ziel_frei_g > 0) || ansicht.mit_stueck != s->stueck_aktiv ||
	       ansicht.mit_baecker != s->baecker_aktiv;
}

const seitenart_t seite_wiegen = {wiegen_bauen, wiegen_zeigen, wiegen_neu, false};
