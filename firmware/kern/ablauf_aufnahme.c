/*
 * Aufnehmen im Ablauf: welche Seite dran ist, was Drehen, Drücken und
 * Tippen dort tun, und welche Meldung daraus wird.
 *
 * Welche Seite unten liegt, sagt Styr (ansicht). Darüber liegt, was jemand
 * geöffnet hat (auf.unter), und "Was ist das?", sobald etwas Neues ruhig
 * auf der Platte liegt (auf.liegt). Die Waage zeigt nichts im Voraus: Nach
 * einer Meldung bleibt die Seite stehen, bis Styr geantwortet und einen
 * neuen Stand geschickt hat (auf.wartet).
 */
#include "ablauf_intern.h"

#include <stdio.h>
#include <string.h>

/* Nennt die gute Antwort keine Nummer und kam kein Stand, hat sich nichts
 * geändert. */
#define OHNE_STAND_MS 1500u
/* So lange wartet die Seite auf den Stand, den die Antwort nennt. */
#define STAND_MS 8000u
/* Länger als alle Wiederholungen des Postausgangs. */
#define ANTWORT_MS 25000u

static const char STYR_WEG[] = "Styr antwortet nicht";

bool auf_da(const ablauf_t *a)
{
	return a->stand_da && a->stand.aufnahme_da;
}

bool auf_gezeigt(const ablauf_t *a)
{
	return auf_da(a) && !a->auf.pausiert;
}

bool auf_ist_seite(seite_t s)
{
	return s >= SEITE_AUFNAHME_BEREIT && s <= SEITE_AUFNAHME_FRAGE;
}

seite_t auf_seite(const ablauf_t *a)
{
	switch (a->auf.unter) {
	case AUF_NAMEN: return SEITE_AUFNAHME_NAMEN;
	case AUF_EINGEBEN: return SEITE_AUFNAHME_EINGEBEN;
	case AUF_VERB: return SEITE_AUFNAHME_VERB;
	case AUF_ZUTAT: return SEITE_AUFNAHME_ZUTAT;
	case AUF_ZEIT: return SEITE_AUFNAHME_ZEIT;
	case AUF_LISTE: return SEITE_AUFNAHME_LISTE;
	case AUF_MENUE: return SEITE_AUFNAHME_MENUE;
	case AUF_VERWERFEN:
	case AUF_FERTIG:
	case AUF_LOESCHEN: return SEITE_AUFNAHME_FRAGE;
	case AUF_KEINE: break;
	}
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	if (s->ansicht == ANSICHT_DURCHSEHEN) return s->nachkochen ? SEITE_AUFNAHME_VERGLICHEN : SEITE_AUFNAHME_DURCHSEHEN;
	if (a->auf.liegt) return SEITE_AUFNAHME_WAS;
	return s->ansicht == ANSICHT_VERB  ? SEITE_AUFNAHME_VERB
	       : s->ansicht == ANSICHT_UHR ? SEITE_AUFNAHME_UHR
	                                   : SEITE_AUFNAHME_BEREIT;
}

bool auf_andere_seite(const ablauf_t *a) { return a->auf.unter != a->auf.gezeigt; }

void auf_seite_neu(ablauf_t *a)
{
	a->auswahl = 0;
	/* "Köcheln fertig?" fragt nach dem, was gerade angetippt wurde: Der
	 * Knopf ist vorn. Beim Verwerfen und Löschen steht er auf Behalten. */
	if (a->auf.unter == AUF_FERTIG) a->fokus_knopf = 1;
}

/* --- Lesen --------------------------------------------------------------- */

static const stand_aufnahme_zutat_t *zutat_suchen(const stand_aufnahme_t *s, const char *id)
{
	for (int i = 0; id[0] && i < s->anzahl_zutaten; i++)
		if (strcmp(s->zutaten[i].id, id) == 0) return &s->zutaten[i];
	return NULL;
}

static int nebenbei_suchen(const stand_aufnahme_t *s, const char *id)
{
	for (int i = 0; i < s->anzahl_nebenbei; i++)
		if (strcmp(s->nebenbei[i].id, id) == 0) return i;
	return -1;
}

/* Oben im Inhalt stehen die zwei neuesten: links der ältere von beiden. */
static int nebenbei_platz(const stand_aufnahme_t *s, bool rechts)
{
	int n = s->anzahl_nebenbei;
	if (rechts) return n >= 2 ? n - 1 : -1;
	return n >= 2 ? n - 2 : n - 1;
}

/* Was jetzt dazukommt, beginnt einen Schritt neben dem, der allein läuft. */
static bool daneben(const ablauf_t *a)
{
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	return s->schritt_da && s->laeuft && s->allein && !s->nachkochen && !a->auf.dazu;
}

/* Noch nichts aufgenommen: Beenden hat dann nichts zum Durchsehen. */
static bool leer(const stand_aufnahme_t *s)
{
	return !s->nachkochen && !s->zurueck && !s->schritt_da && s->anzahl_zutaten == 0 && s->anzahl_nebenbei == 0 && s->nr <= 1;
}

int ablauf_auf_zeilen(const stand_aufnahme_t *a)
{
	int nr;
	int n = 0;
	while (ablauf_auf_zeile(a, n, &nr) != AUF_ZEILE_KEINE) n++;
	return n;
}

auf_zeile_t ablauf_auf_zeile(const stand_aufnahme_t *a, int zeile, int *nr)
{
	*nr = zeile;
	if (zeile < 0) return AUF_ZEILE_KEINE;
	if (zeile < a->anzahl_zutaten) return AUF_ZEILE_ZUTAT;
	zeile -= a->anzahl_zutaten;
	/* Beim Nachkochen steht unter "verb" der Satz des Rezepts. */
	if (a->schritt_da && !a->nachkochen && zeile-- == 0) return AUF_ZEILE_VERB;
	if (a->schritt_da && zeile-- == 0) return AUF_ZEILE_ZEIT;
	*nr = zeile;
	return zeile < a->anzahl_nebenbei ? AUF_ZEILE_NEBENBEI : AUF_ZEILE_KEINE;
}

int ablauf_auf_menue(const stand_aufnahme_t *a, auf_menue_t zeilen[AUF_MENUE_ANZAHL])
{
	int n = 0;
	if (a->ansicht != ANSICHT_DURCHSEHEN) zeilen[n++] = AUF_MENUE_BEENDEN;
	zeilen[n++] = AUF_MENUE_VERWERFEN;
	zeilen[n++] = AUF_MENUE_WIEGEN;
	return n;
}

/* Seite Namen: der erste Vorschlag, der nicht schon davor zu sehen war,
 * und wie viele Zeilen rechts stehen (Eingeben, Später, Schüssel). */
static int namen_ab(const ablauf_t *a)
{
	int n = a->stand.aufnahme.anzahl_vorschlaege;
	return a->auf.zweck != ZWECK_WIEGEN ? 0 : n < 3 ? n : 3;
}

static int namen_rechts(const ablauf_t *a)
{
	return a->auf.zweck == ZWECK_WIEGEN ? 3 : a->auf.zweck == ZWECK_ZUTAT ? 2 : 1;
}

/* Und jetzt?: Das letzte Feld ist "Eingeben", deshalb höchstens elf. */
static int verben_anzahl(const ablauf_t *a)
{
	int n = a->stand.aufnahme.anzahl_verben;
	return n < 2 * AUFNAHME_FELDER ? n : 2 * AUFNAHME_FELDER - 1;
}

/* Was der gefüllte Knopf nennt, wo er wechselt. */
static const char *knopf_text(const ablauf_t *a)
{
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	switch (a->seite) {
	case SEITE_AUFNAHME_WAS: return s->anzahl_vorschlaege > 0 ? s->vorschlaege[0] : "Sp\xC3\xA4ter";
	case SEITE_AUFNAHME_NAMEN: {
		static const char *const RECHTS[] = {"Eingeben", "Sp\xC3\xA4ter", "Sch\xC3\xBCssel"};
		int ab = namen_ab(a), n = s->anzahl_vorschlaege - ab, i = a->auswahl;
		if (i < n) return s->vorschlaege[ab + i];
		if (i < n + namen_rechts(a)) return RECHTS[i - n];
		return n > 0 ? s->vorschlaege[ab] : RECHTS[0];
	}
	case SEITE_AUFNAHME_VERB: {
		int n = verben_anzahl(a), i = a->auswahl <= n ? a->auswahl : 0;
		return i < n ? s->verben[i] : "Eingeben";
	}
	default: return "";
	}
}

