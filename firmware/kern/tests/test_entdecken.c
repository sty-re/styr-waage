#include "ablauf.h"
#include "entdecken.h"
#include "protokoll.h"
#include "pruefen.h"

#include <string.h>

static uint32_t zufall_fest(void *ctx)
{
	uint32_t *s = ctx;
	*s = *s * 1664525u + 1013904223u;
	return *s;
}

static bool befehl_hat(ablauf_t *a, befehl_t gesucht)
{
	befehl_t b;
	bool da = false;
	while (ablauf_befehl(a, &b)) {
		if (b == gesucht) da = true;
	}
	return da;
}

static void liste_lesen_und_seitenweise_nachladen(void)
{
	entdecken_liste_t l;
	entdecken_liste_init(&l);

	const char *seite1 =
	    "{\"gesamt\":6,\"rezepte\":["
	    "{\"id\":\"r1\",\"titel\":\"Pizzateig\",\"minuten\":45,\"portionen\":4,\"bild\":\"/waage/v1/bild/rezept/r1?b=400&h=240\"},"
	    "{\"id\":\"r2\",\"titel\":\"Haferbrei\",\"portionen\":2},"
	    "{\"id\":\"r3\",\"titel\":\"Geschmorte Auberginen mit Tomaten, Kichererbsen und Kr\\u00e4uterjoghurt\",\"minuten\":55,\"portionen\":4}"
	    "]}";
	PRUEFE(entdecken_liste_lesen(seite1, strlen(seite1), 0, &l));
	PRUEFE(l.geladen);
	PRUEFE(l.anzahl == 3);
	PRUEFE(l.gesamt == 6);
	PRUEFE(strcmp(l.eintraege[0].titel, "Pizzateig") == 0);
	PRUEFE(l.eintraege[0].minuten == 45);
	PRUEFE(l.eintraege[0].portionen == 4);
	PRUEFE(strcmp(l.eintraege[0].bild, "/waage/v1/bild/rezept/r1?b=400&h=240") == 0);
	/* Optionale Felder fehlen sauber. */
	PRUEFE(l.eintraege[1].minuten == -1);
	PRUEFE(l.eintraege[1].bild[0] == '\0');
	PRUEFE(l.eintraege[1].portionen == 2);
	/* Nachladen springt an, wenn nur noch wenige Einträge vor dem Ende liegen. */
	PRUEFE(entdecken_nachladen_noetig(&l, 0));

	const char *seite2 =
	    "{\"gesamt\":6,\"rezepte\":["
	    "{\"id\":\"r4\",\"titel\":\"Linsensuppe\",\"minuten\":35,\"portionen\":4},"
	    "{\"id\":\"r5\",\"titel\":\"Pfannkuchen\",\"minuten\":20,\"portionen\":3},"
	    "{\"id\":\"r6\",\"titel\":\"Kartoffelsalat\",\"minuten\":40,\"portionen\":4}"
	    "]}";
	PRUEFE(entdecken_liste_lesen(seite2, strlen(seite2), 3, &l));
	PRUEFE(l.anzahl == 6);
	PRUEFE(strcmp(l.eintraege[5].id, "r6") == 0);
	PRUEFE(!entdecken_nachladen_noetig(&l, 5));

	/* Kaputtes JSON lässt den vorhandenen Speicherstand unberührt. */
	PRUEFE(!entdecken_liste_lesen("{kaputt", 7, 0, &l));
	PRUEFE(l.anzahl == 6);
	PRUEFE(strcmp(l.eintraege[0].id, "r1") == 0);
}

