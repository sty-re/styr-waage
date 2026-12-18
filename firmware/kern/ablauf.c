#include "ablauf.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define ANZEIGE_FERTIG_MS 3000u
#define VERLASSEN_MS 3000u
#define MELDUNG_NACH_MS 10000u
#define ZUSTAND_ABSTAND_MS 60000u
#define ANGEBOT_RUECKMELDUNG_MS 2000u

enum { ZEILE_HELLIGKEIT, ZEILE_SCHLAFEN, ZEILE_WLAN, ZEILE_ABGLEICH, ZEILE_FASSUNG };

static bool ota_angebot_neuer(const ablauf_t *a);

/* Die Zeile "Fassung" ist nur wählbar, wenn eine neuere bereitliegt. */
static int zeilen_einstellungen(const ablauf_t *a)
{
	return ota_angebot_neuer(a) ? ZEILE_FASSUNG + 1 : ZEILE_FASSUNG;
}

static bool vorbei(uint32_t jetzt, uint32_t seit, uint32_t dauer)
{
	return (uint32_t)(jetzt - seit) >= dauer;
}

static void befehl(ablauf_t *a, befehl_t b)
{
	if (a->anzahl_befehle == ABLAUF_BEFEHLE_MAX) return;
	a->befehle[(a->befehl_kopf + a->anzahl_befehle) % ABLAUF_BEFEHLE_MAX] = b;
	a->anzahl_befehle++;
}

bool ablauf_befehl(ablauf_t *a, befehl_t *aus)
{
	if (a->anzahl_befehle == 0) return false;
	*aus = a->befehle[a->befehl_kopf];
	a->befehl_kopf = (a->befehl_kopf + 1) % ABLAUF_BEFEHLE_MAX;
	a->anzahl_befehle--;
	return true;
}

static void kopieren(char *ziel, size_t groesse, const char *quelle)
{
	snprintf(ziel, groesse, "%s", quelle ? quelle : "");
}

void ablauf_start(ablauf_t *a, waage_t *w, postausgang_t *p, const einstellungen_t *e, const char *fassung,
                  const char *platine, bool gekoppelt, const char *adresse, uint32_t jetzt_ms)
{
	memset(a, 0, sizeof(*a));
	a->waage = w;
	a->post = p;
	a->einst = *e;
	kopieren(a->fassung, sizeof(a->fassung), fassung);
	kopieren(a->platine, sizeof(a->platine), platine);
	a->gekoppelt = gekoppelt;
	kopieren(a->adresse, sizeof(a->adresse), adresse && adresse[0] ? adresse : "http://");
	a->jetzt_ms = jetzt_ms;
	a->seite = SEITE_WIEGEN;
	a->menue = SEITE_WIEGEN;
	a->aktiv_ms = jetzt_ms;
	a->beruehrt_ms = jetzt_ms;
	a->kanal_weg_ms = jetzt_ms;
	a->akku = 100;
	a->abgleich_g = 1000;
	drossel_start(&a->drossel);
}

/* --- Zustand ------------------------------------------------------- */

static bool kochen_aktiv(const ablauf_t *a)
{
	return a->stand_da && a->stand.kochen_da;
}

static int32_t vorrat_rest(const ablauf_t *a)
{
	return a->stand.vorrat.rest_ms - (int32_t)(a->jetzt_ms - a->stand_ms);
}

static bool vorrat_aktiv(const ablauf_t *a)
{
	return a->stand_da && a->stand.vorrat_da && vorrat_rest(a) > 0;
}

static bool zutat_erledigt(const ablauf_t *a, int i)
{
	return a->stand.kochen.wiegen[i].erledigt || a->lokal_erledigt[i];
}

/* Erste offene Zutat ab i, reihum. -1, wenn alle erledigt sind. */
static int offene_zutat(const ablauf_t *a, int ab)
{
	int n = a->stand.kochen.anzahl_wiegen;
	for (int k = 0; k < n; k++) {
		int i = (ab + k) % n;
		if (!zutat_erledigt(a, i)) return i;
	}
	return -1;
}

static seite_t bestimmen(const ablauf_t *a)
{
	if (a->ende == ENDE_LADEN) return SEITE_LADEN;
	if (a->ende == ENDE_AKKU_LEER) return SEITE_AKKU_LEER;
	if (a->waage->ueberlast) return SEITE_ZU_SCHWER;
	if (a->ota_laeuft) return SEITE_AKTUALISIEREN;
	if (a->menue != SEITE_WIEGEN) return a->menue;
	if (vorrat_aktiv(a)) return SEITE_VORRAT;
	if (kochen_aktiv(a)) {
		/* Nach "weiter" bleibt die Seite stehen, bis Styr blättert. */
		if (a->seite_verlassen && (a->seite == SEITE_KOCHEN_ZIEL || a->seite == SEITE_KOCHEN_TEXT)) return a->seite;
		return offene_zutat(a, 0) >= 0 ? SEITE_KOCHEN_ZIEL : SEITE_KOCHEN_TEXT;
	}
	return SEITE_WIEGEN;
}

static void melden(ablauf_t *a, size_t (*bau)(char *, size_t, const char *, int), int seite)
{
	char id[MELDUNG_ID_LAENGE + 1], m[MELDUNG_MAX];
	post_id(a->post, id);
	size_t n = bau(m, sizeof(m), id, seite);
	post_anhaengen(a->post, id, m, n, a->jetzt_ms);
}

static bool verbunden_mit_styr(const ablauf_t *a)
{
	return a->gekoppelt && a->kanal_verbunden && !a->post->nicht_gekoppelt && a->zertifikat == ZERTIFIKAT_GUT;
}

static void angebot_senden(ablauf_t *a, const char *auftrag)
{
	char id[MELDUNG_ID_LAENGE + 1], m[MELDUNG_MAX];
	post_id(a->post, id);
	size_t n = meldung_angebot(m, sizeof(m), id, a->waage->gramm, auftrag);
	post_anhaengen(a->post, id, m, n, a->jetzt_ms);
	a->angebot_wartet = false;
	a->angebot_gesendet = true;
	a->angebot_ms = a->jetzt_ms;
}

/* --- Aus und am Kabel ---------------------------------------------- */

