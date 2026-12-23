/*
 * Styr, gespielt für die Web-Demo: Kanal mit Ständen, Meldungen über den
 * Postausgang, Rezepte, Fotos, Kochsitzung mit Timern und ein
 * Vorratsauftrag. Alles geht als JSON durch dieselben Leser wie auf dem
 * Gerät (stand_lesen, entdecken_*_lesen), damit die Demo nichts
 * zeigt, was die Waage nicht auch so bekäme. Regeln wie in
 * docs/schnittstelle.md.
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "foto.h"
#include "json.h"
#include "lvgl.h"
#include "oberflaeche.h"
#include "src/libs/lodepng/lodepng.h"
#include "messung.h"
#include "web.h"

#define PLATINE "demo"
#define SEITEN_MAX 24
#define TIMER_WEG_MS 90000u      /* abgelaufene Timer verschwinden danach */
#define VORRAT_MS 120000u        /* ein Auftrag verfällt nach zwei Minuten */
#define KANAL_VERZUG_MS 700u
#define MELDEN_VERZUG_MS 60u

/* --- Zustand ------------------------------------------------------------ */

typedef struct {
	char text[STAND_TEXT_MAX];
	int schritt;               /* Schritt des Rezepts, -1 Zutatenseite */
	int minuten;               /* Timer auf dieser Seite, 0 ohne */
} kochseite_t;

typedef struct {
	char id[8];
	uint32_t ende_ms;
	bool da;
} styr_timer_t;

static struct {
	bool erreichbar;
	bool kanal;
	bool kanal_wartet;
	uint32_t kanal_ab_ms;
	uint32_t nr;

	/* Kochsitzung */
	const bsp_rezept_t *kochen;
	int seite;
	int seiten;
	kochseite_t seiten_text[SEITEN_MAX];
	bool erledigt[BSP_ZUTATEN_MAX];
	int gewogen_g[BSP_ZUTATEN_MAX];
	styr_timer_t timer[STAND_TIMER_MAX];
	bool timer_gestellt[SEITEN_MAX];

	/* Vorrat */
	bool vorrat;
	char auftrag[16];
	int auftrag_nr;
	uint32_t vorrat_bis_ms;

	/* Meldungen: zuletzt gesehene ids, und die gerade unterwegs ist */
	char ids[16][MELDUNG_ID_LAENGE + 1];
	int ids_kopf;
	bool unterwegs;
	uint32_t antwort_ms;
	char koerper[MELDUNG_MAX];
	char id[MELDUNG_ID_LAENGE + 1];
	size_t laenge;
} st;

static json_t json;

/* --- JSON schreiben ----------------------------------------------------- */

void anhaengen(puffer_t *b, const char *fmt, ...)
{
	if (b->laenge >= b->n) return;
	va_list ap;
	va_start(ap, fmt);
	int r = vsnprintf(b->p + b->laenge, b->n - b->laenge, fmt, ap);
	va_end(ap);
	if (r > 0) b->laenge += (size_t)r;
	if (b->laenge >= b->n) b->laenge = b->n - 1;
}

void text_anhaengen(puffer_t *b, const char *t)
{
	anhaengen(b, "\"");
	for (; *t; t++) {
		if (*t == '"' || *t == '\\') anhaengen(b, "\\%c", *t);
		else anhaengen(b, "%c", *t);
	}
	anhaengen(b, "\"");
}

/* --- Kochseiten --------------------------------------------------------- */

/* "10 Minuten" im Satz, sonst 0. Bei mehreren zählt die erste Zahl. */
static int minuten_im_text(const char *t)
{
	const char *m = strstr(t, " Minuten");
	if (!m) return 0;
	const char *z = m;
	while (z > t && z[-1] >= '0' && z[-1] <= '9') z--;
	return z < m ? atoi(z) : 0;
}

int minuten_im_schritt(const char *t)
{
	int summe = 0;
	const char *p = t;
	while ((p = strstr(p, " Minuten")) != NULL) {
		const char *z = p;
		while (z > t && z[-1] >= '0' && z[-1] <= '9') z--;
		if (z < p) summe += atoi(z);
		p += 8;
	}
	return summe;
}

