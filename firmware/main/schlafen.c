#include "schlafen.h"

#include "akku.h"
#include "bildschirm.h"
#include "board.h"
#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "drehgeber.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "geraet.h"
#include "knopf.h"
#include "netz.h"
#include "ton_i2s.h"
#include "wandler.h"

static const char *TAG = "schlafen";

void schlafen_schleife(void)
{
	ESP_LOGI(TAG, "schläft");
	wandler_rate(WANDLER_640HZ);
	wandler_schlafen();
	/* Während einer Aufnahme weckt auch der Finger, über die INT-Leitung des
	 * Touch. Nur, wenn sie in Ruhe hoch ist, sonst weckte sie dauernd. */
	geraet_sperren();
	bool touch_weckt = ablauf_beruehrung_weckt(&ablauf) && board.touch_int >= 0 && gpio_get_level(board.touch_int) == 1;
	geraet_freigeben();
	for (;;) {
		esp_sleep_enable_timer_wakeup(1000 * 1000);
		/* Nur ein neuer Druck weckt. Ist der Knopf beim Einschlafen noch
		 * unten (etwas lehnt daran), weckt erst das Loslassen, und das zählt
		 * nicht als Eingabe. Sonst weckte er die Waage sofort wieder. */
		bool war_unten = board.taster >= 0 && drehgeber_taster_unten();
		if (board.taster >= 0) {
			gpio_wakeup_enable(board.taster, war_unten ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL);
			esp_sleep_enable_gpio_wakeup();
		}
		if (touch_weckt) {
			gpio_wakeup_enable(board.touch_int, GPIO_INTR_LOW_LEVEL);
			esp_sleep_enable_gpio_wakeup();
		}
		esp_light_sleep_start();
		uint32_t gruende = esp_sleep_get_wakeup_causes();

		if ((gruende & (1u << ESP_SLEEP_WAKEUP_GPIO)) && war_unten) {
			/* Losgelassen: weiter schlafen, ab jetzt weckt ein Druck. */
		} else if ((gruende & (1u << ESP_SLEEP_WAKEUP_GPIO)) && touch_weckt && !drehgeber_taster_unten()) {
			if (bildschirm_finger_da()) {
				bildschirm_finger_verwerfen();
				geraet_sperren();
				ablauf.jetzt_ms = geraet_ms();
				ablauf_eingabe(&ablauf, EINGABE_BERUEHRT, 0, NULL);
				geraet_freigeben();
			} else {
				/* Kein Finger: Die Leitung ist gestört. Für diesen Schlaf nicht
				 * mehr darauf hören, statt den Akku mit Wecken zu leeren. */
				ESP_LOGW(TAG, "Touch weckt ohne Finger");
				gpio_wakeup_disable(board.touch_int);
				touch_weckt = false;
			}
		} else if (gruende & (1u << ESP_SLEEP_WAKEUP_GPIO)) {
			/* Der Druck weckt nur; Tara beim Loslassen wäre falsch. */
			drehgeber_druck_verwerfen();
			geraet_sperren();
			ablauf.jetzt_ms = geraet_ms();
			ablauf_eingabe(&ablauf, EINGABE_KNOPF, 0, NULL);
			geraet_freigeben();
		} else if (ablauf.am_kabel) {
			/* Am Kabel: nicht wiegen, nur sehen, ob das Kabel noch steckt. */
			akku_messen();
			geraet_sperren();
			ablauf.jetzt_ms = geraet_ms();
			ablauf_zustand(&ablauf, akku_prozent(), akku_netzteil(), akku_laedt(), akku_ladung() == LADUNG_VOLL,
			               ablauf.rssi);
			ablauf_ladepause(&ablauf, akku_ladung() == LADUNG_TEMPERATUR);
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
	if (touch_weckt) gpio_wakeup_disable(board.touch_int);
	wandler_wecken();
	wandler_rate(WANDLER_40HZ);
	geraet_sperren();
	waage_aufwachen(&waage);
	geraet_freigeben();
	ESP_LOGI(TAG, "wach");
}

void schlafen_aus(void)
{
	/* Licht aus und PWR_HOLD los, bevor das WLAN herunterfährt, damit die
	 * Waage auf das Halten des Knopfs gleich dunkel wird (Budget in
	 * kern/knopf.h). Der Nullpunkt ist schon gesichert
	 * (BEFEHL_SICHERN_NULLPUNKT kommt vor BEFEHL_AUSSCHALTEN). */
	int64_t anfang = esp_timer_get_time();
	ton_i2s_ruhe(true);
	bildschirm_aus();
	wandler_schlafen();
	if (board.halten >= 0) gpio_set_level(board.halten, 0);
	uint32_t dauer = (uint32_t)((esp_timer_get_time() - anfang) / 1000);
	if (dauer > KNOPF_AUS_DAUER_MAX_MS) ESP_LOGW(TAG, "aus nach %u ms, erlaubt %u ms", (unsigned)dauer, KNOPF_AUS_DAUER_MAX_MS);
	else ESP_LOGI(TAG, "aus nach %u ms", (unsigned)dauer);
	netz_ruhe(true);
	/* Solange der Knopf unten ist, hält er den Wandler an, und als Wecker
	 * würde er die Waage sofort neu starten. Deshalb bis zum Loslassen im
	 * Light Sleep warten, Licht und WLAN aus; das dauert, solange etwas am
	 * Knopf lehnt, und kostet dabei nur den Schlafstrom. */
	if (board.taster >= 0 && drehgeber_taster_unten()) {
		esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
		gpio_wakeup_enable(board.taster, GPIO_INTR_HIGH_LEVEL);
		esp_sleep_enable_gpio_wakeup();
		while (drehgeber_taster_unten()) esp_light_sleep_start();
		gpio_wakeup_disable(board.taster);
		esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
	}
	/* Noch da: Der Regler läuft 2,3 bis 5,2 s nach. Bis zum nächsten Druck
	 * schlafen. */
	if (board.taster >= 0 && rtc_gpio_is_valid_gpio(board.taster))
		esp_sleep_enable_ext1_wakeup_io(1ULL << board.taster, ESP_EXT1_WAKEUP_ANY_LOW);
	esp_deep_sleep_start();
}
