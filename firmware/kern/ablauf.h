/*
 * Der Ablauf des Geräts als Zustandsmaschine, ohne Hardware.
 *
 * Die Plattform (ESP-IDF oder Test) füttert die Waage mit Messungen und
 * ruft danach ablauf_takt(). Eingaben (Drehknopf, Berührung, Tastatur)
 * gehen über ablauf_eingabe(), Nachrichten aus dem Netz über
 * ablauf_stand() und die ablauf_netz_*-Aufrufe. Was die Plattform tun
 * soll, liegt danach in der Befehlsliste (ablauf_befehl()). Was die
 * Oberfläche zeigt, beschreibt ablauf_sicht().
 *
 * Seiten, wichtigste zuerst:
 *   Zu schwer > Aktualisieren > Einstellungen, Einrichten, Abgleich
 *   (vom Menschen geöffnet), Zertifikat abgelehnt > Vorratsauftrag >
 *   Aufnehmen (ablauf_aufnahme.c) > Kochschritt > Wiegen.
 *
 * Einrichten über https: Nach der Adresse prüft die Plattform das
 * Zertifikat (BEFEHL_ZERTIFIKAT_PRUEFEN, Ergebnis über
 * ablauf_zertifikat_geprueft()). Eine eigene CA zeigt ihren
 * Fingerabdruck, erst nach dem Knopf geht es zum Koppelcode
 * (kern/vertrauen.h).
 *
 * Bedienung (Zeiten in kern/knopf.h):
 * - Knopf drücken: Tara, im Kochschritt "Weiter", im Vorrat
 *   "Übernehmen". Lang drücken auf Wiegen: Gewicht an Styr anbieten.
 *   3 s halten: Aus.
 *
 * Aus und Laden: Ohne USB heißt Aus PWR_HOLD loslassen. Mit USB hält die
 * Platine den Wandler selbst an; dann zeigt die Waage kurz den
 * Ladezustand und schläft "am Kabel": Nur der Knopf weckt sie, Last auf
 * der Platte nicht. Wird USB dabei gezogen, geht sie ganz aus. Startet
 * die Waage, weil USB angesteckt wurde, läuft es genauso. Ist der Akku
 * leer (ohne USB), zeigt sie "Akku leer", sichert und geht aus.
 * - Drehen wählt: die Zutat im Kochschritt, den Eintrag in Listen, den
 *   Wert einer Einstellung.
 * - Tipp auf die Zahl: Tara, auf jeder Seite mit Gewicht.
 */
#ifndef STYR_ABLAUF_H
#define STYR_ABLAUF_H

#include <stdbool.h>
#include <stdint.h>

#include "aufnahme.h"
#include "entdecken.h"
#include "funktionen.h"
#include "protokoll.h"
#include "stand.h"
#include "ton.h"
#include "ota.h"
#include "vertrauen.h"
#include "waage.h"

#define ABLAUF_BEFEHLE_MAX 16
#define ABLAUF_WLAN_MAX 12
#define ABLAUF_EINGABE_MAX 96

/* Aufwachen durch Auflegen ab 20 g (anforderungen.md). Die Prüfmessung im
 * Schlaf ist ein einzelner Wert mit 640 Hz, er rauscht an der Zelle um
 * ZELLE_RAUSCHEN_SS_G_640HZ (geschätzt 1,75 g bei 8 kg), dazu wandert der
 * Nullpunkt im Schlaf (geschätzt 1,5 g). Die Schwelle liegt so weit
 * darunter, dass 20 g sicher wecken (etwa 15 g, docs/bauteile.md). */
#define SCHLAF_WECKEN_AB_G 20.0f
#define SCHLAF_WANDERUNG_G 1.5f
#define SCHLAF_WECKEN_G (SCHLAF_WECKEN_AB_G - 2.0f * ZELLE_RAUSCHEN_SS_G_640HZ - SCHLAF_WANDERUNG_G)
#define SCHLAF_AUS_MS (12u * 3600u * 1000u)
#define LADEN_ZEIGEN_MS 4000u
#define AKKU_LEER_ZEIGEN_MS 3000u
#define AKKU_LEER_FOLGE 3       /* so viele Zustände in Folge mit 0 % */
#define AKTIVITAET_G 2.0f
#define AKTUALISIEREN_SPAETER_MS (10u * 60u * 1000u) /* nach einem Abriss */
#define NACHTS_WACH_MS (3u * 60u * 1000u)
#define NACHTS_ABSTAND_MS (3u * 3600u * 1000u)
#define KANAL_GNADE_MS 5000u
/* Eine Aufnahme steht nach einem Abriss länger da: Ihre Uhr läuft weiter,
 * und ein Neustart von Styr dauert mit dem Neuverbinden bis zu 30 s. */
#define KANAL_GNADE_AUFNAHME_MS 60000u
#define HINWEIS_MS 3000u
/* Wechselt eine Seite von selbst, gilt ein Druck so lange noch dem, was
 * vorher an der Stelle stand. */
#define REAKTION_MS 400u
#define AUFNAHME_SUCHE_MS 200u
/* Ohne Netzteil schläft die Waage auch während einer Aufnahme, wenn so
 * lange nichts geschah. Die Aufnahme liegt in Styr. */
#define AUFNAHME_SCHLAF_MS (20u * 60u * 1000u)
/* So viel darf sich dieselbe Last im Schlaf verschieben (Kriechen,
 * Temperatur). Darunter weckt nichts Neues, Last weckt ab 15 g. */
#define AUFNAHME_SCHLAF_DRIFT_G 5.0f
/* Ab so viel Gramm liegt etwas auf der Platte. */
#define AUFNAHME_LIEGT_G 2
#define ZIEL_TOLERANZ_ANTEIL 0.02f
#define ZIEL_TOLERANZ_MIN_G 1.0f
/* So lange bleibt der Fokus auf Wiegen ohne Eingabe stehen, dann tariert
 * der Knopf wieder. */
#define FOKUS_RUHE_MS 8000u

