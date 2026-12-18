/*
 * Kapazitiver Touch über I2C, nur ein Finger.
 *
 * - FT5x06-Familie (FT5426G im Newhaven-Panel, docs/display.md): Adresse
 *   0x38, Register 0x02 Zahl der Punkte, ab 0x03 X und Y mit je 12 Bit.
 *   Reset mindestens 1 ms, Daten frühestens 200 ms danach.
 * - GT911 (Testboard): Adresse 0x5D, wenn INT beim Reset low ist.
 *   Status 0x814E, erster Punkt ab 0x8150, Status danach auf 0 setzen.
 */
#ifndef STYR_BERUEHRUNG_H
#define STYR_BERUEHRUNG_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

typedef enum {
	BERUEHRUNG_FT5X06,
	BERUEHRUNG_GT911,
} beruehrung_art_t;

esp_err_t beruehrung_start(i2c_master_bus_handle_t bus, beruehrung_art_t art, uint8_t adresse, int int_pin, int rst_pin);

/* true, solange ein Finger aufliegt; x und y in Pixeln des Panels. */
bool beruehrung_lesen(uint16_t *x, uint16_t *y);

#endif
