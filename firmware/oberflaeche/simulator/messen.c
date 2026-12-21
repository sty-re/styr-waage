#include "messen.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <time.h>
#endif

#include "knopf.h"
#include "lvgl.h"
#include "messung.h"

/* Takte wie auf dem Gerät (main/geraet.c, main/bildschirm.c,
 * sdkconfig.defaults). */
#define BILD_MS 15      /* CONFIG_LV_DEF_REFR_PERIOD */
#define MESS_MS 25      /* CS1237 mit 40 Messungen je Sekunde */
#define BEDIENUNG_MS 5  /* Drehgeber in bedienung(), Tipps sofort */
#define TOUCH_MS 10     /* Aufgabe "beruehrung" liest den Touch */
#define UI_MIN_MS 5     /* bildschirm_aufgabe(): Wartezeit 5 bis 15 ms */
#define UI_MAX_MS 15
#define STREIFEN 48     /* Zeilen je Renderpuffer, main/bildschirm.c */

/* Gespielte Zelle: die 8-kg-Zelle aus kern/waage.h, Rauschen wie in den
 * Tests des Kerns (0,17 g Standardabweichung, mehr als geschätzt). */
#define NULL_ROH 100000
#define FAKTOR WAAGE_FAKTOR_NENN
#define RAUSCHEN_G 0.17

/* Schätzung für das Gerät, keine Messung: Rendern und Mischen in
 * internem RAM, danach Kopie in den Bildspeicher im PSRAM. */
#define GERAET_MPX_S_LANGSAM 15.0
#define GERAET_MPX_S_SCHNELL 30.0
#define GERAET_KOPIE_MS_VOLL 6.0 /* 800 x 480 x 2 Byte in den PSRAM */

#define VERSUCHE 24

/* --- Uhren ------------------------------------------------------------------- */

static uint32_t sim_ms;

static uint32_t sim_uhr(void)
{
	return sim_ms;
}

uint64_t messen_uhr_us(void)
{
#ifdef _WIN32
	static LARGE_INTEGER f;
	LARGE_INTEGER t;
	if (!f.QuadPart) QueryPerformanceFrequency(&f);
	QueryPerformanceCounter(&t);
	return (uint64_t)(t.QuadPart / f.QuadPart) * 1000000u + (uint64_t)(t.QuadPart % f.QuadPart) * 1000000u / (uint64_t)f.QuadPart;
#else
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint64_t)t.tv_sec * 1000000u + (uint64_t)t.tv_nsec / 1000u;
#endif
}

static bool vorbei(uint32_t jetzt, uint32_t ab)
{
	return (int32_t)(jetzt - ab) >= 0;
}

/* --- Anzeige und Zeiger wie auf dem Gerät ------------------------------------- */

static uint16_t streifen[2][BREITE * STREIFEN];
static uint16_t bildspeicher[BREITE * HOEHE];
static lv_display_t *anzeige;
static lv_indev_t *zeiger;
static bool zeiger_unten;
static lv_point_t zeiger_punkt;
/* Was die Aufgabe "beruehrung" zuletzt gelesen hat; LVGL liest nur das. */
static bool touch_unten;
static lv_point_t touch_punkt;
/* bildschirm_anstossen(): die Anzeige wacht auf und zeichnet sofort. */
static bool anstoss;
static const einstellungen_t *einst_vorlage;

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px)
{
	/* Wie esp_lcd_panel_draw_bitmap() beim RGB-Panel: Streifen in den
	 * Bildspeicher kopieren. */
	int32_t b = lv_area_get_width(a);
	const uint16_t *q = (const uint16_t *)px;
	for (int32_t y = a->y1; y <= a->y2; y++, q += b) memcpy(&bildspeicher[y * BREITE + a->x1], q, (size_t)b * 2);
	lv_display_flush_ready(d);
}

