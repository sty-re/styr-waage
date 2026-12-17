/*
 * Der Filter gegen die Zahlen aus docs/anforderungen.md, mit erzeugten
 * Verläufen bei 80 Messungen je Sekunde:
 *
 * - Einschütten: Verzug der angezeigten Zahl höchstens 150 ms.
 * - Ruhe: Rauschen des Werts Spitze zu Spitze höchstens 0,3 g, die
 *   letzte Stelle steht, bei Rohrauschen von gut 1 g Spitze zu Spitze.
 * - Einschwingen: 0,5 s nach dem Ende einer Laständerung innerhalb ±1 g.
 * - Stabil: 0,5 s unter 1 g Bewegung.
 */
#include "../filter.h"
#include "pruefen.h"

#define TAKT 80.0
#define DT (1.0 / TAKT)
/* Streuung des Rohrauschens. Über 10 s ergibt das gut 1 g Spitze zu
 * Spitze; rausch_spanne() prüft das mit. */
#define SIGMA 0.17

typedef struct {
	filter_t f;
	anzeige_t a;
	zufall_t z;
	int32_t gramm;
} pruefling_t;

static void anfangen(pruefling_t *p, uint64_t saat)
{
	filter_param_t par = filter_standard((float)TAKT);
	filter_start(&p->f, &par);
	anzeige_start(&p->a, 0.25f);
	zufall_start(&p->z, saat);
}

static float schritt(pruefling_t *p, double wahr)
{
	float y = filter_messung(&p->f, (float)(wahr + SIGMA * zufall_normal(&p->z)));
	p->gramm = anzeige_runden(&p->a, y, filter_stabil(&p->f));
	return y;
}

static void halten(pruefling_t *p, double wert, double sekunden)
{
	for (int i = 0; i < (int)(sekunden * TAKT); i++) schritt(p, wert);
}

static void rausch_spanne(void)
{
	zufall_t z;
	zufall_start(&z, 1);
	double lo = 1e9, hi = -1e9;
	for (int i = 0; i < (int)(10 * TAKT); i++) {
		double r = SIGMA * zufall_normal(&z);
		if (r < lo) lo = r;
		if (r > hi) hi = r;
	}
	pruef_wert("Rohrauschen Spitze zu Spitze über 10 s", hi - lo, "g");
	PRUEFE(hi - lo >= 1.0);
}

static void ruhe_rauschen(void)
{
	pruefling_t p;
	anfangen(&p, 2);
	halten(&p, 250.0, 2.0);
	float lo = 1e9f, hi = -1e9f;
	int32_t erste = p.gramm;
	int wechsel = 0;
	for (int i = 0; i < (int)(600 * TAKT); i++) {
		float y = schritt(&p, 250.0);
		if (y < lo) lo = y;
		if (y > hi) hi = y;
		if (p.gramm != erste) wechsel++;
	}
	pruef_wert("Rauschen nach Filter, Spitze zu Spitze über 10 min", hi - lo, "g");
	PRUEFE_HOECHSTENS(hi - lo, 0.3);
	PRUEFE_GLEICH(wechsel, 0);
	PRUEFE_GLEICH(erste, 250);
}

static void letzte_stelle_steht_auf_der_kante(void)
{
	/* Der ungünstigste Fall: das Gewicht liegt genau zwischen zwei Zahlen. */
	pruefling_t p;
	anfangen(&p, 3);
	halten(&p, 120.5, 2.0);
	int32_t erste = p.gramm;
	int wechsel = 0;
	for (int i = 0; i < (int)(120 * TAKT); i++) {
		schritt(&p, 120.5);
		if (p.gramm != erste) wechsel++;
	}
	PRUEFE_GLEICH(wechsel, 0);
	PRUEFE(erste == 120 || erste == 121);
}

static void sprung_schwingt_ein(void)
{
	pruefling_t p;
	anfangen(&p, 4);
	halten(&p, 0.0, 2.0);
	/* Ab dem Sprung: erste Messung, nach der der Wert dauerhaft innerhalb
	 * ±1 g bleibt. */
	int letzte_ausserhalb = 0;
	for (int i = 0; i < (int)(3 * TAKT); i++) {
		float y = schritt(&p, 500.0);
		if (fabsf(y - 500.0f) > 1.0f || labs(p.gramm - 500) > 1) letzte_ausserhalb = i + 1;
	}
	double s = letzte_ausserhalb * DT;
	pruef_wert("Sprung 0 auf 500 g, innerhalb ±1 g nach", s * 1000, "ms");
	PRUEFE_HOECHSTENS(s, 0.5);
}

/* Verzug der Zahl: Für jede Zahl N die Zeit zwischen dem Moment, ab dem
 * eine ideale Waage N zeigen würde (Gewicht erreicht N - 0,5 g), und dem
 * Moment, ab dem die Waage N oder mehr zeigt. Der Verzug des Werts ist
 * der Rückstand des gefilterten Werts geteilt durch die Rate. */
