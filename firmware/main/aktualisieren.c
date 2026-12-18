#include "aktualisieren.h"

#include <string.h>

#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "geraet.h"

static const char *TAG = "aktualisieren";

void aktualisieren_beim_start(void)
{
	const esp_partition_t *kaputt = esp_ota_get_last_invalid_partition();
	esp_app_desc_t d;
	if (!kaputt || esp_ota_get_partition_description(kaputt, &d) != ESP_OK) return;
	if (strcmp(d.version, esp_app_get_description()->version) == 0) return;
	ESP_LOGW(TAG, "Fassung %s ist nicht gestartet, gesperrt für 24 h", d.version);
	geraet_sperren();
	ablauf_ota_gescheitert(&ablauf, d.version);
	geraet_freigeben();
}

void aktualisieren_bestaetigen(void)
{
	esp_ota_img_states_t s;
	const esp_partition_t *p = esp_ota_get_running_partition();
	if (esp_ota_get_state_partition(p, &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY) {
		esp_ota_mark_app_valid_cancel_rollback();
		ESP_LOGI(TAG, "Fassung %s bestätigt", esp_app_get_description()->version);
	}
}

void aktualisieren_neustart(void)
{
	vTaskDelay(pdMS_TO_TICKS(200));
	esp_restart();
}
