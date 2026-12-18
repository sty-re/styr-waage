/*
 * Testboard Waveshare ESP32-S31-Touch-LCD-4.3C (docs/modul.md, Abschnitt
 * Testboard): 800 × 480 mit ST7262, Touch GT911, LCD auf den IO-MUX-Pins.
 *
 * Laut docs/modul.md: Touch-I2C auf GPIO0/1, INT GPIO2, RESET GPIO46,
 * Hintergrundlicht GPIO47. Welcher der beiden I2C-Pins SDA ist, steht dort
 * nicht; hier SDA 0, SCL 1, am Board prüfen (der Touch meldet sich sonst
 * nicht, die Firmware läuft trotzdem).
 *
 * Timing des ST7262: 16 MHz, HSYNC 4/8/8, VSYNC 4/8/8, Daten an der
 * fallenden Flanke, wie in Waveshares Beispielen für das 4,3-Zoll-Board.
 * Issue #19675 nennt 15 MHz auf diesem Board.
 *
 * Wandler und Drehgeber hängen an der Leiste H4 (GPIO48 bis 53, keine
 * LP-GPIOs; Wecken nur aus dem Light Sleep). Akku über den BQ27220 am
 * Touch-I2C.
 */
#include "board.h"

const board_t board = {
	.name = "Waveshare ESP32-S31-Touch-LCD-4.3C",

	.lcd_pclk = 40,
	.lcd_de = 43,
	.lcd_hsync = 44,
	.lcd_vsync = 45,
	.lcd_disp = -1,
	.lcd_daten = {8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 33, 34, 35, 36},
	.pclk_hz = 16000000,
	.hsync_puls = 4,
	.hsync_hinten = 8,
	.hsync_vorn = 8,
	.vsync_puls = 4,
	.vsync_hinten = 8,
	.vsync_vorn = 8,
	.pclk_fallend = true,
	.licht_pwm = 47,
	.licht_pwm_hz = 20000,
	.anzeige_aus = -1,

	.beruehrung = BERUEHRUNG_GT911,
	.i2c_sda = 0,
	.i2c_scl = 1,
	.touch_int = 2,
	.touch_rst = 46,
	.touch_adresse = 0x5D,

	.wandler_dout = 48,
	.wandler_sclk = 49,
	.wandler_bruecke = -1,

	.dreh_a = 50,
	.dreh_b = 51,
	.taster = 52,
	.zaehler_je_raste = 2,
	.dreh_pull_intern = true, /* H4 hat keine Pull-ups */

	.halten = -1,
	.ladestatus = -1,
	.geladen = -1,
	.vbus = -1,
	.cc1_adc = -1,
	.cc2_adc = -1,
	.akku = AKKU_BQ27220,
	.akku_adc = -1,
	.akku_mess_ein = -1,
	.akku_teiler = 1.0f,
	.led = -1,
	.ton_bclk = -1,
	.ton_lrclk = -1,
	.ton_din = -1,
	.ton_sd = -1,
	.frei = {-1},
};
