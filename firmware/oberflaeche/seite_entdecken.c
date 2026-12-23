/*
 * Entdecken: Rezepte aus Styr durchblättern, die Zutaten eines Rezepts
 * ansehen, seine Schritte lesen.
 *
 * Hat ein Eintrag der Liste oder ein Schritt ein Foto, steht es links
 * (Z_FOTO_*) und der Text rechts daneben, auch solange es noch lädt; ohne
 * Foto steht der Text über die volle Breite. Im Fuß: zurück, Blättern mit der Nummer dazwischen und der
 * Knopf. Drehen blättert; hinter dem letzten Eintrag geht es auf den Fuß.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

#define E_ZURUECK_B 136
#define E_LINKS_X 192
#define E_PFEIL_B 64
#define E_NR_X (E_LINKS_X + E_PFEIL_B)
#define E_NR_B 112
#define E_RECHTS_X (E_NR_X + E_NR_B)
#define E_TEXT_X (Z_RAND + Z_FOTO_B + Z_SPALTE)
#define E_META_GRUNDLINIE 352

static int liste_modus(const sicht_t *s)
{
	if (!s->gekoppelt) return 0;
	if (s->entdecken_laedt) return 2;
	if (s->entdecken_offline) return 1;
	if (s->entdecken_leer || !s->entdecken_eintrag) return 3;
	return 4;
}

static int rezept_modus(const sicht_t *s)
{
	if (s->entdecken_laedt) return 0;
	if (s->entdecken_offline || !s->entdecken_rezept) return 1;
	return 2;
}

static void meta_text(char *aus, size_t n, int16_t minuten, int16_t portionen)
{
	if (minuten > 0 && portionen > 0)
		snprintf(aus, n, "%d Min., %d %s", minuten, portionen, portionen == 1 ? "Portion" : "Portionen");
	else if (minuten > 0)
		snprintf(aus, n, "%d Min.", minuten);
	else if (portionen > 0)
		snprintf(aus, n, "%d %s", portionen, portionen == 1 ? "Portion" : "Portionen");
	else
		aus[0] = '\0';
}

/* Das Foto links, unsichtbar bis es da ist. */
static void foto_bauen(lv_obj_t *s)
{
	lv_obj_t *rahmen = flaeche_neu(s, Z_RAND, Z_FOTO_Y, Z_FOTO_B, Z_FOTO_H, FARBE_GRUND, Z_RADIUS);
	lv_obj_set_style_clip_corner(rahmen, true, 0);
	lv_obj_set_clickable(rahmen, false);
	ansicht.bild = lv_image_create(rahmen);
	lv_obj_set_size(ansicht.bild, Z_FOTO_B, Z_FOTO_H);
	lv_image_set_inner_align(ansicht.bild, LV_IMAGE_ALIGN_COVER);
	lv_obj_set_clickable(ansicht.bild, false);
	lv_obj_set_hidden(ansicht.bild, true);
}

static void foto_zeigen(const sicht_t *s)
{
	if (!ansicht.bild) return;
	bool da = s->bild && aktuelles_foto;
	if (da) foto_setzen(ansicht.bild, aktuelles_foto);
	sichtbar_setzen(ansicht.bild, da);
}

/* Zurück, Blättern mit der Nummer und der Knopf. */
static void blaettern_bauen(lv_obj_t *s, const char *zurueck, eingabe_t zurueck_e, eingabe_t links_e,
                            eingabe_t rechts_e, const char *knopf, eingabe_t knopf_e)
{
	ansicht.nebenknopf = z_aktion(s, zurueck, Z_RAND, E_ZURUECK_B, Z_FUSS_MITTE, false, zurueck_e, 0);
	ansicht.drittknopf = z_aktion(s, LV_SYMBOL_LEFT, E_LINKS_X, E_PFEIL_B, Z_FUSS_MITTE, false, links_e, 0);
	const lv_font_t *f = &styr_aktion_34;
	ansicht.zusatz = z_text(s, f, FARBE_DRITT, E_NR_X, E_NR_B, z_grundlinie_mittig(f, Z_FUSS_MITTE),
	                        LV_TEXT_ALIGN_CENTER);
	ansicht.viertknopf = z_aktion(s, LV_SYMBOL_RIGHT, E_RECHTS_X, E_PFEIL_B, Z_FUSS_MITTE, true, rechts_e, 0);
	ansicht.knopf = z_knopf(s, knopf, "Ansehen", knopf_e, 0);
}

