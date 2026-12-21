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

/* Unter der Liste: beim Bearbeiten Minus und Plus für den Finger, rechts
 * "Fertig". */
static void liste_fuss_bauen(lv_obj_t *s, eingabe_t fertig, eingabe_t schritt)
{
	ansicht.fuss_links = z_aktion(s, MINUS, Z_RAND, 96, Z_FUSS_MITTE, false, schritt, -1);
	ansicht.fuss_mitte = z_aktion(s, "+", Z_RAND + 112, 96, Z_FUSS_MITTE, false, schritt, 1);
	z_aktion_schrift(ansicht.fuss_links, &styr_zeile_44_fett);
	z_aktion_schrift(ansicht.fuss_mitte, &styr_zeile_44_fett);
	ansicht.knopf = z_knopf(s, "Fertig", NULL, fertig, 0);
}

static void liste_fuss_zeigen(bool bearbeiten, bool fertig_fokus)
{
	z_aktion_zeigen(ansicht.fuss_links, MINUS, FARBE_ZWEIT, false);
	z_aktion_zeigen(ansicht.fuss_mitte, "+", FARBE_ZWEIT, false);
	sichtbar_setzen(ansicht.fuss_links, bearbeiten);
	sichtbar_setzen(ansicht.fuss_mitte, bearbeiten);
	knopf_fokus(ansicht.knopf, fertig_fokus || bearbeiten);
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
	liste_bauen(s, "Einstellungen");
	liste_fuss_bauen(s, EINGABE_WEITER, EINGABE_WERT_SCHRITT);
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

	/* Ohne Platte stünde hier das Gewicht der Platte mit Minus: Bezug ist
	 * noch die aufgelegte. Erst mit dem leeren Träger zählt die Zahl. */
	char z[24] = "";
	if (s->bereit && !traeger) gramm_text(z, sizeof(z), s->gramm);
	z_zahl_setzen(ansicht.gross, z, traeger ? "" : "g");

	z_aktion_zeigen(ansicht.fuss_links, traeger ? "Abbrechen" : "Fertig", FARBE_ZWEIT,
	                s->fokus_knopf == FOKUS_PLATTEN_FERTIG);
	knopf_text_setzen(ansicht.knopf, traeger ? "Weiter" : "Lernen");
	knopf_fokus(ansicht.knopf, s->fokus_knopf == FOKUS_PLATTEN_LERNEN);
}

/* --- Belegbare Kürzel und Gesten --------------------------------------------- */

/* Wie die Einstellungen: Drücken wählt die Aktion in der Zeile, Drehen
 * ändert sie, Drücken bestätigt. Hinter den Auslösern "Standard" und
 * "Fertig". */
static void kuerzel_schritt(lv_event_t *ev)
{
	if (gesten_war_wischen()) return;
	stil_ereignis((eingabe_t)(intptr_t)lv_event_get_user_data(ev), ansicht.liste_auswahl, NULL);
}

static void kuerzel_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	liste_bauen(s, "K\xC3\xBCrzel und Gesten");
	liste_fuss_bauen(s, EINGABE_SCHLIESSEN, EINGABE_BERUEHRT);
	lv_obj_add_event_cb(ansicht.fuss_links, kuerzel_schritt, LV_EVENT_CLICKED, (void *)(intptr_t)EINGABE_MINUS);
	lv_obj_add_event_cb(ansicht.fuss_mitte, kuerzel_schritt, LV_EVENT_CLICKED, (void *)(intptr_t)EINGABE_PLUS);
	ansicht.nebenknopf = z_aktion(s, "Standard", Z_RAND, 200, Z_FUSS_MITTE, false, EINGABE_ZURUECKSETZEN, 0);
}

static void kuerzel_zeigen(const sicht_t *s)
{
	int erste = liste_fenster(s->auswahl, AUSLOESER_ANZAHL);
	bool bearbeiten = s->wert_aendern && s->auswahl < AUSLOESER_ANZAHL;
	for (int i = 0; i < Z_ZEILEN; i++) {
		int k = erste + i;
		aktion_t akt = (aktion_t)s->einst->kuerzel[k];
		bool gew = k == s->auswahl;
		uint32_t wf = gew ? FARBE_AKZENT : akt == AKTION_KEINE ? FARBE_DRITT : FARBE_ZWEIT;
		z_zeile_setzen(&ansicht.z_zeilen[i], ausloeser_name((ausloeser_t)k), aktion_name(akt), gew, -1.0f,
		               gew && bearbeiten, wf);
	}
	/* Minus und Plus wechseln die Aktion der gewählten Zeile. */
	ansicht.liste_auswahl = s->auswahl;
	z_aktion_zustand(ansicht.fuss_links, FARBE_ZWEIT, false);
	z_aktion_zustand(ansicht.fuss_mitte, FARBE_ZWEIT, false);
	sichtbar_setzen(ansicht.fuss_links, bearbeiten);
	sichtbar_setzen(ansicht.fuss_mitte, bearbeiten);
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, s->auswahl == AUSLOESER_ANZAHL);
	sichtbar_setzen(ansicht.nebenknopf, !bearbeiten);
	knopf_fokus(ansicht.knopf, s->auswahl > AUSLOESER_ANZAHL || bearbeiten);
}