static void seiten_bauen(const bsp_rezept_t *r)
{
	st.seiten = 0;
	kochseite_t *k = &st.seiten_text[st.seiten++];
	snprintf(k->text, sizeof(k->text), "%s", r->titel);
	k->schritt = -1;
	k->minuten = 0;
	for (int s = 0; s < r->anzahl_schritte; s++) {
		const char *p = r->schritte[s].text;
		while (*p && st.seiten < SEITEN_MAX) {
			const char *ende = strstr(p, ". ");
			size_t n = ende ? (size_t)(ende - p) + 1 : strlen(p);
			k = &st.seiten_text[st.seiten++];
			if (n >= sizeof(k->text)) n = sizeof(k->text) - 1;
			memcpy(k->text, p, n);
			k->text[n] = '\0';
			k->schritt = s;
			k->minuten = minuten_im_text(k->text);
			p += n;
			while (*p == ' ') p++;
		}
	}
}

static void kochtimer_stellen(uint32_t jetzt)
{
	if (st.timer_gestellt[st.seite]) return;
	int m = st.seiten_text[st.seite].minuten;
	if (m <= 0) return;
	st.timer_gestellt[st.seite] = true;
	for (int i = 0; i < STAND_TIMER_MAX; i++) {
		if (!st.timer[i].da) {
			st.timer[i].da = true;
			snprintf(st.timer[i].id, sizeof(st.timer[i].id), "t%d", st.seite);
			st.timer[i].ende_ms = jetzt + (uint32_t)m * 60000u;
			return;
		}
	}
}

/* --- Stand über den Kanal ------------------------------------------------- */

static char stand_json[8192];
static stand_t neuer_stand;

static size_t stand_schreiben(uint32_t jetzt)
{
	puffer_t b = {stand_json, sizeof(stand_json), 0};
	anhaengen(&b, "{\"nr\":%u,\"kochen\":", (unsigned)++st.nr);
	if (st.kochen) {
		const bsp_rezept_t *r = st.kochen;
		const kochseite_t *k = &st.seiten_text[st.seite];
		anhaengen(&b, "{\"rezept\":{\"id\":");
		text_anhaengen(&b, r->id);
		anhaengen(&b, ",\"titel\":");
		text_anhaengen(&b, r->titel);
		anhaengen(&b, "},\"seite\":%d,\"seiten\":%d,\"text\":", st.seite, st.seiten);
		text_anhaengen(&b, k->text);
		if (k->schritt >= 0 && r->schritte[k->schritt].foto)
			anhaengen(&b, ",\"bild\":\"/waage/v1/bild/schritt/%s?b=800&h=480\"", r->schritte[k->schritt].foto);
		anhaengen(&b, ",\"wiegen\":[");
		bool erstes = true;
		for (int i = 0; i < r->anzahl_zutaten; i++) {
			const bsp_zutat_t *z = &r->zutaten[i];
			if (z->g <= 0 || z->seite != st.seite) continue;
			anhaengen(&b, "%s{\"id\":\"%s-z%d\",\"name\":", erstes ? "" : ",", r->id, i);
			text_anhaengen(&b, z->name);
			anhaengen(&b, ",\"ziel_g\":%g,\"erledigt\":%s", (double)z->g, st.erledigt[i] ? "true" : "false");
			if (st.erledigt[i]) anhaengen(&b, ",\"gewogen_g\":%d", st.gewogen_g[i]);
			anhaengen(&b, "}");
			erstes = false;
		}
		anhaengen(&b, "],\"timer\":[");
		erstes = true;
		for (int i = 0; i < STAND_TIMER_MAX; i++) {
			if (!st.timer[i].da) continue;
			int32_t rest = (int32_t)(st.timer[i].ende_ms - jetzt);
			if (rest < 0) rest = 0;
			anhaengen(&b, "%s{\"id\":\"%s\",\"rest_ms\":%d,\"laeuft\":true}", erstes ? "" : ",", st.timer[i].id,
			          (int)rest);
			erstes = false;
		}
		anhaengen(&b, "]}");
	} else {
		anhaengen(&b, "null");
	}
	anhaengen(&b, ",\"vorrat\":");
	if (st.vorrat) {
		int32_t rest = (int32_t)(st.vorrat_bis_ms - jetzt);
		anhaengen(&b, "{\"auftrag\":\"%s\",\"name\":\"Mehl Type 405\",\"bisher_g\":1000,\"rest_ms\":%d}", st.auftrag,
		          rest > 0 ? (int)rest : 0);
	} else {
		anhaengen(&b, "null");
	}
	auf_styr_schreiben(&b, jetzt);
	anhaengen(&b, ",\"fassungen\":{}}");
	return b.laenge;
}

