/*
 * Innenleben der Oberfläche, nur für oberflaeche.c und seite_*.c.
 *
 * Jede Seite (seite_t) hat einen Beschreiber seitenart_t: bauen() legt die
 * Objekte an, zeigen() frischt sie aus der Sicht auf (darf nichts
 * verschieben, was sich nicht geändert hat), neu_bauen() sagt, wann ein
 * Wechsel innerhalb derselben Seite einen Neubau braucht, foto, ob ein
 * neues Foto sie neu baut. Was die gezeigte Seite an Objekten und Zustand
 * hält, steht in ansicht; beim Neubau wird es geleert.
 */
#ifndef STYR_OBERFLAECHE_INTERN_H
#define STYR_OBERFLAECHE_INTERN_H

#include "oberflaeche.h"

#define ZELLEN_MAX 10

typedef struct {
	seite_t seite;
	bool gebaut;
	bool mit_bild;            /* Platz für ein Foto */
	bool mit_angebot;
	bool wert_modus;
	bool mit_ziel_frei;
	bool mit_kochen_skala;
	bool platten_modus;
	int anzahl_netze;
	int liste_n;              /* Zeilen der Liste, für Tipps */
	int liste_erste;
	int liste_auswahl;
	int tastatur_klicks;
	int entdecken_modus;
	int entdecken_schritt_nr;
	bool entdecken_hat_schritte;
	uint32_t text_kennung;    /* Prüfsumme des gezeigten Textes */
	/* Aufnehmen */
	bool auf_allein;
	bool auf_nachkochen;
	bool auf_neben;           /* oben im Inhalt steht, was nebenbei läuft */
	int auf_unter;
	int auf_zeilen;
	char auf_treffer[STAND_NAME_MAX];  /* Eingeben: der Treffer mit Fokus */
	int ziel_lage;            /* zuletzt gezeigte Lage zum Ziel, für den Puls */

	lv_obj_t *kopf_titel;
	lv_obj_t *kopf_rechts;
	lv_obj_t *kopf_timer;
	lv_obj_t *kopf_gewicht;
	lv_obj_t *kopf_menue;     /* Aufnehmen: der Wert rechts, öffnet das Menü */
	lv_obj_t *kopf_strich;    /* Fokus unter einem antippbaren Titel */
	lv_obj_t *kopf_pfeil;
	lv_obj_t *hinweis;        /* an der Stelle des Titels, warum etwas nicht ging */
	lv_obj_t *meldung;
	lv_obj_t *akku;
	lv_obj_t *stumm_symbol;
	lv_obj_t *zusatz;
	lv_obj_t *text;
	lv_obj_t *text_box;
	lv_obj_t *bild;
	lv_obj_t *feld;
	lv_obj_t *knopf;          /* der gefüllte Knopf */
	lv_obj_t *nebenknopf;     /* Textaktionen */
	lv_obj_t *drittknopf;
	lv_obj_t *viertknopf;
	lv_obj_t *fuenftknopf;
	lv_obj_t *scroll_daumen;
	lv_obj_t *ring;

	z_zahl_t *gross;          /* die große Zahl mit Einheit */
	z_fuellung_t *fuellung;
	z_zeile_t z_zeilen[ZELLEN_MAX];
	lv_obj_t *entdecken;      /* Textaktion im Kopf von Wiegen */
	lv_obj_t *zahnrad;
	lv_obj_t *griff;          /* unten mittig auf Wiegen: Werkzeuge */
	lv_obj_t *tara;           /* Statusplätze im Kopf von Wiegen */
	lv_obj_t *gehalten;
	lv_obj_t *fuss_links;     /* Textaktion oder Angabe unten links */
	lv_obj_t *fuss_mitte;
	lv_obj_t *fuss_rechts;
	lv_obj_t *status_links;   /* Zweitangaben oben im Inhalt */
	lv_obj_t *status_rechts;
} ansicht_t;

extern ansicht_t ansicht;
/* Das zuletzt mit oberflaeche_bild() gesetzte Foto, NULL: keins. */
extern const lv_image_dsc_t *aktuelles_foto;

typedef struct {
	void (*bauen)(lv_obj_t *s, const sicht_t *si);
	void (*zeigen)(const sicht_t *si);     /* NULL: nichts aufzufrischen */
	bool (*neu_bauen)(const sicht_t *si);  /* NULL: nur beim Seitenwechsel */
	bool foto;                             /* ein neues Foto baut sie neu */
} seitenart_t;

extern const seitenart_t seite_wiegen;
extern const seitenart_t seite_kochen_ziel, seite_kochen_text, seite_vorrat, seite_kochen_beenden;
extern const seitenart_t seite_zu_schwer, seite_laden, seite_akku_leer, seite_aktualisieren, seite_timer_alarm;
extern const seitenart_t seite_werkzeuge, seite_ziel_stellen, seite_zuwiegen, seite_timer, seite_stueck, seite_baecker;
extern const seitenart_t seite_einstellungen, seite_kuerzel, seite_ton, seite_abgleich_leer, seite_abgleich_gewicht,
	seite_abgleich_fertig;
