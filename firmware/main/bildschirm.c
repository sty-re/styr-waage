#include "bildschirm.h"

#include <stdio.h>

#include "ablauf.h"
#include "aktualisieren.h"
#include "beruehrung.h"
#include "board.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "geraet.h"
#include "messung.h"
#include "oberflaeche.h"
#include "sdkconfig.h"
#include "soc/soc_caps.h"

static const char *TAG = "anzeige";

#define STREIFEN 48
#define LICHT_KANAL LEDC_CHANNEL_0
#define LICHT_AUFLOESUNG LEDC_TIMER_10_BIT

static esp_lcd_panel_handle_t panel;
static esp_err_t panel_start(void);
static lv_display_t *anzeige;
static lv_indev_t *finger;
static TaskHandle_t aufgabe;
/* Eine Eingabe ist da (Drehen, Knopf, Touch): sofort zeichnen statt auf
 * den nächsten Takt von LVGL zu warten. */
static volatile bool anstoss;
static SemaphoreHandle_t lvgl_sperre;
static i2c_master_bus_handle_t i2c;
static int licht_prozent = 60;

/* Messen der Oberfläche (CONFIG_STYR_MESSEN_OBERFLAECHE). */
#if CONFIG_STYR_MESSEN_OBERFLAECHE
#define MESSEN 1
#else
#define MESSEN 0
#endif

static uint64_t messen_us(void)
{
	return (uint64_t)esp_timer_get_time();
}
static bool an = true;

bool bildschirm_sperren(uint32_t warte_ms)
{
	return xSemaphoreTakeRecursive(lvgl_sperre, pdMS_TO_TICKS(warte_ms)) == pdTRUE;
}

void bildschirm_freigeben(void)
{
	xSemaphoreGiveRecursive(lvgl_sperre);
}

i2c_master_bus_handle_t bildschirm_i2c(void)
{
	return i2c;
}

static void licht_setzen(int prozent)
{
	if (board.licht_pwm < 0) return;
	uint32_t voll = (1u << LICHT_AUFLOESUNG) - 1;
	ledc_set_duty(LEDC_LOW_SPEED_MODE, LICHT_KANAL, voll * (uint32_t)prozent / 100u);
	ledc_update_duty(LEDC_LOW_SPEED_MODE, LICHT_KANAL);
}

void bildschirm_licht(int prozent)
{
	licht_prozent = prozent;
	if (an) licht_setzen(prozent);
}

/* Dauer von n Bildern beim eingestellten Timing, aufgerundet. */
static uint32_t bilder_ms(int n)
{
	uint32_t zeile = 800u + board.hsync_puls + board.hsync_hinten + board.hsync_vorn;
	uint32_t bild = 480u + board.vsync_puls + board.vsync_hinten + board.vsync_vorn;
	return (uint32_t)((uint64_t)zeile * bild * n * 1000u / board.pclk_hz) + 1;
}

/*
 * Ein- und Ausschalten nach dem Datenblatt des Panels (docs/display.md,
 * PDF-Seite 13, "Power ON/OFF" und "Enter/Exit Standby").
 *
 * Voreinstellung: Das Panel bleibt versorgt. Aus: Licht aus, DISP low,
 * dann laufen PCLK und Sync noch 10 Bilder, bis das Panel im Standby ist.
 * An: DISP high, das Panel zeigt nach gut 10 Bildern das Bild, deshalb das
 * Licht danach.
 *
 * Mit CONFIG_STYR_PANEL_STROMLOS (zum Messen an R71) zusätzlich: Nach dem
 * Standby gibt der Treiber alle Panelpins frei (hochohmig), dann geht
 * GPIO4 high und die Panel-Logik aus. An: GPIO4 low, das Gate-RC (R73,
 * C38) lässt +3V3_LCD in etwa 1,5 bis 3 ms ansteigen, der interne Reset
 * des Panels braucht weitere 10 ms (S. 13); danach Signale und DISP.
 */
#if CONFIG_STYR_PANEL_STROMLOS
#define PANEL_STROMLOS (board.anzeige_aus >= 0)
#else
#define PANEL_STROMLOS false
#endif
#define PANEL_ANLAUF_MS 20

void bildschirm_aus(void)
{
	if (!an) return;
	an = false;
	licht_setzen(0);
	if (!panel || board.lcd_disp < 0) return;
	esp_lcd_panel_disp_on_off(panel, false);
	vTaskDelay(pdMS_TO_TICKS(bilder_ms(10) + 20));
	if (!PANEL_STROMLOS) return;
	bildschirm_sperren(portMAX_DELAY);
	esp_lcd_panel_del(panel);
	panel = NULL;
	bildschirm_freigeben();
	gpio_set_level(board.anzeige_aus, 1);
}

