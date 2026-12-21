/*
 * Einstellungen mit Wert-Regler, Kürzel und Gesten, Ton und Lautstärke,
 * Abgleich.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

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
	int idx = ansicht.liste_erste + i;
	if (idx >= 0 && idx < 8) stil_ereignis(EINGABE_ZEILE, idx, NULL);
}

static void einstellungen_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.mit_angebot = si->ota_angebot != NULL;
	ansicht.wert_modus = si->wert_aendern;

	if (ansicht.wert_modus) {
		const char *titel = si->auswahl == 0 ? "Helligkeit"
		                    : si->auswahl == 1 ? "Schlafen nach"
		                                       : "Standardeinheit";
		ansicht.kopf_titel = kopf_titel(s, titel, 440, true);
		ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Drehknopf oder tippen");
		lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("Drehknopf oder tippen", &styr_klein_28),
		               (KOPF_H - styr_klein_28.line_height) / 2);

		if (si->auswahl == 6) {
			ansicht.zahl = text_neu(s, &styr_titel_48, FARBE_AKZENT, "");
		} else {
			ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
			ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, si->auswahl == 0 ? "%" : "min");
		}
		/* Große 120 x 80 px Flächen links und rechts neben dem Balken (keine winzigen +/-!). */
		lv_obj_t *m = knopf_sekundaer(s, MINUS, 120, FARBE_TEXT, EINGABE_WERT_SCHRITT, -1);
		lv_obj_set_size(m, 120, 80);
		lv_obj_set_pos(m, RAND, 266);
		lv_obj_t *p = knopf_sekundaer(s, "+", 120, FARBE_TEXT, EINGABE_WERT_SCHRITT, 1);
		lv_obj_set_size(p, 120, 80);
		lv_obj_set_pos(p, BREITE - RAND - 120, 266);
		balken_bauen(s, &ansicht.balken, RAND + 144, 298, INHALT_B - 288, 16, false);

		fuss_primaer(s, "Fertig", 220, EINGABE_WEITER, 0);
		return;
	}

	ansicht.kopf_titel = kopf_titel(s, "Einstellungen", 500, true);
	ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "");

	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		zeile_bauen(s, &ansicht.zeilen[i], RAND, INHALT_Y + 1 + i * ZEILE_H, INHALT_B - 12, true, EINGABE_BERUEHRT, 0);
		lv_obj_set_clickable(ansicht.zeilen[i].zeile, true);
		lv_obj_add_event_cb(ansicht.zeilen[i].zeile, einstellung_zeile_getippt, LV_EVENT_CLICKED, (void *)(intptr_t)i);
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
	if (ansicht.wert_modus) {
		if (s->auswahl == 0) {
			char z[16];
			snprintf(z, sizeof(z), "%u", (unsigned)s->einst->helligkeit);
			zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, "%", BREITE / 2, 224);
			balken_setzen(&ansicht.balken, (float)(s->einst->helligkeit - 10) / 90.0f, false);
		} else if (s->auswahl == 1) {
			char z[16];
			snprintf(z, sizeof(z), "%u", (unsigned)s->einst->schlaf_min);
			zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, "min", BREITE / 2, 224);
			balken_setzen(&ansicht.balken, (float)(s->einst->schlaf_min - 1) / 29.0f, false);
		} else {
			const char *en = einheit_name((einheit_t)s->einst->standard_einheit);
			text_setzen(ansicht.zahl, en);
			text_mittig(ansicht.zahl, BREITE / 2, 210);
			balken_setzen(&ansicht.balken, (float)(s->einst->standard_einheit + 1) / (float)EINHEIT_ANZAHL, false);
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

	int erste = ansicht.liste_erste;
	if (s->auswahl < erste) erste = s->auswahl;
	if (s->auswahl >= erste + LISTEN_ZEILEN) erste = s->auswahl - LISTEN_ZEILEN + 1;
	if (erste > 8 - LISTEN_ZEILEN) erste = 8 - LISTEN_ZEILEN;
	if (erste < 0) erste = 0;
	ansicht.liste_erste = erste;

	char pos[16];
	snprintf(pos, sizeof(pos), "%d / 8", s->auswahl + 1);
	text_setzen(ansicht.kopf_rechts, pos);
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite(pos, &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		int k = erste + i;
		text_setzen(ansicht.zeilen[i].name, NAMEN[k]);
		text_setzen(ansicht.zeilen[i].wert, werte[k]);
		bool fok = (k == s->auswahl);
		bool mit_pfeil = (k != 4 || s->ota_angebot != NULL);
		sichtbar_setzen(ansicht.zeilen[i].winkel, mit_pfeil);
		uint32_t wf = (k == 4 && s->ota_angebot) ? FARBE_AKZENT : fok ? FARBE_AKZENT : (k == 4 ? FARBE_DRITT : FARBE_ZWEIT);
		zeile_fokus(&ansicht.zeilen[i], fok, wf);
	}
	scroll_leiste_setzen(erste, LISTEN_ZEILEN, 8);
}

