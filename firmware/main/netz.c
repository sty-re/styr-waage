#include "netz.h"

#include <stdio.h>
#include <strings.h>
#include <string.h>

#include "aktualisieren.h"
#include "bildschirm.h"
#include "driver/jpeg_decode.h"
#include "foto.h"
#include "esp_app_desc.h"
#include "esp_crt_bundle.h"
#include "mbedtls/ssl.h"
#include "mbedtls/x509_crt.h"
#include "esp_event.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "geraet.h"
#include "oberflaeche.h"
#include "protokoll.h"
#include "psa/crypto.h"
#include "speicher.h"
#include "sse.h"
#include "stand.h"
#include "ota.h"
#include "vertrauen.h"

static const char *TAG = "netz";

#define WLAN_DA BIT0
#define WLAN_WEG BIT1
#define RUHE BIT2

#define BILD_MAX (160 * 1024)
#define REZEPTE_JSON_MAX (16 * 1024)
#define REZEPT_JSON_MAX (24 * 1024)
#define HTTP_WARTE_MS 4000
#define KANAL_LESEN_MS (KANAL_STILLE_MS + 2000)

typedef enum {
	ARBEIT_SUCHEN,
	ARBEIT_WLAN,
	ARBEIT_KOPPELN,
	ARBEIT_BILD,
	ARBEIT_REZEPTE,
	ARBEIT_REZEPT,
	ARBEIT_NAMEN,
	ARBEIT_NAMEN_ENDE,
	ARBEIT_OTA,
	ARBEIT_ZERTIFIKAT,
	ARBEIT_ZERTIFIKAT_ANNEHMEN,
	ARBEIT_ZERTIFIKAT_VERWERFEN,
} arbeit_art_t;

typedef struct {
	arbeit_art_t art;
	int wert;
	char a[STAND_BILD_MAX];
	char b[96];
} arbeit_t;

static QueueHandle_t arbeiten;
static EventGroupHandle_t zustand;
static SemaphoreHandle_t zugang_sperre;
static char basis[ABLAUF_EINGABE_MAX];   /* http://host:port ohne / am Ende */
static char schluessel[64];
static bool gekoppelt;
static bool wlan_eingerichtet;
static volatile bool ota_abbrechen;
static volatile uint8_t trenngrund;
static kanal_t kanal;

/* --- Zugang ----------------------------------------------------------- */

static void zugang_holen(char *b, size_t bn, char *auth, size_t an)
{
	xSemaphoreTake(zugang_sperre, portMAX_DELAY);
	strlcpy(b, basis, bn);
	snprintf(auth, an, "Bearer %s", schluessel);
	xSemaphoreGive(zugang_sperre);
}

static void zugang_setzen(const char *adresse, const char *s)
{
	xSemaphoreTake(zugang_sperre, portMAX_DELAY);
	strlcpy(basis, adresse, sizeof(basis));
	size_t n = strlen(basis);
	if (n > 0 && basis[n - 1] == '/') basis[n - 1] = '\0';
	strlcpy(schluessel, s, sizeof(schluessel));
	gekoppelt = basis[0] && schluessel[0];
	xSemaphoreGive(zugang_sperre);
}

static bool bereit_fuer_styr(void)
{
	EventBits_t b = xEventGroupGetBits(zustand);
	return gekoppelt && (b & WLAN_DA) && !(b & RUHE);
}

/* --- Vertrauen (kern/vertrauen.h) ------------------------------------------
 *
 * Die bestätigte CA liegt in einem von zwei Puffern: Eine Verbindung, die
 * gerade aufgebaut wird, behält ihren, während das Koppeln den anderen
 * füllt. Die Prüfung beim Einrichten hält ihren Fund im "vorschlag", bis
 * der Mensch entschieden hat. */

#define CA_MAX 4096

static char ca_puffer[2][CA_MAX];
static int ca_jetzt = -1;            /* -1: keine CA, öffentlicher Bestand */
static char vorschlag[CA_MAX];
static char vorschlag_basis[ABLAUF_EINGABE_MAX];
static bool vorschlag_da, vorschlag_bestaetigt;
static mbedtls_x509_crt leerer_anker;

typedef enum {
	TLS_BETRIEB,      /* bestätigte CA, sonst öffentlicher Bestand */
	TLS_OEFFENTLICH,
	TLS_ANKER,        /* genau die übergebene CA */
	TLS_UNGEPRUEFT,   /* nur, um beim Einrichten die CA zu holen */
} tls_art_t;

static void ca_setzen(const char *pem)
{
	xSemaphoreTake(zugang_sperre, portMAX_DELAY);
	if (pem && pem[0]) {
		int frei = ca_jetzt == 0 ? 1 : 0;
		strlcpy(ca_puffer[frei], pem, CA_MAX);
		ca_jetzt = frei;
	} else {
		ca_jetzt = -1;
	}
	xSemaphoreGive(zugang_sperre);
}

static const char *ca_holen(void)
{
	xSemaphoreTake(zugang_sperre, portMAX_DELAY);
	const char *p = ca_jetzt >= 0 ? ca_puffer[ca_jetzt] : NULL;
	xSemaphoreGive(zugang_sperre);
	return p;
}

/* Jede Kette annehmen: nur für GET /waage/v1/ca beim Einrichten, ohne
 * Schlüssel und ohne Koppelcode. Was dort kommt, gilt erst, wenn der
 * Mensch den Fingerabdruck bestätigt. */
static int alles_annehmen(void *ctx, mbedtls_x509_crt *crt, int tiefe, uint32_t *flags)
{
	(void)ctx;
	(void)crt;
	(void)tiefe;
	*flags = 0;
	return 0;
}

static esp_err_t ungeprueft_anhaengen(void *conf)
{
	mbedtls_ssl_conf_ca_chain(conf, &leerer_anker, NULL);
	mbedtls_ssl_conf_verify(conf, alles_annehmen, NULL);
	return ESP_OK;
}

/* Köpfe der Antwort: Date stellt die Uhr des Ablaufs (nur für "nachts"),
 * ETag und Content-Range braucht das Aktualisieren. */
typedef struct {
	char etag[80];
	int64_t bereich_ab;
	/* Körper, für Verbindungen über esp_http_client_perform(). NULL: nicht
	 * sammeln. */
	char *koerper;
	size_t groesse, laenge;
} koepfe_t;

