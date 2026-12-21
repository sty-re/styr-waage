/*
 * Gestaltungssystem der Styr-Waage (800 x 480, 4,3 Zoll, ~217 ppi).
 *
 * Grundraster: 8 px. Rand links/rechts 32 px (Inhaltsbreite 736 px).
 * Feste Zonen auf strukturierten Seiten:
 *   Kopfzeile   y =   0 ..  84  (Trennlinie bei y = 84)
 *   Inhalt      y =  85 .. 376  (291 px, z. B. 4 Zeilen zu 72 px)
 *   Fußzeile    y = 384 .. 460  (Knöpfe 76 px hoch, Radius 12 px)
 *
 * Eine Akzentfarbe (Petrol #6ccfdd), dunkler Grund (#000000), Warnung
 * (#ffab4d). Keine Karten, keine Rahmen, keine Pillen, keine Verläufe,
 * keine Schatten. Gliederung durch Schrift, Abstand und feine Linien.
 */
#ifndef STYR_STIL_H
#define STYR_STIL_H

#include "lvgl.h"
#include "ablauf.h"

/* --- Raster und Zonen ---------------------------------------------------- */

#define BREITE 800
#define HOEHE 480
#define RASTER 8
#define RAND 32
#define INHALT_B (BREITE - 2 * RAND) /* 736 */

#define KOPF_H 84
#define INHALT_Y 85
#define INHALT_H 291
#define ZEILE_H 72
#define FUSS_Y 384
#define KNOPF_H 76
#define KNOPF_R 12
#define KNOPF_ABSTAND 16

/* --- Farben (RGB565-neutral für Grautöne) -------------------------------- */

#define FARBE_GRUND 0x000000
#define FARBE_ZEILE_AKTIV 0x101010
#define FARBE_FLAECHE 0x181818
#define FARBE_LINIE 0x292929
#define FARBE_SPUR 0x292929
#define FARBE_GEDRUECKT 0x393939
#define FARBE_RUHEND 0x292929
#define FARBE_RUHEND_INHALT 0x8e8e93
#define FARBE_TEXT 0xf5f5f7
#define FARBE_ZWEIT 0xc2c2c9
#define FARBE_DRITT 0x8e8e93
#define FARBE_AKZENT 0x6ccfdd
#define FARBE_AKZENT_AKTIV 0x52b5c4
#define FARBE_AUF_AKZENT 0x101416
#define FARBE_WARNUNG 0xffab4d

/* --- Schriftskala (Nunito + einheitlicher Symbolsatz Font Awesome 5) ----- */

LV_FONT_DECLARE(styr_zahl_200)
LV_FONT_DECLARE(styr_zahl_112)
LV_FONT_DECLARE(styr_titel_48)
LV_FONT_DECLARE(styr_text_36)
LV_FONT_DECLARE(styr_aktion_34)
LV_FONT_DECLARE(styr_klein_28)

#define MINUS "\xE2\x88\x92"   /* U+2212, echtes Minus vor negativen Zahlen */
#define MITTELPUNKT "\xC2\xB7" /* U+00B7, ruhiger Trennpunkt */
#define MAL "\xC3\x97"         /* U+00D7, Skalierung 1,5x */

typedef void (*oberflaeche_ereignis_fn)(void *ctx, eingabe_t e, int wert, const char *text);

void stil_ziel(oberflaeche_ereignis_fn fn, void *ctx);
void stil_ereignis(eingabe_t e, int wert, const char *text);

/* --- Grundbausteine ------------------------------------------------------ */

lv_obj_t *seite_neu(void);
lv_obj_t *flaeche_neu(lv_obj_t *eltern, int32_t x, int32_t y, int32_t b, int32_t h, uint32_t farbe, int32_t radius);
lv_obj_t *linie_neu(lv_obj_t *eltern, int32_t x, int32_t y, int32_t b, int32_t h);
lv_obj_t *text_neu(lv_obj_t *eltern, const lv_font_t *schrift, uint32_t farbe, const char *text);
void text_setzen(lv_obj_t *l, const char *text);
void farbe_setzen(lv_obj_t *l, uint32_t farbe);
void bg_setzen(lv_obj_t *o, uint32_t farbe);
void sichtbar_setzen(lv_obj_t *o, bool ja);
/* Wie die Setzer von LVGL, aber nur bei einer Änderung: LVGL zeichnet ein
 * Objekt neu, sobald ein Stil gesetzt wird, auch mit demselben Wert. In
 * zeigen() immer diese benutzen. */
