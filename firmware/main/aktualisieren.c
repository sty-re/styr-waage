#include "aktualisieren.h"

#include <string.h>

#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_task_wdt.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "geraet.h"
#include "sdkconfig.h"

static const char *TAG = "aktualisieren";

/* Wie lange eine der drei Aufgaben hängen darf, bevor der Watchdog die
 * neue Fassung neu startet. Länger als jeder gewollte Halt (Wandler
 * 500 ms, Netz in eigenen Aufgaben). */
#define WACHHUND_MS 10000

static volatile bool auf_probe;

static uint32_t leerlauf_maske(void)
{
	uint32_t m = 0;
#if CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU0
	m |= 1u << 0;
#endif
#if CONFIG_ESP_TASK_WDT_CHECK_IDLE_TASK_CPU1
	m |= 1u << 1;
#endif
	return m;
}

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

bool aktualisieren_neu(void)
{
	esp_ota_img_states_t s;
	const esp_partition_t *p = esp_ota_get_running_partition();
	if (esp_ota_get_state_partition(p, &s) != ESP_OK || s != ESP_OTA_IMG_PENDING_VERIFY) return false;
	ESP_LOGW(TAG, "Fassung %s auf Probe", esp_app_get_description()->version);
	esp_task_wdt_config_t c = {
		.timeout_ms = WACHHUND_MS,
		.idle_core_mask = leerlauf_maske(),
		.trigger_panic = true,
	};
	if (esp_task_wdt_reconfigure(&c) != ESP_OK) ESP_LOGE(TAG, "Watchdog nicht umgestellt");
	auf_probe = true;
	return true;
}

void aktualisieren_wachhund(void)
{
	bool dabei = esp_task_wdt_status(NULL) == ESP_OK;
	if (!auf_probe) {
		if (dabei) esp_task_wdt_delete(NULL);
		return;
	}
	if (!dabei) esp_task_wdt_add(NULL);
	esp_task_wdt_reset();
}

void aktualisieren_bestaetigen(void)
{
	esp_ota_img_states_t s;
	const esp_partition_t *p = esp_ota_get_running_partition();
	if (esp_ota_get_state_partition(p, &s) == ESP_OK && s == ESP_OTA_IMG_PENDING_VERIFY) {
		esp_ota_mark_app_valid_cancel_rollback();
		ESP_LOGI(TAG, "Fassung %s bestätigt", esp_app_get_description()->version);
	}
	/* Zurück zum gewohnten Watchdog: nur melden, nicht neu starten. Die
	 * Aufgaben tragen sich beim nächsten Durchlauf selbst aus. */
	auf_probe = false;
	esp_task_wdt_config_t c = {
		.timeout_ms = CONFIG_ESP_TASK_WDT_TIMEOUT_S * 1000,
		.idle_core_mask = leerlauf_maske(),
#if CONFIG_ESP_TASK_WDT_PANIC
		.trigger_panic = true,
#else
		.trigger_panic = false,
#endif
	};
	esp_task_wdt_reconfigure(&c);
}

void aktualisieren_zurueck(void)
{
	ESP_LOGE(TAG, "Fassung %s nicht bestätigt, zurück zur alten", esp_app_get_description()->version);
	/* Rollback jetzt statt beim nächsten Start: gleiche Wirkung, nur ohne
	 * einen Neustart in der neuen Fassung dazwischen. Gibt es keine alte
	 * (frisch per USB geflasht), startet die Waage einfach neu. */
	esp_ota_mark_app_invalid_rollback_and_reboot();
	aktualisieren_neustart();
}

void aktualisieren_neustart(void)
{
	vTaskDelay(pdMS_TO_TICKS(200));
	esp_restart();
}
