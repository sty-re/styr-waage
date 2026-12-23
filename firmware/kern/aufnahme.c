#include "aufnahme.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "json.h"

/* --- Meldungen ------------------------------------------------------ */

static void text_feld(json_schreiber_t *s, const char *name, const char *wert)
{
	if (wert && wert[0]) json_feld_text_schreiben(s, name, wert);
}

size_t meldung_aufnahme(char *aus, size_t n, const char *id, const char *aufnahme, const aufnahme_meldung_t *m)
{
	char art[40];
	snprintf(art, sizeof(art), "aufnahme_%s", m->art);
	json_schreiber_t s;
	json_schreiben_start(&s, aus, n);
	json_objekt_auf(&s);
	json_feld_text_schreiben(&s, "art", art);
	json_feld_text_schreiben(&s, "id", id);
	text_feld(&s, "aufnahme", aufnahme);
	text_feld(&s, "rezept", m->rezept);
	text_feld(&s, "zutat", m->zutat);
	text_feld(&s, "schritt", m->schritt);
	if (m->mit_tara_nr) json_feld_ganz_schreiben(&s, "tara_nr", m->tara_nr);
	if (m->g > 0) json_feld_ganz_schreiben(&s, "g", m->g);
	text_feld(&s, "name", m->name);
	text_feld(&s, "verb", m->verb);
	if (m->mit_menge) {
		if (m->menge < 0) json_feld_null_schreiben(&s, "menge");
		else json_feld_tausendstel_schreiben(&s, "menge", (int64_t)llround((double)m->menge * 1000.0));
	}
	text_feld(&s, "einheit", m->einheit);
	if (m->mit_sekunden) json_feld_ganz_schreiben(&s, "sekunden", m->sekunden);
	if (m->mit_runden) json_feld_bool_schreiben(&s, "runden", m->runden);
	if (m->nur_leer) json_feld_bool_schreiben(&s, "nur_leer", true);
	if (m->dazu) json_feld_bool_schreiben(&s, "dazu", true);
	json_objekt_zu(&s);
	return json_schreiben_ende(&s);
}

/* --- Tara ------------------------------------------------------------- */

static void auflegen(aufnahme_tara_t *t, float g)
{
	if (t->anzahl == AUFNAHME_TARA_STAPEL) {
		memmove(t->g, t->g + 1, sizeof(t->g[0]) * (AUFNAHME_TARA_STAPEL - 1));
		t->anzahl--;
		if (t->im_gefaess > 0) t->im_gefaess--;
	}
	t->g[t->anzahl++] = g;
}

/* Hat jemand von Hand tariert, gilt keine Null von vorher mehr, und das
 * gemerkte Gefäß ist nicht mehr gemeint. */
static void null_pruefen(aufnahme_tara_t *t, const waage_t *w)
{
	if (fabsf(w->tara_g - t->null_g) <= 0.01f) return;
	t->anzahl = t->im_gefaess = 0;
	t->gefaess_g = 0.0f;
	t->null_g = w->tara_g;
}

void aufnahme_tara_takt(aufnahme_tara_t *t, const waage_t *w)
{
	if (w->tara_wartet > 0) return;
	if (!t->wartet) {
		null_pruefen(t, w);
		return;
	}
	t->wartet = false;
	float g = w->tara_g - t->vorher_g;
	auflegen(t, g);
	t->zutaten_g += g;
	t->null_g = w->tara_g;
}

