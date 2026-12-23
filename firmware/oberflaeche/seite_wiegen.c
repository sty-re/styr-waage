/*
 * Wiegen: die große Zahl, sonst nur "Entdecken" (bei einer laufenden
 * Aufnahme "Aufnahme") und das Zahnrad. Jeder
 * Zustand (Timer, Tara, Halten, ohne Verbindung, Akku, stumm) hat seinen
 * festen Platz im Kopf, der von Anfang an frei bleibt. Unten links und in
 * der Mitte stehen Ziel, Zuwiegen, Bäckerprozente oder Stückzählen, rechts
 * "An Styr". Ein Ziel und Bäckerprozente füllen die Seite von unten.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

/* Plätze im Kopf, x von links, alle auf Z_KOPF_MITTE. */
#define K_ENTDECKEN_X Z_RAND
#define K_ENTDECKEN_B 176
#define K_TIMER_X 232
#define K_TIMER_B 168
#define K_TARA_X 408
#define K_TARA_B 72
#define K_HALTEN_X 488
#define K_SYMBOL_B 48
#define K_OFFLINE_X 536
#define K_AKKU_X 592
#define K_STUMM_X 648
#define K_ZAHNRAD_X 704
#define K_ZAHNRAD_B (Z_RECHTS - K_ZAHNRAD_X)

/* Plätze im Fuß */
#define F_LINKS_B 200
#define F_MITTE_X 256
#define F_MITTE_B 288
#define F_RECHTS_X 560
#define G_B 260

/* Ein Statussymbol im Kopf, nicht antippbar. */
static lv_obj_t *symbol(lv_obj_t *s, const char *sym, uint32_t farbe, int32_t x)
{
	const lv_font_t *f = &styr_aktion_34;
	lv_obj_t *l = z_text(s, f, farbe, x, K_SYMBOL_B, z_grundlinie_mittig(f, Z_KOPF_MITTE), LV_TEXT_ALIGN_CENTER);
	text_setzen(l, sym);
	return l;
}

/* Unten links: Ziel oder Zuwiegen öffnen, je nachdem, was läuft. */
static void links_getippt(lv_event_t *ev)
{
	(void)ev;
	if (gesten_war_wischen()) return;
	if (ansicht.mit_ziel_frei) stil_ereignis(EINGABE_AKTION, AKTION_ZIEL, NULL);
	else stil_ereignis(EINGABE_AKTION, AKTION_ZUWIEGEN, NULL);
}

static void wiegen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.fuellung = z_fuellung_bauen(s);

	/* Kopf */
	ansicht.entdecken = z_aktion(s, "Entdecken", K_ENTDECKEN_X, K_ENTDECKEN_B, Z_KOPF_MITTE, false, EINGABE_ENTDECKEN, 0);
	ansicht.kopf_timer = z_aktion(s, "", K_TIMER_X, K_TIMER_B, Z_KOPF_MITTE, false, EINGABE_AKTION, AKTION_TIMER);
	const lv_font_t *f34 = &styr_aktion_34;
	ansicht.tara = z_text(s, f34, FARBE_AKZENT, K_TARA_X, K_TARA_B, z_grundlinie_mittig(f34, Z_KOPF_MITTE),
	                      LV_TEXT_ALIGN_CENTER);
	text_setzen(ansicht.tara, "Tara");
	ansicht.gehalten = symbol(s, LV_SYMBOL_PAUSE, FARBE_AKZENT, K_HALTEN_X);
	ansicht.meldung = symbol(s, LV_SYMBOL_WIFI, FARBE_DRITT, K_OFFLINE_X);
	ansicht.akku = symbol(s, LV_SYMBOL_BATTERY_1, FARBE_WARNUNG, K_AKKU_X);
	ansicht.stumm_symbol =
		z_aktion(s, LV_SYMBOL_MUTE, K_STUMM_X, K_SYMBOL_B, Z_KOPF_MITTE, false, EINGABE_AKTION, AKTION_STUMM);
	ansicht.zahnrad =
		z_aktion(s, LV_SYMBOL_SETTINGS, K_ZAHNRAD_X, K_ZAHNRAD_B, Z_KOPF_MITTE, true, EINGABE_EINSTELLUNGEN, 0);
	z_aktion_farbe(ansicht.zahnrad, FARBE_DRITT);
	hinweis_kopf_bauen(s);

	/* Die Zahl: Tipp tariert, Doppeltipp ist das Kürzel. */
	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
	zahl_tippbar(ansicht.gross, true);

	/* Fuß */
	ansicht.fuss_links = z_aktion(s, "", Z_RAND, F_LINKS_B, Z_FUSS_MITTE, false, EINGABE_BERUEHRT, 0);
	lv_obj_add_event_cb(ansicht.fuss_links, links_getippt, LV_EVENT_CLICKED, NULL);
	const lv_font_t *f44 = &styr_zeile_44_fett;
	ansicht.fuss_mitte = z_text(s, f44, FARBE_AKZENT, F_MITTE_X, F_MITTE_B, z_grundlinie_mittig(f44, Z_FUSS_MITTE),
	                            LV_TEXT_ALIGN_CENTER);
	ansicht.fuss_rechts =
		z_aktion(s, "", F_RECHTS_X, Z_RECHTS - F_RECHTS_X, Z_FUSS_MITTE, true, EINGABE_ANBIETEN, 0);

	/* Griff unten mittig: öffnet die Werkzeuge (auch Wischen nach oben). */
	ansicht.griff = lv_obj_create(s);
	lv_obj_remove_style_all(ansicht.griff);
	lv_obj_set_pos(ansicht.griff, (BREITE - G_B) / 2, Z_GRIFF_Y);
	lv_obj_set_size(ansicht.griff, G_B, HOEHE - Z_GRIFF_Y);
	lv_obj_set_ext_click_area(ansicht.griff, 12);
	lv_obj_t *strich = flaeche_neu(ansicht.griff, (G_B - 56) / 2, 12, 56, 5, FARBE_GRIFF, 3);
	lv_obj_set_clickable(strich, false);
	antippbar(ansicht.griff, EINGABE_WERKZEUGE, 0);
}

