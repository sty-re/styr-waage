/*
 * Das Gerät: Waage, Ablauf und Postausgang aus dem Kern, mit einer
 * Sperre für alle Aufgaben, die darauf zugreifen.
 *
 * Aufgaben:
 * - "messen": wartet auf den Wandler (40 Hz), füttert Waage und Ablauf,
 *   führt im Schlaf die Prüfmessung je Sekunde.
 * - "bedienung": alle 5 ms der Drehgeber, Tipps aus der Oberfläche sofort,
 *   führt die Befehle des Ablaufs aus und stößt danach die Anzeige an.
 * - Anzeige und Netz haben ihre eigenen (anzeige.c, netz.c).
 *
 * Reihenfolge der Sperren: erst geraet_sperren(), dann die von LVGL.
 * Tipps aus LVGL gehen über eine Warteschlange, nie direkt in den Ablauf.
 */
#ifndef STYR_GERAET_H
#define STYR_GERAET_H

#include "ablauf.h"
#include "esp_err.h"
#include "protokoll.h"
#include "waage.h"

extern waage_t waage;
extern ablauf_t ablauf;
extern postausgang_t postausgang;

void geraet_sperren(void);
/* Wie geraet_sperren(), gibt nach ms auf: false. */
bool geraet_sperren_bis(uint32_t ms);
void geraet_freigeben(void);

esp_err_t geraet_start(void);

/* Führt aus, was der Ablauf an Befehlen gesammelt hat. */
void geraet_befehle(void);

/* Aus jeder Aufgabe, auch aus LVGL-Rückrufen. */
void geraet_eingabe(eingabe_t e, int wert, const char *text);

uint32_t geraet_ms(void);

#endif