/* Die Pfeile gehören zum Blättern: hell, solange Drehen blättert. */
static void blaettern_zeigen(int nr, int anzahl, bool blaettern)
{
	char t[24];
	snprintf(t, sizeof(t), "%d / %d", nr, anzahl);
	text_setzen(ansicht.zusatz, t);
	uint32_t an = blaettern ? FARBE_AKZENT : FARBE_ZWEIT;
	/* Am Anfang und am Ende ist der Pfeil gedämpft und tut nichts. */
	z_aktion_zustand(ansicht.drittknopf, nr > 1 ? an : FARBE_RUHEND, false);
	z_aktion_zustand(ansicht.viertknopf, nr < anzahl ? an : FARBE_RUHEND, false);
	if (lv_obj_is_clickable(ansicht.drittknopf) != (nr > 1)) lv_obj_set_clickable(ansicht.drittknopf, nr > 1);
	if (lv_obj_is_clickable(ansicht.viertknopf) != (nr < anzahl)) lv_obj_set_clickable(ansicht.viertknopf, nr < anzahl);
}

/* --- Liste ----------------------------------------------------------------- */

static void liste_bauen_e(lv_obj_t *s, const sicht_t *si)
{
	ansicht.entdecken_modus = liste_modus(si);
	ansicht.mit_bild = si->bild_erwartet;
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	z_titel_setzen(ansicht.kopf_titel, "Entdecken");
	entdecken_kopf_bauen(s);

	switch (ansicht.entdecken_modus) {
	case 0:
		hinweis_bauen(s, "Nicht gekoppelt", "In den Einstellungen mit Styr verbinden.");
		ansicht.knopf = z_knopf(s, "Einrichten", NULL, EINGABE_WEITER, 0);
		break;
	case 1:
		hinweis_bauen(s, "Styr nicht erreichbar", "Die Rezepte erscheinen, sobald Styr wieder da ist.");
		ansicht.knopf = z_knopf(s, "Erneut", NULL, EINGABE_NEU_SUCHEN, 0);
		break;
	case 2: hinweis_bauen(s, "Rezepte werden geladen", NULL); break;
	case 3: hinweis_bauen(s, "Noch keine Rezepte in Styr", NULL); break;
	default: {
		int32_t x = Z_RAND;
		if (ansicht.mit_bild) {
			foto_bauen(s);
			x = E_TEXT_X;
		}
		ansicht.text = text_neu(s, &styr_titel_56, FARBE_TEXT, "");
		lv_label_set_long_mode(ansicht.text, LV_LABEL_LONG_MODE_DOTS);
		lv_obj_set_pos(ansicht.text, x, Z_FOTO_Y);
		lv_obj_set_size(ansicht.text, Z_RECHTS - x, 200);
		lv_obj_set_clickable(ansicht.text, false);
		ansicht.status_links =
			z_text(s, &styr_text_36, FARBE_ZWEIT, x, Z_RECHTS - x, E_META_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
		blaettern_bauen(s, "Wiegen", EINGABE_WIEGEN, EINGABE_MINUS, EINGABE_PLUS, "Ansehen", EINGABE_WEITER);
		return;
	}
	}
	ansicht.nebenknopf = z_aktion(s, "Wiegen", Z_RAND, E_ZURUECK_B, Z_FUSS_MITTE, false, EINGABE_WIEGEN, 0);
}

static void liste_zeigen(const sicht_t *s)
{
	entdecken_kopf_zeigen(s, s->entdecken_cache ? "Offline" : NULL, FARBE_DRITT);
	bool wiegen = s->fokus_knopf == FOKUS_ENTDECKEN_WIEGEN || !ansicht.knopf;
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, wiegen);
	knopf_fokus(ansicht.knopf, !wiegen);
	if (ansicht.entdecken_modus != 4 || !s->entdecken_eintrag) return;

	const entdecken_eintrag_t *e = s->entdecken_eintrag;
	foto_zeigen(s);
	/* Groß, wenn der Titel in zwei Zeilen passt, sonst 44 fett. */
	int32_t breite = lv_obj_get_style_width(ansicht.text, 0);
	lv_point_t p;
	lv_text_get_size(&p, e->titel, &styr_titel_56, 0, 0, breite, LV_TEXT_FLAG_NONE);
	schrift_setzen(ansicht.text, p.y <= 2 * styr_titel_56.line_height ? &styr_titel_56 : &styr_zeile_44_fett);
	text_setzen(ansicht.text, e->titel);
	char meta[48];
	meta_text(meta, sizeof(meta), e->minuten, e->portionen);
	text_setzen(ansicht.status_links, meta);

	int gesamt = s->entdecken_gesamt > s->entdecken_anzahl ? s->entdecken_gesamt : s->entdecken_anzahl;
	blaettern_zeigen(s->entdecken_index, gesamt, !wiegen);
}

