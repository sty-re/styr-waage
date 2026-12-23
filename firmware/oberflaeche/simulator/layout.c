/*
 * Prüfung der Anordnung (ctest "layout"):
 *
 *   layout [--erwartet datei] [--bericht datei.md] [--erwartet-schreiben datei]
 *
 * 1. Verschieben: Für jede Seite laufen Reihen von Zuständen (das Gewicht
 *    bekommt eine Stelle, die Einheit wechselt, ein Foto kommt spät, ein
 *    Timer startet, ein Titel ist lang ...). Benannte Elemente dürfen sich
 *    dabei nicht bewegen; wie, sagt ihr Anker (FEST, LINKS, RECHTS, MITTE).
 * 2. Zonen: Jedes sichtbare Objekt liegt ganz in einer Zone aus stil.h,
 *    auf jeder Seite und in jedem Zustand: Kopf 0..104, Inhalt 104..372,
 *    Fuß 372..448, Griff 448..480, der Füllstand 104..480; Seiten mit
 *    Tastatur: Kopf 0..104, Feld 104..176, Tastatur 176..480.
 * 3. Ziffern: In jeder Schrift sind 0 bis 9 gleich breit (Tabellenziffern).
 * 4. Drehknopf: Jedes antippbare Element ändert sein Aussehen, wenn der
 *    Knopf gedreht wird (sichtbarer Fokus). Wie der Knopf eine Seite
 *    bewegt, spiegelt drehen() in der Tabelle aus kern/ablauf.c
 *    (EINGABE_DREHEN je Seite). Eine Seite ohne drehen() darf höchstens
 *    ein antippbares Element haben: Drücken löst es aus.
 *
 * 5. Überlappen: Kein sichtbarer Text liegt auf einem anderen, auf der
 *    großen Zahl oder auf dem gefüllten Knopf, in jedem Zustand.
 *
 * 6. Tastatur: Getipptes steht wieder da, wenn eine andere Seite dazwischen
 *    kam, und der Fokus bleibt auf seiner Taste und auf seinem Treffer.
 * 7. Finger: Wechselt die Seite von selbst, während er drauf ist, zählt der
 *    Tipp trotzdem.
 *
 * Jeder Befund hat einen festen Schlüssel "Seite | Reihe | Element |
 * Prüfung". Bekannte Befunde stehen in layout-erwartet.txt; die Prüfung
 * schlägt fehl, wenn ein neuer dazukommt oder ein bekannter verschwunden
 * ist (dann aus der Liste streichen). Die Liste ist leer und soll es
 * bleiben.
 *
 * Erweitern: neue Seite oder Reihe in SEITEN eintragen, neue benannte
 * Elemente in ELEMENTE.
 */
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aufnahme.h"
#include "lvgl.h"
#include "messung.h"
#include "oberflaeche_intern.h"

/* --- Umgebung -------------------------------------------------------------- */

static uint16_t puffer[BREITE * HOEHE];
static uint32_t uhr_ms;
static uint32_t uhr(void) { return uhr_ms; }

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
	(void)a;
	(void)px;
	lv_display_flush_ready(d);
}

static eingabe_t letzter_tipp;

static void tipp(void *ctx, eingabe_t e, int wert, const char *text)
{
	(void)ctx;
	letzter_tipp = e;
	(void)wert;
	(void)text;
}

static einstellungen_t einst = {
	.helligkeit = 60,
	.schlaf_min = 3,
	.standard_einheit = EINHEIT_G,
	.ton_gesetzt = 1,
	.lautstaerke = TON_LAUTSTAERKE_STANDARD,
	.ton_rueckmeldung = 1,
	.ton_timer = 1,
};

/* Ein Foto wie vom Dekoder: 400 x 240, RGB565, ein ruhiger Verlauf. */
static uint16_t foto_px[400 * 240];
static lv_image_dsc_t foto;

static void foto_bauen(void)
{
	for (int y = 0; y < 240; y++)
		for (int x = 0; x < 400; x++) foto_px[y * 400 + x] = (uint16_t)(((x / 13) << 11) | ((y / 4) << 5) | 8);
	foto.header.magic = LV_IMAGE_HEADER_MAGIC;
	foto.header.cf = LV_COLOR_FORMAT_RGB565;
	foto.header.w = 400;
	foto.header.h = 240;
	foto.header.stride = 800;
	foto.data = (const uint8_t *)foto_px;
	foto.data_size = sizeof(foto_px);
}

/* --- Beispieldaten ------------------------------------------------------------ */

static const wlan_netz_t NETZE[] = {
	{"Zuhause", -48, false}, {"Werkstatt", -55, false}, {"Nachbar", -71, false},
	{"Wohnung 3", -80, false}, {"Gastnetz", -82, true},
};

static const entdecken_eintrag_t REZEPTE[3] = {
	{"r-01", "Pizzateig", 45, 4, "/waage/v1/bild/rezept/f-101?b=400&h=240"},
	{"r-02", "Haferbrei mit Apfel und Zimt", 15, 2, ""},
	{"r-03", "Geschmorte Auberginen mit Tomaten, Kichererbsen und Kr\xC3\xA4uterjoghurt", 55, 4,
	 "/waage/v1/bild/rezept/f-103?b=400&h=240"},
};

static const entdecken_rezept_t PIZZA = {
	.id = "r-01",
	.titel = "Pizzateig",
	.minuten = 45,
	.portionen = 4,
	.zutaten = {{"Weizenmehl Type 550", "500 g"}, {"Lauwarmes Wasser", "310 ml"}, {"Frische Hefe", "7 g"},
	            {"Meersalz", "12 g"}, {"Oliven\xC3\xB6l", "2 EL"}, {"Tomaten passiert", "400 g"}},
	.anzahl_zutaten = 6,
	.schritte = {{.text = "Mehl und Salz mischen, Hefe im Wasser aufl\xC3\xB6sen und alles 10 Minuten kneten.",
	              .minuten = 10},
	             {.text = "Den Teig teilen und 20 Minuten ruhen lassen.", .minuten = 0}},
	.anzahl_schritte = 2,
	.geladen = true,
};

static const int32_t POSTEN[3] = {300, 180, 12};
static char abdruck[ABDRUCK_TEXT];

#define LANGER_TITEL "Weizenvollkornmehl Type 1050 aus der M\xC3\xBChle am Bach"

/* --- Benannte Elemente (Felder von ansicht_t) --------------------------------- */

typedef struct {
	const char *name;
	size_t versatz;
} element_t;

#define EL(n) {#n, offsetof(ansicht_t, n)}
static const element_t ELEMENTE[] = {
	EL(zusatz),      EL(kopf_titel),  EL(kopf_rechts),  EL(kopf_timer),  EL(kopf_gewicht), EL(meldung),
	EL(akku),        EL(stumm_symbol), EL(text),        EL(bild),        EL(feld),        EL(knopf),
	EL(nebenknopf),  EL(drittknopf),  EL(viertknopf),   EL(fuenftknopf), EL(entdecken),   EL(zahnrad),
	EL(tara),        EL(gehalten),    EL(griff),        EL(fuss_links),  EL(fuss_mitte),  EL(fuss_rechts),
	EL(status_links), EL(status_rechts), EL(ring),       EL(kopf_menue),  EL(kopf_pfeil),  EL(hinweis),
};

/* Teile der Bausteine, die nicht als lv_obj_t * in ansicht stehen. */
static lv_obj_t *element(const char *name)
{
	if (strcmp(name, "zahl_gross") == 0) return ansicht.gross ? ansicht.gross->obj : NULL;
	if (strcmp(name, "einheit_gross") == 0) return ansicht.gross ? ansicht.gross->einheit : NULL;
	if (strcmp(name, "fuellung") == 0) return ansicht.fuellung ? ansicht.fuellung->obj : NULL;
	if (strncmp(name, "z_zeile", 7) == 0) return ansicht.z_zeilen[name[7] - '0'].zeile;
	if (strncmp(name, "zutat", 5) == 0) return ansicht.z_zeilen[name[5] - '0'].name;
	for (size_t i = 0; i < sizeof(ELEMENTE) / sizeof(ELEMENTE[0]); i++)
		if (strcmp(ELEMENTE[i].name, name) == 0) return *(lv_obj_t **)((char *)&ansicht + ELEMENTE[i].versatz);
	fprintf(stderr, "unbekanntes Element %s\n", name);
	exit(2);
}

/* Name eines Objekts für Befunde: benanntes Element, Zeile, sonst Art. */
static void sauber(char *aus, size_t n, const char *text)
{
	size_t k = 0;
	for (const unsigned char *p = (const unsigned char *)text; *p && k + 1 < n; p++) {
		if (*p == 0xEF && p[1] && p[2]) { /* Symbole aus dem privaten Bereich */
			p += 2;
			continue;
		}
		if (*p == '\n') continue;
		if (*p == ' ' && (k == 0 || aus[k - 1] == ' ')) continue;
		aus[k++] = (char)*p;
	}
	while (k > 0 && aus[k - 1] == ' ') k--;
	aus[k] = '\0';
}

static void beschreiben(lv_obj_t *o, char *aus, size_t n)
{
	for (size_t i = 0; i < sizeof(ELEMENTE) / sizeof(ELEMENTE[0]); i++) {
		if (*(lv_obj_t **)((char *)&ansicht + ELEMENTE[i].versatz) == o) {
			snprintf(aus, n, "%s", ELEMENTE[i].name);
			return;
		}
	}
	if (ansicht.gross && o == ansicht.gross->obj) {
		snprintf(aus, n, "zahl_gross");
		return;
	}
	if (ansicht.gross && o == ansicht.gross->einheit) {
		snprintf(aus, n, "einheit_gross");
		return;
	}
	for (int i = 0; i < ZELLEN_MAX; i++) {
		if (ansicht.z_zeilen[i].zeile && ansicht.z_zeilen[i].zeile == o) {
			snprintf(aus, n, "z_zeile%d", i);
			return;
		}
	}
	char t[48] = "";
	lv_obj_t *l = lv_obj_check_type(o, &lv_label_class) ? o : NULL;
	if (!l && lv_obj_get_child_count(o) > 0 && lv_obj_check_type(lv_obj_get_child(o, 0), &lv_label_class))
		l = lv_obj_get_child(o, 0);
	if (l) sauber(t, sizeof(t), lv_label_get_text(l));
	lv_area_t a;
	lv_obj_get_coords(o, &a);
	if (t[0]) snprintf(aus, n, "\"%s\"", t);
	else if (lv_obj_check_type(o, &lv_image_class)) snprintf(aus, n, "Bild %dx%d", (int)lv_area_get_width(&a), (int)lv_area_get_height(&a));
	else snprintf(aus, n, "Fl\xC3\xA4" "che %dx%d bei %d,%d", (int)lv_area_get_width(&a), (int)lv_area_get_height(&a),
	              (int)a.x1, (int)a.y1);
}

/* --- Tabelle: Seiten, Reihen, Elemente -------------------------------------------- */

typedef enum {
	FEST,   /* Lage und Größe bleiben */
	LINKS,  /* linke Kante und Mitte in der Höhe bleiben */
	RECHTS, /* rechte Kante und Mitte in der Höhe bleiben */
	MITTE,  /* Mitte in Breite und Höhe bleibt */
} anker_t;

typedef struct {
	const char *element;
	anker_t anker;
} halt_t;

