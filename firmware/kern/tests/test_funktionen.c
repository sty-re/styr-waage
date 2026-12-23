/*
 * Verhalten der erweiterten Waagenfunktionen: Einheiten, Zuwiegen, Timer,
 * Stückzählen, Bäckerprozente, Wert halten, freies Zielgewicht,
 * Rezept-Skalierung sowie belegbare Kürzel und Gesten.
 */
#include "../ablauf.h"
#include "../funktionen.h"
#include "pruefen.h"

#define TAKT 80.0

typedef struct {
	waage_t w;
	postausgang_t p;
	ablauf_t a;
	uint32_t zufall;
	uint32_t jetzt;
	double last;
} pruefstand_t;

static pruefstand_t st;

static uint32_t zufall(void *ctx)
{
	uint32_t *z = ctx;
	*z = *z * 1664525u + 1013904223u;
	return *z;
}

static void starten(void)
{
	memset(&st, 0, sizeof(st));
	abgleich_t ab = {.null_roh = 100000, .faktor = 0.01f, .gueltig = true};
	waage_start(&st.w, &ab, (float)TAKT);
	post_start(&st.p, zufall, &st.zufall);
	einstellungen_t e = {.helligkeit = 60, .schlaf_min = 3};
	ablauf_start(&st.a, &st.w, &st.p, &e, "1.0.0", "testboard", false, "", 0);
	ablauf_zustand(&st.a, 80, false, false, false, -60);
}

static void warten(double sekunden)
{
	int n = (int)(sekunden * TAKT + 0.5);
	for (int i = 0; i < n; i++) {
		st.jetzt += 12 + (i % 2);
		int32_t roh = 100000 + (int32_t)lround(st.last / 0.01);
		waage_messung(&st.w, roh, false);
		ablauf_takt(&st.a, st.jetzt);
	}
}

static void einheiten_umrechnen_und_formatieren(void)
{
	char z[24], k[8];
	einheit_format(EINHEIT_G, 248, z, sizeof(z), k, sizeof(k));
	PRUEFE_TEXT(z, "248");
	PRUEFE_TEXT(k, "g");

	einheit_format(EINHEIT_KG, 1250, z, sizeof(z), k, sizeof(k));
	PRUEFE_TEXT(z, "1,250");
	PRUEFE_TEXT(k, "kg");

	einheit_format(EINHEIT_ML_WASSER, 250, z, sizeof(z), k, sizeof(k));
	PRUEFE_TEXT(z, "250");
	PRUEFE_TEXT(k, "ml");
	PRUEFE_TEXT(einheit_zusatz(EINHEIT_ML_WASSER), "Wasser");

	/* Milch: Dichte 1,03 g/ml -> 206 g sind 200 ml. */
	einheit_format(EINHEIT_ML_MILCH, 206, z, sizeof(z), k, sizeof(k));
	PRUEFE_TEXT(z, "200");
	PRUEFE_TEXT(k, "ml");
	PRUEFE_TEXT(einheit_zusatz(EINHEIT_ML_MILCH), "Milch");

	/* Unzen: 283,5 g sind 10,0 oz. */
	einheit_format(EINHEIT_OZ, 284, z, sizeof(z), k, sizeof(k));
	PRUEFE_TEXT(z, "10,0");
	PRUEFE_TEXT(k, "oz");

	/* Negatives Gewicht mit echtem Minus (U+2212). */
	einheit_format(EINHEIT_G, -45, z, sizeof(z), k, sizeof(k));
	PRUEFE_TEXT(z, "\xE2\x88\x92" "45");

	/* Umlauf vorwärts und rückwärts. */
	PRUEFE_GLEICH(einheit_naechste(EINHEIT_OZ, 1), EINHEIT_G);
	PRUEFE_GLEICH(einheit_naechste(EINHEIT_G, -1), EINHEIT_OZ);
}