/* Drehknopf, fokus_knopf je Seite. Drücken löst das Element mit Fokus aus.
 * Wiegen: Ruhe heißt, Drücken tut, was "Knopf kurz" belegt (Tara). Drehen
 * (Kürzel "Auswahl") geht reihum durch die sichtbaren Elemente. */
enum {
	FOKUS_WIEGEN_RUHE,
	FOKUS_WIEGEN_ENTDECKEN,
	FOKUS_WIEGEN_TIMER,         /* nur mit Timer */
	FOKUS_WIEGEN_STUMM,         /* nur stumm */
	FOKUS_WIEGEN_EINSTELLUNGEN,
	FOKUS_WIEGEN_LINKS,         /* Ziel oder Zuwiegen unten links */
	FOKUS_WIEGEN_STYR,          /* "An Styr" */
	FOKUS_WIEGEN_WERKZEUGE,     /* der Griff unten */
	FOKUS_WIEGEN_ZAHL,          /* die Zahl: Tara */
	FOKUS_WIEGEN_ANZAHL,
};
/* Kochschritt mit Ziel: Drehen wählt erst die Zutaten (Fokus "Weiter"),
 * dann Zurück, Beenden und die Zahl. Kochschritt ohne Wiegen: Weiter,
 * Zurück, Beenden. Vorrat: Übernehmen, Zahl. */
enum { FOKUS_KOCHEN_WEITER, FOKUS_KOCHEN_ZURUECK, FOKUS_KOCHEN_BEENDEN, FOKUS_KOCHEN_ZAHL };
enum { FOKUS_VORRAT_UEBERNEHMEN, FOKUS_VORRAT_ZAHL };
/* Platten lernen: der gefüllte Knopf oder "Fertig". */
enum { FOKUS_PLATTEN_LERNEN, FOKUS_PLATTEN_FERTIG };
/* Seiten mit einem Wert (Ziel, Bäckerprozente, Stückzählen, Timer,
 * Abgleich): Sie öffnen mit Fokus auf dem Wert, Drehen ändert ihn, Drücken
 * bestätigt ihn und geht auf den Knopf. Von dort geht Drehen zurück über
 * Abbrechen und "Aus" (oben rechts, nur wenn es etwas abzuschalten gibt)
 * auf den Wert. */
enum { FOKUS_WERT_ZAHL, FOKUS_WERT_AUS, FOKUS_WERT_ABBRECHEN, FOKUS_WERT_KNOPF };
/* Entdecken: Drehen blättert durch die Rezepte bzw. Schritte (Fokus
 * Blättern); hinter dem letzten geht es auf die Aktionen im Fuß. */
enum { FOKUS_ENTDECKEN_BLAETTERN, FOKUS_ENTDECKEN_WIEGEN };
enum { FOKUS_SCHRITT_BLAETTERN, FOKUS_SCHRITT_KOCHEN, FOKUS_SCHRITT_REZEPT };
/* Rezept: Kochen, Aufnehmen, Schritte, zurück zur Liste, und die Zutaten, wenn sie
 * nicht auf eine Seite passen (Drehen blättert sie dann, Drücken geht
 * zurück auf Kochen). */
enum {
	FOKUS_REZEPT_KOCHEN,
	FOKUS_REZEPT_AUFNEHMEN,
	FOKUS_REZEPT_SCHRITTE,
	FOKUS_REZEPT_LISTE,
	FOKUS_REZEPT_ZUTATEN,
};
/* Werkzeuge, auswahl: acht Zellen, im Fuß Aufnehmen, beim Kochen die
 * Skalierung, dahinter "Fertig". */
enum { WERKZEUG_AUFNEHMEN = 8, WERKZEUG_SKALIEREN };
/* Aufnehmen: Bereit, Was ist das?, Uhr, Durchsehen, Verglichen. Drehen geht
 * reihum durch das, was gerade zu sehen ist (sicht.auf.da, Bit je Fokus);
 * 0 ist immer der gefüllte Knopf. */
enum {
	FOKUS_AUF_KNOPF,
	FOKUS_AUF_TITEL,            /* Uhr: die Zutaten des Schritts */
	FOKUS_AUF_MENUE,            /* der Wert rechts im Kopf */
	FOKUS_AUF_LINKS,            /* oben im Inhalt: Nebenbei oder ein Name */
	FOKUS_AUF_RECHTS,
	FOKUS_AUF_ZAHL,             /* Tara */
	FOKUS_AUF_ZURUECK,          /* Rückgängig */
	FOKUS_AUF_A,                /* Verb, Andere, Zutat dazu (Uhr), Genau lassen */
	FOKUS_AUF_B,                /* Zutat dazu (Bereit), Weiter (Uhr) */
	FOKUS_AUF_ANZAHL,
};
/* Zutat: öffnet auf der Menge, Drehen ändert sie, Drücken geht auf den
 * Knopf. */
enum { FOKUS_ZUTAT_MENGE, FOKUS_ZUTAT_LOESCHEN, FOKUS_ZUTAT_EINHEIT, FOKUS_ZUTAT_NAME, FOKUS_ZUTAT_KNOPF };
/* Und jetzt?: so viele Verben stehen auf einer Seite; das letzte Feld ist
 * "Eingeben". */
#define AUFNAHME_FELDER 6
/* So viele Zutaten zeigt das Rezept auf einmal. */
#define REZEPT_ZUTATEN 5
/* Ergebnis des letzten Lernens auf der Seite Platten lernen. */
enum { PLATTEN_ERGEBNIS_KEINS = -1 };

