#include "akku.h"

#include "driver/gpio.h"
#include "freigabe.h"
#include "esp_timer.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "akku";

static akku_art_t art = AKKU_KEINER;
static akku_pins_t pins = {.adc = -1, .mess_ein = -1, .laden = -1, .geladen = -1, .vbus = -1, .cc1 = -1, .cc2 = -1};
static i2c_master_dev_handle_t bq;

/* Ein ADC-Pin: Einheit, Kanal und Kalibrierung. VBAT liegt an ADC1, CC an
 * ADC2; jede Einheit wird einmal angelegt. */
typedef struct {
	adc_oneshot_unit_handle_t einheit;
	adc_channel_t kanal;
	adc_cali_handle_t kali;
} adc_pin_t;

static adc_oneshot_unit_handle_t einheiten[2];
static adc_pin_t vbat, cc1, cc2;

static int prozent = -1;
static bool laedt, netzteil;
static akku_ladung_t ladung = LADUNG_AKKU;
static int netzteil_ma;

/*
 * Akkuspannung zu Ladezustand, grob nach üblichen LiPo-Kennlinien. 0 %
 * heißt hier: Die Waage muss aus (AKKU_LEER_MV), nicht der Akku ist leer.
 *
 * Grenze: Der Wächter TLV803EA30 setzt das Modul bei 3V3 unter 3,02 bis
 * 3,14 V zurück. Unter etwa 3,6 V Akku läuft der Abwärtswandler mit 100 %
 * Tastgrad und gibt VBAT minus etwa 0,3 V (Kabel, FET, Spule) weiter; der
 * Wächter greift damit bei VBAT 3,32 bis 3,45 V unter Last
 * (platine/README.md, Umschalten zwischen USB und Akku). Gemessen wird
 * unter Last (Anzeige an). Dazu kommen der Einbruch, wenn das WLAN sendet
 * (bis etwa 0,1 V mehr), und der Fehler des ADC samt Teiler (etwa
 * 0,05 V). 3,65 V lässt dafür 0,2 V über der oberen Wächtergrenze. Der
 * Ablauf schaltet erst nach drei Messungen in Folge auf 0 % ab
 * (AKKU_LEER_FOLGE in kern/ablauf.h).
 *
 * Die Punkte darüber sind die alte Kennlinie (3,65 V = 20 %), auf den
 * Bereich ab 3,65 V umgerechnet.
 */
#define AKKU_LEER_MV 3650

/*
 * Einschwingen des Akkuteilers nach dem Zuschalten: R10/R11 1 M / 1 M ergeben
 * 500 k Quellwiderstand, C5 (Rückplatine) und C16 (Hauptplatine) je 1 nF
 * zusammen 2 nF, also tau = 1 ms. Ausgeschaltet zieht R10 den Pin auf VBAT;
 * nach 5 tau ist der Rest unter 1 % (rund 20 mV bei VBAT/2). 10 ms lassen
 * Reserve für die Toleranz der Kondensatoren. Hält der Ton den Pin schon,
 * zählt die Zeit ab dessen Zuschalten.
 */
#define TEILER_EINSCHWINGEN_MS 10

/* Spannung, die am Akkuteiler nur mit eingelegtem Akku liegt. */
#define AKKU_DA_MIN_MV 3000
#define AKKU_DA_MAX_MV 4300

