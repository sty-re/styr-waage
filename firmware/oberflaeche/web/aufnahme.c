/*
 * Aufnehmen beim gespielten Styr: was lib/aufnahme.ts und
 * lib/server/waage_aufnahme.ts im Repo styr tun, in klein. Regeln und
 * Felder nach docs/schnittstelle.md › Aufnehmen. Der ganze Zustand liegt
 * in einer Struktur, Rückgängig legt den vorigen Stand zurück.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "web.h"

#define SCHRITTE_MAX 24
#define ZUTATEN_MAX 8
#define NEBENBEI_MAX 3
#define ZURUECK_MAX 20

typedef struct {
	int id;
	char name[STAND_NAME_MAX];
	float menge;                /* < 0: keine */
	char einheit[24];
	bool gemessen;
	float soll;                 /* Nachkochen: was im Rezept steht */
} zutat_t;

typedef struct {
	int id;
	char verb[STAND_AUFNAHME_VERB_MAX];
	char text[STAND_AUFNAHME_TEXT_MAX];
	bool allein;
	int32_t dauer_s;            /* Nachkochen: aus dem Rezept */
	int32_t gemessen_s;         /* < 0: noch nicht fertig */
	uint32_t beginn_ms;
	int anzahl;
	zutat_t zutaten[ZUTATEN_MAX];
} schritt_t;

typedef struct {
	bool durchsehen;
	int anzahl;
	schritt_t schritte[SCHRITTE_MAX];
	int jetzt;                  /* Id des Schritts, 0: keiner */
	bool laeuft;                /* er hat schon ein Verb und eine Uhr */
	int nebenbei[NEBENBEI_MAX];
	int anzahl_nebenbei;
	int zuletzt;
	int tara_nr;
	int tara_g;
} lage_t;

static struct {
	bool da;
	int nr;                     /* zählt die Aufnahmen, für die Id */
	const bsp_rezept_t *rezept; /* wird nachgekocht, sonst NULL */
	int naechste_id;
	lage_t l;
	lage_t vorher[ZURUECK_MAX];
	int anzahl_vorher;
	int gramm;                  /* was ruhig liegt, 0: nichts */
	int geraten_g;
} auf;

/* --- Was der gespielte Haushalt kennt ------------------------------------- */

static const struct {
	const char *name;
	int g;                      /* übliche Menge, 0: wird nicht gewogen */
} BEKANNT[] = {
	{"Mehl", 500}, {"Zucker", 100}, {"Butter", 125}, {"Hackfleisch", 500}, {"Tomaten", 800}, {"Zwiebeln", 150},
	{"Möhren", 200}, {"Kartoffeln", 1000}, {"Reis", 250}, {"Nudeln", 400}, {"Milch", 250}, {"Sahne", 200},
	{"Käse", 150}, {"Parmesan", 60}, {"Mozzarella", 250}, {"Joghurt", 300}, {"Quark", 500}, {"Haferflocken", 120},
	{"Wasser", 350}, {"Lauch", 300}, {"Paprika", 350}, {"Champignons", 250}, {"Äpfel", 600}, {"Bananen", 240},
	{"Schokolade", 200}, {"Nüsse", 80}, {"Linsen", 250}, {"Kichererbsen", 240}, {"Hefe", 7}, {"Salz", 10},
	{"Buttermilch", 500}, {"Kokosmilch", 400}, {"Weizenvollkornmehl", 400}, {"Öl", 0}, {"Olivenöl", 0},
	{"Knoblauch", 0}, {"Eier", 0}, {"Pfeffer", 0}, {"Zimt", 0}, {"Petersilie", 0},
};
#define BEKANNT_N ((int)(sizeof(BEKANNT) / sizeof(BEKANNT[0])))

static const struct {
	const char *name;
	bool allein;
} VERBEN[] = {
	{"Schneiden", false}, {"Mischen", false}, {"Anbraten", false}, {"Köcheln", true}, {"Kneten", false}, {"Backen", true},
	{"Dazugeben", false}, {"Verrühren", false}, {"Ruhen", true}, {"Kochen", true}, {"Pürieren", false}, {"Abschmecken", false},
	{"Schmelzen", false}, {"Vorheizen", true}, {"Kühlen", true}, {"Schichten", false}, {"Anrichten", false},
};
#define VERBEN_N ((int)(sizeof(VERBEN) / sizeof(VERBEN[0])))

