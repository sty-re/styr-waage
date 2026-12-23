#include "messung.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ablauf.h"

typedef struct {
	const char *name;
	uint32_t bilder;          /* alle, auch überschriebene */
	float zeit_us[MESSUNG_WERTE];
	uint32_t pixel[MESSUNG_WERTE];
	uint32_t zeigen_anzahl;
	double zeigen_summe_us;
	double zeigen_max_us;
} abschnitt_t;

static abschnitt_t abschnitte[MESSUNG_ABSCHNITTE];
static int abschnitt_jetzt = -1;
static messung_uhr_fn uhr;
static messung_bild_t laufend, letztes;
static uint64_t zeigen_ab;
static uint32_t bild_nr;

static int abschnitt_suchen(const char *name, bool anlegen)
{
	for (int i = 0; i < MESSUNG_ABSCHNITTE; i++) {
		if (abschnitte[i].name && strcmp(abschnitte[i].name, name) == 0) return i;
	}
	if (!anlegen) return -1;
	for (int i = 0; i < MESSUNG_ABSCHNITTE; i++) {
		if (!abschnitte[i].name) {
			abschnitte[i].name = name;
			return i;
		}
	}
	return -1;
}

static void ereignis(lv_event_t *e)
{
	lv_event_code_t c = lv_event_get_code(e);
	if (c == LV_EVENT_REFR_START) {
		memset(&laufend, 0, sizeof(laufend));
		laufend.start_us = uhr();
		laufend.huelle.x1 = laufend.huelle.y1 = INT16_MAX;
		laufend.huelle.x2 = laufend.huelle.y2 = -1;
	} else if (c == LV_EVENT_FLUSH_START) {
		const lv_area_t *a = lv_event_get_param(e);
		if (!a) return;
		laufend.pixel += (uint32_t)lv_area_get_size(a);
		laufend.teile++;
		if (a->x1 < laufend.huelle.x1) laufend.huelle.x1 = a->x1;
		if (a->y1 < laufend.huelle.y1) laufend.huelle.y1 = a->y1;
		if (a->x2 > laufend.huelle.x2) laufend.huelle.x2 = a->x2;
		if (a->y2 > laufend.huelle.y2) laufend.huelle.y2 = a->y2;
	} else if (c == LV_EVENT_REFR_READY) {
		if (laufend.teile == 0) return;
		laufend.ende_us = uhr();
		laufend.nr = ++bild_nr;
		letztes = laufend;
		if (abschnitt_jetzt < 0) return;
		abschnitt_t *a = &abschnitte[abschnitt_jetzt];
		uint32_t i = a->bilder % MESSUNG_WERTE;
		a->zeit_us[i] = (float)(laufend.ende_us - laufend.start_us);
		a->pixel[i] = laufend.pixel;
		a->bilder++;
	}
}

void messung_start(lv_display_t *d, messung_uhr_fn uhr_us)
{
	uhr = uhr_us;
	lv_display_add_event_cb(d, ereignis, LV_EVENT_REFR_START, NULL);
	lv_display_add_event_cb(d, ereignis, LV_EVENT_FLUSH_START, NULL);
	lv_display_add_event_cb(d, ereignis, LV_EVENT_REFR_READY, NULL);
}

bool messung_laeuft(void)
{
	return uhr != NULL;
}

void messung_abschnitt(const char *name)
{
	abschnitt_jetzt = name ? abschnitt_suchen(name, true) : -1;
}

void messung_zeigen_start(void)
{
	if (uhr) zeigen_ab = uhr();
}

static void dauer_dazu(int i, double d)
{
	abschnitt_t *a = &abschnitte[i];
	a->zeigen_anzahl++;
	a->zeigen_summe_us += d;
	if (d > a->zeigen_max_us) a->zeigen_max_us = d;
}

void messung_zeigen_ende(void)
{
	if (!uhr || abschnitt_jetzt < 0) return;
	dauer_dazu(abschnitt_jetzt, (double)(uhr() - zeigen_ab));
}

void messung_dauer(const char *name, uint64_t dauer_us)
{
	if (!uhr) return;
	int i = abschnitt_suchen(name, true);
	if (i >= 0) dauer_dazu(i, (double)dauer_us);
}

