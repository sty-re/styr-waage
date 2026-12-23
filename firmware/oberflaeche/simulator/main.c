/*
 * Simulator der Oberfläche: zeichnet jede Seite in einen Speicher von
 * 800 x 480 Pixeln in RGB565, wie auf dem Gerät, und schreibt sie als PNG
 * nach firmware/bilder/. Kein Fenster, keine Eingaben; die Seiten kommen
 * aus erfundenen Ständen.
 *
 *   simulator [Zielordner] [--kuerzel Datei]
 *   simulator --messen [Bericht.md]
 *
 * --messen zeichnet nichts als PNG, sondern misst Bildzeiten, Pixel und
 * Verzug wie auf dem Gerät (messen.c).
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "src/libs/lodepng/lodepng.h"
#include "aufnahme.h"
#include "foto.h"
#include "messen.h"
#include "messung.h"
#include "oberflaeche_intern.h"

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

static void png_zeigen(const char *name, const sicht_t *s)
{
	oberflaeche_zeigen(s);
	/* Ein zweiter Aufruf wie im Betrieb: darf nichts verschieben. */
	oberflaeche_zeigen(s);
	uhr_ms += 1000;
	lv_obj_invalidate(lv_screen_active());
	lv_refr_now(NULL);
	png_schreiben(name);
}

/* Wohin die Seiten gehen: PNG oder Messung. */
static sim_seite_fn seite_ziel = png_zeigen;

static void zeigen(const char *name, const sicht_t *s)
{
	seite_ziel(name, s);
}

/* --- Beispielfotos aus PNG laden (RGB565 wie vom JPEG-Dekoder) ----------- */

typedef struct {
	uint16_t *px;
	lv_image_dsc_t dsc;
} sim_foto_t;

static sim_foto_t foto_pizza, foto_auberginen, foto_kneten;

static bool foto_laden(const char *datei, sim_foto_t *ziel)
{
	char pfad[512];
	snprintf(pfad, sizeof(pfad), "%s/%s", STYR_BEISPIELE, datei);
	FILE *f = fopen(pfad, "rb");
	if (!f) {
		fprintf(stderr, "Beispielfoto %s nicht gefunden\n", pfad);
		fehler++;
		return false;
	}
	fseek(f, 0, SEEK_END);
	long groesse = ftell(f);
	fseek(f, 0, SEEK_SET);
	unsigned char *roh = groesse > 0 ? malloc((size_t)groesse) : NULL;
	if (!roh || fread(roh, 1, (size_t)groesse, f) != (size_t)groesse) {
		fclose(f);
		free(roh);
		fprintf(stderr, "Beispielfoto %s nicht lesbar\n", pfad);
		fehler++;
		return false;
	}
	fclose(f);
	unsigned char *buf_ptr = NULL;
	unsigned w = 0, h = 0;
	uint64_t ab = messen_uhr_us();
	unsigned err = lodepng_decode24(&buf_ptr, &w, &h, roh, (size_t)groesse);
	messung_dauer("Foto dekodieren (PNG 400 x 240)", messen_uhr_us() - ab);
	free(roh);
	if (err != 0 || !buf_ptr || w == 0 || h == 0) {
		fprintf(stderr, "Beispielfoto %s ungültig (%u)\n", pfad, err);
		fehler++;
		return false;
	}
	/* LVGLs angepasstes lodepng legt einen lv_draw_buf_t* in buf_ptr ab. */
	lv_draw_buf_t *dec = (lv_draw_buf_t *)buf_ptr;
	const unsigned char *rgb = dec->data;
	uint16_t *voll = malloc((size_t)w * (size_t)h * sizeof(uint16_t));
	ziel->px = malloc((size_t)Z_FOTO_B * Z_FOTO_H * sizeof(uint16_t));
	if (!voll || !ziel->px) {
		free(voll);
		lv_draw_buf_destroy(dec);
		fehler++;
		return false;
	}
	for (size_t i = 0; i < (size_t)w * (size_t)h; i++) {
		unsigned r = rgb[i * 3 + 0];
		unsigned g = rgb[i * 3 + 1];
		unsigned b = rgb[i * 3 + 2];
		voll[i] = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
	}
	lv_draw_buf_destroy(dec);
	/* Wie auf dem Gerät: einmal auf die Größe auf dem Schirm. */
	foto_fuellend(voll, (int)w, (int)h, (int)w, ziel->px, Z_FOTO_B, Z_FOTO_H);
	free(voll);
	w = Z_FOTO_B;
	h = Z_FOTO_H;
	memset(&ziel->dsc, 0, sizeof(ziel->dsc));
	ziel->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
	ziel->dsc.header.cf = LV_COLOR_FORMAT_RGB565;
	ziel->dsc.header.w = w;
	ziel->dsc.header.h = h;
	ziel->dsc.header.stride = w * 2;
	ziel->dsc.data = (const uint8_t *)ziel->px;
	ziel->dsc.data_size = (uint32_t)((size_t)w * (size_t)h * 2);
	return true;
}