#define REIHEN_MAX 7
#define SCHRITTE_MAX 6

typedef struct {
	const char *name;
	const char *schritte[SCHRITTE_MAX]; /* Namen der Zustände, NULL beendet */
	void (*setzen)(sicht_t *s, int i);
	halt_t halten[8];                   /* {NULL} beendet */
} reihe_t;

typedef struct {
	seite_t seite;
	bool tastatur;                      /* Zonen mit Feld und Tastatur */
	void (*grund)(sicht_t *s);
	/* Wie der Drehknopf die Seite bewegt (k Rastungen), NULL: gar nicht. */
	void (*drehen)(sicht_t *s, int k);
	int rasten;
	reihe_t reihen[REIHEN_MAX];                  /* {NULL} beendet */
} seite_pruefung_t;

static sicht_t grund_allgemein(seite_t seite)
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
	s.ssid = "Zuhause";
	s.waage_name = "K\xC3\xBC" "che";
	s.rezept_titel = "Pizzateig";
	s.akku = 80;
	s.koch_skalierung = 100;
	s.timer_dauer_ms = 5 * 60 * 1000;
	s.ziel_entwurf_g = 250;
	s.baecker_entwurf_g = 500;
	s.stueck_ref_idx = 1;
	s.gekoppelt = true;
	s.verbunden = true;
	s.abdruck = abdruck;
	return s;
}

/* Grundzustände je Seite */
/* Wiegen mit allem, was antippbar sein kann: Timer, stumm, Ziel, An Styr. */
static void g_wiegen(sicht_t *s)
{
	s->gramm = 248;
	s->timer = true;
	s->timer_lokal = true;
	s->timer_laeuft = true;
	s->timer_rest_ms = 272000;
	s->stumm = true;
	s->ziel_frei_g = 400;
	s->anbieten = true;
}
static void g_kochen_ziel(sicht_t *s)
{
	s->zutat = "Mehl";
	s->ziel_g = 500;
	s->gramm = 320;
	s->zutaten = 2;
	s->zutat_nr = 1;
}
static void g_kochen_text(sicht_t *s)
{
	s->seite_nr = 4;
	s->seiten = 9;
	s->text = "Den Teig abgedeckt eine Stunde gehen lassen.";
	s->bild_erwartet = true;
}
static void g_platten(sicht_t *s)
{
	s->platten_lernen = true;
	s->platten_schritt = 1;
	s->platten_anzahl = 1;
	s->platten_g[0] = 121;
	s->platte_ergebnis = PLATTEN_ERGEBNIS_KEINS;
	s->gramm = 477;
}
static void g_vorrat(sicht_t *s)
{
	s->vorrat_name = "Mehl Type 405";
	s->gramm = 812;
	s->bisher_g = 1000;
}
static void g_wlan(sicht_t *s)
{
	s->netze = NETZE;
	s->anzahl_netze = 5;
}
static void g_adresse(sicht_t *s) { s->eingabe = "http://192.168.1.20:8080"; }
static void g_zert_fehler(sicht_t *s) { s->zertifikat = ZERTIFIKAT_GEAENDERT; }
static void g_abgleich_gewicht(sicht_t *s)
{
	s->abgleich_g = 2000;
	s->gramm = 1942;
}
static void g_ota(sicht_t *s)
{
	s->ota_prozent = 42;
	s->ota_fassung = "1.0.1";
}
static void g_laden(sicht_t *s)
{
	s->usb = true;
	s->akku = 64;
}
static void g_ziel_stellen(sicht_t *s)
{
	s->ziel_entwurf_g = 400;
	s->ziel_frei_g = 400;
}
static void g_zuwiegen(sicht_t *s)
{
	s->zuwiegen_aktiv = true;
	s->zuwiegen_anzahl = 3;
	s->zuwiegen_posten = POSTEN;
	s->gramm = 145;
	s->zuwiegen_gesamt_g = 637;
}
static void g_timer(sicht_t *s)
{
	s->timer = true;
	s->timer_lokal = true;
	s->timer_rest_ms = 300000;
	s->timer_dauer_ms = 300000;
}
static void g_stueck(sicht_t *s)
{
	s->gramm = 125;
	s->stueck_aktiv = true;
}
static void g_baecker(sicht_t *s) { s->baecker_aktiv = true; }
static void g_werkzeuge_kochen(sicht_t *s) { s->kochen_aktiv = true; }
static void g_abgleich_leer(sicht_t *s) { s->gramm = 3; }
static void g_entdecken_liste(sicht_t *s)
{
	s->bild_erwartet = true;
	s->entdecken_eintrag = &REZEPTE[0];
	s->entdecken_index = 1;
	s->entdecken_anzahl = 8;
	s->entdecken_gesamt = 8;
}
static void g_entdecken_rezept(sicht_t *s)
{
	s->bild_erwartet = true;
	s->entdecken_rezept = &PIZZA;
	s->entdecken_schritte = PIZZA.anzahl_schritte;
}
static void g_entdecken_schritt(sicht_t *s)
{
	g_entdecken_rezept(s);
	s->entdecken_schritt = 1;
}
static void g_timer_alarm(sicht_t *s) { s->timer_alarm_name = "K\xC3\xBC" "chentimer"; }

/* Aufnehmen */
static stand_aufnahme_t auf_zwei;    /* mit zwei Schritten nebenbei */
static const aufnahme_namen_t TREFFER = {3, {"Milch", "Buttermilch", "Kokosmilch"}, "Mil"};
static void g_auf_bereit(sicht_t *s)
{
	auf_zwei = sim_mit_nebenbei(AUFNAHME_NEU, 2);
	sim_aufnahme(s, &auf_zwei, SIM_BIT(FOKUS_AUF_ZAHL) | SIM_BIT(FOKUS_AUF_A) | SIM_BIT(FOKUS_AUF_B) | SIM_OBEN);
}
static void g_auf_was(sicht_t *s)
{
	sim_aufnahme(s, &AUFNAHME_NEU, SIM_BIT(FOKUS_AUF_ZAHL) | SIM_BIT(FOKUS_AUF_A) | SIM_OBEN);
	s->auf.knopf = AUFNAHME_NEU.vorschlaege[0];
	s->gramm = 503;
}
static void g_auf_namen(sicht_t *s)
{
	sim_aufnahme(s, &AUFNAHME_NEU, 0);
	s->auf.zweck = ZWECK_WIEGEN;
	s->auf.ab = 3;
	s->auf.namen = 5;
	s->auf.zeilen = 3;
	s->auf.knopf = "Tomaten";
	s->gramm = 503;
}
static void g_auf_eingeben(sicht_t *s)
{
	sim_aufnahme(s, &AUFNAHME_NEU, 0);
	s->auf.treffer = &TREFFER;
}
static void g_auf_verb(sicht_t *s)
{
	sim_aufnahme(s, &AUFNAHME_NEU, 0);
	s->auf.knopf = "Anbraten";
}
static void g_auf_uhr(sicht_t *s)
{
	auf_zwei = sim_mit_nebenbei(AUFNAHME_NEU, 2);
	auf_zwei.allein = true;
	sim_aufnahme(s, &auf_zwei, SIM_BIT(FOKUS_AUF_TITEL) | SIM_BIT(FOKUS_AUF_A) | SIM_BIT(FOKUS_AUF_B) | SIM_OBEN);
}
static void g_auf_nachkochen(sicht_t *s)
{
	auf_zwei = sim_mit_nebenbei(AUFNAHME_NACHKOCHEN, 2);
	sim_aufnahme(s, &auf_zwei, SIM_BIT(FOKUS_AUF_TITEL) | SIM_BIT(FOKUS_AUF_A) | SIM_OBEN);
}
static void g_auf(sicht_t *s) { sim_aufnahme(s, &AUFNAHME_NEU, 0); }
static void g_auf_durchsehen(sicht_t *s) { sim_aufnahme(s, &AUFNAHME_NEU, SIM_BIT(FOKUS_AUF_A)); }
static void g_auf_verglichen(sicht_t *s) { sim_aufnahme(s, &AUFNAHME_NACHKOCHEN, 0); }
static void g_auf_frage(sicht_t *s)
{
	sim_aufnahme(s, &AUFNAHME_NEU, 0);
	s->auf.unter = AUF_VERWERFEN;
}

/* Drehknopf je Seite, wie in kern/ablauf.c */
static void d_auswahl(sicht_t *s, int k) { s->auswahl = k; }
static void d_fokus(sicht_t *s, int k) { s->fokus_knopf = k; }
static void d_tastatur(sicht_t *s, int k) { s->auswahl = k + 1; }

