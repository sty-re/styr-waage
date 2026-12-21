/*
 * Einstellungen (Liste, Werte in der Zeile, Platten lernen), Kürzel und
 * Gesten, Ton und Lautstärke, Abgleich.
 *
 * Listen: volle Breite, 84 px je Zeile, drei sichtbar. Der Drehknopf geht
 * durch die Zeilen und dahinter auf "Fertig"; Drücken bearbeitet den Wert,
 * Drehen ändert ihn, Drücken bestätigt. Hat der Wert einen Bereich, füllt
 * sich das Band der gewählten Zeile bis zum Wert.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

#define EINST_ZEILEN 9
#define TON_ZEILEN 4

/* --- Gemeinsam: Liste mit Fertig ------------------------------------------- */

/* Tipp auf eine Zeile: die Zeile in der ganzen Liste. */
static void zeile_getippt(lv_event_t *ev)
{
	if (gesten_war_wischen()) return;
	int i = (int)(intptr_t)lv_event_get_user_data(ev);
	stil_ereignis(EINGABE_ZEILE, ansicht.liste_erste + i, NULL);
}

/* Bildlaufleiste am rechten Rand, nur ein Daumen. */
#define LEISTE_X (BREITE - 8)
#define LEISTE_Y Z_ZEILE_Y
#define LEISTE_H (Z_ZEILEN * Z_ZEILE_H)

static void liste_bauen(lv_obj_t *s, const char *titel, eingabe_t fertig)
{
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	z_titel_setzen(ansicht.kopf_titel, titel);
	for (int i = 0; i < Z_ZEILEN; i++) {
		z_zeile_bauen(s, &ansicht.z_zeilen[i], Z_ZEILE_Y + i * Z_ZEILE_H, EINGABE_BERUEHRT, 0);
		lv_obj_set_clickable(ansicht.z_zeilen[i].zeile, true);
		lv_obj_add_event_cb(ansicht.z_zeilen[i].zeile, zeile_getippt, LV_EVENT_CLICKED, (void *)(intptr_t)i);
	}
	ansicht.scroll_daumen = flaeche_neu(s, LEISTE_X, LEISTE_Y, 4, 0, 0x48484a, 2);
	lv_obj_set_clickable(ansicht.scroll_daumen, false);

	/* Beim Bearbeiten: Minus und Plus für den Finger. */
	ansicht.fuss_links = z_aktion(s, MINUS, Z_RAND, 96, Z_FUSS_MITTE, false, EINGABE_WERT_SCHRITT, -1);
	ansicht.fuss_mitte = z_aktion(s, "+", Z_RAND + 112, 96, Z_FUSS_MITTE, false, EINGABE_WERT_SCHRITT, 1);
	z_aktion_schrift(ansicht.fuss_links, &styr_zeile_44_fett);
	z_aktion_schrift(ansicht.fuss_mitte, &styr_zeile_44_fett);
	ansicht.knopf = z_knopf(s, "Fertig", NULL, fertig, 0);
}

/* Erste sichtbare Zeile, damit die gewählte zu sehen ist. */
static int liste_fenster(int auswahl, int n)
{
	int erste = ansicht.liste_erste;
	if (auswahl >= n) auswahl = n - 1;
	if (auswahl < erste) erste = auswahl;
	if (auswahl >= erste + Z_ZEILEN) erste = auswahl - Z_ZEILEN + 1;
	if (erste > n - Z_ZEILEN) erste = n - Z_ZEILEN;
	if (erste < 0) erste = 0;
	ansicht.liste_erste = erste;
	int32_t h = LEISTE_H * Z_ZEILEN / n;
	int32_t y = LEISTE_Y + (LEISTE_H - h) * erste / (n - Z_ZEILEN);
	if (lv_obj_get_style_height(ansicht.scroll_daumen, 0) != h) lv_obj_set_height(ansicht.scroll_daumen, h);
	if (lv_obj_get_style_y(ansicht.scroll_daumen, 0) != y) lv_obj_set_y(ansicht.scroll_daumen, y);
	return erste;
}

static void liste_fuss_zeigen(bool bearbeiten, bool fertig_fokus)
{
	z_aktion_zeigen(ansicht.fuss_links, MINUS, FARBE_ZWEIT, false);
	z_aktion_zeigen(ansicht.fuss_mitte, "+", FARBE_ZWEIT, false);
	sichtbar_setzen(ansicht.fuss_links, bearbeiten);
	sichtbar_setzen(ansicht.fuss_mitte, bearbeiten);
	knopf_fokus(ansicht.knopf, fertig_fokus || bearbeiten, true);
}

/* --- 12. Einstellungen ------------------------------------------------------- */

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

static void platten_bauen(lv_obj_t *s);
static void platten_zeigen(const sicht_t *s);

static void einstellungen_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.mit_angebot = si->ota_angebot != NULL;
	ansicht.platten_modus = si->platten_lernen;
	if (ansicht.platten_modus) {
		platten_bauen(s);
		return;
	}
	liste_bauen(s, "Einstellungen", EINGABE_WEITER);
}