static bool liste_neu(const sicht_t *s)
{
	return liste_modus(s) != ansicht.entdecken_modus || (ansicht.entdecken_modus == 4 && s->bild_erwartet != ansicht.mit_bild);
}

/* --- Rezept: die Zutaten, fünf je Seite --------------------------------------- */

#define R_ZEILE_H 52
#define R_MENGE_B 200
#define R_ZURUECK_B 112
#define R_SCHRITTE_X 176
#define R_SCHRITTE_B 128
#define R_AUFNEHMEN_X 328
#define R_AUFNEHMEN_B 184

static void rezept_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.entdecken_modus = rezept_modus(si);
	ansicht.entdecken_hat_schritte = si->entdecken_schritte > 0;
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	z_titel_setzen(ansicht.kopf_titel, si->entdecken_rezept ? si->entdecken_rezept->titel : "Rezept");
	entdecken_kopf_bauen(s);
	ansicht.nebenknopf = z_aktion(s, "Zur\xC3\xBC" "ck", Z_RAND, R_ZURUECK_B, Z_FUSS_MITTE, false, EINGABE_SCHLIESSEN, 0);
	hinweis_kopf_bauen(s);

	if (ansicht.entdecken_modus == 0) {
		hinweis_bauen(s, "Rezept wird geladen", NULL);
		return;
	}
	if (ansicht.entdecken_modus == 1) {
		hinweis_bauen(s, "Styr nicht erreichbar", "Das Rezept lie\xC3\x9F sich nicht laden.");
		return;
	}

	const lv_font_t *f = &styr_zeile_44;
	for (int i = 0; i < REZEPT_ZUTATEN; i++) {
		int32_t basis = z_grundlinie_mittig(f, Z_ZEILE_Y + i * R_ZEILE_H + R_ZEILE_H / 2);
		ansicht.z_zeilen[i].name = z_text(s, f, FARBE_TEXT, Z_RAND, Z_INHALT_B, basis, LV_TEXT_ALIGN_LEFT);
		ansicht.z_zeilen[i].wert =
			z_text(s, f, FARBE_AKZENT, Z_RECHTS - R_MENGE_B, R_MENGE_B, basis, LV_TEXT_ALIGN_RIGHT);
	}
	ansicht.scroll_daumen = flaeche_neu(s, BREITE - 8, Z_ZEILE_Y, 4, 0, FARBE_GRIFF, 2);
	lv_obj_set_clickable(ansicht.scroll_daumen, false);

	if (ansicht.entdecken_hat_schritte) {
		ansicht.drittknopf = z_aktion(s, "Schritte", R_SCHRITTE_X, R_SCHRITTE_B, Z_FUSS_MITTE, false, EINGABE_WEITER, 0);
		ansicht.viertknopf = z_aktion(s, "Aufnehmen", R_AUFNEHMEN_X, R_AUFNEHMEN_B, Z_FUSS_MITTE, false, EINGABE_AUFNEHMEN, 0);
	}
	ansicht.knopf = z_knopf(s, "Kochen", "Ansehen", EINGABE_KOCHEN_STARTEN, 0);
}

