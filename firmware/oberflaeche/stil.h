/*
 * Farben, Schriften und Bausteine der Oberfläche.
 *
 * Die Farben sind die dunkle Fassung von Styr (app/src/app.css und
 * lib/akzente.ts im Styr-Repo): Petrol #6ccfdd als Akzent, Schrift
 * #f2f2f7 auf Schwarz, Schrift auf dem Akzent #1c1c1e. Die zweite
 * Schriftfarbe ist heller als in der App (#c2c2c9 statt #98989f), weil
 * die Waage aus 1,5 m gelesen wird; so steht sie auch im Konzept.
 *
 * Gestaltung: je Seite genau ein Blickfang, ein gefüllter Knopf, sonst
 * nur Schrift und Abstand. Keine Rahmen, keine Flächen, keine Schatten.
 */
#ifndef STYR_STIL_H
#define STYR_STIL_H

#include "lvgl.h"
#include "ablauf.h"

#define BREITE 800
#define HOEHE 480
#define RAND 40          /* links und rechts */
#define RAND_OBEN 28

#define FARBE_GRUND 0x000000
#define FARBE_TEXT 0xf2f2f7
#define FARBE_ZWEIT 0xc2c2c9
#define FARBE_DRITT 0x8e8e93
#define FARBE_SPUR 0x303030     /* #2c2c2e der App, in RGB565 sonst grünstichig */
#define FARBE_AKZENT 0x6ccfdd
#define FARBE_AUF_AKZENT 0x1c1c1e
#define FARBE_WARNUNG 0xffab4d   /* --signal-knapp, dunkle Fassung */
#define FARBE_RUHEND 0x303030
#define FARBE_RUHEND_INHALT 0x8e8e93
#define FARBE_GEDRUECKT 0x3a3a3c

LV_FONT_DECLARE(styr_zahl_200)
LV_FONT_DECLARE(styr_zahl_112)
LV_FONT_DECLARE(styr_titel_64)
LV_FONT_DECLARE(styr_text_44)
LV_FONT_DECLARE(styr_knopf_40)
LV_FONT_DECLARE(styr_klein_32)

#define MINUS "\xE2\x88\x92"   /* U+2212, echtes Minus vor negativen Zahlen */

typedef void (*oberflaeche_ereignis_fn)(void *ctx, eingabe_t e, int wert, const char *text);

/* Wohin Tipps gehen. Gesetzt von oberflaeche_start(). */
void stil_ziel(oberflaeche_ereignis_fn fn, void *ctx);
void stil_ereignis(eingabe_t e, int wert, const char *text);

lv_obj_t *seite_neu(void);
lv_obj_t *text_neu(lv_obj_t *eltern, const lv_font_t *schrift, uint32_t farbe, const char *text);
/* Setzt den Text nur, wenn er sich geändert hat (kein Neuzeichnen). */
void text_setzen(lv_obj_t *l, const char *text);
void farbe_setzen(lv_obj_t *l, uint32_t farbe);

/* Der eine gefüllte Knopf einer Seite. */
lv_obj_t *knopf_voll(lv_obj_t *eltern, const char *text, eingabe_t e, int wert);
void knopf_aktiv(lv_obj_t *knopf, bool aktiv);
/* Schrift in der Akzentfarbe, Trefffläche mindestens 64 px hoch. */
lv_obj_t *knopf_text(lv_obj_t *eltern, const char *text, eingabe_t e, int wert);
/* Macht ein Objekt antippbar. */
void antippbar(lv_obj_t *o, eingabe_t e, int wert);

/* Zahl mit echtem Minus, ohne Tausenderpunkt. */
void gramm_text(char *aus, size_t n, int32_t g);
/* Zeit als m:ss oder h:mm:ss. */
void zeit_text(char *aus, size_t n, int32_t ms);

/* Höhe von der Oberkante bis zur Grundlinie. */
int32_t grundlinie(const lv_font_t *f);
/* Breite eines Texts in einer Schrift. */
int32_t textbreite(const char *text, const lv_font_t *f);

#endif
