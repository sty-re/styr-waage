/*
 * Druckdauer des Knopfs gegen die Zeiten der Hardware (kern/knopf.h).
 */
#include "../knopf.h"
#include "pruefen.h"

/* Hält den Knopf von t0 an dauer ms lang, mit Prellen in den ersten 5 ms
 * jeder Flanke, und gibt das erste Ereignis und seine Zeit zurück. */
typedef struct {
	knopf_ereignis_t e;
	uint32_t t;
	int anzahl;
} ergebnis_t;

static ergebnis_t druecken(uint32_t dauer)
{
	knopf_t k;
	knopf_start(&k);
	ergebnis_t r = {KNOPF_NICHTS, 0, 0};
	uint32_t t0 = 1000;
	for (uint32_t t = 0; t < t0 + dauer + 2000; t += 10) {
		bool unten = t >= t0 && t < t0 + dauer;
		if (t == t0 || t == t0 + dauer) unten = !unten; /* Prellen: erster Wert falsch */
		knopf_ereignis_t e = knopf_takt(&k, unten, t);
		if (e != KNOPF_NICHTS) {
			if (r.anzahl == 0) {
				r.e = e;
				r.t = t - t0;
			}
			r.anzahl++;
		}
	}
	return r;
}

static void kurz_beim_loslassen(void)
{
	ergebnis_t r = druecken(200);
	PRUEFE_GLEICH(r.e, KNOPF_KURZ);
	PRUEFE_GLEICH(r.anzahl, 1);
	PRUEFE(r.t >= 200); /* erst nach dem Loslassen */
	PRUEFE_HOECHSTENS(r.t, 200 + KNOPF_ENTPRELLEN_MS + 20);
}

static void prellen_ist_kein_druck(void)
{
	knopf_t k;
	knopf_start(&k);
	int n = 0;
	for (uint32_t t = 0; t < 1000; t += 10) n += knopf_takt(&k, t == 500 || t == 510, t) != KNOPF_NICHTS;
	PRUEFE_GLEICH(n, 0);
}

static void lang_beim_loslassen(void)
{
	ergebnis_t r = druecken(1500);
	PRUEFE_GLEICH(r.e, KNOPF_LANG);
	PRUEFE_GLEICH(r.anzahl, 1);
	PRUEFE(r.t >= 1500);
	r = druecken(KNOPF_LANG_MS - 50);
	PRUEFE_GLEICH(r.e, KNOPF_KURZ);
}

static void aus_beim_halten(void)
{
	ergebnis_t r = druecken(4500);
	PRUEFE_GLEICH(r.e, KNOPF_AUS);
	PRUEFE_GLEICH(r.anzahl, 1); /* das Loslassen zählt nicht noch einmal */
	PRUEFE(r.t >= KNOPF_AUS_MS);
	PRUEFE_HOECHSTENS(r.t, KNOPF_AUS_MS + 20);
	r = druecken(KNOPF_AUS_MS - 100);
	PRUEFE_GLEICH(r.e, KNOPF_LANG);
}

/* Etwas lehnt eine Minute am Knopf: genau einmal "aus", sonst nichts. */
static void dauerdruck_nur_einmal_aus(void)
{
	ergebnis_t r = druecken(60000);
	PRUEFE_GLEICH(r.e, KNOPF_AUS);
	PRUEFE_GLEICH(r.anzahl, 1);
	PRUEFE_HOECHSTENS(r.t, KNOPF_AUS_MS + 20);
}

static void verworfener_druck_zaehlt_nicht(void)
{
	knopf_t k;
	knopf_start(&k);
	knopf_verwerfen(&k);
	int n = 0;
	for (uint32_t t = 0; t < 5000; t += 10) n += knopf_takt(&k, t < 4000, t) != KNOPF_NICHTS;
	PRUEFE_GLEICH(n, 0);
}

/* Die Zeiten der Firmware passen zwischen die der Hardware. */
static void zeiten_passen_zur_hardware(void)
{
	PRUEFE(KNOPF_LANG_MS < KNOPF_AUS_MS);
	/* Ein kurzer Druck schaltet ein: Die Selbsthaltung muss bis PWR_HOLD reichen. */
	PRUEFE_HOECHSTENS(HW_WAECHTER_MS + START_HALTEN_MAX_MS, HW_HALTEN_MIN_MS);
	pruef_wert("Aus nach", KNOPF_AUS_MS, "ms");
	pruef_wert("Aus fertig spätestens", KNOPF_AUS_MS + KNOPF_ENTPRELLEN_MS + KNOPF_AUS_DAUER_MAX_MS, "ms");
}

int main(void)
{
	LAUF(kurz_beim_loslassen);
	LAUF(prellen_ist_kein_druck);
	LAUF(lang_beim_loslassen);
	LAUF(aus_beim_halten);
	LAUF(dauerdruck_nur_einmal_aus);
	LAUF(verworfener_druck_zaehlt_nicht);
	LAUF(zeiten_passen_zur_hardware);
	return pruef_ende("test_knopf");
}
