/*
 * Der Filter gegen die Zahlen aus docs/anforderungen.md, mit erzeugten
 * Verläufen. Alles läuft zweimal:
 *
 * - 80 Messungen/s, nur der Filter (die Vorgabe für den Filter).
 * - 40 Messungen/s mit einem Nachbau des Digitalfilters im CS1237
 *   (docs/bauteile.md): Jeder Wert ist der Mittelwert über eine
 *   Wandlungszeit, dazu ein Filter über drei Wandlungen (Einschwingen nach
 *   drei Wandlungen, Datenblatt S. 13). Das ist die Kette im Gerät.
 *
 * Grenzen:
 * - Einschütten: Verzug der angezeigten Zahl höchstens 150 ms.
 * - Ruhe: Rauschen des Werts Spitze zu Spitze höchstens 0,3 g, die
 *   letzte Stelle steht, bei Rohrauschen von gut 1 g Spitze zu Spitze.
 * - Einschwingen: 0,5 s nach dem Ende einer Laständerung innerhalb ±1 g.
 * - Stabil: 0,5 s unter 1 g Bewegung.
 */
#include "../filter.h"
#include "pruefen.h"

#include <stdlib.h>

/* Streuung des Rohrauschens. Über 10 s ergibt das gut 1 g Spitze zu
 * Spitze; rausch_spanne() prüft das mit. */
#define SIGMA 0.17
#define PI 3.14159265358979

static double takt = 80.0;
static bool mit_wandler = false;
#define DT (1.0 / takt)

typedef struct {
	filter_t f;
	anzeige_t a;
	zufall_t z;
	int32_t gramm;
	double w_alt;        /* Gewicht bei der vorigen Messung */
	double b1, b2;       /* vorige Mittelwerte je Wandlungszeit */
} pruefling_t;

static void anfangen(pruefling_t *p, uint64_t saat)
{
	filter_param_t par = filter_standard((float)takt);
	filter_start(&p->f, &par);
	anzeige_start(&p->a, 0.25f);
	zufall_start(&p->z, saat);
	p->w_alt = p->b1 = p->b2 = 0.0;
}

/* Was der Wandler liefert, wenn das Gewicht bis jetzt "wahr" war. */
static double wandler(pruefling_t *p, double wahr, bool erste)
{
	if (erste) p->w_alt = p->b1 = p->b2 = wahr;
	if (!mit_wandler) return wahr;
	double b = 0.5 * (p->w_alt + wahr); /* Mittel über die Wandlungszeit */
	double y = (b + 4.0 * p->b1 + p->b2) / 6.0;
	p->b2 = p->b1;
	p->b1 = b;
	p->w_alt = wahr;
	return y;
}

static float roh_schritt(pruefling_t *p, double wahr, double stoerung)
{
	double x = wandler(p, wahr, !p->f.bereit) + stoerung + SIGMA * zufall_normal(&p->z);
	float y = filter_messung(&p->f, (float)x);
	p->gramm = anzeige_runden(&p->a, y, filter_ruhig(&p->f));
	return y;
}

static float schritt(pruefling_t *p, double wahr)
{
	return roh_schritt(p, wahr, 0.0);
}

static void halten(pruefling_t *p, double wert, double sekunden)
{
	for (int i = 0; i < (int)(sekunden * takt); i++) schritt(p, wert);
}