static void ganz_aus(ablauf_t *a)
{
	if (a->aus_befohlen) return;
	a->aus_befohlen = true;
	befehl(a, BEFEHL_SICHERN_NULLPUNKT);
	befehl(a, BEFEHL_AUSSCHALTEN);
}

static void am_kabel_schlafen(ablauf_t *a)
{
	a->ende = ENDE_KEIN;
	a->am_kabel = true;
	a->nachts_wach = false;
	a->menue = SEITE_WIEGEN;
	a->brutto_ref = a->waage->brutto_g;
	a->schlaf_seit_ms = a->jetzt_ms;
	if (!a->schlaeft) {
		a->schlaeft = true;
		befehl(a, BEFEHL_SICHERN_NULLPUNKT);
		befehl(a, BEFEHL_SCHLAFEN);
	}
}

/* Aus: ohne USB wirklich aus, am Kabel erst den Ladezustand zeigen
 * (zeigen = false: gleich schlafen, etwa nach 12 h Schlaf). */
static void ausschalten(ablauf_t *a, bool zeigen)
{
	if (!a->usb) {
		ganz_aus(a);
		return;
	}
	if (!zeigen) {
		am_kabel_schlafen(a);
		return;
	}
	if (a->schlaeft || a->nachts_wach) {
		a->schlaeft = false;
		a->nachts_wach = false;
		befehl(a, BEFEHL_WECKEN);
	}
	if (a->ota_laeuft) {
		a->ota_laeuft = false;
		befehl(a, BEFEHL_AKTUALISIEREN_ABBRECHEN);
	}
	a->menue = SEITE_WIEGEN;
	a->ende = ENDE_LADEN;
	a->ende_ms = a->jetzt_ms;
	a->seite = bestimmen(a);
}

void ablauf_am_kabel_gestartet(ablauf_t *a)
{
	ausschalten(a, true);
}

static void zustand_senden(ablauf_t *a)
{
	char m[MELDUNG_MAX];
	size_t n = meldung_zustand(m, sizeof(m), a->akku, a->laedt, a->fassung, a->platine, a->rssi);
	post_anhaengen(a->post, "", m, n, a->jetzt_ms);
	a->zustand_ms = a->jetzt_ms;
	a->zustand_faellig = false;
}

/* --- Kochschritt ---------------------------------------------------- */

static void zutat_waehlen(ablauf_t *a, int i)
{
	a->zutat = i;
	waage_tara(a->waage);
}

static void kochen_weiter(ablauf_t *a)
{
	stand_kochen_t *k = &a->stand.kochen;
	if (a->seite == SEITE_KOCHEN_ZIEL && a->zutat >= 0 && a->zutat < k->anzahl_wiegen &&
	    !zutat_erledigt(a, a->zutat)) {
		char id[MELDUNG_ID_LAENGE + 1], m[MELDUNG_MAX];
		post_id(a->post, id);
		size_t n = meldung_gewogen(m, sizeof(m), id, k->wiegen[a->zutat].id, a->waage->gramm);
		post_anhaengen(a->post, id, m, n, a->jetzt_ms);
		a->lokal_erledigt[a->zutat] = true;
		int naechste = offene_zutat(a, a->zutat + 1);
		if (naechste >= 0) {
			zutat_waehlen(a, naechste);
			return;
		}
	}
	melden(a, meldung_weiter, k->seite);
	a->seite_verlassen = true;
	a->verlassen_ms = a->jetzt_ms;
}

/* --- Einstellungen und Einrichten ------------------------------------ */

static void menue_oeffnen(ablauf_t *a, seite_t s)
{
	a->menue = s;
	a->auswahl = 0;
	a->wert_aendern = false;
	a->fehler[0] = '\0';
	a->beschaeftigt = false;
	if (s == SEITE_WLAN) {
		a->suche_laeuft = true;
		befehl(a, BEFEHL_WLAN_SUCHEN);
	}
	if (s == SEITE_ABGLEICH_LEER) a->waage->abgleich_null_da = false;
	if (s == SEITE_GEKOPPELT || s == SEITE_ABGLEICH_FERTIG) a->fertig_ms = a->jetzt_ms;
}

static void wert_aendern(ablauf_t *a, int zeile, int schritte)
{
	einstellungen_t *e = &a->einst;
	if (zeile == ZEILE_HELLIGKEIT) {
		int h = e->helligkeit + 10 * schritte;
		if (h < 10) h = 10;
		if (h > 100) h = 100;
		e->helligkeit = (uint8_t)h;
		befehl(a, BEFEHL_HELLIGKEIT);
	} else if (zeile == ZEILE_SCHLAFEN) {
		int m = e->schlaf_min + schritte;
		if (m < 1) m = 1;
		if (m > 30) m = 30;
		e->schlaf_min = (uint8_t)m;
	} else {
		return;
	}
	befehl(a, BEFEHL_SICHERN_EINSTELLUNGEN);
}

static void einstellungen_zeile(ablauf_t *a, int zeile)
{
	a->auswahl = zeile;
	if (zeile == ZEILE_WLAN) menue_oeffnen(a, SEITE_WLAN);
	else if (zeile == ZEILE_ABGLEICH) menue_oeffnen(a, SEITE_ABGLEICH_LEER);
	else if (zeile == ZEILE_FASSUNG) {
		/* Bestätigt: laden, sobald die Platte leer ist und niemand kocht. */
		if (!ota_angebot_neuer(a)) return;
		a->ota_gewuenscht = true;
		a->ota_spaeter = false;
		a->menue = SEITE_WIEGEN;
	} else a->wert_aendern = !a->wert_aendern;
}

static void netz_waehlen(ablauf_t *a, int i)
{
	if (i < 0 || i >= a->anzahl_netze) return;
	kopieren(a->ssid, sizeof(a->ssid), a->netze[i].ssid);
	a->kennwort[0] = '\0';
	if (a->netze[i].offen) {
		a->menue = SEITE_VERBINDEN;
		a->beschaeftigt = true;
		a->fehler[0] = '\0';
		befehl(a, BEFEHL_WLAN_VERBINDEN);
	} else {
		menue_oeffnen(a, SEITE_KENNWORT);
	}
}

