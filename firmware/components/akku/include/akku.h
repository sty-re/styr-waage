/*
 * Akku und Netzteil.
 *
 * - Eigene Platine: Akkuspannung über einen Teiler an einem ADC-Pin,
 *   Laden und Voll an CHRG und STDBY des TP4056 (offene Kollektoren,
 *   interne Pull-ups). Ladezustand aus der Spannung im Leerlauf geschätzt,
 *   LiPo-Kennlinie. CC1/CC2 der USB-C-Buchse an zwei ADC-Pins: daran liest
 *   die Firmware, wie viel Strom das Netzteil anbietet. Der Ladestrom ist
 *   fest (2,2 k an PROG, etwa 500 mA); die Angabe geht nur ins Protokoll.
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

typedef struct {
	int adc;          /* Akkuspannung über den Teiler */
	float teiler;     /* Akkuspannung / Spannung am Pin */
	int mess_ein;     /* schaltet den Teiler zu, high = an; -1: immer an */
	int laden;        /* CHRG, low = lädt; -1: nicht da */
	int geladen;      /* STDBY, low = voll; -1: nicht da */
	int vbus;         /* high = USB steckt; -1: nicht da */
	int cc1, cc2;     /* CC an ADC-Pins; -1: nicht da */
} akku_pins_t;

typedef enum {
	LADUNG_AKKU,      /* kein USB */
	LADUNG_LAEDT,
	LADUNG_VOLL,
	LADUNG_TEMPERATUR,/* USB, Akku da, der Lader lädt nicht: zu warm oder zu kalt */
	LADUNG_NETZ,      /* USB steckt, der Lader meldet weder Laden noch Voll,
	                   * und am Akku liegt keine Akkuspannung: kein Akku */
} akku_ladung_t;

esp_err_t akku_start_adc(const akku_pins_t *pins);
esp_err_t akku_start_bq27220(i2c_master_bus_handle_t bus);

/* Liest neu. Nicht öfter als einmal je Sekunde nötig. */
void akku_messen(void);
int akku_prozent(void);       /* 0 bis 100, -1 unbekannt */
bool akku_laedt(void);
bool akku_netzteil(void);     /* USB steckt */
akku_ladung_t akku_ladung(void);
/* Strom, den das Netzteil über CC anbietet: 500 (USB-Standard), 1500,
 * 3000 mA; 0 ohne USB oder ohne CC-Messung. */
int akku_netzteil_ma(void);

#endif
