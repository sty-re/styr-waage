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

/* Gestaltung "Füllstand" (Wiegen, Kochen, Vorrat, Einstellungen):
 *   Rand links und rechts 40 px, Inhalt 720 px breit
 *   Kopf     y =   0 .. 104  Titel links, ein Platz rechts
 *   Inhalt   y = 104 .. 372  die Zahl, Listen, Text
 *   Fuß      y = 372 .. 448  Textaktionen links, ein gefüllter Knopf rechts
 *   Griff    y = 448 .. 480  nur auf Wiegen: öffnet die Werkzeuge
 *   Füllung  y = 104 .. 480  läuft hinter Inhalt und Fuß, 100 % = 104
 * Jede Seite baut ihre Teile über die Bausteine unten; nichts bewegt sich,
 * wenn sich ein Wert ändert. */
#define Z_RAND 40
#define Z_INHALT_B (BREITE - 2 * Z_RAND) /* 720 */
#define Z_RECHTS (BREITE - Z_RAND)       /* 760 */
#define Z_KOPF_H 104
#define Z_KOPF_GRUNDLINIE 76   /* Titel und Wert rechts im Kopf */
#define Z_KOPF_MITTE 52        /* Mitte der Textaktionen im Kopf */
#define Z_INHALT_Y 104
#define Z_INHALT_H 268
#define Z_FUSS_Y 372
#define Z_FUSS_H 76
#define Z_FUSS_MITTE (Z_FUSS_Y + Z_FUSS_H / 2) /* 410 */
#define Z_GRIFF_Y 448           /* Griff unten auf Wiegen, bis 480 */
#define Z_FUELL_Y Z_INHALT_Y
#define Z_FUELL_H (HOEHE - Z_FUELL_Y)          /* 376 */
#define Z_STATUS_GRUNDLINIE 144 /* Zweitangaben oben im Inhalt (1 / 2, 1,5×) */
#define Z_ZAHL_GRUNDLINIE 344   /* die große Zahl, auf allen Seiten gleich */
#define Z_ZAHL_RECHTS 652       /* rechte Kante der Einerstelle */
#define Z_EINHEIT_X 668         /* Einheit, unabhängig von der Stellenzahl */
#define Z_TITEL_B 400           /* Titel 40..440 */
#define Z_KOPF_RECHTS_X 456     /* Platz rechts im Kopf 456..760 */
#define Z_ZEILE_Y 112           /* erste Listenzeile */
#define Z_ZEILE_H 84
#define Z_ZEILEN 3
#define Z_STRICH 4              /* Fokusstrich unter Textaktionen */
#define Z_STRICH_ABSTAND 12     /* von der Grundlinie bis zum Strich */
#define Z_KNOPF_PAD 44          /* Innenabstand des gefüllten Knopfs */

/* Bisheriges Raster (32 px Rand, Kopf bis 84, Fuß ab 384) für die Seiten,
 * die noch nicht umgestellt sind. */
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
#define FARBE_FUELLUNG 0x0d3a42      /* Füllstand */
#define FARBE_BAND 0x0a2a30          /* gewählte Listenzeile */
#define FARBE_BAND_FUELLUNG 0x0d4650 /* Wert der gewählten Zeile */
#define FARBE_KNOPF_RUHEND 0x3b7c87  /* gefüllter Knopf ohne Fokus */

/* --- Schriftskala (Nunito + einheitlicher Symbolsatz Font Awesome 5) ----- */

/* Füllstand: Zahl ExtraBold 252 (Überlauf 184), Einheit 60, Titel 56 fett,
 * Zeilen und Wert im Kopf 44 (fett für die gewählte Zeile und als zweite
 * Größe langer Titel), Textaktionen und Knopf 34 (styr_aktion_34). */
LV_FONT_DECLARE(styr_zahl_252)
LV_FONT_DECLARE(styr_zahl_184)
LV_FONT_DECLARE(styr_einheit_60)
LV_FONT_DECLARE(styr_titel_56)
LV_FONT_DECLARE(styr_zeile_44)
LV_FONT_DECLARE(styr_zeile_44_fett)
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

/* --- Bausteine der Gestaltung "Füllstand" -------------------------------- */

/* Text in einem festen Kasten: links, rechts oder mittig ausgerichtet, die
 * Grundlinie bei basis. Ein neuer Text verschiebt nichts. */
/* Grundlinie, auf der Großbuchstaben der Schrift mittig um mitte stehen. */
int32_t z_grundlinie_mittig(const lv_font_t *f, int32_t mitte);
lv_obj_t *z_text(lv_obj_t *eltern, const lv_font_t *f, uint32_t farbe, int32_t x, int32_t breite, int32_t basis,
                 lv_text_align_t ausrichtung);