/* --- Was an welcher Stelle steht ------------------------------------------ */

/* Eine Sache auf der Seite, unabhängig von ihrer Stelle: art sagt, was es
 * ist, name welche davon (Id oder Text). art NULL: Dort steht nichts. */
typedef struct {
	const char *art, *name;
} ding_t;

/* Mehr Stellen hat keine Seite. */
#define STELLEN_MAX 24

static uint32_t fokus_da(const ablauf_t *a);
static int fokus(const ablauf_t *a);
static bool mit_fokus(seite_t s);

static ding_t ding_name(const stand_aufnahme_t *s, int i)
{
	return i >= 0 && i < s->anzahl_vorschlaege ? (ding_t){"name", s->vorschlaege[i]} : (ding_t){"spaeter", ""};
}

/* Seiten mit FOKUS_AUF_… */
static ding_t ding_fokus(const ablauf_t *a, int f)
{
	static const char *const ORT[FOKUS_AUF_ANZAHL] = {
		[FOKUS_AUF_KNOPF] = "knopf", [FOKUS_AUF_TITEL] = "titel",     [FOKUS_AUF_MENUE] = "menue",
		[FOKUS_AUF_LINKS] = "links", [FOKUS_AUF_RECHTS] = "rechts",   [FOKUS_AUF_ZAHL] = "zahl",
		[FOKUS_AUF_ZURUECK] = "zurueck", [FOKUS_AUF_A] = "a",         [FOKUS_AUF_B] = "b",
	};
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	if (f < 0 || f >= FOKUS_AUF_ANZAHL || !(fokus_da(a) & (1u << f))) return (ding_t){0};
	bool seite = f == FOKUS_AUF_LINKS || f == FOKUS_AUF_RECHTS;
	if (a->seite == SEITE_AUFNAHME_WAS && (seite || f == FOKUS_AUF_KNOPF))
		return ding_name(s, f == FOKUS_AUF_KNOPF ? 0 : f == FOKUS_AUF_LINKS ? 1 : 2);
	if (seite) return (ding_t){"nebenbei", s->nebenbei[nebenbei_platz(s, f == FOKUS_AUF_RECHTS)].id};
	/* "Schritt fertig" gilt dem Schritt, der gerade läuft. */
	return (ding_t){ORT[f], f == FOKUS_AUF_KNOPF && a->seite == SEITE_AUFNAHME_UHR ? s->schritt.id : ""};
}

static ding_t ding_liste(const stand_aufnahme_t *s, int i)
{
	int nr, n = ablauf_auf_zeilen(s);
	switch (ablauf_auf_zeile(s, i, &nr)) {
	case AUF_ZEILE_ZUTAT: return (ding_t){"zutat", s->zutaten[nr].id};
	case AUF_ZEILE_VERB: return (ding_t){"verb", ""};
	case AUF_ZEILE_ZEIT: return (ding_t){"zeit", ""};
	case AUF_ZEILE_NEBENBEI: return (ding_t){"nebenbei", s->nebenbei[nr].id};
	case AUF_ZEILE_KEINE: break;
	}
	return i == n ? (ding_t){"zurueck", ""} : i == n + 1 ? (ding_t){"loeschen", ""} : (ding_t){0};
}

static ding_t ding_menue(const stand_aufnahme_t *s, int i)
{
	static const char *const NAMEN[AUF_MENUE_ANZAHL] = {"beenden", "verwerfen", "wiegen"};
	auf_menue_t zeilen[AUF_MENUE_ANZAHL];
	int n = ablauf_auf_menue(s, zeilen);
	return i >= 0 && i < n ? (ding_t){NAMEN[zeilen[i]], ""} : i == n ? (ding_t){"zurueck", ""} : (ding_t){0};
}

/* Was an Stelle i steht, gezählt wie auswahl oder fokus_knopf. */
static ding_t ding(const ablauf_t *a, int i)
{
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	if (mit_fokus(a->seite)) return ding_fokus(a, i);
	switch (a->seite) {
	case SEITE_AUFNAHME_NAMEN: {
		static const char *const RECHTS[] = {"eingeben", "spaeter", "schuessel"};
		int ab = namen_ab(a), n = s->anzahl_vorschlaege - ab, r = namen_rechts(a);
		if (i < 0 || i > n + r) return (ding_t){0};
		return i < n ? ding_name(s, ab + i) : (ding_t){i < n + r ? RECHTS[i - n] : "zurueck", ""};
	}
	case SEITE_AUFNAHME_EINGEBEN: {
		const aufnahme_namen_t *t = &a->auf.namen;
		if (i >= 0 && i < t->anzahl) return (ding_t){"name", t->treffer[i]};
		return i == AUFNAHME_TREFFER_MAX && t->eigener[0] ? (ding_t){"eigener", t->eigener} : (ding_t){0};
	}
	case SEITE_AUFNAHME_VERB: {
		int n = verben_anzahl(a);
		bool offen = a->auf.unter == AUF_VERB;
		if (i >= 0 && i < n) return (ding_t){"name", s->verben[i]};
		if (i == n) return (ding_t){"eingeben", ""};
		if (i == n + 1 && (offen || s->zurueck)) return (ding_t){"zurueck", ""};
		if (i == n + 2 && !a->auf.verb_aendern) return (ding_t){"dazu", ""};
		return i == n + 3 ? (ding_t){"menue", ""} : (ding_t){0};
	}
	case SEITE_AUFNAHME_LISTE: return ding_liste(s, i);
	case SEITE_AUFNAHME_MENUE: return ding_menue(s, i);
	default: return (ding_t){0};
	}
}

static int stelle(const ablauf_t *a) { return mit_fokus(a->seite) ? fokus(a) : a->auswahl; }

void auf_merken(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	l->wahl_art = NULL;
	/* In der Tastatur zählt auswahl die Rasten. */
	if (!auf_da(a) || !auf_ist_seite(a->seite) || a->seite == SEITE_AUFNAHME_EINGEBEN) return;
	/* Vorn steht der beste Vorschlag. Wer dort steht, meint ihn und nicht
	 * den, der es vorhin war. */
	bool vorschlaege = a->seite == SEITE_AUFNAHME_NAMEN || a->seite == SEITE_AUFNAHME_VERB || a->seite == SEITE_AUFNAHME_WAS;
	if (vorschlaege && stelle(a) == 0) return;
	ding_t d = ding(a, stelle(a));
	l->wahl_art = d.art;
	if (d.art) abl_kopieren(l->wahl_name, sizeof(l->wahl_name), d.name);
}

/* Dieselbe Sache kann im neuen Stand an anderer Stelle stehen. Gibt es sie
 * nicht mehr, steht die Auswahl auf "Zurück", bei Vorschlägen vorn. */
static void auswahl_folgen(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	if (!l->wahl_art || auf_seite(a) != a->seite || auf_andere_seite(a)) return;
	int ziel = -1, hier = stelle(a);
	for (int i = -1; i < STELLEN_MAX && ziel < 0; i++) {
		int k = i < 0 ? hier : i;
		ding_t d = ding(a, k);
		if (d.art && strcmp(d.art, l->wahl_art) == 0 && strcmp(d.name, l->wahl_name) == 0) ziel = k;
	}
	if (ziel < 0) {
		ziel = 0;
		if (a->seite == SEITE_AUFNAHME_LISTE || a->seite == SEITE_AUFNAHME_MENUE)
			while (strcmp(ding(a, ziel).art, "zurueck") != 0) ziel++;
	}
	if (mit_fokus(a->seite)) a->fokus_knopf = ziel;
	else a->auswahl = ziel;
}

