#include "schlafen.h"

#include "bildschirm.h"
#include "board.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "drehgeber.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "geraet.h"
#include "netz.h"
#include "wandler.h"

static const char *TAG = "schlafen";

void schlafen_schleife(void)
{
	ESP_LOGI(TAG, "schläft");
	wandler_rate(WANDLER_640HZ);
	wandler_schlafen();
	for (;;) {
		esp_sleep_enable_timer_wakeup(1000 * 1000);
		if (board.taster >= 0) {
			gpio_wakeup_enable(board.taster, GPIO_INTR_LOW_LEVEL);
			esp_sleep_enable_gpio_wakeup();
		}
		esp_light_sleep_start();
		uint32_t gruende = esp_sleep_get_wakeup_causes();

		if (gruende & (1u << ESP_SLEEP_WAKEUP_GPIO)) {
			/* Der Druck weckt nur; Tara beim Loslassen wäre falsch. */
			drehgeber_druck_verwerfen();
			geraet_sperren();
			ablauf.jetzt_ms = geraet_ms();
			ablauf_eingabe(&ablauf, EINGABE_KNOPF, 0, NULL);
			geraet_freigeben();
		} else {
			wandler_wecken();
			int32_t roh;
			bool voll;
			if (wandler_lesen(&roh, &voll, 50) == ESP_OK) {
				geraet_sperren();
				float g = waage_roh_in_gramm(&waage, roh);
				ablauf_schlafmessung(&ablauf, g, geraet_ms());
				geraet_freigeben();
			}
			wandler_schlafen();
		}
		geraet_sperren();
		bool wach = !ablauf.schlaeft;
		geraet_freigeben();
		geraet_befehle();
		if (wach) break;
	}
	if (board.taster >= 0) gpio_wakeup_disable(board.taster);
	wandler_wecken();
	wandler_rate(WANDLER_40HZ);
	geraet_sperren();
	waage_aufwachen(&waage);
	geraet_freigeben();
	ESP_LOGI(TAG, "wach");
}

void schlafen_aus(void)
{
	ESP_LOGI(TAG, "aus");
	bildschirm_aus();
	netz_ruhe(true);
	wandler_schlafen();
	if (board.halten >= 0) {
		gpio_set_level(board.halten, 0);
		vTaskDelay(pdMS_TO_TICKS(500));
	}
	/* Noch da: Der Regler läuft nach oder Strom kommt von außen. Bis zum
	 * nächsten Druck schlafen. */
	if (board.taster >= 0 && rtc_gpio_is_valid_gpio(board.taster))
		esp_sleep_enable_ext1_wakeup_io(1ULL << board.taster, ESP_EXT1_WAKEUP_ANY_LOW);
	esp_deep_sleep_start();
}