static void einstellungen_zeigen(const sicht_t *s)
{
	if (ansicht.platten_modus) {
		platten_zeigen(s);
		return;
	}
	static const char *const NAMEN[EINST_ZEILEN] = {
		"Helligkeit",
		"Schlafen nach",
		"WLAN und Styr",
		"Abgleich",
		"Platten",
		"Fassung",
		"K\xC3\xBCrzel und Gesten",
		"Standardeinheit",
		"Ton und Lautst\xC3\xA4rke",
	};
	char werte[EINST_ZEILEN][48];
	float anteile[EINST_ZEILEN];
	for (int i = 0; i < EINST_ZEILEN; i++) anteile[i] = -1.0f;
	snprintf(werte[0], sizeof(werte[0]), "%u %%", (unsigned)s->einst->helligkeit);
	anteile[0] = s->einst->helligkeit / 100.0f;
	snprintf(werte[1], sizeof(werte[1]), "%u min", (unsigned)s->einst->schlaf_min);
	anteile[1] = s->einst->schlaf_min / 30.0f;
	snprintf(werte[2], sizeof(werte[2]), "%s", s->gekoppelt && s->waage_name && s->waage_name[0] ? s->waage_name : "Einrichten");
	werte[3][0] = '\0';
	if (s->platten_anzahl > 0) snprintf(werte[4], sizeof(werte[4]), "%d gelernt", s->platten_anzahl);
	else snprintf(werte[4], sizeof(werte[4]), "Lernen");
	if (s->ota_angebot && s->ota_gewuenscht && s->ota_grund != OTA_GRUND_KEINER)
		snprintf(werte[5], sizeof(werte[5]), "%s", ota_grund_text(s->ota_grund));
	else if (s->ota_angebot) snprintf(werte[5], sizeof(werte[5]), "%s laden", s->ota_angebot);
	else snprintf(werte[5], sizeof(werte[5]), "%s", s->fassung ? s->fassung : "");
	snprintf(werte[6], sizeof(werte[6]), "8 Ausl\xC3\xB6ser");
	snprintf(werte[7], sizeof(werte[7]), "%s", einheit_name((einheit_t)s->einst->standard_einheit));
	if (s->stumm) snprintf(werte[8], sizeof(werte[8]), "Stumm");
	else snprintf(werte[8], sizeof(werte[8]), "%u %%", (unsigned)s->einst->lautstaerke);

	int erste = liste_fenster(s->auswahl, EINST_ZEILEN);
	for (int i = 0; i < Z_ZEILEN; i++) {
		int k = erste + i;
		bool gew = k == s->auswahl;
		uint32_t wf = gew || (k == 5 && s->ota_angebot) ? FARBE_AKZENT : k == 5 ? FARBE_DRITT : FARBE_ZWEIT;
		z_zeile_setzen(&ansicht.z_zeilen[i], NAMEN[k], werte[k], gew, anteile[k], gew && s->wert_aendern, wf);
	}
	liste_fuss_zeigen(s->wert_aendern, s->auswahl >= EINST_ZEILEN);
}

static bool einstellungen_neu(const sicht_t *s)
{
	return (s->ota_angebot != NULL) != ansicht.mit_angebot || s->platten_lernen != ansicht.platten_modus;
}

/* --- Platten lernen ------------------------------------------------------------ */

/* Erst die Platte abnehmen: Der leere Träger wird Bezug. Dann jede Platte
 * auflegen und lernen. Rechts im Kopf stehen die gelernten Platten. */
