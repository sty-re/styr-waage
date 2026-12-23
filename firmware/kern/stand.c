#include "stand.h"

#include <string.h>

#include "json.h"

/* Die Marken liegen fest im Speicher, nicht auf dem Stapel: Der Stand wird
 * nur von der Aufgabe gelesen, die den Kanal hält. */
static json_t arbeit;

static void kochen_lesen(const json_t *j, int k, stand_kochen_t *aus)
{
	memset(aus, 0, sizeof(*aus));
	int rezept = json_feld(j, k, "rezept");
	json_feld_text(j, rezept, "id", aus->rezept_id, sizeof(aus->rezept_id));
	json_feld_text(j, rezept, "titel", aus->titel, sizeof(aus->titel));
	aus->seite = (int)json_feld_zahl(j, k, "seite", 0);
	aus->seiten = (int)json_feld_zahl(j, k, "seiten", 0);
	json_feld_text(j, k, "text", aus->text, sizeof(aus->text));
	json_feld_text(j, k, "bild", aus->bild, sizeof(aus->bild));

	int wiegen = json_feld(j, k, "wiegen");
	if (json_ist(j, wiegen, JSON_LISTE)) {
		for (int n = 0; n < j->marken[wiegen].kinder && aus->anzahl_wiegen < STAND_WIEGEN_MAX; n++) {
			int z = json_element(j, wiegen, n);
			stand_zutat_t *zt = &aus->wiegen[aus->anzahl_wiegen];
			if (!json_feld_text(j, z, "id", zt->id, sizeof(zt->id))) continue;
			json_feld_text(j, z, "name", zt->name, sizeof(zt->name));
			double ziel = json_feld_zahl(j, z, "ziel_g", -1);
			if (!(ziel > 0)) continue; /* ohne Ziel nichts zu wiegen */
			zt->ziel_g = (float)ziel;
			zt->erledigt = json_feld_bool(j, z, "erledigt", false);
			zt->gewogen_g = (float)json_feld_zahl(j, z, "gewogen_g", -1);
			aus->anzahl_wiegen++;
		}
	}

	int timer = json_feld(j, k, "timer");
	if (json_ist(j, timer, JSON_LISTE)) {
		for (int n = 0; n < j->marken[timer].kinder && aus->anzahl_timer < STAND_TIMER_MAX; n++) {
			int t = json_element(j, timer, n);
			stand_timer_t *tm = &aus->timer[aus->anzahl_timer];
			if (!json_ist(j, t, JSON_OBJEKT)) continue;
			json_feld_text(j, t, "id", tm->id, sizeof(tm->id));
			double rest = json_feld_zahl(j, t, "rest_ms", 0);
			tm->rest_ms = rest < 0 ? 0 : rest > 864e5 ? 86400000 : (int32_t)rest;
			tm->laeuft = json_feld_bool(j, t, "laeuft", false);
			aus->anzahl_timer++;
		}
	}
}

static void vorrat_lesen(const json_t *j, int v, stand_vorrat_t *aus)
{
	memset(aus, 0, sizeof(*aus));
	json_feld_text(j, v, "auftrag", aus->auftrag, sizeof(aus->auftrag));
	json_feld_text(j, v, "name", aus->name, sizeof(aus->name));
	aus->bisher_g = (float)json_feld_zahl(j, v, "bisher_g", 0);
	double rest = json_feld_zahl(j, v, "rest_ms", 0);
	aus->rest_ms = rest < 0 ? 0 : rest > 864e5 ? 86400000 : (int32_t)rest;
}

/* --- Aufnehmen ------------------------------------------------------ */

static int32_t ms_lesen(const json_t *j, int objekt, const char *feld)
{
	double v = json_feld_zahl(j, objekt, feld, 0);
	return !(v > 0) ? 0 : v > 864e6 ? 864000000 : (int32_t)v;
}

/* Id, Verb und Laufzeit. false ohne Id. */
static bool lauf_lesen(const json_t *j, int l, stand_aufnahme_lauf_t *aus)
{
	if (!json_feld_text(j, l, "id", aus->id, sizeof(aus->id)) || !aus->id[0]) return false;
	json_feld_text(j, l, "verb", aus->verb, sizeof(aus->verb));
	aus->gelaufen_ms = ms_lesen(j, l, "gelaufen_ms");
	return true;
}

/* Liste von Texten in ein Feld fester Breite. Was kein Text oder leer ist,
 * fällt weg. */
static int texte_lesen(const json_t *j, int liste, char *aus, size_t breite, int max)
{
	int n = 0;
	if (!json_ist(j, liste, JSON_LISTE)) return 0;
	for (int i = 0; i < j->marken[liste].kinder && n < max; i++) {
		char *ziel = aus + (size_t)n * breite;
		if (json_text(j, json_element(j, liste, i), ziel, breite) && ziel[0]) n++;
	}
	return n;
}

