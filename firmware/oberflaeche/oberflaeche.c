/*
 * Kern der Oberfläche: welche Seite gezeigt wird, wann sie neu gebaut
 * wird, der Zustand der gezeigten Seite (ansicht) und das Foto. Eine neue
 * Seite steht im nächsten Bild, ohne Überblenden: Das zeichnete jedes Bild
 * den ganzen Schirm und brauchte auf dem Gerät länger als ein Bild
 * (messung-oberflaeche.md). Die Seiten selbst stehen in seite_*.c, gemeinsame Bausteine in
 * seite_teile.c, alles Gemeinsame in oberflaeche_intern.h.
 */
#include "oberflaeche_intern.h"
#include "tastatur.h"

#include <string.h>

/* Frist für den Doppeltipp auf die Zahl: vom Loslassen des ersten Tipps
 * bis zum Aufsetzen des zweiten. Erst danach tariert ein einfacher Tipp. */
#define DOPPELDIPP_MS 200

ansicht_t ansicht;
const lv_image_dsc_t *aktuelles_foto;
static lv_timer_t *doppel_timer;
static bool zweiter_tipp;

/* --- Allgemeine Helfer --------------------------------------------------- */

static void beruehrt(lv_event_t *ev)
{
	(void)ev;
	stil_ereignis(EINGABE_BERUEHRT, 0, NULL);
}

static void doppel_timer_weg(void)
{
	if (doppel_timer) {
		lv_timer_delete(doppel_timer);
		doppel_timer = NULL;
	}
}

static void doppel_abgelaufen(lv_timer_t *t)
{
	z_zahl_druck(lv_timer_get_user_data(t), false);
	doppel_timer = NULL;
	stil_ereignis(EINGABE_TARA, 0, NULL);
}

/* Setzt der Finger innerhalb der Frist wieder auf, ist es ein Doppeltipp:
 * Tara entfällt, das Kürzel folgt beim Loslassen. */
static void zahl_zweiter_druck(lv_event_t *ev)
{
	if (!doppel_timer) return;
	(void)ev;
	doppel_timer_weg();
	zweiter_tipp = true;
}

static void seite_geloescht(lv_event_t *ev)
{
	(void)ev;
	doppel_timer_weg();
}

static void zahl_getippt_wiegen(lv_event_t *ev)
{
	z_zahl_t *z = lv_event_get_user_data(ev);
	if (gesten_war_wischen()) {
		zweiter_tipp = false;
		return;
	}
	if (zweiter_tipp) {
		zweiter_tipp = false;
		z_zahl_druck(z, false);
		stil_ereignis(EINGABE_DOPPELDIPP, 0, NULL);
	} else {
		/* Abgedunkelt bleibt die Zahl, bis die Frist für den Doppeltipp um
		 * ist und Tara ausgelöst wird: Der Tipp zeigt sich sofort. */
		z_zahl_druck(z, true);
		doppel_timer = lv_timer_create(doppel_abgelaufen, DOPPELDIPP_MS, z);
		lv_timer_set_repeat_count(doppel_timer, 1);
	}
}

static void zahl_druck(lv_event_t *ev)
{
	z_zahl_t *z = lv_event_get_user_data(ev);
	lv_event_code_t c = lv_event_get_code(ev);
	if (c == LV_EVENT_PRESSED) z_zahl_druck(z, true);
	else if (c == LV_EVENT_PRESS_LOST || (c == LV_EVENT_RELEASED && gesten_war_wischen())) z_zahl_druck(z, false);
}

static void zahl_tara(lv_event_t *ev)
{
	z_zahl_druck(lv_event_get_user_data(ev), false);
	if (gesten_war_wischen()) return;
	stil_ereignis(EINGABE_TARA, 0, NULL);
}

void zahl_tippbar(z_zahl_t *z, bool wiegen)
{
	lv_obj_t *o = z->obj;
	lv_obj_set_clickable(o, true);
	lv_obj_set_ext_click_area(o, 24);
	if (wiegen) lv_obj_add_event_cb(o, zahl_zweiter_druck, LV_EVENT_PRESSED, z);
	lv_obj_add_event_cb(o, zahl_druck, LV_EVENT_PRESSED, z);
	lv_obj_add_event_cb(o, zahl_druck, LV_EVENT_RELEASED, z);
	lv_obj_add_event_cb(o, zahl_druck, LV_EVENT_PRESS_LOST, z);
	lv_obj_add_event_cb(o, wiegen ? zahl_getippt_wiegen : zahl_tara, LV_EVENT_CLICKED, z);
}

/* --- Seitenverteilung ---------------------------------------------------- */