static void wiegen_zeigen(const sicht_t *s)
{
	int f = s->fokus_knopf;
	char z[32] = "", e[16] = "";
	if (s->bereit) {
		if (s->stueck_aktiv) {
			snprintf(z, sizeof(z), "%ld", (long)s->stueck_anzahl);
			snprintf(e, sizeof(e), "Stk");
		} else {
			einheit_format(s->einheit, s->gramm, z, sizeof(z), e, sizeof(e));
		}
	}
	int lage = s->ziel_frei_g > 0 ? ablauf_ziel_lage((float)s->gramm, (float)s->ziel_frei_g) : -1;
	uint32_t zahl_farbe = s->halten                       ? FARBE_AKZENT
	                      : s->ziel_frei_g > 0 && lage == 0 ? FARBE_AKZENT
	                      : s->ziel_frei_g > 0 && lage > 0  ? FARBE_WARNUNG
	                                                        : FARBE_TEXT;
	z_zahl_setzen(ansicht.gross, z, e);
	z_zahl_farbe(ansicht.gross, zahl_farbe);
	z_zahl_fokus(ansicht.gross, f == FOKUS_WIEGEN_ZAHL);

	/* Kopf */
	bool hinweis = hinweis_kopf_zeigen(s);
	/* Läuft eine Aufnahme, führt derselbe Platz zu ihr zurück. */
	z_aktion_zeigen(ansicht.entdecken, s->auf.a ? "Aufnahme" : "Entdecken", s->auf.a ? FARBE_AKZENT : FARBE_ZWEIT,
	                f == FOKUS_WIEGEN_ENTDECKEN);
	if (s->timer) {
		char tm[28], ts[16];
		zeit_text(ts, sizeof(ts), s->timer_rest_ms);
		snprintf(tm, sizeof(tm), LV_SYMBOL_BELL " %s", s->timer_abgelaufen ? "Fertig" : ts);
		uint32_t tf = s->timer_abgelaufen ? FARBE_WARNUNG : s->timer_laeuft ? FARBE_AKZENT : FARBE_DRITT;
		z_aktion_zeigen(ansicht.kopf_timer, tm, tf, f == FOKUS_WIEGEN_TIMER);
	}
	sichtbar_setzen(ansicht.entdecken, !hinweis);
	sichtbar_setzen(ansicht.kopf_timer, s->timer && !hinweis);
	sichtbar_setzen(ansicht.tara, s->bereit && s->tara && !s->halten && !hinweis);
	sichtbar_setzen(ansicht.gehalten, s->halten && !hinweis);
	farbe_setzen(ansicht.meldung, s->meldung == MELDUNG_ZERTIFIKAT ? FARBE_WARNUNG : FARBE_DRITT);
	sichtbar_setzen(ansicht.meldung, s->meldung != MELDUNG_KEINE && !hinweis);
	sichtbar_setzen(ansicht.akku, s->akku <= 15 && !s->usb && !hinweis);
	z_aktion_zeigen(ansicht.stumm_symbol, LV_SYMBOL_MUTE, FARBE_DRITT, f == FOKUS_WIEGEN_STUMM);
	sichtbar_setzen(ansicht.stumm_symbol, s->stumm && !hinweis);
	sichtbar_setzen(ansicht.zahnrad, !hinweis);
	z_aktion_zeigen(ansicht.zahnrad, LV_SYMBOL_SETTINGS, FARBE_DRITT, f == FOKUS_WIEGEN_EINSTELLUNGEN);

	/* Fuß und Füllstand */
	char links[48] = "", mitte[48] = "";
	uint32_t mitte_farbe = FARBE_AKZENT;
	bool links_tippbar = false;
	float anteil = 0.0f;
	bool warnung = false;
	ansicht.mit_ziel_frei = s->ziel_frei_g > 0;
	if (s->ziel_frei_g > 0) {
		snprintf(links, sizeof(links), "Ziel %ld g", (long)s->ziel_frei_g);
		links_tippbar = true;
		int32_t diff = s->gramm - s->ziel_frei_g;
		if (lage == 0) snprintf(mitte, sizeof(mitte), "Getroffen");
		else if (lage > 0) snprintf(mitte, sizeof(mitte), "zu viel %ld g", (long)diff);
		else snprintf(mitte, sizeof(mitte), "noch %ld g", (long)-diff);
		mitte_farbe = lage > 0 ? FARBE_WARNUNG : FARBE_AKZENT;
		anteil = s->bereit ? ablauf_anteil((float)s->gramm, (float)s->ziel_frei_g) : 0.0f;
		warnung = lage > 0;
	} else if (s->zuwiegen_aktiv) {
		snprintf(links, sizeof(links), "%d Posten", s->zuwiegen_anzahl);
		snprintf(mitte, sizeof(mitte), "Gesamt %ld g", (long)s->zuwiegen_gesamt_g);
		mitte_farbe = FARBE_ZWEIT;
		links_tippbar = true;
	} else if (s->baecker_aktiv) {
		snprintf(links, sizeof(links), "Basis %ld g", (long)s->baecker_basis_g);
		int zehntel = (int)lroundf(s->baecker_prozent * 10.0f);
		if (zehntel < 0) zehntel = 0;
		snprintf(mitte, sizeof(mitte), "%d,%d %%", zehntel / 10, zehntel % 10);
		anteil = s->baecker_prozent / 100.0f;
	} else if (s->stueck_aktiv) {
		int zehntel = (int)(s->stueck_einzel_g * 10.0f + 0.5f);
		snprintf(links, sizeof(links), "je %d,%d g", zehntel / 10, zehntel % 10);
		snprintf(mitte, sizeof(mitte), "%ld g", (long)s->gramm);
		mitte_farbe = FARBE_ZWEIT;
	} else if (s->bereit) {
		snprintf(links, sizeof(links), "%s", einheit_zusatz(s->einheit));
	}
	z_fuellung_setzen(ansicht.fuellung, anteil, warnung);
	ziel_lage_zeigen(s->ziel_frei_g > 0 && s->bereit ? lage : -1);
	z_aktion_zeigen(ansicht.fuss_links, links, links_tippbar ? FARBE_ZWEIT : FARBE_DRITT, f == FOKUS_WIEGEN_LINKS);
	if (lv_obj_is_clickable(ansicht.fuss_links) != links_tippbar)
		lv_obj_set_clickable(ansicht.fuss_links, links_tippbar);
	text_setzen(ansicht.fuss_mitte, mitte);
	farbe_setzen(ansicht.fuss_mitte, mitte_farbe);

	bool styr = s->anbieten || s->angeboten;
	if (styr)
		z_aktion_zeigen(ansicht.fuss_rechts, s->angeboten ? LV_SYMBOL_OK " Gesendet" : "An Styr",
		                s->angeboten ? FARBE_DRITT : FARBE_ZWEIT, f == FOKUS_WIEGEN_STYR);
	sichtbar_setzen(ansicht.fuss_rechts, styr);
	bg_setzen(lv_obj_get_child(ansicht.griff, 0), f == FOKUS_WIEGEN_WERKZEUGE ? FARBE_AKZENT : FARBE_GRIFF);
}

const seitenart_t seite_wiegen = {wiegen_bauen, wiegen_zeigen, NULL, false};
