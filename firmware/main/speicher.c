#include "speicher.h"

#include <string.h>

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#if CONFIG_NVS_ENCRYPTION
#include "nvs_sec_provider.h"
#endif

static const char *TAG = "speicher";
static const char *RAUM = "styr";

esp_err_t speicher_start(void)
{
	esp_err_t e;
#if CONFIG_NVS_ENCRYPTION
	nvs_sec_cfg_t cfg = {0};
	nvs_sec_scheme_t *verfahren = NULL;
	nvs_sec_config_hmac_t hc = NVS_SEC_PROVIDER_CFG_HMAC_DEFAULT();
	ESP_ERROR_CHECK(nvs_sec_provider_register_hmac(&hc, &verfahren));
	e = nvs_flash_read_security_cfg_v2(verfahren, &cfg);
	if (e != ESP_OK) {
		/* Erster Start: Schlüssel aus dem HMAC-Schlüssel im eFuse ableiten. */
		ESP_LOGW(TAG, "NVS-Schlüssel neu erzeugen");
		ESP_ERROR_CHECK(nvs_flash_generate_keys_v2(verfahren, &cfg));
	}
	e = nvs_flash_secure_init(&cfg);
	if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
		ESP_ERROR_CHECK(nvs_flash_erase());
		e = nvs_flash_secure_init(&cfg);
	}
#else
	e = nvs_flash_init();
	if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
		ESP_ERROR_CHECK(nvs_flash_erase());
		e = nvs_flash_init();
	}
#endif
	return e;
}

static bool blob_lesen(const char *k, void *ziel, size_t groesse)
{
	nvs_handle_t h;
	if (nvs_open(RAUM, NVS_READONLY, &h) != ESP_OK) return false;
	size_t n = groesse;
	bool ok = nvs_get_blob(h, k, ziel, &n) == ESP_OK && n == groesse;
	nvs_close(h);
	return ok;
}

static void blob_schreiben(const char *k, const void *quelle, size_t groesse)
{
	nvs_handle_t h;
	if (nvs_open(RAUM, NVS_READWRITE, &h) != ESP_OK) return;
	if (nvs_set_blob(h, k, quelle, groesse) == ESP_OK) nvs_commit(h);
	else ESP_LOGE(TAG, "%s nicht gesichert", k);
	nvs_close(h);
}

static bool text_lesen(nvs_handle_t h, const char *k, char *ziel, size_t groesse)
{
	size_t n = groesse;
	return nvs_get_str(h, k, ziel, &n) == ESP_OK;
}

/* Im NVS steht der Abgleich als feste Struktur mit Kennung, damit eine
 * spätere Fassung ein anderes Format erkennt. SWA2 hat die gelernten
 * Auflageplatten dazu; ein Abgleich im alten Format SWA1 gilt nicht mehr,
 * die Waage will dann neu abgeglichen werden. */
typedef struct {
	int32_t null_roh;
	uint8_t alter;
	uint8_t da;
} platte_nvs_t;

typedef struct {
	uint32_t kennung;
	int32_t null_roh;
	float faktor;
	platte_nvs_t platten[PLATTEN_MAX];
	int32_t traeger_roh;
	uint8_t traeger_da;
} abgleich_nvs_t;
#define ABGLEICH_KENNUNG 0x53574132u /* "SWA2" */

bool speicher_abgleich_lesen(abgleich_t *a)
{
	abgleich_nvs_t n;
	if (!blob_lesen("abgleich", &n, sizeof(n)) || n.kennung != ABGLEICH_KENNUNG) return false;
	memset(a, 0, sizeof(*a));
	a->null_roh = n.null_roh;
	a->faktor = n.faktor;
	a->gueltig = true;
	for (int i = 0; i < PLATTEN_MAX; i++)
		a->platten[i] = (platte_t){.null_roh = n.platten[i].null_roh, .alter = n.platten[i].alter, .da = n.platten[i].da != 0};
	a->traeger_roh = n.traeger_roh;
	a->traeger_da = n.traeger_da != 0;
	return true;
}

void speicher_abgleich_schreiben(const abgleich_t *a)
{
	abgleich_nvs_t n = {.kennung = ABGLEICH_KENNUNG,
	                    .null_roh = a->null_roh,
	                    .faktor = a->faktor,
	                    .traeger_roh = a->traeger_roh,
	                    .traeger_da = a->traeger_da};
	for (int i = 0; i < PLATTEN_MAX; i++)
		n.platten[i] = (platte_nvs_t){.null_roh = a->platten[i].null_roh, .alter = a->platten[i].alter, .da = a->platten[i].da};
	blob_schreiben("abgleich", &n, sizeof(n));
}

typedef struct {
	uint32_t kennung;
	einstellungen_t daten;
} einstellungen_nvs_t;
#define EINST_KENNUNG 0x53574533u /* "SWE3" */

static void ton_vorgaben_pruefen(einstellungen_t *e)
{
	if (!e->ton_gesetzt) {
		e->lautstaerke = TON_LAUTSTAERKE_STANDARD;
		e->ton_rueckmeldung = 1;
		e->ton_timer = 1;
		e->ton_stumm = 0;
		e->ton_gesetzt = 1;
	} else if (e->lautstaerke > 100) {
		e->lautstaerke = 100;
	}
}

