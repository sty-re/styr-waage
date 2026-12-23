#include "waage.h"

#include <math.h>
#include <string.h>

/* Nullnachführung: nur innerhalb von ±0,75 g brutto, höchstens 0,1 g je
 * Sekunde, erst nach 1 s Ruhe, insgesamt höchstens ±20 g je Sitzung.
 * Eine Prise Salz (ab 1 g) bleibt so liegen, die Drift über
 * Temperatur (anforderungen.md) wird ausgeglichen. */
#define NACHFUEHR_FENSTER_G 0.75f
#define NACHFUEHR_RATE_G_S 0.1f
#define NACHFUEHR_RUHE_S 1.0f
#define NACHFUEHR_GRENZE_G 20.0f

#define EINSCHALTNULL_FRIST_S 1.0f
#define TARA_WARTEN_S 1.5f
#define TARA_LEER_G 0.5f
#define ANZEIGE_HYSTERESE_G 0.25f

/* Abgleich: Das aufgelegte Gewicht muss zur Angabe passen, gemessen mit
 * dem bisherigen Faktor (vor dem ersten Abgleich dem Nennwert der Zelle). */
#define ABGLEICH_VERHAELTNIS_MIN 0.5f
#define ABGLEICH_VERHAELTNIS_MAX 2.0f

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
	w->platte = -1;
	if (!(w->abgleich.faktor > 0.0f || w->abgleich.faktor < 0.0f)) w->abgleich.faktor = WAAGE_FAKTOR_NENN;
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

/* --- Platten ------------------------------------------------------------ */

/* Nullpunkt einer Platte in Gramm über dem jetzigen null_roh. */
static float platte_g(const waage_t *w, int i)
{
	return (float)(w->abgleich.platten[i].null_roh - w->abgleich.null_roh) * w->abgleich.faktor;
}

static float traeger_g(const waage_t *w)
{
	return (float)(w->abgleich.traeger_roh - w->abgleich.null_roh) * w->abgleich.faktor;
}

/* Der leichteste bekannte Nullpunkt in Gramm über null_roh (höchstens 0):
 * dort beginnt die Last auf der Zelle. Am besten ist das der leere Träger;
 * ohne ihn die leichteste Platte. */
static float leichteste_g(const waage_t *w)
{
	float m = 0.0f;
	if (w->abgleich.traeger_da && traeger_g(w) < m) m = traeger_g(w);
	for (int i = 0; i < PLATTEN_MAX; i++)
		if (w->abgleich.platten[i].da && platte_g(w, i) < m) m = platte_g(w, i);
	return m;
}

int waage_platten(const waage_t *w)
{
	int n = 0;
	for (int i = 0; i < PLATTEN_MAX; i++) n += w->abgleich.platten[i].da;
	return n;
}

int waage_platten_gewichte(const waage_t *w, int32_t *g, int max)
{
	float bezug = w->abgleich.traeger_da ? traeger_g(w) : leichteste_g(w);
	int n = 0;
	for (int i = 0; i < PLATTEN_MAX && n < max; i++) {
		if (!w->abgleich.platten[i].da) continue;
		int32_t neu = (int32_t)lroundf(platte_g(w, i) - bezug);
		int k = n++;
		for (; k > 0 && g[k - 1] > neu; k--) g[k] = g[k - 1];
		g[k] = neu;
	}
	return n;
}

/* Die Platte i wurde benutzt: sie wird jünger, die anderen älter. */
static void platte_benutzt(waage_t *w, int i)
{
	for (int k = 0; k < PLATTEN_MAX; k++) {
		platte_t *p = &w->abgleich.platten[k];
		if (!p->da) continue;
		if (k == i) p->alter = 0;
		else if (p->alter < UINT8_MAX) p->alter++;
	}
}

/* Trägt roh als leere Platte ein. */
static platte_ergebnis_t platte_eintragen(waage_t *w, int32_t roh)
{
	float neu_g = (float)(roh - w->abgleich.null_roh) * w->abgleich.faktor;
	if (w->abgleich.traeger_da) {
		if (neu_g - traeger_g(w) < PLATTE_MIN_G) return PLATTE_ZU_LEICHT;
		if (neu_g - traeger_g(w) > PLATTE_MEHR_MAX_G) return PLATTE_ZU_SCHWER;
	} else if (waage_platten(w) > 0 && neu_g - leichteste_g(w) > PLATTE_MEHR_MAX_G) {
		return PLATTE_ZU_SCHWER;
	}
	for (int i = 0; i < PLATTEN_MAX; i++) {
		if (!w->abgleich.platten[i].da) continue;
		float d = fabsf(neu_g - platte_g(w, i));
		if (d <= PLATTE_GLEICH_G) {
			w->abgleich.platten[i].null_roh = roh;
			platte_benutzt(w, i);
			w->platte = i;
			return PLATTE_ERNEUERT;
		}
		if (d < PLATTE_ABSTAND_MIN_G) return PLATTE_ZU_NAH;
	}
	int frei = -1, aeltest = 0;
	for (int i = 0; i < PLATTEN_MAX; i++) {
		if (!w->abgleich.platten[i].da && frei < 0) frei = i;
		if (w->abgleich.platten[i].alter > w->abgleich.platten[aeltest].alter) aeltest = i;
	}
	int i = frei >= 0 ? frei : aeltest;
	w->abgleich.platten[i] = (platte_t){.null_roh = roh, .alter = 0, .da = true};
	platte_benutzt(w, i);
	w->platte = i;
	return frei >= 0 ? PLATTE_NEU : PLATTE_ERSETZT;
}

