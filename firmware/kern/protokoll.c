#include "protokoll.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "json.h"

/* --- Meldungen ------------------------------------------------------ */

size_t meldung_gewicht(char *aus, size_t n, int32_t g, bool stabil, bool ueberlast, int64_t tara_nr)
{
	json_schreiber_t s;
	json_schreiben_start(&s, aus, n);
	json_objekt_auf(&s);
	json_feld_text_schreiben(&s, "art", "gewicht");
	json_feld_ganz_schreiben(&s, "g", g);
	json_feld_bool_schreiben(&s, "stabil", stabil);
	json_feld_bool_schreiben(&s, "ueberlast", ueberlast);
	if (tara_nr >= 0) json_feld_ganz_schreiben(&s, "tara_nr", tara_nr);
	json_objekt_zu(&s);
	return json_schreiben_ende(&s);
}

static size_t blaettern(char *aus, size_t n, const char *art, const char *id, int seite)
{
	json_schreiber_t s;
	json_schreiben_start(&s, aus, n);
	json_objekt_auf(&s);
	json_feld_text_schreiben(&s, "art", art);
	json_feld_text_schreiben(&s, "id", id);
	json_feld_ganz_schreiben(&s, "seite", seite);
	json_objekt_zu(&s);
	return json_schreiben_ende(&s);
}

size_t meldung_weiter(char *aus, size_t n, const char *id, int seite)
{
	return blaettern(aus, n, "weiter", id, seite);
}

size_t meldung_zurueck(char *aus, size_t n, const char *id, int seite)
{
	return blaettern(aus, n, "zurueck", id, seite);
}

size_t meldung_gewogen(char *aus, size_t n, const char *id, const char *zutat, int32_t g)
{
	json_schreiber_t s;
	json_schreiben_start(&s, aus, n);
	json_objekt_auf(&s);
	json_feld_text_schreiben(&s, "art", "gewogen");
	json_feld_text_schreiben(&s, "id", id);
	json_feld_text_schreiben(&s, "zutat", zutat);
	json_feld_ganz_schreiben(&s, "g", g);
	json_objekt_zu(&s);
	return json_schreiben_ende(&s);
}

size_t meldung_angebot(char *aus, size_t n, const char *id, int32_t g, const char *auftrag)
{
	json_schreiber_t s;
	json_schreiben_start(&s, aus, n);
	json_objekt_auf(&s);
	json_feld_text_schreiben(&s, "art", "angebot");
	json_feld_text_schreiben(&s, "id", id);
	json_feld_ganz_schreiben(&s, "g", g < 0 ? 0 : g);
	if (auftrag && auftrag[0]) json_feld_text_schreiben(&s, "auftrag", auftrag);
	json_objekt_zu(&s);
	return json_schreiben_ende(&s);
}

size_t meldung_kochen(char *aus, size_t n, const char *id, const char *rezept)
{
	json_schreiber_t s;
	json_schreiben_start(&s, aus, n);
	json_objekt_auf(&s);
	json_feld_text_schreiben(&s, "art", "kochen");
	json_feld_text_schreiben(&s, "id", id);
	json_feld_text_schreiben(&s, "rezept", rezept);
	json_objekt_zu(&s);
	return json_schreiben_ende(&s);
}

size_t meldung_beenden(char *aus, size_t n, const char *id, const char *rezept)
{
	json_schreiber_t s;
	json_schreiben_start(&s, aus, n);
	json_objekt_auf(&s);
	json_feld_text_schreiben(&s, "art", "beenden");
	json_feld_text_schreiben(&s, "id", id);
	json_feld_text_schreiben(&s, "rezept", rezept);
	json_objekt_zu(&s);
	return json_schreiben_ende(&s);
}

