/*
 * Nullpunkt, Tara, Nachführung, Abgleich, Überlast und Rundung, mit
 * Rohwerten wie vom Wandler: 100 Zählschritte je Gramm, Rauschen wie in
 * test_filter.c.
 */
#include "../waage.h"
#include "pruefen.h"

#define TAKT 80.0
#define SIGMA 0.17

typedef struct {
	waage_t w;
	zufall_t z;
	double faktor_wahr;   /* g je Zählschritt der echten Zelle */
	int32_t null_wahr;    /* Zählschritte der leeren Platte */
} sim_t;

static const abgleich_t GESPEICHERT = {.null_roh = 100000, .faktor = 0.01f, .gueltig = true};

static void sim_start(sim_t *s, const abgleich_t *a, uint64_t saat)
{
	waage_start(&s->w, a, (float)TAKT);
	zufall_start(&s->z, saat);
	s->faktor_wahr = 0.01;
	s->null_wahr = 100000;
}

static void messen(sim_t *s, double gramm)
{
	double roh = s->null_wahr + (gramm + SIGMA * zufall_normal(&s->z)) / s->faktor_wahr;
	waage_messung(&s->w, (int32_t)lround(roh), false);
}

static void halten(sim_t *s, double gramm, double sekunden)
{
	for (int i = 0; i < (int)(sekunden * TAKT); i++) messen(s, gramm);
}

static void einschalten_leer(void)
{
	/* Seit dem Abgleich ist der Nullpunkt um 3 g gewandert. */
	sim_t s;
	sim_start(&s, &GESPEICHERT, 1);
	s.null_wahr += 300;
	int bis_bereit = -1;
	for (int i = 0; i < (int)(2 * TAKT); i++) {
		messen(&s, 0.0);
		if (bis_bereit < 0 && waage_bereit(&s.w)) bis_bereit = i + 1;
	}
	pruef_wert("Einschalten bis zur ersten Zahl", bis_bereit / TAKT * 1000, "ms");
	PRUEFE(bis_bereit > 0);
	PRUEFE_HOECHSTENS(bis_bereit / TAKT, 1.0);
	PRUEFE_GLEICH(s.w.gramm, 0);
	/* Der neue Nullpunkt kann gesichert werden. */
	PRUEFE_NAHE(s.w.abgleich.null_roh, 100300, 30);
}

static void einschalten_mit_schuessel(void)
{
	/* 450 g liegen beim Einschalten: Der gespeicherte Nullpunkt gilt. */
	sim_t s;
	sim_start(&s, &GESPEICHERT, 2);
	halten(&s, 450.0, 2.0);
	PRUEFE(waage_bereit(&s.w));
	PRUEFE_GLEICH(s.w.gramm, 450);
}

static void einschalten_knapp_unter_100(void)
{
	sim_t s;
	sim_start(&s, &GESPEICHERT, 3);
	halten(&s, 99.0, 2.0);
	PRUEFE_GLEICH(s.w.gramm, 0);
	sim_start(&s, &GESPEICHERT, 3);
	halten(&s, 101.0, 2.0);
	PRUEFE_GLEICH(s.w.gramm, 101);
}

static void einschalten_unruhig(void)
{
	/* 50 g, aber jemand wackelt an der Platte: nicht ruhig, also der
	 * gespeicherte Nullpunkt. Bereit trotzdem nach 1 s. */
	sim_t s;
	sim_start(&s, &GESPEICHERT, 4);
	for (int i = 0; i < (int)(1.2 * TAKT); i++) messen(&s, 50.0 + 5.0 * sin(i * 0.4));
	PRUEFE(waage_bereit(&s.w));
	halten(&s, 50.0, 2.0);
	PRUEFE_GLEICH(s.w.gramm, 50);
}

static void einschalten_ohne_abgleich(void)
{
	abgleich_t leer = {.null_roh = 0, .faktor = 0.01f, .gueltig = false};
	sim_t s;
	sim_start(&s, &leer, 5);
	halten(&s, 300.0, 2.0);
	PRUEFE_GLEICH(s.w.gramm, 0);
}

static void tara_jederzeit(void)
{
	sim_t s;
	sim_start(&s, &GESPEICHERT, 6);
	halten(&s, 0.0, 1.0);
	halten(&s, 300.0, 1.0);
	PRUEFE_GLEICH(s.w.gramm, 300);
	waage_tara(&s.w);
	halten(&s, 300.0, 0.2);
	PRUEFE_GLEICH(s.w.gramm, 0);
	PRUEFE(s.w.tara_aktiv);
	halten(&s, 420.0, 1.0);
	PRUEFE_GLEICH(s.w.gramm, 120);
	waage_tara(&s.w);
	halten(&s, 420.0, 0.2);
	PRUEFE_GLEICH(s.w.gramm, 0);
	halten(&s, 0.0, 1.0);
	PRUEFE_GLEICH(s.w.gramm, -420);
	/* Tara auf leerer Platte hebt sie auf. */
	waage_tara(&s.w);
	halten(&s, 0.0, 0.2);
	PRUEFE_GLEICH(s.w.gramm, 0);
	PRUEFE(!s.w.tara_aktiv);
	/* Auch 5 kg lassen sich tarieren. */
	halten(&s, 5000.0, 1.0);
	waage_tara(&s.w);
	halten(&s, 5000.0, 0.2);
	PRUEFE_GLEICH(s.w.gramm, 0);
}

