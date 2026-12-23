/*
 * Beispielrezepte für die Web-Demo, nach dem Titel geordnet wie die
 * Rezeptübersicht in Styr. Fotos gibt es für zwei Rezepte und einen
 * Schritt (oberflaeche/simulator/beispiele/).
 */
#include <stdio.h>
#include <string.h>

#include "web.h"

const bsp_rezept_t BSP_REZEPTE[] = {
	{
		.id = "r-03",
		.titel = "Geschmorte Auberginen mit Tomaten, Kichererbsen und Kräuterjoghurt",
		.minuten = 55,
		.portionen = 4,
		.foto = "f-103",
		.zutaten = {
			{"Auberginen", "600 g", 600, 1},
			{"Olivenöl", "4 EL", 0, 0},
			{"Zwiebel", "1", 0, 0},
			{"Knoblauch", "2 Zehen", 0, 0},
			{"Gehackte Tomaten", "400 g", 400, 4},
			{"Kichererbsen, abgetropft", "240 g", 240, 4},
			{"Kreuzkümmel", "1 TL", 0, 0},
			{"Joghurt", "250 g", 250, 6},
			{"Petersilie und Minze", "1 Bund", 0, 0},
			{"Salz", NULL, 0, 0},
		},
		.anzahl_zutaten = 10,
		.schritte = {
			{"Die Auberginen in Würfel schneiden. In Olivenöl rundherum 10 Minuten kräftig anbraten.", NULL},
			{"Zwiebel und Knoblauch fein hacken und kurz mitbraten. Tomaten und Kichererbsen zugeben und mit "
			 "Kreuzkümmel würzen. Zugedeckt 25 Minuten schmoren.",
			 NULL},
			{"Den Joghurt mit den gehackten Kräutern und etwas Salz verrühren. Die Auberginen mit einem Klecks "
			 "Kräuterjoghurt servieren.",
			 NULL},
		},
		.anzahl_schritte = 3,
	},
	{
		.id = "r-02",
		.titel = "Haferbrei mit Apfel und Zimt",
		.minuten = 15,
		.portionen = 2,
		.zutaten = {
			{"Zarte Haferflocken", "120 g", 120, 1},
			{"Milch oder Haferdrink", "450 ml", 0, 0},
			{"Apfel", "1", 0, 0},
			{"Zimt", "1 TL", 0, 0},
			{"Honig", "1 EL", 0, 0},
			{"Salz", "1 Prise", 0, 0},
			{"Walnüsse, gehackt", "20 g", 20, 4},
		},
		.anzahl_zutaten = 7,
		.schritte = {
			{"Die Haferflocken mit Milch und einer Prise Salz in einen Topf geben. Bei mittlerer Hitze 8 Minuten "
			 "cremig rühren.",
			 NULL},
			{"Den Apfel reiben und mit dem Zimt unterziehen. Mit Honig und gehackten Walnüssen servieren.", NULL},
		},
		.anzahl_schritte = 2,
	},
	{
		.id = "r-04",
		.titel = "Kartoffel-Lauch-Suppe",
		.minuten = 35,
		.portionen = 4,
		.zutaten = {
			{"Kartoffeln, mehligkochend", "800 g", 800, 1},
			{"Lauch", "2 Stangen", 0, 0},
			{"Butter", "30 g", 30, 2},
			{"Gemüsebrühe", "1 l", 0, 0},
			{"Sahne", "100 g", 100, 5},
			{"Muskat, Salz und Pfeffer", NULL, 0, 0},
		},
		.anzahl_zutaten = 6,
		.schritte = {
			{"Die Kartoffeln schälen und würfeln. Den Lauch in Ringe schneiden und in der Butter andünsten.", NULL},
			{"Kartoffeln und Brühe zugeben und 20 Minuten köcheln lassen.", NULL},
			{"Die Suppe fein pürieren. Mit Sahne verfeinern und mit Muskat, Salz und Pfeffer abschmecken.", NULL},
		},
		.anzahl_schritte = 3,
	},
	{
		.id = "r-07",
		.titel = "Linsen-Dal mit Kokosmilch",
		.minuten = 40,
		.portionen = 4,
		.zutaten = {
			{"Rote Linsen", "250 g", 250, 1},
			{"Zwiebel", "1", 0, 0},
			{"Ingwer", "20 g", 20, 2},
			{"Currypulver", "2 TL", 0, 0},
			{"Kokosmilch", "400 ml", 0, 0},
			{"Gemüsebrühe", "500 ml", 0, 0},
			{"Spinat", "100 g", 100, 4},
			{"Limette", "1", 0, 0},
		},
		.anzahl_zutaten = 8,
		.schritte = {
			{"Die Linsen in einem Sieb gründlich waschen. Zwiebel und Ingwer fein hacken und mit dem Curry "
			 "andünsten.",
			 NULL},
			{"Linsen, Kokosmilch und Brühe zugeben und 20 Minuten sanft köcheln lassen.", NULL},
			{"Den Spinat unterheben, bis er zusammenfällt. Mit Limettensaft abschmecken.", NULL},
		},
		.anzahl_schritte = 3,
	},
	{
		.id = "r-08",
		.titel = "Ofengemüse mit Rosmarinkartoffeln",
		.minuten = 50,
		.portionen = 4,
		.zutaten = {
			{"Kartoffeln, festkochend", "800 g", 800, 1},
			{"Zucchini", "300 g", 300, 1},
			{"Paprika", "2", 0, 0},
			{"Rote Zwiebeln", "2", 0, 0},
			{"Olivenöl", "4 EL", 0, 0},
			{"Rosmarin", "3 Zweige", 0, 0},
			{"Feta", "200 g", 200, 4},
		},
		.anzahl_zutaten = 7,
		.schritte = {
			{"Kartoffeln und Zucchini in mundgerechte Stücke schneiden. Mit Paprika, Zwiebeln, Olivenöl und "
			 "Rosmarin mischen.",
			 NULL},
			{"Auf einem Blech bei 220 Grad 35 Minuten rösten.", NULL},
			{"Den Feta darüberbröseln und kurz mitbacken.", NULL},
		},
		.anzahl_schritte = 3,
	},
	{
		.id = "r-06",
		.titel = "Pfannkuchen mit Beeren",
		.minuten = 25,
		.portionen = 3,
		.zutaten = {
			{"Weizenmehl Type 405", "200 g", 200, 1},
			{"Zucker", "20 g", 20, 1},
			{"Salz", "1 Prise", 0, 0},
			{"Milch", "400 ml", 0, 0},
			{"Eier", "3", 0, 0},
			{"Butter zum Braten", NULL, 0, 0},
			{"Beeren, gemischt", "250 g", 250, 5},
		},
		.anzahl_zutaten = 7,
		.schritte = {
			{"Mehl, Zucker und Salz in einer Schüssel mischen. Milch und Eier zugeben und glatt rühren. Den Teig "
			 "10 Minuten quellen lassen.",
			 NULL},
			{"Die Pfannkuchen in Butter von beiden Seiten goldbraun backen. Mit frischen Beeren servieren.", NULL},
		},
		.anzahl_schritte = 2,
	},
	{
		.id = "r-01",
		.titel = "Pizzateig",
		.minuten = 45,
		.portionen = 4,
		.foto = "f-101",
		.zutaten = {
			{"Weizenmehl Type 550", "500 g", 500, 1},
			{"Meersalz", "12 g", 12, 1},
			{"Lauwarmes Wasser", "310 ml", 0, 0},
			{"Frische Hefe", "7 g", 7, 2},
			{"Olivenöl", "2 EL", 0, 0},
			{"Tomaten, passiert", "400 g", 400, 7},
			{"Mozzarella", "250 g", 250, 7},
			{"Frisches Basilikum", NULL, 0, 0},
		},
		.anzahl_zutaten = 8,
		.schritte = {
			{"Weizenmehl und Meersalz in einer großen Schüssel mischen. Die Hefe im lauwarmen Wasser auflösen und "
			 "mit dem Olivenöl zugeben. Alles etwa 10 Minuten kräftig zu einem glatten Teig kneten.",
			 "f-201"},
			{"Den Teig zugedeckt an einem warmen Ort gehen lassen, bis er sich verdoppelt hat. Danach in vier "
			 "Stücke teilen und 20 Minuten ruhen lassen.",
			 NULL},
			{"Den Backofen mit Pizzastein auf 250 Grad vorheizen. Jedes Teigstück dünn ausziehen, mit Tomaten "
			 "bestreichen und mit Mozzarella belegen. Nach 8 Minuten goldbraun aus dem Ofen holen und mit "
			 "Basilikum servieren.",
			 NULL},
		},
		.anzahl_schritte = 3,
	},
	{
		.id = "r-05",
		.titel = "Sauerteigbrot im Topf",
		.minuten = 180,
		.portionen = 8,
		.zutaten = {
			{"Weizenmehl Type 1050", "400 g", 400, 1},
			{"Roggenmehl Type 1150", "100 g", 100, 1},
			{"Anstellgut", "100 g", 100, 2},
			{"Salz", "10 g", 10, 2},
			{"Wasser", "350 ml", 0, 0},
		},
		.anzahl_zutaten = 5,
		.schritte = {
			{"Beide Mehlsorten in einer Schüssel mischen. Anstellgut und Salz zugeben und mit dem Wasser 8 Minuten "
			 "kneten.",
			 NULL},
			{"Den Teig abgedeckt 120 Minuten gehen lassen und dabei zweimal dehnen und falten.", NULL},
			{"Den Topf im Ofen auf 250 Grad vorheizen. Den Teig hineingeben und mit Deckel 45 Minuten backen.", NULL},
		},
		.anzahl_schritte = 3,
	},
};

