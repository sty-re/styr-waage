#include "ton.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static uint8_t effektive_lautstaerke(const ton_steuerung_t *t, klang_t klang)
{
	if (!t || t->lautstaerke == 0) return 0;
	if (t->stumm && klang != KLANG_PROBE) return 0;
	switch (klang) {
	case KLANG_TIMER: return t->timer_an ? t->lautstaerke : 0;
	case KLANG_ZIEL:
	case KLANG_TARA:
	case KLANG_FEHLER: {
		if (!t->rueckmeldung_an) return 0;
		/* Rückmeldungen deutlich dezenter als der Timeralarm. */
		int v = ((int)t->lautstaerke * 60 + 50) / 100;
		return (uint8_t)(v < 10 ? 10 : v);
	}
	case KLANG_PROBE: return t->lautstaerke;
	case KLANG_KEINER:
	default: return 0;
	}
}

void ton_init(ton_steuerung_t *t, const ton_ausgabe_t *ausgabe)
{
	memset(t, 0, sizeof(*t));
	t->lautstaerke = TON_LAUTSTAERKE_STANDARD;
	t->rueckmeldung_an = true;
	t->timer_an = true;
	t->stumm = false;
	if (ausgabe) t->ausgabe = *ausgabe;
}

void ton_ausgabe_setzen(ton_steuerung_t *t, const ton_ausgabe_t *ausgabe)
{
	if (!t) return;
	if (ausgabe) t->ausgabe = *ausgabe;
	else memset(&t->ausgabe, 0, sizeof(t->ausgabe));
	if (t->ausgabe.lautstaerke) t->ausgabe.lautstaerke(t->ausgabe.ctx, t->stumm ? 0 : t->lautstaerke);
}

void ton_konfigurieren(ton_steuerung_t *t, uint8_t lautstaerke, bool rueckmeldung_an, bool timer_an, bool stumm)
{
	if (!t) return;
	if (lautstaerke > 100) lautstaerke = 100;
	t->lautstaerke = lautstaerke;
	t->rueckmeldung_an = rueckmeldung_an;
	t->timer_an = timer_an;
	t->stumm = stumm;
	uint8_t aus = stumm ? 0 : lautstaerke;
	if (t->ausgabe.lautstaerke) t->ausgabe.lautstaerke(t->ausgabe.ctx, aus);
	if ((stumm || lautstaerke == 0 || (t->alarm_aktiv && !timer_an)) && t->ausgabe.stoppen)
		t->ausgabe.stoppen(t->ausgabe.ctx);
}

bool ton_abspielen(ton_steuerung_t *t, klang_t klang)
{
	uint8_t v = effektive_lautstaerke(t, klang);
	if (v == 0) return false;
	if (t->ausgabe.abspielen) t->ausgabe.abspielen(t->ausgabe.ctx, klang, v);
	return true;
}

void ton_alarm_start(ton_steuerung_t *t, uint32_t jetzt_ms)
{
	if (!t) return;
	if (!t->alarm_aktiv) {
		t->alarm_aktiv = true;
		ton_abspielen(t, KLANG_TIMER);
		t->alarm_naechster_ms = jetzt_ms + TON_ALARM_ABSTAND_MS;
	}
}

void ton_alarm_stop(ton_steuerung_t *t)
{
	if (!t) return;
	if (t->alarm_aktiv) {
		t->alarm_aktiv = false;
		if (t->ausgabe.stoppen) t->ausgabe.stoppen(t->ausgabe.ctx);
	}
}

void ton_takt(ton_steuerung_t *t, uint32_t jetzt_ms)
{
	if (!t || !t->alarm_aktiv) return;
	if ((int32_t)(jetzt_ms - t->alarm_naechster_ms) >= 0) {
		ton_abspielen(t, KLANG_TIMER);
		t->alarm_naechster_ms = jetzt_ms + TON_ALARM_ABSTAND_MS;
	}
}

const char *ton_klang_name(klang_t klang)
{
	switch (klang) {
	case KLANG_TIMER: return "timer";
	case KLANG_ZIEL: return "ziel";
	case KLANG_TARA: return "tara";
	case KLANG_FEHLER: return "fehler";
	case KLANG_PROBE: return "probe";
	case KLANG_KEINER:
	default: return "keiner";
	}
}

/* --- Klangsynthese (weiche Hüllkurven, keine Knackser) ------------------- */

typedef struct {
	uint16_t start_ms;
	uint16_t dauer_ms;
	float freq_hz;
	float pegel;      /* 0..1 */
	float oberton;    /* Anteil der 2. Harmonischen für warmen Klang */
} note_t;