typedef enum {
	SEITE_WIEGEN,
	SEITE_KOCHEN_ZIEL,
	SEITE_KOCHEN_TEXT,
	SEITE_VORRAT,
	SEITE_ZU_SCHWER,
	SEITE_EINSTELLUNGEN,
	SEITE_WLAN,
	SEITE_KENNWORT,
	SEITE_VERBINDEN,
	SEITE_ADRESSE,
	SEITE_KOPPELCODE,
	SEITE_GEKOPPELT,
	SEITE_ZERTIFIKAT,           /* Fingerabdruck einer eigenen CA bestätigen */
	SEITE_ZERTIFIKAT_FEHLER,    /* im Betrieb abgelehnt: Grund, neu koppeln */
	SEITE_ABGLEICH_LEER,
	SEITE_ABGLEICH_GEWICHT,
	SEITE_ABGLEICH_FERTIG,
	SEITE_AKTUALISIEREN,
	SEITE_LADEN,                /* Ladezustand vor dem Schlafen am Kabel */
	SEITE_AKKU_LEER,
	SEITE_WERKZEUGE,            /* Werkzeugblatt über Griff oder Wischen */
	SEITE_ZIEL_STELLEN,         /* Freies Zielgewicht einstellen */
	SEITE_ZUWIEGEN,             /* Zuwiegen-Liste mit Zwischensummen */
	SEITE_TIMER,                /* Lokaler Küchentimer */
	SEITE_STUECK,               /* Stückzählen einmessen */
	SEITE_BAECKER,              /* Bäckerprozente (Basis 100 %) */
	SEITE_KUERZEL,              /* Belegbare Kürzel und Gesten */
	SEITE_ENTDECKEN_LISTE,      /* Rezepte aus Styr durchblättern */
	SEITE_ENTDECKEN_REZEPT,     /* Rezeptansicht mit Zutaten */
	SEITE_ENTDECKEN_SCHRITT,    /* Schritte in Entdecken blättern */
	SEITE_KOCHEN_BEENDEN,       /* Rückfrage vor dem Beenden der Kochsitzung */
	SEITE_TON,                  /* Lautstärke, Rückmeldungen, Timerton, Stumm */
	SEITE_TIMER_ALARM,          /* Vollbild-Hinweis, welcher Timer um ist */
	SEITE_AUFNAHME_BEREIT,      /* Aufnehmen: 0 g, wartet auf etwas */
	SEITE_AUFNAHME_WAS,         /* "Was ist das?" mit Vorschlägen */
	SEITE_AUFNAHME_NAMEN,       /* die übrigen Namen */
	SEITE_AUFNAHME_EINGEBEN,    /* Name oder Verb tippen */
	SEITE_AUFNAHME_VERB,        /* "Und jetzt?" */
	SEITE_AUFNAHME_UHR,         /* der laufende Schritt */
	SEITE_AUFNAHME_ZUTAT,       /* Menge und Einheit einer Zutat */
	SEITE_AUFNAHME_ZEIT,        /* Zeit eines Schritts berichtigen */
	SEITE_AUFNAHME_LISTE,       /* Zutaten, Verb und Zeit des Schritts */
	SEITE_AUFNAHME_DURCHSEHEN,  /* beendet: runden oder genau lassen */
	SEITE_AUFNAHME_VERGLICHEN,  /* nachgekocht: weiter am Telefon */
	SEITE_AUFNAHME_MENUE,       /* Beenden, Verwerfen, Wiegen */
	SEITE_AUFNAHME_FRAGE,       /* "Köcheln fertig?", "Aufnahme verwerfen?" */
	SEITE_ANZAHL,
} seite_t;

typedef enum {
	MELDUNG_KEINE,
	MELDUNG_STYR_ANTWORTET_NICHT,
	MELDUNG_NICHT_GEKOPPELT,
	MELDUNG_ZERTIFIKAT,         /* Text: zertifikat_titel() */
} meldung_t;

typedef enum {
	EINGABE_KNOPF,          /* kurz gedrückt */
	EINGABE_KNOPF_LANG,
	EINGABE_KNOPF_AUS,      /* 3 s gehalten */
	EINGABE_DREHEN,         /* wert: Rastungen, + im Uhrzeigersinn */
	EINGABE_BERUEHRT,       /* irgendeine Berührung, hält wach */
	EINGABE_WEITER,         /* der gefüllte Knopf der Seite */
	EINGABE_ZURUECK,        /* "Zurück" im Kochschritt */
	EINGABE_TARA,           /* Tipp auf die Zahl */
	EINGABE_ANBIETEN,       /* "An Styr" auf Wiegen */
	EINGABE_EINSTELLUNGEN,
	EINGABE_SCHLIESSEN,     /* "Fertig" oder "Abbrechen" */
	EINGABE_ZEILE,          /* wert: Zeile in einer Liste */
	EINGABE_MINUS,          /* wert: Zeile */
	EINGABE_PLUS,           /* wert: Zeile */
	EINGABE_TEXT,           /* text: bestätigte Eingabe der Tastatur */
	EINGABE_NEU_SUCHEN,     /* WLAN-Liste neu laden */
	EINGABE_DOPPELDIPP,     /* Doppeltipp auf die Zahl */
	EINGABE_WISCHEN_LINKS,
	EINGABE_WISCHEN_RECHTS,
	EINGABE_WISCHEN_OBEN,
	EINGABE_WISCHEN_UNTEN,
	EINGABE_WERKZEUGE,      /* Griff oder Werkzeuge öffnen */
	EINGABE_AKTION,         /* wert: aktion_t direkt ausführen */
	EINGABE_WERT_SCHRITT,   /* wert: direkte Änderung (z. B. +100 g, Preset) */
	EINGABE_ZURUECKSETZEN,  /* Ziel/Liste/Timer/Kürzel zurücksetzen */
	EINGABE_ENTDECKEN,      /* Entdecken direkt öffnen */
	EINGABE_KOCHEN_STARTEN, /* Kochen für gewähltes Rezept starten */
	EINGABE_KOCHEN_BEENDEN, /* Rückfrage zum Beenden der Kochsitzung öffnen */
	EINGABE_WIEGEN,         /* Sofort zurück zum Wiegen */
	EINGABE_TRAEGER_LERNEN, /* Einstellungen: Platte abgenommen, der leere Träger wird Bezug */
	EINGABE_PLATTE_LERNEN,  /* Einstellungen: die aufgelegte leere Platte lernen */
	EINGABE_AUFNEHMEN,      /* Aufnehmen beginnen (Entdecken, Werkzeuge) oder dorthin zurück */
	/* Seiten der Aufnahme */
	EINGABE_AUF_MENUE,
	EINGABE_AUF_ZURUECK,    /* Rückgängig: der letzte Handgriff */
	EINGABE_AUF_LINKS,      /* Nebenbei oder zweiter Name, oben links */
	EINGABE_AUF_RECHTS,     /* oben rechts */
	EINGABE_AUF_LISTE,      /* Zutaten des Schritts */
	EINGABE_AUF_A,          /* wie FOKUS_AUF_A */
	EINGABE_AUF_B,
	EINGABE_AUF_LOESCHEN,
	EINGABE_AUF_EINHEIT,
	EINGABE_AUF_NAME,
	EINGABE_AUF_SUCHE,      /* text: was gerade in der Tastatur steht */
} eingabe_t;