void speicher_einstellungen_lesen(einstellungen_t *e)
{
	einstellungen_nvs_t neu;
	if (blob_lesen("einst3", &neu, sizeof(neu)) && neu.kennung == EINST_KENNUNG &&
	    neu.daten.helligkeit >= 10 && neu.daten.helligkeit <= 100 && neu.daten.schlaf_min >= 1 &&
	    neu.daten.schlaf_min <= 30) {
		*e = neu.daten;
		if (e->standard_einheit >= EINHEIT_ANZAHL) e->standard_einheit = EINHEIT_G;
		if (!e->kuerzel_gesetzt) {
			kuerzel_standard(e->kuerzel);
			e->kuerzel_gesetzt = 1;
		} else {
			kuerzel_pruefen(e->kuerzel);
		}
		ton_vorgaben_pruefen(e);
		return;
	}
	/* Rückwärtskompatibel zur Fassung SWE2 ohne Toneinstellungen. */
	struct {
		uint32_t kennung;
		uint8_t helligkeit;
		uint8_t schlaf_min;
		uint8_t standard_einheit;
		uint8_t kuerzel_gesetzt;
		uint8_t kuerzel[AUSLOESER_ANZAHL];
	} alt2;
	if (blob_lesen("einst2", &alt2, sizeof(alt2)) && alt2.kennung == 0x53574532u &&
	    alt2.helligkeit >= 10 && alt2.helligkeit <= 100 && alt2.schlaf_min >= 1 && alt2.schlaf_min <= 30) {
		e->helligkeit = alt2.helligkeit;
		e->schlaf_min = alt2.schlaf_min;
		e->standard_einheit = alt2.standard_einheit < EINHEIT_ANZAHL ? alt2.standard_einheit : EINHEIT_G;
		if (alt2.kuerzel_gesetzt) {
			memcpy(e->kuerzel, alt2.kuerzel, sizeof(e->kuerzel));
			kuerzel_pruefen(e->kuerzel);
		} else {
			kuerzel_standard(e->kuerzel);
		}
		e->kuerzel_gesetzt = 1;
		ton_vorgaben_pruefen(e);
		return;
	}
	/* Rückwärtskompatibel zur ersten Fassung mit zwei Byte. */
	struct {
		uint8_t helligkeit;
		uint8_t schlaf_min;
	} alt;
	if (blob_lesen("einst", &alt, sizeof(alt)) && alt.helligkeit >= 10 && alt.helligkeit <= 100 &&
	    alt.schlaf_min >= 1 && alt.schlaf_min <= 30) {
		e->helligkeit = alt.helligkeit;
		e->schlaf_min = alt.schlaf_min;
	}
	kuerzel_standard(e->kuerzel);
	e->kuerzel_gesetzt = 1;
	ton_vorgaben_pruefen(e);
}

void speicher_einstellungen_schreiben(const einstellungen_t *e)
{
	einstellungen_nvs_t neu = {.kennung = EINST_KENNUNG, .daten = *e};
	blob_schreiben("einst3", &neu, sizeof(neu));
}

bool speicher_wlan_lesen(char ssid[33], char kennwort[65])
{
	nvs_handle_t h;
	if (nvs_open(RAUM, NVS_READONLY, &h) != ESP_OK) return false;
	bool ok = text_lesen(h, "ssid", ssid, 33);
	if (!text_lesen(h, "kennwort", kennwort, 65)) kennwort[0] = '\0';
	nvs_close(h);
	return ok && ssid[0];
}

void speicher_wlan_schreiben(const char *ssid, const char *kennwort)
{
	nvs_handle_t h;
	if (nvs_open(RAUM, NVS_READWRITE, &h) != ESP_OK) return;
	nvs_set_str(h, "ssid", ssid);
	nvs_set_str(h, "kennwort", kennwort);
	nvs_commit(h);
	nvs_close(h);
}

bool speicher_styr_lesen(char *adresse, size_t a_groesse, char *schluessel, size_t s_groesse)
{
	nvs_handle_t h;
	if (nvs_open(RAUM, NVS_READONLY, &h) != ESP_OK) return false;
	bool ok = text_lesen(h, "adresse", adresse, a_groesse) && text_lesen(h, "schluessel", schluessel, s_groesse);
	nvs_close(h);
	return ok && adresse[0] && schluessel[0];
}

void speicher_styr_schreiben(const char *adresse, const char *schluessel, const char *ca_pem)
{
	nvs_handle_t h;
	if (nvs_open(RAUM, NVS_READWRITE, &h) != ESP_OK) return;
	nvs_set_str(h, "adresse", adresse);
	nvs_set_str(h, "schluessel", schluessel);
	if (ca_pem) nvs_set_blob(h, "ca", ca_pem, strlen(ca_pem) + 1);
	else nvs_erase_key(h, "ca");
	if (nvs_commit(h) != ESP_OK) ESP_LOGE(TAG, "Kopplung nicht gesichert");
	nvs_close(h);
}

bool speicher_ca_lesen(char *pem, size_t groesse)
{
	nvs_handle_t h;
	if (nvs_open(RAUM, NVS_READONLY, &h) != ESP_OK) return false;
	size_t n = groesse;
	bool ok = nvs_get_blob(h, "ca", pem, &n) == ESP_OK && n > 1 && pem[n - 1] == '\0';
	nvs_close(h);
	return ok;
}

bool speicher_ca_da(void)
{
	nvs_handle_t h;
	if (nvs_open(RAUM, NVS_READONLY, &h) != ESP_OK) return false;
	size_t n = 0;
	bool ok = nvs_get_blob(h, "ca", NULL, &n) == ESP_OK && n > 1;
	nvs_close(h);
	return ok;
}
