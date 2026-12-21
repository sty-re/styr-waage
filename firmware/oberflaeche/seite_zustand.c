/*
 * Vollbilder für Zustände des Geräts: Überlast, Laden, Akku leer,
 * Aktualisieren und der Timeralarm.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

/* Zwei Zeilen mittig im Inhalt: groß und was zu tun ist. */
static void mitte_bauen(lv_obj_t *s, const char *gross, uint32_t farbe, const char *klein)
{
	lv_obj_t *a = z_text(s, &styr_titel_56, farbe, Z_RAND, Z_INHALT_B, 232, LV_TEXT_ALIGN_CENTER);
	text_setzen(a, gross);
	lv_obj_t *b = z_text(s, &styr_zeile_44, FARBE_ZWEIT, Z_RAND, Z_INHALT_B, 304, LV_TEXT_ALIGN_CENTER);
	text_setzen(b, klein);
}

/* --- Überlast, Laden, Akku leer --------------------------------------------- */

static void schwer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	/* Gilt für beide Grenzen: 5 kg netto und die Zelle mit Platte und
	 * Schüssel (7,2 kg ab dem leeren Träger). */
	mitte_bauen(s, "Zu schwer", FARBE_WARNUNG, "Etwas abnehmen");
}

/* Laden: der Akkustand als Zahl und als Füllstand. */
static void laden_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.fuellung = z_fuellung_bauen(s);
	ansicht.kopf_titel = z_titel(s, Z_INHALT_B);
	ansicht.status_links =
		z_text(s, &styr_aktion_34, FARBE_WARNUNG, Z_RAND, Z_INHALT_B, Z_STATUS_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
}

static void laden_zeigen(const sicht_t *s)
{
	z_titel_setzen(ansicht.kopf_titel, s->ladepause ? "Ladepause" : s->voll ? "Voll" : "L\xC3\xA4" "dt");
	/* Statt "lädt" oder "voll", wenn der Lader wegen der Temperatur anhält. */
	text_setzen(ansicht.status_links, s->ladepause ? "Zu warm oder zu kalt zum Laden" : "");
	int prozent = s->voll ? 100 : s->akku;
	char z[16] = "";
	if (prozent >= 0) snprintf(z, sizeof(z), "%d", prozent);
	z_zahl_setzen(ansicht.gross, z, prozent >= 0 ? "%" : "");
	z_fuellung_setzen(ansicht.fuellung, prozent > 0 ? (float)prozent / 100.0f : 0.0f, false);
}

static void akku_leer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	mitte_bauen(s, "Akku leer", FARBE_WARNUNG, "\xC3\x9C" "ber USB-C laden");
}

/* --- Aktualisieren (OTA) ------------------------------------------------------- */

static void ota_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.fuellung = z_fuellung_bauen(s);
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	z_titel_setzen(ansicht.kopf_titel, "Aktualisieren");
	ansicht.kopf_rechts = z_text(s, &styr_text_36, FARBE_DRITT, Z_KOPF_RECHTS_X, Z_RECHTS - Z_KOPF_RECHTS_X,
	                             Z_KOPF_GRUNDLINIE, LV_TEXT_ALIGN_RIGHT);
	text_setzen(ansicht.kopf_rechts, si->ota_fassung ? si->ota_fassung : "");
	ansicht.status_links =
		z_text(s, &styr_aktion_34, FARBE_WARNUNG, Z_RAND, Z_INHALT_B, Z_STATUS_GRUNDLINIE, LV_TEXT_ALIGN_LEFT);
	text_setzen(ansicht.status_links, "Nicht ausschalten");
	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
}

static void ota_zeigen(const sicht_t *s)
{
	char z[16];
	snprintf(z, sizeof(z), "%d", s->ota_prozent);
	z_zahl_setzen(ansicht.gross, z, "%");
	z_fuellung_setzen(ansicht.fuellung, (float)s->ota_prozent / 100.0f, false);
}

/* --- Timeralarm (Tipp irgendwo oder Knopf stellt ab) --------------------------- */

static void timer_alarm_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.kopf_titel = z_titel(s, Z_TITEL_B);
	const lv_font_t *f = &styr_aktion_34;
	ansicht.stumm_symbol = z_text(s, f, FARBE_DRITT, Z_KOPF_RECHTS_X, Z_RECHTS - Z_KOPF_RECHTS_X,
	                              z_grundlinie_mittig(f, Z_KOPF_MITTE), LV_TEXT_ALIGN_RIGHT);
	text_setzen(ansicht.stumm_symbol, LV_SYMBOL_MUTE);
	ansicht.gross = z_zahl_bauen(s, Z_ZAHL_GRUNDLINIE);
	z_zahl_setzen(ansicht.gross, "0:00", "");
	z_zahl_farbe(ansicht.gross, FARBE_WARNUNG);
	/* Der Knopf zeigt, was Drücken tut; antippbar ist die ganze Seite. */
	ansicht.knopf = z_knopf(s, "Abstellen", NULL, EINGABE_WEITER, 0);
	lv_obj_set_clickable(ansicht.knopf, false);
	lv_obj_remove_event_cb(ansicht.knopf, NULL);
	knopf_fokus(ansicht.knopf, true);
	antippbar(s, EINGABE_WEITER, 0);
}

static void timer_alarm_zeigen(const sicht_t *s)
{
	z_titel_setzen(ansicht.kopf_titel,
	               s->timer_alarm_name && s->timer_alarm_name[0] ? s->timer_alarm_name : "K\xC3\xBC" "chentimer");
	sichtbar_setzen(ansicht.stumm_symbol, s->stumm || !s->einst->ton_timer);
}

const seitenart_t seite_zu_schwer = {schwer_bauen, NULL, NULL, false};
const seitenart_t seite_laden = {laden_bauen, laden_zeigen, NULL, false};
const seitenart_t seite_akku_leer = {akku_leer_bauen, NULL, NULL, false};
const seitenart_t seite_aktualisieren = {ota_bauen, ota_zeigen, NULL, false};
const seitenart_t seite_timer_alarm = {timer_alarm_bauen, timer_alarm_zeigen, NULL, false};