/* --- Nullpunkt ----------------------------------------------------------- */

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

/* Beim Einschalten in Ruhe: Liegt die Last nahe am gespeicherten
 * Nullpunkt oder an einer gelernten Platte, gilt sie als null. Der nächste
 * gewinnt. */
static void einschaltnull_ruhig(waage_t *w)
{
	float brutto = filter_wert(&w->filter) - w->null_fein_g;
	int naechste = -1;
	float abstand = fabsf(brutto);
	for (int i = 0; i < PLATTEN_MAX; i++) {
		if (!w->abgleich.platten[i].da) continue;
		float d = fabsf(brutto - platte_g(w, i));
		if (d < abstand) {
			abstand = d;
			naechste = i;
		}
	}
	float grenze = naechste >= 0 ? PLATTE_FENSTER_G : WAAGE_EINSCHALTNULL_G;
	if (abstand >= grenze) return;
	/* Gewinnt der gespeicherte Nullpunkt, liegt die Platte, zu der er
	 * gehört (falls eine gelernte so nah liegt). */
	if (naechste < 0) {
		float a = PLATTE_GLEICH_G;
		for (int i = 0; i < PLATTEN_MAX; i++) {
			if (w->abgleich.platten[i].da && fabsf(platte_g(w, i)) <= a) {
				a = fabsf(platte_g(w, i));
				naechste = i;
			}
		}
	}
	/* Dicht an der Platte: Ihr Nullpunkt wandert mit. Was weiter weg liegt,
	 * liegt auf und verschiebt die Platte nicht. */
	bool wandert = naechste >= 0 && fabsf(brutto - platte_g(w, naechste)) <= PLATTE_WANDERN_G;
	null_auf_aktuell(w);
	if (naechste < 0) return;
	if (wandert) w->abgleich.platten[naechste].null_roh = w->abgleich.null_roh;
	platte_benutzt(w, naechste);
	w->platte = naechste;
}

static void einschaltnull(waage_t *w)
{
	if (w->null_entschieden) return;
	if (filter_stabil(&w->filter)) {
		if (!w->abgleich.gueltig) null_auf_aktuell(w);
		else einschaltnull_ruhig(w);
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
	/* Nicht erst mit der nächsten Messung: Sonst stünde das alte Gewicht
	 * noch ein Bild lang da. */
	w->netto_g = w->brutto_g - w->tara_g;
	w->gramm = (int32_t)lroundf(w->netto_g);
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

	w->zelle_g = filter_wert(&w->filter) - leichteste_g(w);
	w->ueberlast = gesaettigt || w->brutto_g >= WAAGE_UEBERLAST_G || w->zelle_g >= ZELLE_GRENZE_G;
	w->netto_g = w->brutto_g - w->tara_g;
	w->gramm = anzeige_runden(&w->anzeige, w->netto_g, filter_ruhig(&w->filter));
}

void waage_tara(waage_t *w)
{
	if (w->stabil) tara_setzen(w);
	else w->tara_wartet = messungen_fuer(w, TARA_WARTEN_S);
}

void waage_tara_abbrechen(waage_t *w)
{
	w->tara_wartet = 0;
}

void waage_tara_schieben(waage_t *w, float g)
{
	w->tara_wartet = 0;
	w->tara_g += g;
	if (fabsf(w->tara_g) < TARA_LEER_G) w->tara_g = 0.0f;
	w->tara_aktiv = w->tara_g != 0.0f;
	anzeige_start(&w->anzeige, ANZEIGE_HYSTERESE_G);
	w->netto_g = w->brutto_g - w->tara_g;
	w->gramm = (int32_t)lroundf(w->netto_g);
}

void waage_tara_loeschen(waage_t *w)
{
	w->tara_g = 0.0f;
	w->tara_aktiv = false;
	w->tara_wartet = 0;
	anzeige_start(&w->anzeige, ANZEIGE_HYSTERESE_G);
}

bool waage_traeger_lernen(waage_t *w)
{
	if (!w->stabil) return false;
	null_auf_aktuell(w);
	waage_tara_loeschen(w);
	w->abgleich.traeger_roh = w->abgleich.null_roh;
	w->abgleich.traeger_da = true;
	w->null_entschieden = true;
	w->platte = -1;
	return true;
}

platte_ergebnis_t waage_platte_lernen(waage_t *w)
{
	if (!w->stabil) return PLATTE_UNRUHIG;
	int32_t roh = w->abgleich.null_roh + (int32_t)lroundf(filter_wert(&w->filter) / w->abgleich.faktor);
	platte_ergebnis_t r = platte_eintragen(w, roh);
	if (r != PLATTE_NEU && r != PLATTE_ERNEUERT && r != PLATTE_ERSETZT) return r;
	null_auf_aktuell(w);
	waage_tara_loeschen(w);
	w->null_entschieden = true;
	return r;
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
	float verhaeltnis = gewicht_g / delta;
	if (!(verhaeltnis >= ABGLEICH_VERHAELTNIS_MIN && verhaeltnis <= ABGLEICH_VERHAELTNIS_MAX)) return ABGLEICH_ZU_LEICHT;

	abgleich_t n = w->abgleich;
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
	/* Die leere Platte des ersten Schritts ist eine Platte. */
	platte_eintragen(w, n.null_roh);
	anzeige_start(&w->anzeige, ANZEIGE_HYSTERESE_G);
	if (neu) *neu = w->abgleich;
	return ABGLEICH_OK;
}