/* --- Wechsel von selbst ------------------------------------------------- */

static uint32_t streuen(uint32_t k, const char *t)
{
	for (const unsigned char *p = (const unsigned char *)t; *p; p++) k = (k ^ *p) * 16777619u;
	return (k ^ 0xFFu) * 16777619u;
}

void auf_kennung(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	uint32_t k = 0;
	l->gezeigt = l->unter;
	if (auf_ist_seite(a->seite)) {
		k = (2166136261u ^ (uint32_t)a->seite ^ ((uint32_t)l->unter << 8)) * 16777619u;
		/* Alles, was sich antippen lässt, und zuletzt, was der Knopf nimmt.
		 * In der Tastatur gehört der Drehknopf den Tasten. */
		for (int i = 0; i <= STELLEN_MAX; i++) {
			if (i == STELLEN_MAX && a->seite == SEITE_AUFNAHME_EINGEBEN) break;
			ding_t d = ding(a, i < STELLEN_MAX ? i : stelle(a));
			if (d.art) k = streuen(streuen(k, d.art), d.name);
		}
		k |= 1u;
	}
	if (k != l->kennung && k && !l->selbst) {
		l->gewechselt = true;
		l->gewechselt_ms = a->jetzt_ms;
	}
	l->kennung = k;
	l->selbst = false;
}

static bool gesperrt(const ablauf_t *a, eingabe_t e)
{
	/* Tippen geht immer weiter; nur ein Treffer kann eben ausgetauscht
	 * worden sein. */
	if (a->seite == SEITE_AUFNAHME_EINGEBEN && e != EINGABE_ZEILE) return false;
	return a->auf.gewechselt && !abl_vorbei(a->jetzt_ms, a->auf.gewechselt_ms, AUFNAHME_SPERRE_MS);
}

/* --- Seiten öffnen und schließen ------------------------------------------- */

static void unter_setzen(ablauf_t *a, auf_unter_t u)
{
	auf_lage_t *l = &a->auf;
	if (l->unter == AUF_EINGEBEN && u != AUF_EINGEBEN) {
		if (l->suche_war) abl_befehl(a, BEFEHL_NAMEN_ENDE);
		/* Das bricht auch ab, was noch läuft. */
		l->suche_abgebrochen = l->suche_laeuft;
		l->suche_war = l->suche_offen = false;
	}
	if (u == AUF_KEINE) {
		l->aus_liste = l->verb_aendern = false;
	}
	l->unter = u;
}

/* Ganz zu, bis auf die Seite, die Styr nennt. */
static void schliessen(ablauf_t *a)
{
	unter_setzen(a, AUF_KEINE);
	a->auf.dazu = false;
	a->auf.wiegen_wartet = false;
}

/* Von Zutat, Zeit und Rückfrage dorthin, wo sie herkamen. */
static void zurueck_zur_liste(ablauf_t *a)
{
	if (a->auf.aus_liste && a->stand.aufnahme.schritt_da) unter_setzen(a, AUF_LISTE);
	else schliessen(a);
}

static void eingeben_oeffnen(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	l->eingeben_von = l->unter;
	l->text[0] = l->gesucht[0] = '\0';
	memset(&l->namen, 0, sizeof(l->namen));
	l->suche_offen = false;
	unter_setzen(a, AUF_EINGEBEN);
}

static void namen_oeffnen(ablauf_t *a, auf_zweck_t zweck)
{
	a->auf.zweck = zweck;
	unter_setzen(a, AUF_NAMEN);
}

static void zutat_oeffnen(ablauf_t *a, const stand_aufnahme_zutat_t *z, bool aus_liste)
{
	auf_lage_t *l = &a->auf;
	l->zutat_neu = false;
	l->geaendert = false;
	abl_kopieren(l->zutat, sizeof(l->zutat), z->id);
	abl_kopieren(l->name, sizeof(l->name), z->name);
	l->menge = z->menge;
	/* "2 Zwiebeln" haben keine Einheit, gezählt wird in Stück. */
	abl_kopieren(l->einheit, sizeof(l->einheit), z->einheit[0] ? z->einheit : z->menge < 0 ? "EL" : "St\xC3\xBC" "ck");
	abl_kopieren(l->einheit_eigene, sizeof(l->einheit_eigene), l->einheit);
	unter_setzen(a, AUF_ZUTAT);
	l->aus_liste = aus_liste;
}

static void zutat_neu_oeffnen(ablauf_t *a, const char *name)
{
	auf_lage_t *l = &a->auf;
	char kopie[STAND_NAME_MAX];
	abl_kopieren(kopie, sizeof(kopie), name);
	l->zutat_neu = true;
	l->geaendert = false;
	l->zutat[0] = '\0';
	abl_kopieren(l->name, sizeof(l->name), kopie);
	l->menge = -1.0f;
	abl_kopieren(l->einheit, sizeof(l->einheit), "EL");
	l->einheit_eigene[0] = '\0';
	unter_setzen(a, AUF_ZUTAT);
}

static void fertig_fragen(ablauf_t *a, int nebenbei)
{
	if (nebenbei < 0) return;
	abl_kopieren(a->auf.schritt, sizeof(a->auf.schritt), a->stand.aufnahme.nebenbei[nebenbei].id);
	unter_setzen(a, AUF_FERTIG);
}

/* --- Meldungen --------------------------------------------------------------- */

static bool senden(ablauf_t *a, const aufnahme_meldung_t *m)
{
	auf_lage_t *l = &a->auf;
	if (l->wartet) return false;
	if (!abl_verbunden(a)) {
		abl_hinweis(a, a->gekoppelt && !a->post->nicht_gekoppelt ? STYR_WEG : "Nicht gekoppelt");
		return false;
	}
	bool beginnt = strcmp(m->art, "beginnen") == 0;
	char id[MELDUNG_ID_LAENGE + 1], k[MELDUNG_MAX];
	post_id(a->post, id);
	size_t n = meldung_aufnahme(k, sizeof(k), id, beginnt ? NULL : a->stand.aufnahme.id, m);
	if (!post_anhaengen(a->post, id, k, n, a->jetzt_ms)) {
		abl_hinweis(a, STYR_WEG);
		return false;
	}
	l->wartet = true;
	l->beginnt = beginnt;
	l->beantwortet = l->stand_kam = false;
	l->antwort_nr = 0;
	l->wartet_seite = a->seite;
	l->wartet_ms = a->jetzt_ms;
	abl_kopieren(l->wartet_id, sizeof(l->wartet_id), id);
	a->hinweis[0] = '\0';
	return true;
}

static void senden_art(ablauf_t *a, const char *art)
{
	senden(a, &(aufnahme_meldung_t){.art = art});
}

/* Zeigt der Stand schon, was die Meldung geändert hat? Was am Telefon
 * geschieht, schickt auch Stände. */
static bool stand_reicht(const ablauf_t *a)
{
	const auf_lage_t *l = &a->auf;
	if (l->antwort_nr == 0) return l->stand_kam;
	return (int32_t)(a->stand.nr - l->antwort_nr) >= 0;
}

void auf_neu_verbunden(ablauf_t *a)
{
	/* Der nächste Stand kommt nach der Antwort und zeigt sie. */
	a->stand.nr = 0;
	a->auf.antwort_nr = 0;
	a->auf.stand_kam = false;
}

/* Styr hat geantwortet und den neuen Stand geschickt. */
static void abschliessen(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	l->wartet = false;
	if (l->beginnt) {
		l->beginnt = false;
		l->pausiert = false;
		if (auf_da(a) && (a->menue == SEITE_WERKZEUGE || a->menue == SEITE_ENTDECKEN_REZEPT)) a->menue = SEITE_WIEGEN;
	}
	schliessen(a);
}

static void gescheitert(ablauf_t *a, const char *text)
{
	a->auf.wartet = a->auf.beginnt = false;
	a->auf.wiegen_wartet = false;
	abl_hinweis(a, text);
}