static esp_err_t kopf_gelesen(esp_http_client_event_t *e)
{
	if (e->event_id == HTTP_EVENT_ON_DATA) {
		koepfe_t *k = e->user_data;
		if (!k || !k->koerper) return ESP_OK;
		size_t n = (size_t)e->data_len;
		if (n > k->groesse - 1 - k->laenge) n = k->groesse - 1 - k->laenge;
		memcpy(k->koerper + k->laenge, e->data, n);
		k->laenge += n;
		k->koerper[k->laenge] = '\0';
		return ESP_OK;
	}
	if (e->event_id != HTTP_EVENT_ON_HEADER || !e->header_key || !e->header_value) return ESP_OK;
	if (strcasecmp(e->header_key, "Date") == 0) {
		int64_t s;
		if (http_datum_lesen(e->header_value, &s)) {
			geraet_sperren();
			ablauf.jetzt_ms = geraet_ms();
			ablauf_uhr(&ablauf, s);
			geraet_freigeben();
		}
		return ESP_OK;
	}
	koepfe_t *k = e->user_data;
	if (!k) return ESP_OK;
	if (strcasecmp(e->header_key, "ETag") == 0) {
		const char *v = e->header_value;
		if (strncmp(v, "W/", 2) == 0) v += 2;
		if (*v == '"') v++;
		strlcpy(k->etag, v, sizeof(k->etag));
		size_t n = strlen(k->etag);
		if (n > 0 && k->etag[n - 1] == '"') k->etag[n - 1] = '\0';
	} else if (strcasecmp(e->header_key, "Content-Range") == 0) {
		unsigned long long von;
		if (sscanf(e->header_value, "bytes %llu-", &von) == 1) k->bereich_ab = (int64_t)von;
	}
	return ESP_OK;
}

static esp_http_client_handle_t http_mit(const char *url, int warte_ms, tls_art_t art, const char *anker)
{
	esp_http_client_config_t c = {
		.url = url,
		.timeout_ms = warte_ms,
		.keep_alive_enable = true,
		.buffer_size = 2048,
		.buffer_size_tx = 1024,
		.event_handler = kopf_gelesen,
	};
	if (strncmp(url, "https://", 8) == 0) {
		if (art == TLS_BETRIEB) anker = ca_holen();
		if (art == TLS_UNGEPRUEFT) c.crt_bundle_attach = ungeprueft_anhaengen;
		else if ((art == TLS_BETRIEB || art == TLS_ANKER) && anker) {
			c.cert_pem = anker;
			c.cert_len = strlen(anker) + 1;
		} else c.crt_bundle_attach = esp_crt_bundle_attach;
	}
	return esp_http_client_init(&c);
}

static esp_http_client_handle_t http_neu(const char *url, int warte_ms)
{
	return http_mit(url, warte_ms, TLS_BETRIEB, NULL);
}

/* Nach einem gescheiterten Aufruf: Hat TLS das Zertifikat abgelehnt? */
static bool zertifikat_abgelehnt(esp_http_client_handle_t h)
{
	int code = 0, flags = 0;
	esp_http_client_get_and_clear_last_tls_error(h, &code, &flags);
	return flags != 0;
}

/* Im Betrieb an den Ablauf: Fehlerseite statt still weiter. */
static void zertifikat_pruefen_nach(esp_http_client_handle_t h)
{
	if (!zertifikat_abgelehnt(h)) return;
	ESP_LOGW(TAG, "Zertifikat von Styr abgelehnt");
	geraet_sperren();
	ablauf.jetzt_ms = geraet_ms();
	ablauf_zertifikat_abgelehnt(&ablauf);
	geraet_freigeben();
}

/* Genau ein selbst signiertes Zertifikat (die Wurzel), mit seinem
 * SHA-256 über die DER-Form. */
static bool wurzel_lesen(const char *pem, uint8_t abdruck[ABDRUCK_LAENGE])
{
	mbedtls_x509_crt c;
	mbedtls_x509_crt_init(&c);
	bool ok = mbedtls_x509_crt_parse(&c, (const unsigned char *)pem, strlen(pem) + 1) == 0 && c.next == NULL &&
	          c.subject_raw.len == c.issuer_raw.len &&
	          memcmp(c.subject_raw.p, c.issuer_raw.p, c.subject_raw.len) == 0;
	size_t n = 0;
	if (ok) {
		psa_crypto_init();
		ok = psa_hash_compute(PSA_ALG_SHA_256, c.raw.p, c.raw.len, abdruck, ABDRUCK_LAENGE, &n) == PSA_SUCCESS &&
		     n == ABDRUCK_LAENGE;
	}
	mbedtls_x509_crt_free(&c);
	return ok;
}

/* GET, Körper in "aus" (mit Ende). Status, 0 ohne Antwort. */
static int http_holen(esp_http_client_handle_t h, char *aus, size_t groesse)
{
	int status = 0;
	if (!h) return 0;
	if (esp_http_client_open(h, 0) == ESP_OK && esp_http_client_fetch_headers(h) >= 0) {
		status = esp_http_client_get_status_code(h);
		if (aus && groesse > 1) {
			int n = 0, r;
			while (n < (int)groesse - 1 && (r = esp_http_client_read(h, aus + n, (int)groesse - 1 - n)) > 0) n += r;
			aus[n] = '\0';
		}
	}
	esp_http_client_close(h);
	esp_http_client_cleanup(h);
	return status;
}

static void basis_aus(const char *adresse, char *ziel, size_t groesse)
{
	strlcpy(ziel, adresse, groesse);
	size_t n = strlen(ziel);
	if (n > 0 && ziel[n - 1] == '/') ziel[n - 1] = '\0';
}

static void zertifikat_pruefen(const char *adresse)
{
	char ziel[ABLAUF_EINGABE_MAX], url[ABLAUF_EINGABE_MAX + 16];
	basis_aus(adresse, ziel, sizeof(ziel));
	snprintf(url, sizeof(url), "%s/waage/v1/ca", ziel);
	vorschlag_da = vorschlag_bestaetigt = false;

	pruefung_t p;
	uint8_t abdruck[ABDRUCK_LAENGE];
	if (!(xEventGroupGetBits(zustand) & WLAN_DA)) {
		p = PRUEFUNG_KEINE_VERBINDUNG;
	} else if (http_holen(http_mit(url, HTTP_WARTE_MS, TLS_OEFFENTLICH, NULL), NULL, 0) > 0) {
		/* Der Handschlag gelang mit dem öffentlichen Bestand. */
		p = PRUEFUNG_OEFFENTLICH;
	} else {
		int s = http_holen(http_mit(url, HTTP_WARTE_MS, TLS_UNGEPRUEFT, NULL), vorschlag, sizeof(vorschlag));
		if (s == 0) p = PRUEFUNG_KEINE_VERBINDUNG;
		else if (s != 200 || !wurzel_lesen(vorschlag, abdruck)) p = PRUEFUNG_OHNE_CA;
		/* Die Kette muss unter dieser CA gelten, mit dem Namen der Adresse. */
		else if (http_holen(http_mit(url, HTTP_WARTE_MS, TLS_ANKER, vorschlag), NULL, 0) == 0) p = PRUEFUNG_OHNE_CA;
		else {
			p = PRUEFUNG_EIGENE_CA;
			vorschlag_da = true;
			strlcpy(vorschlag_basis, ziel, sizeof(vorschlag_basis));
		}
	}
	ESP_LOGI(TAG, "Zertifikat von %s: %d", ziel, p);
	geraet_sperren();
	ablauf.jetzt_ms = geraet_ms();
	ablauf_zertifikat_geprueft(&ablauf, p, p == PRUEFUNG_EIGENE_CA ? abdruck : NULL);
	geraet_freigeben();
}

