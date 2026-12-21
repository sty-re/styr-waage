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

/* --- 14. WLAN, Einrichten, Tastatur, Zertifikat -------------------------- */

static void netz_getippt(lv_event_t *ev)
{
	if (gesten_war_wischen()) return;
	int i = (int)(intptr_t)lv_event_get_user_data(ev);
	if (ansicht.liste_erste + i < ansicht.anzahl_netze) stil_ereignis(EINGABE_ZEILE, ansicht.liste_erste + i, NULL);
}

static void wlan_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.kopf_titel = kopf_titel(s, "WLAN", 480, true);
	ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "2,4 GHz");
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("2,4 GHz", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);
	ansicht.anzahl_netze = si->anzahl_netze;
	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		zeile_bauen(s, &ansicht.zeilen[i], RAND, INHALT_Y + 1 + i * ZEILE_H, INHALT_B - 12, true, EINGABE_BERUEHRT, 0);
		lv_obj_set_clickable(ansicht.zeilen[i].zeile, true);
		lv_obj_add_event_cb(ansicht.zeilen[i].zeile, netz_getippt, LV_EVENT_CLICKED, (void *)(intptr_t)i);
	}
	scroll_leiste_bauen(s);
	fuss_sekundaer(s, LV_SYMBOL_LEFT "  Abbrechen", 204, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, LV_SYMBOL_REFRESH "  Neu suchen", 248, EINGABE_NEU_SUCHEN, 0);
}

static void wlan_zeigen(const sicht_t *s)
{
	int n = s->anzahl_netze;
	int erste = ansicht.liste_erste;
	if (s->auswahl < erste) erste = s->auswahl;
	if (s->auswahl >= erste + LISTEN_ZEILEN) erste = s->auswahl - LISTEN_ZEILEN + 1;
	if (erste > n - LISTEN_ZEILEN) erste = n - LISTEN_ZEILEN;
	if (erste < 0) erste = 0;
	ansicht.liste_erste = erste;

	for (int i = 0; i < LISTEN_ZEILEN; i++) {
		int k = erste + i;
		if (k < n) {
			text_setzen(ansicht.zeilen[i].name, s->netze[k].ssid);
			text_setzen(ansicht.zeilen[i].wert, s->netze[k].offen ? "Offen" : LV_SYMBOL_WIFI);
			lv_obj_set_style_text_font(ansicht.zeilen[i].wert, s->netze[k].offen ? &styr_klein_28 : &styr_aktion_34, 0);
			sichtbar_setzen(ansicht.zeilen[i].winkel, true);
			zeile_fokus(&ansicht.zeilen[i], k == s->auswahl, k == s->auswahl ? FARBE_AKZENT : FARBE_DRITT);
			sichtbar_setzen(ansicht.zeilen[i].zeile, true);
		} else if (i == 0) {
			text_setzen(ansicht.zeilen[0].name, s->suche_laeuft ? "Suche l\xC3\xA4uft" : "Kein WLAN gefunden");
			text_setzen(ansicht.zeilen[0].wert, "");
			sichtbar_setzen(ansicht.zeilen[0].winkel, false);
			zeile_fokus(&ansicht.zeilen[0], false, FARBE_DRITT);
			farbe_setzen(ansicht.zeilen[0].name, FARBE_DRITT);
			sichtbar_setzen(ansicht.zeilen[0].zeile, true);
		} else {
			sichtbar_setzen(ansicht.zeilen[i].zeile, false);
		}
	}
	scroll_leiste_setzen(erste, LISTEN_ZEILEN, n);
}