size_t meldung_zustand(char *aus, size_t n, int akku, bool laedt, const char *fassung, const char *platine, int rssi)
{
	if (akku > 100) akku = 100;
	if (rssi > 0) rssi = 0;
	if (rssi < -127) rssi = -127;
	json_schreiber_t s;
	json_schreiben_start(&s, aus, n);
	json_objekt_auf(&s);
	json_feld_text_schreiben(&s, "art", "zustand");
	if (akku >= 0) json_feld_ganz_schreiben(&s, "akku", akku);
	json_feld_bool_schreiben(&s, "laedt", laedt);
	json_feld_text_schreiben(&s, "fassung", fassung);
	json_feld_text_schreiben(&s, "platine", platine);
	json_feld_ganz_schreiben(&s, "rssi", rssi);
	json_objekt_zu(&s);
	return json_schreiben_ende(&s);
}

size_t meldung_koppeln(char *aus, size_t n, const char *code, const char *fassung, const char *platine,
                       const char *geraet)
{
	json_schreiber_t s;
	json_schreiben_start(&s, aus, n);
	json_objekt_auf(&s);
	json_feld_text_schreiben(&s, "code", code);
	json_feld_text_schreiben(&s, "fassung", fassung);
	json_feld_text_schreiben(&s, "platine", platine);
	json_feld_text_schreiben(&s, "geraet", geraet);
	json_objekt_zu(&s);
	return json_schreiben_ende(&s);
}

const char *platine_aus_projekt(const char *projekt)
{
	size_t n = strlen(PLATINE_VORSATZ);
	if (!projekt || strncmp(projekt, PLATINE_VORSATZ, n) != 0) return "";
	return projekt + n;
}

static const char KOPPEL_ALPHABET[] = "ABCDEFGHJKLMNPQRSTUVWX23456789";

bool koppelcode_zeichen_gueltig(char c)
{
	return c && strchr(KOPPEL_ALPHABET, toupper((unsigned char)c)) != NULL;
}

bool koppelcode_normalisieren(const char *eingabe, char aus[11])
{
	int n = 0;
	for (const char *p = eingabe; *p; p++) {
		if (*p == '-' || *p == ' ') continue;
		if (!koppelcode_zeichen_gueltig(*p) || n == 10) return false;
		aus[n++] = (char)toupper((unsigned char)*p);
	}
	aus[n] = '\0';
	return n == 10;
}

static json_t protokoll_json;

bool antwort_koppeln(const char *text, size_t n, char *schluessel, size_t s_groesse, char *name, size_t n_groesse)
{
	json_t *j = &protokoll_json;
	if (json_lesen(j, text, n) != 0) return false;
	if (!json_feld_text(j, 0, "schluessel", schluessel, s_groesse)) return false;
	if (strncmp(schluessel, "styrw_", 6) != 0 || strlen(schluessel) < 16) return false;
	json_feld_text(j, json_feld(j, 0, "waage"), "name", name, n_groesse);
	return true;
}

bool antwort_fehler(const char *text, size_t n, char *aus, size_t groesse)
{
	json_t *j = &protokoll_json;
	if (json_lesen(j, text, n) != 0) {
		if (groesse) aus[0] = '\0';
		return false;
	}
	return json_feld_text(j, 0, "fehler", aus, groesse);
}

bool antwort_firmware(const char *text, size_t n, firmware_info_t *aus)
{
	json_t *j = &protokoll_json;
	memset(aus, 0, sizeof(*aus));
	if (json_lesen(j, text, n) != 0) return false;
	if (!json_feld_text(j, 0, "fassung", aus->fassung, sizeof(aus->fassung)) || !aus->fassung[0]) return false;
	double g = json_feld_zahl(j, 0, "groesse", 0);
	if (!(g > 0 && g < 64.0 * 1024 * 1024)) return false;
	aus->groesse = (uint32_t)g;
	if (!json_feld_text(j, 0, "sha256", aus->sha256, sizeof(aus->sha256))) return false;
	if (strlen(aus->sha256) != 64) return false;
	for (int i = 0; i < 64; i++) {
		if (!isxdigit((unsigned char)aus->sha256[i])) return false;
		aus->sha256[i] = (char)tolower((unsigned char)aus->sha256[i]);
	}
	return true;
}

