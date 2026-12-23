#include "funktionen.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define MINUS_ZEICHEN "\xE2\x88\x92"
#define GRAMM_JE_OZ 28.349523125
#define DICHTE_MILCH 1.03

/* --- Einheiten ----------------------------------------------------------- */

void einheit_format(einheit_t e, int32_t gramm, char *zahl, size_t zn, char *kurz, size_t kn)
{
	if (kurz && kn > 0) snprintf(kurz, kn, "%s", einheit_kurz(e));
	if (!zahl || zn == 0) return;

	bool neg = gramm < 0;
	int32_t betrag = neg ? -gramm : gramm;
	const char *vor = neg ? MINUS_ZEICHEN : "";

	switch (e) {
	case EINHEIT_KG:
		snprintf(zahl, zn, "%s%ld,%03ld", vor, (long)(betrag / 1000), (long)(betrag % 1000));
		break;
	case EINHEIT_ML_WASSER:
		snprintf(zahl, zn, "%s%ld", vor, (long)betrag);
		break;
	case EINHEIT_ML_MILCH: {
		long ml = (long)llround((double)betrag / DICHTE_MILCH);
		if (ml == 0) vor = "";
		snprintf(zahl, zn, "%s%ld", vor, ml);
		break;
	}
	case EINHEIT_OZ: {
		long zehntel = (long)llround(((double)betrag / GRAMM_JE_OZ) * 10.0);
		if (zehntel == 0) vor = "";
		snprintf(zahl, zn, "%s%ld,%ld", vor, zehntel / 10, zehntel % 10);
		break;
	}
	case EINHEIT_G:
	default:
		snprintf(zahl, zn, "%s%ld", vor, (long)betrag);
		break;
	}
}

const char *einheit_name(einheit_t e)
{
	switch (e) {
	case EINHEIT_G: return "Gramm (g)";
	case EINHEIT_KG: return "Kilogramm (kg)";
	case EINHEIT_ML_WASSER: return "Wasser (ml)";
	case EINHEIT_ML_MILCH: return "Milch (ml)";
	case EINHEIT_OZ: return "Unzen (oz)";
	default: return "Gramm (g)";
	}
}

const char *einheit_kurz(einheit_t e)
{
	switch (e) {
	case EINHEIT_KG: return "kg";
	case EINHEIT_ML_WASSER:
	case EINHEIT_ML_MILCH: return "ml";
	case EINHEIT_OZ: return "oz";
	case EINHEIT_G:
	default: return "g";
	}
}

const char *einheit_zusatz(einheit_t e)
{
	switch (e) {
	case EINHEIT_ML_WASSER: return "Wasser";
	case EINHEIT_ML_MILCH: return "Milch";
	default: return "";
	}
}

einheit_t einheit_naechste(einheit_t e, int schritt)
{
	int n = (int)EINHEIT_ANZAHL;
	int i = (((int)e + schritt) % n + n) % n;
	return (einheit_t)i;
}

/* --- Zuwiegen ------------------------------------------------------------ */

void zuwiegen_start(zuwiegen_t *z)
{
	memset(z, 0, sizeof(*z));
	z->aktiv = true;
}

bool zuwiegen_hinzufuegen(zuwiegen_t *z, int32_t gramm)
{
	if (!z->aktiv) zuwiegen_start(z);
	if (gramm <= 0 || z->anzahl >= ZUWIEGEN_MAX) return false;
	z->posten[z->anzahl++] = gramm;
	z->gesamt_g += gramm;
	return true;
}

bool zuwiegen_rueckgaengig(zuwiegen_t *z)
{
	if (!z->aktiv || z->anzahl <= 0) return false;
	z->gesamt_g -= z->posten[--z->anzahl];
	if (z->gesamt_g < 0) z->gesamt_g = 0;
	return true;
}

void zuwiegen_beenden(zuwiegen_t *z)
{
	memset(z, 0, sizeof(*z));
}

int32_t zuwiegen_summe(const zuwiegen_t *z, int32_t aktuell_g)
{
	int32_t s = z->gesamt_g;
	if (aktuell_g > 0) s += aktuell_g;
	return s;
}

/* --- Küchentimer --------------------------------------------------------- */

void timer_init(kuechentimer_t *t)
{
	memset(t, 0, sizeof(*t));
	t->dauer_ms = TIMER_STANDARD_S * 1000;
	t->rest_ms = t->dauer_ms;
}