static void zeiger_lesen(lv_indev_t *i, lv_indev_data_t *d)
{
	(void)i;
	d->point = touch_punkt;
	d->state = touch_unten ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

/* Die Aufgabe "beruehrung" (main/bildschirm.c): liest den Finger und stößt
 * die Anzeige an, wenn er sich geändert hat. */
static bool touch_lesen(void)
{
	bool neu = touch_unten != zeiger_unten ||
	           (zeiger_unten && (touch_punkt.x != zeiger_punkt.x || touch_punkt.y != zeiger_punkt.y));
	touch_unten = zeiger_unten;
	touch_punkt = zeiger_punkt;
	return neu;
}

void messen_vorbereiten(const einstellungen_t *einst)
{
	einst_vorlage = einst;
	lv_tick_set_cb(sim_uhr);
	anzeige = lv_display_create(BREITE, HOEHE);
	lv_display_set_color_format(anzeige, LV_COLOR_FORMAT_RGB565);
	lv_display_set_buffers(anzeige, streifen[0], streifen[1], sizeof(streifen[0]), LV_DISPLAY_RENDER_MODE_PARTIAL);
	lv_display_set_flush_cb(anzeige, flush);
	lv_timer_set_period(lv_display_get_refr_timer(anzeige), BILD_MS);
	zeiger = lv_indev_create();
	lv_indev_set_type(zeiger, LV_INDEV_TYPE_POINTER);
	lv_indev_set_read_cb(zeiger, zeiger_lesen);
	lv_timer_set_period(lv_indev_get_read_timer(zeiger), BILD_MS);
	messung_start(anzeige, messen_uhr_us);
}

/* Ein Durchlauf von bildschirm_aufgabe(): zeigen, dann LVGL. */
static uint32_t ui_durchlauf(const sicht_t *s)
{
	messung_zeigen_start();
	oberflaeche_zeigen(s);
	messung_zeigen_ende();
	if (anstoss) {
		anstoss = false;
		lv_timer_ready(lv_indev_get_read_timer(zeiger));
		lv_timer_ready(lv_display_get_refr_timer(anzeige));
	}
	uint32_t w = lv_timer_handler();
	if (w < UI_MIN_MS) w = UI_MIN_MS;
	if (w > UI_MAX_MS) w = UI_MAX_MS;
	return w;
}

static void tipp_leer(void *ctx, eingabe_t e, int wert, const char *text)
{
	(void)ctx;
	(void)e;
	(void)wert;
	(void)text;
}

/* --- Teil 1: Seiten ------------------------------------------------------------ */

enum { ART_WECHSEL, ART_RUHE, ART_GEWICHT, ARTEN };
static const char *const ART_NAMEN[ARTEN] = {"Wechsel", "Ruhe", "Gewicht"};
static char abschnitt_namen[SEITE_ANZAHL][ARTEN][48];
static bool gesehen[SEITE_ANZAHL];

/* Stände, die ohne Änderung neu zeichnen. */
#define UNRUHIG_MAX 40
static struct {
	const char *name;
	lv_area_t huelle;
	uint32_t pixel;
	int bilder;
} unruhig[UNRUHIG_MAX];
static int unruhig_n;

static const char *abschnitt(int seite, int art)
{
	char *n = abschnitt_namen[seite][art];
	if (!n[0]) snprintf(n, sizeof(abschnitt_namen[0][0]), "%s: %s", messung_seite_name(seite), ART_NAMEN[art]);
	return n;
}

static void laufen(const sicht_t *s, uint32_t dauer_ms)
{
	uint32_t ende = sim_ms + dauer_ms;
	while (!vorbei(sim_ms, ende)) sim_ms += ui_durchlauf(s);
}

static void seite_messen(const char *name, const sicht_t *vorlage)
{
	sicht_t s = *vorlage;
	int seite = (int)s.seite;
	gesehen[seite] = true;

	/* Neu aufbauen wie beim Seitenwechsel auf dem Gerät. */
	oberflaeche_start(tipp_leer, NULL);
	messung_abschnitt(abschnitt(seite, ART_WECHSEL));
	laufen(&s, 250);

	messung_abschnitt(abschnitt(seite, ART_RUHE));
	uint32_t ende = sim_ms + 300;
	int ruhe_bilder = 0;
	while (!vorbei(sim_ms, ende)) {
		uint32_t nr = messung_letztes_bild()->nr;
		sim_ms += ui_durchlauf(&s);
		const messung_bild_t *bi = messung_letztes_bild();
		if (bi->nr == nr) continue;
		if (ruhe_bilder++ == 0 && unruhig_n < UNRUHIG_MAX) {
			unruhig[unruhig_n].name = name;
			unruhig[unruhig_n].huelle = bi->huelle;
			unruhig[unruhig_n].pixel = bi->pixel;
			unruhig_n++;
		}
		if (ruhe_bilder > 1) unruhig[unruhig_n - 1].bilder = ruhe_bilder;
	}

	/* Zwei Sekunden Einschütten: mit jeder Messung ein neues Gewicht,
	 * 0 bis 2000 g, mit etwas Unruhe in der letzten Stelle. */
	messung_abschnitt(abschnitt(seite, ART_GEWICHT));
	uint32_t ab = sim_ms;
	ende = sim_ms + 2000;
	while (!vorbei(sim_ms, ende)) {
		int32_t k = (int32_t)((sim_ms - ab) / MESS_MS);
		s.gramm = k * 25 + (k % 3) - 1;
		sim_ms += ui_durchlauf(&s);
	}
	messung_abschnitt(NULL);
}

/* --- Teil 2: Verzug im Takt des Geräts ------------------------------------------- */

typedef struct {
	eingabe_t e;
	int wert;
} tipp_t;

typedef struct {
	waage_t waage;
	ablauf_t ablauf;
	postausgang_t post;
	einstellungen_t einst;
	knopf_t knopf;
	uint32_t mess_naechst, bed_naechst, ui_naechst, touch_naechst;
	float last_ziel_g, last_g, rampe_g_je_ms;
	bool schwingt;
	float platte_g, platte_v;
	uint32_t zufall;
	bool knopf_unten;
	int rasten;
	tipp_t tipps[16];
	int tipps_n;
	sicht_t s;
} modell_t;

static modell_t m;

/* Beobachter eines Versuchs. Zeiten in ms der gespielten Uhr, UINT32_MAX:
 * noch nicht. */
#define NIE UINT32_MAX

typedef struct {
	uint32_t t0;            /* Eingabe oder Laständerung */
	uint32_t t_probe;       /* erste Messung danach */
	uint32_t t_kern;        /* Kern hat das Ergebnis */
	uint32_t t_ui;          /* die Oberfläche hat es übernommen */
	uint32_t t_bild;        /* das Bild damit ist ausgegeben */
	uint32_t t_kern_erst, t_ui_erst, t_bild_erst; /* erste sichtbare Reaktion (Gewicht) */
	uint32_t t_druckbild;   /* Bild mit gedrücktem Knopf */
	lv_area_t druck_bereich;
	bool (*kern_fertig)(void);
	bool (*kern_erst)(void);
	bool (*ui_fertig)(const sicht_t *s);
	bool (*ui_erst)(const sicht_t *s);
	/* Nachlauf beim Einschütten */
	double nachlauf_summe, nachlauf_max;
	int nachlauf_n;
	float rampe_g_je_ms;
	uint32_t rampe_von, rampe_bis;
	bool aktiv;
} beob_t;

static beob_t b;
static int32_t ziel_g, vorher_g, vorher_auswahl;

static uint32_t zufall_naechst(void)
{
	m.zufall = m.zufall * 1664525u + 1013904223u;
	return m.zufall;
}

static double normal(void)
{
	double u1 = ((double)(zufall_naechst() >> 8) + 1.0) / 16777217.0;
	double u2 = (double)(zufall_naechst() >> 8) / 16777216.0;
	return sqrt(-2.0 * log(u1)) * cos(6.283185307179586 * u2);
}

static uint32_t post_zufall(void *ctx)
{
	(void)ctx;
	return zufall_naechst();
}

static void modell_tipp(void *ctx, eingabe_t e, int wert, const char *text)
{
	(void)ctx;
	(void)text;
	if (m.tipps_n < 16) m.tipps[m.tipps_n++] = (tipp_t){e, wert};
	/* geraet_eingabe() weckt die Bedienung sofort. */
	m.bed_naechst = sim_ms;
}

static bool schnitt(const lv_area_t *a, const lv_area_t *c)
{
	return a->x1 <= c->x2 && c->x1 <= a->x2 && a->y1 <= c->y2 && c->y1 <= a->y2;
}

static void beob_messung(void)
{
	if (!b.aktiv || !vorbei(sim_ms, b.t0)) return;
	if (b.t_probe == NIE) b.t_probe = sim_ms;
	if (b.kern_erst && b.t_kern_erst == NIE && b.kern_erst()) b.t_kern_erst = sim_ms;
	if (b.kern_fertig && b.t_kern == NIE && b.kern_fertig()) b.t_kern = sim_ms;
}

static void beob_ui(const sicht_t *s)
{
	if (!b.aktiv || !vorbei(sim_ms, b.t0)) return;
	if (b.ui_erst && b.t_ui_erst == NIE && b.ui_erst(s)) b.t_ui_erst = sim_ms;
	if (b.ui_fertig && b.t_ui == NIE && b.ui_fertig(s)) b.t_ui = sim_ms;
}

static void beob_bild(void)
{
	if (!b.aktiv || !vorbei(sim_ms, b.t0)) return;
	const messung_bild_t *bi = messung_letztes_bild();
	if (b.t_druckbild == NIE && b.druck_bereich.x2 > 0 && sim_ms != b.t0 && schnitt(&bi->huelle, &b.druck_bereich))
		b.t_druckbild = sim_ms;
	if (b.t_ui_erst != NIE && b.t_bild_erst == NIE) b.t_bild_erst = sim_ms;
	if (b.t_ui != NIE && b.t_bild == NIE) b.t_bild = sim_ms;
	if (b.rampe_g_je_ms > 0 && vorbei(sim_ms, b.rampe_von) && !vorbei(sim_ms, b.rampe_bis)) {
		double last = b.rampe_g_je_ms * (double)(sim_ms - b.t0);
		double n = (last - (double)m.s.gramm) / b.rampe_g_je_ms;
		b.nachlauf_summe += n;
		b.nachlauf_n++;
		if (n > b.nachlauf_max) b.nachlauf_max = n;
	}
}

static void modell_ms(void)
{
	sim_ms++;
	/* Last und Platte, je Millisekunde */
	if (m.rampe_g_je_ms > 0) {
		if (m.last_g < m.last_ziel_g) m.last_g = fminf(m.last_g + m.rampe_g_je_ms, m.last_ziel_g);
		else m.last_g = fmaxf(m.last_g - m.rampe_g_je_ms, m.last_ziel_g);
		if (m.last_g == m.last_ziel_g) m.rampe_g_je_ms = 0;
	} else {
		m.last_g = m.last_ziel_g;
	}
	if (m.schwingt) {
		/* Wie die Platte der Web-Demo: 5 Hz, Dämpfung 0,3. */
		const float w = 6.2831853f * 5.0f, zeta = 0.3f, dt = 0.001f;
		float a = w * w * (m.last_g - m.platte_g) - 2.0f * zeta * w * m.platte_v;
		m.platte_v += a * dt;
		m.platte_g += m.platte_v * dt;
	} else {
		m.platte_g = m.last_g;
		m.platte_v = 0;
	}

	if (vorbei(sim_ms, m.mess_naechst)) {
		m.mess_naechst += MESS_MS;
		double g = m.platte_g + RAUSCHEN_G * normal();
		int32_t roh = NULL_ROH + (int32_t)lround(g / FAKTOR);
		int32_t vorher = m.waage.gramm;
		waage_messung(&m.waage, roh, false);
		ablauf_takt(&m.ablauf, sim_ms);
		beob_messung();
		/* main/geraet.c: ein neues Gewicht stößt die Anzeige an. */
		if (m.waage.gramm != vorher) {
			anstoss = true;
			m.ui_naechst = sim_ms;
		}
	}
	if (vorbei(sim_ms, m.bed_naechst)) {
		m.ablauf.jetzt_ms = sim_ms;
		knopf_ereignis_t k = knopf_takt(&m.knopf, m.knopf_unten, sim_ms);
		if (k == KNOPF_KURZ) ablauf_eingabe(&m.ablauf, EINGABE_KNOPF, 0, NULL);
		else if (k == KNOPF_LANG) ablauf_eingabe(&m.ablauf, EINGABE_KNOPF_LANG, 0, NULL);
		bool eingabe = k == KNOPF_KURZ || k == KNOPF_LANG || m.rasten || m.tipps_n;
		if (m.rasten) {
			ablauf_eingabe(&m.ablauf, EINGABE_DREHEN, m.rasten, NULL);
			m.rasten = 0;
		}
		for (int i = 0; i < m.tipps_n; i++) ablauf_eingabe(&m.ablauf, m.tipps[i].e, m.tipps[i].wert, NULL);
		m.tipps_n = 0;
		befehl_t x;
		while (ablauf_befehl(&m.ablauf, &x)) {
		}
		m.bed_naechst = sim_ms + BEDIENUNG_MS;
		if (eingabe) {
			/* bildschirm_anstossen() */
			anstoss = true;
			m.ui_naechst = sim_ms;
		}
	}
	if (vorbei(sim_ms, m.touch_naechst)) {
		m.touch_naechst = sim_ms + TOUCH_MS;
		if (touch_lesen()) {
			anstoss = true;
			m.ui_naechst = sim_ms;
		}
	}
	if (vorbei(sim_ms, m.ui_naechst)) {
		ablauf_sicht(&m.ablauf, &m.s);
		beob_ui(&m.s);
		uint32_t nr = messung_letztes_bild()->nr;
		uint32_t w = ui_durchlauf(&m.s);
		if (messung_letztes_bild()->nr != nr) beob_bild();
		m.ui_naechst = sim_ms + w;
	}
}

static void modell_laufen(uint32_t ms)
{
	for (uint32_t i = 0; i < ms; i++) modell_ms();
}

static void modell_start(uint32_t versatz_ms)
{
	memset(&m, 0, sizeof(m));
	memset(&b, 0, sizeof(b));
	m.zufall = 12345u + versatz_ms * 7919u;
	m.einst = *einst_vorlage;
	abgleich_t a = {.null_roh = NULL_ROH, .faktor = FAKTOR, .gueltig = true};
	waage_start(&m.waage, &a, 1000.0f / MESS_MS);
	post_start(&m.post, post_zufall, NULL);
	ablauf_start(&m.ablauf, &m.waage, &m.post, &m.einst, "1.0.0", "sim", false, "", sim_ms);
	ablauf_zustand(&m.ablauf, 80, false, false, false, -50);
	ablauf_anzeige_laeuft(&m.ablauf);
	knopf_start(&m.knopf);
	oberflaeche_start(modell_tipp, NULL);
	zeiger_unten = false;
	touch_unten = false;
	anstoss = false;
	/* Die Aufgaben laufen gegeneinander versetzt an. */
	m.mess_naechst = sim_ms + 1 + versatz_ms % MESS_MS;
	m.bed_naechst = sim_ms + 1 + (versatz_ms * 3) % BEDIENUNG_MS;
	m.touch_naechst = sim_ms + 1 + (versatz_ms * 7) % TOUCH_MS;
	m.ui_naechst = sim_ms + 1;
	modell_laufen(1500);
}

static void beob_start(void)
{
	memset(&b, 0, sizeof(b));
	b.t0 = sim_ms;
	b.t_probe = b.t_kern = b.t_ui = b.t_bild = NIE;
	b.t_kern_erst = b.t_ui_erst = b.t_bild_erst = b.t_druckbild = NIE;
	b.aktiv = true;
}

/* Ergebnisse eines Szenarios: Mittel und Maximum je Größe. */
enum { G_GESAMT, G_KERN, G_UI, G_ERST, G_DRUCK, G_NACHLAUF, G_ANZAHL };

typedef struct {
	const char *name;
	double summe[G_ANZAHL], max[G_ANZAHL];
	int n[G_ANZAHL];
	int fehlt;
} szenario_t;

static szenario_t szenarien[12];
static int szenarien_n;

static szenario_t *szenario_neu(const char *name)
{
	szenario_t *z = &szenarien[szenarien_n++];
	memset(z, 0, sizeof(*z));
	z->name = name;
	messung_abschnitt(name);
	return z;
}

static void dazu(szenario_t *z, int g, uint32_t von, uint32_t bis)
{
	if (von == NIE || bis == NIE) {
		z->fehlt++;
		return;
	}
	double d = (double)(bis - von);
	z->summe[g] += d;
	z->n[g]++;
	if (d > z->max[g]) z->max[g] = d;
}

static void dazu_wert(szenario_t *z, int g, double d)
{
	z->summe[g] += d;
	z->n[g]++;
	if (d > z->max[g]) z->max[g] = d;
}

static bool g_kern_fertig(void) { return abs(m.waage.gramm - ziel_g) <= 1; }
static bool g_kern_erst(void) { return m.waage.gramm != vorher_g; }
static bool g_ui_fertig(const sicht_t *s) { return s->bereit && abs(s->gramm - ziel_g) <= 1; }
static bool g_ui_erst(const sicht_t *s) { return s->bereit && s->gramm != vorher_g; }

static void gewicht_szenario(const char *name, float g, bool schwingt)
{
	szenario_t *z = szenario_neu(name);
	for (int v = 0; v < VERSUCHE; v++) {
		modell_start((uint32_t)v * 3u);
		m.schwingt = schwingt;
		modell_laufen((uint32_t)v % MESS_MS);
		vorher_g = m.waage.gramm;
		ziel_g = (int32_t)g;
		beob_start();
		b.kern_fertig = g_kern_fertig;
		b.kern_erst = g_kern_erst;
		b.ui_fertig = g_ui_fertig;
		b.ui_erst = g_ui_erst;
		m.last_ziel_g = g;
		modell_laufen(3000);
		dazu(z, G_GESAMT, b.t0, b.t_bild);
		dazu(z, G_KERN, b.t_probe, b.t_kern);
		dazu(z, G_UI, b.t_kern, b.t_bild);
		dazu(z, G_ERST, b.t0, b.t_bild_erst);
	}
}

static void rampe_szenario(const char *name, float g, uint32_t dauer_ms)
{
	szenario_t *z = szenario_neu(name);
	for (int v = 0; v < VERSUCHE; v++) {
		modell_start((uint32_t)v * 3u);
		modell_laufen((uint32_t)v % MESS_MS);
		vorher_g = m.waage.gramm;
		ziel_g = (int32_t)g;
		beob_start();
		b.kern_fertig = g_kern_fertig;
		b.kern_erst = g_kern_erst;
		b.ui_fertig = g_ui_fertig;
		b.ui_erst = g_ui_erst;
		b.rampe_g_je_ms = g / (float)dauer_ms;
		b.rampe_von = b.t0 + 200;
		b.rampe_bis = b.t0 + dauer_ms;
		m.last_ziel_g = g;
		m.rampe_g_je_ms = g / (float)dauer_ms;
		modell_laufen(dauer_ms + 2000);
		/* Fertig zählt ab dem Ende der Rampe. */
		dazu(z, G_GESAMT, b.t0 + dauer_ms, b.t_bild);
		dazu(z, G_ERST, b.t0, b.t_bild_erst);
		if (b.nachlauf_n) {
			dazu_wert(z, G_NACHLAUF, b.nachlauf_summe / b.nachlauf_n);
			if (b.nachlauf_max > z->max[G_NACHLAUF]) z->max[G_NACHLAUF] = b.nachlauf_max;
		}
	}
}

static bool s_entdecken(const sicht_t *s) { return s->seite == SEITE_ENTDECKEN_LISTE; }
static bool s_tara(const sicht_t *s) { return s->tara && s->gramm == 0; }
static bool s_auswahl(const sicht_t *s) { return s->auswahl != vorher_auswahl; }

/* Tipp auf einen Knopf: drücken bei t0, loslassen nach 90 ms. Gemessen:
 * das Bild mit dem gedrückten Knopf (ab t0) und das Bild mit der Folge
 * (ab dem Loslassen). */
static void tipp_szenario(const char *name, lv_area_t knopf, float last_g, bool (*folge)(const sicht_t *s))
{
	szenario_t *z = szenario_neu(name);
	for (int v = 0; v < VERSUCHE; v++) {
		modell_start((uint32_t)v * 3u);
		m.last_ziel_g = last_g;
		modell_laufen(1500 + (uint32_t)v % BILD_MS);
		beob_start();
		b.druck_bereich = knopf;
		zeiger_punkt.x = (int32_t)((knopf.x1 + knopf.x2) / 2);
		zeiger_punkt.y = (int32_t)((knopf.y1 + knopf.y2) / 2);
		zeiger_unten = true;
		modell_laufen(90);
		zeiger_unten = false;
		uint32_t los = sim_ms;
		b.ui_fertig = folge;
		modell_laufen(1500);
		dazu(z, G_DRUCK, b.t0, b.t_druckbild);
		dazu(z, G_GESAMT, los, b.t_bild);
		dazu(z, G_UI, b.t_ui, b.t_bild);
	}
}

static void drehen_szenario(const char *name)
{
	szenario_t *z = szenario_neu(name);
	for (int v = 0; v < VERSUCHE; v++) {
		modell_start((uint32_t)v * 3u);
		m.tipps[m.tipps_n++] = (tipp_t){EINGABE_WERKZEUGE, 0};
		modell_laufen(600 + (uint32_t)v % BILD_MS);
		vorher_auswahl = m.s.auswahl;
		beob_start();
		b.ui_fertig = s_auswahl;
		m.rasten = 1;
		modell_laufen(500);
		dazu(z, G_GESAMT, b.t0, b.t_bild);
		dazu(z, G_UI, b.t_ui, b.t_bild);
	}
}

static void knopf_szenario(const char *name)
{
	szenario_t *z = szenario_neu(name);
	for (int v = 0; v < VERSUCHE; v++) {
		modell_start((uint32_t)v * 3u);
		m.last_ziel_g = 248.0f;
		modell_laufen(1500 + (uint32_t)v % BILD_MS);
		m.knopf_unten = true;
		modell_laufen(120);
		m.knopf_unten = false;
		beob_start();
		b.ui_fertig = s_tara;
		modell_laufen(1000);
		dazu(z, G_GESAMT, b.t0, b.t_bild);
		dazu(z, G_UI, b.t_ui, b.t_bild);
	}
}

/* Was auf dem Gerät unter geraet_sperren() läuft und die Aufgabe
 * "bildschirm" warten lässt (main/netz.c, main/geraet.c). */
static void sperren_messen(void)
{
	static char json[16 * 1024];
	size_t n = (size_t)snprintf(json, sizeof(json), "{\"gesamt\":60,\"rezepte\":[");
	for (int i = 0; i < ENTDECKEN_SEITE_ANZAHL; i++)
		n += (size_t)snprintf(json + n, sizeof(json) - n,
		                      "%s{\"id\":\"r-%02d\",\"titel\":\"Geschmorte Auberginen mit Tomaten Nr. %d\",\"minuten\":55,"
		                      "\"portionen\":4,\"bild\":\"/waage/v1/bild/rezept/f-%03d?b=400&h=240\"}",
		                      i ? "," : "", i, i, i);
	n += (size_t)snprintf(json + n, sizeof(json) - n, "]}");
	static entdecken_liste_t liste;
	for (int i = 0; i < 200; i++) {
		entdecken_liste_init(&liste);
		uint64_t ab = messen_uhr_us();
		entdecken_liste_lesen(json, n, 0, &liste);
		messung_dauer("Sperre: Rezeptliste lesen (20 Rezepte)", messen_uhr_us() - ab);
	}

	modell_start(0);
	for (int i = 0; i < 400; i++) {
		int32_t roh = NULL_ROH + (int32_t)lround((250.0 + RAUSCHEN_G * normal()) / FAKTOR);
		sim_ms += MESS_MS;
		uint64_t ab = messen_uhr_us();
		waage_messung(&m.waage, roh, false);
		ablauf_takt(&m.ablauf, sim_ms);
		messung_dauer("Sperre: Messung und Takt des Ablaufs", messen_uhr_us() - ab);
		ab = messen_uhr_us();
		ablauf_sicht(&m.ablauf, &m.s);
		messung_dauer("Sperre: ablauf_sicht", messen_uhr_us() - ab);
	}
}

/* --- Animationen -------------------------------------------------------------- */

/* Puls der Linie, wenn das Ziel erreicht ist, und der Timerring, der jede
 * Sekunde ein Stück weiterläuft. Jedes Bild zählt mit Pixeln und Zeit. */
static void animationen_messen(void)
{
	sicht_t s;
	memset(&s, 0, sizeof(s));
	static einstellungen_t e;
	e = *einst_vorlage;
	s.einst = &e;
	s.bereit = true;
	s.fassung = "1.0.0";
	s.fehler = "";
	s.koch_skalierung = 100;

	s.seite = SEITE_KOCHEN_ZIEL;
	s.zutat = "Mehl";
	s.ziel_g = 500.0f;
	s.gramm = 470;
	oberflaeche_start(tipp_leer, NULL);
	laufen(&s, 300);
	messung_abschnitt("Animation: Ziel erreicht (Puls)");
	s.gramm = 500;
	laufen(&s, 400);

	s.seite = SEITE_TIMER;
	s.timer = s.timer_lokal = s.timer_laeuft = true;
	s.timer_dauer_ms = 60000;
	s.timer_rest_ms = 45000;
	oberflaeche_start(tipp_leer, NULL);
	messung_abschnitt(NULL);
	laufen(&s, 300);
	messung_abschnitt("Animation: Timerring (1 min, je Sekunde)");
	for (int i = 0; i < 5; i++) {
		s.timer_rest_ms -= 1000;
		laufen(&s, 1000);
	}
	messung_abschnitt(NULL);
}

static void verzug_messen(void)
{
	sperren_messen();
	gewicht_szenario("Last 0 auf 500 g, Sprung", 500.0f, false);
	gewicht_szenario("Last 0 auf 500 g, Platte schwingt", 500.0f, true);
	gewicht_szenario("Last 0 auf 5 g, Sprung", 5.0f, false);
	rampe_szenario("Einschütten 0 bis 500 g in 1 s", 500.0f, 1000);
	/* "Entdecken" oben links auf Wiegen (seite_wiegen.c: 176 x 76 um Z_KOPF_MITTE). */
	tipp_szenario("Tipp auf Entdecken",
	              (lv_area_t){Z_RAND, Z_KOPF_MITTE - Z_FUSS_H / 2, Z_RAND + 175, Z_KOPF_MITTE + Z_FUSS_H / 2 - 1}, 0.0f,
	              s_entdecken);
	/* Die Zahl: Einfachtipp ist Tara, nach der Frist für den Doppeltipp. */
	tipp_szenario("Tipp auf die Zahl (Tara)", (lv_area_t){300, 150, 500, 290}, 248.0f, s_tara);
	drehen_szenario("Drehen in Werkzeuge");
	knopf_szenario("Knopf kurz (Tara)");
	messung_abschnitt(NULL);
}

/* --- Bericht ---------------------------------------------------------------- */

static void schaetzung(double pixel, double *lang, double *schnell)
{
	double kopie = GERAET_KOPIE_MS_VOLL * pixel / (double)(BREITE * HOEHE);
	*lang = pixel / (GERAET_MPX_S_LANGSAM * 1000.0) + kopie;
	*schnell = pixel / (GERAET_MPX_S_SCHNELL * 1000.0) + kopie;
}

static void bericht_schreiben(FILE *f)
{
	fprintf(f, "## Seiten (PC, Release-Bau)\n\n");
	fprintf(f, "Wechsel: Aufbau und das erste Bild (250 ms). Ruhe: 300 ms ohne Änderung. Gewicht: 2 s mit neuem Gewicht je "
	           "Messung (40/s). Bildzeit in ms auf dem PC; Gerät geschätzt aus den Pixeln je Bild "
	           "(%.0f bis %.0f Mpx/s, %.0f ms je volles Bild in den PSRAM).\n\n",
	        GERAET_MPX_S_LANGSAM, GERAET_MPX_S_SCHNELL, GERAET_KOPIE_MS_VOLL);
	fprintf(f, "| Seite | Wechsel: Bilder | Bild Mittel/p95/max ms | Pixel je Bild | Aufbau ms | Gerät ms (Schätzung) | "
	           "Ruhe: Bilder | Gewicht: Bilder | Bild Mittel/p95/max ms | Pixel je Bild | Gerät ms (Schätzung) |\n");
	fprintf(f, "|---|---:|---|---:|---:|---|---:|---:|---|---:|---|\n");
	for (int i = 0; i < SEITE_ANZAHL; i++) {
		if (!gesehen[i]) continue;
		messung_werte_t w, r, g;
		messung_werte(abschnitt(i, ART_WECHSEL), &w);
		messung_werte(abschnitt(i, ART_RUHE), &r);
		messung_werte(abschnitt(i, ART_GEWICHT), &g);
		double wl, ws, gl, gs;
		schaetzung(w.pixel_mittel, &wl, &ws);
		schaetzung(g.pixel_mittel, &gl, &gs);
		fprintf(f, "| %s | %u | %.2f / %.2f / %.2f | %.0f | %.2f | %.0f bis %.0f | %u | %u | ", messung_seite_name(i),
		        (unsigned)w.bilder, w.mittel_ms, w.p95_ms, w.max_ms, w.pixel_mittel, w.zeigen_max_ms, ws, wl,
		        (unsigned)r.bilder, (unsigned)g.bilder);
		if (g.bilder)
			fprintf(f, "%.2f / %.2f / %.2f | %.0f | %.1f bis %.1f |\n", g.mittel_ms, g.p95_ms, g.max_ms, g.pixel_mittel,
			        gs, gl);
		else
			fprintf(f, "| | |\n");
	}

	fprintf(f, "\n## Neu gezeichnet ohne Änderung (300 ms Ruhe)\n\n");
	if (!unruhig_n) {
		fprintf(f, "Keine.\n");
	} else {
		fprintf(f, "| Stand | Bilder | Bereich x1,y1 bis x2,y2 | Pixel je Bild |\n|---|---:|---|---:|\n");
		for (int i = 0; i < unruhig_n; i++)
			fprintf(f, "| %s | %d | %d,%d bis %d,%d | %u |\n", unruhig[i].name, unruhig[i].bilder ? unruhig[i].bilder : 1,
			        (int)unruhig[i].huelle.x1, (int)unruhig[i].huelle.y1, (int)unruhig[i].huelle.x2,
			        (int)unruhig[i].huelle.y2, (unsigned)unruhig[i].pixel);
	}

	fprintf(f, "\n## Verzug (Takte des Geräts, gespielte Uhr, %d Versuche je Zeile)\n\n", VERSUCHE);
	fprintf(f, "Mittel / Maximum in ms, in Klammern Bilder zu %d ms.\n\n", BILD_MS);
	fprintf(f, "| Szenario | bis zum Bild | davon Kern (Filter) | davon Oberfläche | erste Reaktion | Druckbild | "
	           "Nachlauf beim Schütten | fehlt |\n");
	fprintf(f, "|---|---|---|---|---|---|---|---:|\n");
	static const int SPALTEN[] = {G_GESAMT, G_KERN, G_UI, G_ERST, G_DRUCK, G_NACHLAUF};
	for (int i = 0; i < szenarien_n; i++) {
		szenario_t *z = &szenarien[i];
		fprintf(f, "| %s |", z->name);
		for (size_t k = 0; k < sizeof(SPALTEN) / sizeof(SPALTEN[0]); k++) {
			int g = SPALTEN[k];
			if (!z->n[g]) {
				fprintf(f, " |");
				continue;
			}
			double mittel = z->summe[g] / z->n[g];
			fprintf(f, " %.0f / %.0f (%.1f / %.1f) |", mittel, z->max[g], mittel / BILD_MS, z->max[g] / BILD_MS);
		}
		fprintf(f, " %d |\n", z->fehlt);
	}

	fprintf(f, "\n## Rohdaten aller Abschnitte\n\n");
	static char roh[64 * 1024];
	messung_bericht(roh, sizeof(roh));
	fputs(roh, f);
}

int messen_lauf(const char *pfad, void (*alle_seiten)(sim_seite_fn ziel))
{
	alle_seiten(seite_messen);
	animationen_messen();
	verzug_messen();
	FILE *f = pfad ? fopen(pfad, "w") : stdout;
	if (!f) {
		fprintf(stderr, "kann %s nicht schreiben\n", pfad);
		return 1;
	}
	bericht_schreiben(f);
	if (f != stdout) {
		fclose(f);
		printf("%s\n", pfad);
	}
	return 0;
}
