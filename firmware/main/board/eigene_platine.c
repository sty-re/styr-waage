/*
 * Die eigene Platine (platine/) mit ESP32-S31-WROOM-3-N16R16V, rev A.
 *
 * Pins: Netzliste platine/styr-waage.net (Tabelle in platine/README.md,
 * Pinbelegung). Jede Pinzeile nennt nach "netz" ihr Netz;
 * werkzeuge/pins-pruefen.py vergleicht sie mit der Netzliste und läuft als
 * ctest "pins". Ändert sich die Platine, gehört es hier nachgetragen.
 *
 * LCD auf den festen IO-MUX-Pins, USB am OTG-Port, Wandler an den
 * LP-GPIOs 0 und 1. GPIO0 bis 7 sind alle belegt.
 *
 * Panel: Newhaven NHD-4.3-800480CF-ASXP-CTP, typische Werte aus
 * docs/display.md (Timing-Tabelle, PDF-Seite 11): 29,2 MHz, HSYNC 48/40/40,
 * VSYNC 1/31/13. Das Panel übernimmt an der fallenden Flanke, der ESP gibt
 * deshalb an der steigenden aus (pclk_fallend = false); am Testboard zu
 * bestätigen. Die Panel-Logik hängt hinter Q5 (LCD_PWR_OFF, 1 M nach GND:
 * nach dem Reset an), der Touch direkt an 3V3.
 */
#include "board.h"

const board_t board = {
	.name = "Styr-Waage",

	.lcd_pclk = 40, /* netz LCD_PCLK */
	.lcd_de = 43, /* netz LCD_DE */
	.lcd_hsync = 44, /* netz LCD_HSYNC */
	.lcd_vsync = 45, /* netz LCD_VSYNC */
	.lcd_disp = 24, /* netz LCD_DISP */
	.lcd_daten = {
		8, /* netz LCD_B3 */
		9, /* netz LCD_B4 */
		10, /* netz LCD_B5 */
		11, /* netz LCD_B6 */
		12, /* netz LCD_B7 */
		13, /* netz LCD_G2 */
		14, /* netz LCD_G3 */
		15, /* netz LCD_G4 */
		16, /* netz LCD_G5 */
		17, /* netz LCD_G6 */
		18, /* netz LCD_G7 */
		19, /* netz LCD_R3 */
		33, /* netz LCD_R4 */
		34, /* netz LCD_R5 */
		35, /* netz LCD_R6 */
		36, /* netz LCD_R7 */
	},
	.pclk_hz = 29200000,
	.hsync_puls = 48,
	.hsync_hinten = 40,
	.hsync_vorn = 40,
	.vsync_puls = 1,
	.vsync_hinten = 31,
	.vsync_vorn = 13,
	.pclk_fallend = false,
	.licht_pwm = 25, /* netz BL_PWM */
	.licht_pwm_hz = 20000,
	.anzeige_aus = 4, /* netz LCD_PWR_OFF */

	.beruehrung = BERUEHRUNG_FT5X06,
	.i2c_sda = 20, /* netz TP_SDA */
	.i2c_scl = 21, /* netz TP_SCL */
	.touch_int = 22, /* netz TP_INT */
	.touch_rst = 23, /* netz TP_RST */
	.touch_adresse = 0x38,

	.wandler_dout = 1, /* netz WZ_DOUT */
	.wandler_sclk = 0, /* netz WZ_SCLK */
	.wandler_bruecke = 7, /* netz WZ_EXC_N */

	.taster = 2, /* netz ENC_SW */
	.dreh_a = 3, /* netz ENC_A */
	.dreh_b = 39, /* netz ENC_B */
	.zaehler_je_raste = 2, /* EC12D1524403: 30 Rasten, 15 Impulse */
	.dreh_pull_intern = false, /* 100 k nach 3V3 und 10 k / 10 nF auf der Platine */

	.halten = 5, /* netz PWR_HOLD */
	.ladestatus = 46, /* netz CHG_N */
	.geladen = 49, /* netz STDBY_N */
	.vbus = 6, /* netz VBUS_DET */
	.cc1_adc = 50, /* netz CC1_ADC */
	.cc2_adc = 51, /* netz CC2_ADC */
	.akku = AKKU_ADC,
	.akku_adc = 48, /* netz VBAT_ADC */
	.akku_mess_ein = 42, /* netz BAT_MESS_EN */
	.akku_teiler = 2.0f, /* R10, R11 auf der Rückplatine: 1 M / 1 M */
	.led = 47, /* netz LED_STAT */

	/* Lautsprecher (MAX98357A, I2S mono). SD_MODE hängt über R77 10 k an
	 * BAT_MESS_EN, demselben Pin wie der Akkuteiler; components/freigabe
	 * teilt ihn. Hoch: Verstärker an (linker Kanal), tief: abgeschaltet. */
	.ton_bclk = 56, /* netz I2S_BCLK */
	.ton_lrclk = 57, /* netz I2S_LRCLK */
	.ton_din = 38, /* netz I2S_DIN */
	.ton_sd = 42, /* netz BAT_MESS_EN */

	/* GPIO52 und 53 an der unbestückten Stiftleiste der Rückplatine
	 * (EXT_IO1, EXT_IO2). */
	.frei = {52, 53, -1},
};