/* Acht erfundene Beispielrezepte für Entdecken (zwei ohne Foto, eines mit sehr langem Titel). */
static const entdecken_eintrag_t BEISPIEL_REZEPTE[8] = {
	{"r-01", "Pizzateig", 45, 4, "/waage/v1/bild/rezept/f-101?b=400&h=240"},
	{"r-02", "Haferbrei mit Apfel und Zimt", 15, 2, ""},
	{"r-03", "Geschmorte Auberginen mit Tomaten, Kichererbsen und Kr\xC3\xA4uterjoghurt", 55, 4,
	 "/waage/v1/bild/rezept/f-103?b=400&h=240"},
	{"r-04", "Kartoffel-Lauch-Suppe", 35, 4, "/waage/v1/bild/rezept/f-104?b=400&h=240"},
	{"r-05", "Sauerteigbrot im Topf", 180, 8, ""},
	{"r-06", "Pfannkuchen mit Beeren", 25, 3, "/waage/v1/bild/rezept/f-106?b=400&h=240"},
	{"r-07", "Linsen-Dal mit Kokosmilch", 40, 4, "/waage/v1/bild/rezept/f-107?b=400&h=240"},
	{"r-08", "Ofengem\xC3\xBCse mit Rosmarinkartoffeln", 50, 4, "/waage/v1/bild/rezept/f-108?b=400&h=240"},
};

static const entdecken_rezept_t BEISPIEL_PIZZA = {
	.id = "r-01",
	.titel = "Pizzateig",
	.minuten = 45,
	.portionen = 4,
	.bild = "/waage/v1/bild/rezept/f-101?b=800&h=480",
	.zutaten = {
		{"Weizenmehl Type 550", "500 g"},
		{"Lauwarmes Wasser", "310 ml"},
		{"Frische Hefe", "7 g"},
		{"Meersalz", "12 g"},
		{"Oliven\xC3\xB6l", "2 EL"},
		{"Tomaten passiert", "400 g"},
		{"Mozzarella", "250 g"},
		{"Frisches Basilikum", ""},
	},
	.anzahl_zutaten = 8,
	.schritte = {
		{
			.text = "Weizenmehl und Meersalz in einer gro\xC3\x9F" "en Sch\xC3\xBCssel mischen. Die Hefe im lauwarmen Wasser "
			        "aufl\xC3\xB6sen, zusammen mit dem Oliven\xC3\xB6l zugeben und alles etwa 10 Minuten kr\xC3\xA4" "ftig zu einem "
			        "glatten, geschmeidigen Teig kneten. Danach zu einer Kugel formen und zugedeckt an einem warmen Ort "
			        "gehen lassen, bis sich das Volumen deutlich verdoppelt hat.",
			.minuten = 10,
			.bild = "/waage/v1/bild/schritt/f-201?b=800&h=480",
		},
		{
			.text = "Den Teig in vier gleich gro\xC3\x9F" "e St\xC3\xBC" "cke teilen, locker rund wirken und noch einmal "
			        "20 Minuten ruhen lassen. W\xC3\xA4hrenddessen den Backofen mit Pizzastein auf 250 Grad vorheizen.",
			.minuten = 20,
			.bild = "",
		},
		{
			.text = "Jedes Teigst\xC3\xBC" "ck von Hand d\xC3\xBCnn ausziehen, mit Tomaten bestreichen, mit Mozzarella belegen "
			        "und 8 Minuten goldbraun backen. Mit frischem Basilikum servieren.",
			.minuten = 8,
			.bild = "",
		},
	},
	.anzahl_schritte = 3,
	.geladen = true,
};

