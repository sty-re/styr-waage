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
	/* Je Platine eine Fassung: { "testboard": "1.0.2", "platine-a": "1.1.0" }. */
	int f = json_feld(j, 0, "fassungen");
	if (platine && platine[0] && json_ist(j, f, JSON_OBJEKT))
		json_feld_text(j, f, platine, aus->fassung, sizeof(aus->fassung));
	return STAND_OK;
}
