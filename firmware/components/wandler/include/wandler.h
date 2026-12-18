/*
 * Wandler der Wiegezelle. Die Firmware spricht nur über diese Schnittstelle
 * mit ihm; heute steckt dahinter der CS1237 (docs/bauteile.md, Abschnitt 1),
 * zwei Leitungen DRDY/DOUT und SCLK.
 *
 * Datenblatt CS1237 Rev. 1.1 (platine/datasheets/lcsc_C77801_…):
 * - 24 Bit Zweierkomplement, MSB zuerst, je SCLK eine Stelle (S. 14, 15).
 * - DOUT geht auf low, wenn ein Wert bereitsteht.
 * - SCLK länger als 100 µs high: Power-down, low: wieder an (S. 12).
 * - Konfiguration mit 46 Takten, Befehl 0x65 schreibt (S. 16, 17).
 * - Nach Wecken oder neuer Rate 3 (10/40 Hz) bzw. 4 (640/1280 Hz)
 *   Wandlungen, bis der Wert gilt (S. 13).
 */
#ifndef STYR_WANDLER_H
#define STYR_WANDLER_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

typedef enum {
	WANDLER_10HZ = 0,
	WANDLER_40HZ = 1,
	WANDLER_640HZ = 2,
	WANDLER_1280HZ = 3,
} wandler_rate_t;

/* bruecke: P-FET der Brückenspeisung (aktiv low), -1 wenn dauernd an. */
esp_err_t wandler_start(int dout, int sclk, int bruecke, wandler_rate_t rate);
esp_err_t wandler_rate(wandler_rate_t rate);
float wandler_takt_hz(void);

/* Wartet bis zu warte_ms auf den nächsten Wert. gesaettigt: der Wert
 * steht am Ende des Bereichs. */
esp_err_t wandler_lesen(int32_t *roh, bool *gesaettigt, uint32_t warte_ms);

/* Power-down und Brücke aus, bzw. wieder an. Nach dem Wecken verwirft
 * wandler_lesen() selbst die Werte, die noch nicht eingeschwungen sind. */
void wandler_schlafen(void);
void wandler_wecken(void);

#endif
