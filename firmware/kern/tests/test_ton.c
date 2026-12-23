#include "ablauf.h"
#include "pruefen.h"
#include "ton.h"

#include <stdlib.h>
#include <string.h>

typedef struct {
	int anzahl;
	klang_t letzter;
	uint8_t letzte_lautstaerke;
	int timer_anzahl;
	int ziel_anzahl;
	int tara_anzahl;
	int fehler_anzahl;
	int probe_anzahl;
	int stop_anzahl;
	uint8_t eingestellte_lautstaerke;
} ton_spion_t;

static void spion_abspielen(void *ctx, klang_t k, uint8_t laut)
{
	ton_spion_t *sp = ctx;
	sp->anzahl++;
	sp->letzter = k;
	sp->letzte_lautstaerke = laut;
	if (k == KLANG_TIMER) sp->timer_anzahl++;
	else if (k == KLANG_ZIEL) sp->ziel_anzahl++;
	else if (k == KLANG_TARA) sp->tara_anzahl++;
	else if (k == KLANG_FEHLER) sp->fehler_anzahl++;
	else if (k == KLANG_PROBE) sp->probe_anzahl++;
}

static void spion_stoppen(void *ctx)
{
	((ton_spion_t *)ctx)->stop_anzahl++;
}

static void spion_lautstaerke(void *ctx, uint8_t v)
{
	((ton_spion_t *)ctx)->eingestellte_lautstaerke = v;
}

static ton_ausgabe_t spion_ausgabe(ton_spion_t *sp)
{
	ton_ausgabe_t a = {sp, spion_abspielen, spion_stoppen, spion_lautstaerke};
	return a;
}

static uint32_t zufall_fest(void *ctx)
{
	uint32_t *s = ctx;
	*s = *s * 1664525u + 1013904223u;
	return *s;
}

static void alarm_wiederholt_bis_bestaetigt(void)
{
	ton_spion_t sp = {0};
	ton_ausgabe_t aus = spion_ausgabe(&sp);
	ton_steuerung_t t;
	ton_init(&t, &aus);

	ton_alarm_start(&t, 1000);
	PRUEFE_GLEICH(sp.timer_anzahl, 1);
	PRUEFE_GLEICH(sp.letzte_lautstaerke, TON_LAUTSTAERKE_STANDARD);

	/* Vor Ablauf des Abstands kein zweiter Ton */
	ton_takt(&t, 3000);
	PRUEFE_GLEICH(sp.timer_anzahl, 1);

	/* Nach 2,5 s wiederholt der Alarm */
	ton_takt(&t, 3500);
	PRUEFE_GLEICH(sp.timer_anzahl, 2);

	/* Nach Bestätigung sofort aus, keine weitere Wiederholung */
	ton_alarm_stop(&t);
	PRUEFE_GLEICH(sp.stop_anzahl, 1);
	ton_takt(&t, 10000);
	PRUEFE_GLEICH(sp.timer_anzahl, 2);
}

static void stumm_lautstaerke_und_kategorien(void)
{
	ton_spion_t sp = {0};
	ton_ausgabe_t aus = spion_ausgabe(&sp);
	ton_steuerung_t t;
	ton_init(&t, &aus);

	/* Rückmeldungen sind leiser als der Timeralarm */
	PRUEFE(ton_abspielen(&t, KLANG_TARA));
	uint8_t tara_v = sp.letzte_lautstaerke;
	PRUEFE(ton_abspielen(&t, KLANG_TIMER));
	uint8_t timer_v = sp.letzte_lautstaerke;
	PRUEFE(tara_v > 0 && tara_v < timer_v);

	/* Rückmeldungen aus, Timerton bleibt an */
	ton_konfigurieren(&t, 80, false, true, false);
	PRUEFE(!ton_abspielen(&t, KLANG_TARA));
	PRUEFE(!ton_abspielen(&t, KLANG_ZIEL));
	PRUEFE(!ton_abspielen(&t, KLANG_FEHLER));
	PRUEFE(ton_abspielen(&t, KLANG_TIMER));

	/* Timerton aus, Rückmeldungen an */
	ton_konfigurieren(&t, 80, true, false, false);
	PRUEFE(!ton_abspielen(&t, KLANG_TIMER));
	PRUEFE(ton_abspielen(&t, KLANG_ZIEL));

	/* Stummschaltung unterdrückt Timer und Rückmeldungen, Lautstärke 0 an Treiber */
	ton_konfigurieren(&t, 80, true, true, true);
	PRUEFE_GLEICH(sp.eingestellte_lautstaerke, 0);
	PRUEFE(!ton_abspielen(&t, KLANG_TIMER));
	PRUEFE(!ton_abspielen(&t, KLANG_TARA));

	/* Lautstärke 0: auch kein Probeton */
	ton_konfigurieren(&t, 0, true, true, false);
	PRUEFE(!ton_abspielen(&t, KLANG_PROBE));
}

