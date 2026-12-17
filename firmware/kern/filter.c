#include "filter.h"

#include <math.h>
#include <string.h>

filter_param_t filter_standard(float takt_hz)
{
	filter_param_t p = {
		.takt_hz = takt_hz,
		.band_g = 0.5f,
		.voll_g = 3.0f,
		.trend_band_g = 0.1f,
		.trend_voll_g = 0.6f,
		.trend_mittel = 0.9f,
		.alpha_ruhe = 0.03f,
		.nachlauf = 0.85f,
		.stabil_g = 1.0f,
		.stabil_s = 0.5f,
	};
	/* Die Glättung ist je Messung angegeben. Bei einem anderen Takt bleibt
	 * die Zeitkonstante gleich. */
	if (takt_hz > 0.0f && fabsf(takt_hz - 80.0f) > 0.5f) {
		float k = 80.0f / takt_hz;
		p.alpha_ruhe = 1.0f - powf(1.0f - p.alpha_ruhe, k);
		p.nachlauf = powf(p.nachlauf, k);
		p.trend_mittel = powf(p.trend_mittel, k);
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
	f->median_anzahl = FILTER_MEDIAN;
	f->wert = g;
	f->trend = 0.0f;
	f->alpha_nach = 0.0f;
	f->fenster_pos = 0;
	f->fenster_anzahl = 0;
	f->stabil = false;
	f->bereit = true;
}

void filter_verschieben(filter_t *f, float delta_g)
{
	for (int i = 0; i < FILTER_MEDIAN; i++) f->median_puffer[i] += delta_g;
	for (int i = 0; i < f->fenster_anzahl; i++) f->fenster[i] += delta_g;
	f->wert += delta_g;
}

static float median5(const float *w)
{
	float s[FILTER_MEDIAN];
	memcpy(s, w, sizeof(s));
	for (int i = 1; i < FILTER_MEDIAN; i++) {
		float x = s[i];
		int j = i - 1;
		while (j >= 0 && s[j] > x) {
			s[j + 1] = s[j];
			j--;
		}
		s[j + 1] = x;
	}
	return s[FILTER_MEDIAN / 2];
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
		return;
	}
	float lo = f->fenster[0], hi = f->fenster[0];
	for (int i = 1; i < f->fenster_anzahl; i++) {
		if (f->fenster[i] < lo) lo = f->fenster[i];
		if (f->fenster[i] > hi) hi = f->fenster[i];
	}
	f->stabil = (hi - lo) < f->p.stabil_g;
}

float filter_messung(filter_t *f, float g)
{
	if (!f->bereit) {
		filter_neustart(f, g);
		fenster_neu(f, g);
		return g;
	}
	f->median_puffer[f->median_pos] = g;
	f->median_pos = (f->median_pos + 1) % FILTER_MEDIAN;
	float m = median5(f->median_puffer);

	const filter_param_t *p = &f->p;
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
	a->gesetzt = false;
}

int32_t anzeige_runden(anzeige_t *a, float g, bool stabil)
{
	float grenze = 0.5f + (stabil ? a->hysterese_g : 0.0f);
	if (!a->gesetzt || fabsf(g - (float)a->gramm) > grenze) {
		long r = lroundf(g);
		a->gramm = (int32_t)r;
		a->gesetzt = true;
	}
	return a->gramm;
}