/* Reihen */
static const int32_t ZIFFERN[] = {9, 10, 100, 1000, -1000};
static void r_ziffern(sicht_t *s, int i) { s->gramm = ZIFFERN[i]; }
static void r_ziffern_abgleich(sicht_t *s, int i)
{
	static const int G[] = {500, 1000, 5000};
	s->abgleich_g = G[i];
}
static void r_einheit(sicht_t *s, int i)
{
	static const einheit_t E[] = {EINHEIT_G, EINHEIT_KG, EINHEIT_ML_WASSER, EINHEIT_ML_MILCH, EINHEIT_OZ};
	s->gramm = 1250;
	s->einheit = E[i];
}
static void r_verbindung(sicht_t *s, int i)
{
	s->verbunden = i != 1;
	s->anbieten = i != 1;
	s->meldung = i == 1 ? MELDUNG_STYR_ANTWORTET_NICHT : MELDUNG_KEINE;
}
static void r_status(sicht_t *s, int i)
{
	s->stumm = i >= 1;
	s->akku = i >= 2 ? 10 : 80;
	s->tara = i >= 3;
	s->halten = i >= 4;
	s->meldung = i >= 5 ? MELDUNG_ZERTIFIKAT : MELDUNG_KEINE;
}
static void r_ziel_wiegen(sicht_t *s, int i)
{
	static const int32_t G[] = {120, 396, 437};
	s->ziel_frei_g = i ? 400 : 0;
	s->gramm = G[i ? i - 1 : 0];
	s->zuwiegen_aktiv = i == 0;
	s->zuwiegen_anzahl = 2;
	s->zuwiegen_gesamt_g = 625;
}
static void r_ziel_kochen(sicht_t *s, int i)
{
	static const int32_t G[] = {320, 498, 562, -12};
	s->gramm = G[i];
}
static void r_skala(sicht_t *s, int i)
{
	s->koch_skalierung = i ? 150 : 100;
	s->zutaten = i ? 3 : 1;
	s->zutat_nr = 1;
	s->meldung = i ? MELDUNG_STYR_ANTWORTET_NICHT : MELDUNG_KEINE;
}
static void r_text_lang(sicht_t *s, int i)
{
	s->bild_erwartet = false;
	s->text = i ? "Den Teig auf der bemehlten Arbeitsfl\xC3\xA4" "che kr\xC3\xA4" "ftig durchkneten, zu einer Kugel "
	              "formen, in eine ge\xC3\xB6lte Sch\xC3\xBCssel legen und zugedeckt eine Stunde gehen lassen."
	            : "Den Teig abgedeckt eine Stunde gehen lassen.";
}
static void r_gesendet(sicht_t *s, int i) { s->angebot_gesendet = i != 0; }
static void r_bearbeiten(sicht_t *s, int i)
{
	s->auswahl = i ? 1 : 0;
	s->wert_aendern = i == 2;
}
static void r_platten(sicht_t *s, int i)
{
	static const int E[] = {PLATTEN_ERGEBNIS_KEINS, PLATTEN_ERGEBNIS_KEINS, PLATTE_NEU, PLATTE_ZU_NAH};
	s->platten_schritt = i ? 1 : 0;
	s->platten_anzahl = i >= 2 ? 3 : 1;
	s->platten_g[1] = 477;
	s->platten_g[2] = 1130;
	s->platte_ergebnis = E[i];
}
static void r_timer_wiegen(sicht_t *s, int i)
{
	s->meldung = MELDUNG_STYR_ANTWORTET_NICHT;
	s->timer = i >= 1;
	s->timer_laeuft = i >= 1;
	s->timer_rest_ms = i == 2 ? 600000 : 272000;
}
static void r_timer(sicht_t *s, int i)
{
	s->timer = i >= 1;
	s->timer_laeuft = i >= 1;
	s->timer_rest_ms = 532000;
}
static void r_titel_zutat(sicht_t *s, int i) { s->zutat = i ? LANGER_TITEL : "Mehl"; }
static void r_titel_rezept(sicht_t *s, int i) { s->rezept_titel = i ? LANGER_TITEL : "Pizzateig"; }
static void r_titel_vorrat(sicht_t *s, int i) { s->vorrat_name = i ? LANGER_TITEL : "Mehl Type 405"; }
static void r_foto(sicht_t *s, int i)
{
	s->bild = true;
	s->bild_erwartet = true;
	oberflaeche_bild(i ? &foto : NULL);
}
static void r_foto_titel(sicht_t *s, int i)
{
	r_foto(s, 1);
	s->entdecken_eintrag = &REZEPTE[i ? 2 : 0];
}
static void r_gewicht_kopf(sicht_t *s, int i)
{
	static const int32_t G[] = {0, 9, 248, 1250, -1000};
	s->gramm = G[i];
}
static void r_offline(sicht_t *s, int i)
{
	s->verbunden = i == 0;
	s->entdecken_cache = i == 1;
}
static void r_prozent(sicht_t *s, int i)
{
	static const uint8_t P[] = {10, 60, 100};
	einst.helligkeit = P[i];
	s->wert_aendern = true;
}
static void r_lautstaerke(sicht_t *s, int i)
{
	static const uint8_t P[] = {0, 5, 50, 100};
	einst.lautstaerke = P[i];
	s->wert_aendern = true;
}
static void r_werkzeuge(sicht_t *s, int i)
{
	s->ziel_frei_g = i ? 400 : 0;
	s->zuwiegen_aktiv = i;
	s->zuwiegen_anzahl = 3;
	s->timer = i;
	s->timer_lokal = i;
	s->timer_rest_ms = 272000;
	s->baecker_aktiv = i;
	s->baecker_basis_g = 500;
	s->stueck_aktiv = i;
	s->stueck_anzahl = 30;
	s->halten = i;
	s->einheit = i ? EINHEIT_ML_MILCH : EINHEIT_G;
}
static void r_entwurf(sicht_t *s, int i)
{
	static const int32_t G[] = {10, 100, 1000, 5000};
	s->ziel_entwurf_g = G[i];
	s->baecker_entwurf_g = G[i] < 50 ? 50 : G[i];
}
static void r_ziel_gesetzt(sicht_t *s, int i) { s->ziel_frei_g = i ? 400 : 0; }
static void r_posten(sicht_t *s, int i)
{
	s->zuwiegen_anzahl = i ? 3 : 0;
	s->gramm = i == 2 ? 0 : 145;
}
static void r_timer_seite(sicht_t *s, int i)
{
	s->timer_laeuft = i == 1;
	s->timer_abgelaufen = i == 2;
	s->timer_rest_ms = i == 2 ? 0 : 272000;
}
static void r_minuten(sicht_t *s, int i)
{
	static const int32_t MS[] = {9000, 59000, 599000, 600000, 5940000};
	s->timer_rest_ms = MS[i];
	s->timer_dauer_ms = 5940000;
}
static void r_referenz(sicht_t *s, int i) { s->stueck_ref_idx = i; }
static void r_stueck_status(sicht_t *s, int i)
{
	s->gramm = i == 1 ? 125 : 0;
	s->fehler = i == 2 ? "Erst die St\xC3\xBC" "cke auflegen" : "";
}
static void r_kuerzel(sicht_t *s, int i)
{
	s->auswahl = i == 2 ? 1 : i ? 8 : 0;
	s->wert_aendern = i == 2;
}
static void r_netze(sicht_t *s, int i)
{
	s->anzahl_netze = i ? 5 : 0;
	s->suche_laeuft = i == 0;
}
static void r_meldung_eingabe(sicht_t *s, int i)
{
	s->fehler = i == 1 ? "Der Code hat zehn Zeichen" : "";
	s->beschaeftigt = i == 2;
}
static void r_abgleich_fehler(sicht_t *s, int i) { s->fehler = i ? "Platte unruhig" : ""; }
static void r_prozent_ota(sicht_t *s, int i)
{
	static const int P[] = {0, 9, 42, 100};
	s->ota_prozent = P[i];
}
static void r_laden(sicht_t *s, int i)
{
	s->voll = i == 1;
	s->ladepause = i == 2;
	s->akku = i == 3 ? -1 : 64;
}
static void r_liste_modus(sicht_t *s, int i)
{
	s->gekoppelt = i != 0;
	s->entdecken_offline = i == 1;
	s->entdecken_laedt = i == 2;
	s->entdecken_leer = i == 3;
	if (i < 4) s->entdecken_eintrag = NULL;
}
static void r_stumm_alarm(sicht_t *s, int i)
{
	s->stumm = i == 1;
	s->timer_alarm_name = i == 2 ? LANGER_TITEL : "K\xC3\xBC" "chentimer";
}
static void r_schritt(sicht_t *s, int i)
{
	r_foto(s, 1);
	s->entdecken_schritt = i ? 2 : 1;
}

/* Aufnehmen. Der Titel mit Umlauten, die längste Einheit, der längste
 * Hinweis von Styr. */
#define LANGER_HINWEIS "Was davon ins Rezept soll, wird am Telefon gew\xC3\xA4hlt."
static void r_hinweis(sicht_t *s, int i)
{
	s->hinweis = i == 1 ? "Styr antwortet nicht" : i == 2 ? LANGER_HINWEIS : "";
}
static void r_auf_titel(sicht_t *s, int i)
{
	if (i) strcpy(auf_zwei.titel, LANGER_TITEL);
	s->auf.a = &auf_zwei;
}
static void r_auf_zeit(sicht_t *s, int i)
{
	static const int32_t MS[] = {0, 59000, 599000, 754000, 3725000, 36125000};
	s->auf.gelaufen_ms = MS[i];
	s->auf.nebenbei_ms[0] = s->auf.nebenbei_ms[1] = MS[i];
}
static void r_auf_ziel(sicht_t *s, int i)
{
	auf_zwei.dauer_ms = i ? 600000 : 0;
	s->auf.gelaufen_ms = i == 2 ? 684000 : 372000;
}
static void r_auf_verb_lang(sicht_t *s, int i)
{
	strcpy(auf_zwei.schritt.verb, i ? "Zugedeckt auf kleiner Flamme schmoren" : "K\xC3\xB6" "cheln");
	strcpy(auf_zwei.nebenbei[0].verb, i ? "Im K\xC3\xBChlschrank ziehen lassen" : "Ruhen");
	s->auf.a = &auf_zwei;
}
static void r_auf_knopf(sicht_t *s, int i)
{
	auf_zwei = AUFNAHME_NEU;
	if (i) {
		strcpy(auf_zwei.vorschlaege[1], LANGER_TITEL);
		strcpy(auf_zwei.vorschlaege[2], LANGER_TITEL);
	}
	s->auf.a = &auf_zwei;
	s->auf.knopf = i ? LANGER_TITEL : "Mehl";
	s->auf.wartet = i == 2;
}
static void r_auf_namen(sicht_t *s, int i)
{
	/* erste Seite, zweite Seite, rechts, ohne weitere Vorschläge */
	static const int WAHL[] = {0, 4, 6, 0};
	s->auswahl = WAHL[i];
	if (i == 3) {
		s->auf.namen = 0;
		s->auf.ab = 8;
	}
}
static void r_auf_treffer(sicht_t *s, int i)
{
	static const aufnahme_namen_t T[3] = {
		{0, {""}, "Zimt"},
		{3, {LANGER_TITEL, "Vollmilch", "Milch"}, "Weizenvollkornmilchmehl"},
		{2, {"\xC3\x84pfel", "Apfelmus"}, ""},
	};
	s->auf.treffer = &T[i];
}
static void r_auf_verben(sicht_t *s, int i)
{
	static const int WAHL[] = {0, 7, 11, 12};
	auf_zwei = AUFNAHME_NEU;
	strcpy(auf_zwei.zutaten[0].name, LANGER_TITEL);
	s->auf.a = &auf_zwei;
	s->auf.zuletzt = &auf_zwei.zutaten[0];
	s->auswahl = WAHL[i];
	s->auf.knopf = i == 1 ? "Abschmecken" : "Anbraten";
}
static void r_auf_menge(sicht_t *s, int i)
{
	static const float M[] = {-1, 0.5f, 503, 1250, 9999, 12.25f};
	static const char *const E[] = {"EL", "St\xC3\xBC" "ck", "g", "Packung", "Prise", "Scheiben"};
	s->auf.menge = M[i];
	s->auf.einheit = E[i];
	s->auf.zutat = i == 3 ? LANGER_TITEL : "Mehl";
	s->auf.zutat_neu = i == 0;
}
static void r_auf_minuten(sicht_t *s, int i)
{
	static const int M[] = {1, 45, 120, 2880};
	s->auf.minuten = M[i];
}
static void r_auf_liste(sicht_t *s, int i)
{
	static const int WAHL[] = {0, 3, 4, 5};
	auf_zwei = AUFNAHME_NEU;
	strcpy(auf_zwei.zutaten[1].name, LANGER_TITEL);
	strcpy(auf_zwei.schritt.verb, "Zugedeckt auf kleiner Flamme schmoren");
	s->auf.a = &auf_zwei;
	s->auswahl = WAHL[i];
}
static void r_auf_durchsehen(sicht_t *s, int i)
{
	auf_zwei = AUFNAHME_NEU;
	strcpy(auf_zwei.titel, i ? LANGER_TITEL " mit Hackfleisch und Zwiebeln" : "Tomaten");
	s->auf.a = &auf_zwei;
}
static void r_auf_frage(sicht_t *s, int i)
{
	auf_zwei = AUFNAHME_NEU;
	if (i) strcpy(auf_zwei.titel, LANGER_TITEL " mit Hackfleisch");
	s->auf.a = &auf_zwei;
	s->auf.unter = i == 2 ? AUF_FERTIG : i == 3 ? AUF_LOESCHEN : AUF_VERWERFEN;
	s->auf.frage = "Zugedeckt auf kleiner Flamme schmoren";
}

#define ZIFFERN_NAMEN {"9 g", "10 g", "100 g", "1000 g", "-1000 g"}
/* Die große Zahl ist ein fester Kasten, die Einerstelle steht an seiner
 * rechten Kante (bausteine.c). */
