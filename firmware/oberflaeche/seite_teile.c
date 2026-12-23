/*
 * Teile, die mehrere Seiten teilen: Meldung, Timer im Kopf, die Liste mit
 * drei Zeilen, die Seite mit einem Wert, der Kopf von Entdecken und ein
 * Hinweis im Inhalt.
 */
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

const char *meldung_text(const sicht_t *s)
{
	switch (s->meldung) {
	case MELDUNG_STYR_ANTWORTET_NICHT: return "Styr antwortet nicht";
	case MELDUNG_NICHT_GEKOPPELT: return "Nicht mehr gekoppelt";
	case MELDUNG_ZERTIFIKAT: return zertifikat_titel(s->zertifikat);
	default: return "";
	}
}

uint32_t timer_text(const sicht_t *s, char *aus, size_t n)
{
	char t[16];
	zeit_text(t, sizeof(t), s->timer_rest_ms);
	snprintf(aus, n, LV_SYMBOL_BELL " %s", s->timer_abgelaufen ? "Fertig" : t);
	return s->timer_abgelaufen ? FARBE_WARNUNG : s->timer_laeuft ? FARBE_AKZENT : FARBE_DRITT;
}

void ziel_lage_zeigen(int lage)
{
	if (ansicht.gebaut && lage == 0 && ansicht.ziel_lage != 0) z_fuellung_puls(ansicht.fuellung);
	ansicht.ziel_lage = lage;
}

/* --- Hinweis im Kopf --------------------------------------------------------- */

