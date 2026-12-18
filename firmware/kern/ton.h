/*
 * Tonsteuerung und Klangsynthese ohne Hardware (kern/).
 *
 * Eine schmale Ausgabeschnittstelle (abspielen, stoppen, lautstaerke)
 * trennt die Logik vom Treiber (I2S auf dem ESP32-S31, Protokoll im
 * Simulator, Mock in den PC-Tests).
 *
 * - Timeralarm wiederholt alle TON_ALARM_ABSTAND_MS, bis er bestätigt wird.
 * - Rückmeldungen (Zielgewicht, Tara, Fehler) sind kurz, leise und getrennt
 *   vom Timerton schaltbar.
 * - Stummschaltung unterdrückt jeden Klang; der visuelle Timeralarm bleibt
 *   davon unberührt.
 */
#ifndef STYR_TON_H
#define STYR_TON_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TON_ALARM_ABSTAND_MS 2500u
#define TON_ABTASTRATE_HZ 16000u
#define TON_LAUTSTAERKE_STANDARD 60
/* Höchste Spitze eines Abtastwerts: −3 dBFS (32767 x 10^(−3/20)). Mehr
 * gibt die Synthese bei keiner Lautstärke aus. Die Platine verlangt das:
 * 0 dBFS wären 0,4 W Sinus an 8 Ohm, ein Rechteck 0,8 W und 0,26 A, und
 * das wird auf den GND-Kontakten des Flachkabels knapp (platine/README.md,
 * Lautsprecher). */
#define TON_SPITZE_MAX 23197

typedef enum {
	KLANG_KEINER = 0,
	KLANG_TIMER,
	KLANG_ZIEL,
	KLANG_TARA,
	KLANG_FEHLER,
	KLANG_PROBE,
} klang_t;

typedef struct {
	void *ctx;
	void (*abspielen)(void *ctx, klang_t klang, uint8_t lautstaerke);
	void (*stoppen)(void *ctx);
	void (*lautstaerke)(void *ctx, uint8_t prozent);
} ton_ausgabe_t;

typedef struct {
	ton_ausgabe_t ausgabe;
	uint8_t lautstaerke;     /* 0 bis 100 % */
	bool rueckmeldung_an;
	bool timer_an;
	bool stumm;
	bool alarm_aktiv;
	uint32_t alarm_naechster_ms;
} ton_steuerung_t;

void ton_init(ton_steuerung_t *t, const ton_ausgabe_t *ausgabe);
void ton_ausgabe_setzen(ton_steuerung_t *t, const ton_ausgabe_t *ausgabe);

void ton_konfigurieren(ton_steuerung_t *t, uint8_t lautstaerke, bool rueckmeldung_an, bool timer_an, bool stumm);

/* Spielt einen Einzelklang, sofern Lautstärke, Kategorie und Stummschaltung es erlauben.
 * Gibt true zurück, wenn ein Klang an die Ausgabe geschickt wurde. */
bool ton_abspielen(ton_steuerung_t *t, klang_t klang);

/* Startet den wiederkehrenden Timeralarm (spielt sofort, dann alle TON_ALARM_ABSTAND_MS). */
void ton_alarm_start(ton_steuerung_t *t, uint32_t jetzt_ms);
void ton_alarm_stop(ton_steuerung_t *t);

/* Im Takt aufrufen, damit der Timeralarm wiederholt. */
void ton_takt(ton_steuerung_t *t, uint32_t jetzt_ms);

/* Name eines Klangs für Protokoll und Tests. */
const char *ton_klang_name(klang_t klang);

/* Erzeugt 16-Bit-Mono-PCM für einen eingebauten Klang (ohne externe Dateien).
 * Gibt die Gesamtzahl der Samples dieses Klangs zurück; ab offset werden
 * höchstens anzahl Samples in aus geschrieben. */
size_t ton_klang_laenge(klang_t klang, uint32_t abtastrate_hz);
size_t ton_synthese(klang_t klang, size_t offset, int16_t *aus, size_t anzahl, uint32_t abtastrate_hz,
                    uint8_t lautstaerke);

#endif
