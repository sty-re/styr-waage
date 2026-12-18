/*
 * Die Oberfläche der Waage: LVGL 9, 800 × 480, ohne Abhängigkeit von
 * ESP-IDF. Sie zeigt, was ablauf_sicht() beschreibt, und meldet Tipps als
 * Eingaben zurück. Zustand hält sie nur für die gerade gezeigte Seite.
 *
 * Seitenwechsel blenden über (180 ms), innerhalb einer Seite ändern sich
 * nur Texte und Ringe, damit nichts flackert.
 */
#ifndef STYR_OBERFLAECHE_H
#define STYR_OBERFLAECHE_H

#include "stil.h"

void oberflaeche_start(oberflaeche_ereignis_fn fn, void *ctx);

/* Nach jeder Änderung im Ablauf aufrufen, etwa alle 50 ms. */
void oberflaeche_zeigen(const sicht_t *s);

/* Das Foto zum Kochschritt, dekodiert. NULL: keins. Der Speicher muss
 * gültig bleiben, bis ein anderes Foto gesetzt ist. */
void oberflaeche_bild(const lv_image_dsc_t *bild);

/* Überblenden aus, etwa für Bildschirmfotos im Simulator. */
void oberflaeche_ueberblenden(bool an);

#endif