static void rezept_detail_lesen(void)
{
	entdecken_rezept_t r;
	entdecken_rezept_init(&r);
	const char *json =
	    "{\"id\":\"r1\",\"titel\":\"Pizzateig\",\"minuten\":45,\"portionen\":4,"
	    "\"bild\":\"/waage/v1/bild/rezept/r1?b=800&h=480\","
	    "\"zutaten\":["
	    "{\"name\":\"Weizenmehl Type 550\",\"menge\":\"500 g\"},"
	    "{\"name\":\"Salz\"}"
	    "],"
	    "\"schritte\":["
	    "{\"text\":\"Mehl und Wasser verkneten.\",\"minuten\":10,\"bild\":\"/waage/v1/bild/schritt/s1?b=800&h=480\"},"
	    "{\"text\":\"Zugedeckt ruhen lassen.\"}"
	    "]}";
	PRUEFE(entdecken_rezept_lesen(json, strlen(json), &r));
	PRUEFE(r.geladen);
	PRUEFE(strcmp(r.id, "r1") == 0);
	PRUEFE(r.minuten == 45 && r.portionen == 4);
	PRUEFE(r.anzahl_zutaten == 2);
	PRUEFE(strcmp(r.zutaten[0].menge, "500 g") == 0);
	PRUEFE(r.zutaten[1].menge[0] == '\0');
	PRUEFE(r.anzahl_schritte == 2);
	PRUEFE(r.schritte[0].minuten == 10);
	PRUEFE(r.schritte[0].bild[0] != '\0');
	PRUEFE(r.schritte[1].minuten == -1);
	PRUEFE(r.schritte[1].bild[0] == '\0');
}

static void meldung_kochen_format(void)
{
	char aus[256];
	size_t n = meldung_kochen(aus, sizeof(aus), "0123456789abcdef", "rezept-42");
	PRUEFE(n > 0);
	PRUEFE(strcmp(aus, "{\"art\":\"kochen\",\"id\":\"0123456789abcdef\",\"rezept\":\"rezept-42\"}") == 0);
	n = meldung_beenden(aus, sizeof(aus), "fedcba9876543210", "rezept-42");
	PRUEFE(n > 0);
	PRUEFE(strcmp(aus, "{\"art\":\"beenden\",\"id\":\"fedcba9876543210\",\"rezept\":\"rezept-42\"}") == 0);
}

