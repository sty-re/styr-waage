/*
 * Alles mit WLAN und Styr (docs/schnittstelle.md):
 *
 * - WLAN als Station, Zugang im NVS; Suche und Verbinden für das
 *   Einrichten.
 * - Aufgabe "kanal": GET /waage/v1/live als Server-Sent Events, jeder
 *   Stand geht in den Ablauf. Neuverbinden nach den Regeln aus
 *   kern/protokoll.h (1 s, verdoppelt bis 30 s).
 * - Aufgabe "post": leert den Postausgang (POST /waage/v1/melden, eine
 *   Meldung je Aufruf, Keep-Alive) und schickt "gewicht" ohne Wiederholung.
 * - Aufgabe "netzarbeit": Zertifikat prüfen, Koppeln, Foto laden, Namen
 *   suchen, Aktualisieren, WLAN suchen und verbinden, eins nach dem
 *   anderen.
 * - https: mit einer bestätigten CA (kern/vertrauen.h) gilt nur sie,
 *   sonst der öffentliche Bestand. Lehnt TLS das Zertifikat ab, erfährt
 *   es der Ablauf (ablauf_zertifikat_abgelehnt()), nie still.
 *
 * Ohne WLAN oder ohne Styr läuft die Waage weiter; nichts hier hält die
 * Messung oder die Anzeige auf.
 */
#ifndef STYR_NETZ_H
#define STYR_NETZ_H

#include <stdbool.h>

#include "esp_err.h"

esp_err_t netz_start(void);

void netz_suchen(void);
void netz_wlan_verbinden(const char *ssid, const char *kennwort);
void netz_koppeln(const char *adresse, const char *code);
/* Holt die CA unter /waage/v1/ca, wenn die Kette nicht öffentlich prüfbar
 * ist, und meldet den Fingerabdruck an den Ablauf. */
void netz_zertifikat_pruefen(const char *adresse);
/* Der Mensch hat den Fingerabdruck bestätigt (true) oder abgelehnt. */
void netz_zertifikat_annehmen(bool ja);
void netz_bild_laden(const char *pfad);
void netz_rezepte_laden(int ab);
void netz_rezept_laden(const char *id);
/* GET /waage/v1/namen?q=…, danach ablauf_namen_antwort(). Immer nur eine
 * zugleich; die nächste erst nach der Antwort. */
void netz_namen_suchen(const char *q);
/* Die laufende Suche ist überholt. Die Antwort kommt trotzdem, als
 * gescheitert, sobald der Server etwas geschickt hat oder schweigt. */
void netz_namen_abbrechen(void);
/* Die Tastatur ist zu: Verbindung schließen. */
void netz_namen_ende(void);
void netz_aktualisieren(const char *fassung);
void netz_aktualisieren_abbrechen(void);

/* WLAN aus für den Schlaf, und wieder an. */
void netz_ruhe(bool an);

int netz_rssi(void);

#endif