/* --- 13. Belegbare Kürzel und Gesten ------------------------------------- */

static void kuerzel_zeile_getippt(lv_event_t *ev)
{
	if (gesten_war_wischen()) return;
	int i = (int)(intptr_t)lv_event_get_user_data(ev);
	int idx = ansicht.liste_erste + i;
	if (idx >= 0 && idx < AUSLOESER_ANZAHL) stil_ereignis(EINGABE_ZEILE, idx, NULL);
}

static void kuerzel_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.wert_modus = si->wert_aendern;
	if (ansicht.wert_modus) {
		ansicht.kopf_titel = kopf_titel(s, ausloeser_name((ausloeser_t)si->auswahl), 460, true);
		ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Aktion w\xC3\xA4hlen");
		lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("Aktion w\xC3\xA4hlen", &styr_klein_28),
		               (KOPF_H - styr_klein_28.line_height) / 2);

		ansicht.zahl = text_neu(s, &styr_titel_48, FARBE_AKZENT, "");
		lv_obj_t *m = knopf_sekundaer(s, LV_SYMBOL_LEFT, 120, FARBE_TEXT, EINGABE_MINUS, si->auswahl);
		lv_obj_set_size(m, 120, 80);
		lv_obj_set_pos(m, RAND, 168);
		lv_obj_t *p = knopf_sekundaer(s, LV_SYMBOL_RIGHT, 120, FARBE_TEXT, EINGABE_PLUS, si->auswahl);
		lv_obj_set_size(p, 120, 80);
		lv_obj_set_pos(p, BREITE - RAND - 120, 168);

		ansicht.zusatz = text_neu(s, &styr_klein_28, FARBE_DRITT, "3 s halten bleibt fest Aus");
		text_mittig(ansicht.zusatz, BREITE / 2, 320);

		fuss_primaer(s, "\xC3\x9C" "bernehmen", 240, EINGABE_WEITER, 0);
		return;
	}

	ansicht.kopf_titel = kopf_titel(s, "K\xC3\xBCrzel und Gesten", 460, true);
	ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "3 s halten: Aus");
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("3 s halten: Aus", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		zeile_bauen(s, &ansicht.zeilen[i], RAND, INHALT_Y + 1 + i * ZEILE_H, INHALT_B - 12, true, EINGABE_BERUEHRT, 0);
		lv_obj_set_clickable(ansicht.zeilen[i].zeile, true);
		lv_obj_add_event_cb(ansicht.zeilen[i].zeile, kuerzel_zeile_getippt, LV_EVENT_CLICKED, (void *)(intptr_t)i);
	}
	scroll_leiste_bauen(s);

	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Zur\xC3\xBC" "ck", 180, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	int32_t x_hoch = RAND + lv_obj_get_style_width(ansicht.nebenknopf, 0) + KNOPF_ABSTAND;
	lv_obj_t *hoch = knopf_sekundaer(s, LV_SYMBOL_UP, 80, FARBE_TEXT, EINGABE_DREHEN, -4);
	lv_obj_set_width(hoch, 80);
	lv_obj_set_pos(hoch, x_hoch, FUSS_Y);
	lv_obj_t *runter = knopf_sekundaer(s, LV_SYMBOL_DOWN, 80, FARBE_TEXT, EINGABE_DREHEN, 4);
	lv_obj_set_width(runter, 80);
	lv_obj_set_pos(runter, x_hoch + 80 + 12, FUSS_Y);
	ansicht.drittknopf = knopf_sekundaer(s, "Standard", 176, FARBE_WARNUNG, EINGABE_ZURUECKSETZEN, 0);
	lv_obj_set_pos(ansicht.drittknopf, BREITE - RAND - lv_obj_get_style_width(ansicht.drittknopf, 0), FUSS_Y);
}

