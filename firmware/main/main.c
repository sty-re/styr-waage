/*
 * Styr-Waage: Küchenwaage mit Anschluss an Styr.
 *
 * Reihenfolge beim Start, damit das erste Gewicht nach höchstens 1,5 s
 * steht (docs/anforderungen.md): Selbsthaltung, NVS, Wandler und Ablauf,
 * Anzeige. WLAN und Styr kommen danach im Hintergrund.
 */
#include "akku.h"
#include "bildschirm.h"
#include "board.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "geraet.h"
#include "messprogramm.h"
#include "netz.h"
#include "sdkconfig.h"
#include "speicher.h"

static const char *TAG = "styr";

static void ausgang(int pin, int pegel)
{
	if (pin < 0) return;
	gpio_config_t c = {.pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_OUTPUT};
	gpio_config(&c);
	gpio_set_level(pin, pegel);
}

void app_main(void)
{
	/* Der Knopf hat den Regler eingeschaltet; ab jetzt hält ihn der ESP. */
	ausgang(board.halten, 1);
	ausgang(board.led, 1);
	/* Offene Pins nicht schweben lassen, sonst fließt im Schlaf Strom. */
	for (int i = 0; i < 8 && board.frei[i] >= 0; i++) {
		gpio_config_t c = {.pin_bit_mask = 1ULL << board.frei[i], .mode = GPIO_MODE_DISABLE, .pull_down_en = GPIO_PULLDOWN_ENABLE};
		gpio_config(&c);
	}
	ESP_LOGI(TAG, "%s", board.name);
	ESP_ERROR_CHECK(speicher_start());

#if CONFIG_STYR_MESSPROGRAMM
	messprogramm_starten();
	return;
#endif

	if (geraet_start() != ESP_OK) ESP_LOGE(TAG, "ohne Wandler: die Waage zeigt kein Gewicht");
	bildschirm_start(ablauf.einst.helligkeit);

	if (board.akku == AKKU_ADC) {
		akku_pins_t p = {
			.adc = board.akku_adc,
			.teiler = board.akku_teiler,
			.mess_ein = board.akku_mess_ein,
			.laden = board.ladestatus,
			.geladen = board.geladen,
			.vbus = board.vbus,
			.cc1 = board.cc1_adc,
			.cc2 = board.cc2_adc,
		};
		akku_start_adc(&p);
	}
	else if (board.akku == AKKU_BQ27220 && bildschirm_i2c()) akku_start_bq27220(bildschirm_i2c());

	netz_start();
}
