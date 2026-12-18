/*
 * Akku und Netzteil.
 *
 * - Eigene Platine: Akkuspannung über einen Teiler an einem ADC-Pin
 *   (docs/bauteile.md, Abschnitt 6), Laden am CHRG-Pin des TP4056.
 *   Ladezustand aus der Spannung im Leerlauf geschätzt, LiPo-Kennlinie.
 * - Testboard: BQ27220 am I2C (0x55), Ladezustand und Strom aus dem
 *   Baustein.
 */
#ifndef STYR_AKKU_H
#define STYR_AKKU_H

#include <stdbool.h>

#include "driver/i2c_master.h"
#include "esp_err.h"

typedef enum {
	AKKU_ADC,
	AKKU_BQ27220,
	AKKU_KEINER,
} akku_art_t;

esp_err_t akku_start_adc(int adc_pin, float teiler, int mess_ein, int ladestatus, int vbus);
esp_err_t akku_start_bq27220(i2c_master_bus_handle_t bus);

/* Liest neu. Nicht öfter als einmal je Sekunde nötig. */
void akku_messen(void);
int akku_prozent(void);       /* 0 bis 100, -1 unbekannt */
bool akku_laedt(void);
bool akku_netzteil(void);     /* USB steckt */

#endif