static void kuerzel_zeigen(const sicht_t *s)
{
	if (ansicht.wert_modus) {
		aktion_t akt = (aktion_t)s->einst->kuerzel[s->auswahl];
		text_setzen(ansicht.zahl, aktion_name(akt));
		text_mittig(ansicht.zahl, BREITE / 2, 224);
		return;
	}
	int erste = ansicht.liste_erste;
	if (s->auswahl < erste) erste = s->auswahl;
	if (s->auswahl >= erste + LISTEN_ZEILEN) erste = s->auswahl - LISTEN_ZEILEN + 1;
	if (erste > AUSLOESER_ANZAHL - LISTEN_ZEILEN) erste = AUSLOESER_ANZAHL - LISTEN_ZEILEN;
	if (erste < 0) erste = 0;
	ansicht.liste_erste = erste;

	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		int k = erste + i;
		text_setzen(ansicht.zeilen[i].name, ausloeser_name((ausloeser_t)k));
		aktion_t akt = (aktion_t)s->einst->kuerzel[k];
		text_setzen(ansicht.zeilen[i].wert, aktion_name(akt));
		bool fok = (k == s->auswahl);
		zeile_fokus(&ansicht.zeilen[i], fok, fok ? FARBE_AKZENT : (akt == AKTION_KEINE ? FARBE_DRITT : FARBE_ZWEIT));
	}
	scroll_leiste_setzen(erste, LISTEN_ZEILEN, AUSLOESER_ANZAHL);
}

/* --- 19. Ton und Lautstärke ---------------------------------------------- */

static void ton_seite_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.wert_modus = si->wert_aendern;
	if (ansicht.wert_modus) {
		ansicht.kopf_titel = kopf_titel(s, "Lautst\xC3\xA4rke", 380, true);
		ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Probeton beim Verstellen");
		lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("Probeton beim Verstellen", &styr_klein_28),
		               (KOPF_H - styr_klein_28.line_height) / 2);

		ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
		ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "%");

		lv_obj_t *m = knopf_sekundaer(s, MINUS, 120, FARBE_TEXT, EINGABE_WERT_SCHRITT, -1);
		lv_obj_set_size(m, 120, 80);
		lv_obj_set_pos(m, RAND, 266);
		lv_obj_t *p = knopf_sekundaer(s, "+", 120, FARBE_TEXT, EINGABE_WERT_SCHRITT, 1);
		lv_obj_set_size(p, 120, 80);
		lv_obj_set_pos(p, BREITE - RAND - 120, 266);
		balken_bauen(s, &ansicht.balken, RAND + 144, 298, INHALT_B - 288, 16, false);

		fuss_primaer(s, "Fertig", 220, EINGABE_WEITER, 0);
		return;
	}

	ansicht.kopf_titel = kopf_titel(s, "Ton und Lautst\xC3\xA4rke", 520, true);
	for (int i = 0; i < 4; i++) {
		zeile_bauen(s, &ansicht.zeilen[i], RAND, INHALT_Y + 1 + i * ZEILE_H, INHALT_B, i == 0, EINGABE_ZEILE, i);
	}
	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Zur\xC3\xBC" "ck", 188, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, "Fertig", 220, EINGABE_SCHLIESSEN, 0);
}

static void ton_seite_zeigen(const sicht_t *s)
{
	if (ansicht.wert_modus) {
		char z[16];
		snprintf(z, sizeof(z), "%u", (unsigned)s->einst->lautstaerke);
		zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, "%", BREITE / 2, 224);
		balken_setzen(&ansicht.balken, (float)s->einst->lautstaerke / 100.0f, false);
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
		text_setzen(ansicht.zeilen[i].name, NAMEN[i]);
		text_setzen(ansicht.zeilen[i].wert, werte[i]);
		bool fok = (s->auswahl == i);
		bool betont = (i == 1 && s->einst->ton_rueckmeldung) || (i == 2 && s->einst->ton_timer);
		uint32_t wf = (i == 3 && s->einst->ton_stumm) ? FARBE_WARNUNG
		              : (fok || betont)               ? FARBE_AKZENT
		                                              : FARBE_ZWEIT;
		zeile_fokus(&ansicht.zeilen[i], fok, wf);
	}
}