static void tara_wartet_auf_ruhe(void)
{
	/* Knopf gedrückt, während die Schüssel noch schwingt. */
	sim_t s;
	sim_start(&s, &GESPEICHERT, 7);
	halten(&s, 0.0, 1.0);
	for (int i = 0; i < 4; i++) messen(&s, 600.0 + 80.0 * sin(i * 2.0));
	PRUEFE(!s.w.stabil);
	waage_tara(&s.w);
	for (int i = 0; i < (int)(1.5 * TAKT); i++) messen(&s, 600.0 + 80.0 * exp(-i / 6.0) * sin(i * 2.0));
	halten(&s, 600.0, 0.5);
	PRUEFE_GLEICH(s.w.gramm, 0);
}

static void tara_nach_frist_ohne_ruhe(void)
{
	/* Bleibt die Platte unruhig, gilt nach 1,5 s der Wert von dann. */
	sim_t s;
	sim_start(&s, &GESPEICHERT, 8);
	halten(&s, 0.0, 1.0);
	waage_tara(&s.w); /* leer und ruhig: Tara null */
	for (int i = 0; i < 20; i++) messen(&s, 200.0 + 3.0 * sin(i));
	waage_tara(&s.w);
	for (int i = 0; i < (int)(1.6 * TAKT); i++) messen(&s, 200.0 + 3.0 * sin(i));
	PRUEFE(s.w.tara_aktiv);
	PRUEFE_NAHE(s.w.tara_g, 200.0, 4.0);
}

static void nachfuehrung_bei_leerer_platte(void)
{
	/* Der Nullpunkt wandert in 5 min um 1,5 g (Erwärmung): Die Zahl bleibt 0. */
	sim_t s;
	sim_start(&s, &GESPEICHERT, 9);
	halten(&s, 0.0, 2.0);
	int abweichend = 0;
	int n = (int)(300 * TAKT);
	for (int i = 0; i < n; i++) {
		messen(&s, 1.5 * i / n);
		if (s.w.gramm != 0) abweichend++;
	}
	PRUEFE_GLEICH(abweichend, 0);
}

static void keine_nachfuehrung_unter_last(void)
{
	/* Mit 500 g auf der Platte wird nichts nachgeführt: Wandert der
	 * Nullpunkt um 2 g, sieht man das. */
	sim_t s;
	sim_start(&s, &GESPEICHERT, 10);
	halten(&s, 0.0, 1.0);
	halten(&s, 500.0, 1.0);
	int n = (int)(300 * TAKT);
	for (int i = 0; i < n; i++) messen(&s, 500.0 + 2.0 * i / n);
	PRUEFE_NAHE(s.w.nachgefuehrt_g, 0.0, 0.01);
	PRUEFE_GLEICH(s.w.gramm, 502);
}

static void keine_nachfuehrung_unter_last_mit_tara(void)
{
	/* Schüssel tariert, netto nahe null: Es liegt trotzdem etwas auf. */
	sim_t s;
	sim_start(&s, &GESPEICHERT, 11);
	halten(&s, 0.0, 1.0);
	halten(&s, 350.0, 1.0);
	waage_tara(&s.w);
	int n = (int)(120 * TAKT);
	for (int i = 0; i < n; i++) messen(&s, 350.0 + 1.0 * i / n);
	PRUEFE_NAHE(s.w.nachgefuehrt_g, 0.0, 0.01);
	PRUEFE_GLEICH(s.w.gramm, 1);
}

static void prise_bleibt_liegen(void)
{
	/* Eine Prise Salz von 1 g bleibt nach 10 min 1 g. */
	sim_t s;
	sim_start(&s, &GESPEICHERT, 12);
	halten(&s, 0.0, 2.0);
	halten(&s, 1.0, 600.0);
	PRUEFE_GLEICH(s.w.gramm, 1);
}