static void rausch_spanne(void)
{
	zufall_t z;
	zufall_start(&z, 1);
	double lo = 1e9, hi = -1e9;
	for (int i = 0; i < 800; i++) {
		double r = SIGMA * zufall_normal(&z);
		if (r < lo) lo = r;
		if (r > hi) hi = r;
	}
	pruef_wert("Rohrauschen Spitze zu Spitze über 800 Messungen", hi - lo, "g");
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
	for (int i = 0; i < (int)(600 * takt); i++) {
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
	for (int i = 0; i < (int)(120 * takt); i++) {
		schritt(&p, 120.5);
		if (p.gramm != erste) wechsel++;
	}
	PRUEFE_GLEICH(wechsel, 0);
	PRUEFE(erste == 120 || erste == 121);
}

/* Zeit ab der Änderung, bis Wert und Zahl dauerhaft innerhalb ±1 g liegen. */
static double einschwingen(pruefling_t *p, double ziel, double (*verlauf)(double t), double dauer)
{
	int letzte_ausserhalb = 0;
	for (int i = 0; i < (int)(dauer * takt); i++) {
		float y = schritt(p, verlauf((i + 1) * DT));
		if (fabsf(y - (float)ziel) > 1.0f || labs(p->gramm - (long)ziel) > 1) letzte_ausserhalb = i + 1;
	}
	return letzte_ausserhalb * DT;
}

static double sprung_500(double t)
{
	(void)t;
	return 500.0;
}

static void sprung_schwingt_ein(void)
{
	pruefling_t p;
	anfangen(&p, 4);
	halten(&p, 0.0, 2.0);
	double s = einschwingen(&p, 500.0, sprung_500, 3.0);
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
	int n = (int)(RAMPE_ZIEL / rate * takt);
	for (int i = 1; i <= n + (int)takt; i++) {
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
	/* Von Rieseln bis Kippen. Ab 10 g/s gilt die Grenze von 150 ms. Beim
	 * Rieseln darunter zählt der Rückstand: höchstens 1 g, also eine
	 * Stelle. Dort bestimmt das Rauschen, wann die nächste Zahl kommt. */
	const double raten[] = {2.0, 5.0, 10.0, 20.0, 100.0, 200.0};
	for (unsigned k = 0; k < sizeof(raten) / sizeof(raten[0]); k++) {
		double zahl;
		rampe_verzug(raten[k], 6 + k, &zahl);
		char was[64];
		snprintf(was, sizeof(was), "Einschütten %.0f g/s, Verzug der Zahl", raten[k]);
		pruef_wert(was, zahl * 1000, "ms");
		if (raten[k] >= 10.0) PRUEFE_HOECHSTENS(zahl, 0.150);
		else PRUEFE_HOECHSTENS(zahl * raten[k], 1.0);
	}
}

static void rieseln_ohne_rueckschritt(void)
{
	/* Beim langsamen Einschütten liegt der Wert lange auf der Kante
	 * zwischen zwei Zahlen. Die Zahl darf dabei nie eine Stelle
	 * zurückspringen, auch nicht über viele Läufe. */
	const double raten[] = {1.0, 2.0, 3.0, 5.0, 10.0};
	int rueck = 0;
	for (unsigned k = 0; k < sizeof(raten) / sizeof(raten[0]); k++) {
		for (uint64_t saat = 0; saat < 10; saat++) {
			pruefling_t p;
			anfangen(&p, 40 + 10 * k + saat);
			halten(&p, 0.0, 1.0);
			int n = (int)(150.0 / raten[k] * takt);
			for (int i = 1; i <= n; i++) {
				int32_t vorher = p.gramm;
				schritt(&p, raten[k] * i * DT);
				if (p.gramm < vorher) rueck++;
			}
		}
	}
	PRUEFE_GLEICH(rueck, 0);
}

static void ende_der_rampe(void)
{
	pruefling_t p;
	anfangen(&p, 7);
	halten(&p, 0.0, 1.0);
	for (int i = 1; i <= (int)(10 * takt); i++) schritt(&p, 50.0 * i * DT);
	double s = einschwingen(&p, 500.0, sprung_500, 3.0);
	pruef_wert("Ende der Rampe, innerhalb ±1 g nach", s * 1000, "ms");
	PRUEFE_HOECHSTENS(s, 0.5);
}

static void ausreisser(void)
{
	/* Einzelne Störungen auf der Leitung, bei fünf Werten im Median auch
	 * zwei hintereinander. */
	pruefling_t p;
	anfangen(&p, 8);
	halten(&p, 300.0, 2.0);
	int32_t erste = p.gramm;
	float lo = 1e9f, hi = -1e9f;
	int wechsel = 0;
	int je = (int)(takt / 2);
	for (int i = 0; i < (int)(20 * takt); i++) {
		double stoerung = 0.0;
		if (i % je == 0) stoerung = 80.0;
		if (p.f.p.median == 5 && (i % (10 * je) == 5 * je - 1 || i % (10 * je) == 5 * je)) stoerung = -120.0;
		float y = roh_schritt(&p, 300.0, stoerung);
		if (y < lo) lo = y;
		if (y > hi) hi = y;
		if (p.gramm != erste) wechsel++;
	}
	pruef_wert("Ausreißer, Spitze zu Spitze des Werts", hi - lo, "g");
	PRUEFE_HOECHSTENS(hi - lo, 0.3);
	PRUEFE_GLEICH(wechsel, 0);
}

/* Eine Schüssel wird hart abgesetzt: Sprung mit gedämpfter Schwingung. */
static double stoss_absetzen(double t)
{
	return 800.0 + 300.0 * exp(-t / 0.06) * sin(2 * PI * 18.0 * t);
}

static void stoss_beim_absetzen(void)
{
	pruefling_t p;
	anfangen(&p, 9);
	halten(&p, 0.0, 1.0);
	double s = einschwingen(&p, 800.0, stoss_absetzen, 3.0);
	pruef_wert("Schüssel hart abgesetzt, innerhalb ±1 g nach", s * 1000, "ms");
	PRUEFE_HOECHSTENS(s, 0.5);
}

static double klopfen(double t)
{
	return 412.0 + 40.0 * exp(-t / 0.04) * sin(2 * PI * 25.0 * t);
}

static void stoss_gegen_den_tisch(void)
{
	/* Ein Klopfen ohne Laständerung: danach dieselbe Zahl. */
	pruefling_t p;
	anfangen(&p, 10);
	halten(&p, 412.0, 2.0);
	int32_t vorher = p.gramm;
	double s = einschwingen(&p, 412.0, klopfen, 2.0);
	PRUEFE_GLEICH(vorher, 412);
	PRUEFE_GLEICH(p.gramm, 412);
	PRUEFE_HOECHSTENS(s, 0.5);
}

static void stabil_nach_halber_sekunde(void)
{
	pruefling_t p;
	anfangen(&p, 11);
	halten(&p, 0.0, 2.0);
	PRUEFE(filter_stabil(&p.f));
	/* Beim Einschütten nie stabil, sobald sich 1 g bewegt hat. */
	int stabil_waehrend = 0;
	for (int i = 1; i <= (int)(4 * takt); i++) {
		schritt(&p, 50.0 * i * DT);
		if (i * DT > 0.1 && filter_stabil(&p.f)) stabil_waehrend++;
	}
	PRUEFE_GLEICH(stabil_waehrend, 0);
	/* Danach stabil, sobald 0,5 s Ruhe waren, nicht viel später. */
	int bis_stabil = -1;
	for (int i = 0; i < (int)(3 * takt); i++) {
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
	for (int i = 0; i < (int)(60 * takt); i++) {
		schritt(&p, 1000.0);
		if (!filter_stabil(&p.f)) unstabil++;
	}
	PRUEFE_GLEICH(unstabil, 0);
}

static void alle(const char *was)
{
	printf("%s\n", was);
	LAUF(rausch_spanne);
	LAUF(ruhe_rauschen);
	LAUF(letzte_stelle_steht_auf_der_kante);
	LAUF(sprung_schwingt_ein);
	LAUF(einschuetten_50g_s);
	LAUF(einschuetten_langsam);
	LAUF(rieseln_ohne_rueckschritt);
	LAUF(ende_der_rampe);
	LAUF(ausreisser);
	LAUF(stoss_beim_absetzen);
	LAUF(stoss_gegen_den_tisch);
	LAUF(stabil_nach_halber_sekunde);
	LAUF(stabil_auch_mit_rauschen);
}

int main(void)
{
	takt = 80.0;
	mit_wandler = false;
	alle("80 Messungen/s, nur der Filter");
	takt = 40.0;
	mit_wandler = true;
	alle("40 Messungen/s, mit dem Digitalfilter des CS1237");
	return pruef_ende("test_filter");
}