#define RAMPE_ZIEL 500
static double rampe_verzug(double rate, uint64_t saat, double *verzug_zahl)
{
	pruefling_t p;
	anfangen(&p, saat);
	halten(&p, 0.0, 1.0);
	static int ideal[RAMPE_ZIEL + 2], ist[RAMPE_ZIEL + 2];
	for (int k = 0; k <= RAMPE_ZIEL + 1; k++) ideal[k] = ist[k] = -1;
	double max_verzug = 0;
	int n = (int)(RAMPE_ZIEL / rate * TAKT);
	for (int i = 1; i <= n + (int)TAKT; i++) {
		double wahr = i <= n ? rate * i * DT : RAMPE_ZIEL;
		float y = schritt(&p, wahr);
		for (int k = 1; k <= RAMPE_ZIEL; k++) {
			if (ideal[k] < 0 && wahr >= k - 0.5) ideal[k] = i;
			if (ist[k] < 0 && p.gramm >= k) ist[k] = i;
		}
		if (i <= n && i * DT >= 0.3) {
			double v = (wahr - y) / rate;
			if (v > max_verzug) max_verzug = v;
		}
	}
	/* Die ersten Gramm fallen in den Anlauf (0,3 s), danach zählt jede Zahl. */
	int ab = (int)(rate * 0.3) + 1;
	int max_zahl = 0;
	for (int k = ab; k <= RAMPE_ZIEL; k++)
		if (ist[k] - ideal[k] > max_zahl) max_zahl = ist[k] - ideal[k];
	*verzug_zahl = max_zahl * DT;
	return max_verzug;
}

static void einschuetten_50g_s(void)
{
	double zahl, v = rampe_verzug(50.0, 5, &zahl);
	pruef_wert("Einschütten 50 g/s, größter Verzug des Werts", v * 1000, "ms");
	pruef_wert("Einschütten 50 g/s, größter Verzug der Zahl", zahl * 1000, "ms");
	PRUEFE_HOECHSTENS(zahl, 0.150);
}

static void einschuetten_langsam(void)
{
	/* Von Rieseln bis Kippen. Unter 2 g/s bewegt sich der Wert in 0,5 s
	 * um weniger als 1 g und gilt damit als stabil (anforderungen.md), die
	 * Hysterese der Ruhe greift. Dort zählt, dass die Zahl höchstens 1 g
	 * hinterherhinkt. */
	const double raten[] = {2.0, 5.0, 10.0, 20.0, 100.0, 200.0};
	for (unsigned k = 0; k < sizeof(raten) / sizeof(raten[0]); k++) {
		double zahl;
		rampe_verzug(raten[k], 6 + k, &zahl);
		char was[64];
		snprintf(was, sizeof(was), "Einschütten %.0f g/s, Verzug der Zahl", raten[k]);
		pruef_wert(was, zahl * 1000, "ms");
		if (raten[k] > 2.0) PRUEFE_HOECHSTENS(zahl, 0.150);
		else PRUEFE_HOECHSTENS(zahl * raten[k], 1.0);
	}
}

static void ende_der_rampe(void)
{
	pruefling_t p;
	anfangen(&p, 7);
	halten(&p, 0.0, 1.0);
	for (int i = 1; i <= (int)(10 * TAKT); i++) schritt(&p, 50.0 * i * DT);
	int letzte_ausserhalb = 0;
	for (int i = 0; i < (int)(3 * TAKT); i++) {
		float y = schritt(&p, 500.0);
		if (fabsf(y - 500.0f) > 1.0f || labs(p.gramm - 500) > 1) letzte_ausserhalb = i + 1;
	}
	pruef_wert("Ende der Rampe, innerhalb ±1 g nach", letzte_ausserhalb * DT * 1000, "ms");
	PRUEFE_HOECHSTENS(letzte_ausserhalb * DT, 0.5);
}

static void ausreisser(void)
{
	pruefling_t p;
	anfangen(&p, 8);
	halten(&p, 300.0, 2.0);
	int32_t erste = p.gramm;
	float lo = 1e9f, hi = -1e9f;
	int wechsel = 0;
	for (int i = 0; i < (int)(20 * TAKT); i++) {
		double x = 300.0;
		if (i % 40 == 0) x += 80.0;                       /* einzelner Ausreißer */
		if (i % 400 == 200 || i % 400 == 201) x -= 120.0; /* zwei hintereinander */
		float y = filter_messung(&p.f, (float)(x + SIGMA * zufall_normal(&p.z)));
		p.gramm = anzeige_runden(&p.a, y, filter_stabil(&p.f));
		if (y < lo) lo = y;
		if (y > hi) hi = y;
		if (p.gramm != erste) wechsel++;
	}
	pruef_wert("Ausreißer, Spitze zu Spitze des Werts", hi - lo, "g");
	PRUEFE_HOECHSTENS(hi - lo, 0.3);
	PRUEFE_GLEICH(wechsel, 0);
}

/* Eine Schüssel wird hart abgesetzt: Sprung mit gedämpfter Schwingung. */
static double stoss(double t, double hoehe, double ausschlag)
{
	if (t < 0) return 0;
	return hoehe + ausschlag * exp(-t / 0.06) * sin(2 * 3.14159265358979 * 18.0 * t);
}

