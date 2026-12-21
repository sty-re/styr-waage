/*
 * Vollbilder für Zustände des Geräts: Überlast, Laden, Akku leer,
 * Aktualisieren und der Timeralarm.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "oberflaeche_intern.h"

/* --- 5. Überlast, Laden, Akku leer --------------------------------------- */

static void schwer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	/* Gilt für beide Grenzen: 5 kg netto und die Zelle mit Platte und
	 * Schüssel (7,2 kg ab dem leeren Träger). */
	lv_obj_t *a = z_text(s, &styr_titel_56, FARBE_WARNUNG, Z_RAND, Z_INHALT_B, 232, LV_TEXT_ALIGN_CENTER);
	text_setzen(a, "Zu schwer");
	lv_obj_t *b = z_text(s, &styr_zeile_44, FARBE_ZWEIT, Z_RAND, Z_INHALT_B, 304, LV_TEXT_ALIGN_CENTER);
	text_setzen(b, "Etwas abnehmen");
}

static void laden_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	ansicht.zusatz = text_neu(s, &styr_aktion_34, FARBE_AKZENT, LV_SYMBOL_CHARGE);
	text_mittig(ansicht.zusatz, BREITE / 2, 92);
	ansicht.zahl = text_neu(s, &styr_zahl_200, FARBE_TEXT, "");
	ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "%");
	ansicht.kopf_titel = text_neu(s, &styr_zahl_200, FARBE_TEXT, "voll");
	text_mittig(ansicht.kopf_titel, BREITE / 2, 308);
	balken_bauen(s, &ansicht.balken, 160, 368, BREITE - 320, 12, false);
	/* Statt "lädt" oder "voll", wenn der Lader wegen der Temperatur anhält. */
	ansicht.zusatz2 = text_neu(s, &styr_text_36, FARBE_WARNUNG, "Zu warm oder zu kalt zum Laden");
	text_mittig(ansicht.zusatz2, BREITE / 2, 440);
}

static void laden_zeigen(const sicht_t *s)
{
	bool zahl = !s->voll && s->akku >= 0;
	char z[16] = "";
	if (zahl) snprintf(z, sizeof(z), "%d", s->akku);
	sichtbar_setzen(ansicht.zahl, zahl);
	sichtbar_setzen(ansicht.einheit, zahl);
	sichtbar_setzen(ansicht.kopf_titel, s->voll);
	sichtbar_setzen(ansicht.zusatz, !s->ladepause);
	sichtbar_setzen(ansicht.zusatz2, s->ladepause);
	if (zahl) zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, "%", BREITE / 2, 308);
	balken_setzen(&ansicht.balken, s->voll ? 1.0f : (float)(s->akku > 0 ? s->akku : 0) / 100.0f, false);
}

static void akku_leer_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	lv_obj_t *ic = text_neu(s, &styr_aktion_34, FARBE_WARNUNG, LV_SYMBOL_BATTERY_EMPTY);
	text_mittig(ic, BREITE / 2, 184);
	lv_obj_t *a = text_neu(s, &styr_titel_48, FARBE_WARNUNG, "Akku leer");
	text_mittig(a, BREITE / 2, 250);
	lv_obj_t *b = text_neu(s, &styr_text_36, FARBE_ZWEIT, "Bitte \xC3\xBC" "ber USB-C laden");
	text_mittig(b, BREITE / 2, 308);
}

/* --- 16. Aktualisieren (OTA) --------------------------------------------- */

static void ota_bauen(lv_obj_t *s, const sicht_t *si)
{
	ansicht.kopf_titel = kopf_titel(s, "Aktualisieren", 480, true);
	char f[40];
	snprintf(f, sizeof(f), "Fassung %s", si->ota_fassung ? si->ota_fassung : "");
	ansicht.kopf_rechts = text_neu(s, &styr_aktion_34, FARBE_ZWEIT, f);
	lv_obj_set_pos(ansicht.kopf_rechts, BREITE - RAND - textbreite(f, &styr_aktion_34),
	               (KOPF_H - styr_aktion_34.line_height) / 2);

	ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_TEXT, "");
	ansicht.einheit = text_neu(s, &styr_titel_48, FARBE_ZWEIT, "%");
	balken_bauen(s, &ansicht.balken, RAND, 286, INHALT_B, 18, false);

	lv_obj_t *h = text_neu(s, &styr_klein_28, FARBE_DRITT, "Nicht ausschalten  " MITTELPUNKT "  Tippen bricht ab");
	text_mittig(h, BREITE / 2, 368);
}

