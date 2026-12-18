/*
 * Schlafen und Aus (docs/anforderungen.md, Abschnitt Strom).
 *
 * Schlafen: Licht, Panel und WLAN aus, der Prozessor im Light Sleep. Er
 * wacht einmal je Sekunde auf, misst mit dem CS1237 bei 640 Hz (vier
 * Wandlungen, gut 6 ms) und schläft weiter, bis 20 g dazukommen oder der
 * Knopf gedrückt wird. Nach 12 h: Aus.
 *
 * Aus: Die Selbsthaltung des 3,3-V-Reglers fällt ab, die Platine ist
 * stromlos bis auf den Knopf (docs/bauteile.md, Abschnitt 5). Hängt die
 * Waage am USB, bleibt Strom da; dann Deep Sleep, den nur der Knopf weckt.
 */
#ifndef STYR_SCHLAFEN_H
#define STYR_SCHLAFEN_H

/* Aus der Aufgabe "messen", kehrt beim Aufwachen zurück. */
void schlafen_schleife(void);

void schlafen_aus(void);

#endif