static void stoss_beim_absetzen(void)
{
	pruefling_t p;
	anfangen(&p, 9);
	halten(&p, 0.0, 1.0);
	int letzte_ausserhalb = 0;
	for (int i = 0; i < (int)(3 * TAKT); i++) {
		double t = i * DT;
		float y = schritt(&p, stoss(t, 800.0, 300.0));
		if (fabsf(y - 800.0f) > 1.0f || labs(p.gramm - 800) > 1) letzte_ausserhalb = i + 1;
	}
	pruef_wert("Schüssel hart abgesetzt, innerhalb ±1 g nach", letzte_ausserhalb * DT * 1000, "ms");
	PRUEFE_HOECHSTENS(letzte_ausserhalb * DT, 0.5);
}

static void stoss_gegen_den_tisch(void)
{
	/* Ein Klopfen ohne Laständerung: danach dieselbe Zahl. */
	pruefling_t p;
	anfangen(&p, 10);
	halten(&p, 412.0, 2.0);
	int32_t vorher = p.gramm;
	int letzte_ausserhalb = 0;
	for (int i = 0; i < (int)(2 * TAKT); i++) {
		double t = i * DT;
		float y = schritt(&p, 412.0 + 40.0 * exp(-t / 0.04) * sin(2 * 3.14159265358979 * 25.0 * t));
		if (fabsf(y - 412.0f) > 1.0f) letzte_ausserhalb = i + 1;
	}
	PRUEFE_GLEICH(vorher, 412);
	PRUEFE_GLEICH(p.gramm, 412);
	PRUEFE_HOECHSTENS(letzte_ausserhalb * DT, 0.5);
}

static void stabil_nach_halber_sekunde(void)
{
	pruefling_t p;
	anfangen(&p, 11);
	halten(&p, 0.0, 2.0);
	PRUEFE(filter_stabil(&p.f));
	/* Beim Einschütten nie stabil, sobald sich 1 g bewegt hat. */
	int stabil_waehrend = 0;
	for (int i = 1; i <= (int)(4 * TAKT); i++) {
		schritt(&p, 50.0 * i * DT);
		if (i * DT > 0.1 && filter_stabil(&p.f)) stabil_waehrend++;
	}
	PRUEFE_GLEICH(stabil_waehrend, 0);
	/* Danach stabil, sobald 0,5 s Ruhe waren, nicht viel später. */
	int bis_stabil = -1;
	for (int i = 0; i < (int)(3 * TAKT); i++) {
		schritt(&p, 200.0);
		if (filter_stabil(&p.f)) {
			bis_stabil = i + 1;
			break;
		}
	}
	pruef_wert("Ende der Bewegung bis stabil", bis_stabil * DT * 1000, "ms");
	PRUEFE(bis_stabil > 0);
	PRUEFE_HOECHSTENS(bis_stabil * DT, 1.0);
	PRUEFE(bis_stabil * DT >= 0.5);
}

static void stabil_auch_mit_rauschen(void)
{
	pruefling_t p;
	anfangen(&p, 12);
	halten(&p, 1000.0, 2.0);
	int unstabil = 0;
	for (int i = 0; i < (int)(60 * TAKT); i++) {
		schritt(&p, 1000.0);
		if (!filter_stabil(&p.f)) unstabil++;
	}
	PRUEFE_GLEICH(unstabil, 0);
}

static void anderer_takt(void)
{
	/* Bei 40 Messungen/s (das Minimum laut anforderungen.md) bleibt die
	 * Rampe innerhalb von 150 ms. */
	filter_param_t par = filter_standard(40.0f);
	filter_t f;
	anzeige_t a;
	zufall_t z;
	filter_start(&f, &par);
	anzeige_start(&a, 0.25f);
	zufall_start(&z, 13);
	for (int i = 0; i < 40; i++) anzeige_runden(&a, filter_messung(&f, (float)(SIGMA * zufall_normal(&z))), filter_stabil(&f));
	double max = 0;
	for (int i = 1; i <= 400; i++) {
		double wahr = 50.0 * i / 40.0;
		int32_t g = anzeige_runden(&a, filter_messung(&f, (float)(wahr + SIGMA * zufall_normal(&z))), filter_stabil(&f));
		if (i >= 12 && (wahr - g) / 50.0 > max) max = (wahr - g) / 50.0;
	}
	pruef_wert("40 Messungen/s, Verzug der Zahl bei 50 g/s", max * 1000, "ms");
	PRUEFE_HOECHSTENS(max, 0.150);
}

int main(void)
{
	LAUF(rausch_spanne);
	LAUF(ruhe_rauschen);
	LAUF(letzte_stelle_steht_auf_der_kante);
	LAUF(sprung_schwingt_ein);
	LAUF(einschuetten_50g_s);
	LAUF(einschuetten_langsam);
	LAUF(ende_der_rampe);
	LAUF(ausreisser);
	LAUF(stoss_beim_absetzen);
	LAUF(stoss_gegen_den_tisch);
	LAUF(stabil_nach_halber_sekunde);
	LAUF(stabil_auch_mit_rauschen);
	LAUF(anderer_takt);
	return pruef_ende("test_filter");
}
