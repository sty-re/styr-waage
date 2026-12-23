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

bool auf_andere_seite(const ablauf_t *a) { return a->auf.unter != a->auf.unter_gezeigt; }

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

static uint32_t fokus_da(const ablauf_t *a);
static int fokus(const ablauf_t *a);
static bool mit_fokus(seite_t s);

#define DING(a, n) ((ding_t){.art = (a), .name = (n)})
#define KEINS ((ding_t){.name = ""})

/* Seiten mit FOKUS_AUF_… */
static ding_t ding_fokus(const ablauf_t *a, int f)
{
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	if (f < 0 || f >= FOKUS_AUF_ANZAHL || !(fokus_da(a) & (1u << f))) return KEINS;
	seite_t hier = a->seite;
	bool rechts = f == FOKUS_AUF_RECHTS;
	switch (f) {
	case FOKUS_AUF_KNOPF:
		if (hier == SEITE_AUFNAHME_WAS) return DING(DING_NAME, s->anzahl_vorschlaege > 0 ? s->vorschlaege[0] : "");
		if (hier == SEITE_AUFNAHME_UHR) return DING(DING_SCHRITT_FERTIG, s->schritt.id);
		return DING(hier == SEITE_AUFNAHME_BEREIT       ? DING_BEENDEN
		            : hier == SEITE_AUFNAHME_DURCHSEHEN ? DING_RUNDEN
		                                                : DING_ZUM_WIEGEN, "");
	case FOKUS_AUF_TITEL: return DING(DING_LISTE, s->schritt.id);
	case FOKUS_AUF_MENUE: return DING(DING_MENUE, "");
	case FOKUS_AUF_LINKS:
	case FOKUS_AUF_RECHTS:
		if (hier == SEITE_AUFNAHME_WAS) return DING(DING_NAME, s->vorschlaege[rechts ? 2 : 1]);
		return DING(DING_NEBENBEI, s->nebenbei[nebenbei_platz(s, rechts)].id);
	case FOKUS_AUF_ZAHL: return DING(DING_TARA, "");
	case FOKUS_AUF_ZURUECK: return DING(DING_RUECKGAENGIG, "");
	case FOKUS_AUF_A:
		return DING(hier == SEITE_AUFNAHME_BEREIT ? DING_VERBEN
		            : hier == SEITE_AUFNAHME_WAS  ? DING_ANDERE
		            : hier == SEITE_AUFNAHME_UHR  ? DING_DAZU
		                                          : DING_GENAU, "");
	default: return DING(hier == SEITE_AUFNAHME_BEREIT ? DING_DAZU : DING_VERBEN, "");
	}
}

static ding_t ding_liste(const stand_aufnahme_t *s, int i)
{
	int nr, n = ablauf_auf_zeilen(s);
	switch (ablauf_auf_zeile(s, i, &nr)) {
	case AUF_ZEILE_ZUTAT: return DING(DING_ZUTAT, s->zutaten[nr].id);
	case AUF_ZEILE_VERB: return DING(DING_VERB_AENDERN, "");
	case AUF_ZEILE_ZEIT: return DING(DING_ZEIT, "");
	case AUF_ZEILE_NEBENBEI: return DING(DING_NEBENBEI, s->nebenbei[nr].id);
	case AUF_ZEILE_KEINE: break;
	}
	return i == n ? DING(DING_ZU, "") : i == n + 1 ? DING(DING_LOESCHEN, "") : KEINS;
}

static ding_t ding_menue(const stand_aufnahme_t *s, int i)
{
	static const ding_art_t ART[AUF_MENUE_ANZAHL] = {DING_BEENDEN, DING_VERWERFEN, DING_ZUM_WIEGEN};
	auf_menue_t zeilen[AUF_MENUE_ANZAHL];
	int n = ablauf_auf_menue(s, zeilen);
	return i >= 0 && i < n ? DING(ART[zeilen[i]], "") : i == n ? DING(DING_ZU, "") : KEINS;
}