post_ergebnis_t ablauf_meldung_antwort(ablauf_t *a, const char *id, int status, const char *json, size_t n)
{
	auf_lage_t *l = &a->auf;
	postausgang_t *p = a->post;
	if (p->anzahl == 0 || strcmp(p->e[p->kopf].id, id) != 0) {
		/* Aufgegeben, während sie unterwegs war. */
		if (status == 401) p->nicht_gekoppelt = true;
		return POST_GUT;
	}
	bool meine = l->wartet && strcmp(id, l->wartet_id) == 0;
	json_t *j = json_unter_sperre();
	bool lesbar = meine && json && n > 0 && json_lesen(j, json, n) == 0;
	post_ergebnis_t r = post_ergebnis(p, status, a->jetzt_ms);
	switch (r) {
	case POST_GUT:
		if (!meine) break;
		l->beantwortet = true;
		l->wartet_ms = a->jetzt_ms;
		if (lesbar) {
			double nr = json_feld_zahl(j, 0, "nr", 0);
			l->antwort_nr = nr >= 1 && nr <= UINT32_MAX ? (uint32_t)nr : 0;
		}
		if (stand_reicht(a)) abschliessen(a);
		break;
	case POST_ABGELEHNT:
		if (meine) {
			char text[sizeof(a->hinweis)] = "";
			if (lesbar) json_feld_text(j, 0, "fehler", text, sizeof(text));
			gescheitert(a, text[0] ? text : "Das ging nicht");
		}
		break;
	case POST_ANTWORTET_NICHT:
	case POST_NICHT_GEKOPPELT:
		/* Der Ausgang ist geleert, auch was noch dahinter stand. */
		if (l->wartet) gescheitert(a, r == POST_NICHT_GEKOPPELT ? "Nicht gekoppelt" : STYR_WEG);
		break;
	case POST_WIEDERHOLEN: break;
	}
	abl_seite_setzen(a);
	return r;
}

void auf_beginnen(ablauf_t *a, const char *rezept)
{
	if (!rezept && auf_da(a)) {
		a->auf.pausiert = false;
		a->menue = SEITE_WIEGEN;
		return;
	}
	senden(a, &(aufnahme_meldung_t){.art = "beginnen", .rezept = rezept});
}

/* Nimmt, was liegt. Ist die Platte noch unruhig, wartet es auf Ruhe. */
static void wiegen_senden(ablauf_t *a, const char *name)
{
	auf_lage_t *l = &a->auf;
	const waage_t *w = a->waage;
	if (l->wartet) return;
	if (l->liegt && !w->stabil) {
		if (name != l->wiegen_name) abl_kopieren(l->wiegen_name, sizeof(l->wiegen_name), name);
		l->wiegen_wartet = true;
		return;
	}
	l->wiegen_wartet = false;
	/* Beim Tippen darf es schon wieder heruntergenommen sein. */
	int32_t g = l->liegt ? w->gramm : l->gewogen_g;
	if (g < 1) {
		schliessen(a);
		return;
	}
	senden(a, &(aufnahme_meldung_t){.art = "wiegen", .g = g, .name = name, .dazu = l->dazu});
}

static void verb_senden(ablauf_t *a, const char *verb)
{
	senden(a, &(aufnahme_meldung_t){
				  .art = "verb", .verb = verb, .schritt = a->auf.verb_aendern ? a->auf.schritt : NULL});
}

/* Ein Name ist gewählt, aus den Vorschlägen oder getippt. NULL: später. */
static void name_gewaehlt(ablauf_t *a, const char *name)
{
	switch (a->auf.zweck) {
	case ZWECK_WIEGEN: wiegen_senden(a, name); break;
	case ZWECK_ZUTAT: zutat_neu_oeffnen(a, name); break;
	case ZWECK_BENENNEN:
		if (name) senden(a, &(aufnahme_meldung_t){.art = "benennen", .zutat = a->auf.zutat, .name = name});
		break;
	case ZWECK_VERB:
		if (name) verb_senden(a, name);
		break;
	}
}

static void schuessel(ablauf_t *a)
{
	schliessen(a);
	a->auf.liegt = false;
	waage_tara(a->waage);
	ton_abspielen(&a->ton, KLANG_TARA);
}

static void beenden(ablauf_t *a)
{
	/* Trägt am Telefon gerade jemand etwas ein, lehnt Styr das Verwerfen ab. */
	if (leer(&a->stand.aufnahme)) senden(a, &(aufnahme_meldung_t){.art = "verwerfen", .nur_leer = true});
	else senden_art(a, "beenden");
}

/* --- Suche --------------------------------------------------------------------- */

static void text_geaendert(ablauf_t *a, const char *text)
{
	auf_lage_t *l = &a->auf;
	while (*text == ' ') text++;
	abl_kopieren(l->text, sizeof(l->text), text);
	if (l->zweck == ZWECK_VERB) {
		aufnahme_verben_suchen(&a->stand.aufnahme, l->text, &l->namen);
		return;
	}
	if (!l->text[0]) {
		memset(&l->namen, 0, sizeof(l->namen));
		l->suche_offen = false;
	} else {
		l->suche_offen = strcmp(l->text, l->gesucht) != 0;
	}
	if (l->suche_laeuft && l->suche_offen && !l->suche_abgebrochen) {
		l->suche_abgebrochen = true;
		abl_befehl(a, BEFEHL_NAMEN_ABBRECHEN);
	}
}

void ablauf_namen_antwort(ablauf_t *a, bool ok, const char *q, const char *json, size_t n)
{
	auf_lage_t *l = &a->auf;
	bool abgebrochen = l->suche_abgebrochen;
	l->suche_laeuft = l->suche_abgebrochen = false;
	if (l->unter != AUF_EINGEBEN || l->zweck == ZWECK_VERB) return;
	/* Überholt: Der nächste Takt fragt nach dem, was jetzt dasteht. Das kann
	 * wieder dasselbe sein ("m", "mi", "m"), ohne dass Styr versagt hätte. */
	if (strcmp(q, l->text) != 0 || (abgebrochen && !ok)) {
		l->suche_offen = l->text[0] != '\0';
		return;
	}
	if (!ok || !aufnahme_namen_lesen(json, n, &l->namen)) {
		memset(&l->namen, 0, sizeof(l->namen));
		abl_hinweis(a, STYR_WEG);
	}
}

static void suche_takt(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	if (l->unter != AUF_EINGEBEN || !l->suche_offen || l->suche_laeuft || !abl_verbunden(a)) return;
	if (l->suche_war && !abl_vorbei(a->jetzt_ms, l->suche_ms, AUFNAHME_SUCHE_MS)) return;
	l->suche_offen = false;
	l->suche_laeuft = l->suche_war = true;
	l->suche_ms = a->jetzt_ms;
	abl_kopieren(l->gesucht, sizeof(l->gesucht), l->text);
	abl_befehl(a, BEFEHL_NAMEN_SUCHEN);
}

/* Das Häkchen nimmt, was dasteht; kennt Styr es, in seiner Schreibweise. */
static void eingabe_bestaetigt(ablauf_t *a, const char *text)
{
	auf_lage_t *l = &a->auf;
	while (*text == ' ') text++;
	if (!text[0]) return;
	char name[STAND_NAME_MAX];
	abl_kopieren(name, sizeof(name), text);
	bool passt = l->zweck == ZWECK_VERB || (!l->suche_laeuft && strcmp(l->gesucht, text) == 0);
	if (passt && l->namen.eigener[0]) abl_kopieren(name, sizeof(name), l->namen.eigener);
	else if (passt && l->namen.anzahl > 0) abl_kopieren(name, sizeof(name), l->namen.treffer[0]);
	name_gewaehlt(a, name);
}

/* --- Eingaben -------------------------------------------------------------------- */