/* --- 15. Abgleich -------------------------------------------------------- */

static void abgleich_leer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = kopf_titel(s, "Platte leeren", 520, true);
	ansicht.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_DRITT, "1 / 2");
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("1 / 2", &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	ansicht.fehler = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");

	fuss_sekundaer(s, "Abbrechen", 196, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, "Weiter  " LV_SYMBOL_RIGHT, 240, EINGABE_WEITER, 0);
}

static void abgleich_leer_zeigen(const sicht_t *s)
{
	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, "g", BREITE / 2, 244);
	text_setzen(ansicht.fehler, s->fehler);
	text_mittig(ansicht.fehler, BREITE / 2, 318);
	knopf_aktiv(ansicht.knopf, s->stabil);
}

static void abgleich_gewicht_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = kopf_titel(s, "Gewicht auflegen", 520, true);
	ansicht.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_DRITT, "2 / 2");
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("2 / 2", &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	/* Große 112 x 80 px Flächen links und rechts neben dem Referenzgewicht. */
	lv_obj_t *m = knopf_sekundaer(s, MINUS, 112, FARBE_TEXT, EINGABE_MINUS, 0);
	lv_obj_set_size(m, 112, 80);
	lv_obj_set_pos(m, RAND, 152);
	lv_obj_t *p = knopf_sekundaer(s, "+", 112, FARBE_TEXT, EINGABE_PLUS, 0);
	lv_obj_set_size(p, 112, 80);
	lv_obj_set_pos(p, BREITE - RAND - 112, 152);

	ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "g");
	ansicht.zusatz = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
	ansicht.fehler = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");

	fuss_sekundaer(s, "Abbrechen", 196, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, "Abgleichen", 240, EINGABE_WEITER, 0);
}

static void abgleich_gewicht_zeigen(const sicht_t *s)
{
	char z[24];
	snprintf(z, sizeof(z), "%d", s->abgleich_g);
	zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, "g", BREITE / 2, 232);
	char l[48];
	snprintf(l, sizeof(l), "Gemessen: %ld g", (long)s->gramm);
	text_setzen(ansicht.zusatz, l);
	text_mittig(ansicht.zusatz, BREITE / 2, 318);
	sichtbar_setzen(ansicht.zusatz, !s->fehler || !s->fehler[0]);
	text_setzen(ansicht.fehler, s->fehler);
	text_mittig(ansicht.fehler, BREITE / 2, 318);
	knopf_aktiv(ansicht.knopf, s->stabil);
}

static void abgleich_fertig_bauen(lv_obj_t *s, const sicht_t *si) { (void)si; fertig_bauen(s, "Abgeglichen", NULL); }

static bool einstellungen_neu(const sicht_t *s)
{
	return (s->ota_angebot != NULL) != ansicht.mit_angebot || s->wert_aendern != ansicht.wert_modus;
}

static bool wert_modus_neu(const sicht_t *s)
{
	return s->wert_aendern != ansicht.wert_modus;
}

const seitenart_t seite_einstellungen = {einstellungen_bauen, einstellungen_zeigen, einstellungen_neu, false};
const seitenart_t seite_kuerzel = {kuerzel_bauen, kuerzel_zeigen, wert_modus_neu, false};
const seitenart_t seite_ton = {ton_seite_bauen, ton_seite_zeigen, wert_modus_neu, false};
const seitenart_t seite_abgleich_leer = {abgleich_leer_bauen, abgleich_leer_zeigen, NULL, false};
const seitenart_t seite_abgleich_gewicht = {abgleich_gewicht_bauen, abgleich_gewicht_zeigen, NULL, false};
const seitenart_t seite_abgleich_fertig = {abgleich_fertig_bauen, NULL, NULL, false};