static void ablauf_entdecken_zustaende_und_kochen(void)
{
	waage_t w;
	abgleich_t ab = {.null_roh = 1000, .faktor = 0.01f, .gueltig = true};
	waage_start(&w, &ab, 40.0f);
	for (int i = 0; i < 40; i++) waage_messung(&w, 1000, false);
	for (int i = 0; i < 40; i++) waage_messung(&w, 1000 + 25000, false); /* 250 g */

	uint32_t saat = 42;
	postausgang_t p;
	post_start(&p, zufall_fest, &saat);

	einstellungen_t e = {.helligkeit = 60, .schlaf_min = 3};
	ablauf_t a;

	/* 1. Nicht gekoppelt */
	ablauf_start(&a, &w, &p, &e, "1.0.0", "platine-a", false, "", 0);
	ablauf_eingabe(&a, EINGABE_ENTDECKEN, 0, NULL);
	sicht_t s;
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_ENTDECKEN_LISTE);
	PRUEFE(!s.gekoppelt);
	PRUEFE(s.gramm == 250); /* Gewicht bleibt sichtbar */
	ablauf_eingabe(&a, EINGABE_KNOPF, 0, NULL);
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_WLAN);

	/* 2. Gekoppelt, aber offline ohne Speicherstand */
	ablauf_start(&a, &w, &p, &e, "1.0.0", "platine-a", true, "http://styr.local:3000", 1000);
	ablauf_eingabe(&a, EINGABE_ENTDECKEN, 0, NULL);
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_ENTDECKEN_LISTE);
	PRUEFE(s.entdecken_offline);
	PRUEFE(!s.entdecken_cache);

	/* 3. Online: Liste laden, Bild ohne Flackern, seitenweise nachladen */
	ablauf_kanal(&a, true);
	PRUEFE(befehl_hat(&a, BEFEHL_REZEPTE_LADEN));
	const char *liste_json =
	    "{\"gesamt\":25,\"rezepte\":["
	    "{\"id\":\"r1\",\"titel\":\"Pizzateig\",\"minuten\":45,\"portionen\":4,\"bild\":\"/waage/v1/bild/rezept/r1?b=400&h=240\"},"
	    "{\"id\":\"r2\",\"titel\":\"Haferbrei\",\"portionen\":2},"
	    "{\"id\":\"r3\",\"titel\":\"Brot\",\"minuten\":90,\"portionen\":6,\"bild\":\"/waage/v1/bild/rezept/r3?b=400&h=240\"},"
	    "{\"id\":\"r4\",\"titel\":\"Suppe\",\"minuten\":30,\"portionen\":4}"
	    "]}";
	ablauf_rezepte_antwort(&a, true, 0, liste_json, strlen(liste_json));
	PRUEFE(befehl_hat(&a, BEFEHL_BILD_LADEN));
	ablauf_sicht(&a, &s);
	PRUEFE(!s.bild); /* erst zeigen, wenn dekodiert */
	ablauf_bild(&a, "/waage/v1/bild/rezept/r1?b=400&h=240", true);
	ablauf_sicht(&a, &s);
	PRUEFE(s.bild);
	PRUEFE(s.entdecken_index == 1 && s.entdecken_anzahl == 4 && s.entdecken_gesamt == 25);

	/* Weiterblättern stößt Nachladen ab 4 an. */
	ablauf_eingabe(&a, EINGABE_DREHEN, 2, NULL);
	PRUEFE(befehl_hat(&a, BEFEHL_REZEPTE_LADEN));
	PRUEFE(a.entdecken.angefragt_ab == 4);

	/* 4. Verbindung fällt weg: gespeicherte Liste bleibt bedienbar */
	ablauf_kanal(&a, false);
	ablauf_sicht(&a, &s);
	PRUEFE(s.entdecken_cache);
	PRUEFE(!s.entdecken_offline);
	PRUEFE(s.entdecken_eintrag != NULL && strcmp(s.entdecken_eintrag->id, "r3") == 0);
	/* Mit einem Griff zurück zum Wiegen */
	ablauf_eingabe(&a, EINGABE_WIEGEN, 0, NULL);
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_WIEGEN);

	/* 5. Online: Rezept öffnen, Schritte blättern, Kochen starten -> Kochmodus */
	ablauf_kanal(&a, true);
	ablauf_eingabe(&a, EINGABE_ENTDECKEN, 0, NULL);
	ablauf_eingabe(&a, EINGABE_DREHEN, -2, NULL); /* zurück auf r1 */
	ablauf_eingabe(&a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(befehl_hat(&a, BEFEHL_REZEPT_LADEN));
	const char *rezept_json =
	    "{\"id\":\"r1\",\"titel\":\"Pizzateig\",\"minuten\":45,\"portionen\":4,"
	    "\"zutaten\":[{\"name\":\"Mehl\",\"menge\":\"500 g\"}],"
	    "\"schritte\":[{\"text\":\"Kneten.\",\"minuten\":10},{\"text\":\"Backen.\",\"minuten\":15}]}";
	ablauf_rezept_antwort(&a, true, "r1", rezept_json, strlen(rezept_json));
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_ENTDECKEN_REZEPT);
	PRUEFE(s.entdecken_rezept != NULL && s.entdecken_schritte == 2);

	/* Schritte durchblättern */
	ablauf_eingabe(&a, EINGABE_WEITER, 0, NULL);
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_ENTDECKEN_SCHRITT && s.entdecken_schritt == 1);
	ablauf_eingabe(&a, EINGABE_DREHEN, 1, NULL);
	ablauf_sicht(&a, &s);
	PRUEFE(s.entdecken_schritt == 2);

	/* Kochen starten schickt Meldung "kochen" in den Postausgang */
	post_leeren(&p);
	ablauf_eingabe(&a, EINGABE_KOCHEN_STARTEN, 0, NULL);
	const post_eintrag_t *m = post_faellig(&p, a.jetzt_ms);
	PRUEFE(m != NULL);
	if (m) {
		PRUEFE(strstr(m->koerper, "\"art\":\"kochen\"") != NULL);
		PRUEFE(strstr(m->koerper, "\"rezept\":\"r1\"") != NULL);
	}

	/* Styr schickt daraufhin Stand mit kochen -> Waage wechselt in den Kochmodus */
	stand_t st;
	memset(&st, 0, sizeof(st));
	st.nr = 10;
	st.kochen_da = true;
	snprintf(st.kochen.rezept_id, sizeof(st.kochen.rezept_id), "r1");
	snprintf(st.kochen.titel, sizeof(st.kochen.titel), "Pizzateig");
	st.kochen.seiten = 3;
	st.kochen.anzahl_wiegen = 1;
	snprintf(st.kochen.wiegen[0].id, sizeof(st.kochen.wiegen[0].id), "z1");
	snprintf(st.kochen.wiegen[0].name, sizeof(st.kochen.wiegen[0].name), "Mehl");
	st.kochen.wiegen[0].ziel_g = 500;
	ablauf_stand(&a, &st);
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_KOCHEN_ZIEL);

	/* Kochen beenden: erst Rückfrage, Abbrechen bleibt im Kochmodus */
	ablauf_eingabe(&a, EINGABE_KOCHEN_BEENDEN, 0, NULL);
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_KOCHEN_BEENDEN);
	ablauf_eingabe(&a, EINGABE_SCHLIESSEN, 0, NULL);
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_KOCHEN_ZIEL);

	/* Kochen beenden bestätigt: Meldung "beenden" und zurück nach Entdecken */
	post_leeren(&p);
	ablauf_eingabe(&a, EINGABE_KOCHEN_BEENDEN, 0, NULL);
	ablauf_eingabe(&a, EINGABE_WEITER, 0, NULL);
	m = post_faellig(&p, a.jetzt_ms);
	PRUEFE(m != NULL);
	if (m) {
		PRUEFE(strstr(m->koerper, "\"art\":\"beenden\"") != NULL);
		PRUEFE(strstr(m->koerper, "\"rezept\":\"r1\"") != NULL);
	}
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_ENTDECKEN_LISTE);

	/* Vom Telefon gestartetes Kochen geht beim Beenden zurück zum Wiegen */
	ablauf_eingabe(&a, EINGABE_WIEGEN, 0, NULL);
	st.nr = 11;
	snprintf(st.kochen.rezept_id, sizeof(st.kochen.rezept_id), "r99");
	ablauf_stand(&a, &st);
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_KOCHEN_ZIEL);
	a.jetzt_ms += 1000;
	ablauf_eingabe(&a, EINGABE_KOCHEN_BEENDEN, 0, NULL);
	ablauf_eingabe(&a, EINGABE_WEITER, 0, NULL);
	ablauf_sicht(&a, &s);
	PRUEFE(s.seite == SEITE_WIEGEN);

	/* 6. Leere Liste */
	ablauf_start(&a, &w, &p, &e, "1.0.0", "platine-a", true, "http://styr.local:3000", 2000);
	ablauf_kanal(&a, true);
	ablauf_eingabe(&a, EINGABE_ENTDECKEN, 0, NULL);
	const char *leer = "{\"gesamt\":0,\"rezepte\":[]}";
	ablauf_rezepte_antwort(&a, true, 0, leer, strlen(leer));
	ablauf_sicht(&a, &s);
	PRUEFE(s.entdecken_leer);
	PRUEFE(s.entdecken_anzahl == 0);
}

