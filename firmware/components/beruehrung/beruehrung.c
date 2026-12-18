#include "beruehrung.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "beruehrung";

static i2c_master_dev_handle_t geraet;
static beruehrung_art_t art_jetzt;
static bool bereit;

static void pin_ausgang(int pin, int pegel)
{
	if (pin < 0) return;
	gpio_config_t c = {.pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_OUTPUT};
	gpio_config(&c);
	gpio_set_level(pin, pegel);
}

esp_err_t beruehrung_start(i2c_master_bus_handle_t bus, beruehrung_art_t art, uint8_t adresse, int int_pin, int rst_pin)
{
	art_jetzt = art;
	if (art == BERUEHRUNG_GT911) {
		/* INT low während des Resets wählt die Adresse 0x5D. */
		pin_ausgang(int_pin, 0);
		pin_ausgang(rst_pin, 0);
		vTaskDelay(pdMS_TO_TICKS(11));
		if (rst_pin >= 0) gpio_set_level(rst_pin, 1);
		vTaskDelay(pdMS_TO_TICKS(6));
		if (int_pin >= 0) gpio_set_direction(int_pin, GPIO_MODE_INPUT);
		vTaskDelay(pdMS_TO_TICKS(60));
	} else {
		pin_ausgang(rst_pin, 0);
		vTaskDelay(pdMS_TO_TICKS(5));
		if (rst_pin >= 0) gpio_set_level(rst_pin, 1);
		vTaskDelay(pdMS_TO_TICKS(210));
		if (int_pin >= 0) {
			gpio_config_t c = {.pin_bit_mask = 1ULL << int_pin, .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
			gpio_config(&c);
		}
	}
	i2c_device_config_t d = {
		.dev_addr_length = I2C_ADDR_BIT_LEN_7,
		.device_address = adresse,
		.scl_speed_hz = 400000,
	};
	esp_err_t e = i2c_master_bus_add_device(bus, &d, &geraet);
	if (e != ESP_OK) return e;
	uint8_t probe[1];
	e = art == BERUEHRUNG_GT911
	        ? i2c_master_transmit_receive(geraet, (const uint8_t[]){0x81, 0x4E}, 2, probe, 1, 50)
	        : i2c_master_transmit_receive(geraet, (const uint8_t[]){0x02}, 1, probe, 1, 50);
	bereit = e == ESP_OK;
	if (!bereit) ESP_LOGW(TAG, "Touch an 0x%02x antwortet nicht", adresse);
	return e;
}

static bool ft5x06(uint16_t *x, uint16_t *y)
{
	uint8_t r[5];
	if (i2c_master_transmit_receive(geraet, (const uint8_t[]){0x02}, 1, r, sizeof(r), 20) != ESP_OK) return false;
	if ((r[0] & 0x0F) == 0 || (r[0] & 0x0F) > 5) return false;
	*x = (uint16_t)(((r[1] & 0x0F) << 8) | r[2]);
	*y = (uint16_t)(((r[3] & 0x0F) << 8) | r[4]);
	return true;
}

/* -1: kein neuer Stand, 0: kein Finger, 1: Finger bei x, y. */
static int gt911(uint16_t *x, uint16_t *y)
{
	uint8_t status;
	if (i2c_master_transmit_receive(geraet, (const uint8_t[]){0x81, 0x4E}, 2, &status, 1, 20) != ESP_OK) return -1;
	if (!(status & 0x80)) return -1;
	int da = 0;
	if ((status & 0x0F) > 0) {
		uint8_t p[4];
		if (i2c_master_transmit_receive(geraet, (const uint8_t[]){0x81, 0x50}, 2, p, sizeof(p), 20) == ESP_OK) {
			*x = (uint16_t)(p[0] | (p[1] << 8));
			*y = (uint16_t)(p[2] | (p[3] << 8));
			da = 1;
		}
	}
	i2c_master_transmit(geraet, (const uint8_t[]){0x81, 0x4E, 0x00}, 3, 20);
	return da;
}

bool beruehrung_lesen(uint16_t *x, uint16_t *y)
{
	static bool zuletzt;
	static uint16_t lx, ly;
	if (!bereit) return false;
	if (art_jetzt == BERUEHRUNG_GT911) {
		/* Der GT911 meldet nur Neues; sonst gilt der letzte Stand. */
		int r = gt911(&lx, &ly);
		if (r >= 0) zuletzt = r == 1;
	} else {
		zuletzt = ft5x06(&lx, &ly);
	}
	*x = lx;
	*y = ly;
	return zuletzt;
}