/* --- Suchen im Zustand ------------------------------------------------------ */

static schritt_t *schritt_mit(int id)
{
	for (int i = 0; id > 0 && i < auf.l.anzahl; i++)
		if (auf.l.schritte[i].id == id) return &auf.l.schritte[i];
	return NULL;
}

static zutat_t *zutat_mit(int id, schritt_t **wo)
{
	for (int i = 0; id > 0 && i < auf.l.anzahl; i++)
		for (int k = 0; k < auf.l.schritte[i].anzahl; k++)
			if (auf.l.schritte[i].zutaten[k].id == id) {
				if (wo) *wo = &auf.l.schritte[i];
				return &auf.l.schritte[i].zutaten[k];
			}
	return NULL;
}

/* "s12" oder "z7" */
static int nummer(const char *id) { return id[0] ? atoi(id + 1) : 0; }

static int nebenbei_stelle(int id)
{
	for (int i = 0; i < auf.l.anzahl_nebenbei; i++)
		if (auf.l.nebenbei[i] == id) return i;
	return -1;
}

static bool schon_genannt(const char *name)
{
	for (int i = 0; i < auf.l.anzahl; i++)
		for (int k = 0; k < auf.l.schritte[i].anzahl; k++) {
			const zutat_t *z = &auf.l.schritte[i].zutaten[k];
			if (strcmp(z->name, name) == 0 && (!auf.rezept || z->gemessen)) return true;
		}
	return false;
}

/* --- Vorschläge ---------------------------------------------------------------- */

static int namen_raten(const char *aus[STAND_AUFNAHME_NAMEN_MAX])
{
	int n = 0;
	/* Beim Nachkochen steht vorn, was dem Rezept noch fehlt. */
	if (auf.rezept) {
		const schritt_t *j = schritt_mit(auf.l.jetzt);
		for (int i = 0; i <= auf.l.anzahl; i++) {
			const schritt_t *s = i == 0 ? j : &auf.l.schritte[i - 1];
			if (!s || (i > 0 && s == j)) continue;
			for (int k = 0; k < s->anzahl && n < 3; k++)
				if (!s->zutaten[k].gemessen && s->zutaten[k].soll > 0) aus[n++] = s->zutaten[k].name;
		}
	}
	/* Dann, was üblicherweise etwa so viel wiegt. Schon Genanntes hinten. */
	bool drin[BEKANNT_N] = {false};
	while (n < STAND_AUFNAHME_NAMEN_MAX) {
		int beste = -1;
		double punkte = -1e9;
		for (int i = 0; i < BEKANNT_N; i++) {
			if (drin[i] || (auf.gramm > 0 && BEKANNT[i].g == 0)) continue;
			double p = auf.gramm > 0 ? -fabs(log((double)auf.gramm / BEKANNT[i].g)) : BEKANNT[i].g == 0 ? 1 : -i * 0.01;
			if (schon_genannt(BEKANNT[i].name)) p -= 1.5;
			if (p > punkte) {
				punkte = p;
				beste = i;
			}
		}
		if (beste < 0) break;
		drin[beste] = true;
		bool doppelt = false;
		for (int k = 0; k < n; k++) doppelt |= strcmp(aus[k], BEKANNT[beste].name) == 0;
		if (!doppelt) aus[n++] = BEKANNT[beste].name;
	}
	return n;
}

/* Was eben getan wurde, steht hinten. */
static int verben_raten(const char *aus[STAND_AUFNAHME_VERBEN_MAX])
{
	const char *davor = "";
	for (int i = 0; i < auf.l.anzahl; i++)
		if (auf.l.schritte[i].verb[0]) davor = auf.l.schritte[i].verb;
	int n = 0;
	for (int i = 0; i < VERBEN_N && n < STAND_AUFNAHME_VERBEN_MAX; i++)
		if (strcmp(VERBEN[i].name, davor) != 0) aus[n++] = VERBEN[i].name;
	return n;
}

