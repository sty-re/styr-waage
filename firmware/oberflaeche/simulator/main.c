/*
 * Simulator der Oberfläche: zeichnet jede Seite in einen Speicher von
 * 800 x 480 Pixeln in RGB565, wie auf dem Gerät, und schreibt sie als PNG
 * nach firmware/bilder/. Kein Fenster, keine Eingaben; die Seiten kommen
 * aus erfundenen Ständen.
 *
 *   simulator [Zielordner] [--kuerzel Datei]
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "src/libs/lodepng/lodepng.h"
#include "oberflaeche.h"

static uint16_t bild_speicher[BREITE * HOEHE];
static uint32_t uhr_ms;
static const char *ordner = STYR_BILDER;
static int fehler;

static uint32_t uhr(void) { return uhr_ms; }

static void flush(lv_display_t *d, const lv_area_t *bereich, uint8_t *px)
{
	(void)bereich;
	(void)px;
	lv_display_flush_ready(d);
}

static void eingabe(void *ctx, eingabe_t e, int wert, const char *text)
{
	(void)ctx;
	(void)e;
	(void)wert;
	(void)text;
}

static void png_schreiben(const char *name)
{
	static unsigned char rgb[BREITE * HOEHE * 3];
	for (int i = 0; i < BREITE * HOEHE; i++) {
		uint16_t p = bild_speicher[i];
		unsigned r = (p >> 11) & 0x1F, g = (p >> 5) & 0x3F, b = p & 0x1F;
		rgb[i * 3 + 0] = (unsigned char)((r << 3) | (r >> 2));
		rgb[i * 3 + 1] = (unsigned char)((g << 2) | (g >> 4));
		rgb[i * 3 + 2] = (unsigned char)((b << 3) | (b >> 2));
	}
	unsigned char *png = NULL;
	size_t groesse = 0;
	if (lodepng_encode24(&png, &groesse, rgb, BREITE, HOEHE) != 0) {
		fprintf(stderr, "PNG für %s ging nicht\n", name);
		fehler++;
		return;
	}
	char pfad[512];
	snprintf(pfad, sizeof(pfad), "%s/%s.png", ordner, name);
	FILE *f = fopen(pfad, "wb");
	if (!f) {
		fprintf(stderr, "kann %s nicht schreiben\n", pfad);
		fehler++;
	} else {
		fwrite(png, 1, groesse, f);
		fclose(f);
		printf("%s\n", pfad);
	}
	lv_free(png);
}

static void zeigen(const char *name, const sicht_t *s)
{
	oberflaeche_zeigen(s);
	/* Ein zweiter Aufruf wie im Betrieb: darf nichts verschieben. */
	oberflaeche_zeigen(s);
	uhr_ms += 1000;
	lv_obj_invalidate(lv_screen_active());
	lv_refr_now(NULL);
	png_schreiben(name);
}

/* --- Probefoto: eine Schüssel Mehl auf Holz ------------------------------ */

static uint16_t foto_px[400 * 300];
static lv_image_dsc_t foto;

static uint16_t rgb565(double r, double g, double b)
{
	int R = (int)(r < 0 ? 0 : r > 255 ? 255 : r);
	int G = (int)(g < 0 ? 0 : g > 255 ? 255 : g);
	int B = (int)(b < 0 ? 0 : b > 255 ? 255 : b);
	return (uint16_t)(((R >> 3) << 11) | ((G >> 2) << 5) | (B >> 3));
}

static void foto_machen(void)
{
	const int w = 400, h = 300;
	unsigned zufall = 7;
	for (int y = 0; y < h; y++) {
		for (int x = 0; x < w; x++) {
			zufall = zufall * 1103515245u + 12345u;
			double rausch = ((zufall >> 16) & 0xFF) / 255.0 - 0.5;
			double maser = sin(y * 0.09 + sin(x * 0.013) * 3.0) * 0.5 + 0.5;
			double r = 150 + 40 * maser + 14 * rausch, g = 100 + 28 * maser + 10 * rausch, b = 62 + 18 * maser + 8 * rausch;
			double dx = (x - 200) / 150.0, dy = (y - 160) / 120.0, d = sqrt(dx * dx + dy * dy);
			if (d < 1.0) {
				double licht = 0.85 + 0.15 * (1.0 - (dx + dy) * 0.5);
				if (d > 0.86) {
					r = 214 * licht;
					g = 208 * licht;
					b = 200 * licht;
				} else {
					double mulde = 1.0 - 0.08 * exp(-d * d * 6.0);
					r = 246 * mulde + 6 * rausch;
					g = 240 * mulde + 6 * rausch;
					b = 228 * mulde + 6 * rausch;
				}
			}
			foto_px[y * w + x] = rgb565(r, g, b);
		}
	}
	foto.header.magic = LV_IMAGE_HEADER_MAGIC;
	foto.header.cf = LV_COLOR_FORMAT_RGB565;
	foto.header.w = (uint32_t)w;
	foto.header.h = (uint32_t)h;
	foto.header.stride = (uint32_t)(w * 2);
	foto.data = (const uint8_t *)foto_px;
	foto.data_size = sizeof(foto_px);
}