const char *messung_seite_name(int seite)
{
	static const char *const NAMEN[SEITE_ANZAHL] = {
		[SEITE_WIEGEN] = "Wiegen",
		[SEITE_KOCHEN_ZIEL] = "Kochen Ziel",
		[SEITE_KOCHEN_TEXT] = "Kochen Text",
		[SEITE_VORRAT] = "Vorrat",
		[SEITE_ZU_SCHWER] = "Zu schwer",
		[SEITE_EINSTELLUNGEN] = "Einstellungen",
		[SEITE_WLAN] = "WLAN",
		[SEITE_KENNWORT] = "Kennwort",
		[SEITE_VERBINDEN] = "Verbinden",
		[SEITE_ADRESSE] = "Adresse",
		[SEITE_KOPPELCODE] = "Koppelcode",
		[SEITE_GEKOPPELT] = "Gekoppelt",
		[SEITE_ZERTIFIKAT] = "Zertifikat",
		[SEITE_ZERTIFIKAT_FEHLER] = "Zertifikat Fehler",
		[SEITE_ABGLEICH_LEER] = "Abgleich leer",
		[SEITE_ABGLEICH_GEWICHT] = "Abgleich Gewicht",
		[SEITE_ABGLEICH_FERTIG] = "Abgleich fertig",
		[SEITE_AKTUALISIEREN] = "Aktualisieren",
		[SEITE_LADEN] = "Laden",
		[SEITE_AKKU_LEER] = "Akku leer",
		[SEITE_WERKZEUGE] = "Werkzeuge",
		[SEITE_ZIEL_STELLEN] = "Ziel stellen",
		[SEITE_ZUWIEGEN] = "Zuwiegen",
		[SEITE_TIMER] = "Timer",
		[SEITE_STUECK] = "St\xC3\xBC" "ck",
		[SEITE_BAECKER] = "B\xC3\xA4" "cker",
		[SEITE_KUERZEL] = "K\xC3\xBCrzel",
		[SEITE_ENTDECKEN_LISTE] = "Entdecken Liste",
		[SEITE_ENTDECKEN_REZEPT] = "Entdecken Rezept",
		[SEITE_ENTDECKEN_SCHRITT] = "Entdecken Schritt",
		[SEITE_KOCHEN_BEENDEN] = "Kochen beenden",
		[SEITE_TON] = "Ton",
		[SEITE_TIMER_ALARM] = "Timeralarm",
		[SEITE_AUFNAHME_BEREIT] = "Aufnahme bereit",
		[SEITE_AUFNAHME_WAS] = "Aufnahme Was",
		[SEITE_AUFNAHME_NAMEN] = "Aufnahme Namen",
		[SEITE_AUFNAHME_EINGEBEN] = "Aufnahme Eingeben",
		[SEITE_AUFNAHME_VERB] = "Aufnahme Verb",
		[SEITE_AUFNAHME_UHR] = "Aufnahme Uhr",
		[SEITE_AUFNAHME_ZUTAT] = "Aufnahme Zutat",
		[SEITE_AUFNAHME_ZEIT] = "Aufnahme Zeit",
		[SEITE_AUFNAHME_LISTE] = "Aufnahme Liste",
		[SEITE_AUFNAHME_DURCHSEHEN] = "Aufnahme Durchsehen",
		[SEITE_AUFNAHME_VERGLICHEN] = "Aufnahme Verglichen",
		[SEITE_AUFNAHME_MENUE] = "Aufnahme Men\xC3\xBC",
		[SEITE_AUFNAHME_FRAGE] = "Aufnahme Frage",
	};
	return seite >= 0 && seite < SEITE_ANZAHL && NAMEN[seite] ? NAMEN[seite] : "?";
}

const messung_bild_t *messung_letztes_bild(void)
{
	return &letztes;
}

static int vergleich(const void *x, const void *y)
{
	float a = *(const float *)x, b = *(const float *)y;
	return (a > b) - (a < b);
}

bool messung_werte(const char *name, messung_werte_t *w)
{
	memset(w, 0, sizeof(*w));
	int i = abschnitt_suchen(name, false);
	if (i < 0) return false;
	const abschnitt_t *a = &abschnitte[i];
	uint32_t n = a->bilder < MESSUNG_WERTE ? a->bilder : MESSUNG_WERTE;
	w->bilder = a->bilder;
	w->zeigen_anzahl = a->zeigen_anzahl;
	if (a->zeigen_anzahl) {
		w->zeigen_mittel_ms = a->zeigen_summe_us / a->zeigen_anzahl / 1000.0;
		w->zeigen_max_ms = a->zeigen_max_us / 1000.0;
	}
	if (n == 0) return true;
	static float sortiert[MESSUNG_WERTE];
	double summe = 0, pixel = 0;
	for (uint32_t k = 0; k < n; k++) {
		sortiert[k] = a->zeit_us[k];
		summe += a->zeit_us[k];
		pixel += a->pixel[k];
		if (a->pixel[k] > w->pixel_max) w->pixel_max = a->pixel[k];
	}
	qsort(sortiert, n, sizeof(float), vergleich);
	uint32_t p = (uint32_t)((n * 95 + 99) / 100);
	if (p > 0) p--;
	w->mittel_ms = summe / n / 1000.0;
	w->p95_ms = sortiert[p] / 1000.0;
	w->max_ms = sortiert[n - 1] / 1000.0;
	w->pixel_mittel = pixel / n;
	return true;
}

size_t messung_bericht(char *aus, size_t n)
{
	size_t l = 0;
#define DAZU(...)                                                                    \
	do {                                                                             \
		int r = snprintf(aus + l, l < n ? n - l : 0, __VA_ARGS__);                   \
		if (r > 0) l += (size_t)r;                                                   \
	} while (0)
	DAZU("| Abschnitt | Bilder | Bild Mittel ms | p95 ms | max ms | Pixel je Bild | Pixel max | Dauern | Dauer Mittel ms | "
	     "Dauer max ms |\n");
	DAZU("|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|\n");
	for (int i = 0; i < MESSUNG_ABSCHNITTE; i++) {
		if (!abschnitte[i].name) continue;
		messung_werte_t w;
		messung_werte(abschnitte[i].name, &w);
		DAZU("| %s | %u | %.2f | %.2f | %.2f | %.0f | %u | %u | %.2f | %.2f |\n", abschnitte[i].name, (unsigned)w.bilder,
		     w.mittel_ms, w.p95_ms, w.max_ms, w.pixel_mittel, (unsigned)w.pixel_max, (unsigned)w.zeigen_anzahl,
		     w.zeigen_mittel_ms, w.zeigen_max_ms);
	}
#undef DAZU
	if (n) aus[l < n ? l : n - 1] = '\0';
	return l;
}

void messung_leeren(void)
{
	memset(abschnitte, 0, sizeof(abschnitte));
	abschnitt_jetzt = -1;
}
