/*
 * Einrichten: WLAN wählen, Kennwort, Adresse und Koppelcode über die
 * Tastatur, Verbinden, Gekoppelt, Fingerabdruck der CA, abgelehntes
 * Zertifikat.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"
#include "tastatur.h"

#define F_ABBRECHEN_B 176

/* --- WLAN: die Netze, dahinter Abbrechen und Neu suchen ---------------------- */

static void wlan_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.anzahl_netze = si->anzahl_netze;
	liste_bauen(s, "WLAN");
	ansicht.nebenknopf = z_aktion(s, "Abbrechen", Z_RAND, F_ABBRECHEN_B, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	ansicht.fuss_rechts = z_aktion(s, "Neu suchen", Z_KOPF_RECHTS_X, Z_RECHTS - Z_KOPF_RECHTS_X, Z_FUSS_MITTE, true,
	                               EINGABE_NEU_SUCHEN, 0);
}

static void wlan_zeigen(const sicht_t *s)
{
	int n = s->anzahl_netze;
	int erste = liste_fenster(s->auswahl, n);
	for (int i = 0; i < Z_ZEILEN; i++) {
		int k = erste + i;
		z_zeile_t *z = &ansicht.z_zeilen[i];
		if (k < n) {
			z_zeile_setzen(z, s->netze[k].ssid, s->netze[k].offen ? "Offen" : "", k == s->auswahl, -1.0f, false,
			               FARBE_DRITT);
		} else if (i == 0) {
			z_zeile_hinweis(z, s->suche_laeuft ? "Suche l\xC3\xA4uft" : "Kein WLAN gefunden");
		}
		sichtbar_setzen(z->zeile, k < n || i == 0);
	}
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, s->auswahl == n);
	z_aktion_zustand(ansicht.fuss_rechts, FARBE_ZWEIT, s->auswahl == n + 1);
}

static bool wlan_neu(const sicht_t *s)
{
	return s->anzahl_netze != ansicht.anzahl_netze;
}

/* --- Kennwort, Adresse, Koppelcode -------------------------------------------- */

/* Kopf: der Titel, oder an seiner Stelle, was gerade läuft oder schiefging. */
static void eingabe_bauen(lv_obj_t *s, const char *titel, tastatur_art_t art, const char *vorbelegung)
{
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	z_titel_setzen(ansicht.kopf_titel, titel);
	ansicht.meldung = z_titel(s, Z_INHALT_B);
	sichtbar_setzen(ansicht.meldung, false);
	ansicht.feld = tastatur_neu(s, art, vorbelegung);
	ansicht.tastatur_klicks = 0;
}

static void eingabe_zeigen(const sicht_t *s)
{
	const char *m = "";
	uint32_t mf = FARBE_WARNUNG;
	if (s->beschaeftigt) {
		m = s->seite == SEITE_KOPPELCODE ? "Koppelt" : s->seite == SEITE_ADRESSE ? "Pr\xC3\xBC" "ft Zertifikat" : "";
		mf = FARBE_AKZENT;
	} else if (s->fehler) {
		m = s->fehler;
	}
	z_titel_setzen(ansicht.meldung, m);
	farbe_setzen(ansicht.meldung, mf);
	sichtbar_setzen(ansicht.meldung, m[0] != '\0');
	sichtbar_setzen(ansicht.kopf_titel, m[0] == '\0');
	tastatur_bereit(ansicht.feld, !s->beschaeftigt);
	if (s->auswahl != 0) tastatur_fokus(ansicht.feld, s->auswahl);
	if (s->fokus_knopf != ansicht.tastatur_klicks) {
		ansicht.tastatur_klicks = s->fokus_knopf;
		tastatur_ausloesen(ansicht.feld);
	}
}

static void kennwort_bauen(lv_obj_t *s, const sicht_t *si) { eingabe_bauen(s, si->ssid, TASTATUR_KENNWORT, ""); }
static void adresse_bauen(lv_obj_t *s, const sicht_t *si) { eingabe_bauen(s, "Styr-Adresse", TASTATUR_ADRESSE, si->eingabe); }
static void code_bauen(lv_obj_t *s, const sicht_t *si) { (void)si; eingabe_bauen(s, "Koppelcode", TASTATUR_CODE, ""); }

/* --- Verbinden, Gekoppelt ------------------------------------------------------- */