#define GROSS_HALT {"zahl_gross", FEST}, {"einheit_gross", FEST}

#define WERT_HALT {"knopf", FEST}, {"nebenknopf", FEST}, {"fuss_links", FEST}, {"fuss_mitte", FEST}
#define HINWEIS_REIHE(el) {"Hinweis", {"keiner", "kurz", "lang"}, r_hinweis, {{"knopf", FEST}, {el, FEST}}}
#define AUF_FUSS {"nebenknopf", FEST}, {"drittknopf", FEST}, {"viertknopf", FEST}, {"knopf", FEST}
#define ENTDECKEN_FUSS {"nebenknopf", FEST}, {"drittknopf", FEST}, {"zusatz", FEST}, {"viertknopf", FEST}, {"knopf", FEST}

static const seite_pruefung_t SEITEN[] = {
	{SEITE_WIEGEN, false, g_wiegen, d_fokus, FOKUS_WIEGEN_ANZAHL, {
		HINWEIS_REIHE("zahl_gross"),
		{"Ziffern", ZIFFERN_NAMEN, r_ziffern, {GROSS_HALT, {"entdecken", FEST}, {"fuss_links", FEST}, {"fuss_mitte", FEST}}},
		{"Einheit", {"g", "kg", "ml Wasser", "ml Milch", "oz"}, r_einheit, {GROSS_HALT, {"fuss_links", FEST}}},
		{"Verbindung", {"verbunden", "getrennt", "wieder verbunden"}, r_verbindung,
		 {GROSS_HALT, {"entdecken", FEST}, {"fuss_rechts", FEST}, {"meldung", FEST}}},
		{"Statussymbole", {"keins", "stumm", "Akku", "Tara", "gehalten", "Zertifikat"}, r_status,
		 {GROSS_HALT, {"stumm_symbol", FEST}, {"akku", FEST}, {"tara", FEST}, {"gehalten", FEST}, {"meldung", FEST}}},
		{"Timer", {"Meldung", "Timer 4:32", "Timer 10:00"}, r_timer_wiegen,
		 {GROSS_HALT, {"meldung", FEST}, {"kopf_timer", FEST}, {"zahnrad", FEST}}},
		{"Ziel", {"Zuwiegen", "noch", "getroffen", "zu viel"}, r_ziel_wiegen,
		 {GROSS_HALT, {"fuss_links", FEST}, {"fuss_mitte", FEST}, {"fuss_rechts", FEST}, {"fuellung", FEST}}},
	}},
	{SEITE_KOCHEN_ZIEL, false, g_kochen_ziel, d_fokus, FOKUS_KOCHEN_ZAHL + 1, {
		HINWEIS_REIHE("zahl_gross"),
		{"Ziffern", ZIFFERN_NAMEN, r_ziffern, {GROSS_HALT, {"kopf_rechts", FEST}, {"knopf", FEST}}},
		{"Timer", {"ohne", "l\xC3\xA4uft"}, r_timer,
		 {{"kopf_titel", FEST}, {"kopf_rechts", FEST}, {"kopf_timer", FEST}, {"drittknopf", FEST}, GROSS_HALT}},
		{"Langer Titel", {"kurz", "lang"}, r_titel_zutat, {{"kopf_titel", FEST}, {"kopf_rechts", FEST}, GROSS_HALT}},
		{"Ziel", {"noch", "getroffen", "zu viel", "negativ"}, r_ziel_kochen,
		 {{"kopf_rechts", FEST}, {"fuellung", FEST}, GROSS_HALT}},
		{"Skalierung", {"1 Zutat", "1,5x, 3 Zutaten, Meldung"}, r_skala,
		 {{"status_rechts", FEST}, {"zusatz", FEST}, {"meldung", FEST}, {"kopf_titel", FEST}, GROSS_HALT}},
	}},
	{SEITE_KOCHEN_TEXT, false, g_kochen_text, d_fokus, 3, {
		HINWEIS_REIHE("text"),
		{"Foto", {"fehlt", "kommt"}, r_foto, {{"kopf_titel", FEST}, {"text", FEST}, {"knopf", FEST}, {"nebenknopf", FEST}}},
		{"Timer", {"ohne", "l\xC3\xA4uft"}, r_timer, {{"kopf_titel", FEST}, {"kopf_rechts", FEST}, {"text", FEST}}},
		{"Langer Titel", {"kurz", "lang"}, r_titel_rezept, {{"kopf_titel", FEST}, {"kopf_rechts", FEST}}},
		{"Langer Text", {"kurz", "lang"}, r_text_lang, {{"text", FEST}, {"knopf", FEST}, {"drittknopf", FEST}}},
	}},
	{SEITE_VORRAT, false, g_vorrat, d_fokus, 2, {
		HINWEIS_REIHE("zahl_gross"),
		{"Ziffern", ZIFFERN_NAMEN, r_ziffern, {GROSS_HALT, {"knopf", FEST}, {"kopf_rechts", FEST}, {"fuellung", FEST}}},
		{"Gesendet", {"nein", "ja"}, r_gesendet, {GROSS_HALT, {"knopf", FEST}, {"fuss_rechts", FEST}}},
		{"Langer Titel", {"kurz", "lang"}, r_titel_vorrat, {{"kopf_titel", FEST}, {"kopf_rechts", FEST}}},
	}},
	{SEITE_ZU_SCHWER, false, NULL, NULL, 0, {{NULL}}},
	{SEITE_EINSTELLUNGEN, false, NULL, d_auswahl, 10, {
		{"Wert", {"10 %", "60 %", "100 %"}, r_prozent, {{"z_zeile0", FEST}, {"knopf", FEST}, {"kopf_titel", FEST}}},
		{"Bearbeiten", {"Zeile 1", "Zeile 2", "Wert \xC3\xA4ndern"}, r_bearbeiten,
		 {{"z_zeile0", FEST}, {"z_zeile1", FEST}, {"knopf", FEST}}},
	}},
	{SEITE_EINSTELLUNGEN, false, g_platten, d_fokus, 2, {
		{"Platten", {"abnehmen", "auflegen", "gelernt", "zu nah"}, r_platten,
		 {{"kopf_titel", FEST}, {"kopf_rechts", FEST}, {"meldung", FEST}, {"knopf", FEST}, {"fuss_links", FEST}, GROSS_HALT}},
		{"Ziffern", ZIFFERN_NAMEN, r_ziffern, {GROSS_HALT, {"knopf", FEST}}},
	}},
	{SEITE_WLAN, false, g_wlan, d_auswahl, 7, {
		{"Netze", {"Suche", "f\xC3\xBCnf Netze"}, r_netze,
		 {{"z_zeile0", FEST}, {"kopf_titel", FEST}, {"nebenknopf", FEST}, {"fuss_rechts", FEST}}},
	}},
	{SEITE_KENNWORT, true, NULL, d_tastatur, 46, {
		{"Meldung", {"keine", "Fehler", "besch\xC3\xA4" "ftigt"}, r_meldung_eingabe,
		 {{"kopf_titel", FEST}, {"meldung", FEST}, {"feld", FEST}}},
	}},
	{SEITE_VERBINDEN, false, NULL, NULL, 0, {{NULL}}},
	{SEITE_ADRESSE, true, g_adresse, d_tastatur, 42, {
		{"Meldung", {"keine", "Fehler", "besch\xC3\xA4" "ftigt"}, r_meldung_eingabe,
		 {{"kopf_titel", FEST}, {"meldung", FEST}, {"feld", FEST}}},
	}},
	{SEITE_KOPPELCODE, true, NULL, d_tastatur, 33, {
		{"Meldung", {"keine", "Fehler", "besch\xC3\xA4" "ftigt"}, r_meldung_eingabe,
		 {{"kopf_titel", FEST}, {"meldung", FEST}, {"feld", FEST}}},
	}},
	{SEITE_GEKOPPELT, false, NULL, NULL, 0, {{NULL}}},
	{SEITE_ZERTIFIKAT, false, NULL, d_fokus, 2, {{NULL}}},
	{SEITE_ZERTIFIKAT_FEHLER, false, g_zert_fehler, d_fokus, 2, {{NULL}}},
	{SEITE_ABGLEICH_LEER, false, g_abgleich_leer, d_fokus, 2, {
		{"Ziffern", ZIFFERN_NAMEN, r_ziffern, {GROSS_HALT, {"knopf", FEST}, {"kopf_rechts", FEST}}},
		{"Fehler", {"keiner", "unruhig"}, r_abgleich_fehler, {GROSS_HALT, {"status_links", FEST}, {"knopf", FEST}}},
	}},
	{SEITE_ABGLEICH_GEWICHT, false, g_abgleich_gewicht, d_fokus, 4, {
		{"Ziffern", {"500 g", "1000 g", "5000 g"}, r_ziffern_abgleich, {GROSS_HALT, WERT_HALT}},
		{"Fehler", {"keiner", "unruhig"}, r_abgleich_fehler, {GROSS_HALT, {"status_links", FEST}, {"knopf", FEST}}},
	}},
	{SEITE_ABGLEICH_FERTIG, false, NULL, NULL, 0, {{NULL}}},
	{SEITE_AKTUALISIEREN, false, g_ota, NULL, 0, {
		{"Ziffern", {"0 %", "9 %", "42 %", "100 %"}, r_prozent_ota, {GROSS_HALT, {"kopf_rechts", FEST}, {"fuellung", FEST}}},
	}},
	{SEITE_LADEN, false, g_laden, NULL, 0, {
		{"Zustand", {"l\xC3\xA4" "dt", "voll", "Ladepause", "unbekannt"}, r_laden,
		 {GROSS_HALT, {"kopf_titel", FEST}, {"status_links", FEST}, {"fuellung", FEST}}},
	}},
	{SEITE_AKKU_LEER, false, NULL, NULL, 0, {{NULL}}},
	{SEITE_WERKZEUGE, false, NULL, d_auswahl, 10, {
		HINWEIS_REIHE("fuss_links"),
		{"Werte", {"alles aus", "alles an"}, r_werkzeuge,
		 {{"z_zeile0", FEST}, {"z_zeile3", FEST}, {"z_zeile7", FEST}, {"knopf", FEST}, {"kopf_titel", FEST}}},
	}},
	{SEITE_WERKZEUGE, false, g_werkzeuge_kochen, d_auswahl, 11, {
		{"Werte", {"alles aus", "alles an"}, r_werkzeuge, {{"fuss_links", FEST}, {"fuss_mitte", FEST}, {"knopf", FEST}}},
	}},
	{SEITE_ZIEL_STELLEN, false, g_ziel_stellen, d_fokus, 4, {
		{"Ziffern", {"10 g", "100 g", "1000 g", "5000 g"}, r_entwurf, {GROSS_HALT, WERT_HALT}},
		{"Ziel gesetzt", {"nein", "ja"}, r_ziel_gesetzt, {GROSS_HALT, WERT_HALT, {"kopf_titel", FEST}}},
	}},
	{SEITE_ZUWIEGEN, false, g_zuwiegen, d_fokus, 3, {
		{"Ziffern", ZIFFERN_NAMEN, r_ziffern, {GROSS_HALT, {"kopf_rechts", FEST}, {"knopf", FEST}, {"status_links", FEST}}},
		{"Posten", {"keiner", "drei", "drei, leer"}, r_posten,
		 {GROSS_HALT, {"knopf", FEST}, {"nebenknopf", FEST}, {"drittknopf", FEST}}},
	}},
	{SEITE_TIMER, false, g_timer, d_fokus, 4, {
		{"Ziffern", {"0:09", "0:59", "9:59", "10:00", "99:00"}, r_minuten, {{"zahl_gross", FEST}, {"ring", FEST}, WERT_HALT}},
		{"Zustand", {"steht", "l\xC3\xA4uft", "abgelaufen"}, r_timer_seite,
		 {{"zahl_gross", FEST}, {"ring", FEST}, {"knopf", FEST}, {"nebenknopf", FEST}, {"drittknopf", FEST}}},
	}},
	{SEITE_STUECK, false, g_stueck, d_fokus, 4, {
		{"Referenz", {"5", "10", "20", "50"}, r_referenz, {GROSS_HALT, WERT_HALT}},
		{"Status", {"leer", "aufgelegt", "Fehler"}, r_stueck_status, {GROSS_HALT, {"status_links", FEST}, {"knopf", FEST}}},
	}},
	{SEITE_BAECKER, false, g_baecker, d_fokus, 4, {
		{"Ziffern", {"50 g", "100 g", "1000 g", "5000 g"}, r_entwurf, {GROSS_HALT, WERT_HALT, {"drittknopf", FEST}}},
	}},
	{SEITE_KUERZEL, false, NULL, d_auswahl, 10, {
		{"Bearbeiten", {"Zeile 1", "Standard", "Wert \xC3\xA4ndern"}, r_kuerzel,
		 {{"z_zeile0", FEST}, {"z_zeile1", FEST}, {"knopf", FEST}, {"kopf_titel", FEST}}},
	}},
	{SEITE_ENTDECKEN_LISTE, false, g_entdecken_liste, d_fokus, 2, {
		{"Foto", {"fehlt", "kommt"}, r_foto, {{"kopf_titel", FEST}, {"text", FEST}, {"status_links", FEST}, ENTDECKEN_FUSS}},
		{"Langer Titel", {"kurz", "lang"}, r_foto_titel, {{"text", FEST}, {"status_links", FEST}, {"knopf", FEST}}},
		{"Gewicht im Kopf", ZIFFERN_NAMEN, r_gewicht_kopf,
		 {{"kopf_titel", FEST}, {"meldung", FEST}, {"kopf_gewicht", FEST}}},
		{"Verbindung", {"verbunden", "getrennt"}, r_offline, {{"kopf_titel", FEST}, {"meldung", FEST}, {"kopf_gewicht", FEST}}},
		{"Zustand", {"nicht gekoppelt", "offline", "l\xC3\xA4" "dt", "leer"}, r_liste_modus,
		 {{"kopf_titel", FEST}, {"nebenknopf", FEST}}},
	}},
	{SEITE_ENTDECKEN_REZEPT, false, g_entdecken_rezept, d_fokus, 4, {
		HINWEIS_REIHE("viertknopf"),
		{"Foto", {"fehlt", "kommt"}, r_foto, {{"kopf_titel", FEST}, {"knopf", FEST}, {"nebenknopf", FEST}, {"zutat0", FEST}}},
		{"Gewicht im Kopf", ZIFFERN_NAMEN, r_gewicht_kopf, {{"kopf_titel", FEST}, {"meldung", FEST}, {"kopf_gewicht", FEST}}},
	}},
	{SEITE_ENTDECKEN_SCHRITT, false, g_entdecken_schritt, d_fokus, 3, {
		{"Foto", {"fehlt", "kommt"}, r_foto, {{"kopf_titel", FEST}, {"text", FEST}, ENTDECKEN_FUSS}},
		{"Gewicht im Kopf", ZIFFERN_NAMEN, r_gewicht_kopf,
		 {{"kopf_titel", FEST}, {"meldung", FEST}, {"kopf_gewicht", FEST}}},
		{"Schritt mit Timer", {"mit Minuten", "ohne"}, r_schritt, {{"kopf_titel", FEST}, {"meldung", FEST}, ENTDECKEN_FUSS}},
	}},
	{SEITE_KOCHEN_BEENDEN, false, NULL, d_fokus, 2, {
		{"Langer Titel", {"kurz", "lang"}, r_titel_rezept, {{"text", FEST}, {"knopf", FEST}, {"nebenknopf", FEST}}},
	}},
	{SEITE_TON, false, NULL, d_auswahl, 5, {
		{"Wert", {"0 %", "5 %", "50 %", "100 %"}, r_lautstaerke, {{"z_zeile0", FEST}, {"knopf", FEST}}},
	}},
	{SEITE_TIMER_ALARM, false, g_timer_alarm, NULL, 0, {
		{"Stumm", {"laut", "stumm", "langer Name"}, r_stumm_alarm,
		 {{"kopf_titel", FEST}, {"stumm_symbol", FEST}, GROSS_HALT, {"knopf", FEST}}},
	}},
	{SEITE_AUFNAHME_BEREIT, false, g_auf_bereit, d_fokus, FOKUS_AUF_ANZAHL, {
		{"Ziffern", ZIFFERN_NAMEN, r_ziffern, {GROSS_HALT, {"kopf_menue", FEST}, AUF_FUSS}},
		{"Langer Titel", {"kurz", "lang"}, r_auf_titel, {{"kopf_titel", FEST}, {"kopf_menue", FEST}, GROSS_HALT}},
		{"Zeit nebenbei", {"0:00", "0:59", "9:59", "12:34", "1:02:05", "10:02:05"}, r_auf_zeit,
		 {{"fuss_links", FEST}, {"fuss_rechts", FEST}, GROSS_HALT}},
		{"Langes Verb", {"kurz", "lang"}, r_auf_verb_lang, {{"fuss_links", FEST}, {"fuss_rechts", FEST}, GROSS_HALT}},
		HINWEIS_REIHE("fuss_links"),
	}},
	{SEITE_AUFNAHME_WAS, false, g_auf_was, d_fokus, FOKUS_AUF_ANZAHL, {
		{"Ziffern", ZIFFERN_NAMEN, r_ziffern, {GROSS_HALT, {"kopf_menue", FEST}, AUF_FUSS}},
		{"Namen", {"kurz", "lang", "gesendet"}, r_auf_knopf,
		 {GROSS_HALT, {"knopf", RECHTS}, {"fuss_links", FEST}, {"fuss_rechts", FEST}, {"nebenknopf", FEST}, {"drittknopf", FEST}}},
		HINWEIS_REIHE("drittknopf"),
	}},
	{SEITE_AUFNAHME_NAMEN, false, g_auf_namen, d_auswahl, 9, {
		{"Auswahl", {"erste Seite", "zweite Seite", "rechts", "keine Namen"}, r_auf_namen,
		 {{"z_zeile0", FEST}, {"z_zeile3", FEST}, {"z_zeile5", FEST}, {"knopf", FEST}, {"kopf_rechts", FEST}}},
		{"Ziffern", ZIFFERN_NAMEN, r_ziffern, {{"kopf_titel", FEST}, {"kopf_rechts", FEST}, {"z_zeile0", FEST}}},
		{"Namen", {"kurz", "lang", "gesendet"}, r_auf_knopf, {{"knopf", RECHTS}, {"nebenknopf", FEST}}},
		HINWEIS_REIHE("z_zeile0"),
	}},
	{SEITE_AUFNAHME_EINGEBEN, true, g_auf_eingeben, d_tastatur, 50, {
		{"Treffer", {"nur eigener", "lang", "Umlaute"}, r_auf_treffer, {{"feld", FEST}}},
		{"Hinweis", {"keiner", "kurz", "lang"}, r_hinweis, {{"feld", FEST}}},
	}},
	{SEITE_AUFNAHME_VERB, false, g_auf_verb, d_auswahl, 15, {
		{"Auswahl", {"erste Seite", "zweite Seite", "Eingeben", "R\xC3\xBC" "ckg\xC3\xA4ngig"}, r_auf_verben,
		 {{"z_zeile0", FEST}, {"z_zeile5", FEST}, {"kopf_menue", FEST}, AUF_FUSS}},
		HINWEIS_REIHE("z_zeile0"),
	}},
	{SEITE_AUFNAHME_UHR, false, g_auf_uhr, d_fokus, FOKUS_AUF_ANZAHL, {
		{"Zeit", {"0:00", "0:59", "9:59", "12:34", "1:02:05", "10:02:05"}, r_auf_zeit,
		 {{"zahl_gross", FEST}, {"kopf_titel", FEST}, {"kopf_menue", FEST}, AUF_FUSS}},
		{"Langes Verb", {"kurz", "lang"}, r_auf_verb_lang,
		 {{"kopf_titel", FEST}, {"kopf_menue", FEST}, {"fuss_links", FEST}, {"zahl_gross", FEST}}},
		HINWEIS_REIHE("zahl_gross"),
	}},
	{SEITE_AUFNAHME_UHR, false, g_auf_nachkochen, d_fokus, FOKUS_AUF_ANZAHL, {
		{"Zeit", {"0:00", "0:59", "9:59", "12:34", "1:02:05", "10:02:05"}, r_auf_zeit,
		 {{"zahl_gross", FEST}, {"text", FEST}, {"fuss_links", FEST}, AUF_FUSS}},
		{"Ziel", {"ohne", "darunter", "dar\xC3\xBC" "ber"}, r_auf_ziel,
		 {{"zahl_gross", FEST}, {"text", FEST}, {"kopf_menue", FEST}, {"fuellung", FEST}}},
	}},
	{SEITE_AUFNAHME_ZUTAT, false, g_auf, d_fokus, FOKUS_ZUTAT_KNOPF + 1, {
		{"Menge", {"ohne", "0,5 St\xC3\xBC" "ck", "503 g", "1250 Packung", "9999 Prise", "12,25 Scheiben"}, r_auf_menge,
		 {{"zahl_gross", FEST}, {"zusatz", FEST}, {"status_links", FEST}, {"status_rechts", FEST}, AUF_FUSS}},
		HINWEIS_REIHE("zusatz"),
	}},
	{SEITE_AUFNAHME_ZEIT, false, g_auf, d_fokus, 4, {
		{"Ziffern", {"1", "45", "120", "2880"}, r_auf_minuten,
		 {{"zahl_gross", FEST}, {"zusatz", FEST}, {"status_links", FEST}, {"status_rechts", FEST}, {"knopf", FEST}, {"nebenknopf", FEST}}},
		HINWEIS_REIHE("zusatz"),
	}},
	{SEITE_AUFNAHME_LISTE, false, g_auf, d_auswahl, 6, {
		{"Auswahl", {"oben", "unten", "Zur\xC3\xBC" "ck", "L\xC3\xB6schen"}, r_auf_liste,
		 {{"z_zeile0", FEST}, {"z_zeile2", FEST}, {"nebenknopf", FEST}, {"drittknopf", FEST}}},
	}},
	{SEITE_AUFNAHME_DURCHSEHEN, false, g_auf_durchsehen, d_fokus, FOKUS_AUF_ANZAHL, {
		{"Name", {"kurz", "lang"}, r_auf_durchsehen,
		 {{"text", FEST}, {"kopf_menue", FEST}, AUF_FUSS}},
		HINWEIS_REIHE("text"),
	}},
	{SEITE_AUFNAHME_VERGLICHEN, false, g_auf_verglichen, d_fokus, FOKUS_AUF_ANZAHL, {HINWEIS_REIHE("text")}},
	{SEITE_AUFNAHME_MENUE, false, g_auf, d_auswahl, 4, {{NULL}}},
	{SEITE_AUFNAHME_FRAGE, false, g_auf_frage, d_fokus, 2, {
		{"Frage", {"verwerfen", "langer Titel", "Schritt fertig", "Schritt l\xC3\xB6schen"}, r_auf_frage,
		 {{"kopf_titel", FEST}, {"text", FEST}, {"knopf", RECHTS}, {"nebenknopf", FEST}}},
	}},
};