static void abgleich_fehler(ablauf_t *a, abgleich_ergebnis_t r)
{
	switch (r) {
	case ABGLEICH_UNRUHIG: kopieren(a->fehler, sizeof(a->fehler), "Die Waage ist noch unruhig"); break;
	case ABGLEICH_ZU_LEICHT:
		snprintf(a->fehler, sizeof(a->fehler), "Aufgelegt sind nicht %d g", a->abgleich_g);
		break;
	case ABGLEICH_BEREICH: kopieren(a->fehler, sizeof(a->fehler), "500 g bis 5 kg"); break;
	case ABGLEICH_OHNE_NULL: menue_oeffnen(a, SEITE_ABGLEICH_LEER); break;
	default: break;
	}
}

static void abgleich_aendern(ablauf_t *a, int schritte)
{
	int g = a->abgleich_g + 100 * schritte;
	if (g < (int)WAAGE_ABGLEICH_MIN_G) g = (int)WAAGE_ABGLEICH_MIN_G;
	if (g > (int)WAAGE_ABGLEICH_MAX_G) g = (int)WAAGE_ABGLEICH_MAX_G;
	a->abgleich_g = g;
	a->fehler[0] = '\0';
}

static void zertifikat_vergessen(ablauf_t *a)
{
	if (a->ca_bestaetigt || a->abdruck[0]) befehl(a, BEFEHL_ZERTIFIKAT_VERWERFEN);
	a->ca_bestaetigt = false;
	a->abdruck[0] = '\0';
}

static void menue_schliessen(ablauf_t *a)
{
	switch (a->menue) {
	case SEITE_WLAN:
	case SEITE_ADRESSE:
	case SEITE_ABGLEICH_LEER:
	case SEITE_ABGLEICH_GEWICHT: menue_oeffnen(a, SEITE_EINSTELLUNGEN); break;
	case SEITE_KENNWORT:
	case SEITE_VERBINDEN: menue_oeffnen(a, SEITE_WLAN); break;
	case SEITE_KOPPELCODE:
		zertifikat_vergessen(a);
		menue_oeffnen(a, SEITE_ADRESSE);
		break;
	default: a->menue = SEITE_WIEGEN; break;
	}
}

/* --- Eingaben ------------------------------------------------------- */