ding_t auf_ding(const ablauf_t *a, int i)
{
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	if (i < 0) return KEINS;
	if (mit_fokus(a->seite)) return ding_fokus(a, i);
	switch (a->seite) {
	case SEITE_AUFNAHME_NAMEN: {
		static const ding_art_t RECHTS[] = {DING_EINGEBEN, DING_NAME, DING_SCHUESSEL};
		int ab = namen_ab(a), n = s->anzahl_vorschlaege - ab, r = namen_rechts(a);
		if (i < n) return DING(DING_NAME, s->vorschlaege[ab + i]);
		return i < n + r ? DING(RECHTS[i - n], "") : i == n + r ? DING(DING_ZU, "") : KEINS;
	}
	case SEITE_AUFNAHME_EINGEBEN: {
		/* nur die Treffer, die Tasten kennt die Oberfläche */
		const aufnahme_namen_t *t = &a->auf.namen;
		if (i < t->anzahl) return DING(DING_NAME, t->treffer[i]);
		return i == AUFNAHME_TREFFER_MAX && t->eigener[0] ? DING(DING_NAME, t->eigener) : KEINS;
	}
	case SEITE_AUFNAHME_VERB: {
		/* Die Felder, dahinter "Rückgängig" (von Hand geöffnet: "Zurück"),
		 * "Zutat dazu" und das Menü. */
		int n = verben_anzahl(a);
		if (i < n) return DING(DING_VERB, s->verben[i]);
		if (i == n) return DING(DING_EINGEBEN, "");
		if (i == n + 1) return a->auf.unter == AUF_VERB ? DING(DING_ZU, "") : s->zurueck ? DING(DING_RUECKGAENGIG, "") : KEINS;
		if (i == n + 2) return a->auf.verb_aendern ? KEINS : DING(DING_DAZU, "");
		return i == n + 3 ? DING(DING_MENUE, "") : KEINS;
	}
	case SEITE_AUFNAHME_LISTE: return ding_liste(s, i);
	case SEITE_AUFNAHME_MENUE: return ding_menue(s, i);
	case SEITE_AUFNAHME_FRAGE:
		return i == 0 ? DING(DING_ZU, "") : i == 1 ? DING(DING_JA, a->auf.unter == AUF_VERWERFEN ? "" : a->auf.schritt) : KEINS;
	default: return KEINS;
	}
}

int auf_fokus(const ablauf_t *a) { return mit_fokus(a->seite) ? fokus(a) : a->fokus_knopf; }

static int stelle(const ablauf_t *a) { return mit_fokus(a->seite) ? fokus(a) : a->auswahl; }

void auf_merken(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	l->wahl_art = DING_KEINS;
	/* In der Tastatur zählt auswahl die Rasten. */
	if (!auf_da(a) || !auf_ist_seite(a->seite) || a->seite == SEITE_AUFNAHME_EINGEBEN || a->seite == SEITE_AUFNAHME_FRAGE) return;
	/* Vorn steht der beste Vorschlag. Wer dort steht, meint ihn und nicht
	 * den, der es vorhin war. */
	bool vorschlaege = a->seite == SEITE_AUFNAHME_NAMEN || a->seite == SEITE_AUFNAHME_VERB || a->seite == SEITE_AUFNAHME_WAS;
	if (vorschlaege && stelle(a) == 0) return;
	ding_t d = auf_ding(a, stelle(a));
	l->wahl_art = d.art;
	abl_kopieren(l->wahl_name, sizeof(l->wahl_name), d.name);
}

/* Dieselbe Sache kann im neuen Stand an anderer Stelle stehen. Gibt es sie
 * nicht mehr, steht die Auswahl auf "Zurück", bei Vorschlägen vorn. */