void hinweis_kopf_bauen(lv_obj_t *s)
{
	ansicht.hinweis = text_neu(s, &styr_text_36, FARBE_WARNUNG, "");
	lv_label_set_long_mode(ansicht.hinweis, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_pos(ansicht.hinweis, Z_RAND, 8);
	lv_obj_set_size(ansicht.hinweis, Z_INHALT_B, 2 * styr_text_36.line_height + 4);
	lv_obj_set_clickable(ansicht.hinweis, false);
	lv_obj_set_hidden(ansicht.hinweis, true);
}

bool hinweis_kopf_zeigen(const sicht_t *s)
{
	bool da = s->hinweis && s->hinweis[0];
	if (da) {
		const lv_font_t *f = textbreite(s->hinweis, &styr_zeile_44_fett) <= Z_INHALT_B ? &styr_zeile_44_fett : &styr_text_36;
		bool eine = textbreite(s->hinweis, f) <= Z_INHALT_B;
		schrift_setzen(ansicht.hinweis, f);
		/* Eine Zeile steht auf der Grundlinie des Titels. */
		int32_t oben = eine ? Z_KOPF_GRUNDLINIE - (f->line_height - f->base_line) - 8 : 0;
		if (lv_obj_get_style_pad_top(ansicht.hinweis, 0) != oben) lv_obj_set_style_pad_top(ansicht.hinweis, oben, 0);
		text_setzen(ansicht.hinweis, s->hinweis);
	}
	/* Nur beim Wechsel: Welche Teile des Kopfs sonst zu sehen sind,
	 * entscheidet die Seite. */
	if (lv_obj_is_hidden(ansicht.hinweis) == !da) return da;
	sichtbar_setzen(ansicht.hinweis, da);
	lv_obj_t *kopf[] = {ansicht.kopf_titel, ansicht.kopf_rechts, ansicht.kopf_gewicht, ansicht.kopf_menue, ansicht.kopf_pfeil, ansicht.meldung};
	for (size_t i = 0; i < sizeof(kopf) / sizeof(kopf[0]); i++) sichtbar_setzen(kopf[i], !da);
	if (da) sichtbar_setzen(ansicht.kopf_strich, false);
	return da;
}

/* --- Liste ------------------------------------------------------------------ */

#define LEISTE_X (BREITE - 8)
#define LEISTE_Y Z_ZEILE_Y
#define LEISTE_H (Z_ZEILEN * Z_ZEILE_H)

static void zeile_getippt(lv_event_t *ev)
{
	if (gesten_war_wischen()) return;
	int k = ansicht.liste_erste + (int)(intptr_t)lv_event_get_user_data(ev);
	if (k < ansicht.liste_n) stil_ereignis(EINGABE_ZEILE, k, NULL);
}

void zeile_tippbar(z_zeile_t *z, int i)
{
	lv_obj_set_clickable(z->zeile, true);
	lv_obj_add_event_cb(z->zeile, zeile_getippt, LV_EVENT_CLICKED, (void *)(intptr_t)i);
}

void daumen_zeigen(int32_t oben, int32_t hoehe, int erste, int sichtbar, int n)
{
	sichtbar_setzen(ansicht.scroll_daumen, n > sichtbar);
	if (n <= sichtbar) return;
	int32_t h = hoehe * sichtbar / n;
	int32_t y = oben + (hoehe - h) * erste / (n - sichtbar);
	if (lv_obj_get_style_height(ansicht.scroll_daumen, 0) != h) lv_obj_set_height(ansicht.scroll_daumen, h);
	if (lv_obj_get_style_y(ansicht.scroll_daumen, 0) != y) lv_obj_set_y(ansicht.scroll_daumen, y);
}

void liste_bauen(lv_obj_t *s, const char *titel)
{
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	z_titel_setzen(ansicht.kopf_titel, titel);
	for (int i = 0; i < Z_ZEILEN; i++) {
		z_zeile_bauen(s, &ansicht.z_zeilen[i], Z_ZEILE_Y + i * Z_ZEILE_H, EINGABE_BERUEHRT, 0);
		zeile_tippbar(&ansicht.z_zeilen[i], i);
	}
	ansicht.scroll_daumen = flaeche_neu(s, LEISTE_X, LEISTE_Y, 4, 0, FARBE_GRIFF, 2);
	lv_obj_set_clickable(ansicht.scroll_daumen, false);
}

int liste_fenster(int auswahl, int n)
{
	ansicht.liste_n = n;
	int erste = ansicht.liste_erste;
	if (auswahl >= n) auswahl = n - 1;
	if (auswahl < 0) auswahl = 0;
	if (auswahl < erste) erste = auswahl;
	if (auswahl >= erste + Z_ZEILEN) erste = auswahl - Z_ZEILEN + 1;
	if (erste > n - Z_ZEILEN) erste = n - Z_ZEILEN;
	if (erste < 0) erste = 0;
	ansicht.liste_erste = erste;
	daumen_zeigen(LEISTE_Y, LEISTE_H, erste, Z_ZEILEN, n);
	return erste;
}

/* --- Seite mit einem Wert ------------------------------------------------------- */

#define W_ABBRECHEN_B 176
#define W_MINUS_X 232
#define W_PLUS_X 344
#define W_SCHRITT_B 96

void wert_rahmen_bauen(lv_obj_t *s, const char *titel, const char *aus_text, const char *knopf,
                       const char *knopf_laengster)
{
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	z_titel_setzen(ansicht.kopf_titel, titel);
	if (aus_text)
		ansicht.drittknopf = z_aktion(s, aus_text, Z_KOPF_RECHTS_X, Z_RECHTS - Z_KOPF_RECHTS_X, Z_KOPF_MITTE, true,
		                              EINGABE_ZURUECKSETZEN, 0);
	ansicht.nebenknopf = z_aktion(s, "Abbrechen", Z_RAND, W_ABBRECHEN_B, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	ansicht.knopf = z_knopf(s, knopf, knopf_laengster, EINGABE_WEITER, 0);
}

void wert_seite_bauen(lv_obj_t *s, const char *titel, const char *aus_text, const char *knopf,
                      const char *knopf_laengster)
{
	wert_rahmen_bauen(s, titel, aus_text, knopf, knopf_laengster);
	ansicht.status_links =
		z_text(s, &styr_aktion_34, FARBE_DRITT, Z_RAND, Z_INHALT_B, Z_STATUS_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
	if (!ansicht.gross) ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
	ansicht.fuss_links = z_aktion(s, MINUS, W_MINUS_X, W_SCHRITT_B, Z_FUSS_MITTE, false, EINGABE_MINUS, 0);
	ansicht.fuss_mitte = z_aktion(s, "+", W_PLUS_X, W_SCHRITT_B, Z_FUSS_MITTE, false, EINGABE_PLUS, 0);
	z_aktion_schrift(ansicht.fuss_links, &styr_zeile_44_fett);
	z_aktion_schrift(ansicht.fuss_mitte, &styr_zeile_44_fett);
}

void wert_seite_zeigen(const sicht_t *s, bool zahl_da, bool aus_da)
{
	int f = s->fokus_knopf;
	if (!zahl_da && f == FOKUS_WERT_ZAHL) f = FOKUS_WERT_KNOPF;
	if (!aus_da && f == FOKUS_WERT_AUS) f = FOKUS_WERT_ABBRECHEN;
	z_zahl_fokus(ansicht.gross, f == FOKUS_WERT_ZAHL);
	if (ansicht.drittknopf) {
		z_aktion_zustand(ansicht.drittknopf, FARBE_ZWEIT, f == FOKUS_WERT_AUS);
		sichtbar_setzen(ansicht.drittknopf, aus_da);
	}
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, f == FOKUS_WERT_ABBRECHEN);
	/* Minus und Plus gehören zum Wert: hell, solange er den Fokus hat. */
	z_aktion_zustand(ansicht.fuss_links, f == FOKUS_WERT_ZAHL ? FARBE_AKZENT : FARBE_ZWEIT, false);
	z_aktion_zustand(ansicht.fuss_mitte, f == FOKUS_WERT_ZAHL ? FARBE_AKZENT : FARBE_ZWEIT, false);
	sichtbar_setzen(ansicht.fuss_links, zahl_da);
	sichtbar_setzen(ansicht.fuss_mitte, zahl_da);
	knopf_fokus(ansicht.knopf, f == FOKUS_WERT_KNOPF);
}

/* --- Kopf von Entdecken ------------------------------------------------------ */

#define E_GEWICHT_X 624
#define E_ZWEIT_B 152

void entdecken_kopf_bauen(lv_obj_t *s)
{
	ansicht.kopf_gewicht =
		z_aktion(s, "", E_GEWICHT_X, Z_RECHTS - E_GEWICHT_X, Z_KOPF_MITTE, true, EINGABE_WIEGEN, 0);
	z_aktion_farbe(ansicht.kopf_gewicht, FARBE_AKZENT);
	const lv_font_t *f = &styr_aktion_34;
	ansicht.meldung = z_text(s, f, FARBE_DRITT, Z_KOPF_RECHTS_X, E_ZWEIT_B, z_grundlinie_mittig(f, Z_KOPF_MITTE),
	                         LV_TEXT_ALIGN_RIGHT);
}

void entdecken_kopf_zeigen(const sicht_t *s, const char *zweit, uint32_t zweit_farbe)
{
	bool gewicht = s->bereit && (s->gramm >= 2 || s->gramm <= -2);
	if (gewicht) {
		char g[24], t[32];
		gramm_text(g, sizeof(g), s->gramm);
		snprintf(t, sizeof(t), "%s g", g);
		z_aktion_text(ansicht.kopf_gewicht, t);
	}
	sichtbar_setzen(ansicht.kopf_gewicht, gewicht);
	text_setzen(ansicht.meldung, zweit ? zweit : "");
	farbe_setzen(ansicht.meldung, zweit_farbe);
}

/* --- Hinweis im Inhalt ---------------------------------------------------------- */

#define H_ZEILE_GRUNDLINIE 184

void hinweis_bauen(lv_obj_t *s, const char *zeile, const char *erklaerung)
{
	lv_obj_t *a = z_text(s, &styr_zeile_44_fett, FARBE_TEXT, Z_RAND, Z_INHALT_B, H_ZEILE_GRUNDLINIE,
	                     LV_TEXT_ALIGN_LEFT);
	text_setzen(a, zeile);
	if (!erklaerung) return;
	const lv_font_t *f = &styr_text_36;
	lv_obj_t *b = text_neu(s, f, FARBE_ZWEIT, erklaerung);
	lv_label_set_long_mode(b, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_line_space(b, 8, 0);
	lv_obj_set_pos(b, Z_RAND, H_ZEILE_GRUNDLINIE + 24);
	lv_obj_set_size(b, Z_INHALT_B, 2 * f->line_height + 8);
	lv_obj_set_clickable(b, false);
}