/* --- Der Stand ------------------------------------------------------------------- */

static void lauf_schreiben(puffer_t *b, const schritt_t *s, uint32_t jetzt)
{
	anhaengen(b, "{\"id\":\"s%d\",\"verb\":", s->id);
	text_anhaengen(b, s->verb[0] ? s->verb : s->text);
	anhaengen(b, ",\"gelaufen_ms\":%d", s->gemessen_s >= 0 || !s->beginn_ms ? 0 : (int)(jetzt - s->beginn_ms));
}

static void titel_raten(char *aus, size_t n)
{
	const zutat_t *a = NULL, *b = NULL;
	for (int i = 0; i < auf.l.anzahl; i++)
		for (int k = 0; k < auf.l.schritte[i].anzahl; k++) {
			const zutat_t *z = &auf.l.schritte[i].zutaten[k];
			if (strncmp(z->name, "Zutat ", 6) == 0) continue;
			if (!a || z->menge > a->menge) {
				b = a;
				a = z;
			} else if (!b || z->menge > b->menge) b = z;
		}
	if (a && b) snprintf(aus, n, "%s mit %s", a->name, b->name);
	else snprintf(aus, n, "%s", a ? a->name : "Neues Rezept");
}

static int anders_zaehlen(void)
{
	int n = 0;
	for (int i = 0; i < auf.l.anzahl; i++) {
		const schritt_t *s = &auf.l.schritte[i];
		for (int k = 0; k < s->anzahl; k++) {
			const zutat_t *z = &s->zutaten[k];
			if (z->soll <= 0 || (z->gemessen && fabsf(z->menge - z->soll) > z->soll * 0.03f)) n++;
		}
		if (s->dauer_s > 0 && s->gemessen_s > 0 && abs(s->gemessen_s - s->dauer_s) > s->dauer_s / 10) n++;
	}
	return n;
}

void auf_styr_schreiben(puffer_t *b, uint32_t jetzt)
{
	if (!auf.da) return;
	const lage_t *l = &auf.l;
	const schritt_t *s = schritt_mit(l->jetzt);
	const char *ansicht = l->durchsehen ? "durchsehen" : s && l->laeuft ? "uhr" : s && s->anzahl > 0 ? "verb" : "wiegen";
	char titel[STAND_NAME_MAX] = "";
	if (auf.rezept) snprintf(titel, sizeof(titel), "%s", auf.rezept->titel);
	else if (l->durchsehen) titel_raten(titel, sizeof(titel));
	int nr = s ? (int)(s - l->schritte) + 1 : l->anzahl + (l->durchsehen ? 0 : 1);
	anhaengen(b, ",\"aufnahme\":{\"id\":\"a%d\",\"rezept\":\"neu\",\"art\":\"%s\",\"titel\":", auf.nr, auf.rezept ? "nachkochen" : "neu");
	text_anhaengen(b, titel);
	anhaengen(b, ",\"ansicht\":\"%s\",\"nr\":%d,\"schritt\":", ansicht, nr);
	if (s) {
		lauf_schreiben(b, s, jetzt);
		anhaengen(b, ",\"text\":");
		text_anhaengen(b, s->text);
		anhaengen(b, ",\"laeuft\":%s,\"allein\":%s", l->laeuft ? "true" : "false", s->allein ? "true" : "false");
		if (auf.rezept && s->dauer_s > 0) anhaengen(b, ",\"dauer_ms\":%d", (int)s->dauer_s * 1000);
		anhaengen(b, "}");
	} else {
		anhaengen(b, "null");
	}
	anhaengen(b, ",\"zutaten\":[");
	for (int i = 0; s && i < s->anzahl; i++) {
		const zutat_t *z = &s->zutaten[i];
		anhaengen(b, "%s{\"id\":\"z%d\",\"name\":", i ? "," : "", z->id);
		text_anhaengen(b, z->name);
		if (z->menge >= 0) anhaengen(b, ",\"menge\":%g,\"einheit\":", (double)z->menge);
		else anhaengen(b, ",\"menge\":null,\"einheit\":");
		if (z->einheit[0]) text_anhaengen(b, z->einheit);
		else anhaengen(b, "null");
		anhaengen(b, ",\"gemessen\":%s}", z->gemessen ? "true" : "false");
	}
	anhaengen(b, "],\"nebenbei\":[");
	for (int i = 0; i < l->anzahl_nebenbei; i++) {
		if (i) anhaengen(b, ",");
		lauf_schreiben(b, schritt_mit(l->nebenbei[i]), jetzt);
		anhaengen(b, "}");
	}
	anhaengen(b, "],\"zuletzt\":");
	if (l->zuletzt) anhaengen(b, "\"z%d\"", l->zuletzt);
	else anhaengen(b, "null");
	const char *t[STAND_AUFNAHME_VERBEN_MAX];
	int n = l->durchsehen ? 0 : namen_raten(t);
	auf.geraten_g = auf.gramm;
	anhaengen(b, ",\"vorschlaege\":[");
	for (int i = 0; i < n; i++) {
		if (i) anhaengen(b, ",");
		text_anhaengen(b, t[i]);
	}
	n = l->durchsehen ? 0 : verben_raten(t);
	anhaengen(b, "],\"verben\":[");
	for (int i = 0; i < n; i++) {
		if (i) anhaengen(b, ",");
		text_anhaengen(b, t[i]);
	}
	anhaengen(b, "],\"zurueck\":%s,\"tara\":{\"nr\":%d,\"g\":%d}", auf.anzahl_vorher > 0 ? "true" : "false", l->tara_nr, l->tara_g);
	if (auf.rezept && l->durchsehen) anhaengen(b, ",\"anders\":%d", anders_zaehlen());
	anhaengen(b, "}");
}