static void liste_haelt_das_rezept(void)
{
	static ablauf_t a;
	static waage_t w;
	postausgang_t p;
	uint32_t z = 1;
	abgleich_t ab = {.null_roh = 0, .faktor = 1.0f, .gueltig = true};
	waage_start(&w, &ab, 80.0f);
	post_start(&p, zufall_fest, &z);
	einstellungen_t e = {.helligkeit = 60, .schlaf_min = 3};
	ablauf_start(&a, &w, &p, &e, "1.0.0", "platine-a", true, "http://styr", 0);
	ablauf_kanal(&a, true);
	ablauf_eingabe(&a, EINGABE_ENTDECKEN, 0, NULL);
	const char *alt = "{\"gesamt\":3,\"rezepte\":[{\"id\":\"r1\",\"titel\":\"Brot\"},{\"id\":\"r2\",\"titel\":\"Suppe\"},{\"id\":\"r3\",\"titel\":\"Eis\"}]}";
	const char *neu = "{\"gesamt\":4,\"rezepte\":[{\"id\":\"r0\",\"titel\":\"Rag\"},{\"id\":\"r1\",\"titel\":\"Brot\"},{\"id\":\"r2\",\"titel\":\"Suppe\"},{\"id\":\"r3\",\"titel\":\"Eis\"}]}";
	const char *ohne = "{\"gesamt\":2,\"rezepte\":[{\"id\":\"r1\",\"titel\":\"Brot\"},{\"id\":\"r3\",\"titel\":\"Eis\"}]}";
	ablauf_rezepte_antwort(&a, true, 0, alt, strlen(alt));
	ablauf_eingabe(&a, EINGABE_DREHEN, 1, NULL);
	/* Neu geladen, eins kam vorn dazu: Gewählt bleibt die Suppe. */
	ablauf_rezepte_antwort(&a, true, 0, neu, strlen(neu));
	sicht_t s;
	ablauf_sicht(&a, &s);
	PRUEFE_TEXT(s.entdecken_eintrag->id, "r2");
	/* Gelöscht: Wer gerade drückt, öffnet nicht das nächste. */
	a.jetzt_ms += 1000;
	ablauf_rezepte_antwort(&a, true, 0, ohne, strlen(ohne));
	ablauf_eingabe(&a, EINGABE_KNOPF, 0, NULL);
	PRUEFE_TEXT(a.entdecken_rezept_id, "r2");
	ablauf_eingabe(&a, EINGABE_SCHLIESSEN, 0, NULL);

	/* Das nächste Rezept lädt noch: Kochen gilt ihm, nicht dem vorigen. */
	a.jetzt_ms += 1000;
	ablauf_eingabe(&a, EINGABE_DREHEN, -5, NULL);
	ablauf_eingabe(&a, EINGABE_KNOPF, 0, NULL);
	const char *r1 = "{\"id\":\"r1\",\"titel\":\"Brot\",\"schritte\":[{\"text\":\"Kneten.\"}]}";
	ablauf_rezept_antwort(&a, true, "r1", r1, strlen(r1));
	ablauf_eingabe(&a, EINGABE_SCHLIESSEN, 0, NULL);
	ablauf_eingabe(&a, EINGABE_DREHEN, 1, NULL);
	ablauf_eingabe(&a, EINGABE_KNOPF, 0, NULL);
	post_leeren(&p);
	ablauf_eingabe(&a, EINGABE_KNOPF, 0, NULL);
	PRUEFE(p.anzahl == 0 || strstr(p.e[p.kopf].koerper, "\"r1\"") == NULL);
}

static void kuerzel_entdecken_belegbar(void)
{
	uint8_t k[AUSLOESER_ANZAHL];
	kuerzel_standard(k);
	k[AUSLOESER_WISCHEN_RECHTS] = AKTION_ENTDECKEN;
	char text[256];
	kuerzel_schreiben(k, text, sizeof(text));
	PRUEFE(strstr(text, "wischen_rechts=entdecken") != NULL);

	uint8_t gelesen[AUSLOESER_ANZAHL];
	kuerzel_lesen(text, gelesen);
	PRUEFE(gelesen[AUSLOESER_WISCHEN_RECHTS] == AKTION_ENTDECKEN);
}

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	LAUF(liste_lesen_und_seitenweise_nachladen);
	LAUF(rezept_detail_lesen);
	LAUF(meldung_kochen_format);
	LAUF(ablauf_entdecken_zustaende_und_kochen);
	LAUF(liste_haelt_das_rezept);
	LAUF(kuerzel_entdecken_belegbar);
	return pruef_ende("entdecken");
}