void ablauf_eingabe(ablauf_t *a, eingabe_t e, int wert, const char *text)
{
	if (a->aus_befohlen || a->ende == ENDE_AKKU_LEER) return;
	bool knopf = e == EINGABE_KNOPF || e == EINGABE_KNOPF_LANG || e == EINGABE_KNOPF_AUS;
	/* Am Kabel schaltet nur der Knopf ein. */
	if (a->am_kabel && !knopf) return;
	a->am_kabel = false;
	a->aktiv_ms = a->jetzt_ms;
	a->beruehrt_ms = a->jetzt_ms;
	if (a->ende == ENDE_LADEN) {
		/* Wer während der Ladeanzeige etwas tut, will die Waage benutzen. */
		a->ende = ENDE_KEIN;
		a->seite = bestimmen(a);
		return;
	}
	if (a->schlaeft || a->nachts_wach) {
		/* Wer die Waage weckt, will nicht zugleich Tara drücken. Nachts
		 * zum Aktualisieren geweckt, ist die Anzeige noch aus. */
		a->schlaeft = false;
		a->nachts_wach = false;
		befehl(a, BEFEHL_WECKEN);
		if (a->ota_laeuft) {
			a->ota_laeuft = false;
			befehl(a, BEFEHL_AKTUALISIEREN_ABBRECHEN);
		}
		return;
	}
	if (a->ota_laeuft) {
		/* Wer während des Ladens drückt, will wiegen: abbrechen, und der
		 * Wunsch vom Gerät gilt nicht mehr. */
		a->ota_laeuft = false;
		a->ota_gewuenscht = false;
		befehl(a, BEFEHL_AKTUALISIEREN_ABBRECHEN);
		return;
	}
	if (e == EINGABE_BERUEHRT) return;
	if (e == EINGABE_KNOPF_AUS) {
		ausschalten(a, true);
		return;
	}

	a->seite = bestimmen(a);
	switch (a->seite) {
	case SEITE_WIEGEN:
		if (e == EINGABE_KNOPF || e == EINGABE_TARA) waage_tara(a->waage);
		else if ((e == EINGABE_KNOPF_LANG || e == EINGABE_ANBIETEN) && verbunden_mit_styr(a)) {
			if (a->waage->stabil) angebot_senden(a, NULL);
			else a->angebot_wartet = true;
			a->vorrat_auftrag[0] = '\0';
		} else if (e == EINGABE_EINSTELLUNGEN) menue_oeffnen(a, SEITE_EINSTELLUNGEN);
		break;

	case SEITE_KOCHEN_ZIEL:
		if (e == EINGABE_KNOPF || e == EINGABE_WEITER) kochen_weiter(a);
		else if (e == EINGABE_TARA) waage_tara(a->waage);
		else if (e == EINGABE_ZURUECK) melden(a, meldung_zurueck, a->stand.kochen.seite);
		else if (e == EINGABE_DREHEN && a->stand.kochen.anzahl_wiegen > 0) {
			int n = a->stand.kochen.anzahl_wiegen;
			zutat_waehlen(a, ((a->zutat + wert) % n + n) % n);
		}
		break;

	case SEITE_KOCHEN_TEXT:
		if (e == EINGABE_KNOPF || e == EINGABE_WEITER) kochen_weiter(a);
		else if (e == EINGABE_ZURUECK) melden(a, meldung_zurueck, a->stand.kochen.seite);
		else if (e == EINGABE_TARA) waage_tara(a->waage);
		break;

	case SEITE_VORRAT:
		if (e == EINGABE_KNOPF || e == EINGABE_WEITER) {
			kopieren(a->vorrat_auftrag, sizeof(a->vorrat_auftrag), a->stand.vorrat.auftrag);
			if (a->waage->stabil) angebot_senden(a, a->vorrat_auftrag);
			else a->angebot_wartet = true;
		} else if (e == EINGABE_TARA) waage_tara(a->waage);
		break;

	case SEITE_EINSTELLUNGEN:
		if (e == EINGABE_DREHEN) {
			if (a->wert_aendern) wert_aendern(a, a->auswahl, wert);
			else {
				int z = a->auswahl + wert;
				int n = zeilen_einstellungen(a);
				a->auswahl = z < 0 ? 0 : z >= n ? n - 1 : z;
			}
		} else if (e == EINGABE_KNOPF) einstellungen_zeile(a, a->auswahl);
		else if (e == EINGABE_ZEILE) {
			a->wert_aendern = false;
			einstellungen_zeile(a, wert);
		} else if (e == EINGABE_MINUS || e == EINGABE_PLUS) {
			a->auswahl = wert;
			wert_aendern(a, wert, e == EINGABE_PLUS ? 1 : -1);
		} else if (e == EINGABE_SCHLIESSEN || e == EINGABE_WEITER) a->menue = SEITE_WIEGEN;
		break;

	case SEITE_WLAN:
		if (e == EINGABE_DREHEN && a->anzahl_netze > 0) {
			int z = a->auswahl + wert;
			a->auswahl = z < 0 ? 0 : z >= a->anzahl_netze ? a->anzahl_netze - 1 : z;
		} else if (e == EINGABE_KNOPF) netz_waehlen(a, a->auswahl);
		else if (e == EINGABE_ZEILE) netz_waehlen(a, wert);
		else if (e == EINGABE_NEU_SUCHEN) menue_oeffnen(a, SEITE_WLAN);
		else if (e == EINGABE_SCHLIESSEN) menue_schliessen(a);
		break;

	case SEITE_KENNWORT:
		if (e == EINGABE_TEXT && text) {
			kopieren(a->kennwort, sizeof(a->kennwort), text);
			a->menue = SEITE_VERBINDEN;
			a->beschaeftigt = true;
			a->fehler[0] = '\0';
			befehl(a, BEFEHL_WLAN_VERBINDEN);
		} else if (e == EINGABE_SCHLIESSEN) menue_schliessen(a);
		break;

	case SEITE_VERBINDEN:
		if (e == EINGABE_SCHLIESSEN) menue_schliessen(a);
		break;

	case SEITE_ADRESSE:
		if (e == EINGABE_TEXT && text) {
			adresse_t ad;
			if (a->beschaeftigt) {
				/* Die Prüfung läuft noch. */
			} else if (adresse_lesen(text, &ad)) {
				kopieren(a->adresse, sizeof(a->adresse), text);
				zertifikat_vergessen(a);
				if (ad.tls) {
					a->beschaeftigt = true;
					a->fehler[0] = '\0';
					befehl(a, BEFEHL_ZERTIFIKAT_PRUEFEN);
				} else {
					menue_oeffnen(a, SEITE_KOPPELCODE);
				}
			} else {
				kopieren(a->fehler, sizeof(a->fehler), "Beginnt mit http:// oder https://");
			}
		} else if (e == EINGABE_SCHLIESSEN) menue_schliessen(a);
		break;

	case SEITE_KOPPELCODE:
		if (e == EINGABE_TEXT && text && !a->beschaeftigt) {
			if (koppelcode_normalisieren(text, a->code)) {
				a->beschaeftigt = true;
				a->fehler[0] = '\0';
				befehl(a, BEFEHL_KOPPELN);
			} else {
				kopieren(a->fehler, sizeof(a->fehler), "Der Code hat zehn Zeichen");
			}
		} else if (e == EINGABE_SCHLIESSEN) menue_schliessen(a);
		break;

	case SEITE_ZERTIFIKAT:
		if (e == EINGABE_KNOPF || e == EINGABE_WEITER) {
			a->ca_bestaetigt = true;
			befehl(a, BEFEHL_ZERTIFIKAT_ANNEHMEN);
			menue_oeffnen(a, SEITE_KOPPELCODE);
		} else if (e == EINGABE_SCHLIESSEN) {
			zertifikat_vergessen(a);
			menue_oeffnen(a, SEITE_ADRESSE);
		}
		break;

	case SEITE_ZERTIFIKAT_FEHLER:
		if (e == EINGABE_KNOPF || e == EINGABE_WEITER) menue_oeffnen(a, SEITE_ADRESSE);
		else if (e == EINGABE_SCHLIESSEN) a->menue = SEITE_WIEGEN;
		break;

	case SEITE_GEKOPPELT:
	case SEITE_ABGLEICH_FERTIG:
		if (e == EINGABE_KNOPF || e == EINGABE_WEITER || e == EINGABE_SCHLIESSEN) a->menue = SEITE_WIEGEN;
		break;

	case SEITE_ABGLEICH_LEER:
		if (e == EINGABE_KNOPF || e == EINGABE_WEITER) {
			abgleich_ergebnis_t r = waage_abgleich_null(a->waage);
			if (r == ABGLEICH_OK) menue_oeffnen(a, SEITE_ABGLEICH_GEWICHT);
			else abgleich_fehler(a, r);
		} else if (e == EINGABE_SCHLIESSEN) menue_schliessen(a);
		break;

	case SEITE_ABGLEICH_GEWICHT:
		if (e == EINGABE_DREHEN) abgleich_aendern(a, wert);
		else if (e == EINGABE_MINUS) abgleich_aendern(a, -1);
		else if (e == EINGABE_PLUS) abgleich_aendern(a, 1);
		else if (e == EINGABE_KNOPF || e == EINGABE_WEITER) {
			abgleich_t neu;
			abgleich_ergebnis_t r = waage_abgleich_gewicht(a->waage, (float)a->abgleich_g, &neu);
			if (r == ABGLEICH_OK) {
				befehl(a, BEFEHL_SICHERN_ABGLEICH);
				menue_oeffnen(a, SEITE_ABGLEICH_FERTIG);
			} else abgleich_fehler(a, r);
		} else if (e == EINGABE_SCHLIESSEN) menue_schliessen(a);
		break;

	case SEITE_ZU_SCHWER:
	case SEITE_AKTUALISIEREN:
	case SEITE_LADEN:
	case SEITE_AKKU_LEER:
	case SEITE_ANZAHL: break;
	}
	a->seite = bestimmen(a);
}

/* --- Netz ------------------------------------------------------------ */