static void synthese_erzeugt_klang_ohne_dateien(void)
{
	klang_t klaenge[] = {KLANG_TIMER, KLANG_ZIEL, KLANG_TARA, KLANG_FEHLER, KLANG_PROBE};
	int16_t buf[512];
	for (size_t i = 0; i < sizeof(klaenge) / sizeof(klaenge[0]); i++) {
		size_t ges = ton_klang_laenge(klaenge[i], TON_ABTASTRATE_HZ);
		PRUEFE(ges > 400);
		size_t n = ton_synthese(klaenge[i], 0, buf, 512, TON_ABTASTRATE_HZ, 70);
		PRUEFE_GLEICH(n, 512);
		int max_abs = 0;
		for (size_t s = 0; s < n; s++) {
			int a = abs(buf[s]);
			if (a > max_abs) max_abs = a;
		}
		PRUEFE(max_abs > 1000);
	}
}

/* Bei voller Lautstärke nie über −3 dBFS und ohne Kappen; der Timer bleibt
 * laut (über −6 dBFS). */
static void hoechstens_minus_3_dbfs(void)
{
	klang_t klaenge[] = {KLANG_TIMER, KLANG_ZIEL, KLANG_TARA, KLANG_FEHLER, KLANG_PROBE};
	const char *namen[] = {"Spitze Timer", "Spitze Ziel", "Spitze Tara", "Spitze Fehler", "Spitze Probe"};
	int16_t buf[256];
	for (size_t i = 0; i < sizeof(klaenge) / sizeof(klaenge[0]); i++) {
		size_t ges = ton_klang_laenge(klaenge[i], TON_ABTASTRATE_HZ);
		int max_abs = 0, gekappt = 0;
		for (size_t pos = 0; pos < ges;) {
			size_t n = ton_synthese(klaenge[i], pos, buf, 256, TON_ABTASTRATE_HZ, 255);
			if (n == 0) break;
			for (size_t s = 0; s < n; s++) {
				int a = abs(buf[s]);
				if (a > max_abs) max_abs = a;
				gekappt += a >= TON_SPITZE_MAX;
			}
			pos += n;
		}
		PRUEFE_HOECHSTENS(max_abs, TON_SPITZE_MAX);
		if (klaenge[i] == KLANG_TIMER) PRUEFE(max_abs > 16422); /* −6 dBFS */
		/* Die Grenze ist Sicherung, kein Klangbestandteil: kaum Kappen. */
		PRUEFE_HOECHSTENS(gekappt, 0);
		pruef_wert(namen[i], 20.0 * log10((double)max_abs / 32767.0), "dBFS");
	}
}