static const struct {
	int mv, prozent;
} KENNLINIE[] = {
	{AKKU_LEER_MV, 0}, {3700, 12}, {3750, 25}, {3800, 38}, {3900, 56}, {4000, 75}, {4100, 88}, {4200, 100},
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

static void eingang(int pin, bool pull_up)
{
	if (pin < 0) return;
	gpio_config_t c = {.pin_bit_mask = 1ULL << pin, .mode = GPIO_MODE_INPUT, .pull_up_en = pull_up};
	gpio_config(&c);
}

static esp_err_t adc_pin_start(int gpio, adc_pin_t *p)
{
	adc_unit_t u;
	esp_err_t e = adc_oneshot_io_to_channel(gpio, &u, &p->kanal);
	if (e != ESP_OK) return e;
	if (!einheiten[u]) {
		adc_oneshot_unit_init_cfg_t c = {.unit_id = u};
		e = adc_oneshot_new_unit(&c, &einheiten[u]);
		if (e != ESP_OK) return e;
	}
	p->einheit = einheiten[u];
	adc_oneshot_chan_cfg_t k = {.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
	e = adc_oneshot_config_channel(p->einheit, p->kanal, &k);
	if (e != ESP_OK) return e;
	p->kali = NULL;
#if ADC_CALI_SCHEME_CURVE_FITTING_SUPPORTED
	adc_cali_curve_fitting_config_t kc = {.unit_id = u, .chan = p->kanal, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
	if (adc_cali_create_scheme_curve_fitting(&kc, &p->kali) != ESP_OK) p->kali = NULL;
#elif ADC_CALI_SCHEME_LINE_FITTING_SUPPORTED
	adc_cali_line_fitting_config_t kc = {.unit_id = u, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
	if (adc_cali_create_scheme_line_fitting(&kc, &p->kali) != ESP_OK) p->kali = NULL;
#endif
	if (!p->kali) ESP_LOGW(TAG, "ADC an GPIO%d ohne Kalibrierung, Werte ungenau", gpio);
	return ESP_OK;
}

/* Mittel aus n Messungen in mV, -1 wenn keine gelang (ADC2 kann neben
 * dem WLAN belegt sein). */
static int adc_mv(const adc_pin_t *p, int n)
{
	if (!p->einheit) return -1;
	/* Die erste Wandlung nach dem Zuschalten verwerfen: Der Abtastkondensator
	 * des ADC trägt noch die Ladung des vorigen Kanals. */
	int verworfen;
	adc_oneshot_read(p->einheit, p->kanal, &verworfen);
	int summe = 0, gut = 0;
	for (int i = 0; i < n; i++) {
		int roh, mv;
		if (adc_oneshot_read(p->einheit, p->kanal, &roh) != ESP_OK) continue;
		if (p->kali && adc_cali_raw_to_voltage(p->kali, roh, &mv) == ESP_OK) summe += mv;
		else summe += roh * 3300 / 4095;
		gut++;
	}
	return gut ? summe / gut : -1;
}

/* Spannung an CC bei Rd = 5,1 k zu angebotenem Strom (USB Type-C,
 * vRd-USB 0,25 bis 0,61 V, vRd-1.5 0,70 bis 1,16 V, vRd-3.0 1,31 bis
 * 2,04 V). Der 10-k-Vorwiderstand zum Pin ändert daran nichts. */
static int cc_in_ma(int mv)
{
	if (mv < 200) return 0;
	if (mv < 660) return 500;
	if (mv < 1230) return 1500;
	return 3000;
}

static void cc_messen(void)
{
	int ma = 0, mv1 = -1, mv2 = -1;
	if (netzteil) {
		mv1 = adc_mv(&cc1, 4);
		mv2 = adc_mv(&cc2, 4);
		int a = cc_in_ma(mv1), b = cc_in_ma(mv2);
		ma = a > b ? a : b;
		if (mv1 < 0 && mv2 < 0) ma = netzteil_ma; /* nicht messbar, alten Wert behalten */
	}
	if (ma != netzteil_ma) {
		if (ma) ESP_LOGI(TAG, "Netzteil bietet %d mA (CC1 %d mV, CC2 %d mV)", ma, mv1, mv2);
		netzteil_ma = ma;
	}
}

esp_err_t akku_start_adc(const akku_pins_t *p)
{
	art = AKKU_ADC;
	pins = *p;
	/* CHRG und STDBY sind offene Kollektoren ohne Widerstand auf der Platine. */
	eingang(pins.laden, true);
	eingang(pins.geladen, true);
	eingang(pins.vbus, false);
	/* mess_ein ist BAT_MESS_EN und gehört components/freigabe (geteilt mit
	 * dem Lautsprecher); main.c legt es dort an. */
	esp_err_t e = adc_pin_start(pins.adc, &vbat);
	if (e != ESP_OK) return e;
	if (pins.cc1 >= 0 && adc_pin_start(pins.cc1, &cc1) != ESP_OK) ESP_LOGW(TAG, "CC1 nicht messbar");
	if (pins.cc2 >= 0 && adc_pin_start(pins.cc2, &cc2) != ESP_OK) ESP_LOGW(TAG, "CC2 nicht messbar");
	akku_messen();
	return ESP_OK;
}

static const char *ladung_text(akku_ladung_t l)
{
	switch (l) {
	case LADUNG_LAEDT: return "lädt";
	case LADUNG_VOLL: return "voll";
	case LADUNG_TEMPERATUR: return "USB, Laden angehalten: zu warm oder zu kalt";
	case LADUNG_NETZ: return "USB, Lader meldet nichts (kein Akku oder Fehler)";
	default: return "Akku";
	}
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
		if (pins.mess_ein >= 0) {
			int64_t seit_us = freigabe_an();
			int64_t rest_us = (int64_t)TEILER_EINSCHWINGEN_MS * 1000 - (esp_timer_get_time() - seit_us);
			/* Aufrunden und einen Tick dazu: vTaskDelay endet frühestens am
			 * nächsten Tick, nicht nach einer vollen Tickdauer. */
			if (rest_us > 0) vTaskDelay(pdMS_TO_TICKS((uint32_t)((rest_us + 999) / 1000)) + 1);
		}
		int mv = adc_mv(&vbat, 8);
		if (pins.mess_ein >= 0) freigabe_aus();
		int vbat_mv = mv >= 0 ? (int)((float)mv * pins.teiler) : -1;
		if (vbat_mv >= 0) prozent = prozent_aus_mv(vbat_mv);
		bool chrg = pins.laden >= 0 && gpio_get_level(pins.laden) == 0;
		bool stdby = pins.geladen >= 0 && gpio_get_level(pins.geladen) == 0;
		laedt = chrg;
		netzteil = (pins.vbus >= 0 && gpio_get_level(pins.vbus) == 1) || chrg || stdby;
		/* Beide Ausgänge hochohmig bei USB: Der TP4056 lädt nicht, weil der
		 * Fühler außerhalb etwa 3 bis 43 °C liegt, kein Akku steckt oder VCC
		 * zu tief ist (Datenblatt, Charge status indicator). Die Signale
		 * unterscheiden das nicht. Liegt am Akku eine Spannung, die nur ein
		 * Akku hat, ist es die Temperatur. */
		bool akku_da = vbat_mv >= AKKU_DA_MIN_MV && vbat_mv <= AKKU_DA_MAX_MV;
		akku_ladung_t l = !netzteil ? LADUNG_AKKU
		                  : chrg    ? LADUNG_LAEDT
		                  : stdby   ? LADUNG_VOLL
		                  : akku_da ? LADUNG_TEMPERATUR
		                            : LADUNG_NETZ;
		if (l != ladung) {
			ESP_LOGI(TAG, "%s", ladung_text(l));
			ladung = l;
		}
		cc_messen();
	} else if (art == AKKU_BQ27220) {
		int16_t soc, strom;
		if (bq_lesen(0x2C, &soc)) prozent = soc < 0 ? 0 : soc > 100 ? 100 : soc;
		if (bq_lesen(0x0C, &strom)) {
			laedt = strom > 5;
			netzteil = strom >= 0;
			ladung = !netzteil ? LADUNG_AKKU : laedt ? LADUNG_LAEDT : LADUNG_VOLL;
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

akku_ladung_t akku_ladung(void)
{
	return ladung;
}

int akku_netzteil_ma(void)
{
	return netzteil_ma;
}