/* POST mit JSON, Antwort in "antwort". Gibt den HTTP-Status zurück, 0 ohne
 * Antwort, -1, wenn TLS das Zertifikat abgelehnt hat. anker: CA für TLS,
 * NULL für den öffentlichen Bestand. */
static int http_post(const char *url, const char *anker, const char *auth, const char *koerper, char *antwort,
                     size_t groesse)
{
	esp_http_client_handle_t h = http_mit(url, HTTP_WARTE_MS, TLS_ANKER, anker);
	if (!h) return 0;
	esp_http_client_set_method(h, HTTP_METHOD_POST);
	esp_http_client_set_header(h, "Content-Type", "application/json");
	if (auth) esp_http_client_set_header(h, "Authorization", auth);
	int status = 0, n = (int)strlen(koerper);
	if (esp_http_client_open(h, n) == ESP_OK && esp_http_client_write(h, koerper, n) == n &&
	    esp_http_client_fetch_headers(h) >= 0) {
		status = esp_http_client_get_status_code(h);
		int gelesen = 0;
		if (antwort && groesse > 1) {
			int r;
			while (gelesen < (int)groesse - 1 && (r = esp_http_client_read(h, antwort + gelesen, (int)groesse - 1 - gelesen)) > 0)
				gelesen += r;
			antwort[gelesen] = '\0';
		}
	} else if (zertifikat_abgelehnt(h)) {
		status = -1;
	}
	esp_http_client_close(h);
	esp_http_client_cleanup(h);
	return status;
}

/* --- WLAN ------------------------------------------------------------- */

static void wlan_ereignis(void *arg, esp_event_base_t art, int32_t id, void *daten)
{
	(void)arg;
	if (art == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
		if (wlan_eingerichtet) esp_wifi_connect();
	} else if (art == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
		wifi_event_sta_disconnected_t *d = daten;
		trenngrund = d->reason;
		xEventGroupClearBits(zustand, WLAN_DA);
		xEventGroupSetBits(zustand, WLAN_WEG);
		/* Weiter versuchen, solange die Waage wach ist; das WLAN der Küche
		 * kommt nach einem Neustart des Routers von selbst wieder. */
		if (wlan_eingerichtet && !(xEventGroupGetBits(zustand) & RUHE)) esp_wifi_connect();
	} else if (art == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
		xEventGroupClearBits(zustand, WLAN_WEG);
		xEventGroupSetBits(zustand, WLAN_DA);
	}
}