const int BSP_ANZAHL = (int)(sizeof(BSP_REZEPTE) / sizeof(BSP_REZEPTE[0]));

const char *bsp_foto_datei(const char *foto_id)
{
	if (strcmp(foto_id, "f-101") == 0) return "/beispiele/pizzateig.png";
	if (strcmp(foto_id, "f-103") == 0) return "/beispiele/auberginen.png";
	if (strcmp(foto_id, "f-201") == 0) return "/beispiele/teig_kneten.png";
	return NULL;
}

/* --- Aufgenommene Rezepte ------------------------------------------------- */

#define EIGENE_MAX 4

typedef struct {
	bsp_rezept_t r;
	char id[8];
	char titel[STAND_NAME_MAX];
	char namen[BSP_ZUTATEN_MAX][STAND_NAME_MAX];
	char mengen[BSP_ZUTATEN_MAX][48];
	char texte[BSP_SCHRITTE_MAX][STAND_AUFNAHME_TEXT_MAX + 24];
} eigenes_t;

static eigenes_t eigene[EIGENE_MAX];
static int eigene_n, eigene_nr;

int bsp_anzahl(void) { return BSP_ANZAHL + eigene_n; }

const bsp_rezept_t *bsp_rezept(int i)
{
	return i < BSP_ANZAHL ? &BSP_REZEPTE[i] : &eigene[(eigene_nr - eigene_n + i - BSP_ANZAHL) % EIGENE_MAX].r;
}