static const note_t NOTEN_TIMER[] = {
	{0, 170, 523.25f, 0.90f, 0.18f},   /* C5 */
	{160, 170, 659.25f, 0.92f, 0.18f}, /* E5 */
	{320, 260, 783.99f, 1.00f, 0.20f}, /* G5 */
};

static const note_t NOTEN_ZIEL[] = {
	{0, 85, 587.33f, 0.75f, 0.12f},    /* D5 */
	{75, 130, 880.00f, 0.85f, 0.14f},  /* A5 */
};

static const note_t NOTEN_TARA[] = {
	{0, 48, 659.25f, 0.65f, 0.08f},    /* E5, sehr kurz */
};

static const note_t NOTEN_FEHLER[] = {
	{0, 85, 329.63f, 0.80f, 0.10f},    /* E4 */
	{95, 115, 261.63f, 0.85f, 0.10f},  /* C4 */
};

static const note_t NOTEN_PROBE[] = {
	{0, 120, 783.99f, 0.85f, 0.15f},   /* G5 */
};

static const note_t *noten_fuer(klang_t k, size_t *anzahl, uint16_t *gesamt_ms)
{
	switch (k) {
	case KLANG_TIMER: *anzahl = 3; *gesamt_ms = 590; return NOTEN_TIMER;
	case KLANG_ZIEL: *anzahl = 2; *gesamt_ms = 215; return NOTEN_ZIEL;
	case KLANG_TARA: *anzahl = 1; *gesamt_ms = 55; return NOTEN_TARA;
	case KLANG_FEHLER: *anzahl = 2; *gesamt_ms = 220; return NOTEN_FEHLER;
	case KLANG_PROBE: *anzahl = 1; *gesamt_ms = 130; return NOTEN_PROBE;
	case KLANG_KEINER:
	default: *anzahl = 0; *gesamt_ms = 0; return NULL;
	}
}

size_t ton_klang_laenge(klang_t klang, uint32_t abtastrate_hz)
{
	size_t n = 0;
	uint16_t ms = 0;
	noten_fuer(klang, &n, &ms);
	return (size_t)(((uint64_t)ms * abtastrate_hz) / 1000u);
}

size_t ton_synthese(klang_t klang, size_t offset, int16_t *aus, size_t anzahl, uint32_t abtastrate_hz,
                    uint8_t lautstaerke)
{
	if (!aus || anzahl == 0 || abtastrate_hz == 0) return 0;
	size_t n_noten = 0;
	uint16_t ms = 0;
	const note_t *noten = noten_fuer(klang, &n_noten, &ms);
	size_t gesamt = (size_t)(((uint64_t)ms * abtastrate_hz) / 1000u);
	if (offset >= gesamt || !noten) return 0;

	size_t schreiben = gesamt - offset;
	if (schreiben > anzahl) schreiben = anzahl;

	/* Wahrnehmungsgerechte Lautstärkekurve (quadratisch angenähert). Bei
	 * voller Lautstärke liegt der lauteste Klang (Timer) knapp unter
	 * TON_SPITZE_MAX; die Begrenzung unten greift damit nur als Sicherung. */
	float l = (float)(lautstaerke > 100 ? 100 : lautstaerke) / 100.0f;
	float skala = l * (0.25f + 0.75f * l) * 22000.0f;
	float inv_sr = 1.0f / (float)abtastrate_hz;

	for (size_t i = 0; i < schreiben; i++) {
		float t_s = (float)(offset + i) * inv_sr;
		float t_ms = t_s * 1000.0f;
		float summe = 0.0f;
		for (size_t k = 0; k < n_noten; k++) {
			float dt = t_ms - (float)noten[k].start_ms;
			if (dt < 0.0f || dt >= (float)noten[k].dauer_ms) continue;
			float rel = dt / (float)noten[k].dauer_ms;
			/* Weicher Anlauf (8 ms) und exponentielles Ausklingen. */
			float anlauf = dt < 8.0f ? (dt / 8.0f) : 1.0f;
			float ausklang = rel > 0.7f ? ((1.0f - rel) / 0.3f) : 1.0f;
			float abfall = expf(-2.2f * rel);
			float huell = anlauf * ausklang * abfall * noten[k].pegel;
			float w = (float)(2.0 * M_PI) * noten[k].freq_hz * (dt * 0.001f);
			float s = sinf(w) + noten[k].oberton * sinf(2.0f * w);
			summe += s * huell;
		}
		float v = summe * skala;
		if (v > (float)TON_SPITZE_MAX) v = (float)TON_SPITZE_MAX;
		if (v < -(float)TON_SPITZE_MAX) v = -(float)TON_SPITZE_MAX;
		aus[i] = (int16_t)v;
	}
	return schreiben;
}