static void stand_senden(void)
{
	if (!st.kanal) return;
	uint32_t jetzt = web_ms();
	size_t n = stand_schreiben(jetzt);
	if (stand_lesen(stand_json, n, PLATINE, &neuer_stand) != STAND_OK) {
		printf("[styr] Stand nicht lesbar: %s\n", stand_json);
		return;
	}
	ablauf.jetzt_ms = jetzt;
	ablauf_stand(&ablauf, &neuer_stand);
}

/* --- Meldungen ----------------------------------------------------------- */

static bool schon_gesehen(const char *id)
{
	if (!id[0]) return false;
	for (int i = 0; i < 16; i++)
		if (strcmp(st.ids[i], id) == 0) return true;
	snprintf(st.ids[st.ids_kopf], sizeof(st.ids[0]), "%s", id);
	st.ids_kopf = (st.ids_kopf + 1) % 16;
	return false;
}

static void kochen_starten(const bsp_rezept_t *r, uint32_t jetzt)
{
	if (st.kochen == r) return;
	st.kochen = r;
	st.seite = 0;
	memset(st.erledigt, 0, sizeof(st.erledigt));
	memset(st.gewogen_g, 0, sizeof(st.gewogen_g));
	memset(st.timer, 0, sizeof(st.timer));
	memset(st.timer_gestellt, 0, sizeof(st.timer_gestellt));
	seiten_bauen(r);
	(void)jetzt;
}

/* Gibt den HTTP-Status zurück; *geaendert, wenn ein neuer Stand fällig ist. */
static int melden(const char *k, size_t n, bool *geaendert, const char **fehler)
{
	*geaendert = false;
	if (json_lesen(&json, k, n) != 0) return 400;
	char art[32] = "", id[MELDUNG_ID_LAENGE + 1] = "", rezept[STAND_ID_MAX] = "", zutat[STAND_ID_MAX] = "",
	     auftrag[STAND_ID_MAX] = "";
	json_feld_text(&json, 0, "art", art, sizeof(art));
	json_feld_text(&json, 0, "id", id, sizeof(id));
	if (strcmp(art, "zustand") == 0) return 200;
	if (schon_gesehen(id)) return 200;
	uint32_t jetzt = web_ms();
	int seite = (int)json_feld_zahl(&json, 0, "seite", -1);

	if (strncmp(art, "aufnahme_", 9) == 0) {
		int status = auf_styr_melden(&json, art + 9, jetzt, fehler);
		*geaendert = status == 200;
		return status;
	}

	if (strcmp(art, "kochen") == 0) {
		json_feld_text(&json, 0, "rezept", rezept, sizeof(rezept));
		const bsp_rezept_t *r = rezept_suchen(rezept);
		if (!r) return 404;
		kochen_starten(r, jetzt);
		*geaendert = true;
		return 200;
	}
	if (strcmp(art, "beenden") == 0) {
		json_feld_text(&json, 0, "rezept", rezept, sizeof(rezept));
		if (st.kochen && strcmp(st.kochen->id, rezept) == 0) {
			st.kochen = NULL;
			*geaendert = true;
		}
		return 200;
	}
	if (strcmp(art, "weiter") == 0 || strcmp(art, "zurueck") == 0) {
		if (!st.kochen || seite != st.seite) return 200;
		int neu = st.seite + (art[0] == 'w' ? 1 : -1);
		if (neu < 0 || neu >= st.seiten) return 200;
		st.seite = neu;
		kochtimer_stellen(jetzt);
		*geaendert = true;
		return 200;
	}
	if (strcmp(art, "gewogen") == 0) {
		json_feld_text(&json, 0, "zutat", zutat, sizeof(zutat));
		if (!st.kochen) return 409;
		for (int i = 0; i < st.kochen->anzahl_zutaten; i++) {
			char zid[STAND_ID_MAX];
			snprintf(zid, sizeof(zid), "%s-z%d", st.kochen->id, i);
			if (strcmp(zid, zutat) == 0 && st.kochen->zutaten[i].seite == st.seite) {
				st.erledigt[i] = true;
				st.gewogen_g[i] = (int)json_feld_zahl(&json, 0, "g", 0);
				*geaendert = true;
				return 200;
			}
		}
		return 409;
	}
	if (strcmp(art, "angebot") == 0) {
		json_feld_text(&json, 0, "auftrag", auftrag, sizeof(auftrag));
		if (!auftrag[0]) return 200;
		if (!st.vorrat || strcmp(auftrag, st.auftrag) != 0) return 409;
		st.vorrat = false;
		*geaendert = true;
		return 200;
	}
	return 400;
}