void schrift_setzen(lv_obj_t *l, const lv_font_t *schrift);
void zeilenabstand_setzen(lv_obj_t *l, int32_t px);
void foto_setzen(lv_obj_t *bild, const lv_image_dsc_t *foto);
void antippbar(lv_obj_t *o, eingabe_t e, int wert);

/* --- Gemeinsame Zonen-Bausteine ------------------------------------------ */

/* Kopfzeile (y = 0..84) mit Titel links (weicht bei langen Namen auf 34 px
 * aus) und optionaler Trennlinie bei y = 84. */
lv_obj_t *kopf_titel(lv_obj_t *seite, const char *text, int32_t max_breite, bool mit_linie);
void kopf_titel_setzen(lv_obj_t *titel, const char *text, int32_t max_breite);

/* Schaltflächen (alle 76 px hoch, Radius 12 px, niemals pillenförmig). */
lv_obj_t *knopf_primaer(lv_obj_t *eltern, const char *text, int32_t min_breite, eingabe_t e, int wert);
lv_obj_t *knopf_sekundaer(lv_obj_t *eltern, const char *text, int32_t min_breite, uint32_t textfarbe, eingabe_t e, int wert);
void knopf_text_setzen(lv_obj_t *knopf, const char *text);
void knopf_aktiv(lv_obj_t *knopf, bool aktiv);
/* Sichtbarer Fokus für die Bedienung mit dem Drehknopf. */
void knopf_fokus(lv_obj_t *knopf, bool fokus, bool primaer);

/* Listen-Zeile (72 px hoch) mit linker Fokus-Leiste (4 px Akzent) und feiner
 * unterer Trennlinie. Keine Kästen, keine Karten. */
typedef struct {
	lv_obj_t *zeile;
	lv_obj_t *balken;
	lv_obj_t *name;
	lv_obj_t *wert;
	lv_obj_t *winkel;
} listen_zeile_t;

void zeile_bauen(lv_obj_t *eltern, listen_zeile_t *z, int32_t x, int32_t y, int32_t breite, bool mit_winkel,
                 eingabe_t e, int wert);
void zeile_fokus(listen_zeile_t *z, bool fokus, uint32_t wertfarbe);
/* Zeile als leiser Hinweis ("Noch leer", "Suche läuft"): ohne Fokus, alles
 * in FARBE_DRITT. */
void zeile_hinweis(listen_zeile_t *z);

/* Präzisions-Fortschrittsbalken über volle Breite (mit optionalem Überlauf). */
typedef struct {
	lv_obj_t *spur;
	lv_obj_t *fuellung;
	lv_obj_t *ueber;
	int32_t breite;
	int32_t hoehe;
} balken_t;

void balken_bauen(lv_obj_t *eltern, balken_t *b, int32_t x, int32_t y, int32_t breite, int32_t hoehe, bool mit_skala);
void balken_setzen(balken_t *b, float anteil, bool ueber_ziel);

/* --- Text- und Maßhelfer ------------------------------------------------- */

void gramm_text(char *aus, size_t n, int32_t g);
void zeit_text(char *aus, size_t n, int32_t ms);
void ziel_gramm_text(char *aus, size_t n, const char *vor, float g);
int32_t grundlinie(const lv_font_t *f);
int32_t textbreite(const char *text, const lv_font_t *f);

/* Gesten-Erkennung (Wischen links/rechts/oben/unten) auf einer Seite.
 * Gibt true zurück, wenn die letzte Berührung eine Wischgeste war. */
void gesten_aktivieren(lv_obj_t *seite);
bool gesten_war_wischen(void);

#endif