/* Reihum durch die Elemente, die da sind (Bit je Fokus). */
static void fokus_drehen(ablauf_t *a, uint32_t da, int schritte)
{
	int dir = schritte < 0 ? -1 : 1, n = schritte < 0 ? -schritte : schritte, f = a->fokus_knopf;
	for (int i = 0; i < n; i++) {
		do f = (f + dir + FOKUS_AUF_ANZAHL) % FOKUS_AUF_ANZAHL;
		while (!(da & (1u << f)));
	}
	a->fokus_knopf = f;
}

static int begrenzt(int x, int max) { return x < 0 ? 0 : x > max ? max : x; }

static uint32_t fokus_da(const ablauf_t *a)
{
#define BIT(f) (1u << (f))
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	uint32_t da = BIT(FOKUS_AUF_KNOPF) | BIT(FOKUS_AUF_MENUE);
	if (s->zurueck) da |= BIT(FOKUS_AUF_ZURUECK);
	uint32_t neben = (s->anzahl_nebenbei > 0 ? BIT(FOKUS_AUF_LINKS) : 0) | (s->anzahl_nebenbei > 1 ? BIT(FOKUS_AUF_RECHTS) : 0);
	switch (a->seite) {
	case SEITE_AUFNAHME_BEREIT: return da | neben | BIT(FOKUS_AUF_ZAHL) | BIT(FOKUS_AUF_A) | BIT(FOKUS_AUF_B);
	case SEITE_AUFNAHME_WAS:
		return da | BIT(FOKUS_AUF_ZAHL) | BIT(FOKUS_AUF_A) | (s->anzahl_vorschlaege > 1 ? BIT(FOKUS_AUF_LINKS) : 0) |
		       (s->anzahl_vorschlaege > 2 ? BIT(FOKUS_AUF_RECHTS) : 0);
	case SEITE_AUFNAHME_UHR:
		return da | neben | BIT(FOKUS_AUF_TITEL) | BIT(FOKUS_AUF_A) | (s->allein && !s->nachkochen ? BIT(FOKUS_AUF_B) : 0);
	case SEITE_AUFNAHME_DURCHSEHEN: return da | BIT(FOKUS_AUF_A);
	default: return da;
	}
#undef BIT
}

/* Die Seiten, auf denen fokus_knopf ein FOKUS_AUF_… ist. */
static bool mit_fokus(seite_t s)
{
	return s == SEITE_AUFNAHME_BEREIT || s == SEITE_AUFNAHME_WAS || s == SEITE_AUFNAHME_UHR ||
	       s == SEITE_AUFNAHME_DURCHSEHEN || s == SEITE_AUFNAHME_VERGLICHEN;
}

/* Ist das Element mit Fokus verschwunden, hat ihn der Knopf. */
static int fokus(const ablauf_t *a)
{
	return fokus_da(a) & (1u << a->fokus_knopf) ? a->fokus_knopf : FOKUS_AUF_KNOPF;
}

static void dazu_oeffnen(ablauf_t *a)
{
	a->auf.dazu = a->seite == SEITE_AUFNAHME_UHR && a->stand.aufnahme.allein;
	namen_oeffnen(a, ZWECK_ZUTAT);
}

/* Was das Element mit Fokus f auf den Seiten mit FOKUS_AUF_… tut. */
static void tat(ablauf_t *a, int f)
{
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	seite_t hier = a->seite;
	switch (f) {
	case FOKUS_AUF_KNOPF:
		if (hier == SEITE_AUFNAHME_BEREIT) beenden(a);
		else if (hier == SEITE_AUFNAHME_WAS) wiegen_senden(a, s->anzahl_vorschlaege > 0 ? s->vorschlaege[0] : NULL);
		else if (hier == SEITE_AUFNAHME_UHR) senden(a, &(aufnahme_meldung_t){.art = "schritt_fertig", .schritt = s->schritt.id});
		else if (hier == SEITE_AUFNAHME_DURCHSEHEN)
			senden(a, &(aufnahme_meldung_t){.art = "fertig", .mit_runden = true, .runden = true});
		else if (hier == SEITE_AUFNAHME_VERGLICHEN) a->auf.pausiert = true;
		break;
	case FOKUS_AUF_TITEL:
		if (!s->schritt_da) break;
		abl_kopieren(a->auf.schritt, sizeof(a->auf.schritt), s->schritt.id);
		unter_setzen(a, AUF_LISTE);
		break;
	case FOKUS_AUF_MENUE: unter_setzen(a, AUF_MENUE); break;
	case FOKUS_AUF_LINKS:
	case FOKUS_AUF_RECHTS: {
		bool rechts = f == FOKUS_AUF_RECHTS;
		int i = rechts ? 2 : 1;
		if (hier != SEITE_AUFNAHME_WAS) fertig_fragen(a, nebenbei_platz(s, rechts));
		else if (i < s->anzahl_vorschlaege) wiegen_senden(a, s->vorschlaege[i]);
		break;
	}
	case FOKUS_AUF_ZAHL:
		waage_tara(a->waage);
		ton_abspielen(&a->ton, KLANG_TARA);
		break;
	case FOKUS_AUF_ZURUECK:
		if (s->zurueck) senden_art(a, "zurueck");
		break;
	case FOKUS_AUF_A:
		if (hier == SEITE_AUFNAHME_BEREIT) unter_setzen(a, AUF_VERB);
		else if (hier == SEITE_AUFNAHME_WAS) namen_oeffnen(a, ZWECK_WIEGEN);
		else if (hier == SEITE_AUFNAHME_UHR) dazu_oeffnen(a);
		else if (hier == SEITE_AUFNAHME_DURCHSEHEN)
			senden(a, &(aufnahme_meldung_t){.art = "fertig", .mit_runden = true, .runden = false});
		break;
	case FOKUS_AUF_B:
		if (hier == SEITE_AUFNAHME_BEREIT) dazu_oeffnen(a);
		else if (hier == SEITE_AUFNAHME_UHR) unter_setzen(a, AUF_VERB);
		break;
	default: break;
	}
}

static void eingabe_fokus(ablauf_t *a, eingabe_t e, int wert)
{
	if (e == EINGABE_DREHEN) fokus_drehen(a, fokus_da(a), wert);
	else if (e == EINGABE_KNOPF) {
		int f = fokus(a);
		/* Nach der Zahl ist wieder der Knopf dran, wie im Kochschritt. */
		if (f == FOKUS_AUF_ZAHL) a->fokus_knopf = FOKUS_AUF_KNOPF;
		tat(a, f);
	} else if (e == EINGABE_WEITER) tat(a, FOKUS_AUF_KNOPF);
	else if (e == EINGABE_TARA) tat(a, FOKUS_AUF_ZAHL);
	else if (e == EINGABE_AUF_LISTE) tat(a, FOKUS_AUF_TITEL);
	else if (e == EINGABE_AUF_LINKS) tat(a, FOKUS_AUF_LINKS);
	else if (e == EINGABE_AUF_RECHTS) tat(a, FOKUS_AUF_RECHTS);
	else if (e == EINGABE_AUF_ZURUECK) tat(a, FOKUS_AUF_ZURUECK);
	else if (e == EINGABE_AUF_A) tat(a, FOKUS_AUF_A);
	else if (e == EINGABE_AUF_B) tat(a, FOKUS_AUF_B);
	else if (e == EINGABE_AUF_MENUE || e == EINGABE_WISCHEN_OBEN) tat(a, FOKUS_AUF_MENUE);
}

static void eingabe_namen(ablauf_t *a, eingabe_t e, int wert)
{
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	int ab = namen_ab(a), n = s->anzahl_vorschlaege - ab, rechts = namen_rechts(a);
	int zurueck = n + rechts, z = -1;
	if (e == EINGABE_DREHEN) a->auswahl = begrenzt(a->auswahl + wert, zurueck);
	else if (e == EINGABE_WISCHEN_OBEN) a->auswahl = n > 0 ? begrenzt(a->auswahl + 3, n - 1) : a->auswahl;
	else if (e == EINGABE_WISCHEN_UNTEN) a->auswahl = begrenzt(a->auswahl - 3, zurueck);
	else if (e == EINGABE_ZEILE) z = wert;
	else if (e == EINGABE_WEITER) z = a->auswahl < zurueck ? a->auswahl : 0;
	else if (e == EINGABE_KNOPF) z = a->auswahl;
	else if (e == EINGABE_SCHLIESSEN) z = zurueck;
	if (z < 0) return;
	if (z >= zurueck) {
		if (a->auf.zweck == ZWECK_BENENNEN) unter_setzen(a, AUF_ZUTAT);
		else schliessen(a);
	} else if (z < n) {
		a->auswahl = z;
		name_gewaehlt(a, s->vorschlaege[ab + z]);
	} else if (z == n) eingeben_oeffnen(a);
	else if (z == n + 1) name_gewaehlt(a, NULL);
	else schuessel(a);
}