/* --- Handeln ------------------------------------------------------------------------ */

static void satz_bauen(schritt_t *s)
{
	if (auf.rezept || !s->verb[0]) return;
	puffer_t b = {s->text, sizeof(s->text), 0};
	s->text[0] = '\0';
	for (int i = 0; i < s->anzahl; i++) anhaengen(&b, "%s%s", i == 0 ? "" : i + 1 == s->anzahl ? " und " : ", ", s->zutaten[i].name);
	char v[STAND_AUFNAHME_VERB_MAX];
	snprintf(v, sizeof(v), "%s", s->verb);
	if (s->anzahl > 0 && v[0] >= 'A' && v[0] <= 'Z') v[0] = (char)(v[0] + 32);
	anhaengen(&b, "%s%s%s.", s->anzahl ? " " : "", v, s->allein ? " lassen" : "");
}

static void verb_setzen(schritt_t *s, const char *verb)
{
	snprintf(s->verb, sizeof(s->verb), "%s", verb);
	s->allein = false;
	for (int i = 0; i < VERBEN_N; i++)
		if (strcmp(VERBEN[i].name, verb) == 0) s->allein = VERBEN[i].allein;
	satz_bauen(s);
}

static void schritt_weg(int id)
{
	lage_t *l = &auf.l;
	schritt_t *s = schritt_mit(id);
	if (!s) return;
	int i = (int)(s - l->schritte), n = nebenbei_stelle(id);
	memmove(s, s + 1, sizeof(*s) * (size_t)(l->anzahl - i - 1));
	l->anzahl--;
	if (n >= 0) {
		memmove(&l->nebenbei[n], &l->nebenbei[n + 1], sizeof(int) * (size_t)(l->anzahl_nebenbei - n - 1));
		l->anzahl_nebenbei--;
	}
	if (l->jetzt == id) l->jetzt = 0;
}

static void abschliessen(int id, uint32_t jetzt)
{
	lage_t *l = &auf.l;
	schritt_t *s = schritt_mit(id);
	if (!s) return;
	bool lief = l->jetzt != id || l->laeuft;
	int n = nebenbei_stelle(id);
	if (n >= 0) {
		memmove(&l->nebenbei[n], &l->nebenbei[n + 1], sizeof(int) * (size_t)(l->anzahl_nebenbei - n - 1));
		l->anzahl_nebenbei--;
	}
	if (l->jetzt == id) l->jetzt = 0;
	if (!s->verb[0] && !s->text[0]) {
		if (s->anzahl == 0) {
			schritt_weg(id);
			return;
		}
		verb_setzen(s, "Dazugeben");
	}
	s->gemessen_s = lief && s->beginn_ms ? (int32_t)((jetzt - s->beginn_ms) / 1000) : 0;
}