static void platten_bauen(lv_obj_t *s)
{
	ansicht.fuellung = NULL;
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	ansicht.kopf_rechts = z_text(s, &styr_text_36, FARBE_DRITT, Z_KOPF_RECHTS_X, Z_RECHTS - Z_KOPF_RECHTS_X,
	                             Z_KOPF_GRUNDLINIE, LV_TEXT_ALIGN_RIGHT);
	ansicht.meldung = z_text(s, &styr_aktion_34, FARBE_AKZENT, Z_RAND, Z_INHALT_B, Z_STATUS_GRUNDLINIE,
	                         LV_TEXT_ALIGN_LEFT);
	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
	ansicht.fuss_links = z_aktion(s, "Fertig", Z_RAND, 200, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	ansicht.knopf = z_knopf(s, "Weiter", "Lernen", EINGABE_WEITER, 0);
}

static void platten_zeigen(const sicht_t *s)
{
	bool traeger = s->platten_schritt == 0;
	z_titel_setzen(ansicht.kopf_titel, traeger ? "Platte abnehmen" : "Platte auflegen");

	char liste[48] = "";
	size_t l = 0;
	for (int i = 0; i < s->platten_anzahl; i++)
		l += (size_t)snprintf(liste + l, sizeof(liste) - l, "%s%ld g", i ? "   " : "", (long)s->platten_g[i]);
	text_setzen(ansicht.kopf_rechts, liste);

	/* Was das letzte Lernen ergab. "Zu nah" nennt die nächste Platte. */
	char m[64] = "";
	uint32_t mf = FARBE_WARNUNG;
	switch (s->platte_ergebnis) {
	case PLATTE_NEU: snprintf(m, sizeof(m), "Gelernt"); mf = FARBE_AKZENT; break;
	case PLATTE_ERNEUERT: snprintf(m, sizeof(m), "Schon gelernt, neu gemessen"); mf = FARBE_AKZENT; break;
	case PLATTE_ERSETZT: snprintf(m, sizeof(m), "Gelernt statt der \xC3\xA4ltesten"); mf = FARBE_AKZENT; break;
	case PLATTE_UNRUHIG: snprintf(m, sizeof(m), "Unruhig, noch einmal"); break;
	case PLATTE_ZU_LEICHT: snprintf(m, sizeof(m), "Leichter als 50 g"); break;
	case PLATTE_ZU_SCHWER: snprintf(m, sizeof(m), "Schwerer als 1500 g"); break;
	case PLATTE_ZU_NAH: {
		int32_t naechste = 0, abstand = INT32_MAX;
		for (int i = 0; i < s->platten_anzahl; i++) {
			int32_t d = s->platten_g[i] - s->gramm;
			if (d < 0) d = -d;
			if (d < abstand) {
				abstand = d;
				naechste = s->platten_g[i];
			}
		}
		snprintf(m, sizeof(m), "Unter 200 g neben %ld g", (long)naechste);
		break;
	}
	default: break;
	}
	text_setzen(ansicht.meldung, m);
	farbe_setzen(ansicht.meldung, mf);

	char z[24] = "";
	if (s->bereit) gramm_text(z, sizeof(z), s->gramm);
	z_zahl_setzen(ansicht.gross, z, "g");

	z_aktion_zeigen(ansicht.fuss_links, traeger ? "Abbrechen" : "Fertig", FARBE_ZWEIT,
	                s->fokus_knopf == FOKUS_PLATTEN_FERTIG);
	knopf_text_setzen(ansicht.knopf, traeger ? "Weiter" : "Lernen");
	knopf_fokus(ansicht.knopf, s->fokus_knopf == FOKUS_PLATTEN_LERNEN, true);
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
	(void)si;
	liste_bauen(s, "Ton und Lautst\xC3\xA4rke", EINGABE_SCHLIESSEN);
}

static void ton_seite_zeigen(const sicht_t *s)
{
	static const char *const NAMEN[TON_ZEILEN] = {
		"Lautst\xC3\xA4rke",
		"R\xC3\xBC" "ckmeldungen",
		"Timerton",
		"Stummschaltung",
	};
	char werte[TON_ZEILEN][32];
	snprintf(werte[0], sizeof(werte[0]), "%u %%", (unsigned)s->einst->lautstaerke);
	snprintf(werte[1], sizeof(werte[1]), "%s", s->einst->ton_rueckmeldung ? "Ein" : "Aus");
	snprintf(werte[2], sizeof(werte[2]), "%s", s->einst->ton_timer ? "Ein" : "Aus");
	snprintf(werte[3], sizeof(werte[3]), "%s", s->einst->ton_stumm ? "Ein" : "Aus");

	int erste = liste_fenster(s->auswahl, TON_ZEILEN);
	for (int i = 0; i < Z_ZEILEN; i++) {
		int k = erste + i;
		bool gew = k == s->auswahl;
		uint32_t wf = k == 3 && s->einst->ton_stumm ? FARBE_WARNUNG : gew ? FARBE_AKZENT : FARBE_ZWEIT;
		z_zeile_setzen(&ansicht.z_zeilen[i], NAMEN[k], werte[k], gew, k == 0 ? s->einst->lautstaerke / 100.0f : -1.0f,
		               gew && s->wert_aendern, wf);
	}
	liste_fuss_zeigen(s->wert_aendern, s->auswahl >= TON_ZEILEN);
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


static bool wert_modus_neu(const sicht_t *s)
{
	return s->wert_aendern != ansicht.wert_modus;
}

const seitenart_t seite_einstellungen = {einstellungen_bauen, einstellungen_zeigen, einstellungen_neu, false};
const seitenart_t seite_kuerzel = {kuerzel_bauen, kuerzel_zeigen, wert_modus_neu, false};
const seitenart_t seite_ton = {ton_seite_bauen, ton_seite_zeigen, NULL, false};
const seitenart_t seite_abgleich_leer = {abgleich_leer_bauen, abgleich_leer_zeigen, NULL, false};
const seitenart_t seite_abgleich_gewicht = {abgleich_gewicht_bauen, abgleich_gewicht_zeigen, NULL, false};
const seitenart_t seite_abgleich_fertig = {abgleich_fertig_bauen, NULL, NULL, false};
