/*
 * Erfundene Aufnahmen für den Simulator und die Prüfung der Anordnung,
 * nach dem Ablauf in docs/schnittstelle.md: ein Ragù nach Gefühl.
 */
#ifndef STYR_SIM_AUFNAHME_H
#define STYR_SIM_AUFNAHME_H

#include <string.h>

#include "ablauf.h"

/* Alles, was die Seiten mit FOKUS_AUF_… zeigen können. */
#define SIM_BIT(f) (1u << (f))
#define SIM_GRUND (SIM_BIT(FOKUS_AUF_KNOPF) | SIM_BIT(FOKUS_AUF_MENUE) | SIM_BIT(FOKUS_AUF_ZURUECK))
#define SIM_OBEN (SIM_BIT(FOKUS_AUF_LINKS) | SIM_BIT(FOKUS_AUF_RECHTS))

static const stand_aufnahme_t AUFNAHME_NEU = {
	.id = "a-1",
	.ansicht = ANSICHT_WIEGEN,
	.nr = 3,
	.schritt_da = true,
	.schritt = {"s-2", "Anbraten", 492000},
	.text = "Hackfleisch und Oliven\xC3\xB6l anbraten.",
	.laeuft = true,
	.anzahl_zutaten = 2,
	.zutaten = {{"z-1", "Hackfleisch", "g", 503, true}, {"z-2", "Oliven\xC3\xB6l", "EL", 2, false}},
	.zuletzt = "z-1",
	.anzahl_vorschlaege = 8,
	.vorschlaege = {"Hackfleisch", "Mehl", "Zucker", "Tomaten", "K\xC3\xA4se", "Weizenvollkornmehl Type 1050", "Zwiebeln", "Reis"},
	.anzahl_verben = 12,
	.verben = {"Anbraten", "K\xC3\xB6" "cheln", "Schneiden", "Mischen", "Kneten", "Backen", "Dazugeben", "Abschmecken",
	           "P\xC3\xBCrieren", "Schmelzen", "Vorheizen", "K\xC3\xBChlen"},
	.zurueck = true,
	.anders = -1,
};

static const stand_aufnahme_t AUFNAHME_NACHKOCHEN = {
	.id = "a-2",
	.nachkochen = true,
	.titel = "Rag\xC3\xB9 alla bolognese",
	.ansicht = ANSICHT_UHR,
	.nr = 2,
	.schritt_da = true,
	.schritt = {"s-2", "Hackfleisch und Tomaten zugeben, kr\xC3\xA4" "ftig anbraten und\xE2\x80\xA6", 372000},
	.text = "Hackfleisch und Tomaten zugeben, kr\xC3\xA4" "ftig anbraten und mit einem Schuss Rotwein abl\xC3\xB6schen.",
	.laeuft = true,
	.dauer_ms = 600000,
	.anzahl_zutaten = 2,
	.zutaten = {{"z-1", "Hackfleisch", "g", 503, true}, {"z-3", "Tomaten", "g", 800, false}},
	.anzahl_vorschlaege = 3,
	.vorschlaege = {"Tomaten", "Rotwein", "Salz"},
	.zurueck = true,
	.anders = 3,
};

/* Die Sicht zu einer Aufnahme, wie auf_sicht() sie baut. */
static void sim_aufnahme(sicht_t *s, const stand_aufnahme_t *a, uint32_t da)
{
	s->gekoppelt = s->verbunden = true;
	s->auf.a = a;
	s->auf.da = SIM_GRUND | da;
	s->auf.schritt_nr = a->nr;
	s->auf.knopf = "";
	s->auf.gelaufen_ms = a->schritt.gelaufen_ms;
	for (int i = 0; i < a->anzahl_nebenbei; i++) s->auf.nebenbei_ms[i] = a->nebenbei[i].gelaufen_ms;
	s->auf.zuletzt = a->anzahl_zutaten > 0 ? &a->zutaten[0] : NULL;
	if (a->nachkochen && a->anzahl_zutaten > 1) s->auf.naechste = &a->zutaten[1];
	s->auf.verben = a->anzahl_verben > 11 ? 11 : a->anzahl_verben;
	s->auf.zeilen = ablauf_auf_zeilen(a);
	s->auf.zutat = "Oliven\xC3\xB6l";
	s->auf.menge = 2;
	s->auf.einheit = "EL";
	s->auf.minuten = 8;
	s->auf.frage = "K\xC3\xB6" "cheln";
	s->auf.frage_ms = 2850000;
}

static stand_aufnahme_t sim_mit_nebenbei(stand_aufnahme_t a, int n)
{
	static const stand_aufnahme_lauf_t N[2] = {{"n-1", "K\xC3\xB6" "cheln", 2850000}, {"n-2", "Vorheizen", 260000}};
	a.anzahl_nebenbei = n;
	memcpy(a.nebenbei, N, sizeof(N[0]) * (size_t)n);
	return a;
}

#endif