typedef enum {
	BEFEHL_SICHERN_EINSTELLUNGEN,
	BEFEHL_SICHERN_ABGLEICH,
	BEFEHL_SICHERN_NULLPUNKT,
	BEFEHL_HELLIGKEIT,
	BEFEHL_WLAN_SUCHEN,
	BEFEHL_WLAN_VERBINDEN,      /* ssid, kennwort im ablauf */
	BEFEHL_KOPPELN,             /* adresse, code im ablauf */
	BEFEHL_SCHLAFEN,
	BEFEHL_WECKEN,
	BEFEHL_AUSSCHALTEN,
	BEFEHL_AKTUALISIEREN,
	BEFEHL_AKTUALISIEREN_ABBRECHEN,
	BEFEHL_BILD_LADEN,          /* stand.kochen.bild, danach ablauf_bild() */
	BEFEHL_ZERTIFIKAT_PRUEFEN,  /* adresse, danach ablauf_zertifikat_geprueft() */
	BEFEHL_ZERTIFIKAT_ANNEHMEN, /* die geprüfte CA gilt fürs Koppeln */
	BEFEHL_ZERTIFIKAT_VERWERFEN,
	BEFEHL_NACHTS_WECKEN,       /* WLAN an, Anzeige bleibt aus */
	BEFEHL_FASSUNG_BESTAETIGEN, /* die neue Fassung läuft: Rückfall abschalten */
	BEFEHL_NEUSTART,            /* die neue Fassung kam nicht durch: Rückfall */
	BEFEHL_REZEPTE_LADEN,       /* GET /waage/v1/rezepte?ab=...&anzahl=20 */
	BEFEHL_REZEPT_LADEN,        /* GET /waage/v1/rezept/<id> */
	BEFEHL_NAMEN_SUCHEN,        /* auf.gesucht, danach ablauf_namen_antwort() */
	BEFEHL_NAMEN_ABBRECHEN,     /* überholt: trotzdem ablauf_namen_antwort() */
	BEFEHL_NAMEN_ENDE,          /* die Tastatur ist zu, Verbindung schließen */
} befehl_t;

typedef struct {
	uint8_t helligkeit;                /* Prozent, 10 bis 100 */
	uint8_t schlaf_min;                /* 1 bis 30 */
	uint8_t standard_einheit;          /* einheit_t */
	uint8_t kuerzel_gesetzt;           /* 0: Standard beim Start laden */
	uint8_t kuerzel[AUSLOESER_ANZAHL]; /* aktion_t je Auslöser */
	uint8_t ton_gesetzt;               /* 0: Ton-Standardwerte beim Start laden */
	uint8_t lautstaerke;               /* 0 bis 100 % */
	uint8_t ton_rueckmeldung;          /* 0/1: Ziel, Tara, Fehler */
	uint8_t ton_timer;                 /* 0/1: Timeralarm */
	uint8_t ton_stumm;                 /* 0/1: schnelle Stummschaltung */
} einstellungen_t;

typedef struct {
	char ssid[33];
	int8_t rssi;
	bool offen;
} wlan_netz_t;

/* Was an einer Stelle der Seite steht, unabhängig von der Stelle. Daran
 * hält sich die Auswahl, wenn ein neuer Stand alles verschiebt, und danach
 * richtet sich ein Druck kurz nach einem Wechsel. */
typedef enum {
	DING_KEINS,
	/* Aufnehmen */
	DING_NAME,              /* name, leer: Später */
	DING_ANDERE,
	DING_EINGEBEN,
	DING_SCHUESSEL,
	DING_VERB,              /* name */
	DING_VERBEN,            /* öffnet "Und jetzt?" */
	DING_DAZU,
	DING_SCHRITT_FERTIG,    /* name: Id des Schritts */
	DING_NEBENBEI,          /* Id des Schritts */
	DING_LISTE,             /* Id des Schritts */
	DING_ZUTAT,             /* Id */
	DING_VERB_AENDERN,
	DING_ZEIT,
	DING_LOESCHEN,
	DING_TARA,
	DING_RUECKGAENGIG,
	DING_MENUE,
	DING_BEENDEN,
	DING_VERWERFEN,
	DING_ZUM_WIEGEN,
	DING_RUNDEN,
	DING_GENAU,
	DING_JA,                /* Rückfrage */
	DING_ZU,                /* schließt, was offen ist */
	/* die übrigen Seiten */
	DING_GEWOGEN,           /* Kochschritt, Id der Zutat */
	DING_WEITER,            /* Kochschritt, nr: Seite */
	DING_AUFTRAG,           /* Vorrat, Id */
	DING_NETZ,              /* name: SSID, nr: offen */
	DING_NEU_SUCHEN,
	DING_REZEPT,            /* Id */
} ding_art_t;

/* Was über der Seite liegt, die Styr nennt. */
typedef enum {
	AUF_KEINE,
	AUF_NAMEN,
	AUF_EINGEBEN,
	AUF_VERB,               /* "Und jetzt?" ohne neue Zutat */
	AUF_ZUTAT,
	AUF_ZEIT,
	AUF_LISTE,
	AUF_MENUE,
	AUF_VERWERFEN,          /* Rückfrage */
	AUF_FERTIG,             /* Rückfrage zu einem Schritt nebenbei */
	AUF_LOESCHEN,           /* Rückfrage aus der Liste: den Schritt löschen */
} auf_unter_t;