static void ablauf_timer_alarm_stumm_und_rueckmeldungen(void)
{
	waage_t w;
	abgleich_t ab = {.null_roh = 1000, .faktor = 0.01f, .gueltig = true};
	waage_start(&w, &ab, 40.0f);
	for (int i = 0; i < 40; i++) waage_messung(&w, 1000, false);

	uint32_t saat = 7;
	postausgang_t p;
	post_start(&p, zufall_fest, &saat);

	einstellungen_t e = {.helligkeit = 60, .schlaf_min = 3};
	ablauf_t a;
	ton_spion_t sp = {0};
	ton_ausgabe_t aus = spion_ausgabe(&sp);

	ablauf_start(&a, &w, &p, &e, "1.0.0", "platine-a", true, "http://styr.local:3000", 0);
	ablauf_ton_ausgabe(&a, &aus);

	/* 1. Tara spielt einmal leisen Taraton; gewöhnliches Drehen/Öffnen bleibt stumm */
	ablauf_eingabe(&a, EINGABE_TARA, 0, NULL);
	PRUEFE_GLEICH(sp.tara_anzahl, 1);
	ablauf_eingabe(&a, EINGABE_WERKZEUGE, 0, NULL);
	ablauf_eingabe(&a, EINGABE_DREHEN, 1, NULL);
	ablauf_eingabe(&a, EINGABE_SCHLIESSEN, 0, NULL);
	PRUEFE_GLEICH(sp.anzahl, 1);

	/* 2. Zielgewicht erreicht: genau ein Klang beim Treffer, kein Dauerpiepen */
	a.ziel_frei_g = 200;
	for (int i = 0; i < 40; i++) waage_messung(&w, 1000 + 20000, false);
	ablauf_takt(&a, 100);
	ablauf_takt(&a, 200);
	ablauf_takt(&a, 300);
	PRUEFE_GLEICH(sp.ziel_anzahl, 1);

	/* 3. Lokaler Timer läuft ab -> Vollbild-Alarm, wiederholt bis Tipp irgendwo */
	timer_stellen(&a.timer, 10);
	timer_start_pause(&a.timer, 1000);
	ablauf_takt(&a, 11000);
	sicht_t s;
	ablauf_sicht(&a, &s);
	PRUEFE_GLEICH(s.seite, SEITE_TIMER_ALARM);
	PRUEFE(strstr(s.timer_alarm_name, "chentimer") != NULL);
	PRUEFE_GLEICH(sp.timer_anzahl, 1);
	ablauf_takt(&a, 13600);
	PRUEFE_GLEICH(sp.timer_anzahl, 2);

	/* Tipp irgendwo stellt Alarm ab */
	ablauf_eingabe(&a, EINGABE_BERUEHRT, 0, NULL);
	ablauf_sicht(&a, &s);
	PRUEFE_GLEICH(s.seite, SEITE_WIEGEN);
	ablauf_takt(&a, 20000);
	PRUEFE_GLEICH(sp.timer_anzahl, 2);

	/* 4. Stummschaltung über Kurzwahl: Timeralarm bleibt sichtbar, aber ohne Ton */
	ablauf_eingabe(&a, EINGABE_AKTION, AKTION_STUMM, NULL);
	ablauf_sicht(&a, &s);
	PRUEFE(s.stumm);
	timer_stellen(&a.timer, 10);
	timer_start_pause(&a.timer, 21000);
	ablauf_takt(&a, 31000);
	ablauf_sicht(&a, &s);
	PRUEFE_GLEICH(s.seite, SEITE_TIMER_ALARM);
	PRUEFE_GLEICH(sp.timer_anzahl, 2); /* kein weiterer Ton */
	ablauf_takt(&a, 31500);
	ablauf_eingabe(&a, EINGABE_KNOPF, 0, NULL);

	/* 5. Styr-Timer läuft ab und wird am Telefon bestätigt -> Alarm endet */
	ablauf_eingabe(&a, EINGABE_AKTION, AKTION_STUMM, NULL); /* wieder laut */
	ablauf_kanal(&a, true);
	stand_t st = {0};
	st.nr = 1;
	st.kochen_da = true;
	snprintf(st.kochen.rezept_id, sizeof(st.kochen.rezept_id), "r1");
	snprintf(st.kochen.titel, sizeof(st.kochen.titel), "Pizzateig");
	st.kochen.anzahl_timer = 1;
	snprintf(st.kochen.timer[0].id, sizeof(st.kochen.timer[0].id), "t1");
	st.kochen.timer[0].rest_ms = 2000;
	st.kochen.timer[0].laeuft = true;
	a.jetzt_ms = 40000;
	ablauf_stand(&a, &st);
	ablauf_takt(&a, 42500);
	ablauf_sicht(&a, &s);
	PRUEFE_GLEICH(s.seite, SEITE_TIMER_ALARM);
	PRUEFE_TEXT(s.timer_alarm_name, "Pizzateig");
	PRUEFE_GLEICH(sp.timer_anzahl, 3);

	/* Telefon beendet den Timer */
	st.nr = 2;
	st.kochen.anzahl_timer = 0;
	ablauf_stand(&a, &st);
	ablauf_takt(&a, 43000);
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite != SEITE_TIMER_ALARM);

	/* 6. Lautstärke in SEITE_TON verstellen spielt Probeton */
	st.nr = 3;
	st.kochen_da = false;
	ablauf_stand(&a, &st);
	ablauf_takt(&a, 43500);
	ablauf_eingabe(&a, EINGABE_EINSTELLUNGEN, 0, NULL);
	ablauf_eingabe(&a, EINGABE_ZEILE, 8, NULL); /* Ton und Lautstärke */
	ablauf_sicht(&a, &s);
	PRUEFE_GLEICH(s.seite, SEITE_TON);
	ablauf_eingabe(&a, EINGABE_PLUS, 0, NULL);
	PRUEFE_GLEICH(a.einst.lautstaerke, 70);
	PRUEFE_GLEICH(sp.probe_anzahl, 1);
}

int main(void)
{
	LAUF(alarm_wiederholt_bis_bestaetigt);
	LAUF(stumm_lautstaerke_und_kategorien);
	LAUF(synthese_erzeugt_klang_ohne_dateien);
	LAUF(hoechstens_minus_3_dbfs);
	LAUF(ablauf_timer_alarm_stumm_und_rueckmeldungen);
	return pruef_ende("ton");
}
