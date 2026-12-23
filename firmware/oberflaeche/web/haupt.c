/*
 * Plattform der Web-Demo: dasselbe, was main/ auf dem Gerät tut, nur
 * gegen den Browser.
 *
 * - Anzeige: LVGL zeichnet in RGB565 wie das Panel, die Seite bekommt
 *   die geänderten Bereiche als RGBA.
 * - Berührung: Zeigerereignisse in einer Schlange, damit auch ein
 *   schneller Tipp zwischen zwei Bildern ankommt.
 * - Knopf: der Pegel geht durch knopf_takt() wie am Gerät (kern/knopf.h),
 *   Drehen in Rastungen.
 * - Wandler: 40 Messungen je Sekunde aus einer gedämpft schwingenden
 *   Platte mit etwas Rauschen, in Zählschritten.
 * - Ton: ton_synthese() mit 16 kHz, abgespielt über Web Audio.
 * - Speicher: Einstellungen und Kürzel als Text im localStorage.
 * - Messen: Bildzeit je Seite und Verzug von Berührung, Drehen und Last
 *   bis zum Bild (oberflaeche/messung.h), in der Konsole mit
 *   console.log(styrMessung()).
 */
#include <emscripten.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "knopf.h"
#include "lvgl.h"
#include "messung.h"
#include "oberflaeche.h"
#include "web.h"

#ifndef STYR_FASSUNG
#define STYR_FASSUNG "1.0.0"
#endif

#define TAKT_HZ 40.0f
#define TAKT_MS 25u
#define NULL_ROH 152340
#define FAKTOR WAAGE_FAKTOR_NENN /* Gramm je Zählschritt der Zelle (kern/waage.h) */
#define ROH_MAX 8388607
/* Standardabweichung aus dem geschätzten Rauschen Spitze-Spitze bei 40 Hz. */
#define RAUSCHEN_G (ZELLE_RAUSCHEN_SS_G_40HZ / 6.6f)

ablauf_t ablauf;
waage_t waage;
postausgang_t postausgang;

static uint16_t bild[BREITE * HOEHE];
static uint8_t rgba[BREITE * HOEHE * 4];
static lv_display_t *anzeige;
static bool gestartet;
static bool aus;                 /* ausgeschaltet, der Knopf startet neu */
static bool erstes_bild;

/* --- Schnittstelle zur Seite ------------------------------------------- */

EM_JS(void, js_zeichnen, (int x, int y, int b, int h), { Module.waage.zeichnen(x, y, b, h); });
EM_JS(void, js_anzeige, (int an, int licht), { Module.waage.anzeige(an, licht); });
EM_JS(void, js_ton, (const int16_t *px, int n, int rate), { Module.waage.ton(px, n, rate); });
EM_JS(void, js_ton_stopp, (void), { Module.waage.tonStopp(); });
EM_JS(void, js_speichern, (const char *text), { Module.waage.speichern(UTF8ToString(text)); });

uint32_t web_ms(void)
{
	return (uint32_t)emscripten_get_now();
}

static uint32_t uhr(void)
{
	return web_ms();
}

uint64_t web_us(void)
{
	return (uint64_t)(emscripten_get_now() * 1000.0);
}

/* --- Messen --------------------------------------------------------------- */

/* Eingaben, deren Bild noch aussteht (0: keine). */
static uint64_t zeiger_ab_us, drehen_ab_us, last_ab_us;
static bool drehen_verarbeitet;
static int32_t last_ziel_gramm;

static void verzug_nach_bild(const sicht_t *s, bool bild)
{
	uint64_t jetzt = web_us();
	if (!bild) return;
	if (zeiger_ab_us) {
		messung_dauer("Touch bis Bild", jetzt - zeiger_ab_us);
		zeiger_ab_us = 0;
	}
	if (drehen_ab_us && drehen_verarbeitet) {
		messung_dauer("Drehen bis Bild", jetzt - drehen_ab_us);
		drehen_ab_us = 0;
	}
	if (last_ab_us && s && s->seite == SEITE_WIEGEN && s->einheit == EINHEIT_G && s->bereit &&
	    (s->gramm - last_ziel_gramm <= 1 && last_ziel_gramm - s->gramm <= 1)) {
		messung_dauer("Last bis Zahl (mit Platte)", jetzt - last_ab_us);
		last_ab_us = 0;
	}
}

