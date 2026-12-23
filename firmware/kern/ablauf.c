#include "ablauf_intern.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define ANZEIGE_FERTIG_MS 3000u
#define VERLASSEN_MS 3000u
#define MELDUNG_NACH_MS 10000u
#define ZUSTAND_ABSTAND_MS 60000u
#define ANGEBOT_RUECKMELDUNG_MS 2000u

enum {
	ZEILE_HELLIGKEIT,
	ZEILE_SCHLAFEN,
	ZEILE_WLAN,
	ZEILE_ABGLEICH,
	ZEILE_PLATTEN,
	ZEILE_FASSUNG,
	ZEILE_KUERZEL,
	ZEILE_EINHEIT,
	ZEILE_TON,
	ZEILE_EINST_ANZAHL,
};

static bool ota_angebot_neuer(const ablauf_t *a);

static int zeilen_einstellungen(const ablauf_t *a)
{
	(void)a;
	return ZEILE_EINST_ANZAHL;
}

static bool vorbei(uint32_t jetzt, uint32_t seit, uint32_t dauer)
{
	return (uint32_t)(jetzt - seit) >= dauer;
}

static void befehl(ablauf_t *a, befehl_t b)
{
	if (a->anzahl_befehle == ABLAUF_BEFEHLE_MAX) return;
	a->befehle[(a->befehl_kopf + a->anzahl_befehle) % ABLAUF_BEFEHLE_MAX] = b;
	a->anzahl_befehle++;
}

void abl_befehl(ablauf_t *a, befehl_t b) { befehl(a, b); }
bool abl_vorbei(uint32_t jetzt, uint32_t seit, uint32_t dauer) { return vorbei(jetzt, seit, dauer); }

bool ablauf_befehl(ablauf_t *a, befehl_t *aus)
{
	if (a->anzahl_befehle == 0) return false;
	*aus = a->befehle[a->befehl_kopf];
	a->befehl_kopf = (a->befehl_kopf + 1) % ABLAUF_BEFEHLE_MAX;
	a->anzahl_befehle--;
	return true;
}

static void kopieren(char *ziel, size_t groesse, const char *quelle)
{
	snprintf(ziel, groesse, "%s", quelle ? quelle : "");
}

void abl_kopieren(char *ziel, size_t groesse, const char *quelle) { kopieren(ziel, groesse, quelle); }

void abl_hinweis(ablauf_t *a, const char *text)
{
	kopieren(a->hinweis, sizeof(a->hinweis), text);
	a->hinweis_ms = a->jetzt_ms;
	ton_abspielen(&a->ton, KLANG_FEHLER);
}

void ablauf_start(ablauf_t *a, waage_t *w, postausgang_t *p, const einstellungen_t *e, const char *fassung,
                  const char *platine, bool gekoppelt, const char *adresse, uint32_t jetzt_ms)
{
	memset(a, 0, sizeof(*a));
	a->waage = w;
	a->post = p;
	a->einst = *e;
	if (!a->einst.kuerzel_gesetzt) {
		kuerzel_standard(a->einst.kuerzel);
		a->einst.kuerzel_gesetzt = 1;
	} else {
		kuerzel_pruefen(a->einst.kuerzel);
	}
	if (a->einst.standard_einheit >= EINHEIT_ANZAHL) a->einst.standard_einheit = EINHEIT_G;
	if (!a->einst.ton_gesetzt) {
		a->einst.lautstaerke = TON_LAUTSTAERKE_STANDARD;
		a->einst.ton_rueckmeldung = 1;
		a->einst.ton_timer = 1;
		a->einst.ton_stumm = 0;
		a->einst.ton_gesetzt = 1;
	} else if (a->einst.lautstaerke > 100) {
		a->einst.lautstaerke = 100;
	}
	a->einheit = (einheit_t)a->einst.standard_einheit;
	a->ziel_entwurf_g = 250;
	a->baecker_entwurf_g = 500;
	a->stueck_ref_idx = 1;
	a->koch_skalierung = 100;
	timer_init(&a->timer);
	stueck_init(&a->stueck);
	baecker_init(&a->baecker);
	entdecken_liste_init(&a->entdecken);
	entdecken_rezept_init(&a->entdecken_rezept);
	ton_init(&a->ton, NULL);
	ton_konfigurieren(&a->ton, a->einst.lautstaerke, a->einst.ton_rueckmeldung != 0, a->einst.ton_timer != 0,
	                  a->einst.ton_stumm != 0);
	kopieren(a->fassung, sizeof(a->fassung), fassung);
	kopieren(a->platine, sizeof(a->platine), platine);
	a->gekoppelt = gekoppelt;
	kopieren(a->adresse, sizeof(a->adresse), adresse && adresse[0] ? adresse : "http://");
	a->jetzt_ms = jetzt_ms;
	a->seite = SEITE_WIEGEN;
	a->menue = SEITE_WIEGEN;
	a->aktiv_ms = jetzt_ms;
	a->beruehrt_ms = jetzt_ms;
	a->kanal_weg_ms = jetzt_ms;
	a->akku = 100;
	a->abgleich_g = 1000;
	drossel_start(&a->drossel);
}

void ablauf_ton_ausgabe(ablauf_t *a, const ton_ausgabe_t *ausgabe)
{
	ton_ausgabe_setzen(&a->ton, ausgabe);
}

static void ton_anwenden(ablauf_t *a)
{
	ton_konfigurieren(&a->ton, a->einst.lautstaerke, a->einst.ton_rueckmeldung != 0, a->einst.ton_timer != 0,
	                  a->einst.ton_stumm != 0);
}

static void timer_alarm_quittieren(ablauf_t *a)
{
	if (!a->timer_alarm) return;
	a->timer_alarm = false;
	ton_alarm_stop(&a->ton);
	if (a->timer_alarm_styr_id[0]) {
		kopieren(a->timer_quittiert_styr_id, sizeof(a->timer_quittiert_styr_id), a->timer_alarm_styr_id);
		a->timer_alarm_styr_id[0] = '\0';
	} else {
		timer_quittieren(&a->timer);
	}
}

/* --- Zustand ------------------------------------------------------- */

static bool kochen_aktiv(const ablauf_t *a)
{
	return a->stand_da && a->stand.kochen_da;
}

/* Wer aufnimmt, sieht die Aufnahme, auch wenn daneben gekocht wird. */
static bool kochen_gezeigt(const ablauf_t *a)
{
	return kochen_aktiv(a) && !auf_da(a);
}

static int32_t vorrat_rest(const ablauf_t *a)
{
	return a->stand.vorrat.rest_ms - (int32_t)(a->jetzt_ms - a->stand_ms);
}

static bool vorrat_aktiv(const ablauf_t *a)
{
	return a->stand_da && a->stand.vorrat_da && vorrat_rest(a) > 0;
}

bool abl_vorrat_aktiv(const ablauf_t *a) { return vorrat_aktiv(a); }

static bool zutat_erledigt(const ablauf_t *a, int i)
{
	return a->stand.kochen.wiegen[i].erledigt || a->lokal_erledigt[i];
}

/* Erste offene Zutat ab i, reihum. -1, wenn alle erledigt sind. */
static int offene_zutat(const ablauf_t *a, int ab)
{
	int n = a->stand.kochen.anzahl_wiegen;
	for (int k = 0; k < n; k++) {
		int i = (ab + k) % n;
		if (!zutat_erledigt(a, i)) return i;
	}
	return -1;
}

static seite_t bestimmen(const ablauf_t *a)
{
	if (a->ende == ENDE_LADEN) return SEITE_LADEN;
	if (a->ende == ENDE_AKKU_LEER) return SEITE_AKKU_LEER;
	if (a->waage->ueberlast) return SEITE_ZU_SCHWER;
	if (a->ota_laeuft) return SEITE_AKTUALISIEREN;
	if (a->timer_alarm) return SEITE_TIMER_ALARM;
	if (a->menue != SEITE_WIEGEN) return a->menue;
	if (vorrat_aktiv(a)) return SEITE_VORRAT;
	if (auf_gezeigt(a)) return auf_seite(a);
	if (kochen_gezeigt(a)) {
		/* Nach "weiter" bleibt die Seite stehen, bis Styr blättert. */
		if (a->seite_verlassen && (a->seite == SEITE_KOCHEN_ZIEL || a->seite == SEITE_KOCHEN_TEXT)) return a->seite;
		return offene_zutat(a, 0) >= 0 ? SEITE_KOCHEN_ZIEL : SEITE_KOCHEN_TEXT;
	}
	return SEITE_WIEGEN;
}

/* --- Was zu sehen ist und eben noch zu sehen war ---------------------- */

bool abl_ding_gleich(ding_t x, ding_t y)
{
	return x.art == y.art && x.nr == y.nr && strcmp(x.name, y.name) == 0;
}

uint32_t abl_streuen(uint32_t k, ding_t d)
{
	k = ((k ? k : 2166136261u) ^ (uint32_t)d.art) * 16777619u;
	k = (k ^ (uint32_t)d.nr) * 16777619u;
	for (const unsigned char *p = (const unsigned char *)d.name; *p; p++) k = (k ^ *p) * 16777619u;
	return (k ^ 0xFFu) * 16777619u;
}

/* Was an Stelle i der Seite steht, gezählt wie auswahl oder fokus_knopf.
 * Nur auf Seiten, die sich ändern können, während jemand drückt. */
static ding_t ding(const ablauf_t *a, int i)
{
	const stand_kochen_t *k = &a->stand.kochen;
	if (auf_ist_seite(a->seite)) return auf_ding(a, i);
	switch (a->seite) {
	case SEITE_KOCHEN_ZIEL:
		if (i == 0 && a->zutat >= 0 && a->zutat < k->anzahl_wiegen)
			return (ding_t){DING_GEWOGEN, k->wiegen[a->zutat].id, k->seite};
		break;
	case SEITE_KOCHEN_TEXT:
		if (i == 0) return (ding_t){DING_WEITER, "", k->seite};
		break;
	case SEITE_VORRAT:
		if (i == 0) return (ding_t){DING_AUFTRAG, a->stand.vorrat.auftrag, 0};
		break;
	case SEITE_WLAN:
		if (i >= 0 && i < a->anzahl_netze) return (ding_t){DING_NETZ, a->netze[i].ssid, a->netze[i].offen};
		if (i == a->anzahl_netze) return (ding_t){DING_ZU, "", 0};
		if (i == a->anzahl_netze + 1) return (ding_t){DING_NEU_SUCHEN, "", 0};
		break;
	case SEITE_ENTDECKEN_LISTE:
		if (i != 0) break;
		if (a->entdecken_auswahl < 0 || a->entdecken_auswahl >= a->entdecken.anzahl) return (ding_t){DING_ZUM_WIEGEN, "", 0};
		return (ding_t){DING_REZEPT, a->entdecken.eintraege[a->entdecken_auswahl].id, 0};
	default: break;
	}
	return (ding_t){.name = ""};
}

/* Kann alt von selbst zu neu werden, während jemand auf alt drückt? Die
 * übrigen Wechsel folgen aus einer Eingabe oder zeigen etwas, das keine
 * Eingabe annimmt. */
static bool wechselt_von_selbst(seite_t alt, seite_t neu)
{
#define LAEUFT(s) ((s) == SEITE_WIEGEN || (s) == SEITE_KOCHEN_ZIEL || (s) == SEITE_KOCHEN_TEXT || (s) == SEITE_VORRAT || auf_ist_seite(s))
	return alt == neu || alt == SEITE_ANZAHL || alt == SEITE_TIMER_ALARM || neu == SEITE_TIMER_ALARM || (LAEUFT(alt) && LAEUFT(neu));
#undef LAEUFT
}

static void gezeigt_fortschreiben(ablauf_t *a)
{
	gezeigt_t *g = a->gezeigt;
	const auf_lage_t *l = &a->auf;
	bool auf = auf_ist_seite(a->seite);
	int fokus = auf ? auf_fokus(a) : a->fokus_knopf;
	/* Alles, was sich treffen lässt, und was der Knopf davon nimmt. In der
	 * Tastatur gehört der Drehknopf den Tasten. */
	uint32_t k = abl_streuen(0, (ding_t){DING_KEINS, "", (int)a->seite * 64 + (auf ? (int)l->unter : 0)});
	for (int i = 0; i < STELLEN_MAX; i++) k = abl_streuen(k, ding(a, i));
	if (a->seite != SEITE_AUFNAHME_EINGEBEN) k = abl_streuen(k, (ding_t){DING_KEINS, "", a->auswahl * 64 + fokus});
	/* Eine andere Nummer heißt: Inzwischen wurde gewogen, auch wenn alles
	 * gleich aussieht. */
	uint32_t tara_nr = auf ? a->stand.aufnahme.tara_nr : 0;
	k = abl_streuen(k, (ding_t){DING_KEINS, "", (int)tara_nr});
	bool eingabe = a->eingabe_da;
	a->eingabe_da = false;
	a->auf.unter_gezeigt = l->unter;
	if (a->anzahl_gezeigt > 0 && k == g[0].kennung) {
		if (vorbei(a->jetzt_ms, g[0].ab_ms, REAKTION_MS)) a->anzahl_gezeigt = 1;
		return;
	}
	if (a->anzahl_gezeigt > 0 && !eingabe && wechselt_von_selbst(g[0].seite, a->seite)) {
		if (a->anzahl_gezeigt < GEZEIGT_MAX) a->anzahl_gezeigt++;
		memmove(&g[1], &g[0], (size_t)(a->anzahl_gezeigt - 1) * sizeof(g[0]));
	} else {
		a->anzahl_gezeigt = 1;
	}
	g[0].ab_ms = a->jetzt_ms;
	g[0].kennung = k;
	g[0].seite = a->seite;
	g[0].auswahl = a->auswahl;
	g[0].fokus = fokus;
	for (int i = 0; i < STELLEN_MAX; i++) {
		ding_t d = ding(a, i);
		g[0].ding[i].art = d.art;
		g[0].ding[i].nr = d.nr;
		kopieren(g[0].ding[i].name, sizeof(g[0].ding[i].name), d.name);
	}
	kopieren(g[0].aufnahme, sizeof(g[0].aufnahme), l->id);
	g[0].tara_nr = tara_nr;
	g[0].unter = l->unter;
	g[0].zweck = l->zweck;
	g[0].dazu = l->dazu;
	g[0].verb_aendern = l->verb_aendern;
	g[0].aus_liste = l->aus_liste;
}

/* Die Seite, der ein Druck jetzt gilt: Wer drückt, hat vor REAKTION_MS
 * hingesehen. */
static const gezeigt_t *gemeint(const ablauf_t *a)
{
	for (int i = 0; i < a->anzahl_gezeigt; i++)
		if (vorbei(a->jetzt_ms, a->gezeigt[i].ab_ms, REAKTION_MS)) return &a->gezeigt[i];
	return &a->gezeigt[a->anzahl_gezeigt - 1];
}

/* Wechselt die gezeigte Seite, beginnt der Drehknopf dort vorn. */
static void seite_setzen(ablauf_t *a)
{
	seite_t s = bestimmen(a);
	if (s != a->seite || (auf_ist_seite(s) && auf_andere_seite(a))) {
		a->fokus_knopf = 0;
		if (auf_ist_seite(s)) auf_seite_neu(a);
	}
	a->seite = s;
	gezeigt_fortschreiben(a);
}

void abl_seite_setzen(ablauf_t *a) { seite_setzen(a); }

/* Werkzeuge: Skalieren gibt es nur beim Kochen, "Fertig" steht dahinter. */
static void werkzeuge_folgen(ablauf_t *a, bool war_kochen)
{
	if (a->menue != SEITE_WERKZEUGE || war_kochen == kochen_gezeigt(a)) return;
	if (war_kochen && a->auswahl > WERKZEUG_SKALIEREN) a->auswahl = WERKZEUG_SKALIEREN;
	else if (!war_kochen && a->auswahl == WERKZEUG_SKALIEREN) a->auswahl++;
}

static void melden(ablauf_t *a, size_t (*bau)(char *, size_t, const char *, int), int seite)
{
	char id[MELDUNG_ID_LAENGE + 1], m[MELDUNG_MAX];
	post_id(a->post, id);
	size_t n = bau(m, sizeof(m), id, seite);
	post_anhaengen(a->post, id, m, n, a->jetzt_ms);
}

static bool verbunden_mit_styr(const ablauf_t *a)
{
	return a->gekoppelt && a->kanal_verbunden && !a->post->nicht_gekoppelt && a->zertifikat == ZERTIFIKAT_GUT;
}

bool abl_verbunden(const ablauf_t *a) { return verbunden_mit_styr(a); }

/* "An Styr" auf Wiegen: anbieten oder gerade gesendet. */
static bool styr_anbieten(const ablauf_t *a)
{
	return verbunden_mit_styr(a) && !kochen_aktiv(a) && a->waage->gramm >= 1 && !a->waage->ueberlast;
}