static const entdecken_rezept_t BEISPIEL_HAFER = {
	.id = "r-02",
	.titel = "Haferbrei mit Apfel und Zimt",
	.minuten = 15,
	.portionen = 2,
	.bild = "",
	.zutaten = {
		{"Zarte Haferflocken", "120 g"},
		{"Milch oder Haferdrink", "450 ml"},
		{"Apfel", "1 St\xC3\xBC" "ck"},
		{"Zimt", "1 TL"},
		{"Honig", "1 EL"},
		{"Salz", "1 Prise"},
		{"Waln\xC3\xBCsse gehackt", "20 g"},
	},
	.anzahl_zutaten = 7,
	.schritte = {
		{
			.text = "Haferflocken mit Milch und einer Prise Salz bei mittlerer Hitze 8 Minuten cremig r\xC3\xBChren.",
			.minuten = 8,
			.bild = "",
		},
	},
	.anzahl_schritte = 1,
	.geladen = true,
};

/* --- Seiten -------------------------------------------------------------- */

static einstellungen_t einst = {
	.helligkeit = 60,
	.schlaf_min = 3,
	.standard_einheit = EINHEIT_G,
	.ton_gesetzt = 1,
	.lautstaerke = TON_LAUTSTAERKE_STANDARD,
	.ton_rueckmeldung = 1,
	.ton_timer = 1,
	.ton_stumm = 0,
};

static void sim_ton_abspielen(void *ctx, klang_t k, uint8_t laut)
{
	(void)ctx;
	printf("[ton] abspielen: %s (%u %%)\n", ton_klang_name(k), (unsigned)laut);
}

static void sim_ton_stoppen(void *ctx)
{
	(void)ctx;
	printf("[ton] stoppen\n");
}

static void sim_ton_lautstaerke(void *ctx, uint8_t laut)
{
	(void)ctx;
	printf("[ton] lautstaerke: %u %%\n", (unsigned)laut);
}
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

/* --- Aufnehmen: vom ersten Gewicht bis zum Durchsehen --------------------- */