static void post_takt(uint32_t jetzt)
{
	/* "gewicht" geht am Postausgang vorbei; Styr merkt es sich nur und rät
	 * beim Aufnehmen danach die Namen. */
	char gewicht[128];
	size_t gn;
	if (ablauf_gewicht_abholen(&ablauf, gewicht, sizeof(gewicht), &gn) && st.erreichbar && json_lesen(&json, gewicht, gn) == 0 &&
	    auf_styr_gewicht((int)json_feld_zahl(&json, 0, "g", 0), json_feld_bool(&json, 0, "stabil", false), (int)json_feld_zahl(&json, 0, "tara_nr", -1)))
		stand_senden();

	if (st.unterwegs) {
		if ((int32_t)(jetzt - st.antwort_ms) < 0) return;
		st.unterwegs = false;
		bool geaendert = false;
		const char *fehler = NULL;
		int status = st.erreichbar ? melden(st.koerper, st.laenge, &geaendert, &fehler) : 0;
		char k[160];
		puffer_t b = {k, sizeof(k), 0};
		if (fehler) {
			anhaengen(&b, "{\"fehler\":");
			text_anhaengen(&b, fehler);
			anhaengen(&b, "}");
		} else {
			anhaengen(&b, "{\"nr\":%u}", (unsigned)st.nr + (geaendert ? 1 : 0));
		}
		ablauf.jetzt_ms = jetzt;
		ablauf_meldung_antwort(&ablauf, st.id, status, k, b.laenge);
		if (geaendert) stand_senden();
		return;
	}
	const post_eintrag_t *e = post_faellig(&postausgang, jetzt);
	if (!e) return;
	if (!st.erreichbar || !ablauf.gekoppelt) {
		ablauf.jetzt_ms = jetzt;
		ablauf_meldung_antwort(&ablauf, e->id, 0, NULL, 0);
		return;
	}
	memcpy(st.koerper, e->koerper, e->laenge + 1);
	memcpy(st.id, e->id, sizeof(st.id));
	st.laenge = e->laenge;
	st.unterwegs = true;
	st.antwort_ms = jetzt + MELDEN_VERZUG_MS;
}

/* --- Kanal und Takt -------------------------------------------------------- */

static bool kanal_moeglich(void)
{
	return st.erreichbar && ablauf.gekoppelt && !postausgang.nicht_gekoppelt && !ablauf.schlaeft;
}

void styr_kanal_neu(void)
{
	if (st.kanal) {
		st.kanal = false;
		ablauf.jetzt_ms = web_ms();
		ablauf_kanal(&ablauf, false);
	}
	st.kanal_wartet = false;
}

void styr_takt(uint32_t jetzt)
{
	if (st.kanal && !kanal_moeglich()) {
		styr_kanal_neu();
	} else if (!st.kanal && kanal_moeglich()) {
		if (!st.kanal_wartet) {
			st.kanal_wartet = true;
			st.kanal_ab_ms = jetzt + KANAL_VERZUG_MS;
		} else if ((int32_t)(jetzt - st.kanal_ab_ms) >= 0) {
			st.kanal_wartet = false;
			st.kanal = true;
			ablauf.jetzt_ms = jetzt;
			ablauf_kanal(&ablauf, true);
			stand_senden();
		}
	}

	bool geaendert = false;
	if (st.vorrat && (int32_t)(jetzt - st.vorrat_bis_ms) >= 0) {
		st.vorrat = false;
		geaendert = true;
	}
	for (int i = 0; i < STAND_TIMER_MAX; i++) {
		if (st.timer[i].da && (int32_t)(jetzt - st.timer[i].ende_ms) >= (int32_t)TIMER_WEG_MS) {
			st.timer[i].da = false;
			geaendert = true;
		}
	}
	if (geaendert) stand_senden();
	post_takt(jetzt);
}

static const lv_image_dsc_t *foto_holen(const char *datei);

void styr_start(void)
{
	bool erreichbar = st.erreichbar;
	memset(&st, 0, sizeof(st));
	st.erreichbar = erreichbar;
	st.nr = 400;
	auf_styr_start();
	static const char *const FOTOS[] = {"f-101", "f-103", "f-201"};
	for (size_t i = 0; i < sizeof(FOTOS) / sizeof(FOTOS[0]); i++) foto_holen(bsp_foto_datei(FOTOS[i]));
}

void styr_erreichbar(bool ja)
{
	st.erreichbar = ja;
}