static void eingabe_eingeben(ablauf_t *a, eingabe_t e, int wert, const char *text)
{
	auf_lage_t *l = &a->auf;
	/* Drehen und Drücken zählt nur, die Tasten kennt die Oberfläche. */
	if (e == EINGABE_DREHEN) a->auswahl += wert;
	else if (e == EINGABE_KNOPF) a->fokus_knopf++;
	else if (e == EINGABE_AUF_SUCHE && text) text_geaendert(a, text);
	else if (e == EINGABE_TEXT && text) eingabe_bestaetigt(a, text);
	else if (e == EINGABE_ZEILE) {
		/* die Treffer, dahinter das Getippte */
		if (wert >= 0 && wert < l->namen.anzahl) name_gewaehlt(a, l->namen.treffer[wert]);
		else if (wert == AUFNAHME_TREFFER_MAX && l->namen.eigener[0]) name_gewaehlt(a, l->namen.eigener);
	} else if (e == EINGABE_SCHLIESSEN) unter_setzen(a, l->eingeben_von);
}

static void eingabe_verb(ablauf_t *a, eingabe_t e, int wert)
{
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	bool offen = a->auf.unter == AUF_VERB;
	/* Die Felder, dahinter "Rückgängig" (von Hand geöffnet: "Zurück"),
	 * "Zutat dazu" und das Menü. */
	int n = verben_anzahl(a), links = n + 1, dazu = n + 2, menue = n + 3, z = -1;
	bool links_da = offen || s->zurueck, dazu_da = !a->auf.verb_aendern;
	if (e == EINGABE_DREHEN) {
		int dir = wert < 0 ? -1 : 1, i = a->auswahl;
		for (int k = wert < 0 ? -wert : wert; k > 0; k--) {
			int j = i + dir;
			while ((j == links && !links_da) || (j == dazu && !dazu_da)) j += dir;
			if (j >= 0 && j <= menue) i = j;
		}
		a->auswahl = i;
	} else if (e == EINGABE_WISCHEN_OBEN) {
		if (a->auswahl < AUFNAHME_FELDER && n >= AUFNAHME_FELDER) a->auswahl = AUFNAHME_FELDER;
	} else if (e == EINGABE_WISCHEN_UNTEN) {
		if (a->auswahl >= AUFNAHME_FELDER) a->auswahl = 0;
	} else if (e == EINGABE_ZEILE) z = wert;
	else if (e == EINGABE_WEITER) z = a->auswahl <= n ? a->auswahl : 0;
	else if (e == EINGABE_KNOPF) z = a->auswahl;
	else if (e == EINGABE_AUF_ZURUECK || e == EINGABE_SCHLIESSEN) z = links;
	else if (e == EINGABE_AUF_B) z = dazu;
	else if (e == EINGABE_AUF_MENUE) z = menue;
	if (z < 0) return;
	if (z < n) {
		a->auswahl = z;
		verb_senden(a, s->verben[z]);
	} else if (z == n) {
		a->auf.zweck = ZWECK_VERB;
		eingeben_oeffnen(a);
	} else if (z == links && a->auf.verb_aendern) {
		a->auf.verb_aendern = false;
		unter_setzen(a, AUF_LISTE);
	} else if (z == links && offen) schliessen(a);
	else if (z == links && s->zurueck) senden_art(a, "zurueck");
	else if (z == dazu && dazu_da) dazu_oeffnen(a);
	else if (z == menue) unter_setzen(a, AUF_MENUE);
}

static void menge_drehen(ablauf_t *a, int schritte)
{
	auf_lage_t *l = &a->auf;
	float neu = aufnahme_menge_drehen(l->menge, l->einheit, schritte);
	if (neu != l->menge) l->geaendert = true;
	l->menge = neu;
}

static void zutat_uebernehmen(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	aufnahme_meldung_t m = {.mit_menge = l->menge >= 0, .menge = l->menge, .einheit = l->menge >= 0 ? l->einheit : NULL};
	if (l->zutat_neu) {
		m.art = "zutat";
		m.name = l->name;
		m.dazu = l->dazu;
		senden(a, &m);
		return;
	}
	const stand_aufnahme_zutat_t *z = zutat_suchen(&a->stand.aufnahme, l->zutat);
	/* Beim Nachkochen heißt Übernehmen auch ohne Drehen: So viel kam hinein. */
	bool bestaetigt = z && a->stand.aufnahme.nachkochen && !z->gemessen && l->menge >= 0;
	if (!l->geaendert && !bestaetigt) {
		zurueck_zur_liste(a);
		return;
	}
	m.art = "menge";
	m.zutat = l->zutat;
	m.mit_menge = true;
	senden(a, &m);
}

static void eingabe_zutat(ablauf_t *a, eingabe_t e, int wert)
{
	auf_lage_t *l = &a->auf;
	int f = -1;
	if (e == EINGABE_DREHEN) {
		if (a->fokus_knopf == FOKUS_ZUTAT_MENGE) menge_drehen(a, wert);
		else a->fokus_knopf = begrenzt(a->fokus_knopf + wert, FOKUS_ZUTAT_KNOPF);
	} else if (e == EINGABE_MINUS || e == EINGABE_PLUS) menge_drehen(a, e == EINGABE_PLUS ? 1 : -1);
	else if (e == EINGABE_KNOPF && a->fokus_knopf == FOKUS_ZUTAT_MENGE) a->fokus_knopf = FOKUS_ZUTAT_KNOPF;
	else if (e == EINGABE_KNOPF) f = a->fokus_knopf;
	else if (e == EINGABE_WEITER) f = FOKUS_ZUTAT_KNOPF;
	else if (e == EINGABE_AUF_LOESCHEN) f = FOKUS_ZUTAT_LOESCHEN;
	else if (e == EINGABE_AUF_EINHEIT) f = FOKUS_ZUTAT_EINHEIT;
	else if (e == EINGABE_AUF_NAME) f = FOKUS_ZUTAT_NAME;
	else if (e == EINGABE_SCHLIESSEN) zurueck_zur_liste(a);

	if (f == FOKUS_ZUTAT_KNOPF) zutat_uebernehmen(a);
	else if (f == FOKUS_ZUTAT_EINHEIT) {
		const char *neu = aufnahme_einheit_naechste(l->einheit, l->einheit_eigene);
		if (neu != l->einheit) abl_kopieren(l->einheit, sizeof(l->einheit), neu);
		l->geaendert = l->geaendert || l->menge >= 0;
	} else if (f == FOKUS_ZUTAT_NAME) namen_oeffnen(a, l->zutat_neu ? ZWECK_ZUTAT : ZWECK_BENENNEN);
	else if (f == FOKUS_ZUTAT_LOESCHEN && l->zutat_neu) schliessen(a);
	else if (f == FOKUS_ZUTAT_LOESCHEN) senden(a, &(aufnahme_meldung_t){.art = "loeschen", .zutat = l->zutat});
}