static void eingabe_bauen(lv_obj_t *s, const char *titel, tastatur_art_t art, const char *vorbelegung)
{
	ansicht.kopf_titel = text_neu(s, &styr_titel_48, FARBE_TEXT, "");
	lv_label_set_long_mode(ansicht.kopf_titel, LV_LABEL_LONG_MODE_DOTS);
	const lv_font_t *f = textbreite(titel ? titel : "", &styr_titel_48) > 520 ? &styr_aktion_34 : &styr_titel_48;
	lv_obj_set_style_text_font(ansicht.kopf_titel, f, 0);
	lv_obj_set_size(ansicht.kopf_titel, 520, f->line_height);
	lv_obj_set_pos(ansicht.kopf_titel, RAND, (72 - f->line_height) / 2);
	text_setzen(ansicht.kopf_titel, titel);

	lv_obj_t *abb = knopf_sekundaer(s, "Abbrechen", 204, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	lv_obj_set_size(abb, 204, 60);
	lv_obj_set_pos(abb, BREITE - RAND - 204, 8);

	ansicht.feld = tastatur_neu(s, art, vorbelegung, 78);
	ansicht.fehler = text_neu(s, &styr_klein_28, FARBE_WARNUNG, "");
	lv_obj_set_pos(ansicht.fehler, RAND, 140);
	ansicht.tastatur_klicks = 0;
}

static void eingabe_zeigen(const sicht_t *s)
{
	if (s->beschaeftigt) {
		text_setzen(ansicht.fehler, s->seite == SEITE_KOPPELCODE ? "Koppelt..."
		                      : s->seite == SEITE_ADRESSE  ? "Pr\xC3\xBC" "ft Zertifikat..."
		                                                   : "");
		farbe_setzen(ansicht.fehler, FARBE_AKZENT);
	} else {
		text_setzen(ansicht.fehler, s->fehler);
		farbe_setzen(ansicht.fehler, FARBE_WARNUNG);
	}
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

static void verbinden_bauen(lv_obj_t *s, const sicht_t *si)
{
	lv_obj_t *ic = text_neu(s, &styr_aktion_34, FARBE_AKZENT, LV_SYMBOL_WIFI);
	text_mittig(ic, BREITE / 2, 168);
	lv_obj_t *a = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Verbinde mit");
	text_mittig(a, BREITE / 2, 224);
	lv_obj_t *b = text_neu(s, &styr_titel_48, FARBE_TEXT, si->ssid);
	text_mittig(b, BREITE / 2, 286);
	fuss_sekundaer(s, "Abbrechen", 200, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
}



static void gekoppelt_bauen(lv_obj_t *s, const sicht_t *si) { fertig_bauen(s, "Gekoppelt", si->waage_name); }

static void zertifikat_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.kopf_titel = kopf_titel(s, "Fingerabdruck", 420, true);
	ansicht.kopf_rechts = text_neu(s, &styr_klein_28, FARBE_DRITT, "Mit Styr vergleichen");
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite("Mit Styr vergleichen", &styr_klein_28),
	               (KOPF_H - styr_klein_28.line_height) / 2);

	const char *t = si->abdruck ? si->abdruck : "";
	int32_t spalte = 156, zeile = 56;
	int32_t links_x = (BREITE - 3 * spalte - textbreite("DDDD", &styr_text_36)) / 2;
	for (int z = 0; z < 4; z++) {
		for (int g = 0; g < 4; g++) {
			char gruppe[5] = "";
			for (int k = 0; k < 4 && *t && *t != ' ' && *t != '\n'; k++) gruppe[k] = *t++;
			if (*t == ' ' || *t == '\n') t++;
			lv_obj_t *l = text_neu(s, &styr_text_36, FARBE_TEXT, gruppe);
			text_links(l, links_x + g * spalte, 152 + z * zeile);
		}
	}
	fuss_sekundaer(s, "Abbrechen", 196, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, "Best\xC3\xA4tigen", 240, EINGABE_WEITER, 0);
}

static void zertifikat_zeigen(const sicht_t *s)
{
	knopf_fokus(ansicht.knopf, s->fokus_knopf == 0, true);
	knopf_fokus(ansicht.nebenknopf, s->fokus_knopf == 1, false);
}

static void zertifikat_fehler_bauen(lv_obj_t *s, const sicht_t *si)
{
	lv_obj_t *ic = text_neu(s, &styr_aktion_34, FARBE_WARNUNG, LV_SYMBOL_WARNING);
	text_mittig(ic, BREITE / 2, 156);
	lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_WARNUNG, zertifikat_titel(si->zertifikat));
	text_mittig(a, BREITE / 2, 224);
	lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT, zertifikat_grund(si->zertifikat));
	text_mittig(b, BREITE / 2, 282);
	fuss_sekundaer(s, "Wiegen", 184, FARBE_TEXT, EINGABE_SCHLIESSEN, 0);
	fuss_primaer(s, "Neu koppeln", 248, EINGABE_WEITER, 0);
}

static bool wlan_neu(const sicht_t *s)
{
	return s->anzahl_netze != ansicht.anzahl_netze;
}

const seitenart_t seite_wlan = {wlan_bauen, wlan_zeigen, wlan_neu, false};
const seitenart_t seite_kennwort = {kennwort_bauen, eingabe_zeigen, NULL, false};
const seitenart_t seite_verbinden = {verbinden_bauen, NULL, NULL, false};
const seitenart_t seite_adresse = {adresse_bauen, eingabe_zeigen, NULL, false};
const seitenart_t seite_koppelcode = {code_bauen, eingabe_zeigen, NULL, false};
const seitenart_t seite_gekoppelt = {gekoppelt_bauen, NULL, NULL, false};
const seitenart_t seite_zertifikat = {zertifikat_bauen, zertifikat_zeigen, NULL, false};
const seitenart_t seite_zertifikat_fehler = {zertifikat_fehler_bauen, zertifikat_zeigen, NULL, false};