void timer_stellen(kuechentimer_t *t, int32_t sekunden)
{
	if (sekunden < TIMER_MIN_S) sekunden = TIMER_MIN_S;
	if (sekunden > TIMER_MAX_S) sekunden = TIMER_MAX_S;
	t->laeuft = false;
	t->abgelaufen = false;
	t->dauer_ms = sekunden * 1000;
	t->rest_ms = t->dauer_ms;
}

void timer_aendern(kuechentimer_t *t, int schritte)
{
	if (schritte == 0) return;
	int32_t s = (t->rest_ms + 500) / 1000;
	int dir = schritte > 0 ? 1 : -1;
	int anzahl = schritte > 0 ? schritte : -schritte;
	for (int i = 0; i < anzahl; i++) {
		int32_t schritt_s;
		if (s < 120 || (s == 120 && dir < 0)) schritt_s = 15;
		else if (s < 600 || (s == 600 && dir < 0)) schritt_s = 30;
		else schritt_s = 60;
		/* Auf saubere Rasterwerte einrasten. */
		int32_t neu = s + dir * schritt_s;
		if (dir > 0) neu = ((s / schritt_s) + 1) * schritt_s;
		else neu = (((s - 1) / schritt_s)) * schritt_s;
		if (neu < TIMER_MIN_S) neu = TIMER_MIN_S;
		if (neu > TIMER_MAX_S) neu = TIMER_MAX_S;
		s = neu;
	}
	timer_stellen(t, s);
}

void timer_start_pause(kuechentimer_t *t, uint32_t jetzt_ms)
{
	if (t->abgelaufen) {
		t->abgelaufen = false;
		t->rest_ms = t->dauer_ms;
		t->laeuft = true;
		t->aktiv = true;
		t->bezug_ms = jetzt_ms;
		return;
	}
	if (t->laeuft) {
		timer_takt(t, jetzt_ms);
		t->laeuft = false;
	} else {
		if (t->rest_ms <= 0) t->rest_ms = t->dauer_ms;
		t->laeuft = true;
		t->aktiv = true;
		t->bezug_ms = jetzt_ms;
	}
}

void timer_takt(kuechentimer_t *t, uint32_t jetzt_ms)
{
	if (!t->laeuft) return;
	uint32_t vergangen = jetzt_ms - t->bezug_ms;
	t->bezug_ms = jetzt_ms;
	if ((int32_t)vergangen >= t->rest_ms) {
		t->rest_ms = 0;
		t->laeuft = false;
		t->abgelaufen = true;
		t->aktiv = true;
	} else {
		t->rest_ms -= (int32_t)vergangen;
	}
}

void timer_loeschen(kuechentimer_t *t)
{
	int32_t dauer = t->dauer_ms > 0 ? t->dauer_ms : TIMER_STANDARD_S * 1000;
	memset(t, 0, sizeof(*t));
	t->dauer_ms = dauer;
	t->rest_ms = dauer;
}

void timer_quittieren(kuechentimer_t *t)
{
	if (t->abgelaufen) timer_loeschen(t);
}

/* --- Stückzählen --------------------------------------------------------- */

const int STUECK_REFERENZEN[4] = {5, 10, 20, 50};

void stueck_init(stueck_t *s)
{
	memset(s, 0, sizeof(*s));
	s->referenz = 10;
}

bool stueck_einmessen(stueck_t *s, int referenz, float gewicht_g)
{
	if (referenz <= 0 || gewicht_g < 1.0f) return false;
	float einzel = gewicht_g / (float)referenz;
	if (einzel < 0.2f) return false;
	s->referenz = referenz;
	s->einzel_g = einzel;
	s->aktiv = true;
	return true;
}

int32_t stueck_berechnen(const stueck_t *s, float gewicht_g)
{
	if (!s->aktiv || !(s->einzel_g > 0.0f) || gewicht_g <= 0.0f) return 0;
	return (int32_t)lroundf(gewicht_g / s->einzel_g);
}

void stueck_beenden(stueck_t *s)
{
	int ref = s->referenz > 0 ? s->referenz : 10;
	memset(s, 0, sizeof(*s));
	s->referenz = ref;
}

/* --- Bäckerprozente ------------------------------------------------------ */

void baecker_init(baecker_t *b)
{
	memset(b, 0, sizeof(*b));
	b->basis_g = 500;
}