static bool styr_angeboten(const ablauf_t *a)
{
	return a->angebot_gesendet && !a->vorrat_auftrag[0] && (uint32_t)(a->jetzt_ms - a->angebot_ms) < ANGEBOT_RUECKMELDUNG_MS;
}

static void angebot_senden(ablauf_t *a, const char *auftrag)
{
	char id[MELDUNG_ID_LAENGE + 1], m[MELDUNG_MAX];
	post_id(a->post, id);
	size_t n = meldung_angebot(m, sizeof(m), id, a->waage->gramm, auftrag);
	post_anhaengen(a->post, id, m, n, a->jetzt_ms);
	a->angebot_wartet = false;
	a->angebot_gesendet = true;
	a->angebot_ms = a->jetzt_ms;
}

/* --- Aus und am Kabel ---------------------------------------------- */

static void ganz_aus(ablauf_t *a)
{
	if (a->aus_befohlen) return;
	a->aus_befohlen = true;
	a->timer_alarm = false;
	ton_alarm_stop(&a->ton);
	befehl(a, BEFEHL_SICHERN_NULLPUNKT);
	befehl(a, BEFEHL_AUSSCHALTEN);
}

static void am_kabel_schlafen(ablauf_t *a)
{
	a->ende = ENDE_KEIN;
	a->am_kabel = true;
	a->nachts_wach = false;
	a->menue = SEITE_WIEGEN;
	a->brutto_ref = a->waage->brutto_g;
	a->schlaf_seit_ms = a->jetzt_ms;
	if (auf_da(a)) auf_schlafen(a);
	if (!a->schlaeft) {
		a->schlaeft = true;
		befehl(a, BEFEHL_SICHERN_NULLPUNKT);
		befehl(a, BEFEHL_SCHLAFEN);
	}
}

/* Aus: ohne USB wirklich aus, am Kabel erst den Ladezustand zeigen
 * (zeigen = false: gleich schlafen, etwa nach 12 h Schlaf). */
static void ausschalten(ablauf_t *a, bool zeigen)
{
	if (!a->usb) {
		ganz_aus(a);
		return;
	}
	if (!zeigen) {
		am_kabel_schlafen(a);
		return;
	}
	if (a->schlaeft || a->nachts_wach) {
		a->schlaeft = false;
		a->nachts_wach = false;
		befehl(a, BEFEHL_WECKEN);
	}
	if (a->ota_laeuft) {
		a->ota_laeuft = false;
		befehl(a, BEFEHL_AKTUALISIEREN_ABBRECHEN);
	}
	a->menue = SEITE_WIEGEN;
	a->ende = ENDE_LADEN;
	a->ende_ms = a->jetzt_ms;
	seite_setzen(a);
}

void ablauf_ladepause(ablauf_t *a, bool ja)
{
	a->ladepause = ja;
}

void ablauf_am_kabel_gestartet(ablauf_t *a)
{
	ausschalten(a, true);
}

static void zustand_senden(ablauf_t *a)
{
	char m[MELDUNG_MAX];
	size_t n = meldung_zustand(m, sizeof(m), a->akku, a->laedt, a->fassung, a->platine, a->rssi);
	post_anhaengen(a->post, "", m, n, a->jetzt_ms);
	a->zustand_ms = a->jetzt_ms;
	a->zustand_faellig = false;
}

/* --- Kochschritt ---------------------------------------------------- */

static void zutat_waehlen(ablauf_t *a, int i)
{
	a->zutat = i;
	a->ziel_war_erreicht = false;
	waage_tara(a->waage);
}

static void kochen_weiter(ablauf_t *a)
{
	stand_kochen_t *k = &a->stand.kochen;
	if (a->seite == SEITE_KOCHEN_ZIEL && a->zutat >= 0 && a->zutat < k->anzahl_wiegen &&
	    !zutat_erledigt(a, a->zutat)) {
		char id[MELDUNG_ID_LAENGE + 1], m[MELDUNG_MAX];
		post_id(a->post, id);
		size_t n = meldung_gewogen(m, sizeof(m), id, k->wiegen[a->zutat].id, a->waage->gramm);
		post_anhaengen(a->post, id, m, n, a->jetzt_ms);
		a->lokal_erledigt[a->zutat] = true;
		int naechste = offene_zutat(a, a->zutat + 1);
		if (naechste >= 0) {
			zutat_waehlen(a, naechste);
			return;
		}
	}
	melden(a, meldung_weiter, k->seite);
	a->seite_verlassen = true;
	a->verlassen_ms = a->jetzt_ms;
}

static void menue_oeffnen(ablauf_t *a, seite_t s);

/* --- Entdecken ------------------------------------------------------- */

static const char *entdecken_bild_pfad(const ablauf_t *a)
{
	if (a->menue == SEITE_ENTDECKEN_LISTE) {
		if (a->entdecken.anzahl > 0 && a->entdecken_auswahl >= 0 && a->entdecken_auswahl < a->entdecken.anzahl)
			return a->entdecken.eintraege[a->entdecken_auswahl].bild;
	} else if (a->menue == SEITE_ENTDECKEN_REZEPT) {
		if (a->entdecken_rezept.geladen) return a->entdecken_rezept.bild;
	} else if (a->menue == SEITE_ENTDECKEN_SCHRITT) {
		if (a->entdecken_rezept.geladen && a->entdecken_schritt >= 0 &&
		    a->entdecken_schritt < a->entdecken_rezept.anzahl_schritte)
			return a->entdecken_rezept.schritte[a->entdecken_schritt].bild;
	}
	return "";
}

static void entdecken_bild_anfordern(ablauf_t *a)
{
	if (!verbunden_mit_styr(a)) return;
	const char *pfad = entdecken_bild_pfad(a);
	if (pfad[0] && strcmp(pfad, a->bild_angefragt) != 0 && strcmp(pfad, a->bild_geladen) != 0) {
		kopieren(a->bild_angefragt, sizeof(a->bild_angefragt), pfad);
		befehl(a, BEFEHL_BILD_LADEN);
	}
}

static void entdecken_liste_laden(ablauf_t *a, int ab)
{
	if (!verbunden_mit_styr(a) || a->entdecken.laden_laeuft) return;
	a->entdecken.laden_laeuft = true;
	a->entdecken.fehler = false;
	a->entdecken.angefragt_ab = ab < 0 ? 0 : ab;
	befehl(a, BEFEHL_REZEPTE_LADEN);
}

static void entdecken_oeffnen(ablauf_t *a)
{
	menue_oeffnen(a, SEITE_ENTDECKEN_LISTE);
	a->entdecken_kochen_gesendet = false;
	if (!a->gekoppelt || a->post->nicht_gekoppelt) return;
	if (verbunden_mit_styr(a)) {
		if (!a->entdecken.geladen || a->entdecken.fehler || a->entdecken.veraltet) entdecken_liste_laden(a, 0);
		else entdecken_bild_anfordern(a);
	}
}

static void entdecken_rezept_oeffnen(ablauf_t *a, const char *id)
{
	menue_oeffnen(a, SEITE_ENTDECKEN_REZEPT);
	a->entdecken_zutat_ab = 0;
	a->entdecken_schritt = 0;
	a->entdecken_rezept_fehler = false;
	a->entdecken_kochen_gesendet = false;
	kopieren(a->entdecken_rezept_id, sizeof(a->entdecken_rezept_id), id);
	if (a->entdecken_rezept.geladen && strcmp(a->entdecken_rezept.id, id) == 0) {
		a->entdecken_rezept_laedt = false;
		entdecken_bild_anfordern(a);
	} else if (verbunden_mit_styr(a)) {
		/* Bis die Antwort da ist, darf niemand das vorige kochen. */
		a->entdecken_rezept.geladen = false;
		a->entdecken_rezept_laedt = true;
		befehl(a, BEFEHL_REZEPT_LADEN);
	} else {
		a->entdecken_rezept.geladen = false;
		a->entdecken_rezept_laedt = false;
		a->entdecken_rezept_fehler = true;
	}
}

static void entdecken_kochen_starten(ablauf_t *a)
{
	if (!verbunden_mit_styr(a)) {
		kopieren(a->fehler, sizeof(a->fehler), "Styr nicht erreichbar");
		return;
	}
	const char *rid = a->entdecken_rezept.geladen ? a->entdecken_rezept.id : a->entdecken_rezept_id;
	if (!rid[0]) return;
	char id[MELDUNG_ID_LAENGE + 1], m[MELDUNG_MAX];
	post_id(a->post, id);
	size_t n = meldung_kochen(m, sizeof(m), id, rid);
	post_anhaengen(a->post, id, m, n, a->jetzt_ms);
	a->entdecken_kochen_gesendet = true;
	a->entdecken_kochen_ms = a->jetzt_ms;
	a->kochen_aus_entdecken = true;
	a->fehler[0] = '\0';
}

static void kochen_beenden_ausfuehren(ablauf_t *a)
{
	if (a->stand_da && a->stand.kochen_da && a->stand.kochen.rezept_id[0]) {
		char id[MELDUNG_ID_LAENGE + 1], m[MELDUNG_MAX];
		post_id(a->post, id);
		size_t n = meldung_beenden(m, sizeof(m), id, a->stand.kochen.rezept_id);
		post_anhaengen(a->post, id, m, n, a->jetzt_ms);
	}
	a->stand.kochen_da = false;
	a->koch_rezept[0] = '\0';
	a->seite_verlassen = false;
	if (a->kochen_aus_entdecken) {
		a->kochen_aus_entdecken = false;
		entdecken_oeffnen(a);
	} else {
		a->menue = SEITE_WIEGEN;
	}
}

static void entdecken_blaettern(ablauf_t *a, int schritte)
{
	if (a->entdecken.anzahl <= 0 || schritte == 0) return;
	int neu = a->entdecken_auswahl + schritte;
	if (neu < 0) neu = 0;
	if (neu >= a->entdecken.anzahl) neu = a->entdecken.anzahl - 1;
	a->entdecken_auswahl = neu;
	if (entdecken_nachladen_noetig(&a->entdecken, a->entdecken_auswahl))
		entdecken_liste_laden(a, a->entdecken.anzahl);
	entdecken_bild_anfordern(a);
}

/* --- Einstellungen und Einrichten ------------------------------------ */

static void menue_oeffnen(ablauf_t *a, seite_t s)
{
	a->menue = s;
	a->auswahl = 0;
	a->wert_aendern = false;
	a->fokus_knopf = 0;
	a->fehler[0] = '\0';
	a->beschaeftigt = false;
	a->platten_lernen = false;
	if (s == SEITE_WLAN) {
		a->suche_laeuft = true;
		befehl(a, BEFEHL_WLAN_SUCHEN);
	}
	if (s == SEITE_ABGLEICH_LEER) a->waage->abgleich_null_da = false;
	if (s == SEITE_GEKOPPELT || s == SEITE_ABGLEICH_FERTIG) a->fertig_ms = a->jetzt_ms;
	if (s == SEITE_ZIEL_STELLEN) a->ziel_entwurf_g = a->ziel_frei_g > 0 ? a->ziel_frei_g : 250;
	if (s == SEITE_ZUWIEGEN && !a->zuwiegen.aktiv) zuwiegen_start(&a->zuwiegen);
	if (s == SEITE_BAECKER) {
		if (a->waage->gramm >= BAECKER_MIN_G) a->baecker_entwurf_g = a->waage->gramm;
		else if (a->baecker.aktiv) a->baecker_entwurf_g = a->baecker.basis_g;
	}
}

static void wert_aendern(ablauf_t *a, int zeile, int schritte)
{
	einstellungen_t *e = &a->einst;
	if (zeile == ZEILE_HELLIGKEIT) {
		int h = e->helligkeit + 10 * schritte;
		if (h < 10) h = 10;
		if (h > 100) h = 100;
		e->helligkeit = (uint8_t)h;
		befehl(a, BEFEHL_HELLIGKEIT);
	} else if (zeile == ZEILE_SCHLAFEN) {
		int m = e->schlaf_min + schritte;
		if (m < 1) m = 1;
		if (m > 30) m = 30;
		e->schlaf_min = (uint8_t)m;
	} else if (zeile == ZEILE_EINHEIT) {
		a->einheit = einheit_naechste((einheit_t)e->standard_einheit, schritte);
		e->standard_einheit = (uint8_t)a->einheit;
	} else {
		return;
	}
	befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
}

/* Platten lernen: erst die Platte abnehmen (der leere Träger wird Bezug),
 * dann jede Platte auflegen. */
static void platten_oeffnen(ablauf_t *a)
{
	a->platten_lernen = true;
	a->platten_schritt = 0;
	a->platte_ergebnis = PLATTEN_ERGEBNIS_KEINS;
	a->wert_aendern = false;
	a->fokus_knopf = FOKUS_PLATTEN_LERNEN;
}

static void platten_lernen(ablauf_t *a)
{
	if (a->platten_schritt == 0) {
		if (waage_traeger_lernen(a->waage)) {
			befehl(a, BEFEHL_SICHERN_ABGLEICH);
			a->platten_schritt = 1;
			a->platte_ergebnis = PLATTEN_ERGEBNIS_KEINS;
		} else {
			a->platte_ergebnis = PLATTE_UNRUHIG;
			ton_abspielen(&a->ton, KLANG_FEHLER);
		}
		return;
	}
	platte_ergebnis_t r = waage_platte_lernen(a->waage);
	a->platte_ergebnis = (int)r;
	if (r == PLATTE_NEU || r == PLATTE_ERNEUERT || r == PLATTE_ERSETZT) befehl(a, BEFEHL_SICHERN_ABGLEICH);
	else ton_abspielen(&a->ton, KLANG_FEHLER);
}

static void einstellungen_zeile(ablauf_t *a, int zeile)
{
	if (zeile < 0 || zeile > zeilen_einstellungen(a)) return;
	if (zeile == zeilen_einstellungen(a)) {
		/* hinter der letzten Zeile: "Fertig" */
		a->menue = SEITE_WIEGEN;
		return;
	}
	a->auswahl = zeile;
	if (zeile == ZEILE_WLAN) menue_oeffnen(a, SEITE_WLAN);
	else if (zeile == ZEILE_PLATTEN) platten_oeffnen(a);
	else if (zeile == ZEILE_ABGLEICH) menue_oeffnen(a, SEITE_ABGLEICH_LEER);
	else if (zeile == ZEILE_KUERZEL) menue_oeffnen(a, SEITE_KUERZEL);
	else if (zeile == ZEILE_TON) menue_oeffnen(a, SEITE_TON);
	else if (zeile == ZEILE_FASSUNG) {
		/* Bestätigt: laden, sobald die Platte leer ist und niemand kocht. */
		if (!ota_angebot_neuer(a)) return;
		a->ota_gewuenscht = true;
		a->ota_spaeter = false;
		a->menue = SEITE_WIEGEN;
	} else a->wert_aendern = !a->wert_aendern;
}

static int32_t gramm_schritt(int32_t wert, int schritte, int32_t min_g, int32_t max_g)
{
	int dir = schritte > 0 ? 1 : -1;
	int n = schritte > 0 ? schritte : -schritte;
	for (int i = 0; i < n; i++) {
		int32_t s = (wert < 200 || (wert == 200 && dir < 0))    ? 10
		            : (wert < 1000 || (wert == 1000 && dir < 0)) ? 25
		                                                         : 50;
		wert += dir * s;
		if (wert < min_g) wert = min_g;
		if (wert > max_g) wert = max_g;
	}
	return wert;
}

/* Seiten mit einem Wert (FOKUS_WERT_*): was eine Eingabe dort heißt.
 * zahl_da: der Wert lässt sich gerade ändern (nicht beim laufenden Timer).
 * aus_da: "Aus" oben rechts ist zu sehen. Bei WERT_AENDERN steht in
 * *schritte, um wie viele Rasten. */
typedef enum { WERT_NICHTS, WERT_AENDERN, WERT_SCHRITT, WERT_SETZEN, WERT_AUS, WERT_ABBRECHEN } wert_tat_t;