static void wlan_konfigurieren(const char *ssid, const char *kennwort)
{
	wifi_config_t c = {0};
	strlcpy((char *)c.sta.ssid, ssid, sizeof(c.sta.ssid));
	strlcpy((char *)c.sta.password, kennwort, sizeof(c.sta.password));
	c.sta.threshold.authmode = kennwort[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN;
	esp_wifi_set_config(WIFI_IF_STA, &c);
}

static void suchen(void)
{
	wifi_scan_config_t c = {0};
	wlan_netz_t netze[ABLAUF_WLAN_MAX];
	int n = 0;
	if (esp_wifi_scan_start(&c, true) == ESP_OK) {
		uint16_t anzahl = 24;
		wifi_ap_record_t *ap = calloc(anzahl, sizeof(wifi_ap_record_t));
		if (ap && esp_wifi_scan_get_ap_records(&anzahl, ap) == ESP_OK) {
			/* Nach Stärke sortiert; jeder Name nur einmal, versteckte nicht. */
			for (int i = 0; i < anzahl && n < ABLAUF_WLAN_MAX; i++) {
				if (!ap[i].ssid[0]) continue;
				bool doppelt = false;
				for (int k = 0; k < n; k++) doppelt |= strcmp(netze[k].ssid, (char *)ap[i].ssid) == 0;
				if (doppelt) continue;
				strlcpy(netze[n].ssid, (char *)ap[i].ssid, sizeof(netze[n].ssid));
				netze[n].rssi = ap[i].rssi;
				netze[n].offen = ap[i].authmode == WIFI_AUTH_OPEN;
				n++;
			}
		}
		free(ap);
	}
	geraet_sperren();
	ablauf_wlan_liste(&ablauf, netze, n);
	geraet_freigeben();
}

static void wlan_verbinden(const char *ssid, const char *kennwort)
{
	wlan_eingerichtet = true;
	esp_wifi_disconnect();
	xEventGroupClearBits(zustand, WLAN_DA | WLAN_WEG);
	wlan_konfigurieren(ssid, kennwort);
	esp_wifi_connect();
	const char *fehler = NULL;
	/* Bis zu drei Trennungen abwarten: Router lehnen den ersten Versuch
	 * manchmal ab. */
	for (int versuch = 0; versuch < 3; versuch++) {
		EventBits_t b = xEventGroupWaitBits(zustand, WLAN_DA | WLAN_WEG, pdTRUE, pdFALSE, pdMS_TO_TICKS(15000));
		if (b & WLAN_DA) {
			xEventGroupSetBits(zustand, WLAN_DA);
			fehler = NULL;
			break;
		}
		if (!(b & WLAN_WEG)) {
			fehler = "Keine Verbindung";
			break;
		}
		uint8_t g = trenngrund;
		fehler = g == WIFI_REASON_AUTH_FAIL || g == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT || g == WIFI_REASON_HANDSHAKE_TIMEOUT
		             ? "Kennwort falsch"
		         : g == WIFI_REASON_NO_AP_FOUND ? "Netz nicht gefunden"
		                                        : "Keine Verbindung";
	}
	if (!fehler) speicher_wlan_schreiben(ssid, kennwort);
	geraet_sperren();
	ablauf_wlan_ergebnis(&ablauf, fehler == NULL, fehler);
	geraet_freigeben();
}

/* --- Koppeln ------------------------------------------------------------ */

static void koppeln(const char *adresse, const char *code)
{
	uint8_t mac[6];
	char geraet_id[13], koerper[160], antwort[512], url[160];
	esp_read_mac(mac, ESP_MAC_WIFI_STA);
	snprintf(geraet_id, sizeof(geraet_id), "%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
	const esp_app_desc_t *abbild = esp_app_get_description();
	meldung_koppeln(koerper, sizeof(koerper), code, abbild->version, platine_aus_projekt(abbild->project_name), geraet_id);
	char ziel[ABLAUF_EINGABE_MAX];
	basis_aus(adresse, ziel, sizeof(ziel));
	snprintf(url, sizeof(url), "%s/waage/v1/koppeln", ziel);
	/* Über https mit eigener CA nur, wenn der Mensch ihren Fingerabdruck
	 * für genau diese Adresse bestätigt hat. */
	const char *anker = vorschlag_da && vorschlag_bestaetigt && strcmp(vorschlag_basis, ziel) == 0 ? vorschlag : NULL;

	bool ok = false;
	char text[96] = "";
	if (!(xEventGroupGetBits(zustand) & WLAN_DA)) {
		strlcpy(text, "Kein WLAN", sizeof(text));
	} else {
		int status = http_post(url, anker, NULL, koerper, antwort, sizeof(antwort));
		char s[64];
		if (status == 200 && antwort_koppeln(antwort, strlen(antwort), s, sizeof(s), text, sizeof(text))) {
			speicher_styr_schreiben(ziel, s, anker);
			ca_setzen(anker);
			zugang_setzen(ziel, s);
			kanal_start(&kanal);
			vorschlag_da = vorschlag_bestaetigt = false;
			ok = true;
		} else if (status == -1) {
			strlcpy(text, "Zertifikat nicht pr\xC3\xBC" "fbar", sizeof(text));
		} else if (status == 0) {
			strlcpy(text, "Styr antwortet nicht", sizeof(text));
		} else if (status == 429) {
			strlcpy(text, "Zu viele Versuche, gleich noch einmal", sizeof(text));
		} else if (!antwort_fehler(antwort, strlen(antwort), text, sizeof(text))) {
			snprintf(text, sizeof(text), "Styr antwortet mit %d", status);
		}
	}
	geraet_sperren();
	ablauf_koppel_ergebnis(&ablauf, ok, text);
	geraet_freigeben();
}

/* --- Foto zum Kochschritt ------------------------------------------------- */

static jpeg_decoder_handle_t jpeg;
static lv_image_dsc_t bilder[2];
static uint8_t *bild_speicher[2];
static int bild_jetzt = -1;

static bool bild_dekodieren(const uint8_t *daten, size_t n)
{
	jpeg_decode_picture_info_t info;
	if (jpeg_decoder_get_info(daten, (uint32_t)n, &info) != ESP_OK) return false;
	if (!jpeg) {
		jpeg_decode_engine_cfg_t c = {.timeout_ms = 200};
		if (jpeg_new_decoder_engine(&c, &jpeg) != ESP_OK) return false;
	}
	/* Der Dekoder rundet auf Vielfache von 16 auf. */
	uint32_t b = (info.width + 15) & ~15u, h = (info.height + 15) & ~15u;
	int frei = bild_jetzt == 0 ? 1 : 0;
	jpeg_decode_memory_alloc_cfg_t mc = {.buffer_direction = JPEG_DEC_ALLOC_OUTPUT_BUFFER};
	size_t bekommen = 0;
	uint8_t *voll = jpeg_alloc_decoder_mem(b * h * 2, &mc, &bekommen);
	if (!voll) return false;
	jpeg_decode_cfg_t dc = {
		.output_format = JPEG_DECODE_OUT_FORMAT_RGB565,
		.rgb_order = JPEG_DEC_RGB_ELEMENT_ORDER_BGR,
		.conv_std = JPEG_YUV_RGB_CONV_STD_BT601,
	};
	uint32_t raus = 0;
	if (jpeg_decoder_process(jpeg, &dc, daten, (uint32_t)n, voll, (uint32_t)bekommen, &raus) != ESP_OK) {
		free(voll);
		return false;
	}
	/* Einmal hier auf die Größe auf dem Schirm (320 x 240, gefüllt und
	 * mittig beschnitten): Die Bildschirmaufgabe zeichnet es dann ohne
	 * Skalieren. */
	if (bild_speicher[frei]) free(bild_speicher[frei]);
	bild_speicher[frei] = heap_caps_malloc(Z_FOTO_B * Z_FOTO_H * 2, MALLOC_CAP_SPIRAM);
	if (!bild_speicher[frei]) {
		free(voll);
		return false;
	}
	foto_fuellend((const uint16_t *)voll, (int)info.width, (int)info.height, (int)b, (uint16_t *)bild_speicher[frei],
	              Z_FOTO_B, Z_FOTO_H);
	free(voll);
	lv_image_dsc_t *d = &bilder[frei];
	memset(d, 0, sizeof(*d));
	d->header.magic = LV_IMAGE_HEADER_MAGIC;
	d->header.cf = LV_COLOR_FORMAT_RGB565;
	d->header.w = Z_FOTO_B;
	d->header.h = Z_FOTO_H;
	d->header.stride = Z_FOTO_B * 2;
	d->data = bild_speicher[frei];
	d->data_size = Z_FOTO_B * Z_FOTO_H * 2;
	if (bildschirm_sperren(500)) {
		oberflaeche_bild(d);
		bildschirm_freigeben();
		bild_jetzt = frei;
	}
	return true;
}

static void bild_laden(const char *pfad)
{
	char b[ABLAUF_EINGABE_MAX], auth[80], url[STAND_BILD_MAX + ABLAUF_EINGABE_MAX];
	zugang_holen(b, sizeof(b), auth, sizeof(auth));
	snprintf(url, sizeof(url), "%s%s", b, pfad);
	bool ok = false;
	uint8_t *daten = heap_caps_malloc(BILD_MAX, MALLOC_CAP_SPIRAM);
	esp_http_client_handle_t h = daten ? http_neu(url, HTTP_WARTE_MS) : NULL;
	if (h) {
		esp_http_client_set_header(h, "Authorization", auth);
		if (esp_http_client_open(h, 0) == ESP_OK && esp_http_client_fetch_headers(h) >= 0 &&
		    esp_http_client_get_status_code(h) == 200) {
			int n = 0, r;
			while (n < BILD_MAX && (r = esp_http_client_read(h, (char *)daten + n, BILD_MAX - n)) > 0) n += r;
			if (n > 0 && n < BILD_MAX) ok = bild_dekodieren(daten, (size_t)n);
		}
		zertifikat_pruefen_nach(h);
		esp_http_client_close(h);
		esp_http_client_cleanup(h);
	}
	free(daten);
	if (!ok) ESP_LOGW(TAG, "Foto %s nicht geladen", pfad);
	geraet_sperren();
	ablauf_bild(&ablauf, pfad, ok);
	geraet_freigeben();
}

/* --- Entdecken (Rezepte aus Styr) ---------------------------------------- */

static int styr_get_json(const char *pfad, char *puffer, size_t groesse, size_t *gelesen)
{
	char b[ABLAUF_EINGABE_MAX], auth[80], url[STAND_BILD_MAX + ABLAUF_EINGABE_MAX];
	zugang_holen(b, sizeof(b), auth, sizeof(auth));
	snprintf(url, sizeof(url), "%s%s", b, pfad);
	*gelesen = 0;
	if (!puffer || groesse < 2 || !bereit_fuer_styr()) return 0;
	esp_http_client_handle_t h = http_neu(url, HTTP_WARTE_MS);
	int status = 0;
	if (h) {
		esp_http_client_set_header(h, "Authorization", auth);
		if (esp_http_client_open(h, 0) == ESP_OK && esp_http_client_fetch_headers(h) >= 0) {
			status = esp_http_client_get_status_code(h);
			int n = 0, r;
			while (n < (int)groesse - 1 &&
			       (r = esp_http_client_read(h, puffer + n, (int)groesse - 1 - n)) > 0)
				n += r;
			puffer[n] = '\0';
			*gelesen = (size_t)n;
		} else {
			zertifikat_pruefen_nach(h);
		}
		esp_http_client_close(h);
		esp_http_client_cleanup(h);
	}
	if (status == 401) {
		geraet_sperren();
		postausgang.nicht_gekoppelt = true;
		geraet_freigeben();
	}
	return status;
}

static void rezepte_laden(int ab)
{
	char pfad[96];
	snprintf(pfad, sizeof(pfad), "/waage/v1/rezepte?ab=%d&anzahl=%d", ab < 0 ? 0 : ab, ENTDECKEN_SEITE_ANZAHL);
	char *daten = heap_caps_malloc(REZEPTE_JSON_MAX, MALLOC_CAP_SPIRAM);
	size_t n = 0;
	int status = daten ? styr_get_json(pfad, daten, REZEPTE_JSON_MAX, &n) : 0;
	bool ok = status == 200 && n > 0;
	if (!ok) ESP_LOGW(TAG, "Rezeptliste ab %d nicht geladen (Status %d)", ab, status);
	geraet_sperren();
	ablauf.jetzt_ms = geraet_ms();
	ablauf_rezepte_antwort(&ablauf, ok, ab, ok ? daten : NULL, n);
	geraet_freigeben();
	free(daten);
}

static void rezept_laden(const char *id)
{
	char pfad[STAND_BILD_MAX + 32];
	snprintf(pfad, sizeof(pfad), "/waage/v1/rezept/%s", id);
	char *daten = heap_caps_malloc(REZEPT_JSON_MAX, MALLOC_CAP_SPIRAM);
	size_t n = 0;
	int status = daten ? styr_get_json(pfad, daten, REZEPT_JSON_MAX, &n) : 0;
	bool ok = status == 200 && n > 0;
	if (!ok) ESP_LOGW(TAG, "Rezept %s nicht geladen (Status %d)", id, status);
	geraet_sperren();
	ablauf.jetzt_ms = geraet_ms();
	ablauf_rezept_antwort(&ablauf, ok, id, ok ? daten : NULL, n);
	geraet_freigeben();
	free(daten);
}

/* --- Aktualisieren ----------------------------------------------------------
 *
 * Der Ablauf des Downloads steht im Kern (ota_holen() in kern/ota.c), hier
 * nur die Anbindung an esp_http_client, esp_ota und PSA. Es gilt dieselbe
 * TLS-Prüfung wie für alles andere (http_neu(): bestätigte CA oder der
 * öffentliche Bestand). */

static void fortschritt(int prozent)
{
	geraet_sperren();
	ablauf_ota_fortschritt(&ablauf, prozent);
	geraet_freigeben();
}

/* Mit dem Abbild stimmt etwas nicht: diese Fassung 24 h nicht mehr. */
static void gescheitert(const char *fassung, const char *grund)
{
	ESP_LOGW(TAG, "Aktualisieren auf %s: %s", fassung, grund);
	geraet_sperren();
	if (ablauf.ota_laeuft) ablauf_ota_gescheitert(&ablauf, fassung);
	geraet_freigeben();
}

/* Netz weg: in zehn Minuten noch einmal, ohne Sperre. */
static void spaeter(const char *fassung, const char *grund)
{
	ESP_LOGW(TAG, "Aktualisieren auf %s: %s, später wieder", fassung, grund);
	geraet_sperren();
	if (ablauf.ota_laeuft) ablauf_ota_spaeter(&ablauf);
	geraet_freigeben();
}

typedef struct {
	char url[ABLAUF_EINGABE_MAX + STAND_BILD_MAX + 32];
	char auth[80];
	esp_http_client_handle_t h;
	koepfe_t k;
	esp_ota_handle_t ota;
	psa_hash_operation_t summe;
} ota_ctx_t;

static int o_oeffnen(void *c, uint32_t ab, int64_t *bereich_ab, char *etag, size_t n)
{
	ota_ctx_t *o = c;
	o->h = http_neu(o->url, 10000);
	if (!o->h) return 0;
	memset(&o->k, 0, sizeof(o->k));
	o->k.bereich_ab = -1;
	esp_http_client_set_user_data(o->h, &o->k);
	esp_http_client_set_header(o->h, "Authorization", o->auth);
	if (ab > 0) {
		char r[32];
		snprintf(r, sizeof(r), "bytes=%lu-", (unsigned long)ab);
		esp_http_client_set_header(o->h, "Range", r);
	}
	if (esp_http_client_open(o->h, 0) != ESP_OK || esp_http_client_fetch_headers(o->h) < 0) {
		zertifikat_pruefen_nach(o->h);
		return 0;
	}
	*bereich_ab = o->k.bereich_ab;
	strlcpy(etag, o->k.etag, n);
	return esp_http_client_get_status_code(o->h);
}

static int o_lesen(void *c, uint8_t *p, size_t n)
{
	ota_ctx_t *o = c;
	int r = esp_http_client_read(o->h, (char *)p, (int)n);
	if (r < 0) return -1;
	/* 0 heißt Ende. Kam nicht alles, was angekündigt war, ist es ein Abriss. */
	if (r == 0 && !esp_http_client_is_complete_data_received(o->h)) return -1;
	return r;
}

static void o_schliessen(void *c)
{
	ota_ctx_t *o = c;
	if (!o->h) return;
	esp_http_client_close(o->h);
	esp_http_client_cleanup(o->h);
	o->h = NULL;
}

static bool o_schreiben(void *c, const uint8_t *d, size_t n)
{
	return esp_ota_write(((ota_ctx_t *)c)->ota, d, n) == ESP_OK;
}

static void o_summe(void *c, const uint8_t *d, size_t n)
{
	psa_hash_update(&((ota_ctx_t *)c)->summe, d, n);
}

static void o_summe_ende(void *c, uint8_t aus[32])
{
	size_t laenge = 0;
	if (psa_hash_finish(&((ota_ctx_t *)c)->summe, aus, 32, &laenge) != PSA_SUCCESS || laenge != 32) memset(aus, 0, 32);
}

static bool o_abbrechen(void *c)
{
	(void)c;
	return ota_abbrechen;
}

static void o_fortschritt(void *c, int p)
{
	(void)c;
	fortschritt(p);
}

static void o_warten(void *c, uint32_t ms)
{
	(void)c;
	vTaskDelay(pdMS_TO_TICKS(ms));
}

static void aktualisieren(const char *fassung)
{
	static ota_ctx_t o;
	char b[ABLAUF_EINGABE_MAX], antwort[256];
	memset(&o, 0, sizeof(o));
	zugang_holen(b, sizeof(b), o.auth, sizeof(o.auth));
	ota_abbrechen = false;

	/* Was Styr für diese Platine bereithält, mit Größe und Prüfsumme. */
	const char *platine = platine_aus_projekt(esp_app_get_description()->project_name);
	snprintf(o.url, sizeof(o.url), "%s/waage/v1/firmware/%s", b, platine);
	firmware_info_t info;
	esp_http_client_handle_t h = http_neu(o.url, HTTP_WARTE_MS);
	int status = 0;
	bool info_ok = false;
	if (h) {
		esp_http_client_set_header(h, "Authorization", o.auth);
		if (esp_http_client_open(h, 0) == ESP_OK && esp_http_client_fetch_headers(h) >= 0) {
			status = esp_http_client_get_status_code(h);
			int n = 0, r;
			while (n < (int)sizeof(antwort) - 1 && (r = esp_http_client_read(h, antwort + n, (int)sizeof(antwort) - 1 - n)) > 0) n += r;
			antwort[n] = '\0';
			info_ok = status == 200 && antwort_firmware(antwort, (size_t)n, &info) && strcmp(info.fassung, fassung) == 0;
		} else {
			zertifikat_pruefen_nach(h);
		}
		esp_http_client_close(h);
		esp_http_client_cleanup(h);
	}
	if (status == 0) {
		spaeter(fassung, "keine Auskunft");
		return;
	}
	if (!info_ok || !ota_neuer(info.fassung, esp_app_get_description()->version)) {
		gescheitert(fassung, "keine passende Auskunft");
		return;
	}

	const esp_partition_t *ziel = esp_ota_get_next_update_partition(NULL);
	if (!ziel || esp_ota_begin(ziel, OTA_WITH_SEQUENTIAL_WRITES, &o.ota) != ESP_OK) {
		gescheitert(fassung, "keine freie Partition");
		return;
	}
	psa_crypto_init();
	o.summe = psa_hash_operation_init();
	psa_hash_setup(&o.summe, PSA_ALG_SHA_256);

	snprintf(o.url, sizeof(o.url), "%s/waage/v1/firmware/%s/%s.bin", b, platine, fassung);
	const ota_io_t io = {
		&o, o_oeffnen, o_lesen, o_schliessen, o_schreiben, o_summe, o_summe_ende, o_abbrechen, o_fortschritt, o_warten,
	};
	uint8_t *puffer = malloc(4096);
	ota_ergebnis_t e = puffer ? ota_holen(&io, &info, ziel->size, puffer, 4096) : OTA_SCHREIBFEHLER;
	free(puffer);
	o_schliessen(&o);
	if (e != OTA_GUT) {
		psa_hash_abort(&o.summe);
		esp_ota_abort(o.ota);
		if (e == OTA_ABGEBROCHEN) return; /* jemand wiegt: kein Fehler */
		if (e == OTA_KEINE_VERBINDUNG) spaeter(fassung, ota_ergebnis_text(e));
		else gescheitert(fassung, ota_ergebnis_text(e));
		return;
	}
	/* esp_ota_end prüft das Abbild selbst noch einmal (Kopf, Segmente,
	 * angehängter SHA-256). Erst danach wird die Startpartition umgestellt. */
	if (esp_ota_end(o.ota) != ESP_OK || esp_ota_set_boot_partition(ziel) != ESP_OK) {
		gescheitert(fassung, "Abbild ungültig");
		return;
	}
	ESP_LOGI(TAG, "Fassung %s geladen, Neustart", fassung);
	aktualisieren_neustart();
}

/* --- Kanal ------------------------------------------------------------------ */

static sse_t sse;
/* Im PSRAM (netz_start()): 8 kB, die niemand schnell braucht. */
static stand_t *neuer_stand;

static void bei_ereignis(void *ctx, const char *art, const char *daten, size_t n)
{
	(void)ctx;
	if (strcmp(art, "stand") != 0) return;
	if (stand_lesen(daten, n, platine_aus_projekt(esp_app_get_description()->project_name), neuer_stand) != STAND_OK) {
		ESP_LOGW(TAG, "Stand nicht lesbar");
		return;
	}
	geraet_sperren();
	if (kanal_stand_annehmen(&kanal, neuer_stand->nr)) {
		ablauf.jetzt_ms = geraet_ms();
		ablauf_stand(&ablauf, neuer_stand);
	}
	geraet_freigeben();
	bildschirm_anstossen();
}

static void bei_kommentar(void *ctx, const char *text)
{
	(void)ctx;
	(void)text;
}

static void kanal_aufgabe(void *arg)
{
	(void)arg;
	char *puffer = malloc(2048);
	char b[ABLAUF_EINGABE_MAX], auth[80], url[160];
	for (;;) {
		if (!bereit_fuer_styr() || !kanal_versuchen(&kanal, geraet_ms())) {
			vTaskDelay(pdMS_TO_TICKS(200));
			continue;
		}
		zugang_holen(b, sizeof(b), auth, sizeof(auth));
		snprintf(url, sizeof(url), "%s/waage/v1/live", b);
		esp_http_client_handle_t h = http_neu(url, KANAL_LESEN_MS);
		int status = 0;
		if (h) {
			esp_http_client_set_header(h, "Authorization", auth);
			esp_http_client_set_header(h, "Accept", "text/event-stream");
			if (esp_http_client_open(h, 0) == ESP_OK && esp_http_client_fetch_headers(h) >= 0)
				status = esp_http_client_get_status_code(h);
			else
				zertifikat_pruefen_nach(h);
		}
		if (status == 200) {
			kanal_verbunden(&kanal, geraet_ms());
			geraet_sperren();
			ablauf.jetzt_ms = geraet_ms();
			ablauf_kanal(&ablauf, true);
			geraet_freigeben();
			sse_start(&sse, bei_ereignis, bei_kommentar, NULL);
			for (;;) {
				int r = esp_http_client_read(h, puffer, 2048);
				if (r <= 0 || !bereit_fuer_styr()) break;
				kanal_lebenszeichen(&kanal, geraet_ms());
				sse_lesen(&sse, puffer, (size_t)r);
				if (kanal_still(&kanal, geraet_ms())) break;
			}
		} else if (status == 401) {
			geraet_sperren();
			postausgang.nicht_gekoppelt = true;
			geraet_freigeben();
		}
		if (h) {
			esp_http_client_close(h);
			esp_http_client_cleanup(h);
		}
		kanal_abriss(&kanal, geraet_ms());
		geraet_sperren();
		ablauf.jetzt_ms = geraet_ms();
		ablauf_kanal(&ablauf, false);
		geraet_freigeben();
	}
}

/* --- Postausgang ---------------------------------------------------------- */

static esp_http_client_handle_t melder;
static char melder_url[160];
/* Die Antwort auf die letzte Meldung: { "nr": 419 } oder { "fehler": "…" }. */
static char melder_antwort[320];
static koepfe_t melder_koepfe = {.koerper = melder_antwort, .groesse = sizeof(melder_antwort)};

/* Der Server hat eine offen gehaltene Verbindung inzwischen geschlossen.
 * Schweigt er nur (ESP_ERR_HTTP_EAGAIN), ist es das nicht. */
static bool verbindung_war_zu(esp_err_t e)
{
	return e == ESP_ERR_HTTP_CONNECTION_CLOSED || e == ESP_ERR_HTTP_FETCH_HEADER || e == ESP_ERR_HTTP_WRITE_DATA;
}

static int melden(const char *koerper, size_t n)
{
	melder_koepfe.laenge = 0;
	melder_antwort[0] = '\0';
	char b[ABLAUF_EINGABE_MAX], auth[80], url[160];
	zugang_holen(b, sizeof(b), auth, sizeof(auth));
	snprintf(url, sizeof(url), "%s/waage/v1/melden", b);
	if (melder && strcmp(url, melder_url) != 0) {
		esp_http_client_cleanup(melder);
		melder = NULL;
	}
	if (!melder) {
		melder = http_neu(url, HTTP_WARTE_MS);
		if (!melder) return 0;
		strlcpy(melder_url, url, sizeof(melder_url));
		esp_http_client_set_user_data(melder, &melder_koepfe);
		esp_http_client_set_method(melder, HTTP_METHOD_POST);
		esp_http_client_set_header(melder, "Content-Type", "application/json");
	}
	esp_http_client_set_header(melder, "Authorization", auth);
	esp_http_client_set_post_field(melder, koerper, (int)n);
	esp_err_t e = esp_http_client_perform(melder);
	if (verbindung_war_zu(e)) {
		/* Styr schließt eine ruhende Verbindung nach ein paar Sekunden. Gleich
		 * noch einmal, statt eine Sekunde auf die Wiederholung zu warten; mit
		 * derselben id zählt die Meldung einmal. */
		esp_http_client_close(melder);
		melder_koepfe.laenge = 0;
		e = esp_http_client_perform(melder);
	}
	if (e != ESP_OK) {
		zertifikat_pruefen_nach(melder);
		esp_http_client_cleanup(melder);
		melder = NULL;
		return 0;
	}
	return esp_http_client_get_status_code(melder);
}

static void post_aufgabe(void *arg)
{
	(void)arg;
	static char koerper[MELDUNG_MAX], gewicht[128], id[MELDUNG_ID_LAENGE + 1];
	for (;;) {
		vTaskDelay(pdMS_TO_TICKS(20));
		size_t n = 0, gn = 0;
		bool gewicht_da = false;
		geraet_sperren();
		uint32_t jetzt = geraet_ms();
		const post_eintrag_t *e = post_faellig(&postausgang, jetzt);
		if (e) {
			memcpy(koerper, e->koerper, e->laenge + 1);
			memcpy(id, e->id, sizeof(id));
			n = e->laenge;
		}
		gewicht_da = ablauf_gewicht_abholen(&ablauf, gewicht, sizeof(gewicht), &gn);
		geraet_freigeben();

		if (!bereit_fuer_styr()) {
			/* Ohne Styr nichts aufheben: Der Postausgang gibt nach drei
			 * Versuchen selbst auf. */
			if (n) {
				geraet_sperren();
				ablauf.jetzt_ms = geraet_ms();
				ablauf_meldung_antwort(&ablauf, id, 0, NULL, 0);
				geraet_freigeben();
			}
			continue;
		}
		if (gewicht_da) {
			int s = melden(gewicht, gn);
			if (s == 401) {
				geraet_sperren();
				postausgang.nicht_gekoppelt = true;
				geraet_freigeben();
			}
		}
		if (n) {
			int s = melden(koerper, n);
			geraet_sperren();
			ablauf.jetzt_ms = geraet_ms();
			ablauf_meldung_antwort(&ablauf, id, s, melder_antwort, melder_koepfe.laenge);
			geraet_freigeben();
			bildschirm_anstossen();
		}
	}
}

/* --- Namen suchen (Aufnehmen) -----------------------------------------------
 *
 * Nach jedem Buchstaben eine Anfrage, deshalb bleibt die Verbindung offen,
 * bis die Tastatur zu ist. Läuft in der Aufgabe "netzarbeit". */

static volatile bool suche_abbrechen;
static esp_http_client_handle_t sucher;
static char *suche_antwort;
static koepfe_t suche_koepfe = {.groesse = AUFNAHME_NAMEN_JSON_MAX};
#define SUCHE_TAKT_MS 250   /* so oft sieht die Suche nach, ob sie noch gebraucht wird */

static void namen_ende(void)
{
	if (sucher) esp_http_client_cleanup(sucher);
	sucher = NULL;
	free(suche_antwort);
	suche_antwort = suche_koepfe.koerper = NULL;
}

static bool suche_gilt(uint32_t ab)
{
	return !suche_abbrechen && geraet_ms() - ab < HTTP_WARTE_MS;
}

/* Kopf und Körper der Antwort, gewartet in Stücken von SUCHE_TAKT_MS. Nicht
 * mit esp_http_client_perform(): Das setzt nach einer Pause im Kopf fort
 * (ESP_ERR_HTTP_EAGAIN), gibt nach einer im Körper aber auf
 * (ESP_ERR_HTTP_READ_TIMEOUT). */
static esp_err_t suche_lesen(uint32_t ab)
{
	int64_t n;
	do n = esp_http_client_fetch_headers(sucher);
	while (n == -ESP_ERR_HTTP_EAGAIN && suche_gilt(ab));
	if (n < 0) return n == -ESP_ERR_HTTP_EAGAIN ? ESP_ERR_HTTP_EAGAIN : ESP_ERR_HTTP_FETCH_HEADER;
	while (!esp_http_client_is_complete_data_received(sucher)) {
		/* Den Körper sammelt kopf_gelesen(). */
		char weg[128];
		int r = esp_http_client_read(sucher, weg, sizeof(weg));
		if (r > 0 || esp_http_client_is_complete_data_received(sucher)) continue;
		if (r != -ESP_ERR_HTTP_EAGAIN) return ESP_ERR_HTTP_INCOMPLETE_DATA;
		if (!suche_gilt(ab)) return ESP_ERR_HTTP_EAGAIN;
	}
	return ESP_OK;
}

/* GET über den Sucher. Gewartet wird in kurzen Stücken, damit eine
 * überholte Suche die nächste nicht aufhält. Status, 0 ohne Antwort. */
static int suche_ausfuehren(void)
{
	esp_err_t e = ESP_FAIL;
	for (int versuch = 0; versuch < 2 && !suche_abbrechen; versuch++) {
		uint32_t ab = geraet_ms();
		suche_koepfe.laenge = 0;
		esp_http_client_set_timeout_ms(sucher, HTTP_WARTE_MS);
		e = esp_http_client_open(sucher, 0);
		if (e == ESP_OK) {
			esp_http_client_set_timeout_ms(sucher, SUCHE_TAKT_MS);
			e = suche_lesen(ab);
		}
		if (e == ESP_OK) return esp_http_client_get_status_code(sucher);
		/* Auch eine abgebrochene Verbindung ist nicht mehr zu gebrauchen:
		 * Die alte Antwort käme sonst auf die nächste Frage. */
		esp_http_client_close(sucher);
		if (!verbindung_war_zu(e)) break;
	}
	if (!suche_abbrechen) zertifikat_pruefen_nach(sucher);
	return 0;
}

static void namen_suchen(const char *q)
{
	static char pfad[AUFNAHME_PFAD_MAX], url[AUFNAHME_PFAD_MAX + ABLAUF_EINGABE_MAX];
	char b[ABLAUF_EINGABE_MAX], auth[80];
	int status = 0;
	if (!suche_antwort) suche_antwort = suche_koepfe.koerper = heap_caps_malloc(AUFNAHME_NAMEN_JSON_MAX, MALLOC_CAP_SPIRAM);
	if (suche_antwort && !suche_abbrechen && bereit_fuer_styr() && aufnahme_namen_pfad(pfad, sizeof(pfad), q)) {
		zugang_holen(b, sizeof(b), auth, sizeof(auth));
		snprintf(url, sizeof(url), "%s%s", b, pfad);
		if (!sucher) {
			sucher = http_neu(url, HTTP_WARTE_MS);
			if (sucher) esp_http_client_set_user_data(sucher, &suche_koepfe);
		} else {
			esp_http_client_set_url(sucher, url);
		}
		if (sucher) {
			esp_http_client_set_header(sucher, "Authorization", auth);
			status = suche_ausfuehren();
		}
	}
	geraet_sperren();
	ablauf.jetzt_ms = geraet_ms();
	if (status == 401) postausgang.nicht_gekoppelt = true;
	ablauf_namen_antwort(&ablauf, status == 200 && !suche_abbrechen, q, suche_antwort, suche_koepfe.laenge);
	geraet_freigeben();
	bildschirm_anstossen();
}

/* --- Arbeit ------------------------------------------------------------------- */

static void arbeit_aufgabe(void *arg)
{
	(void)arg;
	arbeit_t a;
	for (;;) {
		if (xQueueReceive(arbeiten, &a, portMAX_DELAY) != pdTRUE) continue;
		switch (a.art) {
		case ARBEIT_SUCHEN: suchen(); break;
		case ARBEIT_WLAN: wlan_verbinden(a.a, a.b); break;
		case ARBEIT_KOPPELN: koppeln(a.a, a.b); break;
		case ARBEIT_BILD: bild_laden(a.a); break;
		case ARBEIT_REZEPTE: rezepte_laden(a.wert); break;
		case ARBEIT_REZEPT: rezept_laden(a.a); break;
		case ARBEIT_NAMEN: namen_suchen(a.a); break;
		case ARBEIT_NAMEN_ENDE: namen_ende(); break;
		case ARBEIT_OTA: aktualisieren(a.a); break;
		case ARBEIT_ZERTIFIKAT: zertifikat_pruefen(a.a); break;
		case ARBEIT_ZERTIFIKAT_ANNEHMEN: vorschlag_bestaetigt = vorschlag_da; break;
		case ARBEIT_ZERTIFIKAT_VERWERFEN: vorschlag_da = vorschlag_bestaetigt = false; break;
		}
	}
}

static void auftrag(arbeit_art_t art, const char *x, const char *y)
{
	arbeit_t a = {.art = art};
	if (x) strlcpy(a.a, x, sizeof(a.a));
	if (y) strlcpy(a.b, y, sizeof(a.b));
	if (xQueueSend(arbeiten, &a, 0) != pdTRUE) ESP_LOGW(TAG, "Netzarbeit voll, Auftrag %d verworfen", art);
}

void netz_suchen(void) { auftrag(ARBEIT_SUCHEN, NULL, NULL); }
void netz_wlan_verbinden(const char *ssid, const char *kennwort) { auftrag(ARBEIT_WLAN, ssid, kennwort); }
void netz_koppeln(const char *adresse, const char *code) { auftrag(ARBEIT_KOPPELN, adresse, code); }
void netz_bild_laden(const char *pfad) { auftrag(ARBEIT_BILD, pfad, NULL); }
void netz_rezepte_laden(int ab)
{
	arbeit_t a = {.art = ARBEIT_REZEPTE, .wert = ab};
	if (xQueueSend(arbeiten, &a, 0) != pdTRUE) ESP_LOGW(TAG, "Netzarbeit voll, Rezeptliste verworfen");
}
void netz_rezept_laden(const char *id) { auftrag(ARBEIT_REZEPT, id, NULL); }
void netz_namen_suchen(const char *q)
{
	suche_abbrechen = false;
	auftrag(ARBEIT_NAMEN, q, NULL);
}
void netz_namen_abbrechen(void) { suche_abbrechen = true; }
void netz_namen_ende(void)
{
	suche_abbrechen = true;
	auftrag(ARBEIT_NAMEN_ENDE, NULL, NULL);
}
void netz_aktualisieren(const char *fassung) { auftrag(ARBEIT_OTA, fassung, NULL); }
void netz_aktualisieren_abbrechen(void) { ota_abbrechen = true; }
void netz_zertifikat_pruefen(const char *adresse) { auftrag(ARBEIT_ZERTIFIKAT, adresse, NULL); }
void netz_zertifikat_annehmen(bool ja) { auftrag(ja ? ARBEIT_ZERTIFIKAT_ANNEHMEN : ARBEIT_ZERTIFIKAT_VERWERFEN, NULL, NULL); }

void netz_ruhe(bool an)
{
	if (an) {
		xEventGroupSetBits(zustand, RUHE);
		esp_wifi_stop();
	} else {
		xEventGroupClearBits(zustand, RUHE);
		esp_wifi_start();
	}
}

int netz_rssi(void)
{
	wifi_ap_record_t ap;
	if (!(xEventGroupGetBits(zustand) & WLAN_DA) || esp_wifi_sta_get_ap_info(&ap) != ESP_OK) return -127;
	return ap.rssi;
}

esp_err_t netz_start(void)
{
	zustand = xEventGroupCreate();
	zugang_sperre = xSemaphoreCreateMutex();
	arbeiten = xQueueCreate(12, sizeof(arbeit_t));
	neuer_stand = heap_caps_malloc(sizeof(*neuer_stand), MALLOC_CAP_SPIRAM);
	if (!neuer_stand) return ESP_ERR_NO_MEM;
	kanal_start(&kanal);

	mbedtls_x509_crt_init(&leerer_anker);
	char adresse[ABLAUF_EINGABE_MAX] = "", s[64] = "";
	if (speicher_styr_lesen(adresse, sizeof(adresse), s, sizeof(s))) {
		zugang_setzen(adresse, s);
		if (speicher_ca_lesen(vorschlag, sizeof(vorschlag))) ca_setzen(vorschlag);
		vorschlag[0] = 0;
	}

	ESP_ERROR_CHECK(esp_netif_init());
	ESP_ERROR_CHECK(esp_event_loop_create_default());
	esp_netif_create_default_wifi_sta();
	wifi_init_config_t c = WIFI_INIT_CONFIG_DEFAULT();
	ESP_ERROR_CHECK(esp_wifi_init(&c));
	ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wlan_ereignis, NULL));
	ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wlan_ereignis, NULL));
	ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
	ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
	char ssid[33], kennwort[65];
	if (speicher_wlan_lesen(ssid, kennwort)) {
		wlan_eingerichtet = true;
		wlan_konfigurieren(ssid, kennwort);
	}
	ESP_ERROR_CHECK(esp_wifi_start());

	xTaskCreate(kanal_aufgabe, "kanal", 6144, NULL, 4, NULL);
	xTaskCreate(post_aufgabe, "post", 6144, NULL, 4, NULL);
	xTaskCreate(arbeit_aufgabe, "netzarbeit", 8192, NULL, 3, NULL);
	return ESP_OK;
}
