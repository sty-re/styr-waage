/*
 * Schlafen und Aus (docs/anforderungen.md, Abschnitt Strom).
 *
 * Schlafen: Licht, Panel und WLAN aus, der Prozessor im Light Sleep. Er
 * wacht einmal je Sekunde auf, misst mit dem CS1237 bei 640 Hz (vier
 * Wandlungen, gut 6 ms) und schläft weiter, bis 20 g dazukommen oder der
 * Knopf gedrückt wird. Nach 12 h: Aus.
 *
 * Wecken aus dem Schlafen: der Knopf (GPIO-Wecker) und die Messung je
 * Sekunde (Zeitgeber).
 *
 * Am Kabel (kern/ablauf.h): Die Platine hält den Wandler über VBUS an,
 * "aus" gibt es dann nicht. Die Waage schläft wie oben, misst aber nicht,
 * sondern schaut je Sekunde, ob USB noch steckt; ohne USB geht sie aus.
 *
 * Aus: Licht aus, PWR_HOLD los. Ohne USB und ohne gedrückten Knopf fällt
 * EN des Wandlers nach 2,3 bis 5,2 s. Bis dahin Deep Sleep, den nur der
 * Knopf weckt (GPIO2, LP-GPIO).
 */
#ifndef STYR_SCHLAFEN_H
#define STYR_SCHLAFEN_H

/* Aus der Aufgabe "messen", kehrt beim Aufwachen zurück. */
void schlafen_schleife(void);

void schlafen_aus(void);

#endif
