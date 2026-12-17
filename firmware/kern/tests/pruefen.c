#include "pruefen.h"

int pruef_fehler_jetzt;
static int gelaufen, gescheitert;

void pruef_lauf(const char *name, void (*fn)(void))
{
	pruef_fehler_jetzt = 0;
	printf("  %s\n", name);
	fn();
	gelaufen++;
	if (pruef_fehler_jetzt) gescheitert++;
}

int pruef_ende(const char *datei)
{
	printf("%s: %d Prüfungen, %d gescheitert\n", datei, gelaufen, gescheitert);
	return gescheitert ? 1 : 0;
}

void pruef_wert(const char *was, double wert, const char *einheit)
{
	printf("    = %s: %.3f %s\n", was, wert, einheit);
}

void zufall_start(zufall_t *z, uint64_t saat)
{
	z->s = saat ? saat : 0x9E3779B97F4A7C15ull;
	z->hat_zweiten = 0;
}

double zufall_gleich(zufall_t *z)
{
	/* xorshift64* */
	z->s ^= z->s >> 12;
	z->s ^= z->s << 25;
	z->s ^= z->s >> 27;
	uint64_t r = z->s * 0x2545F4914F6CDD1Dull;
	return (double)(r >> 11) * (1.0 / 9007199254740992.0);
}

double zufall_normal(zufall_t *z)
{
	if (z->hat_zweiten) {
		z->hat_zweiten = 0;
		return z->zweiter;
	}
	double u, v, q;
	do {
		u = 2.0 * zufall_gleich(z) - 1.0;
		v = 2.0 * zufall_gleich(z) - 1.0;
		q = u * u + v * v;
	} while (q >= 1.0 || q == 0.0);
	double f = sqrt(-2.0 * log(q) / q);
	z->zweiter = v * f;
	z->hat_zweiten = 1;
	return u * f;
}
