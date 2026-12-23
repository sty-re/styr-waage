/*
 * Werkzeugblatt und seine Funktionen: Zielgewicht, Zuwiegen,
 * Küchentimer, Stückzählen, Bäckerprozente.
 *
 * Ziel, Bäckerprozente, Stückzählen und der Timer sind Seiten mit einem
 * Wert (wert_seite_bauen): Drehen ändert ihn, Drücken bestätigt und geht
 * auf den Knopf.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

/* --- Werkzeuge: acht Zellen in zwei Spalten -------------------------------- */

#define W_ZELLE_B (BREITE / 2)
#define W_ZELLE_H 64
#define W_ZEILEN 4
#define W_AUFNEHMEN_B 188
#define W_SKALA_X 252
#define W_SKALA_B 262

static void werkzeuge_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.mit_kochen_skala = si->kochen_aktiv;
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	z_titel_setzen(ansicht.kopf_titel, "Werkzeuge");
	for (int i = 0; i < 2 * W_ZEILEN; i++)
		z_zeile_bauen_bei(s, &ansicht.z_zeilen[i], (i / W_ZEILEN) * W_ZELLE_B, Z_ZEILE_Y + (i % W_ZEILEN) * W_ZELLE_H,
		                  W_ZELLE_B, W_ZELLE_H, EINGABE_ZEILE, i);
	if (ansicht.mit_kochen_skala)
		ansicht.fuss_mitte = z_aktion(s, "", W_SKALA_X, W_SKALA_B, Z_FUSS_MITTE, false, EINGABE_ZEILE, WERKZEUG_SKALIEREN);
	ansicht.fuss_links = z_aktion(s, "", Z_RAND, W_AUFNEHMEN_B, Z_FUSS_MITTE, false, EINGABE_ZEILE, WERKZEUG_AUFNEHMEN);
	ansicht.knopf = z_knopf(s, "Fertig", NULL, EINGABE_SCHLIESSEN, 0);
	hinweis_kopf_bauen(s);
}

static void werkzeuge_zeigen(const sicht_t *s)
{
	static const char *const NAMEN[8] = {
		"Einheit", "Ziel", "Zuwiegen", "Timer", "B\xC3\xA4" "cker %", "St\xC3\xBC" "ck", "Halten", "Einstellungen",
	};
	char werte[8][24];
	memset(werte, 0, sizeof(werte));
	snprintf(werte[0], sizeof(werte[0]), "%s", einheit_kurz(s->einheit));
	if (s->ziel_frei_g > 0) snprintf(werte[1], sizeof(werte[1]), "%ld g", (long)s->ziel_frei_g);
	if (s->zuwiegen_aktiv) snprintf(werte[2], sizeof(werte[2]), "%d", s->zuwiegen_anzahl);
	if (s->timer && s->timer_lokal) {
		if (s->timer_abgelaufen) snprintf(werte[3], sizeof(werte[3]), "Fertig");
		else zeit_text(werte[3], sizeof(werte[3]), s->timer_rest_ms);
	}
	if (s->baecker_aktiv) snprintf(werte[4], sizeof(werte[4]), "%ld g", (long)s->baecker_basis_g);
	if (s->stueck_aktiv) snprintf(werte[5], sizeof(werte[5]), "%ld Stk", (long)s->stueck_anzahl);
	if (s->halten) snprintf(werte[6], sizeof(werte[6]), "An");

	for (int i = 0; i < 8; i++) {
		uint32_t wf = i == 0 ? FARBE_ZWEIT : (i == 3 && s->timer_abgelaufen) ? FARBE_WARNUNG : FARBE_AKZENT;
		z_zeile_setzen(&ansicht.z_zeilen[i], NAMEN[i], werte[i], s->auswahl == i, -1.0f, false, wf);
	}
	hinweis_kopf_zeigen(s);
	z_aktion_zeigen(ansicht.fuss_links, s->aufnehmen_startet ? "Startet" : s->auf.a ? "Aufnahme" : "Aufnehmen",
	                s->auf.a ? FARBE_AKZENT : FARBE_ZWEIT, s->auswahl == WERKZEUG_AUFNEHMEN);
	int anzahl = ansicht.mit_kochen_skala ? WERKZEUG_SKALIEREN + 1 : WERKZEUG_AUFNEHMEN + 1;
	if (ansicht.fuss_mitte) {
		char sk[32];
		snprintf(sk, sizeof(sk), "Skalieren %d %%", s->koch_skalierung);
		z_aktion_zeigen(ansicht.fuss_mitte, sk, FARBE_ZWEIT, s->auswahl == WERKZEUG_SKALIEREN);
	}
	knopf_fokus(ansicht.knopf, s->auswahl >= anzahl);
}

