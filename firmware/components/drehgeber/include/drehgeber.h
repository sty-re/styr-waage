/*
 * Drehgeber mit Taster (Alps EC12D, docs/bauteile.md Abschnitt 2).
 *
 * Drehen zählt der PCNT als Quadratur (beide Kanäle, beide Flanken).
 * Der Taster wird alle 10 ms abgefragt und entprellt: drei gleiche Werte
 * in Folge. Ein Druck unter 0,8 s ist "kurz" und zählt beim Loslassen,
 * ab 0,8 s ist er "lang" und zählt sofort.
 */
#ifndef STYR_DREHGEBER_H
#define STYR_DREHGEBER_H

#include <stdbool.h>

#include "esp_err.h"

typedef enum {
	DREH_NICHTS,
	DREH_DREHEN,      /* wert: Rasten, + im Uhrzeigersinn */
	DREH_KURZ,
	DREH_LANG,
} dreh_ereignis_t;

/* pull_intern: interne Pull-ups an A und B, wenn die Platine keine hat. */
esp_err_t drehgeber_start(int a, int b, int taster, int zaehler_je_raste, bool pull_intern);

/* Alle 10 ms aufrufen. Gibt ein Ereignis zurück oder DREH_NICHTS. */
dreh_ereignis_t drehgeber_abfragen(int *wert);

/* Ist der Taster gerade unten (für das Wecken aus dem Schlaf)? */
bool drehgeber_taster_unten(void);

/* Der Druck, der gerade läuft, zählt nicht: Er hat die Waage geweckt. */
void drehgeber_druck_verwerfen(void);

#endif