static void zuwiegen_sammelt_zwischensummen_und_tariert(void)
{
	starten();
	st.last = 200; /* Schüssel */
	warten(1.5);
	ablauf_eingabe(&st.a, EINGABE_TARA, 0, NULL);
	warten(0.5);

	/* Erste Zutat: 300 g Mehl */
	st.last = 500;
	warten(1.0);
	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_ZUWIEGEN, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_ZUWIEGEN);
	ablauf_eingabe(&st.a, EINGABE_WEITER, 0, NULL); /* Zutat merken & Tara */
	warten(0.5);
	PRUEFE_GLEICH(st.a.zuwiegen.anzahl, 1);
	PRUEFE_GLEICH(st.a.zuwiegen.posten[0], 300);
	PRUEFE_GLEICH(st.w.gramm, 0);

	/* Zweite Zutat: 180 g Wasser */
	st.last = 680;
	warten(1.0);
	sicht_t s;
	ablauf_sicht(&st.a, &s);
	PRUEFE_GLEICH(s.zuwiegen_gesamt_g, 480);

	ablauf_eingabe(&st.a, EINGABE_WEITER, 0, NULL);
	warten(0.5);
	PRUEFE_GLEICH(st.a.zuwiegen.anzahl, 2);
	PRUEFE_GLEICH(st.a.zuwiegen.gesamt_g, 480);

	/* Letzten Posten rückgängig machen */
	ablauf_eingabe(&st.a, EINGABE_ZURUECKSETZEN, 1, NULL);
	PRUEFE_GLEICH(st.a.zuwiegen.anzahl, 1);
	PRUEFE_GLEICH(st.a.zuwiegen.gesamt_g, 300);

	/* Ganz leeren */
	ablauf_eingabe(&st.a, EINGABE_ZURUECKSETZEN, 0, NULL);
	PRUEFE(!st.a.zuwiegen.aktiv);
	PRUEFE_GLEICH(st.a.seite, SEITE_WIEGEN);
}

static void timer_laeuft_pausiert_laeuft_ab_und_haelt_wach(void)
{
	starten();
	warten(1.0);
	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_TIMER, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_TIMER);

	/* Auf 4 Minuten stellen (Standard 5 min -> -2 Schritte à 30 s) */
	ablauf_eingabe(&st.a, EINGABE_DREHEN, -2, NULL);
	PRUEFE_GLEICH(st.a.timer.rest_ms, 240000);

	/* Direkt auf 200 s (länger als Schlafzeit 3 min) stellen und starten */
	ablauf_eingabe(&st.a, EINGABE_WERT_SCHRITT, 200, NULL);
	ablauf_eingabe(&st.a, EINGABE_WEITER, 0, NULL);
	ablauf_eingabe(&st.a, EINGABE_SCHLIESSEN, 0, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_WIEGEN);
	PRUEFE(st.a.timer.laeuft);

	/* Nach 190 s darf die Waage trotz 3 min Schlafzeit nicht schlafen. */
	warten(190.0);
	PRUEFE(!st.a.schlaeft);
	sicht_t s;
	ablauf_sicht(&st.a, &s);
	PRUEFE(s.timer && s.timer_lokal && s.timer_laeuft);
	PRUEFE(s.timer_rest_ms > 5000 && s.timer_rest_ms < 15000);

	/* Pause und wieder weiter */
	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_TIMER, NULL);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(!st.a.timer.laeuft);
	int32_t rest_pause = st.a.timer.rest_ms;
	warten(3.0);
	PRUEFE_GLEICH(st.a.timer.rest_ms, rest_pause);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	ablauf_eingabe(&st.a, EINGABE_SCHLIESSEN, 0, NULL);

	/* Bis Ablauf warten */
	warten(15.0);
	ablauf_sicht(&st.a, &s);
	PRUEFE(s.timer_abgelaufen);
	PRUEFE_GLEICH(s.timer_rest_ms, 0);

	/* Ein kurzer Knopfdruck quittiert den abgelaufenen Timer statt zu tarieren. */
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(!st.a.timer.abgelaufen);
	PRUEFE(!st.a.timer.aktiv);
	PRUEFE(!st.w.tara_aktiv);
}

static void stueckzaehlen_misst_ein_und_zaehlt(void)
{
	starten();
	warten(1.0);
	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_STUECK, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_STUECK);

	/* Leere Platte wird sauber abgewiesen mit Hinweis. */
	ablauf_eingabe(&st.a, EINGABE_WEITER, 0, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_STUECK);
	PRUEFE(st.a.fehler[0] != '\0');

	/* 10 Stück à 12,5 g = 125 g auflegen und einmessen. */
	st.last = 125.0;
	warten(1.5);
	ablauf_eingabe(&st.a, EINGABE_ZEILE, 1, NULL); /* Index 1 = 10 Stück */
	ablauf_eingabe(&st.a, EINGABE_WEITER, 0, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_WIEGEN);
	PRUEFE(st.a.stueck.aktiv);

	/* 375 g -> 30 Stück */
	st.last = 375.0;
	warten(1.5);
	sicht_t s;
	ablauf_sicht(&st.a, &s);
	PRUEFE(s.stueck_aktiv);
	PRUEFE_GLEICH(s.stueck_anzahl, 30);
	PRUEFE_NAHE(s.stueck_einzel_g, 12.5, 0.2);
}