bool aufnahme_gefaess_takt(aufnahme_tara_t *t, waage_t *w)
{
	if (!w->stabil || t->wartet || w->tara_wartet > 0) return false;
	if (w->netto_g < -2.0f && w->gramm < -2) {
		float weg = -w->netto_g;
		bool leer = w->brutto_g < AUFNAHME_GEFAESS_MIN_G;
		if (leer && weg - t->zutaten_g >= AUFNAHME_GEFAESS_MIN_G) {
			t->gefaess_g = weg;
			t->gefaess_zutaten_g = t->zutaten_g;
			t->im_gefaess = t->anzahl;
		} else {
			/* Etwas herausgenommen, oder was ohne Gefäß dalag: Was davor
			 * tariert wurde, passt nicht mehr dazu. */
			t->anzahl = t->im_gefaess;
		}
		t->zutaten_g = leer || t->zutaten_g < weg ? 0.0f : t->zutaten_g - weg;
		waage_tara(w);
		t->null_g = w->tara_g;
		return true;
	}
	if (t->gefaess_g <= 0.0f) return false;
	float nah = t->gefaess_g * AUFNAHME_GEFAESS_NAH_ANTEIL;
	if (nah < AUFNAHME_GEFAESS_NAH_G) nah = AUFNAHME_GEFAESS_NAH_G;
	float mehr = w->netto_g - t->gefaess_g;
	if (mehr < -nah) return false;
	if (mehr <= nah) waage_tara(w);
	else waage_tara_schieben(w, t->gefaess_g);
	t->zutaten_g += t->gefaess_zutaten_g;
	t->gefaess_g = 0.0f;
	t->im_gefaess = 0;
	t->null_g = w->tara_g;
	return true;
}

void aufnahme_tara_nachziehen(aufnahme_tara_t *t, waage_t *w, float g)
{
	null_pruefen(t, w);
	waage_tara_schieben(w, g);
	t->null_g = w->tara_g;
}

aufnahme_tara_tat_t aufnahme_tara_folgen(aufnahme_tara_t *t, const stand_aufnahme_t *a, waage_t *w)
{
	if (!a->tara_da) return AUFNAHME_TARA_NICHTS;
	bool neu = strcmp(t->id, a->id) != 0;
	if (!neu && a->tara_nr == t->nr) return AUFNAHME_TARA_NICHTS;
	bool eins = !neu && a->tara_nr == t->nr + 1;
	if (neu) snprintf(t->id, sizeof(t->id), "%s", a->id);
	t->nr = a->tara_nr;
	if (neu) t->zutaten_g = t->gefaess_g = 0.0f;
	if (!eins) {
		/* Eine Tara, die noch auf Ruhe wartet, gehörte zu einer Nummer davor. */
		if (t->wartet) waage_tara_abbrechen(w);
		t->anzahl = t->im_gefaess = 0;
		t->wartet = false;
		return AUFNAHME_TARA_NEUE_NR;
	}
	if (t->wartet) {
		/* Zurückgenommen oder die nächste Zutat, bevor die Platte ruhig war:
		 * Die Null hat sich noch nicht bewegt. */
		waage_tara_abbrechen(w);
		t->wartet = false;
		if (a->tara_g < 0) return AUFNAHME_TARA_NEUE_NR;
	}
	null_pruefen(t, w);

	if (a->tara_g > 0) {
		int32_t ab = w->gramm - a->tara_g;
		if (ab > AUFNAHME_TARA_NAH_G || ab < -AUFNAHME_TARA_NAH_G) {
			auflegen(t, 0.0f);
			return AUFNAHME_TARA_NEUE_NR;
		}
		t->vorher_g = w->tara_g;
		t->wartet = true;
		waage_tara(w);
		aufnahme_tara_takt(t, w);
		return AUFNAHME_TARA_GESETZT;
	}
	if (a->tara_g < 0 && t->anzahl > 0) {
		float g = t->g[--t->anzahl];
		bool weg = t->anzahl < t->im_gefaess;
		if (weg) t->im_gefaess = t->anzahl;
		if (g == 0.0f || fabsf(g + (float)a->tara_g) > (float)AUFNAHME_TARA_NAH_G + 0.5f) return AUFNAHME_TARA_NEUE_NR;
		if (weg) {
			/* Es steht mit dem Gefäß daneben: Kommt das zurück, ist diese
			 * Zutat darin wieder ohne Namen. */
			t->gefaess_g -= g;
			t->gefaess_zutaten_g -= g;
			return AUFNAHME_TARA_NEUE_NR;
		}
		t->zutaten_g -= g;
		/* Um das, was die Waage selbst tariert hat: Dann steht dieselbe Zahl
		 * wieder da. */
		waage_tara_schieben(w, -g);
		t->null_g = w->tara_g;
		return AUFNAHME_TARA_ZURUECK;
	}
	return AUFNAHME_TARA_NEUE_NR;
}