EMSCRIPTEN_KEEPALIVE const char *web_messung(void)
{
	static char text[16 * 1024];
	messung_bericht(text, sizeof(text));
	return text;
}

/* --- Später ------------------------------------------------------------- */

typedef struct {
	bool belegt;
	uint32_t ab_ms;
	spaeter_fn fn;
	char text[STAND_BILD_MAX];
	int wert;
} auftrag_t;

static auftrag_t auftraege[16];

void spaeter(uint32_t in_ms, spaeter_fn fn, const char *text, int wert)
{
	for (int i = 0; i < 16; i++) {
		if (auftraege[i].belegt) continue;
		auftraege[i].belegt = true;
		auftraege[i].ab_ms = web_ms() + in_ms;
		auftraege[i].fn = fn;
		snprintf(auftraege[i].text, sizeof(auftraege[i].text), "%s", text ? text : "");
		auftraege[i].wert = wert;
		return;
	}
}

static void auftraege_takt(uint32_t jetzt)
{
	for (int i = 0; i < 16; i++) {
		if (!auftraege[i].belegt || (int32_t)(jetzt - auftraege[i].ab_ms) < 0) continue;
		auftrag_t a = auftraege[i];
		auftraege[i].belegt = false;
		uint64_t ab = web_us();
		a.fn(a.text, a.wert);
		messung_dauer("Antwort des gespielten Styr", web_us() - ab);
	}
}

/* --- Anzeige ----------------------------------------------------------- */

static int dreck_x1 = BREITE, dreck_y1 = HOEHE, dreck_x2 = -1, dreck_y2 = -1;

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
	(void)px;
	for (int y = a->y1; y <= a->y2; y++) {
		const uint16_t *q = &bild[y * BREITE + a->x1];
		uint8_t *z = &rgba[(y * BREITE + a->x1) * 4];
		for (int x = a->x1; x <= a->x2; x++, q++, z += 4) {
			unsigned r = (*q >> 11) & 0x1F, g = (*q >> 5) & 0x3F, b = *q & 0x1F;
			z[0] = (uint8_t)((r << 3) | (r >> 2));
			z[1] = (uint8_t)((g << 2) | (g >> 4));
			z[2] = (uint8_t)((b << 3) | (b >> 2));
			z[3] = 255;
		}
	}
	if (a->x1 < dreck_x1) dreck_x1 = a->x1;
	if (a->y1 < dreck_y1) dreck_y1 = a->y1;
	if (a->x2 > dreck_x2) dreck_x2 = a->x2;
	if (a->y2 > dreck_y2) dreck_y2 = a->y2;
	if (lv_display_flush_is_last(d)) {
		js_zeichnen(dreck_x1, dreck_y1, dreck_x2 - dreck_x1 + 1, dreck_y2 - dreck_y1 + 1);
		dreck_x1 = BREITE;
		dreck_y1 = HOEHE;
		dreck_x2 = dreck_y2 = -1;
	}
	lv_display_flush_ready(d);
}

EMSCRIPTEN_KEEPALIVE uint8_t *web_rgba(void)
{
	return rgba;
}

/* --- Berührung ----------------------------------------------------------- */

typedef struct {
	int16_t x, y;
	bool unten;
} zeiger_t;

static zeiger_t zeiger_schlange[64];
static int zeiger_kopf, zeiger_anzahl;
static zeiger_t zeiger_jetzt;

EMSCRIPTEN_KEEPALIVE void web_zeiger(int x, int y, int unten)
{
	/* Im Schlaf und aus liest niemand den Touch. Während einer Aufnahme
	 * weckt der Finger, tippt aber nichts an, bis er losgelassen ist. */
	static bool verwerfen;
	if (!aus && unten && ablauf_beruehrung_weckt(&ablauf)) {
		ablauf.jetzt_ms = web_ms();
		ablauf_eingabe(&ablauf, EINGABE_BERUEHRT, 0, NULL);
		verwerfen = true;
	}
	if (verwerfen) {
		verwerfen = unten != 0;
		return;
	}
	if (aus || ablauf.schlaeft) return;
	if (zeiger_anzahl == 64) {
		zeiger_kopf = (zeiger_kopf + 1) % 64;
		zeiger_anzahl--;
	}
	if (unten && !zeiger_ab_us) zeiger_ab_us = web_us();
	zeiger_t *z = &zeiger_schlange[(zeiger_kopf + zeiger_anzahl) % 64];
	z->x = (int16_t)(x < 0 ? 0 : x >= BREITE ? BREITE - 1 : x);
	z->y = (int16_t)(y < 0 ? 0 : y >= HOEHE ? HOEHE - 1 : y);
	z->unten = unten != 0;
	zeiger_anzahl++;
}