/* --- Befunde ------------------------------------------------------------------ */

#define BEFUNDE_MAX 512

typedef struct {
	char schluessel[192];
	char detail[192];
} befund_t;

static befund_t befunde[BEFUNDE_MAX];
static int befunde_n;

static void befund(const char *detail, const char *fmt, ...)
{
	char k[192];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(k, sizeof(k), fmt, ap);
	va_end(ap);
	for (int i = 0; i < befunde_n; i++)
		if (strcmp(befunde[i].schluessel, k) == 0) return;
	if (befunde_n == BEFUNDE_MAX) return;
	snprintf(befunde[befunde_n].schluessel, sizeof(befunde[0].schluessel), "%s", k);
	snprintf(befunde[befunde_n].detail, sizeof(befunde[0].detail), "%s", detail ? detail : "");
	befunde_n++;
}

/* --- Seite zeigen ------------------------------------------------------------- */

static sicht_t grund_fuer(const seite_pruefung_t *p)
{
	sicht_t s = grund_allgemein(p->seite);
	if (p->grund) p->grund(&s);
	return s;
}

static void zeigen(const sicht_t *s)
{
	oberflaeche_zeigen(s);
	oberflaeche_zeigen(s);
	lv_obj_update_layout(lv_screen_active());
}

static void neu_anfangen(void)
{
	einst.helligkeit = 60;
	einst.lautstaerke = TON_LAUTSTAERKE_STANDARD;
	oberflaeche_bild(NULL);
	oberflaeche_start(tipp, NULL);
}