bool adresse_lesen(const char *eingabe, adresse_t *aus)
{
	memset(aus, 0, sizeof(*aus));
	while (*eingabe == ' ') eingabe++;
	const char *p;
	if (strncmp(eingabe, "http://", 7) == 0) {
		p = eingabe + 7;
		aus->port = 80;
	} else if (strncmp(eingabe, "https://", 8) == 0) {
		p = eingabe + 8;
		aus->tls = true;
		aus->port = 443;
	} else {
		return false;
	}
	size_t h = 0;
	while (*p && *p != ':' && *p != '/' && *p != ' ') {
		char c = *p++;
		if (!(isalnum((unsigned char)c) || c == '.' || c == '-')) return false;
		if (h + 1 >= sizeof(aus->host)) return false;
		aus->host[h++] = (char)tolower((unsigned char)c);
	}
	aus->host[h] = '\0';
	if (h == 0 || aus->host[0] == '.' || aus->host[0] == '-') return false;
	if (*p == ':') {
		p++;
		long port = 0;
		int ziffern = 0;
		while (*p >= '0' && *p <= '9' && ziffern < 6) port = port * 10 + (*p++ - '0'), ziffern++;
		if (ziffern == 0 || port < 1 || port > 65535) return false;
		aus->port = (uint16_t)port;
	}
	if (*p == '/') p++;
	while (*p == ' ') p++;
	return *p == '\0';
}

int fassung_vergleichen(const char *a, const char *b)
{
	while (*a || *b) {
		if (isdigit((unsigned char)*a) && isdigit((unsigned char)*b)) {
			char *ea, *eb;
			unsigned long x = strtoul(a, &ea, 10), y = strtoul(b, &eb, 10);
			if (x != y) return x < y ? -1 : 1;
			a = ea;
			b = eb;
			continue;
		}
		if (*a != *b) return (unsigned char)*a < (unsigned char)*b ? -1 : 1;
		a++;
		b++;
	}
	return 0;
}

/* --- Drossel ---------------------------------------------------------- */

void drossel_start(gewicht_drossel_t *d)
{
	memset(d, 0, sizeof(*d));
}

bool drossel_pruefen(gewicht_drossel_t *d, uint32_t jetzt_ms, bool aktiv, int32_t g, bool stabil, bool ueberlast)
{
	if (!aktiv) {
		d->aktiv = false;
		d->gesendet = false;
		return false;
	}
	if (!d->aktiv) {
		d->aktiv = true;
		d->gesendet = false;
	}
	if (d->gesendet) {
		if ((uint32_t)(jetzt_ms - d->zeit_ms) < DROSSEL_ABSTAND_MS) return false;
		if (labs((long)g - (long)d->g) < 1 && stabil == d->stabil && ueberlast == d->ueberlast) return false;
	}
	d->gesendet = true;
	d->g = g;
	d->stabil = stabil;
	d->ueberlast = ueberlast;
	d->zeit_ms = jetzt_ms;
	return true;
}

/* --- Postausgang ------------------------------------------------------ */

void post_start(postausgang_t *p, zufall_fn zufall, void *ctx)
{
	memset(p, 0, sizeof(*p));
	p->zufall = zufall;
	p->zufall_ctx = ctx;
}

void post_id(postausgang_t *p, char id[MELDUNG_ID_LAENGE + 1])
{
	uint32_t a = p->zufall(p->zufall_ctx), b = p->zufall(p->zufall_ctx);
	snprintf(id, MELDUNG_ID_LAENGE + 1, "%08lx%08lx", (unsigned long)a, (unsigned long)b);
}

bool post_anhaengen(postausgang_t *p, const char *id, const char *koerper, size_t laenge, uint32_t jetzt_ms)
{
	if (p->anzahl == POST_PLAETZE || laenge == 0 || laenge >= MELDUNG_MAX) return false;
	post_eintrag_t *e = &p->e[(p->kopf + p->anzahl) % POST_PLAETZE];
	memset(e, 0, sizeof(*e));
	e->belegt = true;
	snprintf(e->id, sizeof(e->id), "%s", id);
	memcpy(e->koerper, koerper, laenge);
	e->koerper[laenge] = '\0';
	e->laenge = laenge;
	e->faellig_ms = jetzt_ms;
	p->anzahl++;
	return true;
}