/* Kopf: Titel links ab 40 auf der Kopfgrundlinie, 56 fett; ist er zu
 * lang, 44 fett, dann mit Punkten. breite: Z_TITEL_B neben einem Wert
 * rechts im Kopf, sonst Z_INHALT_B. */
lv_obj_t *z_titel(lv_obj_t *s, int32_t breite);
void z_titel_setzen(lv_obj_t *titel, const char *text);

/* Textaktion: Text ohne Fläche, antippbar über die ganze Höhe der Zone
 * (76 px). Fokus: Akzentfarbe und ein 4-px-Strich unter dem Text. Der
 * Text steht links ab x oder rechts bis x + breite. */
lv_obj_t *z_aktion(lv_obj_t *eltern, const char *text, int32_t x, int32_t breite, int32_t mitte_y, bool rechts,
                   eingabe_t e, int wert);
void z_aktion_text(lv_obj_t *aktion, const char *text);
void z_aktion_farbe(lv_obj_t *aktion, uint32_t farbe);
void z_aktion_fokus(lv_obj_t *aktion, bool fokus);
/* Text, Ruhefarbe und Fokus auf einmal (Fokus: Akzent und Strich). */
void z_aktion_zeigen(lv_obj_t *aktion, const char *text, uint32_t farbe, bool fokus);
lv_obj_t *z_aktion_label(lv_obj_t *aktion);
/* Andere Schrift, etwa für Minus und Plus; Mitte und Strich bleiben. */
void z_aktion_schrift(lv_obj_t *aktion, const lv_font_t *f);

/* Der eine gefüllte Knopf rechts im Fuß, so breit wie sein längster Text.
 * Ohne Fokus gedämpft (der Knopf tut dann etwas anderes). */
lv_obj_t *z_knopf(lv_obj_t *s, const char *text, const char *laengster, eingabe_t e, int wert);

/* Die große Zahl: rechtsbündig in festen Ziffernzellen bis Z_ZAHL_RECHTS,
 * die Einheit fest ab Z_EINHEIT_X, beide auf derselben Grundlinie. Passt
 * der Text nicht in 252 px, steht er kleiner (184 px) an derselben Kante.
 * Neu gezeichnet werden nur die Zellen, die sich ändern. */
typedef struct {
	lv_obj_t *obj;
	lv_obj_t *einheit;
	lv_obj_t *strich;      /* Fokus */
	char text[24];
	const lv_font_t *schrift;
	uint32_t farbe;
	int32_t basis;
	bool gedrueckt;
} z_zahl_t;

z_zahl_t *z_zahl_bauen(lv_obj_t *s, int32_t basis);
void z_zahl_setzen(z_zahl_t *z, const char *text, const char *einheit);
void z_zahl_farbe(z_zahl_t *z, uint32_t farbe);
void z_zahl_fokus(z_zahl_t *z, bool fokus);
/* Druck auf die Zahl sofort zeigen (abgedunkelt), bis z_zahl_druck(false). */
void z_zahl_druck(z_zahl_t *z, bool gedrueckt);

/* Der Füllstand: dunkles Petrol von unten bis zum Wert, mit 3-px-Linie
 * als Oberfläche. 100 % ist die Unterkante des Kopfs. Über dem Ziel wird
 * die Linie zur Warnfarbe. Neu gezeichnet wird nur der Streifen zwischen
 * altem und neuem Stand. */
typedef struct {
	lv_obj_t *obj;
	int32_t y;             /* Oberfläche, HOEHE: leer */
	bool warnung;
} z_fuellung_t;

z_fuellung_t *z_fuellung_bauen(lv_obj_t *s);
void z_fuellung_setzen(z_fuellung_t *f, float anteil, bool warnung);

/* Listenzeile über die volle Breite, 84 px hoch. Gewählt: Band, das links
 * bis zum Wert gefüllt ist, wenn die Einstellung einen Bereich hat; Name
 * fett. Beim Bearbeiten steht unter dem Wert der Fokusstrich. */
typedef struct {
	lv_obj_t *zeile;
	lv_obj_t *fuellung;
	lv_obj_t *name;
	lv_obj_t *wert;
	lv_obj_t *strich;
} z_zeile_t;

void z_zeile_bauen(lv_obj_t *s, z_zeile_t *z, int32_t y, eingabe_t e, int wert);
/* anteil < 0: ohne Bereich. */
void z_zeile_setzen(z_zeile_t *z, const char *name, const char *wert, bool gewaehlt, float anteil, bool bearbeiten,
                    uint32_t wertfarbe);

/* Lage und Breite nur bei einer Änderung setzen. */
void breite_setzen(lv_obj_t *o, int32_t b);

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
