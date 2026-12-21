/*
 * Nullpunkt, Tara, Nachführung, Abgleich, Überlast und Rundung, mit
 * Rohwerten wie vom Wandler an der 8-kg-Zelle (WAAGE_FAKTOR_NENN, 537
 * Zählschritte je Gramm). Rauschen wie in test_filter.c: 0,17 g
 * Standardabweichung, mehr als die 0,07 g, die der CS1237 bei 40 Hz an
 * dieser Zelle erwarten lässt (ZELLE_RAUSCHEN_SS_G_40HZ / 6,6).
 */
#include "../waage.h"
#include "pruefen.h"

#define TAKT 80.0
#define SIGMA 0.17

typedef struct {
	waage_t w;
	zufall_t z;
	double faktor_wahr;   /* g je Zählschritt der echten Zelle */
	int32_t null_wahr;    /* Zählschritte der leeren Zelle mit Träger */
	double auflage_g;     /* Auflageplatte */
} sim_t;

static const abgleich_t GESPEICHERT = {.null_roh = 100000, .faktor = WAAGE_FAKTOR_NENN, .gueltig = true};

static void sim_start(sim_t *s, const abgleich_t *a, uint64_t saat)
{
	waage_start(&s->w, a, (float)TAKT);
	zufall_start(&s->z, saat);
	s->faktor_wahr = WAAGE_FAKTOR_NENN;
	s->null_wahr = 100000;
	s->auflage_g = 0.0;
}

static void messen(sim_t *s, double gramm)
{
	double roh = s->null_wahr + (s->auflage_g + gramm + SIGMA * zufall_normal(&s->z)) / s->faktor_wahr;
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
	s.null_wahr += (int32_t)lround(3.0 / WAAGE_FAKTOR_NENN);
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
	PRUEFE_NAHE(s.w.abgleich.null_roh, 100000 + 3.0 / WAAGE_FAKTOR_NENN, 0.3 / WAAGE_FAKTOR_NENN);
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
	abgleich_t leer = {.null_roh = 0, .faktor = 0.0f, .gueltig = false};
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
	s.faktor_wahr = WAAGE_FAKTOR_NENN * 1.03;
	halten(&s, 0.0, 2.0);
	halten(&s, 1000.0, 2.0);
	PRUEFE_NAHE(s.w.gramm, 1000 / 1.03, 1);

	halten(&s, 0.0, 2.0);
	PRUEFE_GLEICH(waage_abgleich_null(&s.w), ABGLEICH_OK);
	halten(&s, 1000.0, 2.0);
	abgleich_t neu;
	PRUEFE_GLEICH(waage_abgleich_gewicht(&s.w, 1000.0f, &neu), ABGLEICH_OK);
	PRUEFE(neu.gueltig);
	PRUEFE_NAHE(neu.faktor, WAAGE_FAKTOR_NENN * 1.03, WAAGE_FAKTOR_NENN * 0.001);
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
	PRUEFE_NAHE(s.w.abgleich.faktor, WAAGE_FAKTOR_NENN, WAAGE_FAKTOR_NENN * 1e-6);
}