static void eingabe_zeit(ablauf_t *a, eingabe_t e, int wert)
{
	auf_lage_t *l = &a->auf;
	int sekunden = -1;
	switch (e) {
	case EINGABE_DREHEN:
		if (a->fokus_knopf == FOKUS_WERT_ZAHL) l->minuten = aufnahme_minuten_drehen(l->minuten, wert);
		else a->fokus_knopf = begrenzt(a->fokus_knopf + wert, FOKUS_WERT_KNOPF);
		break;
	case EINGABE_MINUS: l->minuten = aufnahme_minuten_drehen(l->minuten, -1); break;
	case EINGABE_PLUS: l->minuten = aufnahme_minuten_drehen(l->minuten, 1); break;
	case EINGABE_KNOPF:
		if (a->fokus_knopf == FOKUS_WERT_ZAHL) a->fokus_knopf = FOKUS_WERT_KNOPF;
		else if (a->fokus_knopf == FOKUS_WERT_AUS) sekunden = 0;
		else if (a->fokus_knopf == FOKUS_WERT_ABBRECHEN) zurueck_zur_liste(a);
		else sekunden = l->minuten * 60;
		break;
	case EINGABE_WEITER: sekunden = l->minuten * 60; break;
	case EINGABE_ZURUECKSETZEN: sekunden = 0; break;
	case EINGABE_SCHLIESSEN: zurueck_zur_liste(a); break;
	default: break;
	}
	if (sekunden >= 0)
		senden(a, &(aufnahme_meldung_t){.art = "zeit", .schritt = l->schritt, .mit_sekunden = true, .sekunden = sekunden});
}

static void eingabe_liste(ablauf_t *a, eingabe_t e, int wert)
{
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	int n = ablauf_auf_zeilen(s), z = -1, nr;
	/* die Zeilen, dahinter "Zurück" und "Schritt löschen" */
	if (e == EINGABE_DREHEN) a->auswahl = begrenzt(a->auswahl + wert, n + 1);
	else if (e == EINGABE_WISCHEN_OBEN) a->auswahl = begrenzt(a->auswahl + 3, n - 1);
	else if (e == EINGABE_WISCHEN_UNTEN) a->auswahl = begrenzt(a->auswahl - 3, n - 1);
	else if (e == EINGABE_ZEILE) z = wert;
	else if (e == EINGABE_KNOPF) z = a->auswahl;
	else if (e == EINGABE_SCHLIESSEN) z = n;
	else if (e == EINGABE_AUF_LOESCHEN) z = n + 1;
	if (z < 0) return;
	if (z == n) {
		schliessen(a);
		return;
	}
	if (z == n + 1) {
		unter_setzen(a, AUF_LOESCHEN);
		return;
	}
	switch (ablauf_auf_zeile(s, z, &nr)) {
	case AUF_ZEILE_ZUTAT: zutat_oeffnen(a, &s->zutaten[nr], true); break;
	case AUF_ZEILE_VERB:
		unter_setzen(a, AUF_VERB);
		a->auf.verb_aendern = true;
		break;
	case AUF_ZEILE_ZEIT: {
		int32_t ms = s->schritt.gelaufen_ms + (s->laeuft ? (int32_t)(a->jetzt_ms - a->stand_ms) : 0);
		a->auf.minuten = ms < 90000 ? 1 : (int)((ms + 30000) / 60000);
		unter_setzen(a, AUF_ZEIT);
		a->auf.aus_liste = true;
		break;
	}
	case AUF_ZEILE_NEBENBEI: fertig_fragen(a, nr); break;
	case AUF_ZEILE_KEINE: break;
	}
}

static void eingabe_menue(ablauf_t *a, eingabe_t e, int wert)
{
	auf_menue_t zeilen[AUF_MENUE_ANZAHL];
	int n = ablauf_auf_menue(&a->stand.aufnahme, zeilen), z = -1;
	if (e == EINGABE_DREHEN) a->auswahl = begrenzt(a->auswahl + wert, n);
	else if (e == EINGABE_ZEILE) z = wert;
	else if (e == EINGABE_KNOPF) z = a->auswahl;
	else if (e == EINGABE_SCHLIESSEN || e == EINGABE_KNOPF_LANG || e == EINGABE_WISCHEN_UNTEN) z = n;
	if (z < 0 || z > n) return;
	if (z == n) {
		schliessen(a);
		return;
	}
	switch (zeilen[z]) {
	case AUF_MENUE_BEENDEN: beenden(a); break;
	case AUF_MENUE_VERWERFEN: unter_setzen(a, AUF_VERWERFEN); break;
	case AUF_MENUE_WIEGEN:
		schliessen(a);
		a->auf.pausiert = true;
		break;
	default: break;
	}
}

static void eingabe_frage(ablauf_t *a, eingabe_t e, int wert)
{
	bool loeschen = a->auf.unter == AUF_LOESCHEN;
	if (e == EINGABE_DREHEN) a->fokus_knopf = wert > 0 ? 1 : 0;
	else if (e == EINGABE_WEITER || (e == EINGABE_KNOPF && a->fokus_knopf == 1)) {
		if (a->auf.unter == AUF_VERWERFEN) senden_art(a, "verwerfen");
		else senden(a, &(aufnahme_meldung_t){.art = loeschen ? "loeschen" : "schritt_fertig", .schritt = a->auf.schritt});
	} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_KNOPF) {
		if (loeschen) unter_setzen(a, AUF_LISTE);
		else schliessen(a);
	}
}

void auf_eingabe(ablauf_t *a, eingabe_t e, int wert, const char *text)
{
	auf_lage_t *l = &a->auf;
	l->selbst = true;
	if (e == EINGABE_KNOPF_LANG && a->seite != SEITE_AUFNAHME_MENUE) {
		if (!l->wartet) unter_setzen(a, AUF_MENUE);
		return;
	}
	/* Blättern und Tippen geht immer. Alles, was etwas auslöst, wartet auf
	 * die Antwort und gilt nicht für eine Seite, die eben erst kam. */
	bool nur_zeigen = e == EINGABE_DREHEN || e == EINGABE_AUF_SUCHE || e == EINGABE_WISCHEN_OBEN || e == EINGABE_WISCHEN_UNTEN;
	if (!nur_zeigen && (l->wartet || (gesperrt(a, e) && e != EINGABE_TARA))) return;

	switch (a->seite) {
	case SEITE_AUFNAHME_NAMEN: eingabe_namen(a, e, wert); break;
	case SEITE_AUFNAHME_EINGEBEN: eingabe_eingeben(a, e, wert, text); break;
	case SEITE_AUFNAHME_VERB: eingabe_verb(a, e, wert); break;
	case SEITE_AUFNAHME_ZUTAT: eingabe_zutat(a, e, wert); break;
	case SEITE_AUFNAHME_ZEIT: eingabe_zeit(a, e, wert); break;
	case SEITE_AUFNAHME_LISTE: eingabe_liste(a, e, wert); break;
	case SEITE_AUFNAHME_MENUE: eingabe_menue(a, e, wert); break;
	case SEITE_AUFNAHME_FRAGE: eingabe_frage(a, e, wert); break;
	default: eingabe_fokus(a, e, wert); break;
	}
}

/* --- Stand und Takt ------------------------------------------------------------------ */

void auf_weg(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	if (l->unter != AUF_KEINE) schliessen(a);
	l->liegt = l->dazu = l->wiegen_wartet = false;
}

/* Passt das, was offen ist, noch zu diesem Stand? */
static bool unter_passt(const ablauf_t *a)
{
	const auf_lage_t *l = &a->auf;
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	bool beendet = s->ansicht == ANSICHT_DURCHSEHEN;
	bool schritt = s->schritt_da && strcmp(s->schritt.id, l->schritt) == 0;
	switch (l->unter) {
	case AUF_KEINE:
	case AUF_MENUE:
	case AUF_VERWERFEN: return true;
	case AUF_NAMEN:
	case AUF_EINGEBEN:
		if (l->zweck == ZWECK_BENENNEN) return zutat_suchen(s, l->zutat) != NULL;
		return !beendet && !(l->verb_aendern && !schritt);
	case AUF_VERB: return !beendet && !(l->verb_aendern && !schritt);
	case AUF_ZUTAT: return l->zutat_neu ? !beendet : zutat_suchen(s, l->zutat) != NULL;
	case AUF_ZEIT:
	case AUF_LISTE:
	case AUF_LOESCHEN: return schritt;
	case AUF_FERTIG: return nebenbei_suchen(s, l->schritt) >= 0;
	}
	return false;
}