bool styr_ist_erreichbar(void)
{
	return st.erreichbar;
}

void styr_vorrat_auftrag(void)
{
	st.vorrat = true;
	snprintf(st.auftrag, sizeof(st.auftrag), "v-%d", ++st.auftrag_nr);
	st.vorrat_bis_ms = web_ms() + VORRAT_MS;
	stand_senden();
}

/* --- Entdecken ----------------------------------------------------------- */

static char antwort[16384];

static void rezepte_antworten(const char *text, int ab)
{
	(void)text;
	bool ok = st.erreichbar && ablauf.gekoppelt;
	puffer_t b = {antwort, sizeof(antwort), 0};
	anhaengen(&b, "{\"gesamt\":%d,\"rezepte\":[", bsp_anzahl());
	for (int i = ab; i < bsp_anzahl() && i < ab + ENTDECKEN_SEITE_ANZAHL; i++) {
		const bsp_rezept_t *r = bsp_rezept(i);
		anhaengen(&b, "%s{\"id\":", i > ab ? "," : "");
		text_anhaengen(&b, r->id);
		anhaengen(&b, ",\"titel\":");
		text_anhaengen(&b, r->titel);
		anhaengen(&b, ",\"minuten\":%d,\"portionen\":%d", r->minuten, r->portionen);
		if (r->foto) anhaengen(&b, ",\"bild\":\"/waage/v1/bild/rezept/%s?b=400&h=240\"", r->foto);
		anhaengen(&b, "}");
	}
	anhaengen(&b, "]}");
	ablauf.jetzt_ms = web_ms();
	ablauf_rezepte_antwort(&ablauf, ok, ab, ok ? antwort : NULL, ok ? b.laenge : 0);
}

void styr_rezepte_laden(int ab)
{
	spaeter(350, rezepte_antworten, "", ab < 0 ? 0 : ab);
}

static void rezept_antworten(const char *id, int wert)
{
	(void)wert;
	const bsp_rezept_t *r = rezept_suchen(id);
	bool ok = st.erreichbar && ablauf.gekoppelt && r;
	puffer_t b = {antwort, sizeof(antwort), 0};
	if (r) {
		anhaengen(&b, "{\"id\":");
		text_anhaengen(&b, r->id);
		anhaengen(&b, ",\"titel\":");
		text_anhaengen(&b, r->titel);
		anhaengen(&b, ",\"minuten\":%d,\"portionen\":%d", r->minuten, r->portionen);
		if (r->foto) anhaengen(&b, ",\"bild\":\"/waage/v1/bild/rezept/%s?b=800&h=480\"", r->foto);
		anhaengen(&b, ",\"zutaten\":[");
		for (int i = 0; i < r->anzahl_zutaten; i++) {
			anhaengen(&b, "%s{\"name\":", i ? "," : "");
			text_anhaengen(&b, r->zutaten[i].name);
			if (r->zutaten[i].menge && r->zutaten[i].menge[0]) {
				anhaengen(&b, ",\"menge\":");
				text_anhaengen(&b, r->zutaten[i].menge);
			}
			anhaengen(&b, "}");
		}
		anhaengen(&b, "],\"schritte\":[");
		for (int i = 0; i < r->anzahl_schritte; i++) {
			const bsp_schritt_t *s = &r->schritte[i];
			anhaengen(&b, "%s{\"text\":", i ? "," : "");
			text_anhaengen(&b, s->text);
			int m = minuten_im_schritt(s->text);
			if (m > 0) anhaengen(&b, ",\"minuten\":%d", m);
			if (s->foto) anhaengen(&b, ",\"bild\":\"/waage/v1/bild/schritt/%s?b=800&h=480\"", s->foto);
			anhaengen(&b, "}");
		}
		anhaengen(&b, "]}");
	}
	ablauf.jetzt_ms = web_ms();
	ablauf_rezept_antwort(&ablauf, ok, id, ok ? antwort : NULL, ok ? b.laenge : 0);
}

void styr_rezept_laden(const char *id)
{
	spaeter(250, rezept_antworten, id, 0);
}

/* --- Namen beim Aufnehmen --------------------------------------------------- */

static void namen_antworten(const char *q, int wert)
{
	(void)wert;
	bool ok = st.erreichbar && ablauf.gekoppelt;
	puffer_t b = {antwort, AUFNAHME_NAMEN_JSON_MAX, 0};
	auf_styr_namen(&b, q);
	ablauf.jetzt_ms = web_ms();
	ablauf_namen_antwort(&ablauf, ok, q, antwort, b.laenge);
}