const bsp_rezept_t *rezept_suchen(const char *id)
{
	for (int i = 0; i < bsp_anzahl(); i++)
		if (strcmp(bsp_rezept(i)->id, id) == 0) return bsp_rezept(i);
	return NULL;
}

bsp_rezept_t *bsp_eigenes_neu(const char *titel)
{
	eigenes_t *e = &eigene[eigene_nr % EIGENE_MAX];
	memset(e, 0, sizeof(*e));
	snprintf(e->id, sizeof(e->id), "e-%d", ++eigene_nr);
	if (eigene_n < EIGENE_MAX) eigene_n++;
	snprintf(e->titel, sizeof(e->titel), "%s", titel);
	e->r.id = e->id;
	e->r.titel = e->titel;
	e->r.portionen = 4;
	return &e->r;
}

/* r liegt vorn in eigenes_t. */
void bsp_eigene_zutat(bsp_rezept_t *r, const char *name, const char *menge, float g, int seite)
{
	eigenes_t *e = (eigenes_t *)r;
	if (r->anzahl_zutaten == BSP_ZUTATEN_MAX) return;
	int i = r->anzahl_zutaten++;
	snprintf(e->namen[i], sizeof(e->namen[i]), "%s", name);
	snprintf(e->mengen[i], sizeof(e->mengen[i]), "%s", menge);
	r->zutaten[i] = (bsp_zutat_t){e->namen[i], e->mengen[i], g, seite};
}

void bsp_eigener_schritt(bsp_rezept_t *r, const char *text)
{
	eigenes_t *e = (eigenes_t *)r;
	if (r->anzahl_schritte == BSP_SCHRITTE_MAX) return;
	int i = r->anzahl_schritte++;
	snprintf(e->texte[i], sizeof(e->texte[i]), "%s", text);
	r->schritte[i].text = e->texte[i];
}
