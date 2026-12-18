/*
 * Panel, Hintergrundlicht, Touch und LVGL.
 *
 * Das RGB-Panel hat einen Bildspeicher im PSRAM; LVGL zeichnet in zwei
 * Streifen von 800 × 48 Pixeln im internen RAM und kopiert sie hinein.
 * Die Aufgabe "anzeige" holt alle 15 ms den Stand aus dem Ablauf, gibt
 * ihn an die Oberfläche und lässt LVGL zeichnen.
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

/* LVGL darf nur unter dieser Sperre benutzt werden. */
bool bildschirm_sperren(uint32_t warte_ms);
void bildschirm_freigeben(void);

/* Der I2C-Bus von Touch und (auf dem Testboard) Ladezustandsmesser. */
i2c_master_bus_handle_t bildschirm_i2c(void);

#endif