static void ota_zeigen(const sicht_t *s)
{
	char z[12];
	snprintf(z, sizeof(z), "%d", s->ota_prozent);
	zahl_einheit_mittig(ansicht.zahl, ansicht.einheit, z, "%", BREITE / 2, 236);
	balken_setzen(&ansicht.balken, (float)s->ota_prozent / 100.0f, false);
}

/* --- 20. Timeralarm (Vollbild, Tipp irgendwo oder Knopf stellt ab) ------- */

static void timer_alarm_bauen(lv_obj_t *s, const sicht_t *si)
{
	(void)si;
	/* Tipp überall auf dem Bildschirm bestätigt den Alarm. */
	lv_obj_t *zone = flaeche_neu(s, 0, 0, BREITE, HOEHE, FARBE_GRUND, 0);
	lv_obj_set_style_bg_opa(zone, LV_OPA_TRANSP, 0);
	antippbar(zone, EINGABE_WEITER, 0);

	ansicht.kopf_timer = text_neu(s, &styr_aktion_34, FARBE_WARNUNG, LV_SYMBOL_BELL);
	lv_obj_set_clickable(ansicht.kopf_timer, false);

	ansicht.kopf_titel = text_neu(s, &styr_titel_48, FARBE_TEXT, "");
	lv_label_set_long_mode(ansicht.kopf_titel, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_align(ansicht.kopf_titel, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_set_size(ansicht.kopf_titel, INHALT_B, styr_titel_48.line_height);
	lv_obj_set_pos(ansicht.kopf_titel, RAND, 106);
	lv_obj_set_clickable(ansicht.kopf_titel, false);

	ansicht.zahl = text_neu(s, &styr_zahl_112, FARBE_WARNUNG, "0:00");
	text_mittig(ansicht.zahl, BREITE / 2, 278);
	lv_obj_set_clickable(ansicht.zahl, false);

	ansicht.zusatz = text_neu(s, &styr_text_36, FARBE_ZWEIT, "");
	lv_obj_set_clickable(ansicht.zusatz, false);

	ansicht.knopf = knopf_primaer(s, "Abstellen", 280, EINGABE_WEITER, 0);
	lv_obj_set_pos(ansicht.knopf, (BREITE - lv_obj_get_style_width(ansicht.knopf, 0)) / 2, FUSS_Y);
}

static void timer_alarm_zeigen(const sicht_t *s)
{
	const char *name = (s->timer_alarm_name && s->timer_alarm_name[0]) ? s->timer_alarm_name : "K\xC3\xBC" "chentimer";
	text_setzen(ansicht.kopf_titel, name);

	bool leise = s->stumm || !s->einst->ton_timer;
	text_setzen(ansicht.kopf_timer, leise ? LV_SYMBOL_MUTE "  " LV_SYMBOL_BELL : LV_SYMBOL_BELL);
	text_mittig(ansicht.kopf_timer, BREITE / 2, 82);

	text_setzen(ansicht.zusatz, leise ? "Zeit um  " MITTELPUNKT "  Stumm" : "Zeit um");
	text_mittig(ansicht.zusatz, BREITE / 2, 344);
}

const seitenart_t seite_zu_schwer = {schwer_bauen, NULL, NULL, false};
const seitenart_t seite_laden = {laden_bauen, laden_zeigen, NULL, false};
const seitenart_t seite_akku_leer = {akku_leer_bauen, NULL, NULL, false};
const seitenart_t seite_aktualisieren = {ota_bauen, ota_zeigen, NULL, false};
const seitenart_t seite_timer_alarm = {timer_alarm_bauen, timer_alarm_zeigen, NULL, false};