static bool versteckt(lv_obj_t *o)
{
	for (; o; o = lv_obj_get_parent(o))
		if (lv_obj_is_hidden(o)) return true;
	return false;
}

/* --- 1. Verschieben ------------------------------------------------------------ */

static const char *const ANKER_NAMEN[] = {"fest", "links", "rechts", "mitte"};

static bool bewegt(anker_t a, const lv_area_t *r, const lv_area_t *n)
{
	int32_t ry = (r->y1 + r->y2) / 2, ny = (n->y1 + n->y2) / 2;
	int32_t rx = (r->x1 + r->x2) / 2, nx = (n->x1 + n->x2) / 2;
	switch (a) {
	case FEST: return r->x1 != n->x1 || r->y1 != n->y1 || r->x2 != n->x2 || r->y2 != n->y2;
	case LINKS: return r->x1 != n->x1 || abs(ry - ny) > 1;
	case RECHTS: return r->x2 != n->x2 || abs(ry - ny) > 1;
	case MITTE: return abs(rx - nx) > 1 || abs(ry - ny) > 1;
	}
	return false;
}

/* --- 2. Zonen ---------------------------------------------------------------- */

typedef struct {
	const char *name;
	int32_t y1, y2;
} zone_t;

static const zone_t ZONEN_SEITE[] = {
	{"Kopf", 0, Z_KOPF_H},
	{"Inhalt", Z_INHALT_Y, Z_INHALT_Y + Z_INHALT_H},
	{"Fu\xC3\x9F", Z_FUSS_Y, Z_FUSS_Y + Z_FUSS_H},
	{"Griff", Z_GRIFF_Y, HOEHE},
};
static const zone_t ZONEN_TASTATUR[] = {
	{"Kopf", 0, Z_KOPF_H},
	{"Feld", Z_FELD_Y, Z_FELD_Y + Z_FELD_H},
	{"Tastatur", Z_TASTATUR_Y, HOEHE},
};
static const zone_t *ZONEN = ZONEN_SEITE;
static size_t ZONEN_N = 4;

static void zonen_waehlen(const seite_pruefung_t *p)
{
	ZONEN = p->tastatur ? ZONEN_TASTATUR : ZONEN_SEITE;
	ZONEN_N = p->tastatur ? 3 : 4;
}

static bool zeichnet(lv_obj_t *o)
{
	if (lv_obj_check_type(o, &lv_label_class)) return lv_label_get_text(o)[0] != '\0';
	if (lv_obj_check_type(o, &lv_image_class) || lv_obj_check_type(o, &lv_buttonmatrix_class)) return true;
	if (lv_obj_get_style_bg_opa(o, LV_PART_MAIN) > LV_OPA_TRANSP) return true;
	return lv_obj_get_style_border_width(o, LV_PART_MAIN) > 0 && lv_obj_get_style_border_opa(o, LV_PART_MAIN) > 0;
}

static void zonen_objekt(lv_obj_t *o, const char *seite, const char *zustand)
{
	if (lv_obj_is_hidden(o)) return;
	if (zeichnet(o)) {
		lv_area_t a;
		lv_obj_get_coords(o, &a);
		bool drin = false;
		for (size_t z = 0; z < ZONEN_N; z++)
			if (a.y1 >= ZONEN[z].y1 && a.y2 <= ZONEN[z].y2) drin = true;
		if (a.x1 < 0 || a.x2 >= BREITE) drin = false;
		if (!drin) {
			char name[96], wo[64] = "", was[80], detail[192];
			int beruehrt = 0;
			beschreiben(o, name, sizeof(name));
			for (size_t z = 0; z < ZONEN_N; z++) {
				if (a.y1 <= ZONEN[z].y2 && a.y2 >= ZONEN[z].y1) {
					size_t l = strlen(wo);
					snprintf(wo + l, sizeof(wo) - l, "%s%s", l ? " und " : "", ZONEN[z].name);
					beruehrt++;
				}
			}
			if (a.x1 < 0 || a.x2 >= BREITE) snprintf(was, sizeof(was), "ragt seitlich aus dem Schirm");
			else if (beruehrt == 0) snprintf(was, sizeof(was), "liegt zwischen den Zonen");
			else if (beruehrt == 1) snprintf(was, sizeof(was), "ragt aus %s", wo);
			else snprintf(was, sizeof(was), "liegt \xC3\xBC" "ber %s", wo);
			snprintf(detail, sizeof(detail), "%s: y %d bis %d, x %d bis %d", zustand, (int)a.y1, (int)a.y2, (int)a.x1,
			         (int)a.x2);
			befund(detail, "%s | Zonen | %s | %s", seite, name, was);
			/* Was in einem zu großen Objekt liegt, zählt nicht noch einmal. */
			return;
		}
	}
	uint32_t n = lv_obj_get_child_count(o);
	for (uint32_t i = 0; i < n; i++) zonen_objekt(lv_obj_get_child(o, (int32_t)i), seite, zustand);
}

static void zonen_pruefen(const char *seite, const char *zustand)
{
	lv_obj_t *scr = lv_screen_active();
	/* Der Füllstand zeichnet selbst: er liegt ganz in 104..480. */
	if (ansicht.fuellung) {
		lv_area_t a;
		lv_obj_get_coords(ansicht.fuellung->obj, &a);
		if (a.y1 != Z_FUELL_Y || a.y2 != HOEHE - 1 || a.x1 != 0 || a.x2 != BREITE - 1)
			befund(zustand, "%s | Zonen | fuellung | nicht 0,104 bis 800,480", seite);
	}
	uint32_t n = lv_obj_get_child_count(scr);
	for (uint32_t i = 0; i < n; i++) zonen_objekt(lv_obj_get_child(scr, (int32_t)i), seite, zustand);
}

/* --- 5. Überlappen ------------------------------------------------------------ */

#define FLECKEN_MAX 96

typedef struct {
	lv_area_t a;
	lv_obj_t *o;
	bool knopf;
} fleck_t;

/* Die Fläche, die ein Label wirklich mit Schrift füllt: so breit wie der
 * Text, von der Oberkante der Großbuchstaben bis unter die Grundlinie. */
static bool schrift_flaeche(lv_obj_t *l, lv_area_t *a)
{
	const char *t = lv_label_get_text(l);
	if (!t[0]) return false;
	const lv_font_t *f = lv_obj_get_style_text_font(l, 0);
	lv_obj_get_coords(l, a);
	int32_t breite = lv_area_get_width(a), hoehe = lv_area_get_height(a);
	int32_t oben = lv_obj_get_style_pad_top(l, 0), zeile = f->line_height + lv_obj_get_style_text_line_space(l, 0);
	lv_point_t p;
	lv_text_get_size(&p, t, f, 0, lv_obj_get_style_text_line_space(l, 0), breite, LV_TEXT_FLAG_NONE);
	int32_t zeilen = (p.y + zeile - 1) / zeile, platz = (hoehe - oben + zeile - 1) / zeile;
	if (zeilen > platz) zeilen = platz;
	if (zeilen < 1) zeilen = 1;
	int32_t b = p.x < breite ? p.x : breite;
	lv_text_align_t r = lv_obj_get_style_text_align(l, 0);
	if (r == LV_TEXT_ALIGN_RIGHT) a->x1 = a->x2 - b + 1;
	else if (r == LV_TEXT_ALIGN_CENTER) a->x1 += (breite - b) / 2;
	a->x2 = a->x1 + b - 1;
	int32_t ueber = f->line_height - f->base_line;
	a->y1 += oben;
	a->y2 = a->y1 + (zeilen - 1) * zeile + ueber + f->base_line / 3;
	a->y1 += ueber * 3 / 20;
	return true;
}

static void flecken_sammeln(lv_obj_t *o, fleck_t *f, int *n)
{
	if (lv_obj_is_hidden(o) || *n == FLECKEN_MAX || lv_obj_check_type(o, &lv_textarea_class)) return;
	fleck_t *x = &f[*n];
	x->o = o;
	/* Minus und Plus sind Flächen: Auf ihnen steht auch keine Zahl. */
	x->knopf = o == ansicht.knopf || (!lv_obj_check_type(o, &lv_label_class) && (o == ansicht.status_links || o == ansicht.status_rechts));
	if (x->knopf) {
		lv_obj_get_coords(o, &x->a);
		(*n)++;
	} else if (ansicht.gross && o == ansicht.gross->obj && ansicht.gross->text[0]) {
		/* Die Ziffern: 0,705 em hoch, rechtsbündig. */
		bool klein = ansicht.gross->schrift == &styr_zahl_184;
		lv_obj_get_coords(o, &x->a);
		int32_t b = textbreite(ansicht.gross->text, ansicht.gross->schrift);
		if (ansicht.gross->mittig) x->a.x2 -= (lv_area_get_width(&x->a) - b) / 2;
		x->a.x1 = x->a.x2 - b + 1;
		x->a.y2 = ansicht.gross->basis;
		x->a.y1 = x->a.y2 - (klein ? 130 : 178);
		(*n)++;
	} else if (lv_obj_check_type(o, &lv_label_class) && schrift_flaeche(o, &x->a)) {
		(*n)++;
	}
	uint32_t k = lv_obj_get_child_count(o);
	for (uint32_t i = 0; i < k; i++) flecken_sammeln(lv_obj_get_child(o, (int32_t)i), f, n);
}