static wert_tat_t wert_eingabe(ablauf_t *a, eingabe_t e, int wert, bool zahl_da, bool aus_da, int *schritte)
{
	if (!zahl_da && a->fokus_knopf == FOKUS_WERT_ZAHL) a->fokus_knopf = FOKUS_WERT_KNOPF;
	if (!aus_da && a->fokus_knopf == FOKUS_WERT_AUS) a->fokus_knopf = FOKUS_WERT_ABBRECHEN;
	*schritte = 0;
	switch (e) {
	case EINGABE_DREHEN: {
		if (a->fokus_knopf == FOKUS_WERT_ZAHL) {
			*schritte = wert;
			return WERT_AENDERN;
		}
		int dir = wert > 0 ? 1 : -1, n = wert > 0 ? wert : -wert;
		int min = zahl_da ? FOKUS_WERT_ZAHL : aus_da ? FOKUS_WERT_AUS : FOKUS_WERT_ABBRECHEN;
		int f = a->fokus_knopf;
		for (int i = 0; i < n && f != FOKUS_WERT_ZAHL; i++) {
			f += dir;
			if (f == FOKUS_WERT_AUS && !aus_da) f += dir;
			if (f < min) f = min;
			if (f > FOKUS_WERT_KNOPF) f = FOKUS_WERT_KNOPF;
		}
		a->fokus_knopf = f;
		return WERT_NICHTS;
	}
	case EINGABE_MINUS:
	case EINGABE_PLUS:
		if (!zahl_da) return WERT_NICHTS;
		*schritte = e == EINGABE_PLUS ? 1 : -1;
		return WERT_AENDERN;
	case EINGABE_WERT_SCHRITT: return zahl_da ? WERT_SCHRITT : WERT_NICHTS;
	case EINGABE_KNOPF:
		switch (a->fokus_knopf) {
		case FOKUS_WERT_ZAHL: a->fokus_knopf = FOKUS_WERT_KNOPF; return WERT_NICHTS;
		case FOKUS_WERT_AUS: return WERT_AUS;
		case FOKUS_WERT_ABBRECHEN: return WERT_ABBRECHEN;
		default: return WERT_SETZEN;
		}
	case EINGABE_WEITER: return WERT_SETZEN;
	case EINGABE_ZURUECKSETZEN:
	case EINGABE_KNOPF_LANG: return aus_da ? WERT_AUS : WERT_ABBRECHEN;
	case EINGABE_SCHLIESSEN: return WERT_ABBRECHEN;
	default: return WERT_NICHTS;
	}
}

/* Ist das Element mit Fokus f auf Wiegen gerade zu sehen? Wie die Sicht. */
static bool wiegen_fokus_da(const ablauf_t *a, int f)
{
	switch (f) {
	case FOKUS_WIEGEN_TIMER:
		return a->timer.aktiv || (a->stand_da && a->stand.kochen_da && a->stand.kochen.anzahl_timer > 0);
	case FOKUS_WIEGEN_STUMM: return a->einst.ton_stumm != 0 || a->einst.lautstaerke == 0;
	case FOKUS_WIEGEN_LINKS: return a->ziel_frei_g > 0 || a->zuwiegen.aktiv;
	case FOKUS_WIEGEN_STYR: return styr_anbieten(a) || styr_angeboten(a);
	case FOKUS_WIEGEN_RUHE: return false;
	default: return f > FOKUS_WIEGEN_RUHE && f < FOKUS_WIEGEN_ANZAHL;
	}
}

/* Drehen auf Wiegen: reihum durch die sichtbaren Elemente, Ruhe nur nach
 * FOKUS_RUHE_MS oder nach dem Drücken. */
static void wiegen_fokus_drehen(ablauf_t *a, int schritte)
{
	int dir = schritte < 0 ? -1 : 1;
	int n = schritte < 0 ? -schritte : schritte;
	int f = a->fokus_knopf;
	for (int i = 0; i < n; i++) {
		do f = (f + dir + FOKUS_WIEGEN_ANZAHL) % FOKUS_WIEGEN_ANZAHL;
		while (!wiegen_fokus_da(a, f));
	}
	a->fokus_knopf = f;
	a->fokus_ms = a->jetzt_ms;
}

static void aktion_ausfuehren(ablauf_t *a, aktion_t aktion, int schritt)
{
	switch (aktion) {
	case AKTION_TARA:
		a->halten = false;
		a->ziel_war_erreicht = false;
		waage_tara(a->waage);
		ton_abspielen(&a->ton, KLANG_TARA);
		break;
	case AKTION_EINHEIT:
		a->stueck.aktiv = false;
		a->einheit = einheit_naechste(a->einheit, schritt == 0 ? 1 : schritt);
		break;
	case AKTION_HALTEN:
		a->halten = !a->halten;
		if (a->halten) a->halten_gramm = a->waage->gramm;
		break;
	case AKTION_AN_STYR:
		if (verbunden_mit_styr(a)) {
			if (a->waage->stabil) angebot_senden(a, NULL);
			else a->angebot_wartet = true;
			a->vorrat_auftrag[0] = '\0';
		}
		break;
	case AKTION_WERKZEUGE: menue_oeffnen(a, SEITE_WERKZEUGE); break;
	case AKTION_TIMER:
		if (a->timer.abgelaufen) timer_quittieren(&a->timer);
		else menue_oeffnen(a, SEITE_TIMER);
		break;
	case AKTION_ZIEL: menue_oeffnen(a, SEITE_ZIEL_STELLEN); break;
	case AKTION_ZUWIEGEN: menue_oeffnen(a, SEITE_ZUWIEGEN); break;
	case AKTION_STUECK: menue_oeffnen(a, SEITE_STUECK); break;
	case AKTION_BAECKER: menue_oeffnen(a, SEITE_BAECKER); break;
	case AKTION_ENTDECKEN: entdecken_oeffnen(a); break;
	case AKTION_STUMM:
		a->einst.ton_stumm = a->einst.ton_stumm ? 0 : 1;
		a->einst.ton_gesetzt = 1;
		ton_anwenden(a);
		befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
		break;
	case AKTION_EINSTELLUNGEN: menue_oeffnen(a, SEITE_EINSTELLUNGEN); break;
	case AKTION_HELLIGKEIT: wert_aendern(a, ZEILE_HELLIGKEIT, schritt == 0 ? 1 : schritt); break;
	case AKTION_AUSWAHL: wiegen_fokus_drehen(a, schritt == 0 ? 1 : schritt); break;
	case AKTION_AUFNEHMEN:
		/* Ohne Styr sagen die Werkzeuge, warum es nicht geht: Auf Wiegen
		 * wäre dafür kein Platz. */
		if (!verbunden_mit_styr(a)) {
			menue_oeffnen(a, SEITE_WERKZEUGE);
			a->auswahl = WERKZEUG_AUFNEHMEN;
		}
		auf_beginnen(a, NULL);
		break;
	case AKTION_KEINE:
	default: break;
	}
}

static void netz_waehlen(ablauf_t *a, const char *ssid, bool offen)
{
	kopieren(a->ssid, sizeof(a->ssid), ssid);
	a->kennwort[0] = '\0';
	if (offen) {
		a->menue = SEITE_VERBINDEN;
		a->beschaeftigt = true;
		a->fehler[0] = '\0';
		befehl(a, BEFEHL_WLAN_VERBINDEN);
	} else {
		menue_oeffnen(a, SEITE_KENNWORT);
	}
}

static void abgleich_fehler(ablauf_t *a, abgleich_ergebnis_t r)
{
	ton_abspielen(&a->ton, KLANG_FEHLER);
	switch (r) {
	case ABGLEICH_UNRUHIG: kopieren(a->fehler, sizeof(a->fehler), "Die Waage ist noch unruhig"); break;
	case ABGLEICH_ZU_LEICHT:
		snprintf(a->fehler, sizeof(a->fehler), "Aufgelegt sind nicht %d g", a->abgleich_g);
		break;
	case ABGLEICH_BEREICH: kopieren(a->fehler, sizeof(a->fehler), "500 g bis 5 kg"); break;
	case ABGLEICH_OHNE_NULL: menue_oeffnen(a, SEITE_ABGLEICH_LEER); break;
	default: break;
	}
}

static void abgleich_aendern(ablauf_t *a, int schritte)
{
	int g = a->abgleich_g + 100 * schritte;
	if (g < (int)WAAGE_ABGLEICH_MIN_G) g = (int)WAAGE_ABGLEICH_MIN_G;
	if (g > (int)WAAGE_ABGLEICH_MAX_G) g = (int)WAAGE_ABGLEICH_MAX_G;
	a->abgleich_g = g;
	a->fehler[0] = '\0';
}

static void zertifikat_vergessen(ablauf_t *a)
{
	if (a->ca_bestaetigt || a->abdruck[0]) befehl(a, BEFEHL_ZERTIFIKAT_VERWERFEN);
	a->ca_bestaetigt = false;
	a->abdruck[0] = '\0';
}

static void menue_schliessen(ablauf_t *a)
{
	switch (a->menue) {
	case SEITE_WLAN:
	case SEITE_ADRESSE:
	case SEITE_ABGLEICH_LEER:
	case SEITE_ABGLEICH_GEWICHT:
	case SEITE_KUERZEL:
	case SEITE_TON: menue_oeffnen(a, SEITE_EINSTELLUNGEN); break;
	case SEITE_KENNWORT:
	case SEITE_VERBINDEN: menue_oeffnen(a, SEITE_WLAN); break;
	case SEITE_KOPPELCODE:
		zertifikat_vergessen(a);
		menue_oeffnen(a, SEITE_ADRESSE);
		break;
	default: a->menue = SEITE_WIEGEN; break;
	}
}

/* --- Eingaben ------------------------------------------------------- */

static void wlan_druck(ablauf_t *a, const gezeigt_t *g, int i)
{
	if (i < 0 || i >= STELLEN_MAX) return;
	switch (g->ding[i].art) {
	case DING_NETZ: netz_waehlen(a, g->ding[i].name, g->ding[i].nr != 0); break;
	case DING_ZU: menue_schliessen(a); break;
	case DING_NEU_SUCHEN: menue_oeffnen(a, SEITE_WLAN); break;
	default: break;
	}
}

/* Ein Druck, der einer Seite galt, die eben erst von selbst wechselte. true:
 * erledigt. false: Es gibt sie noch so, der Druck wirkt wie immer. */
static bool eben_noch(ablauf_t *a, const gezeigt_t *g, eingabe_t e, int wert)
{
	bool knopf = e == EINGABE_KNOPF, haupt = e == EINGABE_WEITER || (knopf && g->fokus == 0);
	ding_t d = {g->ding[0].art, g->ding[0].name, g->ding[0].nr};
	const stand_kochen_t *k = &a->stand.kochen;
	switch (g->seite) {
	case SEITE_ANZAHL:
	case SEITE_TIMER_ALARM: return true; /* noch dunkel, oder schon still */
	case SEITE_WLAN:
		if (!knopf && e != EINGABE_ZEILE) return false;
		wlan_druck(a, g, knopf ? g->auswahl : wert);
		return true;
	case SEITE_ENTDECKEN_LISTE:
		if (!haupt || !a->gekoppelt || a->post->nicht_gekoppelt) return false;
		if (d.art == DING_REZEPT) entdecken_rezept_oeffnen(a, d.name);
		else if (a->entdecken.anzahl == 0) return false;
		else if (knopf) a->menue = SEITE_WIEGEN;
		return true;
	case SEITE_VORRAT:
		if (!haupt || (vorrat_aktiv(a) && strcmp(a->stand.vorrat.auftrag, d.name) == 0)) return false;
		/* Schon übernommen, das war der zweite Druck. */
		if (strcmp(a->vorrat_auftrag, d.name) != 0) abl_hinweis(a, NICHT_MEHR_DA);
		return true;
	case SEITE_KOCHEN_ZIEL:
	case SEITE_KOCHEN_TEXT: {
		if (e == EINGABE_TARA || e == EINGABE_KNOPF_LANG || (knopf && g->fokus == FOKUS_KOCHEN_ZAHL)) return false;
		if (!kochen_gezeigt(a)) {
			abl_hinweis(a, NICHT_MEHR_DA);
			return true;
		}
		bool zurueck = e == EINGABE_ZURUECK || e == EINGABE_WISCHEN_RECHTS || (knopf && g->fokus == FOKUS_KOCHEN_ZURUECK);
		if (d.nr != k->seite && (zurueck || (haupt && d.art == DING_WEITER))) {
			/* Am Telefon wurde geblättert. Styr weiß, ob das noch gilt. */
			melden(a, zurueck ? meldung_zurueck : meldung_weiter, d.nr);
			return true;
		}
		if (!haupt || d.art != DING_GEWOGEN) return false;
		for (int i = 0; i < k->anzahl_wiegen; i++) {
			if (strcmp(k->wiegen[i].id, d.name) != 0) continue;
			/* Am Telefon abgehakt: Das wollte der Druck auch. */
			return i != a->zutat || zutat_erledigt(a, i);
		}
		abl_hinweis(a, NICHT_MEHR_DA);
		return true;
	}
	default: return false;
	}
}

