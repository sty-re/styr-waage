#include "geraet.h"

#include <string.h>

#include "akku.h"
#include "aktualisieren.h"
#include "bildschirm.h"
#include "board.h"
#include "drehgeber.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_random.h"
#include "protokoll.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "netz.h"
#include "schlafen.h"
#include "speicher.h"
#include "ton_i2s.h"
#include "wandler.h"

static const char *TAG = "geraet";

waage_t waage;
ablauf_t ablauf;
postausgang_t postausgang;

static SemaphoreHandle_t sperre;
static QueueHandle_t eingaben;
static TaskHandle_t bedienung_aufgabe;
static int32_t null_gesichert;
static platte_t platten_gesichert[PLATTEN_MAX];

/* Feldweise, nicht mit memcmp: platte_t hat Füllbytes. */
static bool platten_gleich(const platte_t *x, const platte_t *y)
{
	for (int i = 0; i < PLATTEN_MAX; i++)
		if (x[i].da != y[i].da || x[i].null_roh != y[i].null_roh || x[i].alter != y[i].alter) return false;
	return true;
}

typedef struct {
	eingabe_t e;
	int wert;
	char text[ABLAUF_EINGABE_MAX];
} eingabe_eintrag_t;

uint32_t geraet_ms(void)
{
	return (uint32_t)(esp_timer_get_time() / 1000);
}

void geraet_sperren(void)
{
	xSemaphoreTakeRecursive(sperre, portMAX_DELAY);
}

bool geraet_sperren_bis(uint32_t ms)
{
	return xSemaphoreTakeRecursive(sperre, pdMS_TO_TICKS(ms)) == pdTRUE;
}

void geraet_freigeben(void)
{
	xSemaphoreGiveRecursive(sperre);
}

void geraet_eingabe(eingabe_t e, int wert, const char *text)
{
	eingabe_eintrag_t x = {.e = e, .wert = wert};
	if (text) strlcpy(x.text, text, sizeof(x.text));
	xQueueSend(eingaben, &x, 0);
	if (bedienung_aufgabe) xTaskNotifyGive(bedienung_aufgabe);
}

static uint32_t zufall(void *ctx)
{
	(void)ctx;
	return esp_random();
}

/* Führt aus, was der Ablauf verlangt. Teure Dinge (Netz) gehen an die
 * Netzaufgabe, hier wird nichts blockiert. */
