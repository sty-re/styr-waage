#include "filter.h"

#include <math.h>
#include <string.h>

filter_param_t filter_standard(float takt_hz)
{
	filter_param_t p = {
		.takt_hz = takt_hz,
		.median = takt_hz >= 60.0f ? 5 : 3,
		.band_g = 0.5f,
		.voll_g = 3.0f,
		.trend_band_g = 0.1f,
		.trend_voll_g = 0.6f,
		.trend_mittel = 0.9f,
		.alpha_ruhe = 0.03f,
		.nachlauf = 0.85f,
		.stabil_g = 1.0f,
		.stabil_s = 0.5f,
		.ruhig_g = 0.5f,
	};
	/* Unter 60 Messungen/s (CS1237 mit 40 Hz) eigene Werte: Es gibt
	 * halb so viele Messungen zum Mitteln, und der Wandler verzögert
	 * selbst schon um etwa 40 ms. Abgestimmt mit tests/test_filter.c. */
	if (takt_hz < 60.0f) {
		p.alpha_ruhe = 0.025f;
		p.nachlauf = 0.72f;
		p.trend_mittel = 0.88f;
		p.trend_band_g = 0.14f;
		p.trend_voll_g = 0.8f;
	}
	return p;
}

void filter_start(filter_t *f, const filter_param_t *p)
{
	memset(f, 0, sizeof(*f));
	f->p = *p;
	int n = (int)lroundf(p->stabil_s * p->takt_hz);
	if (n < 2) n = 2;
	if (n > FILTER_FENSTER_MAX) n = FILTER_FENSTER_MAX;
	f->fenster_laenge = n;
}

void filter_neustart(filter_t *f, float g)
{
	for (int i = 0; i < FILTER_MEDIAN; i++) f->median_puffer[i] = g;
	f->median_pos = 0;
	f->wert = g;
	f->trend = 0.0f;
	f->alpha_nach = 0.0f;
	f->fenster_pos = 0;
	f->fenster_anzahl = 0;
	f->stabil = false;
	f->ruhig = false;
	f->bereit = true;
}

void filter_verschieben(filter_t *f, float delta_g)
{
	for (int i = 0; i < FILTER_MEDIAN; i++) f->median_puffer[i] += delta_g;
	for (int i = 0; i < f->fenster_anzahl; i++) f->fenster[i] += delta_g;
	f->wert += delta_g;
}

static float median(const float *w, int n)
{
	float s[FILTER_MEDIAN];
	memcpy(s, w, sizeof(float) * (size_t)n);
	for (int i = 1; i < n; i++) {
		float x = s[i];
		int j = i - 1;
		while (j >= 0 && s[j] > x) {
			s[j + 1] = s[j];
			j--;
		}
		s[j + 1] = x;
	}
	return s[n / 2];
}

static float staerke(float alpha_ruhe, float abweichung, float band, float voll)
{
	float a = fabsf(abweichung);
	if (a <= band) return alpha_ruhe;
	if (a >= voll) return 1.0f;
	return alpha_ruhe + (1.0f - alpha_ruhe) * (a - band) / (voll - band);
}

static void fenster_neu(filter_t *f, float y)
{
	f->fenster[f->fenster_pos] = y;
	f->fenster_pos = (f->fenster_pos + 1) % f->fenster_laenge;
	if (f->fenster_anzahl < f->fenster_laenge) f->fenster_anzahl++;
	if (f->fenster_anzahl < f->fenster_laenge) {
		f->stabil = false;
		f->ruhig = false;
		return;
	}
	float lo = f->fenster[0], hi = f->fenster[0];
	for (int i = 1; i < f->fenster_anzahl; i++) {
		if (f->fenster[i] < lo) lo = f->fenster[i];
		if (f->fenster[i] > hi) hi = f->fenster[i];
	}
	f->stabil = (hi - lo) < f->p.stabil_g;
	f->ruhig = (hi - lo) < f->p.ruhig_g;
}

float filter_messung(filter_t *f, float g)
{
	if (!f->bereit) {
		filter_neustart(f, g);
		fenster_neu(f, g);
		return g;
	}
	const filter_param_t *p = &f->p;
	int n = p->median == 3 ? 3 : FILTER_MEDIAN;
	f->median_puffer[f->median_pos] = g;
	f->median_pos = (f->median_pos + 1) % n;
	float m = median(f->median_puffer, n);

	float d = m - f->wert;
	f->trend = p->trend_mittel * f->trend + (1.0f - p->trend_mittel) * d;
	float alpha = staerke(p->alpha_ruhe, d, p->band_g, p->voll_g);
	float alpha_trend = staerke(p->alpha_ruhe, f->trend, p->trend_band_g, p->trend_voll_g);
	if (alpha_trend > alpha) alpha = alpha_trend;
	if (f->alpha_nach > alpha) alpha = f->alpha_nach;
	f->alpha_nach = alpha > p->alpha_ruhe ? alpha * p->nachlauf : 0.0f;
	f->wert += alpha * d;

	fenster_neu(f, f->wert);
	return f->wert;
}

void anzeige_start(anzeige_t *a, float hysterese_g)
{
	a->hysterese_g = hysterese_g;
	a->gramm = 0;
	a->richtung = 0;
	a->gesetzt = false;
}

int32_t anzeige_runden(anzeige_t *a, float g, bool ruhig)
{
	if (!a->gesetzt) {
		a->gramm = (int32_t)lroundf(g);
		a->richtung = 0;
		a->gesetzt = true;
		return a->gramm;
	}
	float ab = g - (float)a->gramm;
	int r = ab > 0.0f ? 1 : -1;
	bool hysterese = ruhig || r == -a->richtung;
	if (fabsf(ab) > 0.5f + (hysterese ? a->hysterese_g : 0.0f)) {
		a->gramm = (int32_t)lroundf(g);
		a->richtung = r;
	}
	return a->gramm;
}