static void rezept_zeigen(const sicht_t *s)
{
	const entdecken_rezept_t *r = s->entdecken_rezept;
	char min[16] = "";
	if (r && r->minuten > 0) snprintf(min, sizeof(min), "%d Min.", r->minuten);
	if (!hinweis_kopf_zeigen(s)) entdecken_kopf_zeigen(s, min, FARBE_DRITT);
	if (r) z_titel_setzen(ansicht.kopf_titel, r->titel);
	int f = s->fokus_knopf;
	if (ansicht.entdecken_modus < 2 || !r) {
		z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, true);
		return;
	}

	for (int i = 0; i < REZEPT_ZUTATEN; i++) {
		int k = s->entdecken_zutat_ab + i;
		z_zeile_t *z = &ansicht.z_zeilen[i];
		bool da = k < r->anzahl_zutaten;
		if (da) {
			/* Der Name nimmt sich, was die Menge übrig lässt. */
			const char *menge = r->zutaten[k].menge;
			int32_t mb = menge[0] ? textbreite(menge, &styr_zeile_44) + 24 : 0;
			breite_setzen(z->name, Z_INHALT_B - mb);
			text_setzen(z->name, r->zutaten[k].name);
			text_setzen(z->wert, menge);
		}
		sichtbar_setzen(z->name, da);
		sichtbar_setzen(z->wert, da);
	}
	bool mehr = r->anzahl_zutaten > REZEPT_ZUTATEN;
	sichtbar_setzen(ansicht.scroll_daumen, mehr);
	if (mehr) {
		int32_t leiste = REZEPT_ZUTATEN * R_ZEILE_H;
		int32_t h = leiste * REZEPT_ZUTATEN / r->anzahl_zutaten;
		int32_t y = Z_ZEILE_Y + (leiste - h) * s->entdecken_zutat_ab / (r->anzahl_zutaten - REZEPT_ZUTATEN);
		if (y > Z_ZEILE_Y + leiste - h) y = Z_ZEILE_Y + leiste - h;
		if (lv_obj_get_style_height(ansicht.scroll_daumen, 0) != h) lv_obj_set_height(ansicht.scroll_daumen, h);
		if (lv_obj_get_style_y(ansicht.scroll_daumen, 0) != y) lv_obj_set_y(ansicht.scroll_daumen, y);
		bg_setzen(ansicht.scroll_daumen, f == FOKUS_REZEPT_ZUTATEN ? FARBE_AKZENT : FARBE_GRIFF);
	}

	bool kochen = s->verbunden && !s->entdecken_kochen_gesendet;
	knopf_aktiv(ansicht.knopf, kochen);
	knopf_text_setzen(ansicht.knopf, s->entdecken_kochen_gesendet ? "Startet" : "Kochen");
	knopf_fokus(ansicht.knopf, f == FOKUS_REZEPT_KOCHEN && s->verbunden);
	z_aktion_zustand(ansicht.drittknopf, FARBE_ZWEIT,
	                 f == FOKUS_REZEPT_SCHRITTE || (f == FOKUS_REZEPT_KOCHEN && !s->verbunden));
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, f == FOKUS_REZEPT_LISTE);
	z_aktion_zeigen(ansicht.viertknopf, s->aufnehmen_startet ? "Startet" : "Aufnehmen", FARBE_ZWEIT,
	                f == FOKUS_REZEPT_AUFNEHMEN);
	sichtbar_setzen(ansicht.viertknopf, s->verbunden);
}

static bool rezept_neu(const sicht_t *s)
{
	return rezept_modus(s) != ansicht.entdecken_modus || (s->entdecken_schritte > 0) != ansicht.entdecken_hat_schritte;
}

/* --- Schritte -------------------------------------------------------------- */