static bool werkzeuge_neu(const sicht_t *s)
{
	return s->kochen_aktiv != ansicht.mit_kochen_skala;
}

/* --- Zielgewicht stellen ------------------------------------------------------ */

static void ziel_stellen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	wert_seite_bauen(s, "Ziel", "L\xC3\xB6schen", "Setzen", NULL);
}

static void ziel_stellen_zeigen(const sicht_t *s)
{
	char z[24];
	snprintf(z, sizeof(z), "%ld", (long)s->ziel_entwurf_g);
	z_zahl_setzen(ansicht.gross, z, "g");
	wert_seite_zeigen(s, true, s->ziel_frei_g > 0);
}

/* --- Zuwiegen mit Zwischensummen ---------------------------------------------- */

#define Z_WIEGEN_B 152
#define Z_LEEREN_X 216
#define Z_LEEREN_B 160

static void zuwiegen_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	z_titel_setzen(ansicht.kopf_titel, "Zuwiegen");
	ansicht.kopf_rechts = z_text(s, &styr_zeile_44_fett, FARBE_AKZENT, Z_KOPF_RECHTS_X, Z_RECHTS - Z_KOPF_RECHTS_X,
	                             Z_KOPF_GRUNDLINIE, LV_TEXT_ALIGN_RIGHT);
	ansicht.status_links =
		z_text(s, &styr_aktion_34, FARBE_DRITT, Z_RAND, Z_INHALT_B, Z_STATUS_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
	ansicht.nebenknopf = z_aktion(s, "Wiegen", Z_RAND, Z_WIEGEN_B, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	ansicht.drittknopf = z_aktion(s, "Leeren", Z_LEEREN_X, Z_LEEREN_B, Z_FUSS_MITTE, false, EINGABE_ZURUECKSETZEN, 0);
	ansicht.knopf = z_knopf(s, "Merken", "Merken", EINGABE_WEITER, 0);
}

static void zuwiegen_zeigen(const sicht_t *s)
{
	int n = s->zuwiegen_anzahl;
	char ges[32], nr[24];
	snprintf(ges, sizeof(ges), "Gesamt %ld g", (long)s->zuwiegen_gesamt_g);
	text_setzen(ansicht.kopf_rechts, ges);
	snprintf(nr, sizeof(nr), "Zutat %d", n + 1);
	text_setzen(ansicht.status_links, nr);

	char z[24];
	gramm_text(z, sizeof(z), s->gramm);
	z_zahl_setzen(ansicht.gross, z, "g");

	knopf_text_setzen(ansicht.knopf, s->gramm > 0 || n == 0 ? "Merken" : "Fertig");
	knopf_aktiv(ansicht.knopf, s->gramm > 0 || n > 0);
	knopf_fokus(ansicht.knopf, s->fokus_knopf == 0);
	z_aktion_zustand(ansicht.drittknopf, FARBE_ZWEIT, s->fokus_knopf == 1);
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, s->fokus_knopf == 2);
	sichtbar_setzen(ansicht.drittknopf, n > 0);
}

/* --- Küchentimer: Ring und Zeit --------------------------------------------------- */

#define T_RING_D 208
#define T_RING_Y (Z_INHALT_MITTE - T_RING_D / 2)
#define T_RING_STAERKE 16
#define T_ZEIT_X (Z_RAND + T_RING_D + Z_SPALTE)