/* Platz für den nächsten Schritt: Was allein läuft, läuft weiter. */
static void beiseite(uint32_t jetzt)
{
	lage_t *l = &auf.l;
	schritt_t *s = schritt_mit(l->jetzt);
	if (!s) return;
	if (s->allein && l->laeuft) {
		if (l->anzahl_nebenbei == NEBENBEI_MAX) abschliessen(l->nebenbei[0], jetzt);
		l->nebenbei[l->anzahl_nebenbei++] = s->id;
		l->jetzt = 0;
	} else {
		abschliessen(s->id, jetzt);
	}
}

static schritt_t *schritt_anlegen(void)
{
	lage_t *l = &auf.l;
	if (l->anzahl == SCHRITTE_MAX) return NULL;
	schritt_t *s = &l->schritte[l->anzahl++];
	memset(s, 0, sizeof(*s));
	s->id = ++auf.naechste_id;
	s->gemessen_s = -1;
	l->jetzt = s->id;
	l->laeuft = false;
	return s;
}

static void beginnen(schritt_t *s, uint32_t jetzt)
{
	auf.l.jetzt = s->id;
	auf.l.laeuft = true;
	s->beginn_ms = jetzt ? jetzt : 1;
	s->gemessen_s = -1;
}

/* Nachkochen: der nächste Schritt des Rezepts. */
static void rezept_weiter(uint32_t jetzt)
{
	if (!auf.rezept || auf.l.jetzt) return;
	for (int i = 0; i < auf.l.anzahl; i++) {
		schritt_t *s = &auf.l.schritte[i];
		if (s->gemessen_s < 0 && nebenbei_stelle(s->id) < 0) {
			beginnen(s, jetzt);
			return;
		}
	}
}

static int zutat_eintragen(const char *name, float menge, const char *einheit, bool gemessen, bool dazu, uint32_t jetzt)
{
	lage_t *l = &auf.l;
	/* Nennt das Rezept sie und fehlt sie noch, wird sie dort gemessen. */
	if (auf.rezept) {
		for (int i = 0; i < l->anzahl; i++)
			for (int k = 0; k < l->schritte[i].anzahl; k++) {
				zutat_t *z = &l->schritte[i].zutaten[k];
				if (z->gemessen || strcmp(z->name, name) != 0) continue;
				if (menge >= 0) z->menge = menge;
				z->gemessen = true;
				l->zuletzt = z->id;
				return 200;
			}
	}
	schritt_t *s = schritt_mit(l->jetzt);
	if (!s || (s->allein && l->laeuft && !dazu && !auf.rezept)) {
		beiseite(jetzt);
		s = schritt_anlegen();
	}
	if (!s || s->anzahl == ZUTATEN_MAX) return 409;
	zutat_t *z = &s->zutaten[s->anzahl++];
	memset(z, 0, sizeof(*z));
	z->id = ++auf.naechste_id;
	if (name[0]) snprintf(z->name, sizeof(z->name), "%s", name);
	else {
		int n = 1;
		for (int i = 0; i < l->anzahl; i++)
			for (int k = 0; k < l->schritte[i].anzahl; k++) n += strncmp(l->schritte[i].zutaten[k].name, "Zutat ", 6) == 0;
		snprintf(z->name, sizeof(z->name), "Zutat %d", n);
	}
	z->menge = menge;
	snprintf(z->einheit, sizeof(z->einheit), "%s", einheit);
	z->gemessen = gemessen;
	l->zuletzt = z->id;
	satz_bauen(s);
	return 200;
}