void geraet_befehle(void)
{
	befehl_t liste[ABLAUF_BEFEHLE_MAX];
	int n = 0;
	char ssid[33], kennwort[65], adresse[ABLAUF_EINGABE_MAX], code[11], bild[STAND_BILD_MAX], fassung[STAND_FASSUNG_MAX],
	    rezept_id[STAND_ID_MAX], gesucht[STAND_NAME_MAX];
	int entdecken_ab;
	einstellungen_t einst;
	abgleich_t abgleich;

	geraet_sperren();
	while (n < ABLAUF_BEFEHLE_MAX && ablauf_befehl(&ablauf, &liste[n])) n++;
	strlcpy(ssid, ablauf.ssid, sizeof(ssid));
	strlcpy(kennwort, ablauf.kennwort, sizeof(kennwort));
	strlcpy(adresse, ablauf.adresse, sizeof(adresse));
	strlcpy(code, ablauf.code, sizeof(code));
	strlcpy(bild, ablauf.bild_angefragt, sizeof(bild));
	strlcpy(fassung, ablauf.stand.fassung, sizeof(fassung));
	strlcpy(rezept_id, ablauf.entdecken_rezept_id, sizeof(rezept_id));
	strlcpy(gesucht, ablauf.auf.gesucht, sizeof(gesucht));
	entdecken_ab = ablauf.entdecken.angefragt_ab;
	einst = ablauf.einst;
	abgleich = waage.abgleich;
	geraet_freigeben();

	for (int i = 0; i < n; i++) {
		switch (liste[i]) {
		case BEFEHL_SICHERN_EINSTELLUNGEN: speicher_einstellungen_schreiben(&einst); break;
		case BEFEHL_SICHERN_ABGLEICH:
		case BEFEHL_SICHERN_NULLPUNKT:
			speicher_abgleich_schreiben(&abgleich);
			null_gesichert = abgleich.null_roh;
			memcpy(platten_gesichert, abgleich.platten, sizeof(platten_gesichert));
			break;
		case BEFEHL_HELLIGKEIT: bildschirm_licht(einst.helligkeit); break;
		case BEFEHL_WLAN_SUCHEN: netz_suchen(); break;
		case BEFEHL_WLAN_VERBINDEN: netz_wlan_verbinden(ssid, kennwort); break;
		case BEFEHL_KOPPELN: netz_koppeln(adresse, code); break;
		case BEFEHL_BILD_LADEN: netz_bild_laden(bild); break;
		case BEFEHL_REZEPTE_LADEN: netz_rezepte_laden(entdecken_ab); break;
		case BEFEHL_REZEPT_LADEN: netz_rezept_laden(rezept_id); break;
		case BEFEHL_NAMEN_SUCHEN: netz_namen_suchen(gesucht); break;
		case BEFEHL_NAMEN_ABBRECHEN: netz_namen_abbrechen(); break;
		case BEFEHL_NAMEN_ENDE: netz_namen_ende(); break;
		case BEFEHL_AKTUALISIEREN: netz_aktualisieren(fassung); break;
		case BEFEHL_AKTUALISIEREN_ABBRECHEN: netz_aktualisieren_abbrechen(); break;
		case BEFEHL_ZERTIFIKAT_PRUEFEN: netz_zertifikat_pruefen(adresse); break;
		case BEFEHL_ZERTIFIKAT_ANNEHMEN: netz_zertifikat_annehmen(true); break;
		case BEFEHL_ZERTIFIKAT_VERWERFEN: netz_zertifikat_annehmen(false); break;
		case BEFEHL_NACHTS_WECKEN: netz_ruhe(false); break; /* die Anzeige bleibt aus */
		case BEFEHL_FASSUNG_BESTAETIGEN: aktualisieren_bestaetigen(); break;
		case BEFEHL_NEUSTART: aktualisieren_zurueck(); break;
		case BEFEHL_SCHLAFEN:
			/* Die Schleife selbst läuft in der Aufgabe "messen". */
			ton_i2s_ruhe(true);
			bildschirm_aus();
			netz_ruhe(true);
			break;
		case BEFEHL_WECKEN:
			ton_i2s_ruhe(false);
			bildschirm_an();
			netz_ruhe(false);
			break;
		case BEFEHL_AUSSCHALTEN: schlafen_aus(); break;
		}
	}
}

static void messen(void *arg)
{
	(void)arg;
	for (;;) {
		aktualisieren_wachhund();
		int32_t roh;
		bool voll;
		esp_err_t e = wandler_lesen(&roh, &voll, 500);
		if (e != ESP_OK) {
			ESP_LOGW(TAG, "kein Wert vom Wandler");
			continue;
		}
		geraet_sperren();
		int32_t gramm_vorher = waage.gramm;
		waage_messung(&waage, roh, voll);
		ablauf_takt(&ablauf, geraet_ms());
		bool gramm_neu = waage.gramm != gramm_vorher;
		bool schlaeft = ablauf.schlaeft;
		bool bereit = waage_bereit(&waage);
		/* Den Nullpunkt vom Einschalten sichern, damit ein Einschalten mit
		 * Schüssel den richtigen hat; ebenso die erkannte Platte, deren
		 * Nullpunkt mitwandert. */
		int32_t null_jetzt = waage.abgleich.null_roh;
		bool null_neu = bereit && waage.abgleich.gueltig &&
		                (null_jetzt != null_gesichert ||
		                 !platten_gleich(waage.abgleich.platten, platten_gesichert));
		abgleich_t a = waage.abgleich;
		geraet_freigeben();
		/* Ein neues Gewicht zeigt die Anzeige gleich, nicht erst im nächsten
		 * Takt. */
		if (gramm_neu && !schlaeft) bildschirm_anstossen();

		if (null_neu) {
			speicher_abgleich_schreiben(&a);
			null_gesichert = null_jetzt;
			memcpy(platten_gesichert, a.platten, sizeof(platten_gesichert));
		}
		if (schlaeft) {
			geraet_befehle();
			schlafen_schleife();
		}
	}
}

#define BEDIENUNG_MS 5

