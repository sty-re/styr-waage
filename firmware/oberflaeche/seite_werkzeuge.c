/*
 * Werkzeugblatt und seine Funktionen: Zielgewicht, Zuwiegen,
 * Küchentimer, Stückzählen, Bäckerprozente.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

/* --- 6. Werkzeuge (8 Funktionen auf einer Seite, 2 Spalten x 4 Zeilen) --- */

static void werkzeuge_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.mit_kochen_skala = si->kochen_aktiv;
	ansicht.kopf_titel = kopf_titel(s, "Werkzeuge", 440, true);
	ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Drehen oder tippen");
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("Drehen oder tippen", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	int32_t spalte_b = 352;
	linie_neu(s, BREITE / 2, INHALT_Y + 8, 1, INHALT_H - 16);

	for (int i = 0; i < 8; i++) {
		int col = i / 4;
		int row = i % 4;
		int32_t x = col == 0 ? RAND : BREITE - RAND - spalte_b;
		int32_t y = INHALT_Y + 1 + row * ZEILE_H;
		zeile_bauen(s, &ansicht.zeilen[i], x, y, spalte_b, false, EINGABE_ZEILE, i);
		lv_obj_set_style_text_font(ansicht.zeilen[i].name, &styr_aktion_34, 0);
		lv_obj_set_pos(ansicht.zeilen[i].name, 12, (ZEILE_H - styr_aktion_34.line_height) / 2);
		lv_obj_set_size(ansicht.zeilen[i].name, i == 7 ? 296 : 248, styr_aktion_34.line_height);
		lv_obj_set_style_text_font(ansicht.zeilen[i].wert, &styr_klein_28, 0);
		lv_obj_align(ansicht.zeilen[i].wert, LV_ALIGN_RIGHT_MID, -6, 0);
	}

	fuss_sekundaer(s, LV_SYMBOL_CLOSE "  Schlie\xC3\x9F" "en", 210, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	if (ansicht.mit_kochen_skala) {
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
		text_setzen(ansicht.zeilen[i].name, NAMEN[i]);
		text_setzen(ansicht.zeilen[i].wert, werte[i]);
		bool fok = (s->auswahl == i);
		uint32_t wf = (i == 3 && s->timer_abgelaufen) ? FARBE_WARNUNG
		              : (aktiv[i] || fok)              ? FARBE_AKZENT
		                                               : FARBE_DRITT;
		zeile_fokus(&ansicht.zeilen[i], fok, wf);
	}
	if (ansicht.mit_kochen_skala && ansicht.knopf) {
		char sk[28];
		snprintf(sk, sizeof(sk), "Skalieren %d %%", s->koch_skalierung);
		knopf_text_setzen(ansicht.knopf, sk);
		knopf_fokus(ansicht.knopf, s->auswahl == 8, true);
	}
}

/* --- 7. Zielgewicht stellen ---------------------------------------------- */

static void ziel_stellen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = kopf_titel(s, "Zielgewicht", 440, true);
	ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Drehknopf oder tippen");
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("Drehknopf oder tippen", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");

	static const char *const SCHRITTE_T[4] = {MINUS "100", MINUS "10", "+10", "+100"};
	static const int SCHRITTE_W[4] = {-100, -10, 10, 100};
	for (int i = 0; i < 4; i++) {
		lv_obj_t *b = knopf_sekundaer(s, SCHRITTE_T[i], 172, FARBE_TEXT, EINGABE_WERT_SCHRITT, SCHRITTE_W[i]);
		lv_obj_set_width(b, 172);
		lv_obj_set_pos(b, RAND + i * (172 + 16), 270);
	}

	fuss_sekundaer(s, "Abbrechen", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	ansicht.drittknopf = knopf_sekundaer(s, "L\xC3\xB6schen", 168, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(ansicht.drittknopf, RAND + lv_obj_get_style_width(ansicht.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, "Setzen", 220, EINGABE_WEITER, 0);
}

static void ziel_stellen_zeigen(const sicht_t *s)
{
	char z[24];
	snprintf(z, sizeof(z), "%ld", (long)s->ziel_entwurf_g);
	zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, "g", BREITE / 2, 226);
	sichtbar_setzen(ansicht.drittknopf, s->ziel_frei_g > 0);
}

/* --- 8. Zuwiegen mit Zwischensummen -------------------------------------- */

static void zuwiegen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = kopf_titel(s, "Zuwiegen", 420, true);
	ansicht.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_AKZENT, "");

	/* Linke Hälfte: letzte 4 Posten als klare Zeilen. */
	for (int i = 0; i < 4; i++) {
		zeile_bauen(s, &ansicht.zeilen[i], RAND, INHALT_Y + 1 + i * ZEILE_H, 356, false, EINGABE_BERUEHRT, 0);
		lv_obj_set_size(ansicht.zeilen[i].name, 190, styr_text_36.line_height);
	}
	linie_neu(s, 412, INHALT_Y + 12, 1, INHALT_H - 24);

	/* Rechte Hälfte: aktuelles Gewicht auf der Waage. */
	lv_obj_t *hin = text_neu(s, &styr_klein_28, FARBE_DRITT, "Aktuelle Zutat");
	text_links(hin, 444, 152);
	ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	ansicht.zusatz = text_neu(s, &styr_klein_28, FARBE_ZWEIT, "");

	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Wiegen", 180, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	ansicht.drittknopf = knopf_sekundaer(s, LV_SYMBOL_TRASH "  Leeren", 180, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(ansicht.drittknopf, RAND + lv_obj_get_style_width(ansicht.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, LV_SYMBOL_PLUS "  Merken", 268, EINGABE_WEITER, 0);
}

static void zuwiegen_zeigen(const sicht_t *s)
{
	char ges[32];
	snprintf(ges, sizeof(ges), "Gesamt %ld g", (long)s->zuwiegen_gesamt_g);
	text_setzen(ansicht.kopf_rechts, ges);
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite(ges, &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	int n = s->zuwiegen_anzahl;
	int start = n > 4 ? n - 4 : 0;
	for (int i = 0; i < 4; i++) {
		int k = start + i;
		if (k < n && s->zuwiegen_posten) {
			char nbuf[24], wbuf[24];
			snprintf(nbuf, sizeof(nbuf), "Zutat %d", k + 1);
			snprintf(wbuf, sizeof(wbuf), "%ld g", (long)s->zuwiegen_posten[k]);
			text_setzen(ansicht.zeilen[i].name, nbuf);
			text_setzen(ansicht.zeilen[i].wert, wbuf);
			zeile_fokus(&ansicht.zeilen[i], false, FARBE_TEXT);
			sichtbar_setzen(ansicht.zeilen[i].zeile, true);
		} else if (i == 0 && n == 0) {
			text_setzen(ansicht.zeilen[0].name, "Noch leer");
			text_setzen(ansicht.zeilen[0].wert, "");
			zeile_fokus(&ansicht.zeilen[0], false, FARBE_DRITT);
			farbe_setzen(ansicht.zeilen[0].name, FARBE_DRITT);
			sichtbar_setzen(ansicht.zeilen[0].zeile, true);
		} else {
			sichtbar_setzen(ansicht.zeilen[i].zeile, false);
		}
	}

	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	zahl_einheit_links(ansicht.zahl, ansicht.einheit, z, "g", 444, 274);

	char info[48];
	snprintf(info, sizeof(info), "%d %s gespeichert", n, n == 1 ? "Zutat" : "Zutaten");
	text_setzen(ansicht.zusatz, info);
	text_links(ansicht.zusatz, 444, 336);

	knopf_text_setzen(ansicht.knopf, s->gramm > 0 ? LV_SYMBOL_PLUS "  Merken" : "Weiter");
	knopf_fokus(ansicht.knopf, s->fokus_knopf == 0, true);
	knopf_fokus(ansicht.drittknopf, s->fokus_knopf == 1, false);
	knopf_fokus(ansicht.nebenknopf, s->fokus_knopf == 2, false);
	sichtbar_setzen(ansicht.drittknopf, n > 0);
}

/* --- 9. Lokaler Küchentimer ---------------------------------------------- */

static void timer_seite_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.mit_timer_laeuft = si->timer_laeuft;
	ansicht.kopf_titel = kopf_titel(s, "K\xC3\xBC" "chentimer", 460, true);
	ansicht.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");

	ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");

	if (ansicht.mit_timer_laeuft) {
		balken_bauen(s, &ansicht.balken, RAND, 286, INHALT_B, 16, false);
		ansicht.zusatz = text_neu(s, &styr_klein_28, FARBE_DRITT, "L\xC3\xA4uft im Hintergrund beim Wiegen weiter");
		text_mittig(ansicht.zusatz, BREITE / 2, 346);
	} else {
		static const char *const PRESETS_T[5] = {"1 min", "3 min", "5 min", "10 min", "15 min"};
		static const int PRESETS_S[5] = {60, 180, 300, 600, 900};
		for (int i = 0; i < 5; i++) {
			lv_obj_t *b = knopf_sekundaer(s, PRESETS_T[i], 136, FARBE_TEXT, EINGABE_WERT_SCHRITT, PRESETS_S[i]);
			lv_obj_set_width(b, 136);
			lv_obj_set_pos(b, RAND + i * (136 + 14), 270);
			ansicht.wahl_knoepfe[i] = b;
		}
	}

	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Zur\xC3\xBC" "ck", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	ansicht.drittknopf = knopf_sekundaer(s, "L\xC3\xB6schen", 168, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(ansicht.drittknopf, RAND + lv_obj_get_style_width(ansicht.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, LV_SYMBOL_PLAY "  Start", 240, EINGABE_WEITER, 0);
}

static void timer_seite_zeigen(const sicht_t *s)
{
	const char *st = s->timer_abgelaufen ? "Fertig" : s->timer_laeuft ? "L\xC3\xA4uft" : "Bereit";
	text_setzen(ansicht.kopf_rechts, st);
	farbe_setzen(ansicht.kopf_rechts, s->timer_abgelaufen ? FARBE_WARNUNG : s->timer_laeuft ? FARBE_AKZENT : FARBE_DRITT);
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite(st, &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	char t[16];
	zeit_text(t, sizeof(t), s->timer_rest_ms);
	text_setzen(ansicht.zahl, t);
	farbe_setzen(ansicht.zahl, s->timer_abgelaufen ? FARBE_WARNUNG : s->timer_laeuft ? FARBE_AKZENT : FARBE_TEXT);
	text_mittig(ansicht.zahl, BREITE / 2, 224);

	if (ansicht.mit_timer_laeuft && s->timer_dauer_ms > 0) {
		float anteil = (float)s->timer_rest_ms / (float)s->timer_dauer_ms;
		balken_setzen(&ansicht.balken, anteil, false);
	}
	knopf_text_setzen(ansicht.knopf, s->timer_laeuft ? LV_SYMBOL_PAUSE "  Pause"
	                           : s->timer_abgelaufen ? LV_SYMBOL_REFRESH "  Neu"
	                                                 : LV_SYMBOL_PLAY "  Start");
	sichtbar_setzen(ansicht.drittknopf, s->timer_laeuft || s->timer_abgelaufen || s->timer_rest_ms != s->timer_dauer_ms);
}

/* --- 10. Stückzählen ----------------------------------------------------- */

static void stueck_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = kopf_titel(s, "St\xC3\xBC" "ckz\xC3\xA4hlen", 420, true);
	ansicht.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, "");

	lv_obj_t *hin = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Referenzmenge w\xC3\xA4hlen und auflegen");
	text_links(hin, RAND, 152);

	static const char *const REFS[4] = {"5 Stk", "10 Stk", "20 Stk", "50 Stk"};
	for (int i = 0; i < 4; i++) {
		lv_obj_t *b = knopf_sekundaer(s, REFS[i], 172, FARBE_TEXT, EINGABE_ZEILE, i);
		lv_obj_set_size(b, 172, 84);
		lv_obj_set_pos(b, RAND + i * (172 + 16), 192);
		ansicht.wahl_knoepfe[i] = b;
	}

	ansicht.zusatz = text_neu(s, &styr_text_36, FARBE_AKZENT, "");
	ansicht.fehler = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");

	fuss_sekundaer(s, "Abbrechen", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	ansicht.drittknopf = knopf_sekundaer(s, "Beenden", 168, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(ansicht.drittknopf, RAND + lv_obj_get_style_width(ansicht.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, "Einmessen", 240, EINGABE_WEITER, 0);
}

static void stueck_zeigen(const sicht_t *s)
{
	char auf[32];
	snprintf(auf, sizeof(auf), "Waage %ld g", (long)s->gramm);
	text_setzen(ansicht.kopf_rechts, auf);
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite(auf, &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	for (int i = 0; i < 4; i++) {
		bool gew = (i == s->stueck_ref_idx);
		knopf_fokus(ansicht.wahl_knoepfe[i], gew, false);
		lv_obj_set_style_text_color(ansicht.wahl_knoepfe[i], lv_color_hex(gew ? FARBE_AKZENT : FARBE_TEXT), 0);
	}

	int ref = STUECK_REFERENZEN[s->stueck_ref_idx >= 0 && s->stueck_ref_idx < 4 ? s->stueck_ref_idx : 1];
	if (s->fehler && s->fehler[0]) {
		sichtbar_setzen(ansicht.zusatz, false);
		text_setzen(ansicht.fehler, s->fehler);
		text_links(ansicht.fehler, RAND, 338);
		sichtbar_setzen(ansicht.fehler, true);
	} else if (s->gramm >= 1) {
		int zehntel = (int)lroundf(((float)s->gramm / (float)ref) * 10.0f);
		char pre[64];
		snprintf(pre, sizeof(pre), "%d St\xC3\xBC" "ck = %ld g  " MITTELPUNKT "  je %d,%d g", ref, (long)s->gramm,
		         zehntel / 10, zehntel % 10);
		text_setzen(ansicht.zusatz, pre);
		text_links(ansicht.zusatz, RAND, 338);
		sichtbar_setzen(ansicht.zusatz, true);
		sichtbar_setzen(ansicht.fehler, false);
	} else {
		sichtbar_setzen(ansicht.zusatz, false);
		sichtbar_setzen(ansicht.fehler, false);
	}
	sichtbar_setzen(ansicht.drittknopf, s->stueck_aktiv);
}

/* --- 11. Bäckerprozente -------------------------------------------------- */

static void baecker_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = kopf_titel(s, "B\xC3\xA4" "ckerprozente", 460, true);
	ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Basis = 100 %");
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("Basis = 100 %", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");

	static const char *const SCHRITTE_T[4] = {MINUS "100", MINUS "10", "+10", "+100"};
	static const int SCHRITTE_W[4] = {-100, -10, 10, 100};
	for (int i = 0; i < 4; i++) {
		lv_obj_t *b = knopf_sekundaer(s, SCHRITTE_T[i], 172, FARBE_TEXT, EINGABE_WERT_SCHRITT, SCHRITTE_W[i]);
		lv_obj_set_width(b, 172);
		lv_obj_set_pos(b, RAND + i * (172 + 16), 270);
	}

	fuss_sekundaer(s, "Abbrechen", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	ansicht.drittknopf = knopf_sekundaer(s, "Aus", 148, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(ansicht.drittknopf, RAND + lv_obj_get_style_width(ansicht.nebenknopf, 0) + KNOPF_ABSTAND, FUSS_Y);
	fuss_primaer(s, "Aktivieren", 240, EINGABE_WEITER, 0);
}

static void baecker_zeigen(const sicht_t *s)
{
	char z[24];
	snprintf(z, sizeof(z), "%ld", (long)s->baecker_entwurf_g);
	zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, "g", BREITE / 2, 226);
	sichtbar_setzen(ansicht.drittknopf, s->baecker_aktiv);
}

static bool werkzeuge_neu(const sicht_t *s)
{
	return s->kochen_aktiv != ansicht.mit_kochen_skala;
}

static bool timer_neu(const sicht_t *s)
{
	return s->timer_laeuft != ansicht.mit_timer_laeuft;
}

const seitenart_t seite_werkzeuge = {werkzeuge_bauen, werkzeuge_zeigen, werkzeuge_neu, false};
const seitenart_t seite_ziel_stellen = {ziel_stellen_bauen, ziel_stellen_zeigen, NULL, false};
const seitenart_t seite_zuwiegen = {zuwiegen_bauen, zuwiegen_zeigen, NULL, false};
const seitenart_t seite_timer = {timer_seite_bauen, timer_seite_zeigen, timer_neu, false};
const seitenart_t seite_stueck = {stueck_bauen, stueck_zeigen, NULL, false};
const seitenart_t seite_baecker = {baecker_bauen, baecker_zeigen, NULL, false};
