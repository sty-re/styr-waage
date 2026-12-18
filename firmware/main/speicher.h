/*
 * Was die Waage sich merkt, im NVS unter dem Namensraum "styr":
 * WLAN, Styr-Adresse und Geräteschlüssel, Abgleich, Einstellungen.
 *
 * Auf der eigenen Platine ist das NVS verschlüsselt (sdkconfig.platine):
 * HMAC-Verfahren, der Schlüssel liegt im eFuse-Block, den die Firmware
 * beim ersten Start selbst brennt. Auf dem Testboard bleibt es aus, weil
 * das Brennen nicht rückgängig zu machen ist.
 */
#ifndef STYR_SPEICHER_H
#define STYR_SPEICHER_H

#include <stdbool.h>

#include "ablauf.h"
#include "esp_err.h"
#include "waage.h"

esp_err_t speicher_start(void);

bool speicher_abgleich_lesen(abgleich_t *a);
void speicher_abgleich_schreiben(const abgleich_t *a);

void speicher_einstellungen_lesen(einstellungen_t *e);
void speicher_einstellungen_schreiben(const einstellungen_t *e);

bool speicher_wlan_lesen(char ssid[33], char kennwort[65]);
void speicher_wlan_schreiben(const char *ssid, const char *kennwort);

bool speicher_styr_lesen(char *adresse, size_t a_groesse, char *schluessel, size_t s_groesse);
void speicher_styr_schreiben(const char *adresse, const char *schluessel);

#endif