/* --- Mengen und Einheiten --------------------------------------------- */

static bool eine_von(const char *e, const char *const *liste, int n)
{
	for (int i = 0; i < n; i++)
		if (strcmp(e, liste[i]) == 0) return true;
	return false;
}

/* Schrittweite um den Wert herum, in Zehnteln. */
static int schrittweite(int zehntel, const char *e, bool hoch)
{
	static const char *const FEIN[] = {"g", "ml"}, *const ZEHNTEL[] = {"kg", "l"},
	                  *const HALB[] = {"EL", "TL", "St\xC3\xBC" "ck"};
	if (eine_von(e, FEIN, 2)) {
		/* An den Grenzen zählt, wohin es geht: 20 nach unten ist 19. */
		int z = hoch ? zehntel : zehntel - 1;
		return z < 200 ? 10 : z < 2000 ? 50 : 100;
	}
	if (eine_von(e, ZEHNTEL, 2)) return 1;
	if (eine_von(e, HALB, 3)) return 5;
	return 10;
}

float aufnahme_menge_drehen(float menge, const char *einheit, int schritte)
{
	if (!einheit) einheit = "";
	bool hoch = schritte > 0;
	int n = hoch ? schritte : -schritte;
	for (int i = 0; i < n; i++) {
		if (menge < 0) {
			if (!hoch) return menge;
			menge = 1.0f;
			continue;
		}
		int z = (int)lroundf(menge * 10.0f);
		int s = schrittweite(z, einheit, hoch);
		/* Auf das Raster: 503 g wird mit einer Rastung 510 oder 500. */
		int neu = hoch ? (z / s + 1) * s : ((z + s - 1) / s - 1) * s;
		if (neu < s) neu = hoch ? s : schrittweite(1, einheit, hoch);
		menge = (float)neu / 10.0f;
		if (menge > AUFNAHME_MENGE_MAX) menge = AUFNAHME_MENGE_MAX;
	}
	return menge;
}

void aufnahme_menge_text(char *aus, size_t n, float menge)
{
	long h = lroundf(menge * 100.0f);
	if (h % 100 == 0) snprintf(aus, n, "%ld", h / 100);
	else if (h % 10 == 0) snprintf(aus, n, "%ld,%ld", h / 100, h % 100 / 10);
	else snprintf(aus, n, "%ld,%02ld", h / 100, h % 100);
}

void aufnahme_zutat_text(char *aus, size_t n, const stand_aufnahme_zutat_t *z)
{
	if (z->menge < 0) {
		snprintf(aus, n, "%s", z->name);
		return;
	}
	char m[24];
	aufnahme_menge_text(m, sizeof(m), z->menge);
	bool stueck = !z->einheit[0] || strcmp(z->einheit, "St\xC3\xBC" "ck") == 0;
	snprintf(aus, n, "%s%s%s %s", m, stueck ? "" : " ", stueck ? "" : z->einheit, z->name);
}

const char *aufnahme_einheit_naechste(const char *jetzt, const char *eigene)
{
	static const char *const E[] = {
		"g", "ml", "EL", "TL", "Prise", "St\xC3\xBC" "ck", "Dose", "Packung", "Zehe", "Bund",
	};
	const int n = (int)(sizeof(E) / sizeof(E[0]));
	bool fremd = eigene && eigene[0] && !eine_von(eigene, E, n);
	for (int i = 0; i < n; i++) {
		if (strcmp(jetzt, E[i]) != 0) continue;
		if (i + 1 < n) return E[i + 1];
		return fremd ? eigene : E[0];
	}
	return E[0];
}