static const seitenart_t *const SEITEN[SEITE_ANZAHL] = {
	[SEITE_WIEGEN] = &seite_wiegen,
	[SEITE_KOCHEN_ZIEL] = &seite_kochen_ziel,
	[SEITE_KOCHEN_TEXT] = &seite_kochen_text,
	[SEITE_VORRAT] = &seite_vorrat,
	[SEITE_ZU_SCHWER] = &seite_zu_schwer,
	[SEITE_EINSTELLUNGEN] = &seite_einstellungen,
	[SEITE_WLAN] = &seite_wlan,
	[SEITE_KENNWORT] = &seite_kennwort,
	[SEITE_VERBINDEN] = &seite_verbinden,
	[SEITE_ADRESSE] = &seite_adresse,
	[SEITE_KOPPELCODE] = &seite_koppelcode,
	[SEITE_GEKOPPELT] = &seite_gekoppelt,
	[SEITE_ZERTIFIKAT] = &seite_zertifikat,
	[SEITE_ZERTIFIKAT_FEHLER] = &seite_zertifikat_fehler,
	[SEITE_ABGLEICH_LEER] = &seite_abgleich_leer,
	[SEITE_ABGLEICH_GEWICHT] = &seite_abgleich_gewicht,
	[SEITE_ABGLEICH_FERTIG] = &seite_abgleich_fertig,
	[SEITE_AKTUALISIEREN] = &seite_aktualisieren,
	[SEITE_LADEN] = &seite_laden,
	[SEITE_AKKU_LEER] = &seite_akku_leer,
	[SEITE_WERKZEUGE] = &seite_werkzeuge,
	[SEITE_ZIEL_STELLEN] = &seite_ziel_stellen,
	[SEITE_ZUWIEGEN] = &seite_zuwiegen,
	[SEITE_TIMER] = &seite_timer,
	[SEITE_STUECK] = &seite_stueck,
	[SEITE_BAECKER] = &seite_baecker,
	[SEITE_KUERZEL] = &seite_kuerzel,
	[SEITE_ENTDECKEN_LISTE] = &seite_entdecken_liste,
	[SEITE_ENTDECKEN_REZEPT] = &seite_entdecken_rezept,
	[SEITE_ENTDECKEN_SCHRITT] = &seite_entdecken_schritt,
	[SEITE_KOCHEN_BEENDEN] = &seite_kochen_beenden,
	[SEITE_TON] = &seite_ton,
	[SEITE_TIMER_ALARM] = &seite_timer_alarm,
	[SEITE_AUFNAHME_BEREIT] = &seite_auf_bereit,
	[SEITE_AUFNAHME_WAS] = &seite_auf_was,
	[SEITE_AUFNAHME_NAMEN] = &seite_auf_namen,
	[SEITE_AUFNAHME_EINGEBEN] = &seite_auf_eingeben,
	[SEITE_AUFNAHME_VERB] = &seite_auf_verb,
	[SEITE_AUFNAHME_UHR] = &seite_auf_uhr,
	[SEITE_AUFNAHME_ZUTAT] = &seite_auf_zutat,
	[SEITE_AUFNAHME_ZEIT] = &seite_auf_zeit,
	[SEITE_AUFNAHME_LISTE] = &seite_auf_liste,
	[SEITE_AUFNAHME_DURCHSEHEN] = &seite_auf_durchsehen,
	[SEITE_AUFNAHME_VERGLICHEN] = &seite_auf_verglichen,
	[SEITE_AUFNAHME_MENUE] = &seite_auf_menue,
	[SEITE_AUFNAHME_FRAGE] = &seite_auf_frage,
};

void oberflaeche_start(oberflaeche_ereignis_fn fn, void *ctx)
{
	stil_ziel(fn, ctx);
	doppel_timer_weg();
	memset(&ansicht, 0, sizeof(ansicht));
}

void oberflaeche_bild(const lv_image_dsc_t *bild)
{
	aktuelles_foto = bild;
	if (SEITEN[ansicht.seite] && SEITEN[ansicht.seite]->foto) ansicht.gebaut = false;
}

static bool neu_bauen(const sicht_t *s)
{
	if (!ansicht.gebaut || s->seite != ansicht.seite) return true;
	return SEITEN[s->seite]->neu_bauen && SEITEN[s->seite]->neu_bauen(s);
}

static bool finger_drauf(void)
{
	for (lv_indev_t *i = lv_indev_get_next(NULL); i; i = lv_indev_get_next(i))
		if (lv_indev_get_type(i) == LV_INDEV_TYPE_POINTER && lv_indev_get_state(i) == LV_INDEV_STATE_PRESSED) return true;
	return false;
}

void oberflaeche_zeigen(const sicht_t *s)
{
	if (s->seite >= SEITE_ANZAHL || !SEITEN[s->seite]) return;
	const seitenart_t *art = SEITEN[s->seite];
	if (neu_bauen(s)) {
		/* Ein Tipp zählt erst beim Loslassen. Wechselt die Seite dazwischen
		 * von selbst, wartet sie so lange, sonst ginge er verloren. */
		if (s->eben && ansicht.gebaut && finger_drauf()) return;
		lv_obj_t *alt = lv_screen_active();
		int vorher_erste = (s->seite == ansicht.seite) ? ansicht.liste_erste : 0;
		doppel_timer_weg();
		zweiter_tipp = false;
		memset(&ansicht, 0, sizeof(ansicht));
		ansicht.liste_erste = vorher_erste;
		lv_obj_t *scr = seite_neu();
		lv_obj_add_event_cb(scr, beruehrt, LV_EVENT_PRESSED, NULL);
		lv_obj_add_event_cb(scr, seite_geloescht, LV_EVENT_DELETE, NULL);
		gesten_aktivieren(scr);
		art->bauen(scr, s);
		ansicht.seite = s->seite;
		if (art->zeigen) art->zeigen(s);
		ansicht.gebaut = true;
		lv_screen_load(scr);
		if (alt && alt != scr) lv_obj_delete(alt);
		tastatur_seite(s->seite);
		return;
	}
	if (art->zeigen) art->zeigen(s);
}