static void aufnehmen_seiten(void)
{
	static stand_aufnahme_t a, b;
	sicht_t s;

	/* Beginnen */
	s = grund(SEITE_AUFNAHME_BEREIT);
	a = AUFNAHME_NEU;
	a.nr = 1;
	sim_aufnahme(&s, &a, SIM_BIT(FOKUS_AUF_ZAHL) | SIM_BIT(FOKUS_AUF_A) | SIM_BIT(FOKUS_AUF_B));
	s.auf.da &= ~SIM_BIT(FOKUS_AUF_ZURUECK);
	zeigen("aufnehmen-bereit", &s);

	s = grund(SEITE_AUFNAHME_BEREIT);
	b = sim_mit_nebenbei(AUFNAHME_NEU, 1);
	b.nr = 4;
	sim_aufnahme(&s, &b, SIM_BIT(FOKUS_AUF_ZAHL) | SIM_BIT(FOKUS_AUF_A) | SIM_BIT(FOKUS_AUF_B) | SIM_BIT(FOKUS_AUF_LINKS));
	zeigen("aufnehmen-bereit-nebenbei", &s);

	/* Was ist das? */
	s = grund(SEITE_AUFNAHME_WAS);
	a = AUFNAHME_NEU;
	a.nr = 2;
	sim_aufnahme(&s, &a, SIM_BIT(FOKUS_AUF_ZAHL) | SIM_BIT(FOKUS_AUF_A) | SIM_OBEN);
	s.gramm = 503;
	s.auf.knopf = a.vorschlaege[0];
	zeigen("aufnehmen-was", &s);

	b = a;
	strcpy(b.vorschlaege[0], "Weizenvollkornmehl Type 1050");
	strcpy(b.vorschlaege[1], "Gem\xC3\xBCsebr\xC3\xBChe, selbst gekocht");
	sim_aufnahme(&s, &b, SIM_BIT(FOKUS_AUF_ZAHL) | SIM_BIT(FOKUS_AUF_A) | SIM_OBEN);
	s.auf.knopf = b.vorschlaege[0];
	s.gramm = 1250;
	s.auf.wartet = true;
	zeigen("aufnehmen-was-lange-namen", &s);

	s.auf.wartet = false;
	s.hinweis = "Diese Aufnahme l\xC3\xA4uft nicht mehr.";
	zeigen("aufnehmen-hinweis", &s);

	/* Namen und Eingeben */
	s = grund(SEITE_AUFNAHME_NAMEN);
	sim_aufnahme(&s, &a, 0);
	s.gramm = 503;
	s.auf.zweck = ZWECK_WIEGEN;
	s.auf.ab = 3;
	s.auf.namen = 5;
	s.auf.zeilen = 3;
	s.auswahl = 1;
	s.auf.knopf = a.vorschlaege[4];
	zeigen("aufnehmen-namen", &s);

	static const aufnahme_namen_t TREFFER = {3, {"Milch", "Buttermilch", "Kokosmilch"}, "Mil"};
	s = grund(SEITE_AUFNAHME_EINGEBEN);
	sim_aufnahme(&s, &a, 0);
	s.auf.treffer = &TREFFER;
	oberflaeche_zeigen(&s);
	lv_textarea_set_text(ansicht.feld, "Mil");
	zeigen("aufnehmen-eingeben", &s);

	/* Und jetzt? */
	s = grund(SEITE_AUFNAHME_VERB);
	sim_aufnahme(&s, &a, 0);
	s.auf.knopf = a.verben[0];
	zeigen("aufnehmen-verb", &s);
	s.auswahl = 7;
	s.auf.knopf = a.verben[7];
	zeigen("aufnehmen-verb-weitere", &s);

	/* Uhr */
	s = grund(SEITE_AUFNAHME_UHR);
	a.ansicht = ANSICHT_UHR;
	sim_aufnahme(&s, &a, SIM_BIT(FOKUS_AUF_TITEL) | SIM_BIT(FOKUS_AUF_A));
	zeigen("aufnehmen-uhr", &s);

	b = sim_mit_nebenbei(a, 2);
	strcpy(b.schritt.verb, "Reiben");
	b.schritt.gelaufen_ms = 754000;
	sim_aufnahme(&s, &b, SIM_BIT(FOKUS_AUF_TITEL) | SIM_BIT(FOKUS_AUF_A) | SIM_OBEN);
	zeigen("aufnehmen-uhr-nebenbei", &s);

	b = a;
	b.allein = true;
	strcpy(b.schritt.verb, "K\xC3\xB6" "cheln");
	b.schritt.gelaufen_ms = 3725000;
	sim_aufnahme(&s, &b, SIM_BIT(FOKUS_AUF_TITEL) | SIM_BIT(FOKUS_AUF_A) | SIM_BIT(FOKUS_AUF_B));
	zeigen("aufnehmen-uhr-allein", &s);

	/* Nachkochen: der Satz, die nächste Zutat, die Zeit bis zum Ziel */
	s = grund(SEITE_AUFNAHME_UHR);
	sim_aufnahme(&s, &AUFNAHME_NACHKOCHEN, SIM_BIT(FOKUS_AUF_TITEL) | SIM_BIT(FOKUS_AUF_A));
	zeigen("aufnehmen-nachkochen", &s);
	b = sim_mit_nebenbei(AUFNAHME_NACHKOCHEN, 1);
	b.schritt.gelaufen_ms = 684000;
	sim_aufnahme(&s, &b, SIM_BIT(FOKUS_AUF_TITEL) | SIM_BIT(FOKUS_AUF_A) | SIM_BIT(FOKUS_AUF_LINKS));
	s.auf.naechste = NULL;
	zeigen("aufnehmen-nachkochen-ueber", &s);

	/* Zutat, Zeit, Liste */
	s = grund(SEITE_AUFNAHME_ZUTAT);
	sim_aufnahme(&s, &a, 0);
	zeigen("aufnehmen-zutat", &s);
	s.auf.zutat = "Weizenvollkornmehl Type 1050";
	s.auf.menge = -1;
	s.auf.einheit = "Packung";
	s.auf.zutat_neu = true;
	s.fokus_knopf = FOKUS_ZUTAT_KNOPF;
	zeigen("aufnehmen-zutat-ohne-menge", &s);

	s = grund(SEITE_AUFNAHME_ZEIT);
	sim_aufnahme(&s, &a, 0);
	zeigen("aufnehmen-zeit", &s);

	s = grund(SEITE_AUFNAHME_LISTE);
	sim_aufnahme(&s, &a, 0);
	zeigen("aufnehmen-liste", &s);

	/* Beendet */
	s = grund(SEITE_AUFNAHME_DURCHSEHEN);
	b = a;
	b.ansicht = ANSICHT_DURCHSEHEN;
	b.nr = 3;
	strcpy(b.titel, "Tomaten mit Hackfleisch");
	sim_aufnahme(&s, &b, SIM_BIT(FOKUS_AUF_A));
	zeigen("aufnehmen-durchsehen", &s);

	s = grund(SEITE_AUFNAHME_VERGLICHEN);
	sim_aufnahme(&s, &AUFNAHME_NACHKOCHEN, 0);
	zeigen("aufnehmen-verglichen", &s);

	/* Menü und Rückfragen */
	s = grund(SEITE_AUFNAHME_MENUE);
	sim_aufnahme(&s, &a, 0);
	zeigen("aufnehmen-menue", &s);
	s = grund(SEITE_AUFNAHME_FRAGE);
	sim_aufnahme(&s, &a, 0);
	s.auf.unter = AUF_VERWERFEN;
	zeigen("aufnehmen-verwerfen", &s);
	s.auf.unter = AUF_FERTIG;
	s.fokus_knopf = 1;
	zeigen("aufnehmen-nebenbei-fertig", &s);
	s.auf.unter = AUF_LOESCHEN;
	s.auf.frage = a.schritt.verb;
	s.fokus_knopf = 0;
	zeigen("aufnehmen-schritt-loeschen", &s);

	/* "Wiegen" gewählt, die Aufnahme läuft weiter */
	s = grund(SEITE_WIEGEN);
	s.gramm = 248;
	s.auf.a = &a;
	zeigen("wiegen-aufnahme", &s);
}

