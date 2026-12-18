#include <string.h>

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wandler.h"

static const char *TAG = "wandler";

/* Konfigurationsbyte (S. 17): Bit 6 REFO_OFF, 5..4 Rate, 3..2 PGA, 1..0 Kanal.
 * REFOUT aus, die Brücke speist der P-FET (docs/bauteile.md); PGA 128;
 * Kanal A. */
#define KONFIG_GRUND ((1u << 6) | (3u << 2) | 0u)
#define BEFEHL_SCHREIBEN 0x65

static int pin_dout = -1, pin_sclk = -1, pin_bruecke = -1;
static wandler_rate_t rate_jetzt = WANDLER_40HZ;
static int verwerfen;                 /* Werte bis zum Einschwingen */
static TaskHandle_t wartend;
static portMUX_TYPE sperre = portMUX_INITIALIZER_UNLOCKED;

static const float RATEN_HZ[] = {10.0f, 40.0f, 640.0f, 1280.0f};

static int einschwingen(wandler_rate_t r)
{
	return r >= WANDLER_640HZ ? 4 : 3;
}

static void IRAM_ATTR bereit_isr(void *arg)
{
	(void)arg;
	gpio_intr_disable(pin_dout);
	BaseType_t weck = pdFALSE;
	if (wartend) vTaskNotifyGiveFromISR(wartend, &weck);
	portYIELD_FROM_ISR(weck);
}

/* Ein Takt; t5 (High und Low) mindestens 455 ns, S. 15. */
static inline void takt(void)
{
	gpio_set_level(pin_sclk, 1);
	esp_rom_delay_us(1);
	gpio_set_level(pin_sclk, 0);
	esp_rom_delay_us(1);
}

static inline int takt_lesen(void)
{
	gpio_set_level(pin_sclk, 1);
	esp_rom_delay_us(1);
	int b = gpio_get_level(pin_dout);
	gpio_set_level(pin_sclk, 0);
	esp_rom_delay_us(1);
	return b;
}

static inline void takt_schreiben(int bit)
{
	gpio_set_level(pin_dout, bit);
	takt();
}

/* 24 Datenbits, dann Takt 25 bis 27: Status, DOUT wieder high. Muss am
 * Stück laufen: Bliebe SCLK über 100 µs high, schliefe der Wandler ein. */
static int32_t wert_holen(void)
{
	uint32_t w = 0;
	portENTER_CRITICAL(&sperre);
	for (int i = 0; i < 24; i++) w = (w << 1) | (uint32_t)takt_lesen();
	takt();
	takt();
	takt();
	portEXIT_CRITICAL(&sperre);
	if (w & 0x800000u) w |= 0xFF000000u;
	return (int32_t)w;
}

static bool warten_auf_bereit(uint32_t warte_ms)
{
	if (gpio_get_level(pin_dout) == 0) return true;
	wartend = xTaskGetCurrentTaskHandle();
	ulTaskNotifyTake(pdTRUE, 0);
	gpio_intr_enable(pin_dout);
	bool ok = ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(warte_ms)) > 0 || gpio_get_level(pin_dout) == 0;
	gpio_intr_disable(pin_dout);
	wartend = NULL;
	return ok;
}

static esp_err_t konfig_schreiben(uint8_t konfig)
{
	if (!warten_auf_bereit(400)) return ESP_ERR_TIMEOUT;
	portENTER_CRITICAL(&sperre);
	for (int i = 0; i < 24; i++) takt_lesen();
	takt(); /* 25, 26: Status */
	takt();
	takt(); /* 27: DOUT high */
	takt(); /* 28, 29: DOUT wird Eingang */
	takt();
	gpio_set_direction(pin_dout, GPIO_MODE_OUTPUT);
	for (int i = 6; i >= 0; i--) takt_schreiben((BEFEHL_SCHREIBEN >> i) & 1); /* 30 bis 36 */
	takt(); /* 37: Richtung */
	for (int i = 7; i >= 0; i--) takt_schreiben((konfig >> i) & 1); /* 38 bis 45 */
	gpio_set_direction(pin_dout, GPIO_MODE_INPUT);
	takt(); /* 46 */
	portEXIT_CRITICAL(&sperre);
	return ESP_OK;
}

esp_err_t wandler_rate(wandler_rate_t rate)
{
	esp_err_t e = konfig_schreiben((uint8_t)(KONFIG_GRUND | ((unsigned)rate << 4)));
	if (e == ESP_OK) {
		rate_jetzt = rate;
		verwerfen = einschwingen(rate);
	}
	return e;
}

esp_err_t wandler_start(int dout, int sclk, int bruecke, wandler_rate_t rate)
{
	pin_dout = dout;
	pin_sclk = sclk;
	pin_bruecke = bruecke;

	gpio_config_t aus = {.pin_bit_mask = 1ULL << sclk, .mode = GPIO_MODE_OUTPUT};
	if (bruecke >= 0) aus.pin_bit_mask |= 1ULL << bruecke;
	ESP_ERROR_CHECK(gpio_config(&aus));
	gpio_set_level(sclk, 0);
	if (bruecke >= 0) gpio_set_level(bruecke, 0);

	gpio_config_t ein = {
		.pin_bit_mask = 1ULL << dout,
		.mode = GPIO_MODE_INPUT,
		.pull_up_en = GPIO_PULLUP_ENABLE,
		.intr_type = GPIO_INTR_NEGEDGE,
	};
	ESP_ERROR_CHECK(gpio_config(&ein));
	esp_err_t e = gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
	if (e != ESP_OK && e != ESP_ERR_INVALID_STATE) return e;
	ESP_ERROR_CHECK(gpio_isr_handler_add(dout, bereit_isr, NULL));
	gpio_intr_disable(dout);

	/* Nach dem Einschalten 2 ms für die Analogteile (t1, S. 13). */
	vTaskDelay(pdMS_TO_TICKS(3));
	e = wandler_rate(rate);
	if (e != ESP_OK) ESP_LOGE(TAG, "CS1237 meldet sich nicht (DOUT bleibt high)");
	return e;
}

float wandler_takt_hz(void)
{
	return RATEN_HZ[rate_jetzt];
}

esp_err_t wandler_lesen(int32_t *roh, bool *gesaettigt, uint32_t warte_ms)
{
	for (;;) {
		if (!warten_auf_bereit(warte_ms)) return ESP_ERR_TIMEOUT;
		int32_t w = wert_holen();
		if (verwerfen > 0) {
			verwerfen--;
			continue;
		}
		*roh = w;
		*gesaettigt = w >= 0x7FFFFF || w <= -0x800000;
		return ESP_OK;
	}
}

void wandler_schlafen(void)
{
	gpio_set_level(pin_sclk, 1);
	if (pin_bruecke >= 0) gpio_set_level(pin_bruecke, 1);
}

void wandler_wecken(void)
{
	if (pin_bruecke >= 0) gpio_set_level(pin_bruecke, 0);
	gpio_set_level(pin_sclk, 0);
	/* Die Einstellungen bleiben über den Power-down erhalten (S. 12). */
	verwerfen = einschwingen(rate_jetzt);
}
