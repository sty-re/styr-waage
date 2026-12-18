#include "freigabe.h"

#include "anforderung.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static int pin = -1;
static anforderung_t zaehler;
static SemaphoreHandle_t sperre;
static int64_t hoch_seit_us;

void freigabe_start(int p)
{
	pin = p;
	if (pin < 0) return;
	sperre = xSemaphoreCreateMutex();
	gpio_set_level(pin, 0);
	gpio_config_t c = {.pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_OUTPUT};
	gpio_config(&c);
	gpio_set_level(pin, 0);
}

int64_t freigabe_an(void)
{
	if (pin < 0) return 0;
	xSemaphoreTake(sperre, portMAX_DELAY);
	if (anforderung_an(&zaehler)) {
		gpio_set_level(pin, 1);
		hoch_seit_us = esp_timer_get_time();
	}
	int64_t seit = hoch_seit_us;
	xSemaphoreGive(sperre);
	return seit;
}

void freigabe_aus(void)
{
	if (pin < 0) return;
	xSemaphoreTake(sperre, portMAX_DELAY);
	if (anforderung_aus(&zaehler)) gpio_set_level(pin, 0);
	xSemaphoreGive(sperre);
}

int freigabe_pin(void)
{
	return pin;
}
