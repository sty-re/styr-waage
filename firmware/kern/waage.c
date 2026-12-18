#include "waage.h"

#include <math.h>
#include <string.h>

/* Nullnachführung: nur innerhalb von ±0,75 g brutto, höchstens 0,1 g je
 * Sekunde, erst nach 1 s Ruhe, insgesamt höchstens ±20 g je Sitzung.
 * Eine Prise Salz (ab 1 g) bleibt so liegen, die Drift über
 * Temperatur (2 g über 20 K, siehe anforderungen.md) wird ausgeglichen. */
#define NACHFUEHR_FENSTER_G 0.75f
#define NACHFUEHR_RATE_G_S 0.1f
#define NACHFUEHR_RUHE_S 1.0f
#define NACHFUEHR_GRENZE_G 20.0f

#define EINSCHALTNULL_FRIST_S 1.0f
#define TARA_WARTEN_S 1.5f
#define TARA_LEER_G 0.5f
#define ANZEIGE_HYSTERESE_G 0.25f

/* Unabgeglichen gilt jede Änderung von 1000 Zählschritten als Gewicht. */
#define ABGLEICH_MIN_ZAEHLER 1000.0f

static int messungen_fuer(const waage_t *w, float s)
{
	int n = (int)lroundf(s * w->takt_hz);
	return n < 1 ? 1 : n;
}

void waage_start(waage_t *w, const abgleich_t *a, float takt_hz)
{
	memset(w, 0, sizeof(*w));
	w->takt_hz = takt_hz;
	w->abgleich = *a;
	if (!(w->abgleich.faktor > 0.0f || w->abgleich.faktor < 0.0f)) w->abgleich.faktor = 1.0f;
	filter_param_t p = filter_standard(takt_hz);
	filter_start(&w->filter, &p);
	anzeige_start(&w->anzeige, ANZEIGE_HYSTERESE_G);
}

void waage_aufwachen(waage_t *w)
{
	w->filter.bereit = false;
	w->ruhig = 0;
	anzeige_start(&w->anzeige, ANZEIGE_HYSTERESE_G);
}

float waage_roh_in_gramm(const waage_t *w, int32_t roh)
{
	return (float)(roh - w->abgleich.null_roh) * w->abgleich.faktor - w->null_fein_g;
}

/* Legt den Nullpunkt auf den jetzigen gefilterten Wert. Der ganze Teil
 * wandert nach null_roh, damit er gesichert werden kann. */
static void null_auf_aktuell(waage_t *w)
{
	float y = filter_wert(&w->filter);
	int32_t k = (int32_t)lroundf(y / w->abgleich.faktor);
	w->abgleich.null_roh += k;
	filter_verschieben(&w->filter, -(float)k * w->abgleich.faktor);
	w->null_fein_g = filter_wert(&w->filter);
	w->nachgefuehrt_g = 0.0f;
	anzeige_start(&w->anzeige, ANZEIGE_HYSTERESE_G);
}

static void einschaltnull(waage_t *w)
{
	if (w->null_entschieden) return;
	float brutto = filter_wert(&w->filter) - w->null_fein_g;
	if (filter_stabil(&w->filter)) {
		if (!w->abgleich.gueltig || fabsf(brutto) < WAAGE_EINSCHALTNULL_G) null_auf_aktuell(w);
		w->null_entschieden = true;
	} else if (w->messungen >= messungen_fuer(w, EINSCHALTNULL_FRIST_S)) {
		/* Unruhig: der gespeicherte Nullpunkt gilt. Ohne Abgleich gibt es
		 * keinen, dann eben der jetzige Wert. */
		if (!w->abgleich.gueltig) null_auf_aktuell(w);
		w->null_entschieden = true;
	}
}

static void nachfuehren(waage_t *w)
{
	if (!w->null_entschieden || !w->stabil) return;
	if (w->ruhig < messungen_fuer(w, NACHFUEHR_RUHE_S)) return;
	if (fabsf(w->brutto_g) > NACHFUEHR_FENSTER_G) return;
	float max = NACHFUEHR_RATE_G_S / w->takt_hz;
	float schritt = w->brutto_g;
	if (schritt > max) schritt = max;
	if (schritt < -max) schritt = -max;
	if (fabsf(w->nachgefuehrt_g + schritt) > NACHFUEHR_GRENZE_G) return;
	w->null_fein_g += schritt;
	w->nachgefuehrt_g += schritt;
	w->brutto_g -= schritt;
}