bool baecker_setzen(baecker_t *b, int32_t basis_g)
{
	if (basis_g < BAECKER_MIN_G || basis_g > BAECKER_MAX_G) return false;
	b->basis_g = basis_g;
	b->aktiv = true;
	return true;
}

float baecker_prozent(const baecker_t *b, int32_t gramm)
{
	if (!b->aktiv || b->basis_g <= 0) return 0.0f;
	return (float)gramm * 100.0f / (float)b->basis_g;
}

void baecker_beenden(baecker_t *b)
{
	int32_t basis = b->basis_g >= BAECKER_MIN_G ? b->basis_g : 500;
	memset(b, 0, sizeof(*b));
	b->basis_g = basis;
}

/* --- Belegbare Kürzel und Gesten ----------------------------------------- */

void kuerzel_standard(uint8_t belegung[AUSLOESER_ANZAHL])
{
	belegung[AUSLOESER_KNOPF_KURZ] = AKTION_TARA;
	belegung[AUSLOESER_KNOPF_LANG] = AKTION_AN_STYR;
	belegung[AUSLOESER_DREHEN] = AKTION_AUSWAHL;
	belegung[AUSLOESER_DOPPELDIPP] = AKTION_HALTEN;
	belegung[AUSLOESER_WISCHEN_LINKS] = AKTION_EINHEIT;
	belegung[AUSLOESER_WISCHEN_RECHTS] = AKTION_ZUWIEGEN;
	belegung[AUSLOESER_WISCHEN_OBEN] = AKTION_WERKZEUGE;
	belegung[AUSLOESER_WISCHEN_UNTEN] = AKTION_TIMER;
}

static bool aktion_erlaubt(ausloeser_t ausloeser, aktion_t aktion)
{
	if (aktion >= AKTION_ANZAHL) return false;
	/* Helligkeit ergibt nur beim Drehen Sinn. */
	if ((aktion == AKTION_HELLIGKEIT || aktion == AKTION_AUSWAHL) && ausloeser != AUSLOESER_DREHEN) return false;
	return true;
}

void kuerzel_pruefen(uint8_t belegung[AUSLOESER_ANZAHL])
{
	uint8_t std[AUSLOESER_ANZAHL];
	kuerzel_standard(std);
	for (int i = 0; i < AUSLOESER_ANZAHL; i++) {
		if (!aktion_erlaubt((ausloeser_t)i, (aktion_t)belegung[i])) belegung[i] = std[i];
	}
}

const char *ausloeser_name(ausloeser_t a)
{
	switch (a) {
	case AUSLOESER_KNOPF_KURZ: return "Knopf kurz";
	case AUSLOESER_KNOPF_LANG: return "Knopf lang";
	case AUSLOESER_DREHEN: return "Drehen";
	case AUSLOESER_DOPPELDIPP: return "Doppeltipp";
	case AUSLOESER_WISCHEN_LINKS: return "Wischen links";
	case AUSLOESER_WISCHEN_RECHTS: return "Wischen rechts";
	case AUSLOESER_WISCHEN_OBEN: return "Wischen oben";
	case AUSLOESER_WISCHEN_UNTEN: return "Wischen unten";
	default: return "";
	}
}

const char *aktion_name(aktion_t a)
{
	switch (a) {
	case AKTION_KEINE: return "Aus";
	case AKTION_TARA: return "Tara";
	case AKTION_EINHEIT: return "Einheit";
	case AKTION_HALTEN: return "Wert halten";
	case AKTION_AN_STYR: return "An Styr senden";
	case AKTION_WERKZEUGE: return "Werkzeuge";
	case AKTION_TIMER: return "K\xC3\xBC" "chentimer";
	case AKTION_ZIEL: return "Zielgewicht";
	case AKTION_ZUWIEGEN: return "Zuwiegen";
	case AKTION_STUECK: return "St\xC3\xBC" "ckz\xC3\xA4hlen";
	case AKTION_BAECKER: return "B\xC3\xA4" "ckerprozente";
	case AKTION_ENTDECKEN: return "Entdecken";
	case AKTION_STUMM: return "Stummschaltung";
	case AKTION_EINSTELLUNGEN: return "Einstellungen";
	case AKTION_HELLIGKEIT: return "Helligkeit";
	case AKTION_AUSWAHL: return "Auswahl";
	case AKTION_AUFNEHMEN: return "Aufnehmen";
	default: return "";
	}
}