/* --- Seiten -------------------------------------------------------------- */

static einstellungen_t einst = {.helligkeit = 60, .schlaf_min = 3, .standard_einheit = EINHEIT_G};
static const wlan_netz_t NETZE[] = {
	{"Zuhause", -48, false}, {"Werkstatt", -55, false}, {"Nachbar", -71, false},
	{"Wohnung 3", -80, false}, {"Gastnetz", -82, true},
};

static void kuerzel_datei_laden(const char *pfad)
{
	FILE *f = fopen(pfad, "rb");
	if (!f) {
		char buf[512];
		size_t n = kuerzel_schreiben(einst.kuerzel, buf, sizeof(buf));
		f = fopen(pfad, "wb");
		if (f) {
			fwrite(buf, 1, n, f);
			fclose(f);
		}
		return;
	}
	char buf[1024];
	size_t n = fread(buf, 1, sizeof(buf) - 1, f);
	fclose(f);
	buf[n] = '\0';
	kuerzel_lesen(buf, einst.kuerzel);
}

static sicht_t grund(seite_t seite)
{
	sicht_t s;
	memset(&s, 0, sizeof(s));
	s.seite = seite;
	s.bereit = true;
	s.stabil = true;
	s.einst = &einst;
	s.fassung = "1.0.0";
	s.fehler = "";
	s.eingabe = "";
	s.ssid = "";
	s.waage_name = "";
	s.rezept_titel = "Pizzateig";
	s.akku = 80;
	s.koch_skalierung = 100;
	s.timer_dauer_ms = 5 * 60 * 1000;
	s.ziel_entwurf_g = 250;
	s.baecker_entwurf_g = 500;
	s.stueck_ref_idx = 1;
	return s;
}

