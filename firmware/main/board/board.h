/*
 * Was die Firmware über die Platine wissen muss. Je Platine eine Datei,
 * gewählt in menuconfig (Styr-Waage › Platine):
 *
 * - eigene_platine.c: die Platine aus platine/, Pins aus docs/modul.md
 *   (Tabelle "Pin-Zuordnung für die Waage"), Panel aus docs/display.md,
 *   Wandler, Drehgeber und Versorgung aus docs/bauteile.md.
 * - waveshare_s31_43c.c: Waveshare ESP32-S31-Touch-LCD-4.3C als Testboard
 *   (docs/modul.md, Abschnitt Testboard), Wandler und Drehgeber an der
 *   Leiste H4.
 *
 * -1 heißt: gibt es auf dieser Platine nicht.
 */
#ifndef STYR_BOARD_H
#define STYR_BOARD_H

#include <stdbool.h>
#include <stdint.h>

#include "akku.h"
#include "beruehrung.h"

typedef struct {
	const char *name;

	/* RGB-Panel, RGB565: daten[0..4] B3..B7, [5..10] G2..G7, [11..15] R3..R7 */
	int lcd_pclk, lcd_de, lcd_hsync, lcd_vsync, lcd_disp;
	int lcd_daten[16];
	uint32_t pclk_hz;
	uint16_t hsync_puls, hsync_hinten, hsync_vorn;
	uint16_t vsync_puls, vsync_hinten, vsync_vorn;
	bool pclk_fallend;           /* Daten an der fallenden Flanke ausgeben */
	int licht_pwm;
	uint32_t licht_pwm_hz;
	int anzeige_versorgung;      /* P-FET vor Display-Logik und Touch, aktiv high */

	/* Touch */
	beruehrung_art_t beruehrung;
	int i2c_sda, i2c_scl;
	int touch_int, touch_rst;
	uint8_t touch_adresse;

	/* Wandler CS1237 */
	int wandler_dout, wandler_sclk;
	int wandler_bruecke;         /* P-FET der Brückenspeisung, aktiv low; -1: immer an */

	/* Drehgeber mit Taster */
	int dreh_a, dreh_b, taster;
	int zaehler_je_raste;        /* PCNT-Zählschritte je Raste (vierfach gezählt) */

	/* Versorgung */
	int halten;                  /* Selbsthaltung des 3,3-V-Reglers, high = an */
	int ladestatus;              /* TP4056 CHRG, low = lädt */
	int vbus;                    /* Teiler von VBUS, high = USB steckt */
	akku_art_t akku;
	int akku_adc;
	int akku_mess_ein;           /* schaltet den Teiler zu, high = an */
	float akku_teiler;           /* Akkuspannung / Spannung am Pin */
	int led;                     /* Status-LED, aktiv low */
} board_t;

extern const board_t board;

#endif