/* --- 19. Ton und Lautstärke ---------------------------------------------- */

static void ton_seite_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	liste_bauen(s, "Ton und Lautst\xC3\xA4rke");
	liste_fuss_bauen(s, EINGABE_SCHLIESSEN, EINGABE_WERT_SCHRITT);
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


/* --- Abgleich -------------------------------------------------------------------- */

/* Schritt 1: Platte leeren, die Zahl zeigt, was noch liegt. */
static void abgleich_leer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	z_titel_setzen(ansicht.kopf_titel, "Platte leeren");
	ansicht.kopf_rechts = z_text(s, &styr_text_36, FARBE_DRITT, Z_KOPF_RECHTS_X, Z_RECHTS - Z_KOPF_RECHTS_X,
	                             Z_KOPF_GRUNDLINIE, LV_TEXT_ALIGN_RIGHT);
	text_setzen(ansicht.kopf_rechts, "1 / 2");
	ansicht.status_links =
		z_text(s, &styr_aktion_34, FARBE_WARNUNG, Z_RAND, Z_INHALT_B, Z_STATUS_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
	ansicht.nebenknopf = z_aktion(s, "Abbrechen", Z_RAND, 176, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	ansicht.knopf = z_knopf(s, "Weiter", NULL, EINGABE_WEITER, 0);
}

static void abgleich_leer_zeigen(const sicht_t *s)
{
	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	z_zahl_setzen(ansicht.gross, z, "g");
	text_setzen(ansicht.status_links, s->fehler);
	knopf_aktiv(ansicht.knopf, s->stabil);
	knopf_fokus(ansicht.knopf, s->fokus_knopf == 0);
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, s->fokus_knopf == 1);
}

/* Schritt 2: das aufgelegte Gewicht einstellen. */
static void abgleich_gewicht_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	wert_seite_bauen(s, "Gewicht auflegen", NULL, "Abgleichen", NULL);
	ansicht.kopf_rechts = z_text(s, &styr_text_36, FARBE_DRITT, Z_KOPF_RECHTS_X, Z_RECHTS - Z_KOPF_RECHTS_X,
	                             Z_KOPF_GRUNDLINIE, LV_TEXT_ALIGN_RIGHT);
	text_setzen(ansicht.kopf_rechts, "2 / 2");
}

static void abgleich_gewicht_zeigen(const sicht_t *s)
{
	char z[24];
	snprintf(z, sizeof(z), "%d", s->abgleich_g);
	z_zahl_setzen(ansicht.gross, z, "g");
	char st[48];
	bool fehler = s->fehler && s->fehler[0];
	if (fehler) snprintf(st, sizeof(st), "%s", s->fehler);
	else snprintf(st, sizeof(st), "Gemessen %ld g", (long)s->gramm);
	text_setzen(ansicht.status_links, st);
	farbe_setzen(ansicht.status_links, fehler ? FARBE_WARNUNG : FARBE_DRITT);
	knopf_aktiv(ansicht.knopf, s->stabil);
	wert_seite_zeigen(s, true, false);
}

static void abgleich_fertig_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	z_titel_setzen(ansicht.kopf_titel, "Abgeglichen");
	ansicht.knopf = z_knopf(s, "Fertig", NULL, EINGABE_WEITER, 0);
	knopf_fokus(ansicht.knopf, true);
}

const seitenart_t seite_einstellungen = {einstellungen_bauen, einstellungen_zeigen, einstellungen_neu, false};
const seitenart_t seite_kuerzel = {kuerzel_bauen, kuerzel_zeigen, NULL, false};
const seitenart_t seite_ton = {ton_seite_bauen, ton_seite_zeigen, NULL, false};
const seitenart_t seite_abgleich_leer = {abgleich_leer_bauen, abgleich_leer_zeigen, NULL, false};
const seitenart_t seite_abgleich_gewicht = {abgleich_gewicht_bauen, abgleich_gewicht_zeigen, NULL, false};
const seitenart_t seite_abgleich_fertig = {abgleich_fertig_bauen, NULL, NULL, false};