static void aus_rezept(const bsp_rezept_t *r, uint32_t jetzt)
{
	lage_t *l = &auf.l;
	for (int i = 0; i < r->anzahl_schritte; i++) {
		schritt_t *s = schritt_anlegen();
		snprintf(s->text, sizeof(s->text), "%s", r->schritte[i].text);
		s->dauer_s = minuten_im_schritt(s->text) * 60;
	}
	for (int i = 0; i < r->anzahl_zutaten; i++) {
		const bsp_zutat_t *q = &r->zutaten[i];
		if (q->g <= 0) continue;
		/* q->seite zählt Sätze, hier zählen Schritte. */
		int satz = 0, wo = 0;
		for (int k = 0; k < r->anzahl_schritte; k++) {
			for (const char *p = r->schritte[k].text; p; p = strstr(p + 1, ". ")) satz++;
			if (satz >= q->seite) {
				wo = k;
				break;
			}
		}
		schritt_t *s = &l->schritte[wo];
		if (s->anzahl == ZUTATEN_MAX) continue;
		zutat_t *z = &s->zutaten[s->anzahl++];
		memset(z, 0, sizeof(*z));
		z->id = ++auf.naechste_id;
		snprintf(z->name, sizeof(z->name), "%s", q->name);
		z->menge = z->soll = q->g;
		snprintf(z->einheit, sizeof(z->einheit), "g");
	}
	l->jetzt = 0;
	rezept_weiter(jetzt);
}

static float rund(float g)
{
	if (g < 20) return roundf(g);
	float grob = g < 100 ? 5.0f : g < 1000 ? 50.0f : 100.0f;
	float r = roundf(g / grob) * grob;
	return fabsf(r - g) <= g * 0.03f ? r : roundf(g / 10.0f) * 10.0f;
}

/* Aus der Aufnahme wird ein Rezept, das in Entdecken steht. */
static void sichern(bool runden)
{
	char titel[STAND_NAME_MAX];
	titel_raten(titel, sizeof(titel));
	bsp_rezept_t *r = bsp_eigenes_neu(titel);
	int32_t summe = 0;
	for (int i = 0; i < auf.l.anzahl; i++) {
		const schritt_t *s = &auf.l.schritte[i];
		for (int k = 0; k < s->anzahl; k++) {
			const zutat_t *z = &s->zutaten[k];
			char menge[48] = "", m[24];
			float w = z->gemessen && runden ? rund(z->menge) : z->menge;
			if (w >= 0) {
				aufnahme_menge_text(m, sizeof(m), w);
				snprintf(menge, sizeof(menge), "%s%s%s", m, z->einheit[0] ? " " : "", z->einheit);
			}
			bsp_eigene_zutat(r, z->name, menge, strcmp(z->einheit, "g") == 0 ? w : 0, i + 1);
		}
		char text[STAND_AUFNAHME_TEXT_MAX + 24];
		int min = (s->gemessen_s + 30) / 60;
		if (min > 0) snprintf(text, sizeof(text), "%.*s, %d Minuten.", (int)strlen(s->text) - 1, s->text, min);
		else snprintf(text, sizeof(text), "%s", s->text);
		bsp_eigener_schritt(r, text);
		summe += s->gemessen_s;
	}
	r->minuten = (summe + 59) / 60;
}

/* --- Meldungen -------------------------------------------------------------------------- */

static void merken(void)
{
	if (auf.anzahl_vorher == ZURUECK_MAX) {
		memmove(&auf.vorher[0], &auf.vorher[1], sizeof(lage_t) * (ZURUECK_MAX - 1));
		auf.anzahl_vorher--;
	}
	auf.vorher[auf.anzahl_vorher++] = auf.l;
}

static void zuruecknehmen(void)
{
	int nr = auf.l.tara_nr;
	/* Was dabei tariert wurde: der Unterschied zum Stand davor. */
	int g = 0;
	lage_t *v = &auf.vorher[--auf.anzahl_vorher];
	if (nr > v->tara_nr) {
		schritt_t *wo;
		zutat_t *z = zutat_mit(auf.l.zuletzt, &wo);
		if (z) g = (int)z->menge;
	}
	auf.l = *v;
	auf.l.tara_nr = nr;
	if (g) {
		auf.l.tara_nr++;
		auf.l.tara_g = -g;
	}
}