void ablauf_eingabe(ablauf_t *a, eingabe_t e, int wert, const char *text)
{
	if (a->aus_befohlen || a->ende == ENDE_AKKU_LEER) return;
	bool knopf = e == EINGABE_KNOPF || e == EINGABE_KNOPF_LANG || e == EINGABE_KNOPF_AUS;
	/* Am Kabel schaltet nur der Knopf ein. */
	if (a->am_kabel && !knopf) return;
	a->am_kabel = false;
	a->aktiv_ms = a->jetzt_ms;
	a->beruehrt_ms = a->jetzt_ms;
	if (a->ende == ENDE_LADEN) {
		/* Wer während der Ladeanzeige etwas tut, will die Waage benutzen. */
		a->ende = ENDE_KEIN;
		a->eingabe_da = true;
		seite_setzen(a);
		return;
	}
	if (a->schlaeft || a->nachts_wach) {
		/* Wer die Waage weckt, will nicht zugleich Tara drücken. Nachts
		 * zum Aktualisieren geweckt, ist die Anzeige noch aus. */
		if (a->schlaeft && auf_da(a)) auf_geweckt(a);
		a->schlaeft = false;
		a->nachts_wach = false;
		befehl(a, BEFEHL_WECKEN);
		if (a->ota_laeuft) {
			a->ota_laeuft = false;
			befehl(a, BEFEHL_AKTUALISIEREN_ABBRECHEN);
		}
		return;
	}
	if (a->ota_laeuft) {
		/* Wer während des Ladens drückt, will wiegen: abbrechen, und der
		 * Wunsch vom Gerät gilt nicht mehr. */
		a->ota_laeuft = false;
		a->ota_gewuenscht = false;
		befehl(a, BEFEHL_AKTUALISIEREN_ABBRECHEN);
		return;
	}
	if (e == EINGABE_KNOPF_AUS) {
		timer_alarm_quittieren(a);
		ausschalten(a, true);
		return;
	}
	seite_setzen(a);
	const gezeigt_t *g = gemeint(a);
	bool eben = g != &a->gezeigt[0], anderswo = false;
	if (a->timer_alarm && (!eben || g->seite == SEITE_TIMER_ALARM)) {
		/* Ein Tipp irgendwo oder ein Knopfdruck stellt den Timeralarm ab. */
		timer_alarm_quittieren(a);
		a->eingabe_da = true;
		seite_setzen(a);
		return;
	}
	if (e == EINGABE_BERUEHRT) return;

	/* Drehen und Tippen bewegt, was jetzt zu sehen ist. Ein Druck gilt dem,
	 * was der Mensch gesehen hat. */
	if (eben && (e == EINGABE_DREHEN || e == EINGABE_AUF_SUCHE)) {
		if (a->timer_alarm) return;
		g = &a->gezeigt[0];
		eben = false;
	}
	a->eingabe_da = true;
	seite_t hier = g->seite;
	int fokus = a->fokus_knopf;
	if (eben && !auf_ist_seite(hier)) {
		if (eben_noch(a, g, e, wert)) {
			seite_setzen(a);
			return;
		}
		anderswo = hier != a->seite;
		if (anderswo) a->fokus_knopf = g->fokus;
	}
	switch (hier) {
	case SEITE_WIEGEN:
		if (e == EINGABE_TARA) {
			a->halten = false;
			a->ziel_war_erreicht = false;
			waage_tara(a->waage);
			ton_abspielen(&a->ton, KLANG_TARA);
		} else if (e == EINGABE_ANBIETEN) aktion_ausfuehren(a, AKTION_AN_STYR, 1);
		else if (e == EINGABE_EINSTELLUNGEN) menue_oeffnen(a, SEITE_EINSTELLUNGEN);
		else if (e == EINGABE_WERKZEUGE) menue_oeffnen(a, SEITE_WERKZEUGE);
		else if (e == EINGABE_AUFNEHMEN || (e == EINGABE_ENTDECKEN && auf_da(a))) auf_beginnen(a, NULL);
		else if (e == EINGABE_ENTDECKEN) entdecken_oeffnen(a);
		else if (e == EINGABE_AKTION) aktion_ausfuehren(a, (aktion_t)wert, 1);
		else if (e == EINGABE_KNOPF) {
			int f = a->fokus_knopf;
			a->fokus_knopf = FOKUS_WIEGEN_RUHE;
			if (a->timer.abgelaufen) timer_quittieren(&a->timer);
			else if (f == FOKUS_WIEGEN_ENTDECKEN && auf_da(a)) auf_beginnen(a, NULL);
			else if (f == FOKUS_WIEGEN_ENTDECKEN) entdecken_oeffnen(a);
			else if (f == FOKUS_WIEGEN_TIMER) aktion_ausfuehren(a, AKTION_TIMER, 1);
			else if (f == FOKUS_WIEGEN_STUMM) aktion_ausfuehren(a, AKTION_STUMM, 1);
			else if (f == FOKUS_WIEGEN_EINSTELLUNGEN) menue_oeffnen(a, SEITE_EINSTELLUNGEN);
			else if (f == FOKUS_WIEGEN_LINKS) aktion_ausfuehren(a, a->ziel_frei_g > 0 ? AKTION_ZIEL : AKTION_ZUWIEGEN, 1);
			else if (f == FOKUS_WIEGEN_STYR) aktion_ausfuehren(a, AKTION_AN_STYR, 1);
			else if (f == FOKUS_WIEGEN_WERKZEUGE) menue_oeffnen(a, SEITE_WERKZEUGE);
			else aktion_ausfuehren(a, (aktion_t)a->einst.kuerzel[AUSLOESER_KNOPF_KURZ], 1);
		} else if (e == EINGABE_KNOPF_LANG) aktion_ausfuehren(a, (aktion_t)a->einst.kuerzel[AUSLOESER_KNOPF_LANG], 1);
		else if (e == EINGABE_DREHEN) aktion_ausfuehren(a, (aktion_t)a->einst.kuerzel[AUSLOESER_DREHEN], wert);
		else if (e == EINGABE_DOPPELDIPP) aktion_ausfuehren(a, (aktion_t)a->einst.kuerzel[AUSLOESER_DOPPELDIPP], 1);
		else if (e == EINGABE_WISCHEN_LINKS) aktion_ausfuehren(a, (aktion_t)a->einst.kuerzel[AUSLOESER_WISCHEN_LINKS], 1);
		else if (e == EINGABE_WISCHEN_RECHTS) aktion_ausfuehren(a, (aktion_t)a->einst.kuerzel[AUSLOESER_WISCHEN_RECHTS], 1);
		else if (e == EINGABE_WISCHEN_OBEN) aktion_ausfuehren(a, (aktion_t)a->einst.kuerzel[AUSLOESER_WISCHEN_OBEN], 1);
		else if (e == EINGABE_WISCHEN_UNTEN) aktion_ausfuehren(a, (aktion_t)a->einst.kuerzel[AUSLOESER_WISCHEN_UNTEN], 1);
		break;

	case SEITE_KOCHEN_ZIEL:
		if (e == EINGABE_KNOPF && a->fokus_knopf != FOKUS_KOCHEN_WEITER) {
			int f = a->fokus_knopf;
			a->fokus_knopf = FOKUS_KOCHEN_WEITER;
			if (f == FOKUS_KOCHEN_ZURUECK) melden(a, meldung_zurueck, a->stand.kochen.seite);
			else if (f == FOKUS_KOCHEN_BEENDEN) menue_oeffnen(a, SEITE_KOCHEN_BEENDEN);
			else {
				a->ziel_war_erreicht = false;
				waage_tara(a->waage);
				ton_abspielen(&a->ton, KLANG_TARA);
			}
		} else if (e == EINGABE_KNOPF || e == EINGABE_WEITER) kochen_weiter(a);
		else if (e == EINGABE_KNOPF_LANG || e == EINGABE_TARA) {
			a->ziel_war_erreicht = false;
			waage_tara(a->waage);
			ton_abspielen(&a->ton, KLANG_TARA);
		} else if (e == EINGABE_ZURUECK || e == EINGABE_WISCHEN_RECHTS) melden(a, meldung_zurueck, a->stand.kochen.seite);
		else if (e == EINGABE_KOCHEN_BEENDEN) menue_oeffnen(a, SEITE_KOCHEN_BEENDEN);
		else if (e == EINGABE_WERKZEUGE || e == EINGABE_WISCHEN_OBEN) menue_oeffnen(a, SEITE_WERKZEUGE);
		else if (e == EINGABE_DREHEN && a->stand.kochen.anzahl_wiegen > 0) {
			/* Reihum: die Zutaten (Fokus Weiter), Zurück, Beenden, Zahl. */
			int n = a->stand.kochen.anzahl_wiegen;
			int m = n + FOKUS_KOCHEN_ZAHL;
			int p = a->fokus_knopf == FOKUS_KOCHEN_WEITER ? a->zutat : n - 1 + a->fokus_knopf;
			p = ((p + wert) % m + m) % m;
			if (p < n) {
				a->fokus_knopf = FOKUS_KOCHEN_WEITER;
				if (p != a->zutat) zutat_waehlen(a, p);
			} else {
				a->fokus_knopf = p - n + 1;
			}
		}
		break;

	case SEITE_KOCHEN_TEXT:
		if (e == EINGABE_WEITER) kochen_weiter(a);
		else if (e == EINGABE_ZURUECK || e == EINGABE_WISCHEN_RECHTS) melden(a, meldung_zurueck, a->stand.kochen.seite);
		else if (e == EINGABE_KOCHEN_BEENDEN) menue_oeffnen(a, SEITE_KOCHEN_BEENDEN);
		else if (e == EINGABE_KNOPF) {
			int f = a->fokus_knopf;
			a->fokus_knopf = FOKUS_KOCHEN_WEITER;
			if (f == FOKUS_KOCHEN_ZURUECK) melden(a, meldung_zurueck, a->stand.kochen.seite);
			else if (f == FOKUS_KOCHEN_BEENDEN) menue_oeffnen(a, SEITE_KOCHEN_BEENDEN);
			else kochen_weiter(a);
		} else if (e == EINGABE_DREHEN) a->fokus_knopf = ((a->fokus_knopf + wert) % 3 + 3) % 3;
		else if (e == EINGABE_WERKZEUGE || e == EINGABE_WISCHEN_OBEN) menue_oeffnen(a, SEITE_WERKZEUGE);
		else if (e == EINGABE_TARA) waage_tara(a->waage);
		break;

	case SEITE_VORRAT:
		if (e == EINGABE_DREHEN) a->fokus_knopf = ((a->fokus_knopf + wert) % 2 + 2) % 2;
		else if (e == EINGABE_KNOPF && a->fokus_knopf == FOKUS_VORRAT_ZAHL) {
			a->fokus_knopf = FOKUS_VORRAT_UEBERNEHMEN;
			waage_tara(a->waage);
			ton_abspielen(&a->ton, KLANG_TARA);
		} else if (e == EINGABE_KNOPF || e == EINGABE_WEITER) {
			kopieren(a->vorrat_auftrag, sizeof(a->vorrat_auftrag), a->stand.vorrat.auftrag);
			if (a->waage->stabil) angebot_senden(a, a->vorrat_auftrag);
			else a->angebot_wartet = true;
		} else if (e == EINGABE_TARA) {
			waage_tara(a->waage);
			ton_abspielen(&a->ton, KLANG_TARA);
		}
		break;

	case SEITE_EINSTELLUNGEN:
		if (a->platten_lernen) {
			if (e == EINGABE_DREHEN) a->fokus_knopf = ((a->fokus_knopf + wert) % 2 + 2) % 2;
			else if (e == EINGABE_WEITER || (e == EINGABE_KNOPF && a->fokus_knopf == FOKUS_PLATTEN_LERNEN))
				platten_lernen(a);
			else if (e == EINGABE_KNOPF || e == EINGABE_SCHLIESSEN || e == EINGABE_KNOPF_LANG) {
				a->platten_lernen = false;
				a->fokus_knopf = 0;
			}
			break;
		}
		if (e == EINGABE_DREHEN) {
			if (a->wert_aendern) wert_aendern(a, a->auswahl, wert);
			else {
				/* eine Stelle hinter der letzten Zeile: "Fertig" */
				int z = a->auswahl + wert;
				int n = zeilen_einstellungen(a);
				a->auswahl = z < 0 ? 0 : z > n ? n : z;
			}
		} else if (e == EINGABE_WISCHEN_OBEN || e == EINGABE_WISCHEN_UNTEN) {
			/* Blättern mit dem Finger, drei Zeilen je Wischen */
			int z = a->auswahl + (e == EINGABE_WISCHEN_OBEN ? 3 : -3);
			int n = zeilen_einstellungen(a);
			if (!a->wert_aendern) a->auswahl = z < 0 ? 0 : z >= n ? n - 1 : z;
		} else if (e == EINGABE_KNOPF) einstellungen_zeile(a, a->auswahl);
		else if (e == EINGABE_TRAEGER_LERNEN) {
			if (waage_traeger_lernen(a->waage)) befehl(a, BEFEHL_SICHERN_ABGLEICH);
			else ton_abspielen(&a->ton, KLANG_FEHLER);
		} else if (e == EINGABE_PLATTE_LERNEN) {
			platte_ergebnis_t r = waage_platte_lernen(a->waage);
			if (r == PLATTE_NEU || r == PLATTE_ERNEUERT || r == PLATTE_ERSETZT) befehl(a, BEFEHL_SICHERN_ABGLEICH);
			else ton_abspielen(&a->ton, KLANG_FEHLER);
		} else if (e == EINGABE_KNOPF_LANG) {
			if (a->wert_aendern) a->wert_aendern = false;
			else a->menue = SEITE_WIEGEN;
		} else if (e == EINGABE_ZEILE) {
			a->wert_aendern = false;
			einstellungen_zeile(a, wert);
		} else if ((e == EINGABE_MINUS || e == EINGABE_PLUS) && wert >= 0 && wert < zeilen_einstellungen(a)) {
			a->auswahl = wert;
			wert_aendern(a, wert, e == EINGABE_PLUS ? 1 : -1);
		} else if (e == EINGABE_WERT_SCHRITT) {
			wert_aendern(a, a->auswahl, wert);
		} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_WEITER) {
			if (a->wert_aendern && e == EINGABE_WEITER) a->wert_aendern = false;
			else if (a->wert_aendern && e == EINGABE_SCHLIESSEN) a->wert_aendern = false;
			else a->menue = SEITE_WIEGEN;
		}
		break;

	case SEITE_WLAN:
		/* die Netze, dahinter "Abbrechen" und "Neu suchen" */
		if (e == EINGABE_DREHEN) {
			int z = a->auswahl + wert;
			a->auswahl = z < 0 ? 0 : z > a->anzahl_netze + 1 ? a->anzahl_netze + 1 : z;
		} else if ((e == EINGABE_KNOPF || e == EINGABE_ZEILE)) wlan_druck(a, &a->gezeigt[0], e == EINGABE_ZEILE ? wert : a->auswahl);
		else if (e == EINGABE_NEU_SUCHEN) menue_oeffnen(a, SEITE_WLAN);
		else if (e == EINGABE_SCHLIESSEN) menue_schliessen(a);
		break;

	case SEITE_KENNWORT:
		if (e == EINGABE_DREHEN) {
			a->auswahl += wert;
		} else if (e == EINGABE_KNOPF) a->fokus_knopf++;
		else if (e == EINGABE_TEXT && text) {
			kopieren(a->kennwort, sizeof(a->kennwort), text);
			a->menue = SEITE_VERBINDEN;
			a->beschaeftigt = true;
			a->fehler[0] = '\0';
			befehl(a, BEFEHL_WLAN_VERBINDEN);
		} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_KNOPF_LANG) menue_schliessen(a);
		break;

	case SEITE_VERBINDEN:
		if (e == EINGABE_SCHLIESSEN || e == EINGABE_KNOPF || e == EINGABE_KNOPF_LANG) menue_schliessen(a);
		break;

	case SEITE_ADRESSE:
		if (e == EINGABE_DREHEN) {
			a->auswahl += wert;
		} else if (e == EINGABE_KNOPF) a->fokus_knopf++;
		else if (e == EINGABE_TEXT && text) {
			adresse_t ad;
			if (a->beschaeftigt) {
				/* Die Prüfung läuft noch. */
			} else if (adresse_lesen(text, &ad)) {
				kopieren(a->adresse, sizeof(a->adresse), text);
				zertifikat_vergessen(a);
				if (ad.tls) {
					a->beschaeftigt = true;
					a->fehler[0] = '\0';
					befehl(a, BEFEHL_ZERTIFIKAT_PRUEFEN);
				} else {
					menue_oeffnen(a, SEITE_KOPPELCODE);
				}
			} else {
				kopieren(a->fehler, sizeof(a->fehler), "Beginnt mit http:// oder https://");
			}
		} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_KNOPF_LANG) menue_schliessen(a);
		break;

	case SEITE_KOPPELCODE:
		if (e == EINGABE_DREHEN) {
			a->auswahl += wert;
		} else if (e == EINGABE_KNOPF) a->fokus_knopf++;
		else if (e == EINGABE_TEXT && text && !a->beschaeftigt) {
			if (koppelcode_normalisieren(text, a->code)) {
				a->beschaeftigt = true;
				a->fehler[0] = '\0';
				befehl(a, BEFEHL_KOPPELN);
			} else {
				kopieren(a->fehler, sizeof(a->fehler), "Der Code hat zehn Zeichen");
			}
		} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_KNOPF_LANG) menue_schliessen(a);
		break;

	case SEITE_ZERTIFIKAT:
		if (e == EINGABE_DREHEN) a->fokus_knopf = wert < 0 ? 1 : 0;
		else if (e == EINGABE_WEITER || (e == EINGABE_KNOPF && a->fokus_knopf == 0)) {
			a->ca_bestaetigt = true;
			befehl(a, BEFEHL_ZERTIFIKAT_ANNEHMEN);
			menue_oeffnen(a, SEITE_KOPPELCODE);
		} else if (e == EINGABE_SCHLIESSEN || (e == EINGABE_KNOPF && a->fokus_knopf == 1)) {
			zertifikat_vergessen(a);
			menue_oeffnen(a, SEITE_ADRESSE);
		}
		break;

	case SEITE_ZERTIFIKAT_FEHLER:
		if (e == EINGABE_DREHEN) a->fokus_knopf = wert < 0 ? 1 : 0;
		else if (e == EINGABE_WEITER || (e == EINGABE_KNOPF && a->fokus_knopf == 0)) menue_oeffnen(a, SEITE_ADRESSE);
		else if (e == EINGABE_SCHLIESSEN || (e == EINGABE_KNOPF && a->fokus_knopf == 1)) a->menue = SEITE_WIEGEN;
		break;

	case SEITE_GEKOPPELT:
	case SEITE_ABGLEICH_FERTIG:
		if (e == EINGABE_KNOPF || e == EINGABE_WEITER || e == EINGABE_SCHLIESSEN) a->menue = SEITE_WIEGEN;
		break;

	case SEITE_ABGLEICH_LEER:
		/* Weiter oder Abbrechen */
		if (e == EINGABE_DREHEN) a->fokus_knopf = wert < 0 ? 1 : 0;
		else if (e == EINGABE_SCHLIESSEN || e == EINGABE_KNOPF_LANG || (e == EINGABE_KNOPF && a->fokus_knopf == 1))
			menue_schliessen(a);
		else if (e == EINGABE_KNOPF || e == EINGABE_WEITER) {
			abgleich_ergebnis_t r = waage_abgleich_null(a->waage);
			if (r == ABGLEICH_OK) menue_oeffnen(a, SEITE_ABGLEICH_GEWICHT);
			else abgleich_fehler(a, r);
		}
		break;

	case SEITE_ABGLEICH_GEWICHT: {
		int n;
		switch (wert_eingabe(a, e, wert, true, false, &n)) {
		case WERT_AENDERN: abgleich_aendern(a, n); break;
		case WERT_SETZEN: {
			abgleich_t neu;
			abgleich_ergebnis_t r = waage_abgleich_gewicht(a->waage, (float)a->abgleich_g, &neu);
			if (r == ABGLEICH_OK) {
				befehl(a, BEFEHL_SICHERN_ABGLEICH);
				menue_oeffnen(a, SEITE_ABGLEICH_FERTIG);
			} else abgleich_fehler(a, r);
			break;
		}
		case WERT_ABBRECHEN: menue_schliessen(a); break;
		default: break;
		}
		break;
	}

	case SEITE_WERKZEUGE: {
		/* Acht Werkzeuge, Aufnehmen, beim Kochen die Skalierung, dahinter
		 * "Fertig". */
		int anzahl = kochen_gezeigt(a) ? WERKZEUG_SKALIEREN + 1 : WERKZEUG_AUFNEHMEN + 1;
		if (e == EINGABE_DREHEN) {
			int z = a->auswahl + wert;
			a->auswahl = z < 0 ? 0 : z > anzahl ? anzahl : z;
		} else if (e == EINGABE_KNOPF && a->auswahl >= anzahl) {
			a->menue = SEITE_WIEGEN;
		} else if (e == EINGABE_KNOPF || e == EINGABE_ZEILE) {
			int idx = e == EINGABE_ZEILE ? wert : a->auswahl;
			if (idx < 0 || idx >= anzahl) break;
			a->auswahl = idx;
			if (idx == 0) {
				aktion_ausfuehren(a, AKTION_EINHEIT, 1);
			} else if (idx == 1) menue_oeffnen(a, SEITE_ZIEL_STELLEN);
			else if (idx == 2) menue_oeffnen(a, SEITE_ZUWIEGEN);
			else if (idx == 3) menue_oeffnen(a, SEITE_TIMER);
			else if (idx == 4) menue_oeffnen(a, SEITE_BAECKER);
			else if (idx == 5) menue_oeffnen(a, SEITE_STUECK);
			else if (idx == 6) {
				aktion_ausfuehren(a, AKTION_HALTEN, 1);
				a->menue = SEITE_WIEGEN;
			} else if (idx == 7) menue_oeffnen(a, SEITE_EINSTELLUNGEN);
			else if (idx == WERKZEUG_AUFNEHMEN) auf_beginnen(a, NULL);
			else if (idx == WERKZEUG_SKALIEREN && kochen_gezeigt(a)) {
				static const int SKALEN[] = {50, 75, 100, 125, 150, 175, 200};
				int k = 2;
				for (int i = 0; i < 7; i++)
					if (SKALEN[i] == a->koch_skalierung) k = i;
				a->koch_skalierung = SKALEN[(k + 1) % 7];
			}
		} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_WISCHEN_UNTEN || e == EINGABE_KNOPF_LANG) {
			a->menue = SEITE_WIEGEN;
		}
		break;
	}

	case SEITE_ZIEL_STELLEN: {
		int n;
		switch (wert_eingabe(a, e, wert, true, a->ziel_frei_g > 0, &n)) {
		case WERT_AENDERN: a->ziel_entwurf_g = gramm_schritt(a->ziel_entwurf_g, n, 10, 5000); break;
		case WERT_SCHRITT: {
			int32_t neu = a->ziel_entwurf_g + wert;
			a->ziel_entwurf_g = neu < 10 ? 10 : neu > 5000 ? 5000 : neu;
			break;
		}
		case WERT_SETZEN:
			a->ziel_frei_g = a->ziel_entwurf_g;
			a->ziel_war_erreicht = false;
			a->stueck.aktiv = false;
			a->menue = SEITE_WIEGEN;
			break;
		case WERT_AUS:
			a->ziel_frei_g = 0;
			a->menue = SEITE_WIEGEN;
			break;
		case WERT_ABBRECHEN: a->menue = SEITE_WIEGEN; break;
		default: break;
		}
		break;
	}

	case SEITE_ZUWIEGEN:
		if (e == EINGABE_DREHEN) {
			/* Merken, Leeren (nur mit Posten), Wiegen */
			int f = a->fokus_knopf + wert;
			if (f == 1 && a->zuwiegen.anzahl == 0) f += wert > 0 ? 1 : -1;
			a->fokus_knopf = f < 0 ? 0 : f > 2 ? 2 : f;
		} else if (e == EINGABE_WEITER || (e == EINGABE_KNOPF && a->fokus_knopf == 0)) {
			if (a->waage->gramm > 0 && zuwiegen_hinzufuegen(&a->zuwiegen, a->waage->gramm)) {
				a->halten = false;
				waage_tara(a->waage);
				ton_abspielen(&a->ton, KLANG_TARA);
			} else if (a->zuwiegen.anzahl > 0) {
				a->menue = SEITE_WIEGEN;
			}
		} else if (e == EINGABE_ZURUECKSETZEN || (e == EINGABE_KNOPF && a->fokus_knopf == 1)) {
			if (e == EINGABE_ZURUECKSETZEN && wert == 1) {
				zuwiegen_rueckgaengig(&a->zuwiegen);
			} else {
				zuwiegen_beenden(&a->zuwiegen);
				a->menue = SEITE_WIEGEN;
			}
		} else if (e == EINGABE_SCHLIESSEN || (e == EINGABE_KNOPF && a->fokus_knopf == 2)) {
			if (a->zuwiegen.anzahl == 0) zuwiegen_beenden(&a->zuwiegen);
			a->menue = SEITE_WIEGEN;
		}
		break;

	case SEITE_TIMER: {
		int n;
		if (e == EINGABE_WISCHEN_OBEN) {
			a->menue = SEITE_WIEGEN;
			break;
		}
		switch (wert_eingabe(a, e, wert, !a->timer.laeuft, a->timer.aktiv, &n)) {
		case WERT_AENDERN: timer_aendern(&a->timer, n); break;
		case WERT_SCHRITT:
			if (wert > 0) timer_stellen(&a->timer, wert);
			break;
		case WERT_SETZEN: timer_start_pause(&a->timer, a->jetzt_ms); break;
		case WERT_AUS:
			timer_loeschen(&a->timer);
			a->fokus_knopf = FOKUS_WERT_ZAHL;
			break;
		case WERT_ABBRECHEN: a->menue = SEITE_WIEGEN; break;
		default: break;
		}
		break;
	}

	case SEITE_STUECK: {
		int n;
		if (e == EINGABE_ZEILE) {
			if (wert >= 0 && wert < 4) a->stueck_ref_idx = wert;
			a->fehler[0] = '\0';
			break;
		}
		switch (wert_eingabe(a, e, wert, true, a->stueck.aktiv, &n)) {
		case WERT_AENDERN: {
			int idx = a->stueck_ref_idx + n;
			a->stueck_ref_idx = idx < 0 ? 0 : idx > 3 ? 3 : idx;
			a->fehler[0] = '\0';
			break;
		}
		case WERT_SETZEN:
			if (stueck_einmessen(&a->stueck, STUECK_REFERENZEN[a->stueck_ref_idx], a->waage->netto_g)) {
				a->ziel_frei_g = 0;
				baecker_beenden(&a->baecker);
				a->halten = false;
				a->menue = SEITE_WIEGEN;
			} else {
				kopieren(a->fehler, sizeof(a->fehler), "Erst die St\xC3\xBC" "cke auflegen");
			}
			break;
		case WERT_AUS:
			stueck_beenden(&a->stueck);
			a->menue = SEITE_WIEGEN;
			break;
		case WERT_ABBRECHEN: a->menue = SEITE_WIEGEN; break;
		default: break;
		}
		break;
	}

	case SEITE_BAECKER: {
		int n;
		switch (wert_eingabe(a, e, wert, true, a->baecker.aktiv, &n)) {
		case WERT_AENDERN:
			a->baecker_entwurf_g = gramm_schritt(a->baecker_entwurf_g, n, BAECKER_MIN_G, BAECKER_MAX_G);
			break;
		case WERT_SCHRITT:
			if (wert == 0 && a->waage->gramm >= BAECKER_MIN_G) {
				a->baecker_entwurf_g = a->waage->gramm;
			} else if (wert != 0) {
				int32_t neu = a->baecker_entwurf_g + wert;
				a->baecker_entwurf_g = neu < BAECKER_MIN_G ? BAECKER_MIN_G : neu > BAECKER_MAX_G ? BAECKER_MAX_G : neu;
			}
			break;
		case WERT_SETZEN:
			if (baecker_setzen(&a->baecker, a->baecker_entwurf_g)) {
				stueck_beenden(&a->stueck);
				a->menue = SEITE_WIEGEN;
			}
			break;
		case WERT_AUS:
			baecker_beenden(&a->baecker);
			a->menue = SEITE_WIEGEN;
			break;
		case WERT_ABBRECHEN: a->menue = SEITE_WIEGEN; break;
		default: break;
		}
		break;
	}

	case SEITE_KUERZEL:
		if (e == EINGABE_DREHEN) {
			if (a->wert_aendern) {
				a->einst.kuerzel[a->auswahl] = (uint8_t)kuerzel_naechste_aktion(
					(ausloeser_t)a->auswahl, (aktion_t)a->einst.kuerzel[a->auswahl], wert);
				a->einst.kuerzel_gesetzt = 1;
				befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
			} else {
				/* hinter den Auslösern: "Standard", dann "Fertig" */
				int z = a->auswahl + wert;
				a->auswahl = z < 0 ? 0 : z > AUSLOESER_ANZAHL + 1 ? AUSLOESER_ANZAHL + 1 : z;
			}
		} else if (e == EINGABE_KNOPF && a->auswahl == AUSLOESER_ANZAHL) {
			kuerzel_standard(a->einst.kuerzel);
			a->einst.kuerzel_gesetzt = 1;
			befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
		} else if (e == EINGABE_KNOPF && a->auswahl > AUSLOESER_ANZAHL) {
			menue_schliessen(a);
		} else if (e == EINGABE_KNOPF) {
			a->wert_aendern = !a->wert_aendern;
		} else if (e == EINGABE_ZEILE && wert >= 0 && wert < AUSLOESER_ANZAHL) {
			a->auswahl = wert;
			a->wert_aendern = true;
		} else if ((e == EINGABE_PLUS || e == EINGABE_MINUS) && wert >= 0 && wert < AUSLOESER_ANZAHL) {
			a->auswahl = wert;
			a->einst.kuerzel[wert] = (uint8_t)kuerzel_naechste_aktion(
				(ausloeser_t)wert, (aktion_t)a->einst.kuerzel[wert], e == EINGABE_PLUS ? 1 : -1);
			a->einst.kuerzel_gesetzt = 1;
			befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
		} else if (e == EINGABE_WERT_SCHRITT) {
			/* Hinter den Auslösern stehen "Standard" und "Fertig". */
			if (wert >= 0 && wert < AKTION_ANZAHL && a->auswahl >= 0 && a->auswahl < AUSLOESER_ANZAHL) {
				a->einst.kuerzel[a->auswahl] = (uint8_t)wert;
				kuerzel_pruefen(a->einst.kuerzel);
				a->einst.kuerzel_gesetzt = 1;
				befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
				a->wert_aendern = false;
			}
		} else if (e == EINGABE_ZURUECKSETZEN) {
			kuerzel_standard(a->einst.kuerzel);
			a->einst.kuerzel_gesetzt = 1;
			a->wert_aendern = false;
			befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
		} else if (e == EINGABE_WEITER && a->wert_aendern) {
			a->wert_aendern = false;
		} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_KNOPF_LANG) {
			if (a->wert_aendern) a->wert_aendern = false;
			else menue_schliessen(a);
		}
		break;

	case SEITE_ENTDECKEN_LISTE:
		if (e == EINGABE_SCHLIESSEN || e == EINGABE_WIEGEN || e == EINGABE_KNOPF_LANG) {
			a->menue = SEITE_WIEGEN;
		} else if (e == EINGABE_DREHEN) {
			/* Hinter dem letzten Rezept: "Wiegen". Ohne Rezepte nur das. */
			bool ende = a->entdecken.anzahl == 0 || (a->entdecken_auswahl >= a->entdecken.anzahl - 1 &&
			                                          a->entdecken.anzahl >= a->entdecken.gesamt);
			if (a->fokus_knopf == FOKUS_ENTDECKEN_WIEGEN) {
				if (wert < 0) a->fokus_knopf = FOKUS_ENTDECKEN_BLAETTERN;
			} else if (wert > 0 && ende) {
				a->fokus_knopf = FOKUS_ENTDECKEN_WIEGEN;
			} else {
				entdecken_blaettern(a, wert);
			}
		} else if (e == EINGABE_KNOPF && (a->fokus_knopf == FOKUS_ENTDECKEN_WIEGEN ||
		                                  (a->entdecken.anzahl == 0 && a->gekoppelt && !a->post->nicht_gekoppelt &&
		                                   (a->entdecken.laden_laeuft || a->entdecken.geladen)))) {
			/* "Wiegen" hat den Fokus, oder es gibt nichts außer "Wiegen"
			 * (Rezepte laden, keine Rezepte). */
			a->menue = SEITE_WIEGEN;
		} else if (e == EINGABE_WISCHEN_LINKS || e == EINGABE_PLUS) {
			entdecken_blaettern(a, 1);
		} else if (e == EINGABE_WISCHEN_RECHTS || e == EINGABE_MINUS) {
			entdecken_blaettern(a, -1);
		} else if (e == EINGABE_NEU_SUCHEN) {
			if (verbunden_mit_styr(a)) entdecken_liste_laden(a, 0);
		} else if (e == EINGABE_KNOPF || e == EINGABE_WEITER) {
			if (!a->gekoppelt || a->post->nicht_gekoppelt) {
				menue_oeffnen(a, SEITE_WLAN);
			} else if (a->entdecken_auswahl >= 0 && a->entdecken_auswahl < a->entdecken.anzahl) {
				entdecken_rezept_oeffnen(a, a->entdecken.eintraege[a->entdecken_auswahl].id);
			} else if (verbunden_mit_styr(a) && !a->entdecken.laden_laeuft) {
				entdecken_liste_laden(a, 0);
			}
		}
		break;

	case SEITE_ENTDECKEN_REZEPT: {
		bool hat_schritte = a->entdecken_rezept.geladen && a->entdecken_rezept.anzahl_schritte > 0;
		bool kann_kochen = a->entdecken_rezept.geladen && verbunden_mit_styr(a);
		int seite_zutaten = REZEPT_ZUTATEN;
		bool zutaten_blaettern = a->entdecken_rezept.geladen && a->entdecken_rezept.anzahl_zutaten > seite_zutaten;
		if (e == EINGABE_WIEGEN || e == EINGABE_KNOPF_LANG) {
			a->menue = SEITE_WIEGEN;
		} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_ZURUECK) {
			menue_oeffnen(a, SEITE_ENTDECKEN_LISTE);
			entdecken_bild_anfordern(a);
		} else if (e == EINGABE_DREHEN && a->fokus_knopf == FOKUS_REZEPT_ZUTATEN) {
			/* Die Zutaten blättern; vor der ersten Seite zurück auf "Liste". */
			if (wert > 0 && a->entdecken_zutat_ab + seite_zutaten < a->entdecken_rezept.anzahl_zutaten)
				a->entdecken_zutat_ab += seite_zutaten;
			else if (wert < 0 && a->entdecken_zutat_ab > 0)
				a->entdecken_zutat_ab = a->entdecken_zutat_ab >= seite_zutaten ? a->entdecken_zutat_ab - seite_zutaten : 0;
			else if (wert < 0)
				a->fokus_knopf = FOKUS_REZEPT_LISTE;
		} else if (e == EINGABE_DREHEN) {
			int max = zutaten_blaettern ? FOKUS_REZEPT_ZUTATEN : FOKUS_REZEPT_LISTE;
			int f = a->fokus_knopf + wert, dir = wert > 0 ? 1 : -1;
			if (f == FOKUS_REZEPT_AUFNEHMEN && !(hat_schritte && kann_kochen)) f += dir;
			if (f == FOKUS_REZEPT_SCHRITTE && !hat_schritte) f += dir;
			if (f == FOKUS_REZEPT_AUFNEHMEN && !(hat_schritte && kann_kochen)) f += dir;
			a->fokus_knopf = f < 0 ? 0 : f > max ? max : f;
		} else if (e == EINGABE_WISCHEN_OBEN || e == EINGABE_PLUS) {
			if (a->entdecken_rezept.geladen && a->entdecken_zutat_ab + seite_zutaten < a->entdecken_rezept.anzahl_zutaten)
				a->entdecken_zutat_ab += seite_zutaten;
		} else if (e == EINGABE_WISCHEN_UNTEN || e == EINGABE_MINUS) {
			a->entdecken_zutat_ab = a->entdecken_zutat_ab >= seite_zutaten ? a->entdecken_zutat_ab - seite_zutaten : 0;
		} else if (e == EINGABE_KOCHEN_STARTEN) {
			entdecken_kochen_starten(a);
		} else if (e == EINGABE_AUFNEHMEN) {
			if (hat_schritte) auf_beginnen(a, a->entdecken_rezept.id);
		} else if (e == EINGABE_WEITER) {
			if (hat_schritte) {
				menue_oeffnen(a, SEITE_ENTDECKEN_SCHRITT);
				a->entdecken_schritt = 0;
				entdecken_bild_anfordern(a);
			} else if (a->entdecken_rezept_fehler && verbunden_mit_styr(a)) {
				a->entdecken_rezept_fehler = false;
				a->entdecken_rezept_laedt = true;
				befehl(a, BEFEHL_REZEPT_LADEN);
			}
		} else if (e == EINGABE_KNOPF) {
			if (a->entdecken_rezept_fehler) {
				if (verbunden_mit_styr(a)) {
					a->entdecken_rezept_fehler = false;
					a->entdecken_rezept_laedt = true;
					befehl(a, BEFEHL_REZEPT_LADEN);
				} else {
					menue_oeffnen(a, SEITE_ENTDECKEN_LISTE);
				}
			} else if (a->fokus_knopf == FOKUS_REZEPT_ZUTATEN) {
				a->fokus_knopf = FOKUS_REZEPT_KOCHEN;
			} else if (a->fokus_knopf == FOKUS_REZEPT_KOCHEN && kann_kochen) {
				entdecken_kochen_starten(a);
			} else if (a->fokus_knopf == FOKUS_REZEPT_AUFNEHMEN && hat_schritte) {
				auf_beginnen(a, a->entdecken_rezept.id);
			} else if ((a->fokus_knopf == FOKUS_REZEPT_SCHRITTE ||
			            (a->fokus_knopf == FOKUS_REZEPT_KOCHEN && !kann_kochen)) && hat_schritte) {
				menue_oeffnen(a, SEITE_ENTDECKEN_SCHRITT);
				a->entdecken_schritt = 0;
				entdecken_bild_anfordern(a);
			} else {
				menue_oeffnen(a, SEITE_ENTDECKEN_LISTE);
				entdecken_bild_anfordern(a);
			}
		}
		break;
	}

	case SEITE_ENTDECKEN_SCHRITT: {
		int anzahl = a->entdecken_rezept.geladen ? a->entdecken_rezept.anzahl_schritte : 0;
		if (e == EINGABE_WIEGEN || e == EINGABE_KNOPF_LANG) {
			a->menue = SEITE_WIEGEN;
		} else if (e == EINGABE_SCHLIESSEN) {
			menue_oeffnen(a, SEITE_ENTDECKEN_REZEPT);
			entdecken_bild_anfordern(a);
		} else if (e == EINGABE_KOCHEN_STARTEN) {
			entdecken_kochen_starten(a);
		} else if (e == EINGABE_DREHEN && a->fokus_knopf != FOKUS_SCHRITT_BLAETTERN) {
			/* hinter dem letzten Schritt: Kochen, dann zurück zum Rezept */
			int f = a->fokus_knopf + wert;
			a->fokus_knopf = f < FOKUS_SCHRITT_BLAETTERN ? FOKUS_SCHRITT_BLAETTERN
			                 : f > FOKUS_SCHRITT_REZEPT    ? FOKUS_SCHRITT_REZEPT
			                                               : f;
		} else if (e == EINGABE_DREHEN && anzahl > 0) {
			int neu = a->entdecken_schritt + wert;
			if (neu < 0) neu = 0;
			if (neu >= anzahl) {
				neu = anzahl - 1;
				a->fokus_knopf = FOKUS_SCHRITT_KOCHEN;
			}
			a->entdecken_schritt = neu;
			entdecken_bild_anfordern(a);
		} else if (e == EINGABE_KNOPF && a->fokus_knopf == FOKUS_SCHRITT_REZEPT) {
			menue_oeffnen(a, SEITE_ENTDECKEN_REZEPT);
			entdecken_bild_anfordern(a);
		} else if (e == EINGABE_KNOPF && a->fokus_knopf == FOKUS_SCHRITT_KOCHEN) {
			if (verbunden_mit_styr(a)) entdecken_kochen_starten(a);
		} else if (e == EINGABE_WISCHEN_LINKS || e == EINGABE_WEITER || e == EINGABE_PLUS) {
			if (a->entdecken_schritt + 1 < anzahl) {
				a->entdecken_schritt++;
				entdecken_bild_anfordern(a);
			}
		} else if (e == EINGABE_WISCHEN_RECHTS || e == EINGABE_ZURUECK || e == EINGABE_MINUS) {
			if (a->entdecken_schritt > 0) {
				a->entdecken_schritt--;
				entdecken_bild_anfordern(a);
			} else {
				menue_oeffnen(a, SEITE_ENTDECKEN_REZEPT);
				entdecken_bild_anfordern(a);
			}
		} else if (e == EINGABE_KNOPF) {
			if (a->entdecken_schritt + 1 < anzahl) {
				a->entdecken_schritt++;
				entdecken_bild_anfordern(a);
			} else if (verbunden_mit_styr(a)) {
				entdecken_kochen_starten(a);
			} else {
				menue_oeffnen(a, SEITE_ENTDECKEN_REZEPT);
				entdecken_bild_anfordern(a);
			}
		}
		break;
	}

	case SEITE_KOCHEN_BEENDEN:
		if (e == EINGABE_DREHEN) a->fokus_knopf = wert > 0 ? 1 : 0;
		else if (e == EINGABE_WEITER || (e == EINGABE_KNOPF && a->fokus_knopf == 1)) {
			kochen_beenden_ausfuehren(a);
		} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_ZURUECK || (e == EINGABE_KNOPF && a->fokus_knopf == 0)) {
			a->menue = SEITE_WIEGEN;
		}
		break;

	case SEITE_TON:
		if (e == EINGABE_DREHEN) {
			if (a->wert_aendern && a->auswahl == 0) {
				int v = (int)a->einst.lautstaerke + 10 * wert;
				if (v < 0) v = 0;
				if (v > 100) v = 100;
				a->einst.lautstaerke = (uint8_t)v;
				a->einst.ton_gesetzt = 1;
				if (v > 0 && a->einst.ton_stumm) a->einst.ton_stumm = 0;
				ton_anwenden(a);
				if (v > 0) ton_abspielen(&a->ton, KLANG_PROBE);
				befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
			} else {
				/* Zeile 4 ist "Fertig" */
				int z = a->auswahl + wert;
				a->auswahl = z < 0 ? 0 : z > 4 ? 4 : z;
			}
		} else if (e == EINGABE_WERT_SCHRITT) {
			int v = (int)a->einst.lautstaerke + 10 * wert;
			if (v < 0) v = 0;
			if (v > 100) v = 100;
			a->einst.lautstaerke = (uint8_t)v;
			a->einst.ton_gesetzt = 1;
			if (v > 0 && a->einst.ton_stumm) a->einst.ton_stumm = 0;
			ton_anwenden(a);
			if (v > 0) ton_abspielen(&a->ton, KLANG_PROBE);
			befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
		} else if (e == EINGABE_PLUS || e == EINGABE_MINUS) {
			if (wert == 0) {
				int v = (int)a->einst.lautstaerke + (e == EINGABE_PLUS ? 10 : -10);
				if (v < 0) v = 0;
				if (v > 100) v = 100;
				a->einst.lautstaerke = (uint8_t)v;
				a->einst.ton_gesetzt = 1;
				if (v > 0 && a->einst.ton_stumm) a->einst.ton_stumm = 0;
				ton_anwenden(a);
				if (v > 0) ton_abspielen(&a->ton, KLANG_PROBE);
				befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
			}
		} else if (e == EINGABE_KNOPF && a->auswahl == 4) {
			menue_schliessen(a);
		} else if (e == EINGABE_KNOPF || e == EINGABE_ZEILE) {
			int z = (e == EINGABE_ZEILE) ? wert : a->auswahl;
			if (z >= 0 && z < 4) {
				a->auswahl = z;
				if (z == 0) {
					a->wert_aendern = !a->wert_aendern;
				} else if (z == 1) {
					a->einst.ton_rueckmeldung = a->einst.ton_rueckmeldung ? 0 : 1;
					a->einst.ton_gesetzt = 1;
					ton_anwenden(a);
					befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
				} else if (z == 2) {
					a->einst.ton_timer = a->einst.ton_timer ? 0 : 1;
					a->einst.ton_gesetzt = 1;
					ton_anwenden(a);
					befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
				} else if (z == 3) {
					a->einst.ton_stumm = a->einst.ton_stumm ? 0 : 1;
					a->einst.ton_gesetzt = 1;
					ton_anwenden(a);
					befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
				}
			}
		} else if (e == EINGABE_WEITER && a->wert_aendern) {
			a->wert_aendern = false;
		} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_KNOPF_LANG) {
			if (a->wert_aendern) a->wert_aendern = false;
			else menue_schliessen(a);
		}
		break;

	case SEITE_TIMER_ALARM:
		timer_alarm_quittieren(a);
		break;

	case SEITE_AUFNAHME_BEREIT:
	case SEITE_AUFNAHME_WAS:
	case SEITE_AUFNAHME_NAMEN:
	case SEITE_AUFNAHME_EINGEBEN:
	case SEITE_AUFNAHME_VERB:
	case SEITE_AUFNAHME_UHR:
	case SEITE_AUFNAHME_ZUTAT:
	case SEITE_AUFNAHME_ZEIT:
	case SEITE_AUFNAHME_LISTE:
	case SEITE_AUFNAHME_DURCHSEHEN:
	case SEITE_AUFNAHME_VERGLICHEN:
	case SEITE_AUFNAHME_MENUE:
	case SEITE_AUFNAHME_FRAGE: auf_eingabe(a, g, eben, e, wert, text); break;

	case SEITE_ZU_SCHWER:
	case SEITE_AKTUALISIEREN:
	case SEITE_LADEN:
	case SEITE_AKKU_LEER:
	case SEITE_ANZAHL: break;
	}
	if (anderswo && bestimmen(a) == a->seite) a->fokus_knopf = fokus;
	seite_setzen(a);
}

