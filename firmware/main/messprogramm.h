/*
 * Messprogramm für die Prüfung am Testboard (menuconfig: Styr-Waage ›
 * Messprogramm, oder sdkconfig.messen). Statt der Waage läuft nur der
 * Wandler mit Filter, jede Messung geht als CSV-Zeile auf die serielle
 * Schnittstelle:
 *
 *   # styr-messung 1
 *   # takt_hz=40.0
 *   # faktor=0.000412  (Gramm je Zählschritt aus dem NVS, 0 = unbekannt)
 *   # null_roh=123456
 *   ms,roh,gramm,stabil,marke
 *
 * Kurz drücken zählt "marke" hoch (Abschnitte für Eckenlast und
 * Einschwingen), lang drücken setzt Tara. Auswertung mit
 * firmware/werkzeuge/messen.py.
 */
#ifndef STYR_MESSPROGRAMM_H
#define STYR_MESSPROGRAMM_H

void messprogramm_starten(void);

#endif
