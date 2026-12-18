#include "drehgeber.h"

#include "driver/gpio.h"
#include "driver/pulse_cnt.h"
#include "esp_timer.h"

#define LANG_US (800 * 1000)
#define ENTPRELLEN 3

static pcnt_unit_handle_t einheit;
static int pin_taster = -1;
static int je_raste = 2;
static int zaehler_alt;
static int stabil_unten, roh_gleich, roh_alt;
static int64_t unten_seit;
static bool lang_gemeldet;

esp_err_t drehgeber_start(int a, int b, int taster, int zaehler_je_raste, bool pull_intern)
{
	je_raste = zaehler_je_raste > 0 ? zaehler_je_raste : 2;
	pin_taster = taster;
	if (taster >= 0) {
		gpio_config_t t = {
			.pin_bit_mask = 1ULL << taster,
			.mode = GPIO_MODE_INPUT,
			.pull_up_en = GPIO_PULLUP_ENABLE,
		};
		ESP_ERROR_CHECK(gpio_config(&t));
	}
	if (a < 0 || b < 0) return ESP_OK;

	pcnt_unit_config_t ec = {.low_limit = -30000, .high_limit = 30000, .flags.accum_count = 1};
	ESP_ERROR_CHECK(pcnt_new_unit(&ec, &einheit));
	pcnt_glitch_filter_config_t f = {.max_glitch_ns = 1000};
	ESP_ERROR_CHECK(pcnt_unit_set_glitch_filter(einheit, &f));

	pcnt_channel_handle_t ka, kb;
	pcnt_chan_config_t ca = {.edge_gpio_num = a, .level_gpio_num = b};
	pcnt_chan_config_t cb = {.edge_gpio_num = b, .level_gpio_num = a};
	ESP_ERROR_CHECK(pcnt_new_channel(einheit, &ca, &ka));
	ESP_ERROR_CHECK(pcnt_new_channel(einheit, &cb, &kb));
	ESP_ERROR_CHECK(pcnt_channel_set_edge_action(ka, PCNT_CHANNEL_EDGE_ACTION_DECREASE, PCNT_CHANNEL_EDGE_ACTION_INCREASE));
	ESP_ERROR_CHECK(pcnt_channel_set_level_action(ka, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));
	ESP_ERROR_CHECK(pcnt_channel_set_edge_action(kb, PCNT_CHANNEL_EDGE_ACTION_INCREASE, PCNT_CHANNEL_EDGE_ACTION_DECREASE));
	ESP_ERROR_CHECK(pcnt_channel_set_level_action(kb, PCNT_CHANNEL_LEVEL_ACTION_KEEP, PCNT_CHANNEL_LEVEL_ACTION_INVERSE));
	/* Die eigene Platine hat 100 k nach 3V3; ein interner Pull-up dazu
	 * kostet im Schlaf Strom, wenn ein Kontakt in der Rast geschlossen ist. */
	gpio_pull_mode_t pull = pull_intern ? GPIO_PULLUP_ONLY : GPIO_FLOATING;
	gpio_set_pull_mode(a, pull);
	gpio_set_pull_mode(b, pull);
	ESP_ERROR_CHECK(pcnt_unit_add_watch_point(einheit, 30000));
	ESP_ERROR_CHECK(pcnt_unit_add_watch_point(einheit, -30000));
	ESP_ERROR_CHECK(pcnt_unit_enable(einheit));
	ESP_ERROR_CHECK(pcnt_unit_clear_count(einheit));
	ESP_ERROR_CHECK(pcnt_unit_start(einheit));
	return ESP_OK;
}

bool drehgeber_taster_unten(void)
{
	return pin_taster >= 0 && gpio_get_level(pin_taster) == 0;
}

void drehgeber_druck_verwerfen(void)
{
	stabil_unten = 1;
	roh_alt = 1;
	roh_gleich = ENTPRELLEN;
	lang_gemeldet = true;
}

dreh_ereignis_t drehgeber_abfragen(int *wert)
{
	*wert = 0;
	int64_t jetzt = esp_timer_get_time();

	/* Taster entprellen. */
	int roh = drehgeber_taster_unten() ? 1 : 0;
	roh_gleich = roh == roh_alt ? roh_gleich + 1 : 0;
	roh_alt = roh;
	if (roh_gleich >= ENTPRELLEN && roh != stabil_unten) {
		stabil_unten = roh;
		if (roh) {
			unten_seit = jetzt;
			lang_gemeldet = false;
		} else if (!lang_gemeldet) {
			return DREH_KURZ;
		}
	}
	if (stabil_unten && !lang_gemeldet && jetzt - unten_seit >= LANG_US) {
		lang_gemeldet = true;
		return DREH_LANG;
	}

	if (einheit) {
		int z;
		if (pcnt_unit_get_count(einheit, &z) == ESP_OK) {
			int rasten = (z - zaehler_alt) / je_raste;
			if (rasten != 0) {
				zaehler_alt += rasten * je_raste;
				*wert = rasten;
				return DREH_DREHEN;
			}
		}
	}
	return DREH_NICHTS;
}
