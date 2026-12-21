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

#define LISTEN_ZEILEN 4
#define BILD_B 320 /* Foto im Kochschritt und in den Schritten von Entdecken */
#define BILD_H 240

typedef struct {
	seite_t seite;
	bool gebaut;
	bool mit_bild;
	bool mit_angebot;
	bool wert_modus;
	bool mit_ziel_frei;
	bool mit_stueck;
	bool mit_baecker;
	bool mit_timer_laeuft;
	bool mit_kochen_skala;
	int anzahl_netze;
	int liste_erste;
	int tastatur_klicks;
	int entdecken_modus;
	int entdecken_schritt_nr;
	bool entdecken_hat_schritte;
	char zahl_text[32];
	char einheit_text[16];

	lv_obj_t *kopf_titel;
	lv_obj_t *kopf_rechts;
	lv_obj_t *kopf_timer;
	lv_obj_t *kopf_gewicht;
	lv_obj_t *meldung;
	lv_obj_t *akku;
	lv_obj_t *stumm_symbol;
	lv_obj_t *zahl;
	lv_obj_t *einheit;
	lv_obj_t *zusatz;
	lv_obj_t *zusatz2;
	lv_obj_t *ziel_soll;
	lv_obj_t *ziel_rest;
	lv_obj_t *text;
	lv_obj_t *text_box;
	lv_obj_t *bild;
	lv_obj_t *feld;
	lv_obj_t *fehler;
	lv_obj_t *knopf;
	lv_obj_t *nebenknopf;
	lv_obj_t *drittknopf;
	lv_obj_t *viertknopf;
	lv_obj_t *fuenftknopf;
	lv_obj_t *scroll_daumen;
	balken_t balken;
	listen_zeile_t zeilen[10];
	lv_obj_t *wahl_knoepfe[5];

	/* Gestaltung "Füllstand" */
	z_zahl_t *gross;          /* die große Zahl mit Einheit */
	z_fuellung_t *fuellung;
	z_zeile_t z_zeilen[Z_ZEILEN];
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
	bool mit_bild_platz;      /* Kochschritt: Platz für ein Foto */
	uint32_t text_kennung;    /* Kochschritt: Prüfsumme des gezeigten Textes */
	bool platten_modus;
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
extern const seitenart_t seite_entdecken_liste, seite_entdecken_rezept, seite_entdecken_schritt;

/* --- Eingaben (oberflaeche.c) ----------------------------------------------- */

/* Tipp auf die Zahl im Wiegen: einfach Tara, doppelt das Kürzel. */
void zahl_getippt_wiegen(lv_event_t *ev);
/* Die große Zahl antippbar machen: dunkelt beim Druck sofort ab. wiegen:
 * Tara nach der Frist für den Doppeltipp, sonst Tara beim Loslassen. */
void zahl_tippbar(z_zahl_t *z, bool wiegen);

/* --- Bausteine (seite_teile.c) ---------------------------------------------- */

/* Text an einer Grundlinie: mittig um x, links ab x, rechts bis x. */
void text_mittig(lv_obj_t *l, int32_t mitte_x, int32_t basis);
void text_links(lv_obj_t *l, int32_t x, int32_t basis);
void text_rechts(lv_obj_t *l, int32_t rechts_x, int32_t basis);
/* Zahl und Einheit auf einer Grundlinie; setzt nur, was sich geändert hat. */
void zahl_einheit_mittig(lv_obj_t *zahl, lv_obj_t *einheit, const char *z, const char *e, int32_t mitte_x,
                         int32_t basis);
void zahl_einheit_links(lv_obj_t *zahl, lv_obj_t *einheit, const char *z, const char *e, int32_t x, int32_t basis);
const char *meldung_text(const sicht_t *s);
void scroll_leiste_bauen(lv_obj_t *s);
void scroll_leiste_setzen(int erste, int sichtbar, int gesamt);
/* Kopf rechts: laufender Timer, davor rechts_text. */
void kopf_meta_zeigen(const sicht_t *s, const char *rechts_text);
/* Fußzeile: gefüllter Knopf rechts (ansicht.knopf), zweiter links
 * (ansicht.nebenknopf). */
void fuss_primaer(lv_obj_t *s, const char *text, int32_t min_b, eingabe_t e, int wert);
void fuss_sekundaer(lv_obj_t *s, const char *text, int32_t min_b, uint32_t farbe, eingabe_t e, int wert);
/* Häkchen, Titel und Name in der Mitte (Gekoppelt, Abgeglichen). */
void fertig_bauen(lv_obj_t *s, const char *was, const char *name);

#endif