int auf_styr_melden(const json_t *j, const char *art, uint32_t jetzt, const char **fehler)
{
	char name[STAND_NAME_MAX] = "", verb[STAND_AUFNAHME_VERB_MAX] = "", einheit[24] = "", id[STAND_ID_MAX] = "";
	int schritt, zutat;
	json_feld_text(j, 0, "name", name, sizeof(name));
	json_feld_text(j, 0, "verb", verb, sizeof(verb));
	json_feld_text(j, 0, "einheit", einheit, sizeof(einheit));
	json_feld_text(j, 0, "schritt", id, sizeof(id));
	schritt = nummer(id);
	json_feld_text(j, 0, "zutat", id, sizeof(id));
	zutat = nummer(id);
	float menge = (float)json_feld_zahl(j, 0, "menge", -1);
	bool dazu = json_feld_bool(j, 0, "dazu", false);
	lage_t *l = &auf.l;

	if (strcmp(art, "beginnen") == 0) {
		json_feld_text(j, 0, "rezept", id, sizeof(id));
		const bsp_rezept_t *r = id[0] ? rezept_suchen(id) : NULL;
		if (id[0] && !r) return *fehler = "Dieses Rezept gibt es nicht (mehr).", 404;
		int nr = auf.nr + 1, g = auf.gramm;
		memset(&auf, 0, sizeof(auf));
		auf.da = true;
		auf.nr = nr;
		auf.gramm = g;
		auf.rezept = r;
		if (r) aus_rezept(r, jetzt);
		return 200;
	}
	json_feld_text(j, 0, "aufnahme", id, sizeof(id));
	if (!auf.da || nummer(id) != auf.nr) return *fehler = "Diese Aufnahme läuft nicht mehr.", 409;
	if (strcmp(art, "zurueck") == 0) {
		if (auf.anzahl_vorher > 0) zuruecknehmen();
		return 200;
	}
	if (strcmp(art, "verwerfen") == 0) {
		auf.da = false;
		return 200;
	}
	if (strcmp(art, "fertig") == 0) {
		if (auf.rezept) return *fehler = "Was davon ins Rezept soll, wird am Telefon gewählt.", 409;
		sichern(json_feld_bool(j, 0, "runden", true));
		auf.da = false;
		return 200;
	}

	if (strcmp(art, "wiegen") == 0 && (int)json_feld_zahl(j, 0, "tara_nr", l->tara_nr) != l->tara_nr)
		return *fehler = "Das ist schon eingetragen.", 409;

	merken();
	int status = 200;
	schritt_t *s;
	zutat_t *z;
	if (strcmp(art, "wiegen") == 0) {
		int g = (int)json_feld_zahl(j, 0, "g", 0);
		status = l->durchsehen ? 409 : g > 0 ? zutat_eintragen(name, (float)g, "g", true, dazu, jetzt) : 400;
		if (status == 200) {
			l->tara_nr++;
			l->tara_g = g;
			auf.gramm = 0;
		}
	} else if (strcmp(art, "zutat") == 0) {
		status = l->durchsehen ? 409 : zutat_eintragen(name, menge, einheit, false, dazu, jetzt);
	} else if (strcmp(art, "benennen") == 0 || strcmp(art, "menge") == 0 || (strcmp(art, "loeschen") == 0 && zutat)) {
		if ((z = zutat_mit(zutat, &s)) == NULL) status = 409;
		else if (art[0] == 'b') snprintf(z->name, sizeof(z->name), "%s", name);
		else if (art[0] == 'm') {
			z->menge = menge;
			snprintf(z->einheit, sizeof(z->einheit), "%s", einheit);
			z->gemessen = auf.rezept != NULL;
		} else {
			int i = (int)(z - s->zutaten);
			memmove(z, z + 1, sizeof(*z) * (size_t)(s->anzahl - i - 1));
			s->anzahl--;
			if (l->zuletzt == zutat) l->zuletzt = 0;
			if (s->anzahl == 0 && l->jetzt == s->id && !l->laeuft) {
				schritt_weg(s->id);
				s = NULL;
			}
		}
		if (status == 200 && s) satz_bauen(s);
	} else if (strcmp(art, "loeschen") == 0 || strcmp(art, "zeit") == 0) {
		if ((s = schritt_mit(schritt)) == NULL) status = 409;
		else if (art[0] == 'l') {
			schritt_weg(schritt);
			rezept_weiter(jetzt);
		} else s->beginn_ms = jetzt - (uint32_t)json_feld_zahl(j, 0, "sekunden", 0) * 1000u;
	} else if (strcmp(art, "verb") == 0) {
		if (schritt) {
			if ((s = schritt_mit(schritt)) != NULL) verb_setzen(s, verb);
			else status = 409;
		} else {
			s = l->laeuft ? NULL : schritt_mit(l->jetzt);
			if (!s) {
				beiseite(jetzt);
				s = schritt_anlegen();
			}
			if (s) {
				verb_setzen(s, verb);
				beginnen(s, jetzt);
			} else status = 409;
		}
	} else if (strcmp(art, "schritt_fertig") == 0) {
		abschliessen(schritt ? schritt : l->jetzt, jetzt);
		rezept_weiter(jetzt);
	} else if (strcmp(art, "beenden") == 0) {
		while (l->anzahl_nebenbei > 0) abschliessen(l->nebenbei[0], jetzt);
		if (l->jetzt) abschliessen(l->jetzt, jetzt);
		l->durchsehen = true;
	} else {
		status = 400;
	}
	if (status != 200) {
		auf.l = auf.vorher[--auf.anzahl_vorher];
		*fehler = "Das gibt es nicht mehr.";
	}
	return status;
}