void auf_stand(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	if (l->wartet) l->stand_kam = true;
	if (!a->stand.aufnahme_da) {
		auf_weg(a);
		/* Fertig oder verworfen: Vielleicht steht ein Rezept mehr da. */
		if (l->id[0]) a->entdecken.veraltet = true;
		l->id[0] = '\0';
	} else {
		const stand_aufnahme_t *s = &a->stand.aufnahme;
		if (strcmp(l->id, s->id) != 0) {
			auf_weg(a);
			abl_kopieren(l->id, sizeof(l->id), s->id);
			l->pausiert = false;
			a->halten = false;
		}
		/* Ein Vorschlag, der auf Ruhe wartet, gilt für das, was liegt. */
		aufnahme_tara_tat_t t = aufnahme_tara_folgen(&l->tara, s, a->waage);
		if (t != AUFNAHME_TARA_NICHTS) {
			if (t != AUFNAHME_TARA_NEUE_NR) l->liegt = false;
			if (t == AUFNAHME_TARA_GESETZT) ton_abspielen(&a->ton, KLANG_TARA);
			l->wiegen_wartet = false;
			if ((l->unter == AUF_NAMEN || l->unter == AUF_EINGEBEN) && l->zweck == ZWECK_WIEGEN) schliessen(a);
			/* Styr hat das alte Gewicht vergessen und wartet auf das neue,
			 * auch wenn es gleich geblieben ist. */
			a->gewicht_laenge = 0;
			a->drossel.gesendet = false;
		}
		if (!unter_passt(a)) schliessen(a);
	}
	if (l->wartet && l->beantwortet && stand_reicht(a)) abschliessen(a);
	if (auf_gezeigt(a)) auswahl_folgen(a);
}

void auf_schlafen(ablauf_t *a)
{
	schliessen(a);
	/* Schläft sie wieder ein, bevor die Drift vom letzten Mal ausgeglichen
	 * ist, gilt noch das Gewicht von damals. */
	if (!a->auf.geweckt) a->auf.schlaf_netto_g = a->waage->netto_g;
}

/* Die Seite steht gleich wieder da, wie sie war: Die Uhr läuft im Schlaf
 * weiter, und der Stand gilt, bis der Kanal wieder steht. */
void auf_geweckt(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	l->geweckt = true;
	l->gewechselt = true;
	l->gewechselt_ms = a->jetzt_ms;
	a->kanal_weg_ms = a->jetzt_ms;
}

void auf_takt(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	waage_t *w = a->waage;
	if (l->wartet) {
		if (l->beantwortet && abl_vorbei(a->jetzt_ms, l->wartet_ms, l->antwort_nr ? STAND_MS : OHNE_STAND_MS)) abschliessen(a);
		else if (!l->beantwortet && abl_vorbei(a->jetzt_ms, l->wartet_ms, ANTWORT_MS)) {
			/* Sonst käme sie später doch noch an, und wer es noch einmal
			 * versucht, hätte die Zutat doppelt. */
			post_entfernen(a->post, l->wartet_id);
			gescheitert(a, STYR_WEG);
		}
	}
	if (!auf_da(a)) return;
	aufnahme_tara_takt(&l->tara, w);

	const stand_aufnahme_t *s = &a->stand.aufnahme;
	bool laeuft = s->ansicht != ANSICHT_DURCHSEHEN;
	bool tariert = w->tara_wartet > 0;
	bool dran = auf_gezeigt(a) && a->menue == SEITE_WIEGEN && !abl_vorrat_aktiv(a);

	if (l->geweckt && w->stabil) {
		/* Die Schüssel steht seit Stunden da und wiegt jetzt ein paar Gramm
		 * mehr oder weniger: Das ist keine Zutat. */
		float d = w->netto_g - l->schlaf_netto_g;
		l->geweckt = false;
		if (d <= AUFNAHME_SCHLAF_DRIFT_G && d >= -AUFNAHME_SCHLAF_DRIFT_G) aufnahme_tara_nachziehen(&l->tara, w, d);
	}
	/* Schüssel herunter, oder sie steht wieder da. Vor "Was ist das?", damit
	 * die Frage gar nicht erst erscheint. */
	if (dran && laeuft && !l->geweckt) aufnahme_gefaess_takt(&l->tara, w);

	if (!laeuft || tariert || w->ueberlast || w->gramm < AUFNAHME_LIEGT_G) {
		if (l->liegt) {
			l->liegt = l->wiegen_wartet = false;
			if (l->unter == AUF_NAMEN && l->zweck == ZWECK_WIEGEN) unter_setzen(a, AUF_KEINE);
			if (l->unter == AUF_KEINE) l->dazu = false;
		}
	} else if (!l->liegt && w->stabil && !l->geweckt) {
		l->liegt = true;
		/* Etwas Neues geht vor, außer jemand tippt oder berichtigt gerade. */
		if ((l->unter == AUF_VERB && !l->verb_aendern) || (l->unter == AUF_NAMEN && l->zweck == ZWECK_ZUTAT)) unter_setzen(a, AUF_KEINE);
	}
	if (l->liegt && w->stabil) l->gewogen_g = w->gramm;
	if (l->wiegen_wartet && w->stabil) wiegen_senden(a, l->wiegen_name[0] ? l->wiegen_name : NULL);
	suche_takt(a);
}

/* --- Sicht --------------------------------------------------------------------------- */

void auf_sicht(const ablauf_t *a, sicht_t *s)
{
	const auf_lage_t *l = &a->auf;
	s->aufnehmen_startet = l->wartet && l->beginnt;
	if (!auf_da(a)) return;
	const stand_aufnahme_t *st = &a->stand.aufnahme;
	auf_sicht_t *u = &s->auf;
	int32_t vergangen = (int32_t)(a->jetzt_ms - a->stand_ms);
	u->a = st;
	if (auf_ist_seite(a->seite)) {
		u->da = fokus_da(a);
		if (mit_fokus(a->seite)) s->fokus_knopf = fokus(a);
	}
	u->wartet = (l->wartet && a->seite == l->wartet_seite) || l->wiegen_wartet;
	u->schritt_nr = st->nr + (daneben(a) ? 1 : 0);
	u->knopf = knopf_text(a);
	u->gelaufen_ms = st->schritt.gelaufen_ms + (st->laeuft ? vergangen : 0);
	for (int i = 0; i < st->anzahl_nebenbei; i++) u->nebenbei_ms[i] = st->nebenbei[i].gelaufen_ms + vergangen;
	u->zuletzt = zutat_suchen(st, st->zuletzt);
	if (st->nachkochen)
		for (int i = 0; i < st->anzahl_zutaten && !u->naechste; i++)
			if (!st->zutaten[i].gemessen) u->naechste = &st->zutaten[i];

	u->zweck = l->zweck;
	u->ab = namen_ab(a);
	u->namen = st->anzahl_vorschlaege - u->ab;
	u->treffer = &l->namen;
	u->text = l->text;
	u->verben = verben_anzahl(a);
	u->offen = l->unter == AUF_VERB;
	u->verb_aendern = l->verb_aendern;
	u->zutat_neu = l->zutat_neu;
	u->zutat = l->name;
	u->menge = l->menge;
	u->einheit = l->einheit;
	u->minuten = l->minuten;
	u->unter = l->unter;
	u->zeilen = a->seite == SEITE_AUFNAHME_NAMEN   ? namen_rechts(a)
	            : a->seite == SEITE_AUFNAHME_LISTE ? ablauf_auf_zeilen(st)
	                                               : 0;
	int i = l->unter == AUF_LOESCHEN ? -1 : nebenbei_suchen(st, l->schritt);
	u->frage = i >= 0 ? st->nebenbei[i].verb : l->unter == AUF_LOESCHEN ? st->schritt.verb : "";
	u->frage_ms = i >= 0 ? u->nebenbei_ms[i] : 0;
}