/* Wofür ein Name gesucht wird. */
typedef enum {
	ZWECK_WIEGEN,           /* für das, was liegt */
	ZWECK_ZUTAT,            /* eine Zutat, die niemand wiegt */
	ZWECK_BENENNEN,         /* anderer Name für auf.zutat */
	ZWECK_VERB,             /* ein Verb, das nicht dabei war */
} auf_zweck_t;

typedef struct {
	char id[STAND_ID_MAX];  /* die Aufnahme, zu der alles hier gehört */
	aufnahme_tara_t tara;
	bool pausiert;          /* "Wiegen" gewählt, die Aufnahme läuft weiter */
	bool liegt;             /* etwas Neues auf der Platte */
	bool dazu;              /* "Zutat dazu" in einen Schritt, der allein läuft */
	auf_unter_t unter;
	auf_unter_t eingeben_von;   /* dorthin führt Abbrechen in der Tastatur */
	auf_zweck_t zweck;
	bool aus_liste;         /* Zutat und Zeit führen zur Liste zurück */
	uint32_t tat;           /* Prüfsumme der letzten Eingabe */
	uint32_t gesendet;      /* und die, aus der eben eine Meldung wurde */
	uint32_t gesendet_ms;   /* Styr hat sie angenommen */
	char schritt[STAND_ID_MAX];   /* zu dem die offene Seite gehört */
	bool verb_aendern;      /* "Und jetzt?" gibt auf.schritt ein anderes Verb */

	/* Seite Zutat */
	bool zutat_neu;
	char zutat[STAND_ID_MAX];
	char name[STAND_NAME_MAX];
	float menge;
	char einheit[STAND_EINHEIT_MAX];
	char einheit_eigene[STAND_EINHEIT_MAX];
	bool geaendert;
	int minuten;            /* Seite Zeit */

	/* Wiegen: wartet auf Ruhe */
	bool wiegen_wartet;
	char wiegen_name[STAND_NAME_MAX];
	uint32_t wiegen_tara_nr;    /* tara.nr, als gedrückt wurde */
	uint32_t druck_tara_nr;     /* und die der Seite, der die letzte Eingabe galt */
	bool geweckt;           /* aus dem Schlaf, die Platte ist noch nicht ruhig */
	float schlaf_netto_g;   /* was beim Einschlafen dastand */
	int32_t gewogen_g;      /* was zuletzt ruhig lag, während getippt wird */

	/* Eine Meldung ist unterwegs */
	bool wartet;
	bool beginnt;           /* es ist aufnahme_beginnen */
	bool beantwortet;
	uint32_t antwort_nr;    /* aus der Antwort: Dieser Stand zeigt es. 0: unbekannt */
	bool stand_kam;         /* irgendeiner, seit sie unterwegs ist */
	seite_t wartet_seite;   /* von hier gesendet, ihr Knopf bleibt gedrückt */
	char wartet_id[MELDUNG_ID_LAENGE + 1];
	uint32_t wartet_ms;     /* gesendet, nach der Antwort: beantwortet */
	auf_unter_t unter_gezeigt;  /* unter, als die Seite zuletzt bestimmt wurde */

	/* Was die Auswahl vor einem neuen Stand traf */
	ding_art_t wahl_art;
	char wahl_name[STAND_NAME_MAX];

	/* Suche */
	char text[STAND_NAME_MAX];
	char gesucht[STAND_NAME_MAX];
	bool suche_offen;
	bool suche_laeuft;
	bool suche_abgebrochen;
	bool suche_war;
	uint32_t suche_ms;
	aufnahme_namen_t namen;
} auf_lage_t;

/* Mehr Stellen hat keine Seite, und öfter wechselt sie nicht in REAKTION_MS. */
#define STELLEN_MAX 16
#define GEZEIGT_MAX 4

/* Eine Seite, wie sie zu sehen war oder ist. */
typedef struct {
	uint32_t ab_ms;
	uint32_t kennung;       /* Prüfsumme aus Seite, Inhalt und Auswahl */
	seite_t seite;          /* SEITE_ANZAHL: Die Anzeige war dunkel */
	int auswahl;
	int fokus;
	struct {
		ding_art_t art;
		int nr;
		char name[STAND_NAME_MAX];
	} ding[STELLEN_MAX];
	/* Aufnehmen: wozu die Seite gehörte */
	char aufnahme[STAND_ID_MAX];
	uint32_t tara_nr;
	auf_unter_t unter;
	auf_zweck_t zweck;
	bool dazu;
	bool verb_aendern;
	bool aus_liste;
} gezeigt_t;