static void alle_seiten(sim_seite_fn ziel)
{
	seite_ziel = ziel;
	sicht_t s;
	/* --- Wiegen (Ruhezustand + Live-Modi) --- */
	s = grund(SEITE_WIEGEN);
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

	s = grund(SEITE_WIEGEN);
	s.gramm = 248;
	s.stumm = true;
	zeigen("wiegen-stumm", &s);

	s = grund(SEITE_WIEGEN);
	s.gramm = 1250;
	s.einheit = EINHEIT_KG;
	zeigen("wiegen-kg", &s);

	s.gramm = 2864;
	s.einheit = EINHEIT_OZ;
	zeigen("wiegen-oz", &s);

	s = grund(SEITE_WIEGEN);
	s.gramm = -1250;
	s.tara = true;
	zeigen("wiegen-negativ", &s);

	s = grund(SEITE_WIEGEN);
	s.gramm = 437;
	s.ziel_frei_g = 400;
	zeigen("wiegen-ziel-zu-viel", &s);

	/* Der Drehknopf steht auf "Entdecken"; Timer, stumm und Akku zugleich. */
	s = grund(SEITE_WIEGEN);
	s.gramm = 248;
	s.stumm = true;
	s.akku = 9;
	s.timer = true;
	s.timer_lokal = true;
	s.timer_laeuft = true;
	s.timer_rest_ms = 3540000;
	s.fokus_knopf = FOKUS_WIEGEN_ENTDECKEN;
	zeigen("wiegen-fokus", &s);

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

	s = grund(SEITE_TIMER_ALARM);
	s.timer_alarm_name = "K\xC3\xBC" "chentimer";
	zeigen("timer-alarm", &s);

	s = grund(SEITE_TIMER_ALARM);
	s.timer_alarm_name = "Pizzateig";
	s.stumm = true;
	zeigen("timer-alarm-rezept", &s);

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

	s.bild_erwartet = true;
	s.text = "Mehl und Salz in die Sch\xC3\xBCssel geben, in der Mitte eine Mulde dr\xC3\xBC" "cken.";
	zeigen("kochen-text-foto-laedt", &s);

	oberflaeche_bild(&foto_kneten.dsc);
	s.bild = true;
	zeigen("kochen-text-foto", &s);
	oberflaeche_bild(NULL);

	s = grund(SEITE_KOCHEN_BEENDEN);
	s.rezept_titel = "Pizzateig";
	s.fokus_knopf = 0;
	zeigen("kochen-beenden", &s);

	/* --- Entdecken (Übersicht, Rezept, Schritt, Randzustände) --- */
	s = grund(SEITE_ENTDECKEN_LISTE);
	s.gekoppelt = true;
	s.verbunden = true;
	s.gramm = 248;
	s.entdecken_eintrag = &BEISPIEL_REZEPTE[0];
	s.entdecken_index = 1;
	s.entdecken_anzahl = 8;
	s.entdecken_gesamt = 8;
	oberflaeche_bild(&foto_pizza.dsc);
	s.bild = true;
	s.bild_erwartet = true;
	zeigen("entdecken-liste", &s);

	s.entdecken_eintrag = &BEISPIEL_REZEPTE[1];
	s.entdecken_index = 2;
	s.bild = false;
	s.bild_erwartet = false;
	oberflaeche_bild(NULL);
	zeigen("entdecken-liste-ohne-foto", &s);

	s.entdecken_eintrag = &BEISPIEL_REZEPTE[2];
	s.entdecken_index = 3;
	oberflaeche_bild(&foto_auberginen.dsc);
	s.bild = true;
	s.bild_erwartet = true;
	zeigen("entdecken-liste-langer-titel", &s);

	s.verbunden = false;
	s.entdecken_cache = true;
	s.entdecken_eintrag = &BEISPIEL_REZEPTE[0];
	s.entdecken_index = 1;
	oberflaeche_bild(&foto_pizza.dsc);
	s.bild = true;
	zeigen("entdecken-offline-cache", &s);
	oberflaeche_bild(NULL);

	s = grund(SEITE_ENTDECKEN_REZEPT);
	s.gekoppelt = true;
	s.verbunden = true;
	s.gramm = 248;
	s.entdecken_rezept = &BEISPIEL_PIZZA;
	s.entdecken_schritte = BEISPIEL_PIZZA.anzahl_schritte;
	oberflaeche_bild(&foto_pizza.dsc);
	s.bild = true;
	zeigen("entdecken-rezept", &s);
	oberflaeche_bild(NULL);

	s = grund(SEITE_ENTDECKEN_REZEPT);
	s.gekoppelt = true;
	s.verbunden = true;
	s.gramm = 0;
	s.entdecken_rezept = &BEISPIEL_HAFER;
	s.entdecken_schritte = BEISPIEL_HAFER.anzahl_schritte;
	s.bild = false;
	zeigen("entdecken-rezept-ohne-foto", &s);

	s = grund(SEITE_ENTDECKEN_SCHRITT);
	s.gekoppelt = true;
	s.verbunden = true;
	s.gramm = 248;
	s.entdecken_rezept = &BEISPIEL_PIZZA;
	s.entdecken_schritt = 1;
	s.entdecken_schritte = BEISPIEL_PIZZA.anzahl_schritte;
	oberflaeche_bild(&foto_kneten.dsc);
	s.bild = true;
	s.bild_erwartet = true;
	zeigen("entdecken-schritt", &s);
	oberflaeche_bild(NULL);

	s = grund(SEITE_ENTDECKEN_LISTE);
	s.gekoppelt = true;
	s.verbunden = false;
	s.entdecken_offline = true;
	s.gramm = 0;
	zeigen("entdecken-offline", &s);

	s = grund(SEITE_ENTDECKEN_LISTE);
	s.gekoppelt = false;
	s.verbunden = false;
	zeigen("entdecken-nicht-gekoppelt", &s);

	s = grund(SEITE_ENTDECKEN_LISTE);
	s.gekoppelt = true;
	s.verbunden = true;
	s.entdecken_leer = true;
	zeigen("entdecken-leer", &s);

	aufnehmen_seiten();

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

	s.auswahl = 7;
	zeigen("einstellungen-einheit", &s);

	s.auswahl = 9;
	s.wert_aendern = false;
	zeigen("einstellungen-fertig", &s);

	s.auswahl = 5;
	s.ota_angebot = "1.0.1";
	zeigen("einstellungen-neue-fassung", &s);

	/* Platten lernen: erst die Platte abnehmen, dann jede auflegen. */
	s = grund(SEITE_EINSTELLUNGEN);
	s.auswahl = 4;
	s.platten_lernen = true;
	s.platten_schritt = 0;
	s.platte_ergebnis = PLATTEN_ERGEBNIS_KEINS;
	s.gramm = 2;
	zeigen("platten-abnehmen", &s);

	s.platten_schritt = 1;
	s.platten_anzahl = 2;
	s.platten_g[0] = 121;
	s.platten_g[1] = 477;
	s.platte_ergebnis = PLATTE_NEU;
	s.gramm = 477;
	zeigen("platten-gelernt", &s);

	s.platte_ergebnis = PLATTE_ZU_NAH;
	s.gramm = 588;
	zeigen("platten-zu-nah", &s);

	s = grund(SEITE_KUERZEL);
	s.auswahl = 0;
	s.wert_aendern = false;
	zeigen("kuerzel", &s);

	s.auswahl = 4;
	s.wert_aendern = true;
	zeigen("kuerzel-waehlen", &s);

	s = grund(SEITE_TON);
	s.auswahl = 0;
	s.wert_aendern = false;
	zeigen("einstellungen-ton", &s);

	s.wert_aendern = true;
	zeigen("einstellungen-lautstaerke", &s);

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
	s.voll = false;
	s.akku = 71;
	s.ladepause = true;
	zeigen("laden-temperatur", &s);

	s = grund(SEITE_AKKU_LEER);
	s.akku = 0;
	zeigen("akku-leer", &s);
}

