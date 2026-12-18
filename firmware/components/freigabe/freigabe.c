#include "freigabe.h"

#include "anforderung.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

static int pin = -1;
static anforderung_t zaehler;
static SemaphoreHandle_t sperre;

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

void freigabe_an(void)
{
	if (pin < 0) return;
	xSemaphoreTake(sperre, portMAX_DELAY);
	if (anforderung_an(&zaehler)) gpio_set_level(pin, 1);
	xSemaphoreGive(sperre);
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