typedef struct {
	waage_t *waage;
	postausgang_t *post;
	gewicht_drossel_t drossel;
	einstellungen_t einst;
	char fassung[STAND_FASSUNG_MAX];   /* eigene Firmware */
	char platine[STAND_PLATINE_MAX];   /* Kennzeichen, "testboard" */
	uint32_t jetzt_ms;

	seite_t seite;              /* gezeigt */
	seite_t menue;              /* offene Menüseite, sonst SEITE_WIEGEN */
	int auswahl;                /* gewählte Zeile, Drehknopf */
	bool wert_aendern;          /* Drehen ändert den Wert der Zeile */

	/* Styr */
	bool gekoppelt;             /* Schlüssel im NVS */
	bool kanal_verbunden;
	uint32_t kanal_weg_ms;
	bool stand_da;
	stand_t stand;
	uint32_t stand_ms;          /* Empfang, für Restzeiten */
	meldung_t meldung;

	/* Zertifikat */
	bool ca_gespeichert;        /* bestätigte CA im NVS, gilt für jede Verbindung */
	bool ca_bestaetigt;         /* beim Einrichten bestätigt, noch nicht gekoppelt */
	char abdruck[ABDRUCK_TEXT];
	zertifikat_lage_t zertifikat;

	/* Kochschritt */
	char koch_rezept[STAND_ID_MAX];
	int koch_seite;
	int zutat;                  /* aktive Zutat in stand.kochen.wiegen */
	bool lokal_erledigt[STAND_WIEGEN_MAX];
	bool seite_verlassen;       /* "weiter" gemeldet, warte auf neuen Stand */
	uint32_t verlassen_ms;
	char bild_geladen[STAND_BILD_MAX];
	char bild_angefragt[STAND_BILD_MAX];

	/* "gewicht" ohne id, geht am Postausgang vorbei */
	char gewicht[96];
	size_t gewicht_laenge;
	uint32_t zustand_ms;
	bool zustand_faellig;
	int rssi;

	/* Vorrat */
	char vorrat_auftrag[STAND_ID_MAX];
	bool angebot_wartet;
	bool angebot_gesendet;
	uint32_t angebot_ms;        /* Rückmeldung "An Styr" auf Wiegen */

	/* Schlafen */
	bool schlaeft;
	uint32_t aktiv_ms;          /* letzte Eingabe oder Laständerung */
	uint32_t beruehrt_ms;       /* letzte Eingabe */
	float brutto_ref;
	uint32_t schlaf_seit_ms;

	/* Akku */
	int akku;
	bool usb;
	bool laedt;
	bool voll;
	bool ladepause;             /* USB, Akku da, der Lader lädt wegen der Temperatur nicht */
	int leer_folge;

	/* Aus, Laden zeigen, am Kabel schlafen */
	enum { ENDE_KEIN, ENDE_LADEN, ENDE_AKKU_LEER } ende;
	uint32_t ende_ms;
	bool am_kabel;              /* schläft am Kabel, nur der Knopf weckt */
	bool aus_befohlen;

	/* Aktualisieren */
	bool ota_laeuft;
	int ota_prozent;
	char ota_gesperrt[STAND_FASSUNG_MAX];
	uint32_t ota_gesperrt_ms;
	char ota_angebot[STAND_FASSUNG_MAX];  /* aus dem letzten Stand, bleibt ohne Kanal */
	bool ota_gewuenscht;        /* am Gerät bestätigt */
	ota_urteil_t ota_urteil;
	ota_grund_t ota_grund;
	uint32_t ota_spaeter_ms;    /* nach einem Abriss erst wieder ab hier */
	bool ota_spaeter;
	ota_probe_t probe;          /* neue Fassung, noch nicht bestätigt */

	/* Uhr aus dem Date-Kopf von Styr, nur für "nachts" */
	bool uhr_da;
	int64_t uhr_s;
	uint32_t uhr_ms;
	bool nachts_wach;           /* zum Aktualisieren geweckt, Anzeige aus */
	bool nachts_versucht;
	uint32_t nachts_ms;

	/* Einrichten */
	wlan_netz_t netze[ABLAUF_WLAN_MAX];
	int anzahl_netze;
	bool suche_laeuft;
	char ssid[33];
	char kennwort[65];
	char adresse[ABLAUF_EINGABE_MAX];
	char code[11];
	char fehler[96];
	bool beschaeftigt;
	char waage_name[STAND_NAME_MAX];
	uint32_t fertig_ms;

	/* Abgleich */
	int abgleich_g;

	/* Erweiterte Waagenfunktionen */
	einheit_t einheit;
	bool halten;
	int32_t halten_gramm;
	int32_t ziel_frei_g;
	int32_t ziel_entwurf_g;
	zuwiegen_t zuwiegen;
	kuechentimer_t timer;
	stueck_t stueck;
	int stueck_ref_idx;
	baecker_t baecker;
	int32_t baecker_entwurf_g;
	int koch_skalierung;      /* Prozent, 50 bis 200, Standard 100 */
	int fokus_knopf;          /* Drehknopf-Fokus auf Seiten mit mehreren Knöpfen */
	uint32_t fokus_ms;        /* letztes Drehen, für FOKUS_RUHE_MS */

	/* Was zu sehen ist, davor die Seiten, die eben erst von selbst wechselten */
	gezeigt_t gezeigt[GEZEIGT_MAX];
	int anzahl_gezeigt;
	bool eingabe_da;          /* der nächste Wechsel kommt von einer Eingabe */

	/* Platten lernen (Einstellungen) */
	bool platten_lernen;      /* die Seite Platten lernen ist offen */
	int platten_schritt;      /* 0: Platte abnehmen (Träger), 1: Platten auflegen */
	int platte_ergebnis;      /* platte_ergebnis_t des letzten Lernens, sonst PLATTEN_ERGEBNIS_KEINS */

	/* Entdecken */
	entdecken_liste_t entdecken;
	entdecken_rezept_t entdecken_rezept;
	char entdecken_rezept_id[STAND_ID_MAX];
	int entdecken_auswahl;
	int entdecken_zutat_ab;
	int entdecken_schritt;
	bool entdecken_rezept_laedt;
	bool entdecken_rezept_fehler;
	bool entdecken_kochen_gesendet;
	uint32_t entdecken_kochen_ms;
	bool kochen_aus_entdecken;

	/* Aufnehmen */
	auf_lage_t auf;
	char hinweis[128];          /* im Kopf, HINWEIS_MS lang */
	uint32_t hinweis_ms;

	/* Ton und Timeralarm */
	ton_steuerung_t ton;
	bool timer_alarm;
	char timer_alarm_name[STAND_TITEL_MAX];
	char timer_alarm_styr_id[STAND_ID_MAX];
	char timer_quittiert_styr_id[STAND_ID_MAX];
	bool ziel_war_erreicht;
	bool ueberlast_war;

	befehl_t befehle[ABLAUF_BEFEHLE_MAX];
	int anzahl_befehle;
	int befehl_kopf;
} ablauf_t;

void ablauf_start(ablauf_t *a, waage_t *w, postausgang_t *p, const einstellungen_t *e, const char *fassung,
                  const char *platine, bool gekoppelt, const char *adresse, uint32_t jetzt_ms);
/* Bindet die Tonausgabe (I2S auf dem Gerät, Protokoll im Simulator, Mock im Test). */
void ablauf_ton_ausgabe(ablauf_t *a, const ton_ausgabe_t *ausgabe);

/* Nach jeder Messung (oder mindestens alle 50 ms). */
void ablauf_takt(ablauf_t *a, uint32_t jetzt_ms);