static void bedienung(void *arg)
{
	(void)arg;
	uint32_t akku_ms = 0;
	for (;;) {
		aktualisieren_wachhund();
		int wert;
		dreh_ereignis_t d = drehgeber_abfragen(&wert);
		bool eingabe = false;
		if (d != DREH_NICHTS) {
			geraet_sperren();
			ablauf.jetzt_ms = geraet_ms();
			if (d == DREH_DREHEN) ablauf_eingabe(&ablauf, EINGABE_DREHEN, wert, NULL);
			else if (d == DREH_AUS) ablauf_eingabe(&ablauf, EINGABE_KNOPF_AUS, 0, NULL);
			else ablauf_eingabe(&ablauf, d == DREH_LANG ? EINGABE_KNOPF_LANG : EINGABE_KNOPF, 0, NULL);
			geraet_freigeben();
			eingabe = true;
		}
		eingabe_eintrag_t x;
		while (xQueueReceive(eingaben, &x, 0) == pdTRUE) {
			geraet_sperren();
			ablauf.jetzt_ms = geraet_ms();
			ablauf_eingabe(&ablauf, x.e, x.wert, x.text);
			geraet_freigeben();
			eingabe = true;
		}
		/* Die Folge gleich zeigen, nicht erst im nächsten Takt der Anzeige. */
		if (eingabe) bildschirm_anstossen();
		uint32_t jetzt = geraet_ms();
		if (jetzt - akku_ms >= 2000) {
			akku_ms = jetzt;
			/* Während eines Tons zieht der Verstärker Strom aus SYS; die
			 * Messung zeigte dann zu wenig. Den alten Wert behalten. */
			if (!ton_i2s_spielt()) akku_messen();
			int rssi = netz_rssi();
			geraet_sperren();
			ablauf_zustand(&ablauf, akku_prozent(), akku_netzteil(), akku_laedt(), akku_ladung() == LADUNG_VOLL, rssi);
			ablauf_ladepause(&ablauf, akku_ladung() == LADUNG_TEMPERATUR);
			geraet_freigeben();
		}
		geraet_befehle();
		/* Drehgeber alle BEDIENUNG_MS, Tipps aus der Oberfläche sofort. */
		ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(BEDIENUNG_MS));
	}
}

esp_err_t geraet_start(void)
{
	sperre = xSemaphoreCreateRecursiveMutex();
	eingaben = xQueueCreate(16, sizeof(eingabe_eintrag_t));

	abgleich_t a = {.null_roh = 0, .faktor = 0.0f, .gueltig = false};
	if (!speicher_abgleich_lesen(&a)) ESP_LOGW(TAG, "noch nicht abgeglichen");
	null_gesichert = a.null_roh;
	memcpy(platten_gesichert, a.platten, sizeof(platten_gesichert));
	einstellungen_t e = {.helligkeit = 60, .schlaf_min = 3};
	speicher_einstellungen_lesen(&e);
	char adresse[ABLAUF_EINGABE_MAX] = "", schluessel[64] = "";
	bool gekoppelt = speicher_styr_lesen(adresse, sizeof(adresse), schluessel, sizeof(schluessel));
	bool ca = gekoppelt && speicher_ca_da();

	esp_err_t w = wandler_start(board.wandler_dout, board.wandler_sclk, board.wandler_bruecke, WANDLER_40HZ);
	waage_start(&waage, &a, wandler_takt_hz());
	post_start(&postausgang, zufall, NULL);
	const esp_app_desc_t *abbild = esp_app_get_description();
	ablauf_start(&ablauf, &waage, &postausgang, &e, abbild->version, platine_aus_projekt(abbild->project_name), gekoppelt,
	             adresse, geraet_ms());
	ton_ausgabe_t ton_aus;
	ton_i2s_start(&ton_aus);
	ablauf_ton_ausgabe(&ablauf, &ton_aus);
	ablauf_ca_gespeichert(&ablauf, ca);
	aktualisieren_beim_start();
	if (aktualisieren_neu()) ablauf_neue_fassung(&ablauf);
	drehgeber_start(board.dreh_a, board.dreh_b, board.taster, board.zaehler_je_raste, board.dreh_pull_intern);

	if (w == ESP_OK) xTaskCreate(messen, "messen", 6144, NULL, 10, NULL);
	xTaskCreate(bedienung, "bedienung", 6144, NULL, 8, &bedienung_aufgabe);
	return w;
}