/* --- Netz ------------------------------------------------------------ */

/* Dieselbe Kochseite mit anderen Zutaten (am Telefon berichtigt): Auswahl
 * und Häkchen folgen der Id. false: Die gewählte gibt es nicht mehr. */
static bool zutaten_folgen(ablauf_t *a, const stand_kochen_t *neu)
{
	const stand_kochen_t *alt = &a->stand.kochen;
	bool erledigt[STAND_WIEGEN_MAX] = {false};
	int zutat = -1;
	for (int i = 0; i < neu->anzahl_wiegen; i++) {
		for (int k = 0; k < alt->anzahl_wiegen; k++) {
			if (strcmp(neu->wiegen[i].id, alt->wiegen[k].id) != 0) continue;
			erledigt[i] = a->lokal_erledigt[k];
			if (k == a->zutat) zutat = i;
			break;
		}
	}
	memcpy(a->lokal_erledigt, erledigt, sizeof(erledigt));
	if (zutat >= 0) a->zutat = zutat;
	return zutat >= 0 || alt->anzahl_wiegen == 0;
}

void ablauf_stand(ablauf_t *a, const stand_t *s)
{
	auf_merken(a);
	/* Solange aufgenommen wird, folgt die Waage dem Kochen nicht. Danach
	 * beginnt der Kochschritt wie neu, mit Tara. */
	bool war_kochen = kochen_gezeigt(a);
	bool neue_seite = !war_kochen || !s->kochen_da || strcmp(a->koch_rezept, s->kochen.rezept_id) != 0 ||
	                  a->koch_seite != s->kochen.seite;
	char alter_auftrag[STAND_ID_MAX];
	kopieren(alter_auftrag, sizeof(alter_auftrag), a->stand_da && a->stand.vorrat_da ? a->stand.vorrat.auftrag : "");

	bool alte_zutat_offen = war_kochen && !neue_seite && a->zutat < a->stand.kochen.anzahl_wiegen &&
	                        !zutat_erledigt(a, a->zutat);
	bool zutat_da = !war_kochen || neue_seite || zutaten_folgen(a, &s->kochen);

	a->stand = *s;
	if (strcmp(a->ota_angebot, s->fassung) != 0) {
		/* Eine andere Fassung braucht einen neuen Wunsch. */
		kopieren(a->ota_angebot, sizeof(a->ota_angebot), s->fassung);
		a->ota_gewuenscht = false;
		a->ota_spaeter = false;
	}
	a->stand_da = true;
	a->stand_ms = a->jetzt_ms;

	/* Hier geblättert: Wer gleich noch einmal drückt, meint die neue Seite. */
	if (a->seite_verlassen && neue_seite && s->kochen_da) a->eingabe_da = true;
	if (s->kochen_da && !s->aufnahme_da) {
		if (a->entdecken_kochen_gesendet) {
			a->entdecken_kochen_gesendet = false;
			if (a->menue == SEITE_ENTDECKEN_LISTE || a->menue == SEITE_ENTDECKEN_REZEPT ||
			    a->menue == SEITE_ENTDECKEN_SCHRITT)
				a->menue = SEITE_WIEGEN;
		} else if (!war_kochen || strcmp(a->koch_rezept, s->kochen.rezept_id) != 0) {
			a->kochen_aus_entdecken = false;
		}
		if (neue_seite) {
			kopieren(a->koch_rezept, sizeof(a->koch_rezept), s->kochen.rezept_id);
			a->koch_seite = s->kochen.seite;
			memset(a->lokal_erledigt, 0, sizeof(a->lokal_erledigt));
			a->seite_verlassen = false;
			int i = offene_zutat(a, 0);
			a->zutat = i < 0 ? 0 : i;
			if (i >= 0) waage_tara(a->waage);
		} else if (!zutat_da) {
			/* Am Telefon gestrichen: Dran ist die erste offene. */
			int i = offene_zutat(a, 0);
			a->zutat = i < 0 ? 0 : i;
			if (i >= 0) zutat_waehlen(a, i);
		} else if (alte_zutat_offen && zutat_erledigt(a, a->zutat)) {
			/* Am Telefon abgehakt: weiter zur nächsten, Tara dazwischen. */
			int i = offene_zutat(a, a->zutat + 1);
			if (i >= 0) zutat_waehlen(a, i);
		}
		if (s->kochen.bild[0] && strcmp(s->kochen.bild, a->bild_angefragt) != 0) {
			kopieren(a->bild_angefragt, sizeof(a->bild_angefragt), s->kochen.bild);
			befehl(a, BEFEHL_BILD_LADEN);
		}
	} else {
		a->koch_rezept[0] = '\0';
		a->seite_verlassen = false;
	}

	if (!s->vorrat_da || strcmp(alter_auftrag, s->vorrat.auftrag) != 0) {
		a->angebot_gesendet = false;
		if (a->vorrat_auftrag[0]) a->angebot_wartet = false;
	}
	a->aktiv_ms = a->jetzt_ms;
	werkzeuge_folgen(a, war_kochen);
	auf_stand(a);
	seite_setzen(a);
}