static void baeckerprozente_und_rezept_skalierung(void)
{
	starten();
	st.last = 500.0; /* 500 g Mehl */
	warten(1.5);
	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_BAECKER, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_BAECKER);
	PRUEFE_GLEICH(st.a.baecker_entwurf_g, 500);
	ablauf_eingabe(&st.a, EINGABE_WEITER, 0, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_WIEGEN);
	PRUEFE(st.a.baecker.aktiv);

	/* Tara und 325 g Wasser = 65 % Hydration */
	ablauf_eingabe(&st.a, EINGABE_TARA, 0, NULL);
	warten(0.5);
	st.last = 825.0;
	warten(1.5);
	sicht_t s;
	ablauf_sicht(&st.a, &s);
	PRUEFE(s.baecker_aktiv);
	PRUEFE_NAHE(s.baecker_prozent, 65.0, 0.5);

	/* Rezept-Skalierung im Kochmodus: 100 % -> 125 % -> 150 % */
	ablauf_kanal(&st.a, true);
	stand_t stnd;
	memset(&stnd, 0, sizeof(stnd));
	stnd.nr = 1;
	stnd.kochen_da = true;
	snprintf(stnd.kochen.rezept_id, STAND_ID_MAX, "r1");
	snprintf(stnd.kochen.titel, STAND_TITEL_MAX, "Sauerteig");
	stnd.kochen.seiten = 5;
	stnd.kochen.anzahl_wiegen = 1;
	snprintf(stnd.kochen.wiegen[0].id, STAND_ID_MAX, "z1");
	snprintf(stnd.kochen.wiegen[0].name, STAND_NAME_MAX, "Mehl");
	stnd.kochen.wiegen[0].ziel_g = 500.0f;
	ablauf_stand(&st.a, &stnd);
	ablauf_eingabe(&st.a, EINGABE_WERKZEUGE, 0, NULL);
	ablauf_eingabe(&st.a, EINGABE_ZEILE, WERKZEUG_SKALIEREN, NULL); /* 125 % */
	ablauf_eingabe(&st.a, EINGABE_ZEILE, WERKZEUG_SKALIEREN, NULL); /* 150 % */
	ablauf_eingabe(&st.a, EINGABE_SCHLIESSEN, 0, NULL);
	ablauf_sicht(&st.a, &s);
	PRUEFE_GLEICH(s.koch_skalierung, 150);
	PRUEFE_NAHE(s.ziel_g, 750.0, 0.1);
}

static void wert_halten_und_freies_ziel(void)
{
	starten();
	st.last = 248.0;
	warten(1.5);
	/* Doppeltipp (Standard: Wert halten) friert 248 g ein. */
	ablauf_eingabe(&st.a, EINGABE_DOPPELDIPP, 0, NULL);
	st.last = 0.0;
	warten(1.5);
	sicht_t s;
	ablauf_sicht(&st.a, &s);
	PRUEFE(s.halten);
	PRUEFE_GLEICH(s.gramm, 248);

	/* Erneuter Doppeltipp löst Halten. */
	ablauf_eingabe(&st.a, EINGABE_DOPPELDIPP, 0, NULL);
	ablauf_sicht(&st.a, &s);
	PRUEFE(!s.halten);
	PRUEFE_GLEICH(s.gramm, 0);

	/* Freies Zielgewicht setzen und löschen. */
	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_ZIEL, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_ZIEL_STELLEN);
	ablauf_eingabe(&st.a, EINGABE_WERT_SCHRITT, 150, NULL); /* 250 + 150 = 400 g */
	ablauf_eingabe(&st.a, EINGABE_WEITER, 0, NULL);
	ablauf_sicht(&st.a, &s);
	PRUEFE_GLEICH(s.ziel_frei_g, 400);

	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_ZIEL, NULL);
	ablauf_eingabe(&st.a, EINGABE_ZURUECKSETZEN, 0, NULL);
	ablauf_sicht(&st.a, &s);
	PRUEFE_GLEICH(s.ziel_frei_g, 0);
}