static void aufnahme_lesen(const json_t *j, int a, stand_aufnahme_t *aus)
{
	json_feld_text(j, a, "id", aus->id, sizeof(aus->id));
	char wort[16];
	json_feld_text(j, a, "art", wort, sizeof(wort));
	aus->nachkochen = strcmp(wort, "nachkochen") == 0;
	json_feld_text(j, a, "titel", aus->titel, sizeof(aus->titel));
	json_feld_text(j, a, "ansicht", wort, sizeof(wort));
	aus->ansicht = strcmp(wort, "verb") == 0         ? ANSICHT_VERB
	               : strcmp(wort, "uhr") == 0        ? ANSICHT_UHR
	               : strcmp(wort, "durchsehen") == 0 ? ANSICHT_DURCHSEHEN
	                                                 : ANSICHT_WIEGEN;
	double nr = json_feld_zahl(j, a, "nr", 1);
	aus->nr = !(nr >= 0) ? 0 : nr > 999 ? 999 : (int)nr;

	int s = json_feld(j, a, "schritt");
	aus->schritt_da = json_ist(j, s, JSON_OBJEKT) && lauf_lesen(j, s, &aus->schritt);
	if (aus->schritt_da) {
		json_feld_text(j, s, "text", aus->text, sizeof(aus->text));
		aus->laeuft = json_feld_bool(j, s, "laeuft", false);
		aus->allein = json_feld_bool(j, s, "allein", false);
		aus->dauer_ms = ms_lesen(j, s, "dauer_ms");
	}
	/* Eine Uhr ohne Schritt gibt es nicht. */
	if (!aus->schritt_da && aus->ansicht == ANSICHT_UHR) aus->ansicht = ANSICHT_WIEGEN;

	int liste = json_feld(j, a, "zutaten");
	if (json_ist(j, liste, JSON_LISTE)) {
		/* Die neueste steht hinten: Sind es zu viele, fallen die ersten weg. */
		int kinder = j->marken[liste].kinder;
		for (int i = kinder > STAND_AUFNAHME_ZUTATEN_MAX ? kinder - STAND_AUFNAHME_ZUTATEN_MAX : 0; i < kinder; i++) {
			int z = json_element(j, liste, i);
			stand_aufnahme_zutat_t *zt = &aus->zutaten[aus->anzahl_zutaten];
			if (!json_feld_text(j, z, "id", zt->id, sizeof(zt->id)) || !zt->id[0]) continue;
			json_feld_text(j, z, "name", zt->name, sizeof(zt->name));
			json_feld_text(j, z, "einheit", zt->einheit, sizeof(zt->einheit));
			zt->menge = (float)json_feld_zahl(j, z, "menge", -1);
			zt->gemessen = json_feld_bool(j, z, "gemessen", false);
			aus->anzahl_zutaten++;
		}
	}
	liste = json_feld(j, a, "nebenbei");
	if (json_ist(j, liste, JSON_LISTE)) {
		int kinder = j->marken[liste].kinder;
		for (int i = kinder > STAND_AUFNAHME_NEBENBEI_MAX ? kinder - STAND_AUFNAHME_NEBENBEI_MAX : 0; i < kinder; i++)
			if (lauf_lesen(j, json_element(j, liste, i), &aus->nebenbei[aus->anzahl_nebenbei])) aus->anzahl_nebenbei++;
	}
	json_feld_text(j, a, "zuletzt", aus->zuletzt, sizeof(aus->zuletzt));
	aus->anzahl_vorschlaege = texte_lesen(j, json_feld(j, a, "vorschlaege"), aus->vorschlaege[0],
	                                      sizeof(aus->vorschlaege[0]), STAND_AUFNAHME_NAMEN_MAX);
	aus->anzahl_verben = texte_lesen(j, json_feld(j, a, "verben"), aus->verben[0], sizeof(aus->verben[0]),
	                                 STAND_AUFNAHME_VERBEN_MAX);
	aus->zurueck = json_feld_bool(j, a, "zurueck", false);
	int t = json_feld(j, a, "tara");
	double tnr, tg;
	if (json_zahl(j, json_feld(j, t, "nr"), &tnr) && tnr >= 0 && tnr < 4e9 && json_zahl(j, json_feld(j, t, "g"), &tg) &&
	    tg > -1e6 && tg < 1e6) {
		aus->tara_da = true;
		aus->tara_nr = (uint32_t)tnr;
		aus->tara_g = (int32_t)(tg < 0 ? tg - 0.5 : tg + 0.5);
	}
	double anders = json_feld_zahl(j, a, "anders", -1);
	aus->anders = anders < 0 ? -1 : anders > 999 ? 999 : (int)anders;
}

int stand_lesen(const char *text, size_t laenge, const char *platine, stand_t *aus)
{
	json_t *j = &arbeit;
	if (json_lesen(j, text, laenge) != 0 || !json_ist(j, 0, JSON_OBJEKT)) return STAND_KEIN_JSON;
	double nr;
	if (!json_zahl(j, json_feld(j, 0, "nr"), &nr) || nr < 0) return STAND_OHNE_NR;

	memset(aus, 0, sizeof(*aus));
	aus->nr = (uint32_t)nr;
	int k = json_feld(j, 0, "kochen");
	aus->kochen_da = json_ist(j, k, JSON_OBJEKT);
	if (aus->kochen_da) kochen_lesen(j, k, &aus->kochen);
	int v = json_feld(j, 0, "vorrat");
	aus->vorrat_da = json_ist(j, v, JSON_OBJEKT);
	if (aus->vorrat_da) {
		vorrat_lesen(j, v, &aus->vorrat);
		if (!aus->vorrat.auftrag[0]) aus->vorrat_da = false;
	}
	/* Fehlt das Feld (altes Styr oder niemand nimmt auf) oder nennt es keine
	 * Id, gibt es keine Aufnahme. */
	int a = json_feld(j, 0, "aufnahme");
	if (json_ist(j, a, JSON_OBJEKT)) {
		aufnahme_lesen(j, a, &aus->aufnahme);
		aus->aufnahme_da = aus->aufnahme.id[0] != '\0';
	}
	/* Je Platine eine Fassung: { "testboard": "1.0.2", "platine-a": "1.1.0" }. */
	int f = json_feld(j, 0, "fassungen");
	if (platine && platine[0] && json_ist(j, f, JSON_OBJEKT))
		json_feld_text(j, f, platine, aus->fassung, sizeof(aus->fassung));
	return STAND_OK;
}