void ablauf_eingabe(ablauf_t *a, eingabe_t e, int wert, const char *text);

/* Netz */
void ablauf_stand(ablauf_t *a, const stand_t *s);
void ablauf_kanal(ablauf_t *a, bool verbunden);
void ablauf_wlan_liste(ablauf_t *a, const wlan_netz_t *netze, int anzahl);
void ablauf_wlan_ergebnis(ablauf_t *a, bool verbunden, const char *fehler);
void ablauf_koppel_ergebnis(ablauf_t *a, bool ok, const char *name_oder_fehler);
/* Beim Start: Liegt eine bestätigte CA im NVS? */
void ablauf_ca_gespeichert(ablauf_t *a, bool ja);
/* Ergebnis von BEFEHL_ZERTIFIKAT_PRUEFEN. abdruck: SHA-256 der CA, nur
 * bei PRUEFUNG_EIGENE_CA. */
void ablauf_zertifikat_geprueft(ablauf_t *a, pruefung_t p, const uint8_t *abdruck);
/* Im Betrieb hat TLS das Zertifikat von Styr abgelehnt. */
void ablauf_zertifikat_abgelehnt(ablauf_t *a);
/* Akku, Netzteil und Empfang, für die Anzeige und "zustand". */
/* usb: Strom kommt von außen; laedt: der Akku wird gerade geladen (nicht
 * mehr, sobald er voll ist). */
void ablauf_zustand(ablauf_t *a, int akku, bool usb, bool laedt, bool voll, int rssi);
/* Der Lader hält das Laden an, weil es zu warm oder zu kalt ist. */
void ablauf_ladepause(ablauf_t *a, bool ja);
/* Beim Start: Die Waage wurde durch das Anstecken von USB eingeschaltet,
 * nicht mit dem Knopf. Sie zeigt den Ladezustand und schläft am Kabel. */
void ablauf_am_kabel_gestartet(ablauf_t *a);
/* Das Foto zur Adresse liegt dekodiert bereit (oder nicht). */
void ablauf_bild(ablauf_t *a, const char *adresse, bool ok);
/* Antworten für Entdecken (JSON aus GET /waage/v1/rezepte und /rezept/<id>). */
void ablauf_rezepte_antwort(ablauf_t *a, bool ok, int ab, const char *json, size_t n);
void ablauf_rezept_antwort(ablauf_t *a, bool ok, const char *id, const char *json, size_t n);
/* Antwort auf BEFEHL_NAMEN_SUCHEN. q: wonach gesucht wurde. */
void ablauf_namen_antwort(ablauf_t *a, bool ok, const char *q, const char *json, size_t n);
/* Ergebnis des Versuchs mit der Meldung id aus post_faellig(), statt
 * post_ergebnis(). status 0: keine Antwort. json: der Körper der Antwort,
 * für "nr" und "fehler". Hat der Ablauf die Meldung inzwischen aufgegeben,
 * bleibt der Postausgang, wie er ist. */
post_ergebnis_t ablauf_meldung_antwort(ablauf_t *a, const char *id, int status, const char *json, size_t n);
/* "gewicht" zum Senden ohne Wiederholung. false, wenn nichts Neues da ist. */
bool ablauf_gewicht_abholen(ablauf_t *a, char *aus, size_t groesse, size_t *laenge);

/* Aktualisieren */
bool ablauf_aktualisieren_erlaubt(const ablauf_t *a);
void ablauf_ota_fortschritt(ablauf_t *a, int prozent);
/* Gescheitert oder vom Bootloader zurückgerollt: dieselbe Fassung erst
 * nach 24 h wieder. */
void ablauf_ota_gescheitert(ablauf_t *a, const char *fassung);
/* Abriss ohne Fehler im Abbild: in 10 min wieder, ohne Sperre. */
void ablauf_ota_spaeter(ablauf_t *a);
/* Uhrzeit aus dem Date-Kopf einer Antwort von Styr (Sekunden seit 1970). */
void ablauf_uhr(ablauf_t *a, int64_t sekunden);
/* Beim Start: Die laufende Fassung ist neu und noch nicht bestätigt. */
void ablauf_neue_fassung(ablauf_t *a);
/* Die Anzeige hat das erste Bild gezeichnet. */
void ablauf_anzeige_laeuft(ablauf_t *a);

/* Im Schlaf, einmal je Sekunde: Bruttogewicht ohne Filter. */
void ablauf_schlafmessung(ablauf_t *a, float brutto_g, uint32_t jetzt_ms);

/* Weckt auch der Finger? Nur während einer Aufnahme, sonst Knopf und Last.
 * Danach ablauf_eingabe() mit EINGABE_BERUEHRT. */
bool ablauf_beruehrung_weckt(const ablauf_t *a);

/* Nächster Befehl für die Plattform. false, wenn keiner wartet. */
bool ablauf_befehl(ablauf_t *a, befehl_t *aus);

/* --- Was die Oberfläche zeigt -------------------------------------- */

/* Aufnehmen. a ist NULL, solange niemand aufnimmt. */
typedef struct {
	const stand_aufnahme_t *a;
	uint32_t da;                /* Bit je FOKUS_AUF_…, das zu sehen ist */
	bool wartet;                /* gesendet: der Knopf bleibt gedrückt gezeichnet */
	int schritt_nr;             /* zu dem gehört, was gerade geschieht */
	const char *knopf;          /* der gefüllte Knopf, wo er wechselt */
	int32_t gelaufen_ms;
	int32_t nebenbei_ms[STAND_AUFNAHME_NEBENBEI_MAX];
	const stand_aufnahme_zutat_t *zuletzt;    /* NULL: steht nicht da */
	const stand_aufnahme_zutat_t *naechste;   /* Nachkochen: fehlt noch */

	/* Namen und Eingeben */
	auf_zweck_t zweck;
	int namen;                  /* Vorschläge auf der Seite Namen */
	int ab;                     /* der erste davon in a->vorschlaege */
	const aufnahme_namen_t *treffer;

	/* Und jetzt? */
	int verben;                 /* ohne "Eingeben" */
	bool offen;                 /* von Hand geöffnet: Zurück statt Rückgängig */
	bool verb_aendern;          /* für den laufenden Schritt */

	/* Zutat und Zeit */
	bool zutat_neu;
	const char *zutat;
	float menge;
	const char *einheit;
	int minuten;

	/* Liste, Menü, Rückfrage */
	int zeilen;
	auf_unter_t unter;
	const char *frage;          /* Verb, das fertig sein oder weg soll */
	int32_t frage_ms;           /* so lange läuft es */
} auf_sicht_t;