static void kuerzel_belegung_aendern_speichern_und_ausfuehren(void)
{
	uint8_t b[AUSLOESER_ANZAHL], gelesen[AUSLOESER_ANZAHL];
	kuerzel_standard(b);
	PRUEFE_GLEICH(b[AUSLOESER_KNOPF_KURZ], AKTION_TARA);
	PRUEFE_GLEICH(b[AUSLOESER_DOPPELDIPP], AKTION_HALTEN);
	PRUEFE_GLEICH(b[AUSLOESER_WISCHEN_OBEN], AKTION_WERKZEUGE);

	/* Rundtrip über Textformat (für Simulator-Speicherung). */
	b[AUSLOESER_KNOPF_KURZ] = AKTION_HALTEN;
	b[AUSLOESER_DREHEN] = AKTION_HELLIGKEIT;
	b[AUSLOESER_WISCHEN_LINKS] = AKTION_TIMER;
	char buf[512];
	kuerzel_schreiben(b, buf, sizeof(buf));
	kuerzel_lesen(buf, gelesen);
	for (int i = 0; i < AUSLOESER_ANZAHL; i++) PRUEFE_GLEICH(gelesen[i], b[i]);

	/* Ungültige Zuordnung (Helligkeit auf Wischen) fällt auf Standard zurück. */
	gelesen[AUSLOESER_WISCHEN_LINKS] = AKTION_HELLIGKEIT;
	kuerzel_pruefen(gelesen);
	PRUEFE_GLEICH(gelesen[AUSLOESER_WISCHEN_LINKS], AKTION_EINHEIT);

	/* Belegung im Ablauf über SEITE_KUERZEL umstellen und prüfen. */
	starten();
	st.last = 310.0;
	warten(1.5);
	ablauf_eingabe(&st.a, EINGABE_EINSTELLUNGEN, 0, NULL);
	ablauf_eingabe(&st.a, EINGABE_ZEILE, 6, NULL); /* Kürzel und Gesten */
	PRUEFE_GLEICH(st.a.seite, SEITE_KUERZEL);
	/* Knopf kurz (Zeile 0) auf Wert halten stellen */
	ablauf_eingabe(&st.a, EINGABE_ZEILE, 0, NULL);
	ablauf_eingabe(&st.a, EINGABE_WERT_SCHRITT, AKTION_HALTEN, NULL);
	/* Drehen (Zeile 2) auf Helligkeit stellen */
	ablauf_eingabe(&st.a, EINGABE_ZEILE, 2, NULL);
	ablauf_eingabe(&st.a, EINGABE_WERT_SCHRITT, AKTION_HELLIGKEIT, NULL);
	/* Zurück zu Einstellungen, dann zu Wiegen */
	ablauf_eingabe(&st.a, EINGABE_SCHLIESSEN, 0, NULL);
	ablauf_eingabe(&st.a, EINGABE_SCHLIESSEN, 0, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_WIEGEN);

	/* Jetzt friert Knopf kurz ein, statt zu tarieren; Drehen ändert Helligkeit. */
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(st.a.halten);
	PRUEFE(!st.w.tara_aktiv);
	ablauf_eingabe(&st.a, EINGABE_DREHEN, 2, NULL);
	PRUEFE_GLEICH(st.a.einst.helligkeit, 80);

	/* 3 s Halten (EINGABE_KNOPF_AUS) bleibt unbelegbar immer Aus. */
	ablauf_eingabe(&st.a, EINGABE_KNOPF_AUS, 0, NULL);
	PRUEFE(st.a.aus_befohlen);
}

/* Seiten mit einem Wert: Drehen ändert ihn, Drücken bestätigt und geht auf
 * den Knopf, von dort erreicht Drehen Abbrechen, "Aus" und wieder den Wert.
 * Werkzeuge und Kürzel: hinter der letzten Zeile liegen die Knöpfe. */