bool auf_styr_gewicht(int g, bool stabil, int tara_nr)
{
	/* Vor dem letzten Nullstellen gemessen, kommt erst jetzt an. */
	if (auf.da && tara_nr >= 0 && tara_nr != auf.l.tara_nr) return false;
	auf.gramm = stabil && g >= 2 ? g : 0;
	if (!auf.da || auf.l.durchsehen) return false;
	int ab = abs(auf.gramm - auf.geraten_g), grenze = auf.geraten_g * 3 / 100;
	return ab > (grenze > 2 ? grenze : 2);
}

void auf_styr_start(void) { memset(&auf, 0, sizeof(auf)); }

/* --- Suche nach Namen ---------------------------------------------------------------------- */

/* Klein, für den Vergleich; Umlaute wie im Kern. */
static void falten(char *aus, size_t n, const char *t)
{
	size_t i = 0;
	for (; *t && i + 1 < n; t++) {
		unsigned char c = (unsigned char)*t;
		if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 32);
		if (i > 0 && (unsigned char)aus[i - 1] == 0xC3 && c >= 0x80 && c <= 0x9E) c = (unsigned char)(c + 0x20);
		aus[i++] = (char)c;
	}
	aus[i] = '\0';
}

void auf_styr_namen(puffer_t *b, const char *q)
{
	char such[STAND_NAME_MAX], f[STAND_NAME_MAX];
	falten(such, sizeof(such), q);
	bool genau = false;
	int n = 0;
	anhaengen(b, "{\"namen\":[");
	/* Erst, was so anfängt, dann, was es enthält. */
	for (int pass = 0; pass < 2 && such[0]; pass++) {
		for (int i = 0; i < BEKANNT_N && n < 8; i++) {
			falten(f, sizeof(f), BEKANNT[i].name);
			const char *wo = strstr(f, such);
			if (!wo || (wo == f) != (pass == 0)) continue;
			if (strcmp(f, such) == 0) genau = true;
			if (n++) anhaengen(b, ",");
			text_anhaengen(b, BEKANNT[i].name);
		}
	}
	anhaengen(b, "],\"eigener\":");
	if (genau || !such[0]) anhaengen(b, "null}");
	else {
		char eigen[STAND_NAME_MAX];
		snprintf(eigen, sizeof(eigen), "%s", q);
		if (eigen[0] >= 'a' && eigen[0] <= 'z') eigen[0] = (char)(eigen[0] - 32);
		text_anhaengen(b, eigen);
		anhaengen(b, "}");
	}
}