void ablauf_kanal(ablauf_t *a, bool verbunden)
{
	if (verbunden && !a->kanal_verbunden) {
		a->zustand_faellig = true;
		auf_neu_verbunden(a);
	}
	if (verbunden) {
		/* Die Verbindung kam durch: das Zertifikat passt wieder. */
		a->zertifikat = ZERTIFIKAT_GUT;
		if (a->menue == SEITE_ZERTIFIKAT_FEHLER) a->menue = SEITE_WIEGEN;
	}
	if (!verbunden && a->kanal_verbunden) a->kanal_weg_ms = a->jetzt_ms;
	a->kanal_verbunden = verbunden;
	if (verbunden) {
		a->post->antwortet_nicht = false;
		if (a->menue == SEITE_ENTDECKEN_LISTE && (!a->entdecken.geladen || a->entdecken.fehler) &&
		    !a->entdecken.laden_laeuft)
			entdecken_liste_laden(a, 0);
	}
}

void ablauf_wlan_liste(ablauf_t *a, const wlan_netz_t *netze, int anzahl)
{
	if (anzahl > ABLAUF_WLAN_MAX) anzahl = ABLAUF_WLAN_MAX;
	if (anzahl < 0) anzahl = 0;
	/* Vorn steht das stärkste Netz, dabei bleibt es. Weiter hinten folgt die
	 * Auswahl ihrem Netz, dahinter "Abbrechen" und "Neu suchen". */
	int alt = a->anzahl_netze, ziel = 0;
	if (a->auswahl > 0 && a->auswahl >= alt) ziel = anzahl + (a->auswahl > alt ? 1 : 0);
	else if (a->auswahl > 0)
		for (int i = anzahl - 1; i >= 0; i--)
			if (strcmp(netze[i].ssid, a->netze[a->auswahl].ssid) == 0) ziel = i;
	if (anzahl > 0) memcpy(a->netze, netze, sizeof(wlan_netz_t) * (size_t)anzahl);
	a->anzahl_netze = anzahl;
	a->suche_laeuft = false;
	if (a->menue != SEITE_WLAN) return;
	a->auswahl = ziel;
	seite_setzen(a);
}

void ablauf_wlan_ergebnis(ablauf_t *a, bool verbunden, const char *fehler)
{
	if (a->menue != SEITE_VERBINDEN) return;
	a->beschaeftigt = false;
	if (verbunden) {
		menue_oeffnen(a, SEITE_ADRESSE);
	} else {
		bool offen = false;
		for (int i = 0; i < a->anzahl_netze; i++)
			if (strcmp(a->netze[i].ssid, a->ssid) == 0) offen = a->netze[i].offen;
		menue_oeffnen(a, offen ? SEITE_WLAN : SEITE_KENNWORT);
		kopieren(a->fehler, sizeof(a->fehler), fehler && fehler[0] ? fehler : "Keine Verbindung");
		ton_abspielen(&a->ton, KLANG_FEHLER);
	}
	seite_setzen(a);
}