static void drehknopf_erreicht_jedes_element(void)
{
	starten();
	warten(1.0);
	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_ZIEL, NULL);
	PRUEFE_GLEICH(st.a.fokus_knopf, FOKUS_WERT_ZAHL);
	ablauf_eingabe(&st.a, EINGABE_DREHEN, 5, NULL);
	PRUEFE_GLEICH(st.a.ziel_entwurf_g, 375);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(st.a.fokus_knopf, FOKUS_WERT_KNOPF);
	PRUEFE_GLEICH(st.a.ziel_frei_g, 0);
	/* Ohne Ziel gibt es kein "Aus": zurück über Abbrechen auf den Wert. */
	ablauf_eingabe(&st.a, EINGABE_DREHEN, -1, NULL);
	PRUEFE_GLEICH(st.a.fokus_knopf, FOKUS_WERT_ABBRECHEN);
	ablauf_eingabe(&st.a, EINGABE_DREHEN, -1, NULL);
	PRUEFE_GLEICH(st.a.fokus_knopf, FOKUS_WERT_ZAHL);
	ablauf_eingabe(&st.a, EINGABE_DREHEN, 1, NULL);
	PRUEFE_GLEICH(st.a.ziel_entwurf_g, 400);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(st.a.ziel_frei_g, 400);
	PRUEFE_GLEICH(st.a.seite, SEITE_WIEGEN);

	/* Mit Ziel: "Aus" liegt zwischen Abbrechen und dem Wert und löscht. */
	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_ZIEL, NULL);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	ablauf_eingabe(&st.a, EINGABE_DREHEN, -2, NULL);
	PRUEFE_GLEICH(st.a.fokus_knopf, FOKUS_WERT_AUS);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(st.a.ziel_frei_g, 0);
	PRUEFE_GLEICH(st.a.seite, SEITE_WIEGEN);

	/* Ein laufender Timer hat keinen Wert zum Drehen: Fokus auf Pause. */
	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_TIMER, NULL);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(st.a.timer.laeuft);
	ablauf_eingabe(&st.a, EINGABE_DREHEN, -1, NULL);
	PRUEFE_GLEICH(st.a.fokus_knopf, FOKUS_WERT_ABBRECHEN);
	ablauf_eingabe(&st.a, EINGABE_DREHEN, -5, NULL);
	PRUEFE_GLEICH(st.a.fokus_knopf, FOKUS_WERT_AUS);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(!st.a.timer.aktiv);
	PRUEFE_GLEICH(st.a.fokus_knopf, FOKUS_WERT_ZAHL);
	ablauf_eingabe(&st.a, EINGABE_SCHLIESSEN, 0, NULL);

	/* Werkzeuge: hinter den acht Werkzeugen und Aufnehmen "Fertig". */
	ablauf_eingabe(&st.a, EINGABE_WERKZEUGE, 0, NULL);
	ablauf_eingabe(&st.a, EINGABE_DREHEN, 20, NULL);
	PRUEFE_GLEICH(st.a.auswahl, WERKZEUG_AUFNEHMEN + 1);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_WIEGEN);

	/* Kürzel: hinter den Auslösern "Standard", dann "Fertig". */
	ablauf_eingabe(&st.a, EINGABE_AKTION, AKTION_EINSTELLUNGEN, NULL);
	ablauf_eingabe(&st.a, EINGABE_ZEILE, 6, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_KUERZEL);
	st.a.einst.kuerzel[AUSLOESER_KNOPF_KURZ] = AKTION_HALTEN;
	ablauf_eingabe(&st.a, EINGABE_DREHEN, AUSLOESER_ANZAHL, NULL);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(st.a.einst.kuerzel[AUSLOESER_KNOPF_KURZ], AKTION_TARA);
	PRUEFE(!st.a.wert_aendern);
	/* Dort gibt es keine Aktion zu setzen, und daneben wird nichts
	 * überschrieben (hinter den Kürzeln stehen die Töne). */
	einstellungen_t vorher = st.a.einst;
	ablauf_eingabe(&st.a, EINGABE_WERT_SCHRITT, AKTION_TIMER, NULL);
	ablauf_eingabe(&st.a, EINGABE_DREHEN, 1, NULL);
	ablauf_eingabe(&st.a, EINGABE_WERT_SCHRITT, AKTION_TIMER, NULL);
	PRUEFE(memcmp(&vorher, &st.a.einst, sizeof(vorher)) == 0);
	ablauf_eingabe(&st.a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_GLEICH(st.a.seite, SEITE_EINSTELLUNGEN);
}

int main(void)
{
	LAUF(einheiten_umrechnen_und_formatieren);
	LAUF(zuwiegen_sammelt_zwischensummen_und_tariert);
	LAUF(timer_laeuft_pausiert_laeuft_ab_und_haelt_wach);
	LAUF(stueckzaehlen_misst_ein_und_zaehlt);
	LAUF(baeckerprozente_und_rezept_skalierung);
	LAUF(wert_halten_und_freies_ziel);
	LAUF(kuerzel_belegung_aendern_speichern_und_ausfuehren);
	LAUF(drehknopf_erreicht_jedes_element);
	return pruef_ende("test_funktionen");
}
