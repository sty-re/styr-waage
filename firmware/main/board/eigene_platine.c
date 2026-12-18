/*
 * Die eigene Platine (platine/) mit ESP32-S31-WROOM-3-N16R16V.
 *
 * Pins: Netzliste platine/styr-waage.net (Stand 2026-12-18, 01:34): LCD auf
 * den festen IO-MUX-Pins, USB am OTG-Port, Wandler an den LP-GPIOs 0 und 1,
 * damit der LP-Kern im Schlaf messen könnte. Ändert sich die Platine,
 * gehört es hier nachgetragen.
 *
 * Panel: Newhaven NHD-4.3-800480CF-ASXP-CTP, typische Werte aus
 * docs/display.md (Timing-Tabelle, PDF-Seite 11): 29,2 MHz, HSYNC 48/40/40,
 * VSYNC 1/31/13. Das Panel übernimmt an der fallenden Flanke, der ESP gibt
 * deshalb an der steigenden aus (pclk_fallend = false); am Testboard zu
 * bestätigen.
 */
#include "board.h"

const board_t board = {
	.name = "Styr-Waage",

	.lcd_pclk = 40,
	.lcd_de = 43,
	.lcd_hsync = 44,
	.lcd_vsync = 45,
	.lcd_disp = 24,
	.lcd_daten = {8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 33, 34, 35, 36},
	.pclk_hz = 29200000,
	.hsync_puls = 48,
	.hsync_hinten = 40,
	.hsync_vorn = 40,
	.vsync_puls = 1,
	.vsync_hinten = 31,
	.vsync_vorn = 13,
	.pclk_fallend = false,
	.licht_pwm = 25,
	.licht_pwm_hz = 20000,
	.anzeige_versorgung = -1,

	.beruehrung = BERUEHRUNG_FT5X06,
	.i2c_sda = 20,
	.i2c_scl = 21,
	.touch_int = 22,
	.touch_rst = 23,
	.touch_adresse = 0x38,

	.wandler_dout = 1,
	.wandler_sclk = 0,
	.wandler_bruecke = 7, /* WZ_EXC_N, P-FET der Brückenspeisung */

	.taster = 2,
	.dreh_a = 3,
	.dreh_b = 4,
	.zaehler_je_raste = 2, /* EC12D1524403: 30 Rasten, 15 Impulse */

	.halten = 5,
	.ladestatus = 46, /* CHG_N des TP4056 */
	.vbus = 6,
	.akku = AKKU_ADC,
	.akku_adc = 48,
	.akku_mess_ein = 42,
	.akku_teiler = 2.0f, /* 1 MΩ / 1 MΩ, docs/bauteile.md Abschnitt 6 */
	.led = 47,
};