const post_eintrag_t *post_faellig(const postausgang_t *p, uint32_t jetzt_ms)
{
	if (p->anzahl == 0) return NULL;
	const post_eintrag_t *e = &p->e[p->kopf];
	if ((int32_t)(jetzt_ms - e->faellig_ms) < 0) return NULL;
	return e;
}

static void kopf_weg(postausgang_t *p)
{
	p->e[p->kopf].belegt = false;
	p->kopf = (p->kopf + 1) % POST_PLAETZE;
	p->anzahl--;
}

void post_leeren(postausgang_t *p)
{
	while (p->anzahl > 0) kopf_weg(p);
}

void post_entfernen(postausgang_t *p, const char *id)
{
	int i = 0;
	while (i < p->anzahl && strcmp(p->e[(p->kopf + i) % POST_PLAETZE].id, id) != 0) i++;
	if (i == p->anzahl) return;
	for (; i + 1 < p->anzahl; i++) p->e[(p->kopf + i) % POST_PLAETZE] = p->e[(p->kopf + i + 1) % POST_PLAETZE];
	p->anzahl--;
	p->e[(p->kopf + p->anzahl) % POST_PLAETZE].belegt = false;
}

post_ergebnis_t post_ergebnis(postausgang_t *p, int status, uint32_t jetzt_ms)
{
	if (p->anzahl == 0) return POST_GUT;
	if (status >= 200 && status < 300) {
		kopf_weg(p);
		p->antwortet_nicht = false;
		p->nicht_gekoppelt = false;
		return POST_GUT;
	}
	if (status == 401) {
		post_leeren(p);
		p->nicht_gekoppelt = true;
		return POST_NICHT_GEKOPPELT;
	}
	if (status >= 400 && status < 500 && status != 408 && status != 429) {
		kopf_weg(p);
		p->antwortet_nicht = false;
		return POST_ABGELEHNT;
	}
	post_eintrag_t *e = &p->e[p->kopf];
	if (++e->versuche > POST_WIEDERHOLUNGEN) {
		/* Was noch wartet, ist bis zur nächsten Antwort veraltet. */
		post_leeren(p);
		p->antwortet_nicht = true;
		return POST_ANTWORTET_NICHT;
	}
	e->faellig_ms = jetzt_ms + POST_ABSTAND_MS;
	return POST_WIEDERHOLEN;
}

/* --- Kanal ------------------------------------------------------------ */

void kanal_start(kanal_t *k)
{
	memset(k, 0, sizeof(*k));
}

bool kanal_versuchen(const kanal_t *k, uint32_t jetzt_ms)
{
	return !k->verbunden && (int32_t)(jetzt_ms - k->naechster_ms) >= 0;
}

void kanal_verbunden(kanal_t *k, uint32_t jetzt_ms)
{
	k->verbunden = true;
	k->zuletzt_ms = jetzt_ms;
	k->nr_da = false;
}

void kanal_abriss(kanal_t *k, uint32_t jetzt_ms)
{
	k->verbunden = false;
	if (k->warte_ms == 0) k->warte_ms = KANAL_ERSTE_WARTE_MS;
	else if (k->warte_ms < KANAL_LAENGSTE_WARTE_MS) {
		k->warte_ms *= 2;
		if (k->warte_ms > KANAL_LAENGSTE_WARTE_MS) k->warte_ms = KANAL_LAENGSTE_WARTE_MS;
	}
	k->naechster_ms = jetzt_ms + k->warte_ms;
}

void kanal_lebenszeichen(kanal_t *k, uint32_t jetzt_ms)
{
	k->zuletzt_ms = jetzt_ms;
}

bool kanal_still(const kanal_t *k, uint32_t jetzt_ms)
{
	return k->verbunden && (uint32_t)(jetzt_ms - k->zuletzt_ms) > KANAL_STILLE_MS;
}

bool kanal_stand_annehmen(kanal_t *k, uint32_t nr)
{
	if (k->nr_da && nr <= k->letzte_nr) return false;
	k->letzte_nr = nr;
	k->nr_da = true;
	k->warte_ms = 0;
	return true;
}