void ablauf_stand(ablauf_t *a, const stand_t *s)
{
	bool war_kochen = kochen_aktiv(a);
	bool neue_seite = !war_kochen || !s->kochen_da || strcmp(a->koch_rezept, s->kochen.rezept_id) != 0 ||
	                  a->koch_seite != s->kochen.seite;
	char alter_auftrag[STAND_ID_MAX];
	kopieren(alter_auftrag, sizeof(alter_auftrag), a->stand_da && a->stand.vorrat_da ? a->stand.vorrat.auftrag : "");

	int alte_zutat = a->zutat;
	bool alte_zutat_offen = war_kochen && !neue_seite && alte_zutat < a->stand.kochen.anzahl_wiegen &&
	                        !zutat_erledigt(a, alte_zutat);

	a->stand = *s;
	if (strcmp(a->ota_angebot, s->fassung) != 0) {
		/* Eine andere Fassung braucht einen neuen Wunsch. */
		kopieren(a->ota_angebot, sizeof(a->ota_angebot), s->fassung);
		a->ota_gewuenscht = false;
		a->ota_spaeter = false;
	}
	a->stand_da = true;
	a->stand_ms = a->jetzt_ms;

	if (s->kochen_da) {
		if (neue_seite) {
			kopieren(a->koch_rezept, sizeof(a->koch_rezept), s->kochen.rezept_id);
			a->koch_seite = s->kochen.seite;
			memset(a->lokal_erledigt, 0, sizeof(a->lokal_erledigt));
			a->seite_verlassen = false;
			int i = offene_zutat(a, 0);
			a->zutat = i < 0 ? 0 : i;
			if (i >= 0) waage_tara(a->waage);
		} else if (alte_zutat_offen && zutat_erledigt(a, alte_zutat)) {
			/* Am Telefon abgehakt: weiter zur nächsten, Tara dazwischen. */
			int i = offene_zutat(a, alte_zutat + 1);
			if (i >= 0) zutat_waehlen(a, i);
		}
		if (s->kochen.bild[0] && strcmp(s->kochen.bild, a->bild_angefragt) != 0) {
			kopieren(a->bild_angefragt, sizeof(a->bild_angefragt), s->kochen.bild);
			befehl(a, BEFEHL_BILD_LADEN);
		}
	} else {
		a->koch_rezept[0] = '\0';
		a->seite_verlassen = false;
	}

	if (!s->vorrat_da || strcmp(alter_auftrag, s->vorrat.auftrag) != 0) {
		a->angebot_gesendet = false;
		if (a->vorrat_auftrag[0]) a->angebot_wartet = false;
	}
	a->aktiv_ms = a->jetzt_ms;
	a->seite = bestimmen(a);
}

void ablauf_kanal(ablauf_t *a, bool verbunden)
{
	if (verbunden && !a->kanal_verbunden) a->zustand_faellig = true;
	if (verbunden) {
		/* Die Verbindung kam durch: das Zertifikat passt wieder. */
		a->zertifikat = ZERTIFIKAT_GUT;
		if (a->menue == SEITE_ZERTIFIKAT_FEHLER) a->menue = SEITE_WIEGEN;
	}
	if (!verbunden && a->kanal_verbunden) a->kanal_weg_ms = a->jetzt_ms;
	a->kanal_verbunden = verbunden;
	if (verbunden) a->post->antwortet_nicht = false;
}

void ablauf_wlan_liste(ablauf_t *a, const wlan_netz_t *netze, int anzahl)
{
	if (anzahl > ABLAUF_WLAN_MAX) anzahl = ABLAUF_WLAN_MAX;
	memcpy(a->netze, netze, sizeof(wlan_netz_t) * (size_t)(anzahl < 0 ? 0 : anzahl));
	a->anzahl_netze = anzahl < 0 ? 0 : anzahl;
	a->suche_laeuft = false;
	if (a->auswahl >= a->anzahl_netze) a->auswahl = 0;
}

void ablauf_wlan_ergebnis(ablauf_t *a, bool verbunden, const char *fehler)
{
	if (a->menue != SEITE_VERBINDEN) return;
	a->beschaeftigt = false;
	if (verbunden) {
		menue_oeffnen(a, SEITE_ADRESSE);
	} else {
		bool offen = false;
		for (int i = 0; i < a->anzahl_netze; i++)
			if (strcmp(a->netze[i].ssid, a->ssid) == 0) offen = a->netze[i].offen;
		menue_oeffnen(a, offen ? SEITE_WLAN : SEITE_KENNWORT);
		kopieren(a->fehler, sizeof(a->fehler), fehler && fehler[0] ? fehler : "Keine Verbindung");
	}
	a->seite = bestimmen(a);
}

void ablauf_koppel_ergebnis(ablauf_t *a, bool ok, const char *text)
{
	if (a->menue != SEITE_KOPPELCODE) return;
	a->beschaeftigt = false;
	if (ok) {
		a->gekoppelt = true;
		a->post->nicht_gekoppelt = false;
		a->ca_gespeichert = a->ca_bestaetigt;
		a->ca_bestaetigt = false;
		a->zertifikat = ZERTIFIKAT_GUT;
		kopieren(a->waage_name, sizeof(a->waage_name), text);
		menue_oeffnen(a, SEITE_GEKOPPELT);
	} else {
		kopieren(a->fehler, sizeof(a->fehler), text && text[0] ? text : "Styr antwortet nicht");
	}
	a->seite = bestimmen(a);
}

void ablauf_ca_gespeichert(ablauf_t *a, bool ja)
{
	a->ca_gespeichert = ja;
}

void ablauf_zertifikat_geprueft(ablauf_t *a, pruefung_t p, const uint8_t *abdruck)
{
	if (a->menue != SEITE_ADRESSE || !a->beschaeftigt) return;
	a->beschaeftigt = false;
	const char *grund;
	einrichten_urteil_t u = vertrauen_einrichten(p, &grund);
	if (u == EINRICHTEN_FRAGEN && !abdruck) {
		u = EINRICHTEN_FEHLER;
		grund = "Zertifikat nicht pr\xC3\xBC" "fbar";
	}
	switch (u) {
	case EINRICHTEN_KOPPELN: menue_oeffnen(a, SEITE_KOPPELCODE); break;
	case EINRICHTEN_FRAGEN:
		menue_oeffnen(a, SEITE_ZERTIFIKAT);
		abdruck_text(abdruck, a->abdruck, sizeof(a->abdruck));
		break;
	case EINRICHTEN_FEHLER: kopieren(a->fehler, sizeof(a->fehler), grund); break;
	}
	a->seite = bestimmen(a);
}