void bildschirm_an(void)
{
	if (an) return;
	uint32_t licht_nach = 40;
	if (PANEL_STROMLOS && !panel) {
		gpio_set_level(board.anzeige_aus, 0);
		vTaskDelay(pdMS_TO_TICKS(PANEL_ANLAUF_MS));
		bildschirm_sperren(portMAX_DELAY);
		esp_err_t e = panel_start();
		bildschirm_freigeben();
		if (e != ESP_OK) {
			ESP_LOGE(TAG, "Panel geht nach dem Schlafen nicht: %s", esp_err_to_name(e));
			return;
		}
		licht_nach = bilder_ms(12);
	} else if (panel && board.lcd_disp >= 0) {
		esp_lcd_panel_disp_on_off(panel, true);
		licht_nach = bilder_ms(12);
	}
	an = true;
	if (bildschirm_sperren(100)) {
		lv_obj_invalidate(lv_screen_active());
		bildschirm_freigeben();
	}
	/* Licht erst nach einem Bild, sonst blitzt der alte Inhalt auf. */
	vTaskDelay(pdMS_TO_TICKS(licht_nach));
	licht_setzen(licht_prozent);
}

/* Der Streifen ist im Bildspeicher: LVGL darf den Puffer wieder nehmen.
 * Mit DMA2D kommt das aus der Unterbrechung, sonst sofort aus
 * esp_lcd_panel_draw_bitmap(). */
static bool kopie_fertig(esp_lcd_panel_handle_t p, const esp_lcd_rgb_panel_event_data_t *e, void *ctx)
{
	(void)p;
	(void)e;
	(void)ctx;
	if (anzeige) lv_display_flush_ready(anzeige);
	return false;
}

static void flush(lv_display_t *d, const lv_area_t *b, uint8_t *px)
{
	/* Ohne Panel (Versorgung aus) zeichnet bildschirm_an() beim Wecken alles neu.
	 * Die Kopie in den Bildspeicher im PSRAM macht DMA2D, während LVGL
	 * schon den nächsten Streifen in den zweiten Puffer zeichnet. Gemessen
	 * wird nur, wie lange das Anstoßen dauert. */
	uint64_t ab = MESSEN ? messen_us() : 0;
	esp_err_t e = panel ? esp_lcd_panel_draw_bitmap(panel, b->x1, b->y1, b->x2 + 1, b->y2 + 1, px) : ESP_FAIL;
	if (MESSEN) messung_dauer("Streifen in den Bildspeicher", messen_us() - ab);
	if (e != ESP_OK) lv_display_flush_ready(d);
}

static uint32_t uhr(void)
{
	return (uint32_t)(esp_timer_get_time() / 1000);
}

/* Touch über I2C liest eine eigene Aufgabe alle 10 ms; LVGL nimmt nur den
 * letzten Stand, die Bildschirmaufgabe wartet nie auf den Bus (bei einem
 * hängenden Bus bis 40 ms). Ändert sich etwas, stößt sie das nächste Bild
 * an. */
#define TOUCH_TAKT_MS 10
static portMUX_TYPE touch_mux = portMUX_INITIALIZER_UNLOCKED;
static struct {
	bool da;
	uint16_t x, y;
} touch;

static volatile bool finger_verwerfen;

bool bildschirm_finger_da(void)
{
	uint16_t x, y;
	return i2c && beruehrung_lesen(&x, &y);
}

void bildschirm_finger_verwerfen(void) { finger_verwerfen = true; }

static void beruehrung_aufgabe(void *arg)
{
	(void)arg;
	for (;;) {
		if (!an) {
			vTaskDelay(pdMS_TO_TICKS(100));
			continue;
		}
		uint16_t x = 0, y = 0;
		uint64_t ab = MESSEN ? messen_us() : 0;
		bool da = beruehrung_lesen(&x, &y);
		if (!da) finger_verwerfen = false;
		else if (finger_verwerfen) da = false;
		if (MESSEN) messung_dauer("Touch lesen (I2C, eigene Aufgabe)", messen_us() - ab);
		portENTER_CRITICAL(&touch_mux);
		bool neu = da != touch.da || (da && (x != touch.x || y != touch.y));
		touch.da = da;
		if (da) {
			touch.x = x;
			touch.y = y;
		}
		portEXIT_CRITICAL(&touch_mux);
		if (neu) bildschirm_anstossen();
		vTaskDelay(pdMS_TO_TICKS(TOUCH_TAKT_MS));
	}
}