extern const seitenart_t seite_wlan, seite_kennwort, seite_verbinden, seite_adresse, seite_koppelcode, seite_gekoppelt,
	seite_zertifikat, seite_zertifikat_fehler;
extern const seitenart_t seite_auf_bereit, seite_auf_was, seite_auf_namen, seite_auf_eingeben, seite_auf_verb, seite_auf_uhr,
	seite_auf_zutat, seite_auf_zeit, seite_auf_liste, seite_auf_durchsehen, seite_auf_verglichen, seite_auf_menue,
	seite_auf_frage;
extern const seitenart_t seite_entdecken_liste, seite_entdecken_rezept, seite_entdecken_schritt;

/* --- Eingaben (oberflaeche.c) ----------------------------------------------- */

/* Lage zum Ziel zeigen: Wird es gerade erreicht, pulst die Linie. */
void ziel_lage_zeigen(int lage);
/* Die große Zahl antippbar machen: dunkelt beim Druck sofort ab. wiegen:
 * Tara nach der Frist für den Doppeltipp, sonst Tara beim Loslassen. */
void zahl_tippbar(z_zahl_t *z, bool wiegen);

/* --- Gemeinsame Teile (seite_teile.c) --------------------------------------- */

const char *meldung_text(const sicht_t *s);
/* "Glocke 4:32" oder "Glocke Fertig" und seine Farbe. */
uint32_t timer_text(const sicht_t *s, char *aus, size_t n);

/* Ein Hinweis nimmt für 3 s den Platz von Titel und Wert im Kopf ein,
 * eine Zeile oder zwei kleinere. Gibt true zurück, solange er dasteht. Vor
 * dem Rest des Kopfs zeigen: Titel und Werte stehen danach wieder da. */
void hinweis_kopf_bauen(lv_obj_t *s);
bool hinweis_kopf_zeigen(const sicht_t *s);

/* Zeile oder Zelle: Ein Tipp meldet EINGABE_ZEILE mit ansicht.liste_erste + i,
 * solange das kleiner als ansicht.liste_n ist. */
void zeile_tippbar(z_zeile_t *z, int i);
/* Daumen an einer Leiste von oben bis unten: sichtbar von n Zeilen ab
 * erste. Unsichtbar, wenn alles passt. */
void daumen_zeigen(int32_t oben, int32_t hoehe, int erste, int sichtbar, int n);

/* Liste mit drei Zeilen zu 84 px unter dem Titel, Daumen am rechten Rand.
 * Ein Tipp auf eine Zeile meldet EINGABE_ZEILE mit ihrer Nummer in der
 * ganzen Liste, solange sie kleiner als ansicht.liste_n ist. */
void liste_bauen(lv_obj_t *s, const char *titel);
/* Erste sichtbare Zeile, damit auswahl zu sehen ist (auswahl >= n: die
 * letzte Seite). Setzt ansicht.liste_n und den Daumen. */
int liste_fenster(int auswahl, int n);

/* Seite mit einem Wert (Ziel, Bäckerprozente, Stückzählen, Timer,
 * Abgleich): Titel, "Aus" oben rechts (aus_text, NULL: keins), eine
 * Zweitangabe links oben im Inhalt, die Zahl, im Fuß Abbrechen, Minus,
 * Plus und der Knopf. Fokus nach FOKUS_WERT_* aus ablauf.h. Steht
 * ansicht.gross schon, bleibt die Zahl, wo sie ist. */
void wert_seite_bauen(lv_obj_t *s, const char *titel, const char *aus_text, const char *knopf,
                      const char *knopf_laengster);
/* Dieselbe Seite ohne die Zahl und ohne Minus und Plus im Fuß: für Seiten,
 * auf denen sie groß neben der Zahl stehen. */
void wert_rahmen_bauen(lv_obj_t *s, const char *titel, const char *aus_text, const char *knopf,
                       const char *knopf_laengster);
void wert_seite_zeigen(const sicht_t *s, bool zahl_da, bool aus_da);

/* Rechts im Kopf von Entdecken: das Gewicht (antippbar, führt zum Wiegen)
 * ganz rechts, davor ein zweiter Platz (Offline, Minuten des Schritts). */
void entdecken_kopf_bauen(lv_obj_t *s);
void entdecken_kopf_zeigen(const sicht_t *s, const char *zweit, uint32_t zweit_farbe);

/* Text in den Inhalt: eine Zeile fett, darunter bis zwei Zeilen Erklärung
 * (Entdecken ohne Verbindung, Zertifikat abgelehnt). */
void hinweis_bauen(lv_obj_t *s, const char *zeile, const char *erklaerung);

#endif