void ablauf_koppel_ergebnis(ablauf_t *a, bool ok, const char *text)
{
	if (a->menue != SEITE_KOPPELCODE) return;
	a->beschaeftigt = false;
	if (ok) {
		a->gekoppelt = true;
		a->post->nicht_gekoppelt = false;
		a->ca_gespeichert = a->ca_bestaetigt;
		a->ca_bestaetigt = false;
		a->zertifikat = ZERTIFIKAT_GUT;
		kopieren(a->waage_name, sizeof(a->waage_name), text);
		menue_oeffnen(a, SEITE_GEKOPPELT);
	} else {
		kopieren(a->fehler, sizeof(a->fehler), text && text[0] ? text : "Styr antwortet nicht");
		ton_abspielen(&a->ton, KLANG_FEHLER);
	}
	seite_setzen(a);
}

void ablauf_ca_gespeichert(ablauf_t *a, bool ja)
{
	a->ca_gespeichert = ja;
}

void ablauf_zertifikat_geprueft(ablauf_t *a, pruefung_t p, const uint8_t *abdruck)
{
	if (a->menue != SEITE_ADRESSE || !a->beschaeftigt) return;
	a->beschaeftigt = false;
	const char *grund;
	einrichten_urteil_t u = vertrauen_einrichten(p, &grund);
	if (u == EINRICHTEN_FRAGEN && !abdruck) {
		u = EINRICHTEN_FEHLER;
		grund = "Zertifikat nicht pr\xC3\xBC" "fbar";
	}
	switch (u) {
	case EINRICHTEN_KOPPELN: menue_oeffnen(a, SEITE_KOPPELCODE); break;
	case EINRICHTEN_FRAGEN:
		menue_oeffnen(a, SEITE_ZERTIFIKAT);
		abdruck_text(abdruck, a->abdruck, sizeof(a->abdruck));
		break;
	case EINRICHTEN_FEHLER: kopieren(a->fehler, sizeof(a->fehler), grund); break;
	}
	seite_setzen(a);
}

void ablauf_zertifikat_abgelehnt(ablauf_t *a)
{
	if (!a->gekoppelt || a->zertifikat != ZERTIFIKAT_GUT) return;
	a->zertifikat = vertrauen_abgelehnt(a->ca_gespeichert);
	ton_abspielen(&a->ton, KLANG_FEHLER);
	/* Einmal zeigen, nicht bei jedem neuen Versuch des Kanals. Wer gerade
	 * ein Menü offen hat, sieht danach die Meldung über der Zahl. */
	if (a->menue == SEITE_WIEGEN) menue_oeffnen(a, SEITE_ZERTIFIKAT_FEHLER);
	seite_setzen(a);
}

void ablauf_zustand(ablauf_t *a, int akku, bool usb, bool laedt, bool voll, int rssi)
{
	a->akku = akku;
	a->usb = usb;
	a->laedt = laedt;
	a->voll = voll;
	/* Am Kabel geschlafen oder beim Ausschalten am Kabel, und das Kabel ist
	 * weg: Jetzt gilt das Aus. */
	if (!usb && (a->am_kabel || a->ende == ENDE_LADEN)) {
		a->am_kabel = false;
		a->ende = ENDE_KEIN;
		ganz_aus(a);
	}
	/* Akku leer: mehrmals in Folge 0 % ohne USB, damit ein Einbruch unter
	 * WLAN-Last nicht allein ausschaltet. */
	a->leer_folge = !usb && akku == 0 ? a->leer_folge + 1 : 0;
	if (usb && a->ende == ENDE_AKKU_LEER) a->ende = ENDE_KEIN;
	if (a->leer_folge >= AKKU_LEER_FOLGE && a->ende == ENDE_KEIN && !a->aus_befohlen) {
		if (a->schlaeft) {
			ganz_aus(a);
		} else {
			a->ende = ENDE_AKKU_LEER;
			a->ende_ms = a->jetzt_ms;
			a->menue = SEITE_WIEGEN;
			if (a->ota_laeuft) {
				a->ota_laeuft = false;
				befehl(a, BEFEHL_AKTUALISIEREN_ABBRECHEN);
			}
		}
	}
	seite_setzen(a);
	a->rssi = rssi;
}

void ablauf_bild(ablauf_t *a, const char *adresse, bool ok)
{
	kopieren(a->bild_geladen, sizeof(a->bild_geladen), ok ? adresse : "");
}

void ablauf_rezepte_antwort(ablauf_t *a, bool ok, int ab, const char *json, size_t n)
{
	a->entdecken.laden_laeuft = false;
	char gewaehlt[STAND_ID_MAX] = "";
	if (a->entdecken_auswahl >= 0 && a->entdecken_auswahl < a->entdecken.anzahl)
		kopieren(gewaehlt, sizeof(gewaehlt), a->entdecken.eintraege[a->entdecken_auswahl].id);
	if (ok && entdecken_liste_lesen(json, n, ab, &a->entdecken)) {
		/* Neu geladen kann dasselbe Rezept an anderer Stelle stehen. */
		int i = 0;
		while (i < a->entdecken.anzahl && strcmp(a->entdecken.eintraege[i].id, gewaehlt) != 0) i++;
		if (i < a->entdecken.anzahl) {
			a->entdecken_auswahl = i;
		} else {
			if (a->entdecken.anzahl == 0) a->entdecken_auswahl = 0;
			else if (a->entdecken_auswahl >= a->entdecken.anzahl) a->entdecken_auswahl = a->entdecken.anzahl - 1;
		}
		if (a->menue == SEITE_ENTDECKEN_LISTE) entdecken_bild_anfordern(a);
	} else {
		a->entdecken.fehler = true;
	}
	seite_setzen(a);
}

void ablauf_rezept_antwort(ablauf_t *a, bool ok, const char *id, const char *json, size_t n)
{
	if (id && id[0] && strcmp(id, a->entdecken_rezept_id) != 0) return;
	a->entdecken_rezept_laedt = false;
	if (ok && entdecken_rezept_lesen(json, n, &a->entdecken_rezept)) {
		a->entdecken_rezept_fehler = false;
		if (a->menue == SEITE_ENTDECKEN_REZEPT || a->menue == SEITE_ENTDECKEN_SCHRITT)
			entdecken_bild_anfordern(a);
	} else {
		a->entdecken_rezept_fehler = true;
	}
	seite_setzen(a);
}

bool ablauf_gewicht_abholen(ablauf_t *a, char *aus, size_t groesse, size_t *laenge)
{
	if (a->gewicht_laenge == 0 || a->gewicht_laenge >= groesse) return false;
	memcpy(aus, a->gewicht, a->gewicht_laenge + 1);
	*laenge = a->gewicht_laenge;
	a->gewicht_laenge = 0;
	return true;
}

/* --- Aktualisieren ---------------------------------------------------- */

static bool uhr_nacht(const ablauf_t *a)
{
	if (!a->uhr_da) return false;
	int64_t jetzt = a->uhr_s + (int64_t)((uint32_t)(a->jetzt_ms - a->uhr_ms) / 1000u);
	return ota_nacht(ortszeit_stunde(jetzt));
}

static bool platte_leer(const ablauf_t *a)
{
	return fabsf(a->waage->brutto_g) < OTA_LEER_G && !a->waage->ueberlast;
}

static ota_urteil_t ota_lage(const ablauf_t *a, ota_grund_t *grund)
{
	ota_lage_t l = {
		.eigen = a->fassung,
		.angebot = a->ota_angebot,
		.gesperrt = a->ota_gesperrt,
		.gesperrt_ms = a->ota_gesperrt_ms,
		.jetzt_ms = a->jetzt_ms,
		.verbunden = verbunden_mit_styr(a),
		.gewuenscht = a->ota_gewuenscht,
		.nacht = uhr_nacht(a),
		.kocht = kochen_aktiv(a) || vorrat_aktiv(a) || auf_da(a),
		.platte_leer = platte_leer(a),
		.unberuehrt = a->menue == SEITE_WIEGEN && vorbei(a->jetzt_ms, a->beruehrt_ms, OTA_RUHE_MS),
		.usb = a->usb,
		.akku = a->akku,
	};
	return ota_entscheiden(&l, grund);
}

static bool ota_angebot_neuer(const ablauf_t *a)
{
	ota_grund_t g;
	return ota_lage(a, &g) != OTA_NICHTS;
}

bool ablauf_aktualisieren_erlaubt(const ablauf_t *a)
{
	ota_grund_t g;
	if (a->schlaeft || a->menue != SEITE_WIEGEN || a->probe.offen) return false;
	if (a->ota_spaeter && !vorbei(a->jetzt_ms, a->ota_spaeter_ms, AKTUALISIEREN_SPAETER_MS)) return false;
	return ota_lage(a, &g) == OTA_LADEN;
}

void ablauf_ota_fortschritt(ablauf_t *a, int prozent)
{
	a->ota_prozent = prozent < 0 ? 0 : prozent > 100 ? 100 : prozent;
}

void ablauf_ota_gescheitert(ablauf_t *a, const char *fassung)
{
	a->ota_laeuft = false;
	a->ota_gewuenscht = false;
	kopieren(a->ota_gesperrt, sizeof(a->ota_gesperrt), fassung);
	a->ota_gesperrt_ms = a->jetzt_ms;
	seite_setzen(a);
}

void ablauf_ota_spaeter(ablauf_t *a)
{
	a->ota_laeuft = false;
	a->ota_spaeter = true;
	a->ota_spaeter_ms = a->jetzt_ms;
	seite_setzen(a);
}

void ablauf_uhr(ablauf_t *a, int64_t sekunden)
{
	a->uhr_da = true;
	a->uhr_s = sekunden;
	a->uhr_ms = a->jetzt_ms;
}

void ablauf_neue_fassung(ablauf_t *a)
{
	memset(&a->probe, 0, sizeof(a->probe));
	a->probe.offen = true;
	a->probe.start_ms = a->jetzt_ms;
}

void ablauf_anzeige_laeuft(ablauf_t *a)
{
	a->probe.anzeige = true;
}

/* --- Takt -------------------------------------------------------------- */

static meldung_t meldung_bestimmen(const ablauf_t *a)
{
	if (a->post->nicht_gekoppelt) return MELDUNG_NICHT_GEKOPPELT;
	if (!a->gekoppelt) return MELDUNG_KEINE;
	if (a->zertifikat != ZERTIFIKAT_GUT) return MELDUNG_ZERTIFIKAT;
	if (a->post->antwortet_nicht) return MELDUNG_STYR_ANTWORTET_NICHT;
	if (!a->kanal_verbunden && vorbei(a->jetzt_ms, a->kanal_weg_ms, MELDUNG_NACH_MS))
		return MELDUNG_STYR_ANTWORTET_NICHT;
	return MELDUNG_KEINE;
}

void ablauf_takt(ablauf_t *a, uint32_t jetzt_ms)
{
	a->jetzt_ms = jetzt_ms;
	waage_t *w = a->waage;
	if (a->schlaeft) return;
	if (a->ende != ENDE_KEIN) {
		if (a->ende == ENDE_LADEN && vorbei(jetzt_ms, a->ende_ms, LADEN_ZEIGEN_MS)) am_kabel_schlafen(a);
		else if (a->ende == ENDE_AKKU_LEER && vorbei(jetzt_ms, a->ende_ms, AKKU_LEER_ZEIGEN_MS)) ganz_aus(a);
		seite_setzen(a);
		return;
	}

	/* Auf Wiegen kehrt der Fokus nach einer Weile zur Zahl zurück, und
	 * wenn sein Element verschwindet. */
	if (a->seite == SEITE_WIEGEN && a->fokus_knopf != FOKUS_WIEGEN_RUHE &&
	    (vorbei(jetzt_ms, a->fokus_ms, FOKUS_RUHE_MS) || !wiegen_fokus_da(a, a->fokus_knopf)))
		a->fokus_knopf = FOKUS_WIEGEN_RUHE;

	/* Lokaler Küchentimer läuft unabhängig vom Netz. */
	timer_takt(&a->timer, jetzt_ms);
	if (a->timer.abgelaufen && !a->timer_alarm) {
		a->timer_alarm = true;
		kopieren(a->timer_alarm_name, sizeof(a->timer_alarm_name), "K\xC3\xBC" "chentimer");
		a->timer_alarm_styr_id[0] = '\0';
		ton_alarm_start(&a->ton, jetzt_ms);
	}

	/* Styr-Kochtimer überwachen: Alarm starten bei 0:00, stoppen wenn am Telefon bestätigt. */
	if (a->stand_da && a->stand.kochen_da) {
		int32_t vergangen = (int32_t)(jetzt_ms - a->stand_ms);
		bool styr_alarm_noch_da = false;
		for (int i = 0; i < a->stand.kochen.anzahl_timer; i++) {
			const stand_timer_t *t = &a->stand.kochen.timer[i];
			int32_t rest = t->laeuft ? t->rest_ms - vergangen : t->rest_ms;
			if (a->timer_alarm && a->timer_alarm_styr_id[0] && strcmp(t->id, a->timer_alarm_styr_id) == 0 &&
			    t->laeuft && rest <= 0) {
				styr_alarm_noch_da = true;
			}
			if (!a->timer_alarm && t->laeuft && rest <= 0 && strcmp(t->id, a->timer_quittiert_styr_id) != 0) {
				a->timer_alarm = true;
				kopieren(a->timer_alarm_name, sizeof(a->timer_alarm_name),
				         a->stand.kochen.titel[0] ? a->stand.kochen.titel : "Kochtimer");
				kopieren(a->timer_alarm_styr_id, sizeof(a->timer_alarm_styr_id), t->id);
				ton_alarm_start(&a->ton, jetzt_ms);
				styr_alarm_noch_da = true;
			}
		}
		if (a->timer_alarm && a->timer_alarm_styr_id[0] && !styr_alarm_noch_da) {
			a->timer_alarm = false;
			a->timer_alarm_styr_id[0] = '\0';
			ton_alarm_stop(&a->ton);
		}
	} else if (a->timer_alarm && a->timer_alarm_styr_id[0]) {
		a->timer_alarm = false;
		a->timer_alarm_styr_id[0] = '\0';
		ton_alarm_stop(&a->ton);
	}

	/* Wiederkehrenden Timeralarm takten. */
	ton_takt(&a->ton, jetzt_ms);

	/* Leise Rückmeldung bei Überlast (einmal bei Flanke). */
	if (w->ueberlast && !a->ueberlast_war) ton_abspielen(&a->ton, KLANG_FEHLER);
	a->ueberlast_war = w->ueberlast;

	/* Leise Rückmeldung, wenn das Zielgewicht erreicht wird (einmal je Treffer). */
	float ziel_aktiv = 0.0f;
	if (!a->timer_alarm && a->menue == SEITE_WIEGEN && !w->ueberlast && waage_bereit(w)) {
		if (kochen_gezeigt(a) && a->zutat >= 0 && a->zutat < a->stand.kochen.anzahl_wiegen &&
		    !zutat_erledigt(a, a->zutat)) {
			ziel_aktiv = a->stand.kochen.wiegen[a->zutat].ziel_g * (float)a->koch_skalierung / 100.0f;
		} else if (!kochen_gezeigt(a) && !vorrat_aktiv(a) && !auf_gezeigt(a) && a->ziel_frei_g > 0) {
			ziel_aktiv = (float)a->ziel_frei_g;
		}
	}
	if (ziel_aktiv > 0.0f) {
		int lage = ablauf_ziel_lage((float)w->gramm, ziel_aktiv);
		if (lage == 0 && !a->ziel_war_erreicht) {
			a->ziel_war_erreicht = true;
			ton_abspielen(&a->ton, KLANG_ZIEL);
		} else if (lage != 0) {
			a->ziel_war_erreicht = false;
		}
	} else {
		a->ziel_war_erreicht = false;
	}

	/* Wach halten: Laständerung, Kochsitzung, Aufnahme, Vorratsauftrag, aktiver Timer oder Alarm. */
	if (fabsf(w->brutto_g - a->brutto_ref) >= AKTIVITAET_G) {
		a->aktiv_ms = jetzt_ms;
		a->brutto_ref = w->brutto_g;
	}
	if (kochen_aktiv(a) || vorrat_aktiv(a) || (auf_da(a) && a->usb) || a->timer.laeuft || a->timer.abgelaufen || a->timer_alarm)
		a->aktiv_ms = jetzt_ms;

	/* Ohne Kanal ist der Stand nach kurzer Zeit nichts mehr wert. */
	bool war_kochen = kochen_gezeigt(a);
	if (a->stand_da && !a->kanal_verbunden && vorbei(jetzt_ms, a->kanal_weg_ms, KANAL_GNADE_MS)) {
		/* Die Aufnahme zeigt länger ihre Uhr, alles andere ist weg. */
		if (!auf_da(a) || vorbei(jetzt_ms, a->kanal_weg_ms, KANAL_GNADE_AUFNAHME_MS)) a->stand_da = false;
		a->stand.kochen_da = a->stand.vorrat_da = false;
		a->koch_rezept[0] = '\0';
		a->seite_verlassen = false;
	}
	if (a->post->nicht_gekoppelt) a->stand_da = false;
	if (!a->stand_da) auf_weg(a);
	werkzeuge_folgen(a, war_kochen);
	if (a->stand_da && a->stand.vorrat_da && vorrat_rest(a) <= 0) a->stand.vorrat_da = false;
	if (a->seite_verlassen && vorbei(jetzt_ms, a->verlassen_ms, VERLASSEN_MS)) a->seite_verlassen = false;
	if (a->entdecken_kochen_gesendet && vorbei(jetzt_ms, a->entdecken_kochen_ms, 6000u))
		a->entdecken_kochen_gesendet = false;
	a->meldung = meldung_bestimmen(a);

	/* Ein Angebot wartet auf Ruhe. */
	if (a->angebot_wartet && w->stabil && verbunden_mit_styr(a)) angebot_senden(a, a->vorrat_auftrag);

	auf_takt(a);

	/* "gewicht" an Styr, gedrosselt. Wartet eine Tara noch auf Ruhe, läge
	 * dieselbe Zutat bei Styr noch einmal da. */
	bool aktiv = verbunden_mit_styr(a) && (kochen_aktiv(a) || vorrat_aktiv(a) || auf_da(a));
	bool aufnahme = auf_da(a);
	if (!(aufnahme && a->auf.tara.wartet) &&
	    drossel_pruefen(&a->drossel, jetzt_ms, aktiv, w->gramm, w->stabil, w->ueberlast)) {
		a->gewicht_laenge = meldung_gewicht(a->gewicht, sizeof(a->gewicht), w->gramm, w->stabil, w->ueberlast,
		                                    aufnahme && a->stand.aufnahme.tara_da ? (int64_t)a->stand.aufnahme.tara_nr : -1);
	}

	if (verbunden_mit_styr(a) && (a->zustand_faellig || vorbei(jetzt_ms, a->zustand_ms, ZUSTAND_ABSTAND_MS)))
		zustand_senden(a);

	/* Neue Fassung: erst bestätigen, wenn Anzeige, Wandler und Styr
	 * liefen, sonst nach OTA_BESTAETIGEN_MS zurück zur alten. */
	if (a->probe.offen) {
		if (waage_bereit(w)) a->probe.wandler = true;
		if (verbunden_mit_styr(a)) a->probe.styr = true;
		probe_urteil_t p = ota_probe(&a->probe, jetzt_ms);
		if (p == PROBE_BESTAETIGEN) {
			a->probe.offen = false;
			befehl(a, BEFEHL_FASSUNG_BESTAETIGEN);
		} else if (p == PROBE_ZURUECK) {
			a->probe.offen = false;
			befehl(a, BEFEHL_NEUSTART);
		}
	}

	/* Aktualisieren: anfangen, wenn alles stimmt, abbrechen bei Last oder
	 * wenn jemand zu kochen anfängt. */
	a->ota_urteil = ota_lage(a, &a->ota_grund);
	if (a->ota_urteil == OTA_NICHTS) a->ota_gewuenscht = false;
	if (a->ota_laeuft && (!platte_leer(a) || kochen_aktiv(a) || vorrat_aktiv(a) || auf_da(a))) {
		a->ota_laeuft = false;
		befehl(a, BEFEHL_AKTUALISIEREN_ABBRECHEN);
	} else if (!a->ota_laeuft && ablauf_aktualisieren_erlaubt(a)) {
		a->ota_laeuft = true;
		a->ota_spaeter = false;
		a->ota_prozent = 0;
		befehl(a, BEFEHL_AKTUALISIEREN);
	}

	if ((a->menue == SEITE_GEKOPPELT || a->menue == SEITE_ABGLEICH_FERTIG) &&
	    vorbei(jetzt_ms, a->fertig_ms, ANZEIGE_FERTIG_MS))
		a->menue = SEITE_WIEGEN;

	/* Einschlafen nach der eingestellten Zeit ohne Eingabe und Last. Nachts
	 * geweckt: nach drei Minuten wieder, wenn nichts zu laden war. Eine
	 * neue Fassung schläft nicht vor ihrer Bestätigung. */
	if (a->nachts_wach && auf_da(a)) {
		/* Nachts zum Aktualisieren geweckt, und jemand fängt an aufzunehmen:
		 * Dann gehört die Anzeige an. */
		a->nachts_wach = false;
		befehl(a, BEFEHL_WECKEN);
	}
	uint32_t schlaf_ms = a->nachts_wach ? NACHTS_WACH_MS : (uint32_t)a->einst.schlaf_min * 60000u;
	if (auf_da(a) && schlaf_ms < AUFNAHME_SCHLAF_MS) schlaf_ms = AUFNAHME_SCHLAF_MS;
	if (!a->ota_laeuft && !a->probe.offen && vorbei(jetzt_ms, a->aktiv_ms, schlaf_ms)) {
		if (auf_da(a)) auf_schlafen(a);
		a->nachts_wach = false;
		a->schlaeft = true;
		a->schlaf_seit_ms = jetzt_ms;
		a->brutto_ref = w->brutto_g;
		a->menue = SEITE_WIEGEN;
		befehl(a, BEFEHL_SCHLAFEN);
	}

	seite_setzen(a);
}