typedef struct {
	seite_t seite;
	meldung_t meldung;
	const char *hinweis;   /* für den Kopf, leer: keiner */
	bool eben;             /* die Seite wechselte gerade von selbst */
	auf_sicht_t auf;
	bool aufnehmen_startet;

	int32_t gramm;
	bool stabil;
	bool tara;
	bool bereit;

	/* Kochschritt */
	const char *rezept_titel;
	const char *zutat;
	float ziel_g;
	int zutat_nr;          /* ab 1 */
	int zutaten;
	const char *text;
	bool bild;             /* Foto geladen und gültig */
	bool bild_erwartet;    /* der Schritt hat ein Foto, geladen oder nicht */
	int seite_nr;          /* ab 1, wie die Waage sie zeigt */
	int seiten;
	bool timer;
	int32_t timer_rest_ms;
	bool timer_laeuft;
	bool timer_lokal;
	bool timer_abgelaufen;
	int32_t timer_dauer_ms;
	int koch_skalierung;
	bool kochen_aktiv;

	/* Vorrat */
	const char *vorrat_name;
	float bisher_g;
	bool angebot_gesendet;

	/* Wiegen */
	bool anbieten;         /* "An Styr" zeigen */
	bool angeboten;        /* gerade gesendet */

	/* Listen und Einstellungen */
	int auswahl;
	bool wert_aendern;
	const einstellungen_t *einst;
	const char *fassung;
	const wlan_netz_t *netze;
	int anzahl_netze;
	bool suche_laeuft;
	const char *ssid;
	const char *eingabe;   /* Vorbelegung der Tastatur */
	const char *fehler;
	bool beschaeftigt;
	const char *waage_name;
	bool gekoppelt;
	const char *abdruck;   /* vier Zeilen, siehe abdruck_text() */
	zertifikat_lage_t zertifikat;

	/* Abgleich */
	int abgleich_g;

	/* Platten lernen */
	bool platten_lernen;
	int platten_schritt;
	int platten_anzahl;
	int32_t platten_g[PLATTEN_MAX];  /* über dem leeren Träger, leichteste zuerst */
	int platte_ergebnis;

	/* Aktualisieren */
	int ota_prozent;
	const char *ota_fassung;
	const char *ota_angebot;   /* neuere Fassung bei Styr, sonst NULL */
	bool ota_gewuenscht;
	ota_grund_t ota_grund;

	int akku;
	bool usb;
	bool voll;             /* der Lader meldet fertig */
	bool ladepause;        /* zu warm oder zu kalt zum Laden */
	bool verbunden;

	/* Erweiterte Waagenfunktionen */
	einheit_t einheit;
	bool halten;
	int32_t ziel_frei_g;
	int32_t ziel_entwurf_g;
	bool zuwiegen_aktiv;
	int zuwiegen_anzahl;
	const int32_t *zuwiegen_posten;
	int32_t zuwiegen_gesamt_g;
	bool stueck_aktiv;
	int32_t stueck_anzahl;
	float stueck_einzel_g;
	int stueck_ref_idx;
	bool baecker_aktiv;
	int32_t baecker_basis_g;
	int32_t baecker_entwurf_g;
	float baecker_prozent;
	int fokus_knopf;

	/* Entdecken */
	const entdecken_eintrag_t *entdecken_eintrag;
	int entdecken_index;        /* ab 1 */
	int entdecken_anzahl;       /* im Speicher geladen */
	int entdecken_gesamt;       /* laut Styr */
	bool entdecken_laedt;
	bool entdecken_leer;
	bool entdecken_offline;     /* kein Netz und kein Speicherstand */
	bool entdecken_cache;       /* zeigt gespeicherte Liste ohne Verbindung */
	const entdecken_rezept_t *entdecken_rezept;
	int entdecken_zutat_ab;
	int entdecken_schritt;      /* ab 1 */
	int entdecken_schritte;
	bool entdecken_kochen_gesendet;

	/* Ton und Timeralarm */
	bool stumm;
	const char *timer_alarm_name;
} sicht_t;

void ablauf_sicht(const ablauf_t *a, sicht_t *s);

/* Die Zeilen der Seite Liste: erst die Zutaten, dann Verb, Zeit und was
 * nebenbei läuft. nr: der wievielte der Art. */
typedef enum { AUF_ZEILE_ZUTAT, AUF_ZEILE_VERB, AUF_ZEILE_ZEIT, AUF_ZEILE_NEBENBEI, AUF_ZEILE_KEINE } auf_zeile_t;
auf_zeile_t ablauf_auf_zeile(const stand_aufnahme_t *a, int zeile, int *nr);
int ablauf_auf_zeilen(const stand_aufnahme_t *a);
/* Die Zeilen im Menü der Aufnahme; beendet gibt es kein Beenden mehr. */
typedef enum { AUF_MENUE_BEENDEN, AUF_MENUE_VERWERFEN, AUF_MENUE_WIEGEN, AUF_MENUE_ANZAHL } auf_menue_t;
int ablauf_auf_menue(const stand_aufnahme_t *a, auf_menue_t zeilen[AUF_MENUE_ANZAHL]);

/* Wie weit die Zutat ist: 0 nichts, 1 Ziel. Darüber hinaus zu viel. */
float ablauf_anteil(float gramm, float ziel_g);
/* Innerhalb der Toleranz (2 %, mindestens 1 g)? -1 zu wenig, 0 getroffen,
 * 1 zu viel. */
int ablauf_ziel_lage(float gramm, float ziel_g);

#endif