int main(int argc, char **argv)
{
	kuerzel_standard(einst.kuerzel);
	einst.kuerzel_gesetzt = 1;

	const char *kuerzel_pfad = NULL;
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--kuerzel") == 0 && i + 1 < argc) {
			kuerzel_pfad = argv[++i];
		} else {
			ordner = argv[i];
		}
	}
	if (kuerzel_pfad) kuerzel_datei_laden(kuerzel_pfad);

	lv_init();
	lv_tick_set_cb(uhr);
	lv_display_t *d = lv_display_create(BREITE, HOEHE);
	lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
	lv_display_set_buffers(d, bild_speicher, NULL, sizeof(bild_speicher), LV_DISPLAY_RENDER_MODE_DIRECT);
	lv_display_set_flush_cb(d, flush);
	oberflaeche_start(eingabe, NULL);
	oberflaeche_ueberblenden(false);
	foto_machen();

	/* --- Wiegen (Ruhezustand + Live-Modi) --- */
	sicht_t s = grund(SEITE_WIEGEN);
	s.gramm = 248;
	zeigen("wiegen", &s);

	s.gramm = -120;
	s.tara = true;
	s.meldung = MELDUNG_STYR_ANTWORTET_NICHT;
	zeigen("wiegen-tara-ohne-styr", &s);

	s = grund(SEITE_WIEGEN);
	s.gramm = 4987;
	s.anbieten = true;
	zeigen("wiegen-an-styr", &s);

	s = grund(SEITE_WIEGEN);
	s.meldung = MELDUNG_ZERTIFIKAT;
	s.zertifikat = ZERTIFIKAT_GEAENDERT;
	zeigen("wiegen-zertifikat-geaendert", &s);

	s = grund(SEITE_WIEGEN);
	s.gramm = 250;
	s.einheit = EINHEIT_ML_MILCH;
	s.timer = true;
	s.timer_lokal = true;
	s.timer_laeuft = true;
	s.timer_rest_ms = 272000;
	zeigen("wiegen-einheit-timer", &s);

	s = grund(SEITE_WIEGEN);
	s.gramm = 320;
	s.ziel_frei_g = 400;
	zeigen("wiegen-ziel", &s);

	s = grund(SEITE_WIEGEN);
	s.gramm = 248;
	s.halten = true;
	zeigen("wiegen-halten", &s);

	s = grund(SEITE_WIEGEN);
	s.gramm = 325;
	s.baecker_aktiv = true;
	s.baecker_basis_g = 500;
	s.baecker_prozent = 65.0f;
	zeigen("wiegen-baecker", &s);

	s = grund(SEITE_WIEGEN);
	s.gramm = 375;
	s.stueck_aktiv = true;
	s.stueck_anzahl = 30;
	s.stueck_einzel_g = 12.5f;
	zeigen("wiegen-stueck", &s);

	s = grund(SEITE_WIEGEN);
	s.gramm = 145;
	s.zuwiegen_aktiv = true;
	s.zuwiegen_anzahl = 2;
	s.zuwiegen_gesamt_g = 625;
	zeigen("wiegen-zuwiegen", &s);

	/* --- Werkzeuge & erweiterte Funktionen --- */
	s = grund(SEITE_WERKZEUGE);
	s.auswahl = 0;
	s.timer = true;
	s.timer_lokal = true;
	s.timer_laeuft = true;
	s.timer_rest_ms = 272000;
	s.ziel_frei_g = 400;
	zeigen("werkzeuge", &s);

	s = grund(SEITE_ZIEL_STELLEN);
	s.ziel_entwurf_g = 400;
	s.ziel_frei_g = 400;
	zeigen("ziel-stellen", &s);

	static const int32_t POSTEN[3] = {300, 180, 12};
	s = grund(SEITE_ZUWIEGEN);
	s.zuwiegen_aktiv = true;
	s.zuwiegen_anzahl = 3;
	s.zuwiegen_posten = POSTEN;
	s.gramm = 145;
	s.zuwiegen_gesamt_g = 637;
	zeigen("zuwiegen", &s);

	s = grund(SEITE_TIMER);
	s.timer = true;
	s.timer_lokal = true;
	s.timer_laeuft = false;
	s.timer_rest_ms = 300000;
	s.timer_dauer_ms = 300000;
	zeigen("timer", &s);

	s.timer_laeuft = true;
	s.timer_rest_ms = 194000;
	zeigen("timer-laeuft", &s);

	s = grund(SEITE_STUECK);
	s.gramm = 125;
	s.stueck_ref_idx = 1;
	zeigen("stueck", &s);

	s = grund(SEITE_BAECKER);
	s.baecker_entwurf_g = 500;
	s.baecker_aktiv = true;
	zeigen("baecker", &s);

	/* --- Kochmodus (Zutat + Text + lange deutsche Namen) --- */
	s = grund(SEITE_KOCHEN_ZIEL);
	s.zutat = "Mehl";
	s.ziel_g = 500;
	s.gramm = 320;
	s.zutaten = 2;
	s.zutat_nr = 1;
	s.timer = true;
	s.timer_laeuft = true;
	s.timer_rest_ms = 532000;
	zeigen("kochen-ziel", &s);

	s.gramm = 498;
	zeigen("kochen-ziel-getroffen", &s);

	s.gramm = 562;
	s.timer = false;
	zeigen("kochen-ziel-zu-viel", &s);

	s.zutat = "Weizenvollkornmehl Type 1050";
	s.ziel_g = 1250;
	s.gramm = 1180;
	s.meldung = MELDUNG_STYR_ANTWORTET_NICHT;
	zeigen("kochen-ziel-langer-name", &s);

	s.zutat = "Zartbitterschokolade 70 %";
	s.ziel_g = 200;
	s.gramm = 140;
	s.koch_skalierung = 150;
	s.ziel_g = 300;
	s.meldung = MELDUNG_KEINE;
	s.timer = true;
	s.timer_rest_ms = 420000;
	zeigen("kochen-ziel-schokolade", &s);

	s.koch_skalierung = 100;
	s.zutat = "Salz";
	s.ziel_g = 7.5f;
	s.gramm = 3;
	s.timer = false;
	zeigen("kochen-ziel-salz", &s);

	s = grund(SEITE_KOCHEN_TEXT);
	s.seite_nr = 4;
	s.seiten = 9;
	s.text = "Den Teig abgedeckt eine Stunde gehen lassen.";
	s.timer = true;
	s.timer_rest_ms = 3540000;
	s.timer_laeuft = false;
	zeigen("kochen-text", &s);

	s.text = "Den Teig auf der bemehlten Arbeitsfl\xC3\xA4" "che kr\xC3\xA4" "ftig durchkneten, zu einer Kugel formen und in eine ge\xC3\xB6lte Sch\xC3\xBCssel legen.";
	s.timer = false;
	zeigen("kochen-text-lang", &s);

	oberflaeche_bild(&foto);
	s.bild = true;
	s.text = "Mehl und Salz in die Sch\xC3\xBCssel geben, in der Mitte eine Mulde dr\xC3\xBC" "cken.";
	zeigen("kochen-text-foto", &s);
	oberflaeche_bild(NULL);

	/* --- Vorrat & Überlast --- */
	s = grund(SEITE_VORRAT);
	s.vorrat_name = "Mehl Type 405";
	s.gramm = 812;
	s.bisher_g = 1000;
	zeigen("vorrat", &s);
	s.angebot_gesendet = true;
	zeigen("vorrat-gesendet", &s);

	s = grund(SEITE_ZU_SCHWER);
	zeigen("zu-schwer", &s);

	/* --- Einstellungen & Kürzel --- */
	s = grund(SEITE_EINSTELLUNGEN);
	s.auswahl = 0;
	s.wert_aendern = false;
	s.gekoppelt = true;
	s.waage_name = "K\xC3\xBC" "che";
	zeigen("einstellungen", &s);

	s.wert_aendern = true;
	zeigen("einstellungen-wert", &s);

	s.auswahl = 4;
	s.wert_aendern = false;
	s.ota_angebot = "1.0.1";
	zeigen("einstellungen-neue-fassung", &s);

	s = grund(SEITE_KUERZEL);
	s.auswahl = 0;
	s.wert_aendern = false;
	zeigen("kuerzel", &s);

	s.auswahl = 4;
	s.wert_aendern = true;
	zeigen("kuerzel-waehlen", &s);

	/* --- Einrichten, Zertifikat, Abgleich, OTA, Laden, Akku leer --- */
	s = grund(SEITE_WLAN);
	s.netze = NETZE;
	s.anzahl_netze = 5;
	s.auswahl = 1;
	zeigen("einrichten-wlan", &s);
	s.anzahl_netze = 0;
	s.suche_laeuft = true;
	zeigen("einrichten-wlan-suche", &s);

	s = grund(SEITE_KENNWORT);
	s.ssid = "Zuhause";
	s.fehler = "Kennwort falsch";
	zeigen("einrichten-kennwort", &s);

	s = grund(SEITE_VERBINDEN);
	s.ssid = "Zuhause";
	zeigen("einrichten-verbinden", &s);

	s = grund(SEITE_ADRESSE);
	s.eingabe = "http://192.168.1.20:8080";
	zeigen("einrichten-adresse", &s);

	s = grund(SEITE_KOPPELCODE);
	s.fehler = "Der Code gilt nicht mehr";
	zeigen("einrichten-koppelcode", &s);

	s = grund(SEITE_ZERTIFIKAT);
	static const uint8_t ABDRUCK[ABDRUCK_LAENGE] = {
		0x3f, 0x2a, 0x9c, 0x11, 0x07, 0xbe, 0xd4, 0xe0, 0x5b, 0x88, 0x61, 0xc3, 0xfa, 0x02, 0x4d, 0x97,
		0x19, 0xe6, 0x70, 0xab, 0x33, 0xc8, 0x5e, 0x04, 0x8d, 0x21, 0xb7, 0x6f, 0x92, 0x0c, 0xe5, 0x4a,
	};
	char abdruck[ABDRUCK_TEXT];
	abdruck_text(ABDRUCK, abdruck, sizeof(abdruck));
	s.abdruck = abdruck;
	zeigen("einrichten-zertifikat", &s);

	s = grund(SEITE_ZERTIFIKAT_FEHLER);
	s.zertifikat = ZERTIFIKAT_GEAENDERT;
	zeigen("zertifikat-geaendert", &s);

	s = grund(SEITE_GEKOPPELT);
	s.waage_name = "K\xC3\xBC" "che";
	zeigen("einrichten-gekoppelt", &s);

	s = grund(SEITE_ABGLEICH_LEER);
	s.gramm = 0;
	zeigen("abgleich-leer", &s);

	s = grund(SEITE_ABGLEICH_GEWICHT);
	s.abgleich_g = 2000;
	s.gramm = 1942;
	zeigen("abgleich-gewicht", &s);
	s.fehler = "Aufgelegt sind nicht 2000 g";
	zeigen("abgleich-gewicht-fehler", &s);

	s = grund(SEITE_ABGLEICH_FERTIG);
	zeigen("abgleich-fertig", &s);

	s = grund(SEITE_AKTUALISIEREN);
	s.ota_prozent = 42;
	s.ota_fassung = "1.0.1";
	zeigen("aktualisieren", &s);

	s = grund(SEITE_LADEN);
	s.usb = true;
	s.akku = 64;
	zeigen("laden", &s);
	s.akku = 100;
	s.voll = true;
	zeigen("laden-voll", &s);

	s = grund(SEITE_AKKU_LEER);
	s.akku = 0;
	zeigen("akku-leer", &s);

	return fehler ? 1 : 0;
}
