#include "akku.h"

#include "driver/gpio.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "akku";

static akku_art_t art = AKKU_KEINER;
static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t kali;
static adc_channel_t kanal;
static float teiler_jetzt = 2.0f;
static int pin_mess_ein = -1, pin_laden = -1, pin_vbus = -1;
static i2c_master_dev_handle_t bq;

static int prozent = -1;
static bool laedt, netzteil;

/* Leerlaufspannung eines LiPo zu Ladezustand, grob nach üblichen
 * Kennlinien. Unter Last liegt die Spannung tiefer; die Anzeige ist eine
 * Schätzung, für "noch genug" und "bald laden" reicht sie. */
static const struct {
	int mv, prozent;
} KENNLINIE[] = {
	{3300, 0}, {3500, 5}, {3600, 12}, {3650, 20}, {3700, 30}, {3750, 40},
	{3800, 50}, {3900, 65}, {4000, 80}, {4100, 90}, {4200, 100},
};

static int prozent_aus_mv(int mv)
{
	const int n = sizeof(KENNLINIE) / sizeof(KENNLINIE[0]);
	if (mv <= KENNLINIE[0].mv) return 0;
	if (mv >= KENNLINIE[n - 1].mv) return 100;
	for (int i = 1; i < n; i++) {
		if (mv <= KENNLINIE[i].mv) {
			int a = KENNLINIE[i - 1].mv, b = KENNLINIE[i].mv;
			int pa = KENNLINIE[i - 1].prozent, pb = KENNLINIE[i].prozent;
			return pa + (pb - pa) * (mv - a) / (b - a);
		}
	}
	return 100;
}

static void eingang(int pin)
{
	if (pin < 0) return;
	gpio_config_t c = {.pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
	gpio_config(&c);
}

esp_err_t akku_start_adc(int adc_pin, float teiler, int mess_ein, int ladestatus, int vbus)
{
	art = AKKU_ADC;
	teiler_jetzt = teiler;
	pin_mess_ein = mess_ein;
	pin_laden = ladestatus;
	pin_vbus = vbus;
	eingang(ladestatus);
	if (vbus >= 0) {
		gpio_config_t c = {.pin_bit_mask = 1ULL << vbus, .mode = GPIO_MODE_INPUT};
		gpio_config(&c);
	}
	if (mess_ein >= 0) {
		gpio_config_t c = {.pin_bit_mask = 1ULL << mess_ein, .mode = GPIO_MODE_OUTPUT};
		gpio_config(&c);
		gpio_set_level(mess_ein, 0);
	}
	adc_unit_t einheit;
	esp_err_t e = adc_oneshot_io_to_channel(adc_pin, &einheit, &kanal);
	if (e != ESP_OK) return e;
	adc_oneshot_unit_init_cfg_t u = {.unit_id = einheit};
	e = adc_oneshot_new_unit(&u, &adc);
	if (e != ESP_OK) return e;
	adc_oneshot_chan_cfg_t k = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
	e = adc_oneshot_config_channel(adc, kanal, &k);
	if (e != ESP_OK) return e;
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
	adc_cali_curve_fitting_config_t kc = {.unit_id = einheit, .chan = kanal, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
	if (adc_cali_create_scheme_curve_fitting(&kc, &kali) != ESP_OK) kali = NULL;
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
	adc_cali_line_fitting_config_t kc = {.unit_id = einheit, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
	if (adc_cali_create_scheme_line_fitting(&kc, &kali) != ESP_OK) kali = NULL;
#endif
	if (!kali) ESP_LOGW(TAG, "ADC ohne Kalibrierung, Akkuspannung ungenau");
	akku_messen();
	return ESP_OK;
}

esp_err_t akku_start_bq27220(i2c_master_bus_handle_t bus)
{
	i2c_device_config_t d = {.dev_addr_length = I2C_ADDR_BIT_LEN_7, .device_address = 0x55, .scl_speed_hz = 100000};
	esp_err_t e = i2c_master_bus_add_device(bus, &d, &bq);
	if (e != ESP_OK) return e;
	art = AKKU_BQ27220;
	akku_messen();
	return ESP_OK;
}

static bool bq_lesen(uint8_t reg, int16_t *wert)
{
	uint8_t b[2];
	if (i2c_master_transmit_receive(bq, &reg, 1, b, 2, 20) != ESP_OK) return false;
	*wert = (int16_t)(b[0] | (b[1] << 8));
	return true;
}

void akku_messen(void)
{
	if (art == AKKU_ADC) {
		if (pin_mess_ein >= 0) {
			gpio_set_level(pin_mess_ein, 1);
			vTaskDelay(pdMS_TO_TICKS(2));
		}
		int summe = 0, n = 0;
		for (int i = 0; i < 8; i++) {
			int roh, mv;
			if (adc_oneshot_read(adc, kanal, &roh) != ESP_OK) continue;
			if (kali && adc_cali_raw_to_voltage(kali, roh, &mv) == ESP_OK) summe += mv;
			else summe += roh * 3300 / 4095;
			n++;
		}
		if (pin_mess_ein >= 0) gpio_set_level(pin_mess_ein, 0);
		if (n > 0) prozent = prozent_aus_mv((int)((float)summe / (float)n * teiler_jetzt));
		laedt = pin_laden >= 0 && gpio_get_level(pin_laden) == 0;
		netzteil = (pin_vbus >= 0 && gpio_get_level(pin_vbus) == 1) || laedt;
	} else if (art == AKKU_BQ27220) {
		int16_t soc, strom;
		if (bq_lesen(0x2C, &soc)) prozent = soc < 0 ? 0 : soc > 100 ? 100 : soc;
		if (bq_lesen(0x0C, &strom)) {
			laedt = strom > 5;
			netzteil = strom >= 0;
		}
	}
}

int akku_prozent(void)
{
	return prozent;
}

bool akku_laedt(void)
{
	return laedt;
}

bool akku_netzteil(void)
{
	return netzteil;
}
