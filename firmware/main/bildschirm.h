/*
 * Panel, Hintergrundlicht, Touch und LVGL.
 *
 * Das RGB-Panel hat einen Bildspeicher im PSRAM; LVGL zeichnet in zwei
 * Streifen von 800 × 48 Pixeln im internen RAM, DMA2D kopiert sie hinein.
 * Die Aufgabe "bildschirm" holt alle 15 ms den Stand aus dem Ablauf, gibt
 * ihn an die Oberfläche und lässt LVGL zeichnen; eine Eingabe stößt sie
 * sofort an. Touch liest die Aufgabe "beruehrung" alle 10 ms.
 */
#ifndef STYR_BILDSCHIRM_H
#define STYR_BILDSCHIRM_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "lvgl.h"

esp_err_t bildschirm_start(int helligkeit);
void bildschirm_licht(int prozent);
void bildschirm_aus(void);
void bildschirm_an(void);

/* Eine Eingabe ist da: das nächste Bild sofort zeichnen. Aus jeder
 * Aufgabe. */
void bildschirm_anstossen(void);

/* Liegt ein Finger auf der Anzeige? Für den Schlaf, in dem niemand sonst
 * den Touch liest. */
bool bildschirm_finger_da(void);
/* Der Finger, der geweckt hat, tippt nichts an, bis er losgelassen ist. */
void bildschirm_finger_verwerfen(void);

/* LVGL darf nur unter dieser Sperre benutzt werden. */
bool bildschirm_sperren(uint32_t warte_ms);
void bildschirm_freigeben(void);

/* Der I2C-Bus von Touch und (auf dem Testboard) Ladezustandsmesser. */
i2c_master_bus_handle_t bildschirm_i2c(void);

#endif