void styr_namen_suchen(const char *q)
{
	spaeter(80, namen_antworten, q, 0);
}

/* --- Fotos ---------------------------------------------------------------- */

typedef struct {
	const char *datei;
	uint16_t *px;
	lv_image_dsc_t dsc;
} foto_t;

static foto_t fotos[4];

/* PNG wie im Simulator in RGB565, so wie der JPEG-Dekoder auf dem Gerät
 * es liefert, verkleinert auf die Größe auf dem Schirm. styr_start()
 * dekodiert alle Fotos vor dem ersten Bild, damit das nie zwischen zwei
 * Bildern geschieht. */
static const lv_image_dsc_t *foto_holen(const char *datei)
{
	foto_t *frei = NULL;
	for (int i = 0; i < 4; i++) {
		if (fotos[i].datei && strcmp(fotos[i].datei, datei) == 0) return &fotos[i].dsc;
		if (!fotos[i].datei && !frei) frei = &fotos[i];
	}
	if (!frei) return NULL;
	FILE *f = fopen(datei, "rb");
	if (!f) return NULL;
	fseek(f, 0, SEEK_END);
	long groesse = ftell(f);
	fseek(f, 0, SEEK_SET);
	unsigned char *roh = groesse > 0 ? malloc((size_t)groesse) : NULL;
	bool gelesen = roh && fread(roh, 1, (size_t)groesse, f) == (size_t)groesse;
	fclose(f);
	if (!gelesen) {
		free(roh);
		return NULL;
	}
	unsigned char *buf = NULL;
	unsigned w = 0, h = 0;
	uint64_t ab = web_us();
	unsigned err = lodepng_decode24(&buf, &w, &h, roh, (size_t)groesse);
	messung_dauer("Foto dekodieren (PNG)", web_us() - ab);
	free(roh);
	if (err || !buf) return NULL;
	/* LVGLs lodepng legt einen lv_draw_buf_t* in buf ab. */
	lv_draw_buf_t *dec = (lv_draw_buf_t *)buf;
	const unsigned char *rgb = dec->data;
	uint16_t *voll = malloc((size_t)w * h * 2);
	frei->px = malloc((size_t)Z_FOTO_B * Z_FOTO_H * 2);
	if (!voll || !frei->px) {
		free(voll);
		lv_draw_buf_destroy(dec);
		return NULL;
	}
	for (size_t i = 0; i < (size_t)w * h; i++)
		voll[i] = (uint16_t)(((rgb[i * 3] >> 3) << 11) | ((rgb[i * 3 + 1] >> 2) << 5) | (rgb[i * 3 + 2] >> 3));
	lv_draw_buf_destroy(dec);
	/* Wie auf dem Gerät: einmal auf die Größe auf dem Schirm. */
	foto_fuellend(voll, (int)w, (int)h, (int)w, frei->px, Z_FOTO_B, Z_FOTO_H);
	free(voll);
	w = Z_FOTO_B;
	h = Z_FOTO_H;
	memset(&frei->dsc, 0, sizeof(frei->dsc));
	frei->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
	frei->dsc.header.cf = LV_COLOR_FORMAT_RGB565;
	frei->dsc.header.w = w;
	frei->dsc.header.h = h;
	frei->dsc.header.stride = w * 2;
	frei->dsc.data = (const uint8_t *)frei->px;
	frei->dsc.data_size = w * h * 2;
	frei->datei = datei;
	return &frei->dsc;
}

static void bild_antworten(const char *pfad, int wert)
{
	(void)wert;
	const lv_image_dsc_t *d = NULL;
	if (st.erreichbar && ablauf.gekoppelt) {
		/* /waage/v1/bild/<art>/<foto-id>?b=..&h=.. */
		const char *id = strrchr(pfad, '/');
		char foto_id[32] = "";
		if (id) {
			snprintf(foto_id, sizeof(foto_id), "%s", id + 1);
			char *q = strchr(foto_id, '?');
			if (q) *q = '\0';
		}
		const char *datei = bsp_foto_datei(foto_id);
		if (datei) d = foto_holen(datei);
	}
	if (d) oberflaeche_bild(d);
	ablauf.jetzt_ms = web_ms();
	ablauf_bild(&ablauf, pfad, d != NULL);
}

void styr_bild_laden(const char *pfad)
{
	spaeter(300, bild_antworten, pfad, 0);
}
