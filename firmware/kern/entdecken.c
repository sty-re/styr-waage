#include "entdecken.h"

#include <string.h>

#include "json.h"

void entdecken_liste_init(entdecken_liste_t *l)
{
	memset(l, 0, sizeof(*l));
}

void entdecken_rezept_init(entdecken_rezept_t *r)
{
	memset(r, 0, sizeof(*r));
	r->minuten = -1;
}

static int16_t minuten_lesen(const json_t *j, int objekt)
{
	double v;
	if (!json_zahl(j, json_feld(j, objekt, "minuten"), &v) || v < 0) return -1;
	if (v > 32000) v = 32000;
	return (int16_t)v;
}

static int16_t portionen_lesen(const json_t *j, int objekt)
{
	double v;
	if (!json_zahl(j, json_feld(j, objekt, "portionen"), &v) || v <= 0) return 0;
	if (v > 999) v = 999;
	return (int16_t)v;
}

bool entdecken_liste_lesen(const char *json, size_t n, int ab, entdecken_liste_t *l)
{
	if (!json || !l || ab < 0) return false;
	json_t *j = json_unter_sperre();
	if (json_lesen(j, json, n) != 0 || !json_ist(j, 0, JSON_OBJEKT)) return false;

	int rezepte = json_feld(j, 0, "rezepte");
	if (!json_ist(j, rezepte, JSON_LISTE)) return false;

	double gesamt_d = json_feld_zahl(j, 0, "gesamt", (double)j->marken[rezepte].kinder);
	if (gesamt_d < 0) gesamt_d = 0;
	int gesamt = (int)gesamt_d;

	int pos = ab;
	if (ab == 0) {
		l->anzahl = 0;
		pos = 0;
	} else if (pos > l->anzahl) {
		/* Lücke verhindern: direkt an bestehende Liste anhängen. */
		pos = l->anzahl;
	}

	int kinder = j->marken[rezepte].kinder;
	for (int i = 0; i < kinder && pos < ENTDECKEN_CACHE_MAX; i++) {
		int item = json_element(j, rezepte, i);
		if (!json_ist(j, item, JSON_OBJEKT)) continue;
		entdecken_eintrag_t eintrag;
		memset(&eintrag, 0, sizeof(eintrag));
		if (!json_feld_text(j, item, "id", eintrag.id, sizeof(eintrag.id)) || !eintrag.id[0]) continue;
		if (!json_feld_text(j, item, "titel", eintrag.titel, sizeof(eintrag.titel)) || !eintrag.titel[0]) continue;
		eintrag.minuten = minuten_lesen(j, item);
		eintrag.portionen = portionen_lesen(j, item);
		json_feld_text(j, item, "bild", eintrag.bild, sizeof(eintrag.bild));
		l->eintraege[pos++] = eintrag;
	}

	if (ab == 0 || pos > l->anzahl) l->anzahl = pos;
	if (gesamt < l->anzahl) gesamt = l->anzahl;
	l->gesamt = gesamt;
	l->geladen = true;
	l->laden_laeuft = false;
	l->fehler = false;
	if (ab == 0) l->veraltet = false;
	return true;
}

bool entdecken_rezept_lesen(const char *json, size_t n, entdecken_rezept_t *r)
{
	if (!json || !r) return false;
	json_t *j = json_unter_sperre();
	if (json_lesen(j, json, n) != 0 || !json_ist(j, 0, JSON_OBJEKT)) return false;

	/* Erst prüfen, dann an Ort und Stelle füllen: Eine Kopie auf dem Stapel
	 * wäre 17 kB groß, die Aufgabe netzarbeit hat 8 kB. */
	char id[STAND_ID_MAX], titel[STAND_TITEL_MAX];
	if (!json_feld_text(j, 0, "id", id, sizeof(id)) || !id[0]) return false;
	if (!json_feld_text(j, 0, "titel", titel, sizeof(titel)) || !titel[0]) return false;
	entdecken_rezept_init(r);
	memcpy(r->id, id, sizeof(id));
	memcpy(r->titel, titel, sizeof(titel));
	r->minuten = minuten_lesen(j, 0);
	r->portionen = portionen_lesen(j, 0);
	json_feld_text(j, 0, "bild", r->bild, sizeof(r->bild));

	int zutaten = json_feld(j, 0, "zutaten");
	if (json_ist(j, zutaten, JSON_LISTE)) {
		int k = j->marken[zutaten].kinder;
		for (int i = 0; i < k && r->anzahl_zutaten < ENTDECKEN_ZUTATEN_MAX; i++) {
			int z = json_element(j, zutaten, i);
			if (!json_ist(j, z, JSON_OBJEKT)) continue;
			entdecken_zutat_t *zt = &r->zutaten[r->anzahl_zutaten];
			if (!json_feld_text(j, z, "name", zt->name, sizeof(zt->name)) || !zt->name[0]) continue;
			json_feld_text(j, z, "menge", zt->menge, sizeof(zt->menge));
			r->anzahl_zutaten++;
		}
	}

	int schritte = json_feld(j, 0, "schritte");
	if (json_ist(j, schritte, JSON_LISTE)) {
		int k = j->marken[schritte].kinder;
		for (int i = 0; i < k && r->anzahl_schritte < ENTDECKEN_SCHRITTE_MAX; i++) {
			int s = json_element(j, schritte, i);
			if (!json_ist(j, s, JSON_OBJEKT)) continue;
			entdecken_schritt_t *st = &r->schritte[r->anzahl_schritte];
			if (!json_feld_text(j, s, "text", st->text, sizeof(st->text)) || !st->text[0]) continue;
			st->minuten = minuten_lesen(j, s);
			json_feld_text(j, s, "bild", st->bild, sizeof(st->bild));
			r->anzahl_schritte++;
		}
	}

	r->geladen = true;
	return true;
}

bool entdecken_nachladen_noetig(const entdecken_liste_t *l, int auswahl)
{
	if (!l || !l->geladen || l->laden_laeuft || l->fehler) return false;
	if (l->anzahl >= l->gesamt || l->anzahl >= ENTDECKEN_CACHE_MAX) return false;
	return auswahl >= l->anzahl - ENTDECKEN_NACHLADEN_VORLAUF;
}
