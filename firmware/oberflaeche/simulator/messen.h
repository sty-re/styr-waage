/*
 * Messmodus des Simulators (simulator --messen [Bericht.md]).
 *
 * Teil 1, Seiten: Jeder Stand, den der Simulator sonst als PNG zeichnet,
 * wird einmal aufgebaut (mit Überblenden wie auf dem Gerät), ruht, und
 * bekommt dann zwei Sekunden lang mit jeder Messung (40 je Sekunde) ein
 * neues Gewicht. Gemessen werden Bildzeit, neu gezeichnete Pixel und die
 * Zeit in oberflaeche_zeigen().
 *
 * Teil 2, Verzug: Kern und Oberfläche laufen mit dem Takt der Aufgaben aus
 * main/ (messen alle 25 ms, bedienung alle 10 ms, bildschirm 5 bis 15 ms,
 * LVGL-Bild alle 15 ms) auf einer gespielten Uhr. Rechenzeit zählt dort
 * nicht mit; sie steht in Teil 1.
 *
 * Die Anzeige rendert wie auf dem Gerät in Streifen von 48 Zeilen
 * (LV_DISPLAY_RENDER_MODE_PARTIAL, zwei Puffer) und kopiert jeden
 * Streifen in einen Bildspeicher.
 */
#ifndef STYR_SIM_MESSEN_H
#define STYR_SIM_MESSEN_H

#include <stdint.h>

#include "oberflaeche.h"

typedef void (*sim_seite_fn)(const char *name, const sicht_t *s);

/* Mikrosekunden der Rechneruhr. */
uint64_t messen_uhr_us(void);

/* Nach lv_init(): Anzeige, Zeiger und Messung anlegen. */
void messen_vorbereiten(const einstellungen_t *einst);

/* Misst alles und schreibt den Bericht (ohne Pfad auf stdout). */
int messen_lauf(const char *bericht, void (*alle_seiten)(sim_seite_fn ziel));

#endif