#define V_NAME_GRUNDLINIE 248

static void verbinden_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	z_titel_setzen(ansicht.kopf_titel, "Verbinden");
	ansicht.text = z_text(s, &styr_titel_56, FARBE_ZWEIT, Z_RAND, Z_INHALT_B, V_NAME_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
	text_setzen(ansicht.text, si->ssid);
	/* Das Einzige, was der Knopf hier tut: abbrechen. */
	ansicht.nebenknopf = z_aktion(s, "Abbrechen", Z_RAND, F_ABBRECHEN_B, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, true);
}

static void gekoppelt_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	z_titel_setzen(ansicht.kopf_titel, "Gekoppelt");
	ansicht.text = z_text(s, &styr_titel_56, FARBE_AKZENT, Z_RAND, Z_INHALT_B, V_NAME_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
	text_setzen(ansicht.text, si->waage_name);
	ansicht.knopf = z_knopf(s, "Fertig", NULL, EINGABE_WEITER, 0);
	knopf_fokus(ansicht.knopf, true);
}

/* --- Fingerabdruck der eigenen CA ------------------------------------------------ */

#define A_SPALTE 176
#define A_ZEILE 56
#define A_GRUNDLINIE 168

static void zertifikat_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	z_titel_setzen(ansicht.kopf_titel, "Fingerabdruck");
	/* 16 Gruppen zu vier Zeichen, wie Styr sie zeigt. */
	const char *t = si->abdruck ? si->abdruck : "";
	for (int z = 0; z < 4; z++) {
		for (int g = 0; g < 4; g++) {
			char gruppe[5] = "";
			for (int k = 0; k < 4 && *t && *t != ' ' && *t != '\n'; k++) gruppe[k] = *t++;
			if (*t == ' ' || *t == '\n') t++;
			lv_obj_t *l = z_text(s, &styr_zeile_44, FARBE_TEXT, Z_RAND + g * A_SPALTE, A_SPALTE,
			                     A_GRUNDLINIE + z * A_ZEILE, LV_TEXT_ALIGN_LEFT);
			text_setzen(l, gruppe);
		}
	}
	ansicht.nebenknopf = z_aktion(s, "Abbrechen", Z_RAND, F_ABBRECHEN_B, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	ansicht.knopf = z_knopf(s, "Best\xC3\xA4tigen", NULL, EINGABE_WEITER, 0);
}

static void zertifikat_zeigen(const sicht_t *s)
{
	knopf_fokus(ansicht.knopf, s->fokus_knopf == 0);
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, s->fokus_knopf == 1);
}

static void zertifikat_fehler_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	z_titel_setzen(ansicht.kopf_titel, zertifikat_titel(si->zertifikat));
	farbe_setzen(ansicht.kopf_titel, FARBE_WARNUNG);
	lv_obj_t *b = text_neu(s, &styr_zeile_44, FARBE_ZWEIT, zertifikat_grund(si->zertifikat));
	lv_label_set_long_mode(b, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_line_space(b, 8, 0);
	lv_obj_set_pos(b, Z_RAND, Z_ZEILE_Y + 24);
	lv_obj_set_size(b, Z_INHALT_B, 3 * styr_zeile_44.line_height + 16);
	lv_obj_set_clickable(b, false);
	ansicht.nebenknopf = z_aktion(s, "Wiegen", Z_RAND, F_ABBRECHEN_B, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	ansicht.knopf = z_knopf(s, "Neu koppeln", NULL, EINGABE_WEITER, 0);
}

const seitenart_t seite_wlan = {wlan_bauen, wlan_zeigen, wlan_neu, false};
const seitenart_t seite_kennwort = {kennwort_bauen, eingabe_zeigen, NULL, false};
const seitenart_t seite_verbinden = {verbinden_bauen, NULL, NULL, false};
const seitenart_t seite_adresse = {adresse_bauen, eingabe_zeigen, NULL, false};
const seitenart_t seite_koppelcode = {code_bauen, eingabe_zeigen, NULL, false};
const seitenart_t seite_gekoppelt = {gekoppelt_bauen, NULL, NULL, false};
const seitenart_t seite_zertifikat = {zertifikat_bauen, zertifikat_zeigen, NULL, false};
const seitenart_t seite_zertifikat_fehler = {zertifikat_fehler_bauen, zertifikat_zeigen, NULL, false};