void ablauf_zertifikat_abgelehnt(ablauf_t *a)
{
	if (!a->gekoppelt || a->zertifikat != ZERTIFIKAT_GUT) return;
	a->zertifikat = vertrauen_abgelehnt(a->ca_gespeichert);
	/* Einmal zeigen, nicht bei jedem neuen Versuch des Kanals. Wer gerade
	 * ein Menü offen hat, sieht danach die Meldung über der Zahl. */
	if (a->menue == SEITE_WIEGEN) menue_oeffnen(a, SEITE_ZERTIFIKAT_FEHLER);
	a->seite = bestimmen(a);
}

void ablauf_zustand(ablauf_t *a, int akku, bool usb, bool laedt, bool voll, int rssi)
{
	a->akku = akku;
	a->usb = usb;
	a->laedt = laedt;
	a->voll = voll;
	/* Am Kabel geschlafen oder beim Ausschalten am Kabel, und das Kabel ist
	 * weg: Jetzt gilt das Aus. */
	if (!usb && (a->am_kabel || a->ende == ENDE_LADEN)) {
		a->am_kabel = false;
		a->ende = ENDE_KEIN;
		ganz_aus(a);
	}
	/* Akku leer: mehrmals in Folge 0 % ohne USB, damit ein Einbruch unter
	 * WLAN-Last nicht allein ausschaltet. */
	a->leer_folge = !usb && akku == 0 ? a->leer_folge + 1 : 0;
	if (usb && a->ende == ENDE_AKKU_LEER) a->ende = ENDE_KEIN;
	if (a->leer_folge >= AKKU_LEER_FOLGE && a->ende == ENDE_KEIN && !a->aus_befohlen) {
		if (a->schlaeft) {
			ganz_aus(a);
		} else {
			a->ende = ENDE_AKKU_LEER;
			a->ende_ms = a->jetzt_ms;
			a->menue = SEITE_WIEGEN;
			if (a->ota_laeuft) {
				a->ota_laeuft = false;
				befehl(a, BEFEHL_AKTUALISIEREN_ABBRECHEN);
			}
		}
	}
	a->seite = bestimmen(a);
	a->rssi = rssi;
}

void ablauf_bild(ablauf_t *a, const char *adresse, bool ok)
{
	kopieren(a->bild_geladen, sizeof(a->bild_geladen), ok ? adresse : "");
}

bool ablauf_gewicht_abholen(ablauf_t *a, char *aus, size_t groesse, size_t *laenge)
{
	if (a->gewicht_laenge == 0 || a->gewicht_laenge >= groesse) return false;
	memcpy(aus, a->gewicht, a->gewicht_laenge + 1);
	*laenge = a->gewicht_laenge;
	a->gewicht_laenge = 0;
	return true;
}

/* --- Aktualisieren ---------------------------------------------------- */

static bool uhr_nacht(const ablauf_t *a)
{
	if (!a->uhr_da) return false;
	int64_t jetzt = a->uhr_s + (int64_t)((uint32_t)(a->jetzt_ms - a->uhr_ms) / 1000u);
	return ota_nacht(ortszeit_stunde(jetzt));
}

static bool platte_leer(const ablauf_t *a)
{
	return fabsf(a->waage->brutto_g) < OTA_LEER_G && !a->waage->ueberlast;
}

static ota_urteil_t ota_lage(const ablauf_t *a, ota_grund_t *grund)
{
	ota_lage_t l = {
		.eigen = a->fassung,
		.angebot = a->ota_angebot,
		.gesperrt = a->ota_gesperrt,
		.gesperrt_ms = a->ota_gesperrt_ms,
		.jetzt_ms = a->jetzt_ms,
		.verbunden = verbunden_mit_styr(a),
		.gewuenscht = a->ota_gewuenscht,
		.nacht = uhr_nacht(a),
		.kocht = kochen_aktiv(a) || vorrat_aktiv(a),
		.platte_leer = platte_leer(a),
		.unberuehrt = a->menue == SEITE_WIEGEN && vorbei(a->jetzt_ms, a->beruehrt_ms, OTA_RUHE_MS),
		.usb = a->usb,
		.akku = a->akku,
	};
	return ota_entscheiden(&l, grund);
}

static bool ota_angebot_neuer(const ablauf_t *a)
{
	ota_grund_t g;
	return ota_lage(a, &g) != OTA_NICHTS;
}

bool ablauf_aktualisieren_erlaubt(const ablauf_t *a)
{
	ota_grund_t g;
	if (a->schlaeft || a->menue != SEITE_WIEGEN || a->probe.offen) return false;
	if (a->ota_spaeter && !vorbei(a->jetzt_ms, a->ota_spaeter_ms, AKTUALISIEREN_SPAETER_MS)) return false;
	return ota_lage(a, &g) == OTA_LADEN;
}

void ablauf_ota_fortschritt(ablauf_t *a, int prozent)
{
	a->ota_prozent = prozent < 0 ? 0 : prozent > 100 ? 100 : prozent;
}

void ablauf_ota_gescheitert(ablauf_t *a, const char *fassung)
{
	a->ota_laeuft = false;
	a->ota_gewuenscht = false;
	kopieren(a->ota_gesperrt, sizeof(a->ota_gesperrt), fassung);
	a->ota_gesperrt_ms = a->jetzt_ms;
	a->seite = bestimmen(a);
}

void ablauf_ota_spaeter(ablauf_t *a)
{
	a->ota_laeuft = false;
	a->ota_spaeter = true;
	a->ota_spaeter_ms = a->jetzt_ms;
	a->seite = bestimmen(a);
}

void ablauf_uhr(ablauf_t *a, int64_t sekunden)
{
	a->uhr_da = true;
	a->uhr_s = sekunden;
	a->uhr_ms = a->jetzt_ms;
}

