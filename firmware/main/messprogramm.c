#include "messprogramm.h"

#include <stdio.h>

#include "board.h"
#include "drehgeber.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "speicher.h"
#include "waage.h"
#include "wandler.h"

#ifndef CONFIG_STYR_MESS_HZ
#define CONFIG_STYR_MESS_HZ 40
#endif

static void messen(void *arg)
{
	(void)arg;
	abgleich_t a = {.null_roh = 0, .faktor = 0.0f, .gueltig = false};
	bool abgeglichen = speicher_abgleich_lesen(&a);
	wandler_rate_t rate = CONFIG_STYR_MESS_HZ >= 640 ? WANDLER_640HZ : CONFIG_STYR_MESS_HZ >= 40 ? WANDLER_40HZ : WANDLER_10HZ;
	if (wandler_start(board.wandler_dout, board.wandler_sclk, board.wandler_bruecke, rate) != ESP_OK) {
		printf("# fehler: der Wandler antwortet nicht\n");
		vTaskDelete(NULL);
	}
	drehgeber_start(board.dreh_a, board.dreh_b, board.taster, board.zaehler_je_raste, board.dreh_pull_intern);
	static waage_t w;
	waage_start(&w, &a, wandler_takt_hz());

	printf("# styr-messung 1\n# takt_hz=%.1f\n# faktor=%.9g\n# null_roh=%ld\n# abgeglichen=%d\n",
	       (double)wandler_takt_hz(), abgeglichen ? (double)a.faktor : 0.0, (long)a.null_roh, abgeglichen ? 1 : 0);
	printf("ms,roh,gramm,stabil,marke\n");
	int marke = 0;
	for (;;) {
		int32_t roh;
		bool voll;
		if (wandler_lesen(&roh, &voll, 500) != ESP_OK) {
			printf("# kein Wert\n");
			continue;
		}
		waage_messung(&w, roh, voll);
		int wert;
		/* Der Drehgeber wird mit jeder Messung abgefragt; bei 40 Hz reicht das
		 * zum Entprellen. */
		dreh_ereignis_t d = drehgeber_abfragen(&wert);
		if (d == DREH_KURZ) marke++;
		if (d == DREH_LANG) waage_tara(&w);
		printf("%lu,%ld,%.2f,%d,%d\n", (unsigned long)(esp_timer_get_time() / 1000), (long)roh, (double)w.netto_g,
		       w.stabil ? 1 : 0, marke);
	}
}

void messprogramm_starten(void)
{
	xTaskCreate(messen, "messprogramm", 6144, NULL, 10, NULL);
}