static void schritt_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.mit_bild = si->bild_erwartet;
	ansicht.entdecken_schritt_nr = -1;
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	z_titel_setzen(ansicht.kopf_titel, si->entdecken_rezept ? si->entdecken_rezept->titel : "Schritte");
	entdecken_kopf_bauen(s);

	int32_t x = Z_RAND;
	if (ansicht.mit_bild) {
		foto_bauen(s);
		x = E_TEXT_X;
	}
	/* Langer Text lässt sich mit dem Finger scrollen. */
	lv_obj_t *box = lv_obj_create(s);
	lv_obj_remove_style_all(box);
	lv_obj_set_pos(box, x, Z_FOTO_Y);
	lv_obj_set_size(box, Z_RECHTS - x, Z_FOTO_H);
	lv_obj_set_scroll_dir(box, LV_DIR_VER);
	lv_obj_set_scrollbar_mode(box, LV_SCROLLBAR_MODE_OFF);
	ansicht.text_box = box;
	ansicht.text = text_neu(box, &styr_zeile_44, FARBE_TEXT, "");
	lv_label_set_long_mode(ansicht.text, LV_LABEL_LONG_MODE_WRAP);
	lv_obj_set_style_text_line_space(ansicht.text, 8, 0);
	lv_obj_set_width(ansicht.text, Z_RECHTS - x);
	lv_obj_set_clickable(ansicht.text, false);

	blaettern_bauen(s, "Rezept", EINGABE_SCHLIESSEN, EINGABE_ZURUECK, EINGABE_WEITER, "Kochen",
	                EINGABE_KOCHEN_STARTEN);
}

static void schritt_zeigen(const sicht_t *s)
{
	const entdecken_rezept_t *r = s->entdecken_rezept;
	if (!r || s->entdecken_schritt < 1 || s->entdecken_schritt > r->anzahl_schritte) return;
	const entdecken_schritt_t *st = &r->schritte[s->entdecken_schritt - 1];

	char min[24] = "";
	if (st->minuten > 0) snprintf(min, sizeof(min), "%d Min.", st->minuten);
	entdecken_kopf_zeigen(s, min, FARBE_AKZENT);
	z_titel_setzen(ansicht.kopf_titel, r->titel);
	foto_zeigen(s);

	if (ansicht.entdecken_schritt_nr != s->entdecken_schritt) {
		ansicht.entdecken_schritt_nr = s->entdecken_schritt;
		int32_t breite = lv_obj_get_style_width(ansicht.text_box, 0);
		lv_point_t p;
		lv_text_get_size(&p, st->text, &styr_zeile_44, 0, 8, breite, LV_TEXT_FLAG_NONE);
		const lv_font_t *fs = p.y <= Z_FOTO_H ? &styr_zeile_44 : &styr_text_36;
		schrift_setzen(ansicht.text, fs);
		text_setzen(ansicht.text, st->text);
		/* Der Kasten endet nach einer ganzen Zeile, nichts steht halb da. */
		int32_t zeilen = (Z_FOTO_H + 8) / (fs->line_height + 8);
		int32_t h = zeilen * (fs->line_height + 8) - 8;
		if (lv_obj_get_style_height(ansicht.text_box, 0) != h) lv_obj_set_height(ansicht.text_box, h);
		lv_obj_scroll_to_y(ansicht.text_box, 0, LV_ANIM_OFF);
	}

	int f = s->fokus_knopf;
	bool letzter = s->entdecken_schritt >= r->anzahl_schritte;
	blaettern_zeigen(s->entdecken_schritt, r->anzahl_schritte, f == FOKUS_SCHRITT_BLAETTERN);
	knopf_aktiv(ansicht.knopf, s->verbunden && !s->entdecken_kochen_gesendet);
	knopf_text_setzen(ansicht.knopf, s->entdecken_kochen_gesendet ? "Startet" : "Kochen");
	knopf_fokus(ansicht.knopf, f == FOKUS_SCHRITT_KOCHEN || (f == FOKUS_SCHRITT_BLAETTERN && letzter));
	z_aktion_zustand(ansicht.nebenknopf, FARBE_ZWEIT, f == FOKUS_SCHRITT_REZEPT);
}

static bool schritt_neu(const sicht_t *s)
{
	return s->bild_erwartet != ansicht.mit_bild;
}

const seitenart_t seite_entdecken_liste = {liste_bauen_e, liste_zeigen, liste_neu, false};
const seitenart_t seite_entdecken_rezept = {rezept_bauen, rezept_zeigen, rezept_neu, false};
const seitenart_t seite_entdecken_schritt = {schritt_bauen, schritt_zeigen, schritt_neu, false};