static void ueberlappen_pruefen(const char *seite, const char *zustand)
{
	static fleck_t f[FLECKEN_MAX];
	int n = 0;
	flecken_sammeln(lv_screen_active(), f, &n);
	for (int i = 0; i < n; i++) {
		for (int k = i + 1; k < n; k++) {
			if ((f[i].knopf && lv_obj_get_parent(f[k].o) == f[i].o) || (f[k].knopf && lv_obj_get_parent(f[i].o) == f[k].o)) continue;
			if (f[i].a.x1 > f[k].a.x2 || f[k].a.x1 > f[i].a.x2 || f[i].a.y1 > f[k].a.y2 || f[k].a.y1 > f[i].a.y2) continue;
			char a[96], b[96], detail[192];
			beschreiben(f[i].o, a, sizeof(a));
			beschreiben(f[k].o, b, sizeof(b));
			snprintf(detail, sizeof(detail), "%s: %d,%d bis %d,%d und %d,%d bis %d,%d", zustand, (int)f[i].a.x1, (int)f[i].a.y1,
			         (int)f[i].a.x2, (int)f[i].a.y2, (int)f[k].a.x1, (int)f[k].a.y1, (int)f[k].a.x2, (int)f[k].a.y2);
			befund(detail, "%s | \xC3\x9C" "berlappen | %s | auf %s", seite, a, b);
		}
	}
}

/* --- 1. Verschieben, Ablauf einer Reihe --------------------------------------- */

static void reihe_pruefen(const seite_pruefung_t *p, const reihe_t *r)
{
	const char *seite = messung_seite_name(p->seite);
	sicht_t basis = grund_fuer(p);
	neu_anfangen();
	zonen_waehlen(p);
	lv_area_t ref[8];
	int ref_schritt[8];
	for (int h = 0; h < 8; h++) ref_schritt[h] = -1;
	for (int i = 0; i < SCHRITTE_MAX && r->schritte[i]; i++) {
		sicht_t s = basis;
		r->setzen(&s, i);
		zeigen(&s);
		char zustand[96];
		snprintf(zustand, sizeof(zustand), "%s: %s", r->name, r->schritte[i]);
		zonen_pruefen(seite, zustand);
		ueberlappen_pruefen(seite, zustand);
		for (int h = 0; h < 8 && r->halten[h].element; h++) {
			lv_obj_t *o = element(r->halten[h].element);
			if (!o || versteckt(o)) continue;
			lv_area_t a;
			lv_obj_get_coords(o, &a);
			if (ref_schritt[h] < 0) {
				ref[h] = a;
				ref_schritt[h] = i;
				continue;
			}
			if (bewegt(r->halten[h].anker, &ref[h], &a)) {
				char detail[192];
				snprintf(detail, sizeof(detail), "\"%s\" %d,%d bis %d,%d, bei \"%s\" %d,%d bis %d,%d",
				         r->schritte[ref_schritt[h]], (int)ref[h].x1, (int)ref[h].y1, (int)ref[h].x2, (int)ref[h].y2,
				         r->schritte[i], (int)a.x1, (int)a.y1, (int)a.x2, (int)a.y2);
				befund(detail, "%s | %s | %s | verschoben (%s)", seite, r->name, r->halten[h].element,
				       ANKER_NAMEN[r->halten[h].anker]);
			}
		}
	}
}

/* --- 3. Ziffern ---------------------------------------------------------------- */

static void ziffern_pruefen(void)
{
	static const struct {
		const char *name;
		const lv_font_t *f;
	} SCHRIFTEN[] = {
		{"styr_zahl_252", &styr_zahl_252}, {"styr_zahl_184", &styr_zahl_184}, {"styr_titel_56", &styr_titel_56},
		{"styr_zeile_44", &styr_zeile_44}, {"styr_zeile_44_fett", &styr_zeile_44_fett},
		{"styr_text_36", &styr_text_36},   {"styr_aktion_34", &styr_aktion_34},
	};
	for (size_t i = 0; i < sizeof(SCHRIFTEN) / sizeof(SCHRIFTEN[0]); i++) {
		char detail[192] = "";
		size_t l = 0;
		uint16_t min = UINT16_MAX, max = 0;
		for (uint32_t z = '0'; z <= '9'; z++) {
			uint16_t b = lv_font_get_glyph_width(SCHRIFTEN[i].f, z, 0);
			if (b < min) min = b;
			if (b > max) max = b;
			l += (size_t)snprintf(detail + l, sizeof(detail) - l, "%s%c:%u", l ? " " : "", (char)z, (unsigned)b);
		}
		printf("Ziffern %s: %s\n", SCHRIFTEN[i].name, detail);
		if (min != max) befund(detail, "Schrift %s | Ziffern | 0 bis 9 | ungleich breit", SCHRIFTEN[i].name);
	}
	/* Das Minus vor negativen Zahlen sollte so breit sein wie eine Ziffer,
	 * sonst springt die Zahl beim Wechsel über null. */
	static const struct {
		const char *name;
		const lv_font_t *f;
	} ZAHLEN[] = {{"styr_zahl_252", &styr_zahl_252}, {"styr_zahl_184", &styr_zahl_184}};
	for (size_t i = 0; i < sizeof(ZAHLEN) / sizeof(ZAHLEN[0]); i++) {
		uint16_t minus = lv_font_get_glyph_width(ZAHLEN[i].f, 0x2212, 0);
		uint16_t null = lv_font_get_glyph_width(ZAHLEN[i].f, '0', 0);
		printf("Minus %s: %u, Ziffer %u\n", ZAHLEN[i].name, (unsigned)minus, (unsigned)null);
		if (minus != null) befund(NULL, "Schrift %s | Ziffern | Minus | anders breit als eine Ziffer", ZAHLEN[i].name);
	}
}

/* --- 4. Drehknopf ---------------------------------------------------------------- */

static uint32_t pruefsumme(const lv_area_t *a)
{
	uint32_t h = 2166136261u;
	for (int32_t y = a->y1 < 0 ? 0 : a->y1; y <= a->y2 && y < HOEHE; y++)
		for (int32_t x = a->x1 < 0 ? 0 : a->x1; x <= a->x2 && x < BREITE; x++) h = (h ^ puffer[y * BREITE + x]) * 16777619u;
	return h;
}

static void rendern(void)
{
	lv_obj_invalidate(lv_screen_active());
	lv_refr_now(NULL);
}

#define BEDIEN_MAX 64

typedef struct {
	lv_obj_t *o;
	lv_area_t a;
	char name[96];
	uint32_t erste;
	bool aendert;
} bedien_t;

static void bedien_sammeln(lv_obj_t *o, bedien_t *b, int *n)
{
	if (lv_obj_is_hidden(o)) return;
	if (lv_obj_is_clickable(o) && lv_obj_get_event_count(o) > 0 && *n < BEDIEN_MAX) {
		lv_area_t a;
		lv_obj_get_coords(o, &a);
		if (lv_area_get_width(&a) > 0 && lv_area_get_height(&a) > 0) {
			b[*n].o = o;
			b[*n].a = a;
			beschreiben(o, b[*n].name, sizeof(b[*n].name));
			(*n)++;
		}
	}
	uint32_t k = lv_obj_get_child_count(o);
	for (uint32_t i = 0; i < k; i++) bedien_sammeln(lv_obj_get_child(o, (int32_t)i), b, n);
}

static void drehknopf_pruefen(const seite_pruefung_t *p)
{
	const char *seite = messung_seite_name(p->seite);
	sicht_t basis = grund_fuer(p);
	neu_anfangen();
	zonen_waehlen(p);
	zeigen(&basis);
	zonen_pruefen(seite, "Grundzustand");

	static bedien_t b[BEDIEN_MAX];
	memset(b, 0, sizeof(b));
	int n = 0;
	lv_obj_t *scr = lv_screen_active();
	uint32_t k = lv_obj_get_child_count(scr);
	for (uint32_t i = 0; i < k; i++) bedien_sammeln(lv_obj_get_child(scr, (int32_t)i), b, &n);
	for (int r = 0; r < (p->drehen ? p->rasten : 1); r++) {
		sicht_t s = basis;
		if (p->drehen) p->drehen(&s, r);
		zeigen(&s);
		char zustand[32];
		snprintf(zustand, sizeof(zustand), "Drehen %d", r);
		ueberlappen_pruefen(seite, zustand);
		rendern();
		for (int i = 0; i < n; i++) {
			uint32_t h = pruefsumme(&b[i].a);
			if (r == 0) b[i].erste = h;
			else if (h != b[i].erste) b[i].aendert = true;
		}
	}
	/* Ohne Drehen: ein Element, das Drücken auslöst, oder keins. */
	if (!p->drehen && n <= 1) return;
	for (int i = 0; i < n; i++) {
		if (b[i].aendert) continue;
		char detail[192];
		snprintf(detail, sizeof(detail), "%s, %d,%d bis %d,%d", p->drehen ? "kein sichtbarer Fokus" : "Drehen setzt hier keinen Fokus",
		         (int)b[i].a.x1, (int)b[i].a.y1, (int)b[i].a.x2, (int)b[i].a.y2);
		befund(detail, "%s | Drehknopf | %s | nicht erreichbar", seite, b[i].name);
	}
}

/* --- 6. Tastatur --------------------------------------------------------------- */

static bool gestrichen(lv_obj_t *aktion)
{
	/* Den Fokus trägt der Strich unter dem Text (z_aktion). */
	lv_obj_t *strich = lv_obj_get_child(aktion, 1);
	return strich && !lv_obj_is_hidden(aktion) && !lv_obj_is_hidden(strich) && lv_obj_get_style_opa(strich, 0) > LV_OPA_TRANSP &&
	       lv_obj_get_style_bg_opa(strich, 0) > LV_OPA_TRANSP;
}

static lv_obj_t *tasten_suchen(lv_obj_t *o)
{
	if (lv_obj_check_type(o, &lv_buttonmatrix_class)) return o;
	for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
		lv_obj_t *t = tasten_suchen(lv_obj_get_child(o, (int32_t)i));
		if (t) return t;
	}
	return NULL;
}

static void taste_druecken(const char *taste)
{
	lv_obj_t *k = tasten_suchen(lv_screen_active());
	for (uint32_t i = 0;; i++) {
		const char *t = lv_buttonmatrix_get_button_text(k, i);
		if (!t) return;
		if (strcmp(t, taste) != 0) continue;
		lv_buttonmatrix_set_selected_button(k, i);
		lv_obj_send_event(k, LV_EVENT_VALUE_CHANGED, NULL);
		return;
	}
}

static bool feld_ist(const char *text) { return strcmp(lv_textarea_get_text(ansicht.feld), text) == 0; }