static void beruehrung_lesen_lvgl(lv_indev_t *i, lv_indev_data_t *d)
{
	(void)i;
	portENTER_CRITICAL(&touch_mux);
	d->point.x = touch.x;
	d->point.y = touch.y;
	d->state = touch.da ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
	portEXIT_CRITICAL(&touch_mux);
}

void bildschirm_anstossen(void)
{
	anstoss = true;
	if (aufgabe) xTaskNotifyGive(aufgabe);
}

static void tipp(void *ctx, eingabe_t e, int wert, const char *text)
{
	(void)ctx;
	geraet_eingabe(e, wert, text);
}

#define SPERRE_MS 5

static void bildschirm_aufgabe(void *arg)
{
	(void)arg;
	sicht_t s;
	bool gezeichnet = false;
	uint64_t bericht_us = 0;
	for (;;) {
		aktualisieren_wachhund();
		/* Hält eine andere Aufgabe den Ablauf länger als SPERRE_MS, bleibt
		 * die Seite diesmal, wie sie ist; LVGL zeichnet trotzdem. */
		uint64_t ab = MESSEN ? messen_us() : 0;
		if (an && geraet_sperren_bis(SPERRE_MS)) {
			if (MESSEN) messung_dauer("Warten auf die Sperre des Ablaufs", messen_us() - ab);
			ablauf_sicht(&ablauf, &s);
			bildschirm_sperren(portMAX_DELAY);
			if (MESSEN) {
				messung_abschnitt(messung_seite_name(s.seite));
				messung_zeigen_start();
			}
			oberflaeche_zeigen(&s);
			if (MESSEN) messung_zeigen_ende();
			bildschirm_freigeben();
			geraet_freigeben();
		} else if (an && MESSEN) {
			messung_dauer("Sperre des Ablaufs nicht bekommen", messen_us() - ab);
		}
		if (MESSEN && messen_us() - bericht_us > 10000000u) {
			static char bericht[6 * 1024];
			bericht_us = messen_us();
			bildschirm_sperren(portMAX_DELAY);
			messung_bericht(bericht, sizeof(bericht));
			bildschirm_freigeben();
			printf("%s\n", bericht);
		}
		bildschirm_sperren(portMAX_DELAY);
		if (anstoss) {
			/* Touch gleich lesen und das Bild jetzt zeichnen, nicht erst im
			 * nächsten Takt von LVGL. */
			anstoss = false;
			lv_timer_ready(lv_indev_get_read_timer(finger));
			lv_timer_ready(lv_display_get_refr_timer(anzeige));
		}
		uint32_t warte = lv_timer_handler();
		bildschirm_freigeben();
		if (an && !gezeichnet) {
			/* Das erste Bild ist draußen: zählt für das Bestätigen einer
			 * neuen Fassung (aktualisieren.h). */
			gezeichnet = true;
			geraet_sperren();
			ablauf_anzeige_laeuft(&ablauf);
			geraet_freigeben();
		}
		if (warte < 5) warte = 5;
		if (warte > 15) warte = 15;
		/* Warten bis zum nächsten Takt, oder kürzer, wenn eine Eingabe
		 * anstößt. */
		ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(warte));
	}
}

static esp_err_t panel_start(void)
{
	esp_lcd_rgb_panel_config_t c = {
		.clk_src = LCD_CLK_SRC_DEFAULT,
		.timings =
			{
				.pclk_hz = board.pclk_hz,
				.h_res = 800,
				.v_res = 480,
				.hsync_pulse_width = board.hsync_puls,
				.hsync_back_porch = board.hsync_hinten,
				.hsync_front_porch = board.hsync_vorn,
				.vsync_pulse_width = board.vsync_puls,
				.vsync_back_porch = board.vsync_hinten,
				.vsync_front_porch = board.vsync_vorn,
				.flags.pclk_active_neg = board.pclk_fallend,
			},
		.data_width = 16,
		.in_color_format = LCD_COLOR_FMT_RGB565,
		.out_color_format = LCD_COLOR_FMT_RGB565,
		.num_fbs = 1,
		.dma_burst_size = 64,
		.hsync_gpio_num = board.lcd_hsync,
		.vsync_gpio_num = board.lcd_vsync,
		.de_gpio_num = board.lcd_de,
		.pclk_gpio_num = board.lcd_pclk,
		.disp_gpio_num = board.lcd_disp,
		.flags.fb_in_psram = 1,
	};
	for (int i = 0; i < 16; i++) c.data_gpio_nums[i] = board.lcd_daten[i];
	esp_lcd_panel_handle_t p;
	esp_err_t e = esp_lcd_new_rgb_panel(&c, &p);
	if (e != ESP_OK) return e;
	ESP_ERROR_CHECK(esp_lcd_panel_reset(p));
	ESP_ERROR_CHECK(esp_lcd_panel_init(p));
#if SOC_DMA2D_SUPPORTED
	/* Die Streifen kopiert DMA2D in den Bildspeicher, nicht die CPU. */
	e = esp_lcd_rgb_panel_enable_dma2d(p);
	if (e != ESP_OK) ESP_LOGW(TAG, "ohne DMA2D, die CPU kopiert: %s", esp_err_to_name(e));
#endif
	esp_lcd_rgb_panel_event_callbacks_t cb = {.on_color_trans_done = kopie_fertig};
	ESP_ERROR_CHECK(esp_lcd_rgb_panel_register_event_callbacks(p, &cb, NULL));
	if (board.lcd_disp >= 0) esp_lcd_panel_disp_on_off(p, true);
	panel = p;
	return ESP_OK;
}