void ablauf_neue_fassung(ablauf_t *a)
{
	memset(&a->probe, 0, sizeof(a->probe));
	a->probe.offen = true;
	a->probe.start_ms = a->jetzt_ms;
}

void ablauf_anzeige_laeuft(ablauf_t *a)
{
	a->probe.anzeige = true;
}

/* --- Takt -------------------------------------------------------------- */

static meldung_t meldung_bestimmen(const ablauf_t *a)
{
	if (a->post->nicht_gekoppelt) return MELDUNG_NICHT_GEKOPPELT;
	if (!a->gekoppelt) return MELDUNG_KEINE;
	if (a->zertifikat != ZERTIFIKAT_GUT) return MELDUNG_ZERTIFIKAT;
	if (a->post->antwortet_nicht) return MELDUNG_STYR_ANTWORTET_NICHT;
	if (!a->kanal_verbunden && vorbei(a->jetzt_ms, a->kanal_weg_ms, MELDUNG_NACH_MS))
		return MELDUNG_STYR_ANTWORTET_NICHT;
	return MELDUNG_KEINE;
}

void ablauf_takt(ablauf_t *a, uint32_t jetzt_ms)
{
	a->jetzt_ms = jetzt_ms;
	waage_t *w = a->waage;
	if (a->schlaeft) return;
	if (a->ende != ENDE_KEIN) {
		if (a->ende == ENDE_LADEN && vorbei(jetzt_ms, a->ende_ms, LADEN_ZEIGEN_MS)) am_kabel_schlafen(a);
		else if (a->ende == ENDE_AKKU_LEER && vorbei(jetzt_ms, a->ende_ms, AKKU_LEER_ZEIGEN_MS)) ganz_aus(a);
		a->seite = bestimmen(a);
		return;
	}

	/* Wach halten: Laständerung, Kochsitzung, Vorratsauftrag. */
	if (fabsf(w->brutto_g - a->brutto_ref) >= AKTIVITAET_G) {
		a->aktiv_ms = jetzt_ms;
		a->brutto_ref = w->brutto_g;
	}
	if (kochen_aktiv(a) || vorrat_aktiv(a)) a->aktiv_ms = jetzt_ms;

	/* Ohne Kanal ist der Stand nach kurzer Zeit nichts mehr wert. */
	if (a->stand_da && !a->kanal_verbunden && vorbei(jetzt_ms, a->kanal_weg_ms, KANAL_GNADE_MS)) {
		a->stand_da = false;
		a->koch_rezept[0] = '\0';
		a->seite_verlassen = false;
	}
	if (a->post->nicht_gekoppelt) a->stand_da = false;
	if (a->stand_da && a->stand.vorrat_da && vorrat_rest(a) <= 0) a->stand.vorrat_da = false;
	if (a->seite_verlassen && vorbei(jetzt_ms, a->verlassen_ms, VERLASSEN_MS)) a->seite_verlassen = false;
	a->meldung = meldung_bestimmen(a);

	/* Ein Angebot wartet auf Ruhe. */
	if (a->angebot_wartet && w->stabil && verbunden_mit_styr(a)) angebot_senden(a, a->vorrat_auftrag);

	/* "gewicht" an Styr, gedrosselt. */
	bool aktiv = verbunden_mit_styr(a) && (kochen_aktiv(a) || vorrat_aktiv(a));
	if (drossel_pruefen(&a->drossel, jetzt_ms, aktiv, w->gramm, w->stabil, w->ueberlast)) {
		a->gewicht_laenge = meldung_gewicht(a->gewicht, sizeof(a->gewicht), w->gramm, w->stabil, w->ueberlast);
	}

	if (verbunden_mit_styr(a) && (a->zustand_faellig || vorbei(jetzt_ms, a->zustand_ms, ZUSTAND_ABSTAND_MS)))
		zustand_senden(a);

	/* Neue Fassung: erst bestätigen, wenn Anzeige, Wandler und Styr
	 * liefen, sonst nach OTA_BESTAETIGEN_MS zurück zur alten. */
	if (a->probe.offen) {
		if (waage_bereit(w)) a->probe.wandler = true;
		if (verbunden_mit_styr(a)) a->probe.styr = true;
		probe_urteil_t p = ota_probe(&a->probe, jetzt_ms);
		if (p == PROBE_BESTAETIGEN) {
			a->probe.offen = false;
			befehl(a, BEFEHL_FASSUNG_BESTAETIGEN);
		} else if (p == PROBE_ZURUECK) {
			a->probe.offen = false;
			befehl(a, BEFEHL_NEUSTART);
		}
	}

	/* Aktualisieren: anfangen, wenn alles stimmt, abbrechen bei Last oder
	 * wenn jemand zu kochen anfängt. */
	a->ota_urteil = ota_lage(a, &a->ota_grund);
	if (a->ota_urteil == OTA_NICHTS) a->ota_gewuenscht = false;
	if (a->ota_laeuft && (!platte_leer(a) || kochen_aktiv(a) || vorrat_aktiv(a))) {
		a->ota_laeuft = false;
		befehl(a, BEFEHL_AKTUALISIEREN_ABBRECHEN);
	} else if (!a->ota_laeuft && ablauf_aktualisieren_erlaubt(a)) {
		a->ota_laeuft = true;
		a->ota_spaeter = false;
		a->ota_prozent = 0;
		befehl(a, BEFEHL_AKTUALISIEREN);
	}

	if ((a->menue == SEITE_GEKOPPELT || a->menue == SEITE_ABGLEICH_FERTIG) &&
	    vorbei(jetzt_ms, a->fertig_ms, ANZEIGE_FERTIG_MS))
		a->menue = SEITE_WIEGEN;

	/* Einschlafen nach der eingestellten Zeit ohne Eingabe und Last. Nachts
	 * geweckt: nach drei Minuten wieder, wenn nichts zu laden war. Eine
	 * neue Fassung schläft nicht vor ihrer Bestätigung. */
	uint32_t schlaf_ms = a->nachts_wach ? NACHTS_WACH_MS : (uint32_t)a->einst.schlaf_min * 60000u;
	if (!a->ota_laeuft && !a->probe.offen && vorbei(jetzt_ms, a->aktiv_ms, schlaf_ms)) {
		a->nachts_wach = false;
		a->schlaeft = true;
		a->schlaf_seit_ms = jetzt_ms;
		a->brutto_ref = w->brutto_g;
		a->menue = SEITE_WIEGEN;
		befehl(a, BEFEHL_SCHLAFEN);
	}

	a->seite = bestimmen(a);
}

