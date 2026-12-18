#include "ton_i2s.h"

#include <string.h>

#include "board.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "ton";

typedef struct {
	klang_t klang;
	uint8_t lautstaerke;
} ton_auftrag_t;

static i2s_chan_handle_t kanal;
static QueueHandle_t warteschlange;
static volatile bool abbrechen;
static volatile bool ruhe;
static bool bereit;

static void verstaerker(bool an)
{
	if (board.ton_sd >= 0) gpio_set_level(board.ton_sd, an ? 1 : 0);
}

static void klang_ausgeben(klang_t klang, uint8_t lautstaerke)
{
	if (!bereit || !kanal || ruhe || lautstaerke == 0) return;
	size_t gesamt = ton_klang_laenge(klang, TON_ABTASTRATE_HZ);
	if (gesamt == 0) return;

	abbrechen = false;
	if (i2s_channel_enable(kanal) != ESP_OK) return;
	verstaerker(true);
	vTaskDelay(pdMS_TO_TICKS(5));

	int16_t puffer[512];
	size_t pos = 0;
	while (pos < gesamt && !abbrechen && !ruhe) {
		size_t n = ton_synthese(klang, pos, puffer, 512, TON_ABTASTRATE_HZ, lautstaerke);
		if (n == 0) break;
		size_t geschrieben = 0;
		i2s_channel_write(kanal, puffer, n * sizeof(int16_t), &geschrieben, pdMS_TO_TICKS(200));
		pos += n;
	}

	/* Kurze Stille vor dem Abschalten verhindert einen Knackser. */
	if (!abbrechen && !ruhe) {
		memset(puffer, 0, sizeof(puffer));
		size_t geschrieben = 0;
		i2s_channel_write(kanal, puffer, 256 * sizeof(int16_t), &geschrieben, pdMS_TO_TICKS(100));
	}
	verstaerker(false);
	i2s_channel_disable(kanal);
}

static void ton_aufgabe(void *arg)
{
	(void)arg;
	ton_auftrag_t a;
	for (;;) {
		if (xQueueReceive(warteschlange, &a, portMAX_DELAY) != pdTRUE) continue;
		klang_ausgeben(a.klang, a.lautstaerke);
	}
}

static void cb_abspielen(void *ctx, klang_t klang, uint8_t lautstaerke)
{
	(void)ctx;
	if (!bereit || ruhe || !warteschlange) return;
	ton_auftrag_t a = {.klang = klang, .lautstaerke = lautstaerke};
	/* Neuen Klang vorziehen: laufenden kurzen Klang ggf. ersetzen. */
	xQueueOverwrite(warteschlange, &a);
}

static void cb_stoppen(void *ctx)
{
	(void)ctx;
	abbrechen = true;
	verstaerker(false);
	if (warteschlange) xQueueReset(warteschlange);
}

static void cb_lautstaerke(void *ctx, uint8_t prozent)
{
	(void)ctx;
	if (prozent == 0) cb_stoppen(NULL);
}

void ton_i2s_ruhe(bool an)
{
	ruhe = an;
	if (an) {
		abbrechen = true;
		verstaerker(false);
		if (warteschlange) xQueueReset(warteschlange);
	}
}

void ton_i2s_start(ton_ausgabe_t *ausgabe)
{
	memset(ausgabe, 0, sizeof(*ausgabe));
	ausgabe->abspielen = cb_abspielen;
	ausgabe->stoppen = cb_stoppen;
	ausgabe->lautstaerke = cb_lautstaerke;

	if (board.ton_bclk < 0 || board.ton_lrclk < 0 || board.ton_din < 0) {
		ESP_LOGI(TAG, "kein I2S-Verstärker konfiguriert, Ton aus");
		return;
	}

	if (board.ton_sd >= 0) {
		gpio_config_t gc = {
			.pin_bit_mask = 1ULL << board.ton_sd,
			.mode = GPIO_MODE_OUTPUT,
		};
		gpio_config(&gc);
		gpio_set_level(board.ton_sd, 0);
	}

	i2s_chan_config_t ch = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
	ch.auto_clear = true;
	if (i2s_new_channel(&ch, &kanal, NULL) != ESP_OK) {
		ESP_LOGW(TAG, "I2S-Kanal konnte nicht angelegt werden");
		return;
	}

	i2s_std_config_t std = {
		.clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(TON_ABTASTRATE_HZ),
		.slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
		.gpio_cfg = {
			.mclk = I2S_GPIO_UNUSED,
			.bclk = board.ton_bclk,
			.ws = board.ton_lrclk,
			.dout = board.ton_din,
			.din = I2S_GPIO_UNUSED,
			.invert_flags = {.mclk_inv = false, .bclk_inv = false, .ws_inv = false},
		},
	};
	if (i2s_channel_init_std_mode(kanal, &std) != ESP_OK) {
		ESP_LOGW(TAG, "I2S-Modus fehlgeschlagen");
		i2s_del_channel(kanal);
		kanal = NULL;
		return;
	}

	warteschlange = xQueueCreate(1, sizeof(ton_auftrag_t));
	bereit = true;
	xTaskCreate(ton_aufgabe, "ton", 4096, NULL, 3, NULL);
	ESP_LOGI(TAG, "I2S bereit (BCLK=%d, LRCLK=%d, DIN=%d, SD=%d)", board.ton_bclk, board.ton_lrclk, board.ton_din,
	         board.ton_sd);
}