/* Timer und Überlast unterbrechen das Tippen, jede andere Seite beendet es. */
static void unterbrechen_pruefen(seite_t welche, const char *text)
{
	const char *seite = messung_seite_name(welche);
	sicht_t s = grund_allgemein(welche), alarm = grund_allgemein(SEITE_TIMER_ALARM), last = grund_allgemein(SEITE_ZU_SCHWER),
	        wiegen = grund_allgemein(SEITE_WIEGEN), verbinden = grund_allgemein(SEITE_VERBINDEN);
	if (welche == SEITE_AUFNAHME_EINGEBEN) g_auf_eingeben(&s);
	neu_anfangen();
	zeigen(&wiegen);
	zeigen(&s);
	char anfang[64];
	snprintf(anfang, sizeof(anfang), "%s", lv_textarea_get_text(ansicht.feld));
	lv_textarea_set_text(ansicht.feld, text);
	zeigen(&alarm);
	zeigen(&last);
	zeigen(&s);
	if (!feld_ist(text)) befund(NULL, "%s | Tastatur | feld | Getipptes ist weg", seite);
	if (welche == SEITE_KENNWORT && strpbrk(lv_label_get_text(lv_textarea_get_label(ansicht.feld)), text))
		befund(NULL, "%s | Tastatur | feld | Kennwort steht nach der Unterbrechung lesbar da", seite);
	/* Verlassen: Es fängt wieder an wie beim ersten Mal. */
	zeigen(&wiegen);
	zeigen(&s);
	if (!feld_ist(anfang)) befund(NULL, "%s | Tastatur | feld | Getipptes bleibt nach dem Verlassen", seite);
	/* Abgebrochen, und der Timer kommt, bevor die Seite wechselt */
	lv_textarea_set_text(ansicht.feld, text);
	taste_druecken(LV_SYMBOL_CLOSE);
	zeigen(&alarm);
	zeigen(&s);
	if (!feld_ist(anfang)) befund(NULL, "%s | Tastatur | feld | Getipptes bleibt nach Abbrechen", seite);
	if (welche != SEITE_KENNWORT) return;
	lv_textarea_set_text(ansicht.feld, text);
	taste_druecken(LV_SYMBOL_OK);
	zeigen(&alarm);
	zeigen(&verbinden);
	zeigen(&s);
	if (!feld_ist("")) befund(NULL, "%s | Tastatur | feld | Kennwort bleibt nach dem Verbinden", seite);
}

static void tastatur_pruefen(void)
{
	unterbrechen_pruefen(SEITE_AUFNAHME_EINGEBEN, "Milchre");
	unterbrechen_pruefen(SEITE_KENNWORT, "Gheim#7");
	unterbrechen_pruefen(SEITE_KOPPELCODE, "ABCDE-FG");
	unterbrechen_pruefen(SEITE_ADRESSE, "https://styr.lan");
	static const aufnahme_namen_t KEINE = {0};
	static const aufnahme_namen_t NEU = {3, {"Kokosmilch", "Milch", "Buttermilch"}, "Milc"};
	const char *seite = messung_seite_name(SEITE_AUFNAHME_EINGEBEN);
	sicht_t s = grund_allgemein(SEITE_AUFNAHME_EINGEBEN);
	g_auf_eingeben(&s);

	/* Drei Rasten nach links, ohne Treffer. Dann kommen welche. */
	s.auf.treffer = &KEINE;
	neu_anfangen();
	zeigen(&s);
	s.auswahl = -3;
	zeigen(&s);
	uint32_t taste = lv_buttonmatrix_get_selected_button(tasten_suchen(lv_screen_active()));
	s.auf.treffer = &TREFFER;
	zeigen(&s);
	if (taste == LV_BUTTONMATRIX_BUTTON_NONE || taste != lv_buttonmatrix_get_selected_button(tasten_suchen(lv_screen_active())))
		befund(NULL, "%s | Tastatur | Taste | Fokus springt, wenn Treffer kommen", seite);

	/* Vier Elemente weiter steht der Fokus auf Buttermilch. */
	s.auswahl += 4;
	zeigen(&s);
	bool da = gestrichen(ansicht.drittknopf);
	s.auf.treffer = &NEU;
	zeigen(&s);
	if (!da || !gestrichen(ansicht.viertknopf))
		befund(da ? "vorher richtig" : "schon vorher falsch", "%s | Tastatur | Treffer | Fokus bleibt nicht auf dem Namen", seite);
}

/* --- 7. Finger ----------------------------------------------------------------- */

static lv_point_t finger;
static bool finger_unten;

static void finger_lesen(lv_indev_t *i, lv_indev_data_t *d)
{
	(void)i;
	d->point = finger;
	d->state = finger_unten ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void finger_pruefen(void)
{
	lv_indev_t *i = lv_indev_create();
	lv_indev_set_type(i, LV_INDEV_TYPE_POINTER);
	lv_indev_set_mode(i, LV_INDEV_MODE_EVENT);
	lv_indev_set_read_cb(i, finger_lesen);
	sicht_t s = grund_allgemein(SEITE_AUFNAHME_BEREIT), neu = grund_allgemein(SEITE_AUFNAHME_WAS);
	g_auf_bereit(&s);
	g_auf_was(&neu);
	neu.eben = true;
	neu_anfangen();
	zeigen(&s);
	lv_area_t a;
	lv_obj_get_coords(ansicht.drittknopf, &a);
	finger = (lv_point_t){(a.x1 + a.x2) / 2, (a.y1 + a.y2) / 2};
	finger_unten = true;
	letzter_tipp = EINGABE_BERUEHRT;
	uhr_ms += 50;
	lv_indev_read(i);
	oberflaeche_zeigen(&neu);
	uhr_ms += 50;
	finger_unten = false;
	lv_indev_read(i);
	if (letzter_tipp == EINGABE_BERUEHRT)
		befund(NULL, "%s | Finger | drittknopf | Tipp geht verloren, wenn die Seite wechselt", messung_seite_name(s.seite));
	oberflaeche_zeigen(&neu);
	if (ansicht.seite != SEITE_AUFNAHME_WAS)
		befund(NULL, "%s | Finger | Seite | wechselt nach dem Loslassen nicht", messung_seite_name(neu.seite));
	/* Bleibt er liegen, wartet sie nicht ewig. */
	finger_unten = true;
	uhr_ms += 50;
	lv_indev_read(i);
	s.eben = false;
	oberflaeche_zeigen(&s);
	if (ansicht.seite != SEITE_AUFNAHME_BEREIT)
		befund(NULL, "%s | Finger | Seite | wartet auf einen Finger, der liegen bleibt", messung_seite_name(s.seite));
	lv_indev_delete(i);
}

/* --- Ergebnis ------------------------------------------------------------------ */

#define ERWARTET_MAX 512
static char erwartet[ERWARTET_MAX][192];
static int erwartet_n;

static void erwartet_lesen(const char *pfad)
{
	FILE *f = fopen(pfad, "rb");
	if (!f) {
		fprintf(stderr, "kann %s nicht lesen\n", pfad);
		exit(2);
	}
	char z[256];
	while (fgets(z, sizeof(z), f) && erwartet_n < ERWARTET_MAX) {
		size_t l = strlen(z);
		while (l && (z[l - 1] == '\n' || z[l - 1] == '\r' || z[l - 1] == ' ')) z[--l] = '\0';
		if (!l || z[0] == '#') continue;
		snprintf(erwartet[erwartet_n++], sizeof(erwartet[0]), "%s", z);
	}
	fclose(f);
}

static bool ist_erwartet(const char *k)
{
	for (int i = 0; i < erwartet_n; i++)
		if (strcmp(erwartet[i], k) == 0) return true;
	return false;
}

static bool gefunden(const char *k)
{
	for (int i = 0; i < befunde_n; i++)
		if (strcmp(befunde[i].schluessel, k) == 0) return true;
	return false;
}

int main(int argc, char **argv)
{
	const char *erwartet_pfad = NULL, *bericht = NULL, *schreiben = NULL;
	for (int i = 1; i + 1 < argc; i += 2) {
		if (strcmp(argv[i], "--erwartet") == 0) erwartet_pfad = argv[i + 1];
		else if (strcmp(argv[i], "--bericht") == 0) bericht = argv[i + 1];
		else if (strcmp(argv[i], "--erwartet-schreiben") == 0) schreiben = argv[i + 1];
	}
	setvbuf(stdout, NULL, _IONBF, 0);
	kuerzel_standard(einst.kuerzel);
	einst.kuerzel_gesetzt = 1;
	static const uint8_t ABDRUCK[ABDRUCK_LAENGE] = {
		0x3f, 0x2a, 0x9c, 0x11, 0x07, 0xbe, 0xd4, 0xe0, 0x5b, 0x88, 0x61, 0xc3, 0xfa, 0x02, 0x4d, 0x97,
		0x19, 0xe6, 0x70, 0xab, 0x33, 0xc8, 0x5e, 0x04, 0x8d, 0x21, 0xb7, 0x6f, 0x92, 0x0c, 0xe5, 0x4a,
	};
	abdruck_text(ABDRUCK, abdruck, sizeof(abdruck));
	foto_bauen();

	lv_init();
	lv_tick_set_cb(uhr);
	lv_display_t *d = lv_display_create(BREITE, HOEHE);
	lv_display_set_color_format(d, LV_COLOR_FORMAT_RGB565);
	lv_display_set_buffers(d, puffer, NULL, sizeof(puffer), LV_DISPLAY_RENDER_MODE_DIRECT);
	lv_display_set_flush_cb(d, flush);
	oberflaeche_start(tipp, NULL);

	ziffern_pruefen();
	tastatur_pruefen();
	finger_pruefen();
	for (size_t i = 0; i < sizeof(SEITEN) / sizeof(SEITEN[0]); i++) {
		drehknopf_pruefen(&SEITEN[i]);
		for (int r = 0; r < REIHEN_MAX && SEITEN[i].reihen[r].name; r++) reihe_pruefen(&SEITEN[i], &SEITEN[i].reihen[r]);
	}

	if (erwartet_pfad) erwartet_lesen(erwartet_pfad);
	int verboten = 0;
	for (int i = 0; i < erwartet_n; i++) {
		printf("UMGESTELLT, darf nicht in %s stehen: %s\n", erwartet_pfad, erwartet[i]);
		verboten++;
	}
	int neu = 0, weg = 0;
	for (int i = 0; i < befunde_n; i++) {
		if (ist_erwartet(befunde[i].schluessel)) continue;
		neu++;
		printf("NEU: %s\n     %s\n", befunde[i].schluessel, befunde[i].detail);
	}
	if (erwartet_pfad) {
		for (int i = 0; i < erwartet_n; i++) {
			if (gefunden(erwartet[i])) continue;
			weg++;
			printf("BEHOBEN, aus %s streichen: %s\n", erwartet_pfad, erwartet[i]);
		}
	}
	printf("%d Befunde, davon %d bekannt, %d neu, %d bekannte behoben\n", befunde_n, befunde_n - neu, neu, weg);

	if (schreiben) {
		FILE *f = fopen(schreiben, "wb");
		if (f) {
			fprintf(f, "# Bekannte Befunde der Layout-Pr\xC3\xBC" "fung (simulator/layout.c), einer je Zeile.\n"
			           "# Die Neugestaltung soll diese Liste leeren. Erzeugen mit\n"
			           "#   layout --erwartet-schreiben layout-erwartet.txt\n");
			for (int i = 0; i < befunde_n; i++) fprintf(f, "%s\n", befunde[i].schluessel);
			fclose(f);
		}
	}
	if (bericht) {
		FILE *f = fopen(bericht, "wb");
		if (f) {
			fprintf(f, "| Seite | Reihe | Element | Befund | Einzelheiten |\n|---|---|---|---|---|\n");
			for (int i = 0; i < befunde_n; i++) fprintf(f, "| %s | %s |\n", befunde[i].schluessel, befunde[i].detail);
			fclose(f);
		}
	}
	return neu || weg || verboten ? 1 : 0;
}