int aufnahme_minuten_drehen(int minuten, int schritte)
{
	bool hoch = schritte > 0;
	int n = hoch ? schritte : -schritte;
	for (int i = 0; i < n; i++) {
		int an = hoch ? minuten : minuten - 1;
		int s = an < 20 ? 1 : an < 120 ? 5 : 15;
		minuten = hoch ? (minuten / s + 1) * s : ((minuten + s - 1) / s - 1) * s;
		if (minuten < 1) minuten = 1;
		if (minuten > 48 * 60) minuten = 48 * 60;
	}
	return minuten;
}

/* --- Suche nach Namen --------------------------------------------------- */

bool aufnahme_namen_pfad(char *aus, size_t n, const char *q)
{
	static const char HEX[] = "0123456789ABCDEF";
	int k = snprintf(aus, n, "/waage/v1/namen?q=");
	if (k < 0 || (size_t)k >= n) return false;
	size_t i = (size_t)k;
	for (const unsigned char *p = (const unsigned char *)q; *p; p++) {
		bool frei = (*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || *p == '-' ||
		            *p == '.' || *p == '_';
		if (i + (frei ? 1u : 3u) >= n) return false;
		if (frei) {
			aus[i++] = (char)*p;
		} else {
			aus[i++] = '%';
			aus[i++] = HEX[*p >> 4];
			aus[i++] = HEX[*p & 15];
		}
	}
	aus[i] = '\0';
	return true;
}

bool aufnahme_namen_lesen(const char *text, size_t n, aufnahme_namen_t *aus)
{
	json_t *j = json_unter_sperre();
	if (json_lesen(j, text, n) != 0) return false;
	int liste = json_feld(j, 0, "namen");
	if (!json_ist(j, liste, JSON_LISTE)) return false;
	memset(aus, 0, sizeof(*aus));
	for (int i = 0; i < j->marken[liste].kinder && aus->anzahl < AUFNAHME_TREFFER_MAX; i++) {
		char *z = aus->treffer[aus->anzahl];
		if (json_text(j, json_element(j, liste, i), z, STAND_NAME_MAX) && z[0]) aus->anzahl++;
	}
	json_feld_text(j, 0, "eigener", aus->eigener, sizeof(aus->eigener));
	return true;
}

/* Ein Zeichen klein, für den Vergleich: ASCII und die Umlaute Ä, Ö, Ü. */
static unsigned klein(const unsigned char **p)
{
	unsigned c = *(*p)++;
	if (c >= 'A' && c <= 'Z') return c + 32;
	if (c == 0xC3 && **p) {
		unsigned d = *(*p)++;
		return 0xC300u | (d >= 0x80 && d <= 0x9E ? d + 0x20 : d);
	}
	return c;
}

void aufnahme_verben_suchen(const stand_aufnahme_t *a, const char *q, aufnahme_namen_t *aus)
{
	memset(aus, 0, sizeof(*aus));
	if (!q[0]) return;
	bool genau = false;
	for (int i = 0; i < a->anzahl_verben; i++) {
		const unsigned char *x = (const unsigned char *)a->verben[i], *y = (const unsigned char *)q;
		while (*y && *x) {
			const unsigned char *vx = x, *vy = y;
			if (klein(&vx) != klein(&vy)) break;
			x = vx;
			y = vy;
		}
		if (*y) continue;
		if (!*x) {
			/* Das ganze Wort steht vorn. */
			genau = true;
			if (aus->anzahl == AUFNAHME_TREFFER_MAX) aus->anzahl--;
			memmove(aus->treffer[1], aus->treffer[0], sizeof(aus->treffer[0]) * (size_t)aus->anzahl);
			snprintf(aus->treffer[0], STAND_NAME_MAX, "%s", a->verben[i]);
			aus->anzahl++;
		} else if (aus->anzahl < AUFNAHME_TREFFER_MAX) {
			snprintf(aus->treffer[aus->anzahl++], STAND_NAME_MAX, "%s", a->verben[i]);
		}
	}
	if (!genau) snprintf(aus->eigener, sizeof(aus->eigener), "%s", q);
}