static void tara_setzen(waage_t *w)
{
	w->tara_wartet = 0;
	if (fabsf(w->brutto_g) < TARA_LEER_G) {
		w->tara_g = 0.0f;
		w->tara_aktiv = false;
	} else {
		w->tara_g = w->brutto_g;
		w->tara_aktiv = true;
	}
	anzeige_start(&w->anzeige, ANZEIGE_HYSTERESE_G);
}

void waage_messung(waage_t *w, int32_t roh, bool gesaettigt)
{
	float x = (float)(roh - w->abgleich.null_roh) * w->abgleich.faktor;
	filter_messung(&w->filter, x);
	w->messungen++;
	w->stabil = filter_stabil(&w->filter);
	w->ruhig = w->stabil ? w->ruhig + 1 : 0;

	einschaltnull(w);
	w->brutto_g = filter_wert(&w->filter) - w->null_fein_g;
	nachfuehren(w);

	if (w->tara_wartet > 0) {
		if (w->stabil || --w->tara_wartet == 0) tara_setzen(w);
	}

	w->ueberlast = gesaettigt || w->brutto_g >= WAAGE_UEBERLAST_G;
	w->netto_g = w->brutto_g - w->tara_g;
	w->gramm = anzeige_runden(&w->anzeige, w->netto_g, filter_ruhig(&w->filter));
}

void waage_tara(waage_t *w)
{
	if (w->stabil) tara_setzen(w);
	else w->tara_wartet = messungen_fuer(w, TARA_WARTEN_S);
}

void waage_tara_loeschen(waage_t *w)
{
	w->tara_g = 0.0f;
	w->tara_aktiv = false;
	w->tara_wartet = 0;
	anzeige_start(&w->anzeige, ANZEIGE_HYSTERESE_G);
}

abgleich_ergebnis_t waage_abgleich_null(waage_t *w)
{
	if (!w->stabil) return ABGLEICH_UNRUHIG;
	w->abgleich_null_g = filter_wert(&w->filter);
	w->abgleich_null_da = true;
	return ABGLEICH_OK;
}

abgleich_ergebnis_t waage_abgleich_gewicht(waage_t *w, float gewicht_g, abgleich_t *neu)
{
	if (gewicht_g < WAAGE_ABGLEICH_MIN_G || gewicht_g > WAAGE_ABGLEICH_MAX_G) return ABGLEICH_BEREICH;
	if (!w->abgleich_null_da) return ABGLEICH_OHNE_NULL;
	if (!w->stabil) return ABGLEICH_UNRUHIG;

	float alt_faktor = w->abgleich.faktor;
	float y = filter_wert(&w->filter);
	float delta = y - w->abgleich_null_g;
	if (w->abgleich.gueltig) {
		float verhaeltnis = gewicht_g / delta;
		if (!(verhaeltnis >= 0.5f && verhaeltnis <= 2.0f)) return ABGLEICH_ZU_LEICHT;
	} else if (fabsf(delta / alt_faktor) < ABGLEICH_MIN_ZAEHLER) {
		return ABGLEICH_ZU_LEICHT;
	}

	abgleich_t n;
	n.faktor = alt_faktor * gewicht_g / delta;
	n.null_roh = w->abgleich.null_roh + (int32_t)lroundf(w->abgleich_null_g / alt_faktor);
	n.gueltig = true;

	/* Der Filter rechnet ab jetzt im neuen Maß. */
	float zaehler = y / alt_faktor + (float)(w->abgleich.null_roh - n.null_roh);
	w->abgleich = n;
	filter_neustart(&w->filter, zaehler * n.faktor);
	w->null_fein_g = 0.0f;
	w->nachgefuehrt_g = 0.0f;
	w->tara_g = 0.0f;
	w->tara_aktiv = false;
	w->tara_wartet = 0;
	w->abgleich_null_da = false;
	w->ruhig = 0;
	w->null_entschieden = true;
	anzeige_start(&w->anzeige, ANZEIGE_HYSTERESE_G);
	if (neu) *neu = n;
	return ABGLEICH_OK;
}