static void licht_start(int helligkeit)
{
	if (board.licht_pwm < 0) return;
	ledc_timer_config_t t = {
		.speed_mode = LEDC_LOW_SPEED_MODE,
		.duty_resolution = LICHT_AUFLOESUNG,
		.timer_num = LEDC_TIMER_0,
		.freq_hz = board.licht_pwm_hz,
		.clk_cfg = LEDC_AUTO_CLK,
	};
	ESP_ERROR_CHECK(ledc_timer_config(&t));
	ledc_channel_config_t k = {
		.gpio_num = board.licht_pwm,
		.speed_mode = LEDC_LOW_SPEED_MODE,
		.channel = LICHT_KANAL,
		.timer_sel = LEDC_TIMER_0,
		.duty = 0,
		.hpoint = 0,
	};
	ESP_ERROR_CHECK(ledc_channel_config(&k));
	licht_prozent = helligkeit;
}

esp_err_t bildschirm_start(int helligkeit)
{
	lvgl_sperre = xSemaphoreCreateRecursiveMutex();
	if (board.anzeige_aus >= 0) {
		/* Seit dem Reset versorgt (Pull-down am Gate); erst den Pegel,
		 * dann den Ausgang, damit das Panel nicht kurz ausgeht. */
		gpio_set_level(board.anzeige_aus, 0);
		gpio_config_t g = {.pin_bit_mask = 1ULL << board.anzeige_aus, .mode = GPIO_MODE_OUTPUT};
		gpio_config(&g);
	}
	licht_start(helligkeit);

	i2c_master_bus_config_t bc = {
		.i2c_port = -1,
		.sda_io_num = board.i2c_sda,
		.scl_io_num = board.i2c_scl,
		.clk_source = I2C_CLK_SRC_DEFAULT,
		.glitch_ignore_cnt = 7,
		.flags.enable_internal_pullup = 1,
	};
	esp_err_t e = i2c_new_master_bus(&bc, &i2c);
	if (e != ESP_OK) ESP_LOGE(TAG, "I2C für den Touch geht nicht: %s", esp_err_to_name(e));
	else beruehrung_start(i2c, board.beruehrung, board.touch_adresse, board.touch_int, board.touch_rst);

	e = panel_start();
	if (e != ESP_OK) {
		ESP_LOGE(TAG, "Panel geht nicht: %s", esp_err_to_name(e));
		return e;
	}

	lv_init();
	lv_tick_set_cb(uhr);
	anzeige = lv_display_create(800, 480);
	lv_display_set_color_format(anzeige, LV_COLOR_FORMAT_RGB565);
	size_t groesse = 800 * STREIFEN * 2;
	void *p1 = heap_caps_malloc(groesse, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
	void *p2 = heap_caps_malloc(groesse, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA);
	if (!p1 || !p2) return ESP_ERR_NO_MEM;
	lv_display_set_buffers(anzeige, p1, p2, groesse, LV_DISPLAY_RENDER_MODE_PARTIAL);
	lv_display_set_flush_cb(anzeige, flush);
	if (MESSEN) messung_start(anzeige, messen_us);

	finger = lv_indev_create();
	lv_indev_set_type(finger, LV_INDEV_TYPE_POINTER);
	lv_indev_set_read_cb(finger, beruehrung_lesen_lvgl);

	oberflaeche_start(tipp, NULL);
	xTaskCreate(bildschirm_aufgabe, "bildschirm", 8192, NULL, 5, &aufgabe);
	if (i2c) xTaskCreate(beruehrung_aufgabe, "beruehrung", 3072, NULL, 6, NULL);
	/* Erst zeichnen, dann Licht. */
	vTaskDelay(pdMS_TO_TICKS(50));
	licht_setzen(licht_prozent);
	return ESP_OK;
}