bool ablauf_beruehrung_weckt(const ablauf_t *a)
{
	return a->schlaeft && !a->am_kabel && auf_da(a);
}

void ablauf_schlafmessung(ablauf_t *a, float brutto_g, uint32_t jetzt_ms)
{
	a->jetzt_ms = jetzt_ms;
	if (!a->schlaeft || a->am_kabel) return;
	if (fabsf(brutto_g - a->brutto_ref) >= SCHLAF_WECKEN_G) {
		if (auf_da(a)) auf_geweckt(a);
		a->schlaeft = false;
		a->aktiv_ms = jetzt_ms;
		befehl(a, BEFEHL_WECKEN);
	} else if (vorbei(jetzt_ms, a->schlaf_seit_ms, SCHLAF_AUS_MS)) {
		ausschalten(a, false);
	} else if (!auf_da(a) && uhr_nacht(a) && ota_neuer(a->ota_angebot, a->fassung) &&
	           !(a->ota_gesperrt[0] && strcmp(a->ota_gesperrt, a->ota_angebot) == 0 &&
	             !vorbei(jetzt_ms, a->ota_gesperrt_ms, OTA_SPERRE_MS)) &&
	           (a->usb || a->akku >= OTA_AKKU_MIN) &&
	           (!a->nachts_versucht || vorbei(jetzt_ms, a->nachts_ms, NACHTS_ABSTAND_MS))) {
		/* Nachts liegt eine neue Fassung bereit: WLAN an, Anzeige aus. Ob
		 * geladen wird, entscheidet danach der Takt wie am Tag. */
		a->schlaeft = false;
		a->nachts_wach = true;
		a->nachts_versucht = true;
		a->nachts_ms = jetzt_ms;
		a->aktiv_ms = jetzt_ms;
		befehl(a, BEFEHL_NACHTS_WECKEN);
	}
}

/* --- Sicht ---------------------------------------------------------------- */

float ablauf_anteil(float gramm, float ziel_g)
{
	if (!(ziel_g > 0)) return 0;
	float r = gramm / ziel_g;
	return r < 0 ? 0 : r;
}

int ablauf_ziel_lage(float gramm, float ziel_g)
{
	float tol = ziel_g * ZIEL_TOLERANZ_ANTEIL;
	if (tol < ZIEL_TOLERANZ_MIN_G) tol = ZIEL_TOLERANZ_MIN_G;
	if (gramm < ziel_g - tol) return -1;
	if (gramm > ziel_g + tol) return 1;
	return 0;
}

void ablauf_sicht(const ablauf_t *a, sicht_t *s)
{
	memset(s, 0, sizeof(*s));
	const waage_t *w = a->waage;
	s->seite = a->seite;
	s->eben = a->anzahl_gezeigt > 1;
	s->meldung = a->meldung;
	/* Beim Aufnehmen zählt, was liegt, auch wenn auf Wiegen ein Wert
	 * gehalten wird. */
	s->gramm = a->halten && !auf_ist_seite(a->seite) ? a->halten_gramm : w->gramm;
	s->stabil = w->stabil;
	s->tara = w->tara_aktiv;
	s->bereit = waage_bereit(w);
	s->einst = &a->einst;
	s->fassung = a->fassung;
	s->auswahl = a->auswahl;
	s->wert_aendern = a->wert_aendern;
	s->akku = a->akku;
	s->usb = a->usb;
	s->voll = a->voll;
	s->ladepause = a->usb && a->ladepause;
	s->verbunden = verbunden_mit_styr(a);
	s->gekoppelt = a->gekoppelt;
	s->einheit = a->einheit;
	s->halten = a->halten;
	s->ziel_frei_g = a->ziel_frei_g;
	s->ziel_entwurf_g = a->ziel_entwurf_g;
	s->zuwiegen_aktiv = a->zuwiegen.aktiv;
	s->zuwiegen_anzahl = a->zuwiegen.anzahl;
	s->zuwiegen_posten = a->zuwiegen.posten;
	s->zuwiegen_gesamt_g = zuwiegen_summe(&a->zuwiegen, w->gramm);
	s->stueck_aktiv = a->stueck.aktiv;
	s->stueck_anzahl = stueck_berechnen(&a->stueck, a->halten ? (float)a->halten_gramm : w->netto_g);
	s->stueck_einzel_g = a->stueck.einzel_g;
	s->stueck_ref_idx = a->stueck_ref_idx;
	s->baecker_aktiv = a->baecker.aktiv;
	s->baecker_basis_g = a->baecker.basis_g;
	s->baecker_entwurf_g = a->baecker_entwurf_g;
	s->baecker_prozent = baecker_prozent(&a->baecker, s->gramm);
	s->koch_skalierung = a->koch_skalierung;
	s->kochen_aktiv = kochen_gezeigt(a);
	s->hinweis = a->hinweis[0] && !vorbei(a->jetzt_ms, a->hinweis_ms, HINWEIS_MS) ? a->hinweis : "";
	s->fokus_knopf = a->fokus_knopf;
	s->timer_dauer_ms = a->timer.dauer_ms;
	s->fehler = a->fehler;
	s->beschaeftigt = a->beschaeftigt;
	s->netze = a->netze;
	s->anzahl_netze = a->anzahl_netze;
	s->suche_laeuft = a->suche_laeuft;
	s->ssid = a->ssid;
	s->waage_name = a->waage_name;
	s->abdruck = a->abdruck;
	s->zertifikat = a->zertifikat;
	s->abgleich_g = a->abgleich_g;
	auf_sicht(a, s);
	s->ota_prozent = a->ota_prozent;
	s->ota_fassung = a->ota_angebot;
	s->ota_angebot = ota_angebot_neuer(a) ? a->ota_angebot : NULL;
	s->ota_gewuenscht = a->ota_gewuenscht;
	s->ota_grund = a->ota_grund;

	if (a->seite == SEITE_ADRESSE) s->eingabe = a->adresse;
	else s->eingabe = "";

	s->anbieten = styr_anbieten(a);
	s->angeboten = styr_angeboten(a);

	s->platten_lernen = a->platten_lernen && a->seite == SEITE_EINSTELLUNGEN;
	s->platten_schritt = a->platten_schritt;
	s->platten_anzahl = waage_platten_gewichte(w, s->platten_g, PLATTEN_MAX);
	s->platte_ergebnis = a->platte_ergebnis;

	if (a->stand_da && a->stand.kochen_da) {
		const stand_kochen_t *k = &a->stand.kochen;
		s->rezept_titel = k->titel;
		s->text = k->text;
		s->seite_nr = k->seite + 1;
		s->seiten = k->seiten;
		s->bild = k->bild[0] && strcmp(k->bild, a->bild_geladen) == 0;
		s->bild_erwartet = k->bild[0] != '\0';
		s->zutaten = k->anzahl_wiegen;
		if (a->zutat >= 0 && a->zutat < k->anzahl_wiegen) {
			s->zutat = k->wiegen[a->zutat].name;
			s->ziel_g = k->wiegen[a->zutat].ziel_g * (float)a->koch_skalierung / 100.0f;
			s->zutat_nr = a->zutat + 1;
		}
		/* Der Timer, der als nächster abläuft. */
		int32_t vergangen = (int32_t)(a->jetzt_ms - a->stand_ms);
		for (int i = 0; i < k->anzahl_timer; i++) {
			const stand_timer_t *t = &k->timer[i];
			int32_t rest = t->laeuft ? t->rest_ms - vergangen : t->rest_ms;
			if (rest < 0) rest = 0;
			if (!s->timer || (t->laeuft && !s->timer_laeuft) || (t->laeuft == s->timer_laeuft && rest < s->timer_rest_ms)) {
				s->timer = true;
				s->timer_rest_ms = rest;
				s->timer_laeuft = t->laeuft;
			}
		}
	}
	/* Lokaler Küchentimer: immer auf der Timer-Seite und auf Wiegen/sonst,
	 * wenn kein Styr-Timer läuft oder der lokale abgelaufen ist. */
	if (a->seite == SEITE_TIMER || a->timer.abgelaufen || (a->timer.aktiv && !s->timer)) {
		s->timer = a->timer.aktiv || a->seite == SEITE_TIMER;
		s->timer_rest_ms = a->timer.rest_ms;
		s->timer_laeuft = a->timer.laeuft;
		s->timer_abgelaufen = a->timer.abgelaufen;
		s->timer_lokal = true;
	}
	if (a->stand_da && a->stand.vorrat_da) {
		s->vorrat_name = a->stand.vorrat.name;
		s->bisher_g = a->stand.vorrat.bisher_g;
		s->angebot_gesendet = a->angebot_gesendet || a->angebot_wartet;
	}

	/* Entdecken */
	s->entdecken_anzahl = a->entdecken.anzahl;
	s->entdecken_gesamt = a->entdecken.gesamt;
	s->entdecken_kochen_gesendet = a->entdecken_kochen_gesendet;

	/* Ton und Timeralarm */
	s->stumm = a->einst.ton_stumm != 0 || a->einst.lautstaerke == 0;
	s->timer_alarm_name = a->timer_alarm ? a->timer_alarm_name : "";
	if (a->seite == SEITE_ENTDECKEN_LISTE) {
		bool online = verbunden_mit_styr(a);
		bool gekopp = a->gekoppelt && !a->post->nicht_gekoppelt;
		s->entdecken_laedt = a->entdecken.laden_laeuft && a->entdecken.anzahl == 0;
		s->entdecken_leer = gekopp && a->entdecken.geladen && a->entdecken.anzahl == 0;
		s->entdecken_offline = gekopp && (!online || a->entdecken.fehler) && a->entdecken.anzahl == 0 &&
		                       !a->entdecken.laden_laeuft;
		s->entdecken_cache = gekopp && !online && a->entdecken.anzahl > 0;
		if (a->entdecken.anzahl > 0 && a->entdecken_auswahl >= 0 && a->entdecken_auswahl < a->entdecken.anzahl) {
			s->entdecken_eintrag = &a->entdecken.eintraege[a->entdecken_auswahl];
			s->entdecken_index = a->entdecken_auswahl + 1;
			s->bild_erwartet = s->entdecken_eintrag->bild[0] != '\0';
			s->bild = s->bild_erwartet && strcmp(s->entdecken_eintrag->bild, a->bild_geladen) == 0;
		}
	} else if (a->seite == SEITE_ENTDECKEN_REZEPT) {
		s->entdecken_laedt = a->entdecken_rezept_laedt;
		s->entdecken_offline = a->entdecken_rezept_fehler;
		if (a->entdecken_rezept.geladen && strcmp(a->entdecken_rezept.id, a->entdecken_rezept_id) == 0) {
			s->entdecken_rezept = &a->entdecken_rezept;
			s->entdecken_zutat_ab = a->entdecken_zutat_ab;
			s->entdecken_schritte = a->entdecken_rezept.anzahl_schritte;
			s->bild_erwartet = a->entdecken_rezept.bild[0] != '\0';
			s->bild = s->bild_erwartet && strcmp(a->entdecken_rezept.bild, a->bild_geladen) == 0;
		}
	} else if (a->seite == SEITE_ENTDECKEN_SCHRITT) {
		if (a->entdecken_rezept.geladen) {
			s->entdecken_rezept = &a->entdecken_rezept;
			s->entdecken_schritte = a->entdecken_rezept.anzahl_schritte;
			s->entdecken_schritt = a->entdecken_schritt + 1;
			if (a->entdecken_schritt >= 0 && a->entdecken_schritt < a->entdecken_rezept.anzahl_schritte) {
				const char *bp = a->entdecken_rezept.schritte[a->entdecken_schritt].bild;
				s->bild_erwartet = bp[0] != '\0';
				s->bild = s->bild_erwartet && strcmp(bp, a->bild_geladen) == 0;
			}
		}
	}
}