static void abgleich_mit_bekanntem_gewicht(void)
{
	/* Die Zelle hat 3 % weniger Kennwert als angenommen. */
	sim_t s;
	sim_start(&s, &GESPEICHERT, 13);
	s.faktor_wahr = 0.01 * 1.03;
	halten(&s, 0.0, 2.0);
	halten(&s, 1000.0, 2.0);
	PRUEFE_NAHE(s.w.gramm, 1000 / 1.03, 1);

	halten(&s, 0.0, 2.0);
	PRUEFE_GLEICH(waage_abgleich_null(&s.w), ABGLEICH_OK);
	halten(&s, 1000.0, 2.0);
	abgleich_t neu;
	PRUEFE_GLEICH(waage_abgleich_gewicht(&s.w, 1000.0f, &neu), ABGLEICH_OK);
	PRUEFE(neu.gueltig);
	PRUEFE_NAHE(neu.faktor, 0.0103, 0.00001);
	halten(&s, 1000.0, 1.0);
	PRUEFE_GLEICH(s.w.gramm, 1000);
	halten(&s, 2500.0, 1.5);
	PRUEFE_GLEICH(s.w.gramm, 2500);
	halten(&s, 0.0, 1.5);
	PRUEFE_GLEICH(s.w.gramm, 0);
}

static void abgleich_fehler(void)
{
	sim_t s;
	sim_start(&s, &GESPEICHERT, 14);
	halten(&s, 0.0, 2.0);
	abgleich_t neu;
	PRUEFE_GLEICH(waage_abgleich_gewicht(&s.w, 1000.0f, &neu), ABGLEICH_OHNE_NULL);
	PRUEFE_GLEICH(waage_abgleich_null(&s.w), ABGLEICH_OK);
	halten(&s, 500.0, 2.0);
	PRUEFE_GLEICH(waage_abgleich_gewicht(&s.w, 400.0f, &neu), ABGLEICH_BEREICH);
	PRUEFE_GLEICH(waage_abgleich_gewicht(&s.w, 5100.0f, &neu), ABGLEICH_BEREICH);
	/* 500 g aufgelegt, 2 kg angegeben. */
	PRUEFE_GLEICH(waage_abgleich_gewicht(&s.w, 2000.0f, &neu), ABGLEICH_ZU_LEICHT);
	for (int i = 0; i < 6; i++) messen(&s, 500.0 + 30.0 * sin(i * 1.3));
	PRUEFE_GLEICH(waage_abgleich_gewicht(&s.w, 500.0f, &neu), ABGLEICH_UNRUHIG);
	/* Der alte Abgleich gilt weiter. */
	PRUEFE_NAHE(s.w.abgleich.faktor, 0.01, 1e-9);
}

static void ueberlast(void)
{
	sim_t s;
	sim_start(&s, &GESPEICHERT, 15);
	halten(&s, 0.0, 1.0);
	halten(&s, 5099.0, 1.0);
	PRUEFE(!s.w.ueberlast);
	halten(&s, 5100.0, 1.0);
	PRUEFE(s.w.ueberlast);
	/* Auch mit Tara: Überlast hängt am Bruttogewicht. */
	halten(&s, 3000.0, 1.0);
	waage_tara(&s.w);
	halten(&s, 5150.0, 1.0);
	PRUEFE(s.w.ueberlast);
	/* Der Wandler schlägt an. */
	halten(&s, 100.0, 1.0);
	waage_messung(&s.w, 100000 + 10000, true);
	PRUEFE(s.w.ueberlast);
}

static void rundung(void)
{
	sim_t s;
	sim_start(&s, &GESPEICHERT, 16);
	halten(&s, 0.0, 1.0);
	halten(&s, 123.3, 2.0);
	PRUEFE_GLEICH(s.w.gramm, 123);
	/* In Ruhe springt die Zahl erst 0,25 g hinter der Rundungsgrenze. */
	halten(&s, 123.7, 2.0);
	PRUEFE_GLEICH(s.w.gramm, 123);
	halten(&s, 123.85, 2.0);
	PRUEFE_GLEICH(s.w.gramm, 124);
	halten(&s, 300.0, 1.0);
	halten(&s, 123.6, 2.0);
	PRUEFE_GLEICH(s.w.gramm, 124);
	halten(&s, 7.0, 2.0);
	waage_tara(&s.w);
	halten(&s, 6.7, 2.0);
	PRUEFE_GLEICH(s.w.gramm, 0); /* -0,3 zeigt 0, nicht -0 */
}

int main(void)
{
	LAUF(einschalten_leer);
	LAUF(einschalten_mit_schuessel);
	LAUF(einschalten_knapp_unter_100);
	LAUF(einschalten_unruhig);
	LAUF(einschalten_ohne_abgleich);
	LAUF(tara_jederzeit);
	LAUF(tara_wartet_auf_ruhe);
	LAUF(tara_nach_frist_ohne_ruhe);
	LAUF(nachfuehrung_bei_leerer_platte);
	LAUF(keine_nachfuehrung_unter_last);
	LAUF(keine_nachfuehrung_unter_last_mit_tara);
	LAUF(prise_bleibt_liegen);
	LAUF(abgleich_mit_bekanntem_gewicht);
	LAUF(abgleich_fehler);
	LAUF(ueberlast);
	LAUF(rundung);
	return pruef_ende("test_waage");
}