static void ueberlast(void)
{
	sim_t s;
	sim_start(&s, &GESPEICHERT, 15);
	halten(&s, 0.0, 1.0);
	/* Die Grenze liegt bei 5100 g brutto. Genau dort entscheidet das
	 * Rauschen (Standardabweichung 0,17 g), deshalb je 2 g daneben, gut
	 * zehn Standardabweichungen. */
	halten(&s, 5098.0, 1.0);
	PRUEFE(!s.w.ueberlast);
	halten(&s, 5102.0, 1.0);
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

/* --- Auflageplatten ----------------------------------------------------------- */

/* Die drei Platten (anforderungen.md), Gewicht über dem leeren Träger. */
#define PETG_G 121.0
#define ALU_G 477.0
#define STEIN_G 1130.0

/* Aus und wieder an, mit dem Abgleich aus dem NVS: Die Platte liegt auf,
 * dazu last. */
static void einschalten(sim_t *s, double auflage_g, double last_g)
{
	abgleich_t gesichert = s->w.abgleich;
	waage_start(&s->w, &gesichert, (float)TAKT);
	s->auflage_g = auflage_g;
	halten(s, last_g, 1.5);
}

/* Drei Platten lernen: die Kunststoffplatte im Abgleich, Aluminium und
 * Stein über den Eintrag in den Einstellungen. */
static void drei_platten(sim_t *s, uint64_t saat)
{
	abgleich_t a = GESPEICHERT;
	a.null_roh = 100000 + (int32_t)lround(PETG_G / WAAGE_FAKTOR_NENN);
	sim_start(s, &a, saat);
	s->auflage_g = PETG_G;
	halten(s, 0.0, 2.0);
	PRUEFE_GLEICH(waage_abgleich_null(&s->w), ABGLEICH_OK);
	halten(s, 1000.0, 2.0);
	abgleich_t neu;
	PRUEFE_GLEICH(waage_abgleich_gewicht(&s->w, 1000.0f, &neu), ABGLEICH_OK);
	PRUEFE_GLEICH(waage_platten(&s->w), 1);
	PRUEFE_GLEICH(neu.platten[0].da, true);
	halten(s, 0.0, 1.0);

	/* Aluminium: Ohne gelernte Platte gilt der gespeicherte Nullpunkt, die
	 * Waage zeigt den Unterschied. */
	einschalten(s, ALU_G, 0.0);
	PRUEFE_GLEICH(s->w.gramm, (int32_t)(ALU_G - PETG_G));
	PRUEFE_GLEICH(waage_platte_lernen(&s->w), PLATTE_NEU);
	halten(s, 0.0, 0.5);
	PRUEFE_GLEICH(s->w.gramm, 0);

	einschalten(s, STEIN_G, 0.0);
	PRUEFE_GLEICH(s->w.gramm, (int32_t)(STEIN_G - ALU_G));
	PRUEFE_GLEICH(waage_platte_lernen(&s->w), PLATTE_NEU);
	halten(s, 0.0, 0.5);
	PRUEFE_GLEICH(s->w.gramm, 0);
	PRUEFE_GLEICH(waage_platten(&s->w), 3);
}

static int platte_nr(double auflage_g)
{
	return auflage_g == PETG_G ? 0 : auflage_g == ALU_G ? 1 : 2;
}

static void platten_lernen_und_wechseln(void)
{
	sim_t s;
	drei_platten(&s, 20);
	static const double FOLGE[] = {PETG_G, STEIN_G, ALU_G, PETG_G, ALU_G, STEIN_G};
	for (size_t i = 0; i < sizeof(FOLGE) / sizeof(FOLGE[0]); i++) {
		einschalten(&s, FOLGE[i], 0.0);
		PRUEFE(waage_bereit(&s.w));
		PRUEFE_GLEICH(s.w.gramm, 0);
		PRUEFE_GLEICH(s.w.platte, platte_nr(FOLGE[i]));
		halten(&s, 500.0, 1.0);
		PRUEFE_GLEICH(s.w.gramm, 500);
		PRUEFE(!s.w.ueberlast);
	}
	/* Mit der Steinplatte bleibt der volle Bereich. */
	einschalten(&s, STEIN_G, 0.0);
	halten(&s, 5000.0, 1.0);
	PRUEFE_GLEICH(s.w.gramm, 5000);
	PRUEFE(!s.w.ueberlast);
	halten(&s, 5102.0, 1.0);
	PRUEFE(s.w.ueberlast);
}

static void schuessel_beim_einschalten(void)
{
	sim_t s;
	drei_platten(&s, 21);
	static const double PLATTEN[] = {PETG_G, ALU_G, STEIN_G};
	for (int i = 0; i < 3; i++) {
		/* Zuletzt lief die Waage mit dieser Platte. */
		einschalten(&s, PLATTEN[i], 0.0);
		PRUEFE_GLEICH(s.w.gramm, 0);
		/* Eine große Schüssel liegt beim Einschalten: Man sieht sie. */
		einschalten(&s, PLATTEN[i], 1200.0);
		PRUEFE_GLEICH(s.w.gramm, 1200);
		PRUEFE_GLEICH(s.w.platte, -1);
		/* Tara mit der Schüssel lernt keine Platte. */
		waage_tara(&s.w);
		halten(&s, 1200.0, 0.5);
		PRUEFE_GLEICH(s.w.gramm, 0);
		PRUEFE_GLEICH(waage_platten(&s.w), 3);
		einschalten(&s, PLATTEN[i], 1200.0);
		PRUEFE_GLEICH(s.w.gramm, 1200);
		/* Unter 100 g gilt wie bisher als null. */
		einschalten(&s, PLATTEN[i], 40.0);
		PRUEFE_GLEICH(s.w.gramm, 0);
		halten(&s, 0.0, 1.0);
		PRUEFE_GLEICH(s.w.gramm, -40);
	}
	/* Grenze der Regel: Eine Schüssel, die mit ihrer Platte so viel wiegt
	 * wie eine andere Platte (Kunststoff mit 300 g wie Aluminium), gilt als
	 * diese Platte und wird null. */
	einschalten(&s, PETG_G, 0.0);
	einschalten(&s, PETG_G, ALU_G - PETG_G);
	PRUEFE_GLEICH(s.w.gramm, 0);
	PRUEFE_GLEICH(s.w.platte, 1);
}

static void platte_wandert_mit(void)
{
	sim_t s;
	drei_platten(&s, 22);
	einschalten(&s, PETG_G, 0.0);
	int32_t anfang = s.w.abgleich.platten[0].null_roh;
	/* Zehnmal einschalten, jedes Mal ist der Nullpunkt 3 g weiter (warme
	 * Küche, Kriechen). */
	for (int i = 0; i < 10; i++) {
		s.null_wahr += (int32_t)lround(3.0 / WAAGE_FAKTOR_NENN);
		einschalten(&s, PETG_G, 0.0);
		PRUEFE_GLEICH(s.w.gramm, 0);
		PRUEFE_GLEICH(s.w.platte, 0);
	}
	PRUEFE_NAHE((s.w.abgleich.platten[0].null_roh - anfang) * WAAGE_FAKTOR_NENN, 30.0, 0.5);
	/* Die anderen Platten werden weiter erkannt, obwohl sie selbst nicht
	 * nachgeführt wurden: 30 g liegen im Fenster. */
	einschalten(&s, STEIN_G, 0.0);
	PRUEFE_GLEICH(s.w.gramm, 0);
	PRUEFE_GLEICH(s.w.platte, 2);
	/* Eine kleine Schüssel beim Einschalten verschiebt die Platte nicht. */
	einschalten(&s, PETG_G, 0.0);
	int32_t vorher = s.w.abgleich.platten[0].null_roh;
	einschalten(&s, PETG_G, 50.0);
	PRUEFE_GLEICH(s.w.gramm, 0);
	PRUEFE_NAHE((s.w.abgleich.platten[0].null_roh - vorher) * WAAGE_FAKTOR_NENN, 0.0, 0.5);
	einschalten(&s, PETG_G, 0.0);
	PRUEFE_GLEICH(s.w.gramm, 0);
}

static void vierte_platte(void)
{
	sim_t s;
	drei_platten(&s, 23);
	/* Stein liegt am längsten nicht mehr auf. */
	einschalten(&s, PETG_G, 0.0);
	einschalten(&s, ALU_G, 0.0);
	/* Eine Holzplatte mit 800 g ersetzt sie. */
	einschalten(&s, 800.0, 0.0);
	PRUEFE_GLEICH(s.w.gramm, (int32_t)(800.0 - ALU_G));
	PRUEFE_GLEICH(waage_platte_lernen(&s.w), PLATTE_ERSETZT);
	PRUEFE_GLEICH(waage_platten(&s.w), 3);
	PRUEFE_GLEICH(s.w.platte, 2);
	einschalten(&s, 800.0, 0.0);
	PRUEFE_GLEICH(s.w.gramm, 0);
	/* Kunststoff und Aluminium sind noch da, Stein nicht mehr. */
	einschalten(&s, PETG_G, 0.0);
	PRUEFE_GLEICH(s.w.gramm, 0);
	einschalten(&s, ALU_G, 0.0);
	PRUEFE_GLEICH(s.w.gramm, 0);
	einschalten(&s, STEIN_G, 0.0);
	PRUEFE_GLEICH(s.w.gramm, (int32_t)(STEIN_G - ALU_G));
	/* Dieselbe Platte noch einmal gelernt: aufgefrischt, nicht doppelt. */
	einschalten(&s, ALU_G, 0.0);
	PRUEFE_GLEICH(waage_platte_lernen(&s.w), PLATTE_ERNEUERT);
	PRUEFE_GLEICH(waage_platten(&s.w), 3);
}

static void platte_lernen_nur_in_ruhe(void)
{
	sim_t s;
	drei_platten(&s, 24);
	einschalten(&s, PETG_G, 0.0);
	for (int i = 0; i < 4; i++) messen(&s, 300.0 + 80.0 * sin(i * 2.0));
	PRUEFE_GLEICH(waage_platte_lernen(&s.w), PLATTE_UNRUHIG);
	/* Mehr als 1500 g über der leichtesten Platte ist keine Platte. */
	einschalten(&s, PETG_G, 1600.0);
	PRUEFE_GLEICH(waage_platte_lernen(&s.w), PLATTE_ZU_SCHWER);
	PRUEFE_GLEICH(waage_platten(&s.w), 3);
	PRUEFE_GLEICH(s.w.gramm, 1600);
}

static void zelle_traegt_zu_viel(void)
{
	/* Der gespeicherte Nullpunkt liegt 3 kg über dem leeren Träger, etwa
	 * nach einem Abgleich mit einem Topf auf der Platte. Netto bleibt die
	 * Waage unter 5100 g, die Zelle erreicht aber ihre Grenze unter dem
	 * Anschlag. */
	PRUEFE(ZELLE_GRENZE_G < 0.95f * ZELLE_NENNLAST_G);
	sim_t s;
	abgleich_t a = GESPEICHERT;
	a.null_roh = 100000 + (int32_t)lround(3000.0 / WAAGE_FAKTOR_NENN);
	a.traeger_roh = 100000;
	a.traeger_da = true;
	sim_start(&s, &a, 25);
	s.auflage_g = 3000.0;
	halten(&s, 0.0, 1.5);
	PRUEFE_GLEICH(s.w.gramm, 0);
	halten(&s, ZELLE_GRENZE_G - 3000.0 - 100.0, 1.0);
	PRUEFE(!s.w.ueberlast);
	PRUEFE_NAHE(s.w.zelle_g, ZELLE_GRENZE_G - 100.0, 1.0);
	halten(&s, ZELLE_GRENZE_G - 3000.0 + 100.0, 1.0);
	PRUEFE(s.w.ueberlast);
	PRUEFE_HOECHSTENS(s.w.brutto_g, WAAGE_UEBERLAST_G);
	halten(&s, 3000.0, 1.0);
	PRUEFE(!s.w.ueberlast);
}

/* Lernen wie in anforderungen.md: Platte abnehmen, der leere Träger wird
 * Bezug, dann jede Platte einmal auflegen. */
static void platten_mit_traeger(void)
{
	sim_t s;
	sim_start(&s, &GESPEICHERT, 26);
	s.auflage_g = 0.0;
	halten(&s, 0.0, 2.0);
	PRUEFE(waage_traeger_lernen(&s.w));
	PRUEFE(s.w.abgleich.traeger_da);
	static const double PLATTEN[] = {PETG_G, ALU_G, STEIN_G};
	for (int i = 0; i < 3; i++) {
		s.auflage_g = PLATTEN[i];
		halten(&s, 0.0, 1.5);
		/* Zu sehen ist das Gewicht der Platte über dem Träger. */
		PRUEFE_GLEICH(s.w.gramm, (int32_t)(PLATTEN[i] - (i ? PLATTEN[i - 1] : 0.0)));
		PRUEFE_GLEICH(waage_platte_lernen(&s.w), PLATTE_NEU);
		halten(&s, 0.0, 0.5);
		PRUEFE_GLEICH(s.w.gramm, 0);
	}
	/* Abgelehnt: zu nah an Aluminium, leichter als 50 g, schwerer als 1500 g. */
	s.auflage_g = ALU_G + 150.0;
	halten(&s, 0.0, 1.5);
	PRUEFE_GLEICH(waage_platte_lernen(&s.w), PLATTE_ZU_NAH);
	s.auflage_g = 30.0;
	halten(&s, 0.0, 1.5);
	PRUEFE_GLEICH(waage_platte_lernen(&s.w), PLATTE_ZU_LEICHT);
	s.auflage_g = 1700.0;
	halten(&s, 0.0, 1.5);
	PRUEFE_GLEICH(waage_platte_lernen(&s.w), PLATTE_ZU_SCHWER);
	PRUEFE_GLEICH(waage_platten(&s.w), 3);
	/* Jede Platte wird beim Einschalten erkannt, auch nach dem Sichern. */
	for (int i = 2; i >= 0; i--) {
		einschalten(&s, PLATTEN[i], 0.0);
		PRUEFE_GLEICH(s.w.gramm, 0);
		PRUEFE_GLEICH(s.w.platte, i);
	}
	/* Die Last auf der Zelle zählt ab dem Träger. */
	einschalten(&s, STEIN_G, 0.0);
	halten(&s, 2000.0, 1.0);
	PRUEFE_NAHE(s.w.zelle_g, STEIN_G + 2000.0, 1.0);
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
	LAUF(platten_lernen_und_wechseln);
	LAUF(schuessel_beim_einschalten);
	LAUF(platte_wandert_mit);
	LAUF(vierte_platte);
	LAUF(platte_lernen_nur_in_ruhe);
	LAUF(zelle_traegt_zu_viel);
	LAUF(platten_mit_traeger);
	return pruef_ende("test_waage");
}