static void auswahl_folgen(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	if (l->wahl_art == DING_KEINS || auf_seite(a) != a->seite || auf_andere_seite(a)) return;
	int ziel = -1, hier = stelle(a), zu = 0;
	for (int i = -1; i < STELLEN_MAX && ziel < 0; i++) {
		int k = i < 0 ? hier : i;
		ding_t d = auf_ding(a, k);
		if (d.art == DING_ZU) zu = k;
		if (abl_ding_gleich(d, DING(l->wahl_art, l->wahl_name))) ziel = k;
	}
	if (ziel < 0) ziel = a->seite == SEITE_AUFNAHME_LISTE || a->seite == SEITE_AUFNAHME_MENUE ? zu : 0;
	if (mit_fokus(a->seite)) a->fokus_knopf = ziel;
	else a->auswahl = ziel;
}

/* --- Seiten öffnen und schließen ------------------------------------------- */

static void unter_setzen(ablauf_t *a, auf_unter_t u)
{
	auf_lage_t *l = &a->auf;
	if (l->unter == AUF_EINGEBEN && u != AUF_EINGEBEN) {
		if (l->suche_war) abl_befehl(a, BEFEHL_NAMEN_ENDE);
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
	l->gesendet = l->tat;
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
	l->gesendet_ms = a->jetzt_ms;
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
	a->auf.gesendet = 0;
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
		l->wiegen_tara_nr = l->druck_tara_nr;
		return;
	}
	l->wiegen_wartet = false;
	/* Beim Tippen darf es schon wieder heruntergenommen sein. */
	int32_t g = l->liegt ? w->gramm : l->gewogen_g;
	if (g < 1) {
		schliessen(a);
		return;
	}
	/* Hat inzwischen das Telefon oder eine andere Waage gewogen, passt die
	 * Nummer nicht mehr, und Styr trägt es nicht doppelt ein. */
	senden(a, &(aufnahme_meldung_t){.art = "wiegen", .g = g, .name = name, .dazu = l->dazu,
	                                .mit_tara_nr = a->stand.aufnahme.tara_da, .tara_nr = l->druck_tara_nr});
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

static void dazu_oeffnen(ablauf_t *a, seite_t hier)
{
	a->auf.dazu = hier == SEITE_AUFNAHME_UHR && a->stand.aufnahme.allein;
	namen_oeffnen(a, ZWECK_ZUTAT);
}

/* "Zurück", "Behalten", "Läuft weiter" */
static void zumachen(ablauf_t *a)
{
	auf_lage_t *l = &a->auf;
	if (l->unter == AUF_NAMEN && l->zweck == ZWECK_BENENNEN) unter_setzen(a, AUF_ZUTAT);
	else if (l->unter == AUF_LOESCHEN) unter_setzen(a, AUF_LISTE);
	else if (l->unter == AUF_VERB && l->verb_aendern) {
		l->verb_aendern = false;
		unter_setzen(a, AUF_LISTE);
	} else schliessen(a);
}

static void ja(ablauf_t *a)
{
	auf_unter_t u = a->auf.unter;
	if (u == AUF_VERWERFEN) senden_art(a, "verwerfen");
	else senden(a, &(aufnahme_meldung_t){.art = u == AUF_LOESCHEN ? "loeschen" : "schritt_fertig", .schritt = a->auf.schritt});
}

/* Was ein Druck auf d auslöst. hier: die Seite, auf der es stand. */
static void handeln(ablauf_t *a, seite_t hier, ding_t d)
{
	auf_lage_t *l = &a->auf;
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	switch (d.art) {
	case DING_NAME:
		if (hier == SEITE_AUFNAHME_WAS) wiegen_senden(a, d.name[0] ? d.name : NULL);
		else name_gewaehlt(a, d.name[0] ? d.name : NULL);
		break;
	case DING_ANDERE: namen_oeffnen(a, ZWECK_WIEGEN); break;
	case DING_EINGEBEN:
		if (hier == SEITE_AUFNAHME_VERB) l->zweck = ZWECK_VERB;
		eingeben_oeffnen(a);
		break;
	case DING_SCHUESSEL: schuessel(a); break;
	case DING_VERB: verb_senden(a, d.name); break;
	case DING_VERBEN: unter_setzen(a, AUF_VERB); break;
	case DING_DAZU: dazu_oeffnen(a, hier); break;
	case DING_SCHRITT_FERTIG: senden(a, &(aufnahme_meldung_t){.art = "schritt_fertig", .schritt = d.name}); break;
	case DING_NEBENBEI: fertig_fragen(a, nebenbei_suchen(s, d.name)); break;
	case DING_LISTE:
		abl_kopieren(l->schritt, sizeof(l->schritt), d.name);
		unter_setzen(a, AUF_LISTE);
		break;
	case DING_ZUTAT: zutat_oeffnen(a, zutat_suchen(s, d.name), true); break;
	case DING_VERB_AENDERN:
		unter_setzen(a, AUF_VERB);
		l->verb_aendern = true;
		break;
	case DING_ZEIT: {
		int32_t ms = s->schritt.gelaufen_ms + (s->laeuft ? (int32_t)(a->jetzt_ms - a->stand_ms) : 0);
		l->minuten = ms < 90000 ? 1 : (int)((ms + 30000) / 60000);
		unter_setzen(a, AUF_ZEIT);
		l->aus_liste = true;
		break;
	}
	case DING_LOESCHEN: unter_setzen(a, AUF_LOESCHEN); break;
	case DING_TARA:
		waage_tara(a->waage);
		ton_abspielen(&a->ton, KLANG_TARA);
		break;
	case DING_RUECKGAENGIG: senden_art(a, "zurueck"); break;
	case DING_MENUE: unter_setzen(a, AUF_MENUE); break;
	case DING_BEENDEN: beenden(a); break;
	case DING_VERWERFEN: unter_setzen(a, AUF_VERWERFEN); break;
	case DING_ZUM_WIEGEN:
		schliessen(a);
		l->pausiert = true;
		break;
	case DING_RUNDEN:
	case DING_GENAU:
		senden(a, &(aufnahme_meldung_t){.art = "fertig", .mit_runden = true, .runden = d.art == DING_RUNDEN});
		break;
	case DING_JA: ja(a); break;
	case DING_ZU: zumachen(a); break;
	default: break;
	}
}

/* Drehen und Wischen: Das bewegt nur, was jetzt zu sehen ist. */
static void drehen(ablauf_t *a, int wert)
{
	int dir = wert < 0 ? -1 : 1, letzte = 0;
	switch (a->seite) {
	case SEITE_AUFNAHME_NAMEN:
	case SEITE_AUFNAHME_VERB:
	case SEITE_AUFNAHME_LISTE:
	case SEITE_AUFNAHME_MENUE:
		for (int i = 0; i < STELLEN_MAX; i++)
			if (auf_ding(a, i).art) letzte = i;
		for (int k = wert * dir; k > 0; k--) {
			int j = a->auswahl + dir;
			while (j > 0 && j < letzte && !auf_ding(a, j).art) j += dir;
			a->auswahl = begrenzt(j, letzte);
		}
		break;
	case SEITE_AUFNAHME_EINGEBEN: a->auswahl += wert; break;
	case SEITE_AUFNAHME_FRAGE: a->fokus_knopf = wert > 0 ? 1 : 0; break;
	default: fokus_drehen(a, fokus_da(a), wert); break;
	}
}

static void blaettern(ablauf_t *a, bool vor)
{
	if (a->seite == SEITE_AUFNAHME_VERB) {
		if (vor && a->auswahl < AUFNAHME_FELDER && verben_anzahl(a) >= AUFNAHME_FELDER) a->auswahl = AUFNAHME_FELDER;
		else if (!vor && a->auswahl >= AUFNAHME_FELDER) a->auswahl = 0;
		return;
	}
	int n = a->seite == SEITE_AUFNAHME_LISTE ? ablauf_auf_zeilen(&a->stand.aufnahme) : a->stand.aufnahme.anzahl_vorschlaege - namen_ab(a);
	if (n > 0) a->auswahl = begrenzt(a->auswahl + (vor ? 3 : -3), n - 1);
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

/* Eingeben ohne die Treffer: Drehen und Drücken zählt nur, die Tasten kennt
 * die Oberfläche. */
static void eingabe_eingeben(ablauf_t *a, eingabe_t e, const char *text)
{
	if (e == EINGABE_KNOPF) a->fokus_knopf++;
	else if (e == EINGABE_TEXT && text) eingabe_bestaetigt(a, text);
	else if (e == EINGABE_SCHLIESSEN) unter_setzen(a, a->auf.eingeben_von);
}

/* An welcher Stelle der Seite g eine Eingabe etwas trifft. -1: nirgends */
static int getroffen(const gezeigt_t *g, eingabe_t e, int wert)
{
	if (mit_fokus(g->seite)) {
		switch (e) {
		case EINGABE_KNOPF: return g->fokus;
		case EINGABE_WEITER: return FOKUS_AUF_KNOPF;
		case EINGABE_TARA: return FOKUS_AUF_ZAHL;
		case EINGABE_AUF_LISTE: return FOKUS_AUF_TITEL;
		case EINGABE_AUF_LINKS: return FOKUS_AUF_LINKS;
		case EINGABE_AUF_RECHTS: return FOKUS_AUF_RECHTS;
		case EINGABE_AUF_ZURUECK: return FOKUS_AUF_ZURUECK;
		case EINGABE_AUF_A: return FOKUS_AUF_A;
		case EINGABE_AUF_B: return FOKUS_AUF_B;
		case EINGABE_AUF_MENUE:
		case EINGABE_WISCHEN_OBEN: return FOKUS_AUF_MENUE;
		default: return -1;
		}
	}
	bool frage = g->seite == SEITE_AUFNAHME_FRAGE;
	ding_art_t art = DING_KEINS;
	switch (e) {
	case EINGABE_KNOPF: return frage ? g->fokus : g->auswahl;
	case EINGABE_ZEILE: return frage ? -1 : wert;
	case EINGABE_WEITER: {
		if (frage) return 1;
		if (g->seite != SEITE_AUFNAHME_NAMEN && g->seite != SEITE_AUFNAHME_VERB) return -1;
		/* Der gefüllte Knopf nennt die gewählte Zeile, steht die Auswahl im
		 * Fuß, die erste. */
		if (g->auswahl < 0 || g->auswahl >= STELLEN_MAX) return 0;
		ding_art_t da = g->ding[g->auswahl].art;
		return da == DING_NAME || da == DING_VERB || da == DING_EINGEBEN || da == DING_SCHUESSEL ? g->auswahl : 0;
	}
	case EINGABE_KNOPF_LANG:
	case EINGABE_WISCHEN_UNTEN:
	case EINGABE_SCHLIESSEN:
	case EINGABE_AUF_ZURUECK: art = DING_ZU; break;
	case EINGABE_AUF_B: art = DING_DAZU; break;
	case EINGABE_AUF_MENUE: art = DING_MENUE; break;
	case EINGABE_AUF_LOESCHEN: art = DING_LOESCHEN; break;
	default: return -1;
	}
	for (int i = 0; i < STELLEN_MAX; i++)
		if (g->ding[i].art == art || (art == DING_ZU && g->ding[i].art == DING_RUECKGAENGIG)) return i;
	return -1;
}

static bool unter_passt(const ablauf_t *a);

/* Gibt es das noch, was auf der verschwundenen Seite stand? Die Lage ist
 * schon die von damals (unter, zweck). */
static bool gibt_es_noch(const ablauf_t *a, ding_t d)
{
	const auf_lage_t *l = &a->auf;
	const stand_aufnahme_t *s = &a->stand.aufnahme;
	bool beendet = s->ansicht == ANSICHT_DURCHSEHEN;
	switch (d.art) {
	case DING_NAME:
	case DING_ANDERE:
	case DING_SCHUESSEL:
		if (l->unter == AUF_KEINE || l->zweck == ZWECK_WIEGEN) return l->liegt;
		return unter_passt(a);
	case DING_VERB:
	case DING_EINGEBEN:
		if (l->unter == AUF_NAMEN && l->zweck == ZWECK_WIEGEN) return l->liegt;
		/* Hat Styr gefragt, kann schon jemand anders geantwortet haben. */
		return l->unter == AUF_KEINE ? s->ansicht == ANSICHT_VERB : unter_passt(a);
	case DING_VERBEN:
	case DING_DAZU:
	case DING_BEENDEN: return !beendet;
	case DING_SCHRITT_FERTIG: return (s->schritt_da && strcmp(s->schritt.id, d.name) == 0) || nebenbei_suchen(s, d.name) >= 0;
	case DING_NEBENBEI: return nebenbei_suchen(s, d.name) >= 0;
	case DING_LISTE: return s->schritt_da && strcmp(s->schritt.id, d.name) == 0;
	case DING_ZUTAT: return zutat_suchen(s, d.name) != NULL;
	case DING_VERB_AENDERN:
	case DING_ZEIT:
	case DING_LOESCHEN:
	case DING_JA: return unter_passt(a);
	case DING_RUECKGAENGIG: return s->zurueck;
	case DING_RUNDEN:
	case DING_GENAU: return beendet && !s->nachkochen;
	default: return true;
	}
}

/* Der Druck galt einer Seite, die eben erst von selbst verschwand oder sich
 * änderte: Er tut, was er dort getan hätte. */
static void nachholen(ablauf_t *a, const gezeigt_t *g, ding_t d)
{
	auf_lage_t *l = &a->auf;
	bool noch_da = false;
	for (int i = 0; i < STELLEN_MAX; i++) {
		ding_t jetzt = {a->gezeigt[0].ding[i].art, a->gezeigt[0].ding[i].name, a->gezeigt[0].ding[i].nr};
		noch_da |= abl_ding_gleich(jetzt, d);
	}
	/* Zweimal gedrückt, und das erste Mal hat die Seite gewechselt. */
	if (!noch_da && l->tat == l->gesendet) return;
	if (d.art == DING_ZU && g->unter != l->unter) return;
	if (d.art == DING_TARA) {
		handeln(a, g->seite, d);
		return;
	}
	auf_lage_t vorher = *l;
	bool dieselbe = auf_da(a) && strcmp(l->id, g->aufnahme) == 0;
	l->unter = g->unter;
	l->zweck = g->zweck;
	l->dazu = g->dazu;
	l->verb_aendern = g->verb_aendern;
	l->aus_liste = g->aus_liste;
	/* Wer eben etwas aufgelegt hat, will die Aufnahme nicht beenden. */
	bool liegt = d.art == DING_BEENDEN && g->seite == SEITE_AUFNAHME_BEREIT && l->liegt;
	if (dieselbe && gibt_es_noch(a, d) && !liegt) {
		handeln(a, g->seite, d);
		return;
	}
	*l = vorher;
	abl_hinweis(a, liegt ? "Da liegt noch etwas" : NICHT_MEHR_DA);
}

void auf_eingabe(ablauf_t *a, const gezeigt_t *g, bool eben, eingabe_t e, int wert, const char *text)
{
	auf_lage_t *l = &a->auf;
	seite_t hier = g->seite;
	bool wischen = e == EINGABE_WISCHEN_OBEN || e == EINGABE_WISCHEN_UNTEN;
	/* Zutat und Zeit haben Felder statt Stellen, und ihr Inhalt ändert sich
	 * nicht von selbst; sie können nur zugehen. */
	bool felder = hier == SEITE_AUFNAHME_ZUTAT || hier == SEITE_AUFNAHME_ZEIT;
	if (e == EINGABE_DREHEN && !felder) {
		drehen(a, wert);
		return;
	}
	if (wischen && (hier == SEITE_AUFNAHME_NAMEN || hier == SEITE_AUFNAHME_VERB || hier == SEITE_AUFNAHME_LISTE)) {
		blaettern(a, e == EINGABE_WISCHEN_OBEN);
		return;
	}
	if (e == EINGABE_AUF_SUCHE) {
		if (text && l->unter == AUF_EINGEBEN) text_geaendert(a, text);
		return;
	}
	/* Alles, was etwas auslöst, wartet auf die Antwort. */
	if (l->wartet && e != EINGABE_DREHEN) return;
	l->druck_tara_nr = g->tara_nr;

	ding_t d = KEINS;
	if (e == EINGABE_KNOPF_LANG && hier != SEITE_AUFNAHME_MENUE) {
		d = DING(DING_MENUE, "");
	} else if (felder || (hier == SEITE_AUFNAHME_EINGEBEN && e != EINGABE_ZEILE)) {
		l->tat = abl_streuen((uint32_t)hier + 1, KEINS);
		if (eben && (l->unter != g->unter || !auf_da(a))) {
			if (e != EINGABE_SCHLIESSEN && l->tat != l->gesendet) abl_hinweis(a, NICHT_MEHR_DA);
			return;
		}
		if (eben) a->fokus_knopf = g->fokus;
		if (hier == SEITE_AUFNAHME_ZUTAT) eingabe_zutat(a, e, wert);
		else if (hier == SEITE_AUFNAHME_ZEIT) eingabe_zeit(a, e, wert);
		else eingabe_eingeben(a, e, text);
		return;
	} else {
		int i = getroffen(g, e, wert);
		if (i < 0 || i >= STELLEN_MAX) return;
		d = DING(g->ding[i].art, g->ding[i].name);
		/* Ein Tipp wählt die Zeile auch, bis Styr geantwortet hat. Nach der
		 * Zahl ist wieder der Knopf dran, wie im Kochschritt. */
		if (!eben && (d.art == DING_VERB || (d.art == DING_NAME && hier == SEITE_AUFNAHME_NAMEN))) a->auswahl = i;
		if (!eben && d.art == DING_TARA && e == EINGABE_KNOPF) a->fokus_knopf = FOKUS_AUF_KNOPF;
	}
	if (d.art == DING_KEINS) return;
	l->tat = abl_streuen((uint32_t)hier + 1, d);
	if (eben) nachholen(a, g, d);
	else handeln(a, hier, d);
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
	if (l->wartet) {
		l->stand_kam = true;
		if (l->beginnt) a->eingabe_da = true; /* selbst begonnen */
	}
	if (!a->stand.aufnahme_da) {
		auf_weg(a);
		/* Fertig oder verworfen: Vielleicht steht ein Rezept mehr da. */
		if (l->id[0]) {
			a->entdecken.veraltet = true;
			/* Wer weiter zuhört, bekommt das Gewicht ohne Nummer. */
			a->gewicht_laenge = 0;
			a->drossel.gesendet = false;
		}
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
			if (l->wiegen_wartet) abl_hinweis(a, "Das ist schon eingetragen.");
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
	/* Wer zweimal tippt, um sie zu wecken, hat noch nichts gesehen. */
	memset(&a->gezeigt[0], 0, sizeof(a->gezeigt[0]));
	a->gezeigt[0].seite = SEITE_ANZAHL;
	a->gezeigt[0].ab_ms = a->jetzt_ms - REAKTION_MS;
	a->anzahl_gezeigt = 1;
	a->eingabe_da = false;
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
	if (!l->wartet && abl_vorbei(a->jetzt_ms, l->gesendet_ms, 2 * REAKTION_MS)) l->gesendet = 0;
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
	if (l->wiegen_wartet && w->stabil) {
		l->druck_tara_nr = l->wiegen_tara_nr;
		wiegen_senden(a, l->wiegen_name[0] ? l->wiegen_name : NULL);
	}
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