int main(int argc, char **argv)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	kuerzel_standard(einst.kuerzel);
	einst.kuerzel_gesetzt = 1;

	const char *kuerzel_pfad = NULL;
	const char *bericht = NULL;
	bool messen = false;
	for (int i = 1; i < argc; i++) {
		if (strcmp(argv[i], "--kuerzel") == 0 && i + 1 < argc) {
			kuerzel_pfad = argv[++i];
		} else if (strcmp(argv[i], "--messen") == 0) {
			messen = true;
			if (i + 1 < argc && argv[i + 1][0] != '-') bericht = argv[++i];
		} else {
			ordner = argv[i];
		}
	}
	if (kuerzel_pfad) kuerzel_datei_laden(kuerzel_pfad);

	lv_init();
	if (messen) {
		messen_vorbereiten(&einst);
		foto_laden("pizzateig.png", &foto_pizza);
		foto_laden("auberginen.png", &foto_auberginen);
		foto_laden("teig_kneten.png", &foto_kneten);
		int r = messen_lauf(bericht, alle_seiten);
		return r || fehler ? 1 : 0;
	}
	lv_tick_set_cb(uhr);
	lv_display_t *d = lv_display_create(BREITE, HOEHE);
	lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
	lv_display_set_buffers(d, bild_speicher, NULL, sizeof(bild_speicher), LV_DISPLAY_RENDER_MODE_DIRECT);
	lv_display_set_flush_cb(d, flush);
	oberflaeche_start(eingabe, NULL);
	foto_laden("pizzateig.png", &foto_pizza);
	foto_laden("auberginen.png", &foto_auberginen);
	foto_laden("teig_kneten.png", &foto_kneten);

	/* Ton-Protokoll im Simulator kurz prüfen (ohne echte Audio-Hardware). */
	ton_ausgabe_t sim_ton = {NULL, sim_ton_abspielen, sim_ton_stoppen, sim_ton_lautstaerke};
	ton_steuerung_t sim_ton_st;
	ton_init(&sim_ton_st, &sim_ton);
	ton_abspielen(&sim_ton_st, KLANG_PROBE);
	ton_alarm_stop(&sim_ton_st);

	alle_seiten(png_zeigen);

	return fehler ? 1 : 0;
}