const char *ausloeser_schluessel(ausloeser_t a)
{
	switch (a) {
	case AUSLOESER_KNOPF_KURZ: return "knopf_kurz";
	case AUSLOESER_KNOPF_LANG: return "knopf_lang";
	case AUSLOESER_DREHEN: return "drehen";
	case AUSLOESER_DOPPELDIPP: return "doppeltipp";
	case AUSLOESER_WISCHEN_LINKS: return "wischen_links";
	case AUSLOESER_WISCHEN_RECHTS: return "wischen_rechts";
	case AUSLOESER_WISCHEN_OBEN: return "wischen_oben";
	case AUSLOESER_WISCHEN_UNTEN: return "wischen_unten";
	default: return "";
	}
}

const char *aktion_schluessel(aktion_t a)
{
	switch (a) {
	case AKTION_KEINE: return "keine";
	case AKTION_TARA: return "tara";
	case AKTION_EINHEIT: return "einheit";
	case AKTION_HALTEN: return "halten";
	case AKTION_AN_STYR: return "an_styr";
	case AKTION_WERKZEUGE: return "werkzeuge";
	case AKTION_TIMER: return "timer";
	case AKTION_ZIEL: return "ziel";
	case AKTION_ZUWIEGEN: return "zuwiegen";
	case AKTION_STUECK: return "stueck";
	case AKTION_BAECKER: return "baecker";
	case AKTION_ENTDECKEN: return "entdecken";
	case AKTION_STUMM: return "stumm";
	case AKTION_EINSTELLUNGEN: return "einstellungen";
	case AKTION_HELLIGKEIT: return "helligkeit";
	case AKTION_AUSWAHL: return "auswahl";
	case AKTION_AUFNEHMEN: return "aufnehmen";
	default: return "keine";
	}
}

aktion_t kuerzel_naechste_aktion(ausloeser_t ausloeser, aktion_t aktuell, int schritt)
{
	if (schritt == 0) return aktuell;
	int dir = schritt > 0 ? 1 : -1;
	int schritte = schritt > 0 ? schritt : -schritt;
	int a = (int)aktuell;
	for (int s = 0; s < schritte; s++) {
		for (int versuch = 0; versuch < (int)AKTION_ANZAHL; versuch++) {
			a = (a + dir + (int)AKTION_ANZAHL) % (int)AKTION_ANZAHL;
			if (aktion_erlaubt(ausloeser, (aktion_t)a)) break;
		}
	}
	return (aktion_t)a;
}

size_t kuerzel_schreiben(const uint8_t belegung[AUSLOESER_ANZAHL], char *aus, size_t groesse)
{
	size_t pos = 0;
	for (int i = 0; i < AUSLOESER_ANZAHL; i++) {
		int n = snprintf(aus + pos, pos < groesse ? groesse - pos : 0, "%s=%s\n",
		                 ausloeser_schluessel((ausloeser_t)i), aktion_schluessel((aktion_t)belegung[i]));
		if (n < 0) break;
		pos += (size_t)n;
	}
	return pos;
}

void kuerzel_lesen(const char *text, uint8_t belegung[AUSLOESER_ANZAHL])
{
	kuerzel_standard(belegung);
	if (!text) return;
	const char *p = text;
	while (*p) {
		const char *zeile = p;
		while (*p && *p != '\n' && *p != '\r') p++;
		size_t len = (size_t)(p - zeile);
		while (*p == '\n' || *p == '\r') p++;
		const char *eq = memchr(zeile, '=', len);
		if (!eq) continue;
		size_t klen = (size_t)(eq - zeile);
		const char *val = eq + 1;
		size_t vlen = len - klen - 1;
		for (int i = 0; i < AUSLOESER_ANZAHL; i++) {
			const char *k = ausloeser_schluessel((ausloeser_t)i);
			if (strlen(k) == klen && memcmp(zeile, k, klen) == 0) {
				for (int j = 0; j < AKTION_ANZAHL; j++) {
					const char *v = aktion_schluessel((aktion_t)j);
					if (strlen(v) == vlen && memcmp(val, v, vlen) == 0 &&
					    aktion_erlaubt((ausloeser_t)i, (aktion_t)j)) {
						belegung[i] = (uint8_t)j;
						break;
					}
				}
				break;
			}
		}
	}
}