void ablauf_schlafmessung(ablauf_t *a, float brutto_g, uint32_t jetzt_ms)
{
	a->jetzt_ms = jetzt_ms;
	if (!a->schlaeft || a->am_kabel) return;
	if (fabsf(brutto_g - a->brutto_ref) >= SCHLAF_WECKEN_G) {
		a->schlaeft = false;
		a->aktiv_ms = jetzt_ms;
		befehl(a, BEFEHL_WECKEN);
	} else if (vorbei(jetzt_ms, a->schlaf_seit_ms, SCHLAF_AUS_MS)) {
		ausschalten(a, false);
	} else if (uhr_nacht(a) && ota_neuer(a->ota_angebot, a->fassung) &&
	           !(a->ota_gesperrt[0] && strcmp(a->ota_gesperrt, a->ota_angebot) == 0 &&
	             !vorbei(jetzt_ms, a->ota_gesperrt_ms, OTA_SPERRE_MS)) &&
	           (a->usb || a->akku >= OTA_AKKU_MIN) &&
	           (!a->nachts_versucht || vorbei(jetzt_ms, a->nachts_ms, NACHTS_ABSTAND_MS))) {
		/* Nachts liegt eine neue Fassung bereit: WLAN an, Anzeige aus. Ob
		 * geladen wird, entscheidet danach der Takt wie am Tag. */
		a->schlaeft = false;
		a->nachts_wach = true;
		a->nachts_versucht = true;
		a->nachts_ms = jetzt_ms;
		a->aktiv_ms = jetzt_ms;
		befehl(a, BEFEHL_NACHTS_WECKEN);
	}
}

/* --- Sicht ---------------------------------------------------------------- */

float ablauf_anteil(float gramm, float ziel_g)
{
	if (!(ziel_g > 0)) return 0;
	float r = gramm / ziel_g;
	return r < 0 ? 0 : r;
}

int ablauf_ziel_lage(float gramm, float ziel_g)
{
	float tol = ziel_g * ZIEL_TOLERANZ_ANTEIL;
	if (tol < ZIEL_TOLERANZ_MIN_G) tol = ZIEL_TOLERANZ_MIN_G;
	if (gramm < ziel_g - tol) return -1;
	if (gramm > ziel_g + tol) return 1;
	return 0;
}

void ablauf_sicht(const ablauf_t *a, sicht_t *s)
{
	memset(s, 0, sizeof(*s));
	const waage_t *w = a->waage;
	s->seite = a->seite;
	s->meldung = a->meldung;
	s->gramm = w->gramm;
	s->stabil = w->stabil;
	s->tara = w->tara_aktiv;
	s->bereit = waage_bereit(w);
	s->einst = &a->einst;
	s->fassung = a->fassung;
	s->auswahl = a->auswahl;
	s->wert_aendern = a->wert_aendern;
	s->akku = a->akku;
	s->usb = a->usb;
	s->voll = a->voll;
	s->gekoppelt = a->gekoppelt;
	s->fehler = a->fehler;
	s->beschaeftigt = a->beschaeftigt;
	s->netze = a->netze;
	s->anzahl_netze = a->anzahl_netze;
	s->suche_laeuft = a->suche_laeuft;
	s->ssid = a->ssid;
	s->waage_name = a->waage_name;
	s->abdruck = a->abdruck;
	s->zertifikat = a->zertifikat;
	s->abgleich_g = a->abgleich_g;
	s->ota_prozent = a->ota_prozent;
	s->ota_fassung = a->ota_angebot;
	s->ota_angebot = ota_angebot_neuer(a) ? a->ota_angebot : NULL;
	s->ota_gewuenscht = a->ota_gewuenscht;
	s->ota_grund = a->ota_grund;

	if (a->seite == SEITE_ADRESSE) s->eingabe = a->adresse;
	else s->eingabe = "";

	s->anbieten = verbunden_mit_styr(a) && !kochen_aktiv(a) && w->gramm >= 1 && !w->ueberlast;
	s->angeboten = a->angebot_gesendet && !a->vorrat_auftrag[0] &&
	               !vorbei(a->jetzt_ms, a->angebot_ms, ANGEBOT_RUECKMELDUNG_MS);

	if (a->stand_da && a->stand.kochen_da) {
		const stand_kochen_t *k = &a->stand.kochen;
		s->text = k->text;
		s->seite_nr = k->seite + 1;
		s->seiten = k->seiten;
		s->bild = k->bild[0] && strcmp(k->bild, a->bild_geladen) == 0;
		s->zutaten = k->anzahl_wiegen;
		if (a->zutat >= 0 && a->zutat < k->anzahl_wiegen) {
			s->zutat = k->wiegen[a->zutat].name;
			s->ziel_g = k->wiegen[a->zutat].ziel_g;
			s->zutat_nr = a->zutat + 1;
		}
		/* Der Timer, der als nächster abläuft. */
		int32_t vergangen = (int32_t)(a->jetzt_ms - a->stand_ms);
		for (int i = 0; i < k->anzahl_timer; i++) {
			const stand_timer_t *t = &k->timer[i];
			int32_t rest = t->laeuft ? t->rest_ms - vergangen : t->rest_ms;
			if (rest < 0) rest = 0;
			if (!s->timer || (t->laeuft && !s->timer_laeuft) || (t->laeuft == s->timer_laeuft && rest < s->timer_rest_ms)) {
				s->timer = true;
				s->timer_rest_ms = rest;
				s->timer_laeuft = t->laeuft;
			}
		}
	}
	if (a->stand_da && a->stand.vorrat_da) {
		s->vorrat_name = a->stand.vorrat.name;
		s->bisher_g = a->stand.vorrat.bisher_g;
		s->angebot_gesendet = a->angebot_gesendet || a->angebot_wartet;
	}
}