static void timer_seite_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	/* Die Zeit steht neben dem Ring, nicht an der Kante der Zahl. */
	ansicht.ring = z_ring_bauen(s, Z_RAND, T_RING_Y, T_RING_D, T_RING_STAERKE);
	ansicht.gross = z_zahl_bauen_bei(s, z_grundlinie_mittig(&styr_zahl_184, Z_INHALT_MITTE), T_ZEIT_X, Z_RECHTS, false);
	wert_seite_bauen(s, "K\xC3\xBC" "chentimer", "L\xC3\xB6schen", "Start", "Pause");
}

static void timer_seite_zeigen(const sicht_t *s)
{
	char t[16];
	minuten_text(t, sizeof(t), s->timer_rest_ms);
	z_zahl_setzen(ansicht.gross, t, NULL);
	uint32_t farbe = s->timer_abgelaufen ? FARBE_WARNUNG : s->timer_laeuft ? FARBE_AKZENT : FARBE_TEXT;
	z_zahl_farbe(ansicht.gross, farbe);
	float anteil = s->timer_dauer_ms > 0 ? (float)s->timer_rest_ms / (float)s->timer_dauer_ms : 0.0f;
	z_ring_setzen(ansicht.ring, anteil, s->timer_laeuft ? FARBE_AKZENT : FARBE_DRITT);

	knopf_text_setzen(ansicht.knopf, s->timer_laeuft ? "Pause" : s->timer_abgelaufen ? "Neu" : "Start");
	wert_seite_zeigen(s, !s->timer_laeuft, s->timer);
}

/* --- Stückzählen -------------------------------------------------------------- */

static void stueck_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	wert_seite_bauen(s, "St\xC3\xBC" "ckz\xC3\xA4hlen", "Beenden", "Einmessen", NULL);
}

static void stueck_zeigen(const sicht_t *s)
{
	int idx = s->stueck_ref_idx >= 0 && s->stueck_ref_idx < 4 ? s->stueck_ref_idx : 1;
	int ref = STUECK_REFERENZEN[idx];
	char z[16];
	snprintf(z, sizeof(z), "%d", ref);
	z_zahl_setzen(ansicht.gross, z, "Stk");

	/* Was beim Einmessen herauskäme, oder warum es nicht geht. */
	char st[48] = "";
	uint32_t sf = FARBE_AKZENT;
	if (s->fehler && s->fehler[0]) {
		snprintf(st, sizeof(st), "%s", s->fehler);
		sf = FARBE_WARNUNG;
	} else if (s->gramm >= 1) {
		int zehntel = (int)lroundf(((float)s->gramm / (float)ref) * 10.0f);
		snprintf(st, sizeof(st), "je %d,%d g", zehntel / 10, zehntel % 10);
	}
	text_setzen(ansicht.status_links, st);
	farbe_setzen(ansicht.status_links, sf);
	wert_seite_zeigen(s, true, s->stueck_aktiv);
}

/* --- Bäckerprozente ----------------------------------------------------------- */

static void baecker_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	wert_seite_bauen(s, "B\xC3\xA4" "ckerprozente", "Beenden", "Setzen", NULL);
	text_setzen(ansicht.status_links, "Basis");
}

static void baecker_zeigen(const sicht_t *s)
{
	char z[24];
	snprintf(z, sizeof(z), "%ld", (long)s->baecker_entwurf_g);
	z_zahl_setzen(ansicht.gross, z, "g");
	wert_seite_zeigen(s, true, s->baecker_aktiv);
}

const seitenart_t seite_werkzeuge = {werkzeuge_bauen, werkzeuge_zeigen, werkzeuge_neu, false};
const seitenart_t seite_ziel_stellen = {ziel_stellen_bauen, ziel_stellen_zeigen, NULL, false};
const seitenart_t seite_zuwiegen = {zuwiegen_bauen, zuwiegen_zeigen, NULL, false};
const seitenart_t seite_timer = {timer_seite_bauen, timer_seite_zeigen, NULL, false};
const seitenart_t seite_stueck = {stueck_bauen, stueck_zeigen, NULL, false};
const seitenart_t seite_baecker = {baecker_bauen, baecker_zeigen, NULL, false};