static void zeiger_lesen(lv_indev_t *i, lv_indev_data_t *d)
{
	(void)i;
	if (zeiger_anzahl > 0) {
		zeiger_jetzt = zeiger_schlange[zeiger_kopf];
		zeiger_kopf = (zeiger_kopf + 1) % 64;
		zeiger_anzahl--;
		d->continue_reading = zeiger_anzahl > 0;
	}
	d->point.x = zeiger_jetzt.x;
	d->point.y = zeiger_jetzt.y;
	d->state = zeiger_jetzt.unten ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/* Tipps der Oberfläche gehen wie am Gerät in eine Schlange und werden
 * außerhalb von LVGL ausgeführt. */
typedef struct {
	eingabe_t e;
	int wert;
	char text[ABLAUF_EINGABE_MAX];
} eingabe_eintrag_t;

static eingabe_eintrag_t eingaben[16];
static int eingaben_anzahl;

static void tipp(void *ctx, eingabe_t e, int wert, const char *text)
{
	(void)ctx;
	if (eingaben_anzahl == 16) return;
	eingabe_eintrag_t *x = &eingaben[eingaben_anzahl++];
	x->e = e;
	x->wert = wert;
	snprintf(x->text, sizeof(x->text), "%s", text ? text : "");
}

/* --- Knopf ------------------------------------------------------------- */

static knopf_t knopf;
static bool knopf_unten;
static int rasten;

EMSCRIPTEN_KEEPALIVE void web_knopf(int unten)
{
	knopf_unten = unten != 0;
}

EMSCRIPTEN_KEEPALIVE void web_drehen(int r)
{
	rasten += r;
	if (!drehen_ab_us) {
		drehen_ab_us = web_us();
		drehen_verarbeitet = false;
	}
}

/* --- Wandler und Platte --------------------------------------------------- */

static float last_ziel_g;        /* was am Ende aufliegt */
static float last_g;             /* was gerade aufliegt (beim Schütten wachsend) */
static float rampe_g_je_ms;
static float platte_g, platte_v; /* Auslenkung der Platte in Gramm und ihre Geschwindigkeit */

EMSCRIPTEN_KEEPALIVE void web_last(float gramm, int rampe_ms)
{
	if (gramm < 0) gramm = 0;
	last_ziel_g = gramm;
	/* Gemessen wird ein Sprung ohne Rampe auf ein anderes Gewicht. */
	if (rampe_ms <= 0 && fabsf(gramm - last_g) >= 2.0f) {
		last_ab_us = web_us();
		last_ziel_gramm = (int32_t)lroundf(gramm - waage.tara_g);
	}
	if (rampe_ms <= 0) {
		last_g = gramm;
		rampe_g_je_ms = 0;
	} else {
		rampe_g_je_ms = fabsf(gramm - last_g) / (float)rampe_ms;
	}
}

static float rauschen(void)
{
	/* Normalverteilt nach Box-Muller. */
	float u1 = ((float)rand() + 1.0f) / ((float)RAND_MAX + 2.0f);
	float u2 = (float)rand() / (float)RAND_MAX;
	return sqrtf(-2.0f * logf(u1)) * cosf(6.2831853f * u2);
}

/* Eine Messung: die Platte schwingt gedämpft (5 Hz, Dämpfung 0,3) auf die
 * Last ein. */
static int32_t messen(bool *gesaettigt)
{
	const float w = 6.2831853f * 5.0f, zeta = 0.3f, dt = 0.001f;
	for (int i = 0; i < (int)TAKT_MS; i++) {
		if (rampe_g_je_ms > 0) {
			if (last_g < last_ziel_g) last_g = fminf(last_g + rampe_g_je_ms, last_ziel_g);
			else last_g = fmaxf(last_g - rampe_g_je_ms, last_ziel_g);
			if (last_g == last_ziel_g) rampe_g_je_ms = 0;
		}
		float a = w * w * (last_g - platte_g) - 2.0f * zeta * w * platte_v;
		platte_v += a * dt;
		platte_g += platte_v * dt;
	}
	float g = platte_g + rauschen() * RAUSCHEN_G;
	long roh = NULL_ROH + lroundf(g / FAKTOR);
	*gesaettigt = roh >= ROH_MAX;
	if (roh > ROH_MAX) roh = ROH_MAX;
	return (int32_t)roh;
}

/* --- Ton ---------------------------------------------------------------- */

static int16_t ton_puffer[TON_ABTASTRATE_HZ * 3];

static void ton_abspielen_cb(void *ctx, klang_t k, uint8_t laut)
{
	(void)ctx;
	if (laut == 0) return;
	size_t n = ton_klang_laenge(k, TON_ABTASTRATE_HZ);
	if (n > sizeof(ton_puffer) / sizeof(ton_puffer[0])) n = sizeof(ton_puffer) / sizeof(ton_puffer[0]);
	n = ton_synthese(k, 0, ton_puffer, n, TON_ABTASTRATE_HZ, laut);
	js_ton(ton_puffer, (int)n, TON_ABTASTRATE_HZ);
}

static void ton_stoppen_cb(void *ctx)
{
	(void)ctx;
	js_ton_stopp();
}

static void ton_lautstaerke_cb(void *ctx, uint8_t prozent)
{
	(void)ctx;
	if (prozent == 0) js_ton_stopp();
}

static const ton_ausgabe_t TON = {NULL, ton_abspielen_cb, ton_stoppen_cb, ton_lautstaerke_cb};

/* --- Speicher (localStorage über die Seite) ---------------------------- */

static void einstellungen_lesen(const char *text, einstellungen_t *e)
{
	memset(e, 0, sizeof(*e));
	e->helligkeit = 60;
	e->schlaf_min = 3;
	if (!text || !text[0]) return;
	const char *p = text;
	while (*p) {
		char zeile[64];
		size_t n = strcspn(p, "\n");
		snprintf(zeile, sizeof(zeile), "%.*s", (int)(n < 63 ? n : 63), p);
		p += n;
		if (*p) p++;
		char *gleich = strchr(zeile, '=');
		if (!gleich) continue;
		*gleich = '\0';
		int v = atoi(gleich + 1);
		if (strcmp(zeile, "helligkeit") == 0 && v >= 10 && v <= 100) e->helligkeit = (uint8_t)v;
		else if (strcmp(zeile, "schlaf_min") == 0 && v >= 1 && v <= 30) e->schlaf_min = (uint8_t)v;
		else if (strcmp(zeile, "einheit") == 0 && v >= 0 && v < EINHEIT_ANZAHL) e->standard_einheit = (uint8_t)v;
		else if (strcmp(zeile, "lautstaerke") == 0 && v >= 0 && v <= 100) {
			e->lautstaerke = (uint8_t)v;
			e->ton_gesetzt = 1;
		} else if (strcmp(zeile, "rueckmeldung") == 0) e->ton_rueckmeldung = v != 0;
		else if (strcmp(zeile, "timerton") == 0) e->ton_timer = v != 0;
		else if (strcmp(zeile, "stumm") == 0) e->ton_stumm = v != 0;
	}
	kuerzel_lesen(text, e->kuerzel);
	e->kuerzel_gesetzt = 1;
}

static void einstellungen_sichern(void)
{
	const einstellungen_t *e = &ablauf.einst;
	char text[768];
	int n = snprintf(text, sizeof(text),
	                 "helligkeit=%u\nschlaf_min=%u\neinheit=%u\nlautstaerke=%u\nrueckmeldung=%u\ntimerton=%u\nstumm=%u\n",
	                 e->helligkeit, e->schlaf_min, e->standard_einheit, e->lautstaerke, e->ton_rueckmeldung,
	                 e->ton_timer, e->ton_stumm);
	if (n > 0 && (size_t)n < sizeof(text)) kuerzel_schreiben(e->kuerzel, text + n, sizeof(text) - (size_t)n);
	js_speichern(text);
}

/* --- Einrichten, gespielt -------------------------------------------- */

static const wlan_netz_t NETZE[] = {
	{"Zuhause", -48, false}, {"Werkstatt", -61, false}, {"Gastnetz", -74, true}, {"Nachbar", -82, false},
};

static void wlan_liste(const char *t, int w)
{
	(void)t;
	(void)w;
	ablauf.jetzt_ms = web_ms();
	ablauf_wlan_liste(&ablauf, NETZE, 4);
}

static void wlan_ergebnis(const char *kennwort, int offen)
{
	ablauf.jetzt_ms = web_ms();
	bool ok = offen || strlen(kennwort) >= 8;
	ablauf_wlan_ergebnis(&ablauf, ok, ok ? NULL : "Kennwort falsch");
}

static void zertifikat_ergebnis(const char *t, int w)
{
	(void)t;
	(void)w;
	ablauf.jetzt_ms = web_ms();
	ablauf_zertifikat_geprueft(&ablauf, PRUEFUNG_OEFFENTLICH, NULL);
}

static void koppel_ergebnis(const char *code, int w)
{
	(void)w;
	ablauf.jetzt_ms = web_ms();
	char normal[11];
	if (!styr_ist_erreichbar()) ablauf_koppel_ergebnis(&ablauf, false, "Styr antwortet nicht");
	else if (!koppelcode_normalisieren(code, normal)) ablauf_koppel_ergebnis(&ablauf, false, "Der Code gilt nicht");
	else ablauf_koppel_ergebnis(&ablauf, true, "K\xC3\xBC" "che");
}

static void ota_abbrechen(const char *t, int w)
{
	(void)t;
	(void)w;
	ablauf.jetzt_ms = web_ms();
	ablauf_ota_spaeter(&ablauf);
}

/* --- Start ----------------------------------------------------------------- */

static einstellungen_t start_einst;
static bool start_gekoppelt = true;

static uint32_t zufall(void *ctx)
{
	(void)ctx;
	return ((uint32_t)rand() << 16) ^ (uint32_t)rand();
}

static void geraet_starten(void)
{
	uint32_t jetzt = web_ms();
	abgleich_t a = {.null_roh = NULL_ROH, .faktor = FAKTOR, .gueltig = true};
	waage_start(&waage, &a, TAKT_HZ);
	post_start(&postausgang, zufall, NULL);
	ablauf_start(&ablauf, &waage, &postausgang, &start_einst, STYR_FASSUNG, "demo", start_gekoppelt,
	             "https://styr.example", jetzt);
	ablauf_ton_ausgabe(&ablauf, &TON);
	ablauf_ca_gespeichert(&ablauf, false);
	ablauf_zustand(&ablauf, 80, false, false, false, -52);
	knopf_start(&knopf);
	styr_start();
	aus = false;
	erstes_bild = false;
	memset(auftraege, 0, sizeof(auftraege));
	eingaben_anzahl = 0;
	js_anzeige(1, ablauf.einst.helligkeit);
}

/* --- Befehle ---------------------------------------------------------------- */

static void befehle(void)
{
	befehl_t b;
	while (ablauf_befehl(&ablauf, &b)) {
		switch (b) {
		case BEFEHL_SICHERN_EINSTELLUNGEN: {
			uint64_t ab = web_us();
			einstellungen_sichern();
			messung_dauer("localStorage schreiben", web_us() - ab);
			break;
		}
		case BEFEHL_SICHERN_ABGLEICH:
		case BEFEHL_SICHERN_NULLPUNKT: break; /* gilt für diese Sitzung */
		case BEFEHL_HELLIGKEIT: js_anzeige(1, ablauf.einst.helligkeit); break;
		case BEFEHL_WLAN_SUCHEN: spaeter(1400, wlan_liste, "", 0); break;
		case BEFEHL_WLAN_VERBINDEN: {
			int offen = 0;
			for (int i = 0; i < 4; i++)
				if (strcmp(NETZE[i].ssid, ablauf.ssid) == 0) offen = NETZE[i].offen;
			spaeter(1200, wlan_ergebnis, ablauf.kennwort, offen);
			break;
		}
		case BEFEHL_ZERTIFIKAT_PRUEFEN: spaeter(500, zertifikat_ergebnis, "", 0); break;
		case BEFEHL_KOPPELN: spaeter(900, koppel_ergebnis, ablauf.code, 0); break;
		case BEFEHL_BILD_LADEN: styr_bild_laden(ablauf.bild_angefragt); break;
		case BEFEHL_REZEPTE_LADEN: styr_rezepte_laden(ablauf.entdecken.angefragt_ab); break;
		case BEFEHL_REZEPT_LADEN: styr_rezept_laden(ablauf.entdecken_rezept_id); break;
		case BEFEHL_NAMEN_SUCHEN: styr_namen_suchen(ablauf.auf.gesucht); break;
		case BEFEHL_AKTUALISIEREN: spaeter(200, ota_abbrechen, "", 0); break;
		case BEFEHL_SCHLAFEN:
			js_ton_stopp();
			js_anzeige(0, ablauf.einst.helligkeit);
			break;
		case BEFEHL_WECKEN:
			waage_aufwachen(&waage);
			lv_obj_invalidate(lv_screen_active());
			js_anzeige(1, ablauf.einst.helligkeit);
			break;
		case BEFEHL_AUSSCHALTEN:
			aus = true;
			js_ton_stopp();
			js_anzeige(0, ablauf.einst.helligkeit);
			break;
		case BEFEHL_NEUSTART: geraet_starten(); break;
		case BEFEHL_NAMEN_ABBRECHEN: /* die Antwort kommt gleich */
		case BEFEHL_NAMEN_ENDE:
		case BEFEHL_AKTUALISIEREN_ABBRECHEN:
		case BEFEHL_ZERTIFIKAT_ANNEHMEN:
		case BEFEHL_ZERTIFIKAT_VERWERFEN:
		case BEFEHL_NACHTS_WECKEN:
		case BEFEHL_FASSUNG_BESTAETIGEN: break;
		}
	}
}

/* --- Takt ------------------------------------------------------------------ */

static uint32_t mess_ms, zustand_ms, schlaf_mess_ms;

static void schritt(void)
{
	uint32_t jetzt = web_ms();

	/* Knopf wie im Drehgeber: Pegel und Zeit, Ereignis beim Loslassen. */
	knopf_ereignis_t k = knopf_takt(&knopf, knopf_unten, jetzt);
	if (aus) {
		/* Der Druck schaltet ein und zählt sonst nicht. */
		if (knopf.unten && !knopf.verbraucht) {
			geraet_starten();
			knopf_takt(&knopf, true, jetzt);
			knopf_verwerfen(&knopf);
		}
		rasten = 0;
		eingaben_anzahl = 0;
		return;
	}
	if (ablauf.schlaeft) {
		/* Ein Druck weckt nur, Tara beim Loslassen wäre falsch. */
		if (knopf.unten && !knopf.verbraucht) {
			knopf_verwerfen(&knopf);
			ablauf.jetzt_ms = jetzt;
			ablauf_eingabe(&ablauf, EINGABE_KNOPF, 0, NULL);
		}
		rasten = 0;
	} else {
		ablauf.jetzt_ms = jetzt;
		if (k == KNOPF_KURZ) ablauf_eingabe(&ablauf, EINGABE_KNOPF, 0, NULL);
		else if (k == KNOPF_LANG) ablauf_eingabe(&ablauf, EINGABE_KNOPF_LANG, 0, NULL);
		else if (k == KNOPF_AUS) ablauf_eingabe(&ablauf, EINGABE_KNOPF_AUS, 0, NULL);
		if (rasten) {
			ablauf_eingabe(&ablauf, EINGABE_DREHEN, rasten, NULL);
			rasten = 0;
			drehen_verarbeitet = true;
		}
		for (int i = 0; i < eingaben_anzahl; i++) {
			ablauf.jetzt_ms = jetzt;
			ablauf_eingabe(&ablauf, eingaben[i].e, eingaben[i].wert, eingaben[i].text);
		}
	}
	eingaben_anzahl = 0;

	/* Wandler: 40 Messungen je Sekunde. Nach einer langen Pause (Tab im
	 * Hintergrund) nicht alles nachholen. */
	if (jetzt - mess_ms > 1000u) mess_ms = jetzt - TAKT_MS;
	while ((int32_t)(jetzt - mess_ms) >= (int32_t)TAKT_MS) {
		mess_ms += TAKT_MS;
		bool voll;
		int32_t roh = messen(&voll);
		/* Die Messungen holen auf und liegen bis zu einem Takt hinter der
		 * letzten Eingabe; für den Ablauf darf die Zeit nicht rückwärts
		 * laufen, sonst wirkt jede Eingabe uralt und die Waage schläft. */
		uint32_t t = (int32_t)(mess_ms - ablauf.jetzt_ms) > 0 ? mess_ms : ablauf.jetzt_ms;
		if (ablauf.schlaeft) {
			if (mess_ms - schlaf_mess_ms >= 1000u) {
				schlaf_mess_ms = mess_ms;
				ablauf_schlafmessung(&ablauf, waage_roh_in_gramm(&waage, roh), t);
			}
		} else {
			waage_messung(&waage, roh, voll);
			ablauf_takt(&ablauf, t);
		}
	}

	if (jetzt - zustand_ms >= 2000u) {
		zustand_ms = jetzt;
		ablauf.jetzt_ms = jetzt;
		ablauf_zustand(&ablauf, 80, false, false, false, -52);
	}

	auftraege_takt(jetzt);
	styr_takt(jetzt);
	befehle();
	if (aus) return;

	sicht_t s;
	bool zeigt = !ablauf.schlaeft;
	if (zeigt) {
		ablauf_sicht(&ablauf, &s);
		messung_abschnitt(messung_seite_name(s.seite));
		messung_zeigen_start();
		oberflaeche_zeigen(&s);
		messung_zeigen_ende();
	}
	uint32_t bild_vorher = messung_letztes_bild()->nr;
	lv_timer_handler();
	verzug_nach_bild(zeigt ? &s : NULL, messung_letztes_bild()->nr != bild_vorher);
	if (!erstes_bild) {
		erstes_bild = true;
		ablauf_anzeige_laeuft(&ablauf);
	}
}

/* --- Aufrufe von der Seite ----------------------------------------------- */

EMSCRIPTEN_KEEPALIVE void web_start(const char *einst_text, int gekoppelt, int erreichbar)
{
	if (gestartet) return;
	gestartet = true;
	srand((unsigned)web_ms());
	einstellungen_lesen(einst_text, &start_einst);
	start_gekoppelt = gekoppelt != 0;
	styr_erreichbar(erreichbar != 0);

	lv_init();
	lv_tick_set_cb(uhr);
	anzeige = lv_display_create(BREITE, HOEHE);
	lv_display_set_color_format(anzeige, LV_COLOR_FORMAT_RGB565);
	lv_display_set_buffers(anzeige, bild, NULL, sizeof(bild), LV_DISPLAY_RENDER_MODE_DIRECT);
	lv_display_set_flush_cb(anzeige, flush);
	messung_start(anzeige, web_us);
	lv_indev_t *finger = lv_indev_create();
	lv_indev_set_type(finger, LV_INDEV_TYPE_POINTER);
	lv_indev_set_read_cb(finger, zeiger_lesen);
	oberflaeche_start(tipp, NULL);

	geraet_starten();
	mess_ms = zustand_ms = web_ms();
	emscripten_set_main_loop(schritt, 0, false);
}

EMSCRIPTEN_KEEPALIVE void web_styr(int erreichbar, int gekoppelt)
{
	styr_erreichbar(erreichbar != 0);
	start_gekoppelt = gekoppelt != 0;
	if (!gestartet) return;
	if (gekoppelt && !ablauf.gekoppelt) {
		/* Wie nach dem Koppeln: Schlüssel da, Styr kennt die Waage. */
		ablauf.gekoppelt = true;
		postausgang.nicht_gekoppelt = false;
		snprintf(ablauf.waage_name, sizeof(ablauf.waage_name), "K\xC3\xBC" "che");
	} else if (!gekoppelt && ablauf.gekoppelt) {
		/* Wie eine Waage ohne Schlüssel. */
		ablauf.gekoppelt = false;
		ablauf.waage_name[0] = '\0';
		styr_kanal_neu();
	}
}

EMSCRIPTEN_KEEPALIVE void web_vorrat(void)
{
	if (gestartet) styr_vorrat_auftrag();
}

/* Einstellungen und Kürzel zurück auf den Auslieferungsstand, dann neu
 * starten. Die Seite hat den Speicher schon gelöscht. */
EMSCRIPTEN_KEEPALIVE void web_zuruecksetzen(void)
{
	if (!gestartet) return;
	einstellungen_lesen("", &start_einst);
	start_gekoppelt = true;
	geraet_starten();
}

/* Für die Schalter der Seite: 1 gekoppelt, 2 Kanal offen, 4 schläft, 8 aus. */
EMSCRIPTEN_KEEPALIVE int web_lage(void)
{
	if (!gestartet) return 0;
	return (ablauf.gekoppelt ? 1 : 0) | (ablauf.kanal_verbunden ? 2 : 0) | (ablauf.schlaeft ? 4 : 0) | (aus ? 8 : 0);
}

int main(void)
{
	return 0;
}
