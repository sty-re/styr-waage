#include "ton_i2s.h"

#include <string.h>

#include "board.h"
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "freigabe.h"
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
static volatile bool spielt;
static bool bereit;

/*
 * Reihenfolge nach dem Datenblatt des MAX98357A (Maxim 19-6779 Rev 7):
 *
 * An: erst den I2S-Takt starten (BCLK und LRCLK laufen, der Kanal schickt
 * Nullen), dann SD_MODE hoch. SD_MODE hängt über R77 10 k / C43 100 nF an
 * BAT_MESS_EN und erreicht die Schwelle 1,4 V nach etwa 0,7 ms; der
 * Verstärker braucht danach tON 7,5 ms (S. 4) und blendet selbst ein
 * (Click-and-Pop Suppression, S. 28). Deshalb 2 ms Takt vorweg und 10 ms
 * Nullen, bevor der Klang beginnt.
 *
 * Aus: Nullen auslaufen lassen, bis der DMA-Puffer leer ist, dann SD_MODE
 * tief (die Ausgänge gehen auf GND, S. 28), erst danach den Takt anhalten.
 * LRCLK nie ohne BCLK abschalten (S. 16); i2s_channel_disable hält beide.
 *
 * SD_MODE ist BAT_MESS_EN und wird mit der Akkumessung geteilt
 * (components/freigabe): Fordert die Messung den Pin gerade an, bleibt der
 * Verstärker nach dem Ton an, aber ohne Takt im Standby und stumm (S. 16).
 * Der Ton macht den Pin nie tief, solange die Messung ihn braucht.
 */
#define TAKT_VORLAUF_MS 2
#define EINSCHALT_MS 10
/* DMA-Puffer: 6 Deskriptoren zu 240 Abtastwerten (I2S_CHANNEL_DEFAULT_CONFIG)
 * sind 90 ms bei 16 kHz; so lange laufen Nullen nach. */
#define AUSLAUF_MS 100

static void klang_ausgeben(klang_t klang, uint8_t lautstaerke)
{
	if (!bereit || !kanal || ruhe || lautstaerke == 0) return;
	size_t gesamt = ton_klang_laenge(klang, TON_ABTASTRATE_HZ);
	if (gesamt == 0) return;

	spielt = true;
	abbrechen = false;
	if (i2s_channel_enable(kanal) != ESP_OK) {
		spielt = false;
		return;
	}
	vTaskDelay(pdMS_TO_TICKS(TAKT_VORLAUF_MS));
	if (board.ton_sd >= 0) freigabe_an();
	vTaskDelay(pdMS_TO_TICKS(EINSCHALT_MS));

	int16_t puffer[512];
	size_t pos = 0;
	while (pos < gesamt && !abbrechen && !ruhe) {
		size_t n = ton_synthese(klang, pos, puffer, 512, TON_ABTASTRATE_HZ, lautstaerke);
		if (n == 0) break;
		size_t geschrieben = 0;
		i2s_channel_write(kanal, puffer, n * sizeof(int16_t), &geschrieben, pdMS_TO_TICKS(200));
		pos += n;
	}

	/* Nullen nachschieben, bis der Klang aus dem DMA-Puffer heraus ist. */
	memset(puffer, 0, sizeof(puffer));
	size_t geschrieben = 0;
	i2s_channel_write(kanal, puffer, sizeof(puffer), &geschrieben, pdMS_TO_TICKS(100));
	vTaskDelay(pdMS_TO_TICKS(AUSLAUF_MS));
	if (board.ton_sd >= 0) freigabe_aus();
	vTaskDelay(pdMS_TO_TICKS(1));
	i2s_channel_disable(kanal);
	spielt = false;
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
	/* Die Aufgabe schaltet in der richtigen Reihenfolge ab. */
	abbrechen = true;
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
		if (warteschlange) xQueueReset(warteschlange);
		/* Vor dem Schlaf muss der Verstärker aus sein (BAT_MESS_EN tief). */
		for (int i = 0; i < 50 && spielt; i++) vTaskDelay(pdMS_TO_TICKS(10));
	}
}

bool ton_i2s_spielt(void)
{
	return spielt;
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

	if (board.ton_sd >= 0 && board.ton_sd != freigabe_pin()) {
		/* SD_MODE muss über components/freigabe laufen, sonst schaltet die
		 * Akkumessung den Verstärker mitten im Ton ab. */
		ESP_LOGE(TAG, "SD_MODE (GPIO%d) ist nicht der gemeinsame Pin (GPIO%d), Ton aus", board.ton_sd, freigabe_pin());
		return;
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
