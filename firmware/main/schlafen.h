/*
 * Schlafen und Aus (docs/anforderungen.md, Abschnitt Strom).
 *
 * Schlafen: Licht, Panel und WLAN aus, der Prozessor im Light Sleep. Er
 * wacht einmal je Sekunde auf, misst mit dem CS1237 bei 640 Hz (vier
 * Wandlungen, gut 6 ms) und schläft weiter, bis 20 g dazukommen oder der
 * Knopf gedrückt wird. Nach 12 h: Aus.
 *
 * Wecken aus dem Schlafen: der Knopf (GPIO-Wecker) und die Messung je
 * Sekunde (Zeitgeber). USB weckt nicht; VBUS_DET (GPIO6) könnte es.
 *
 * Aus: Die Selbsthaltung des 3,3-V-Reglers fällt ab. Auf der eigenen
 * Platine hängt EN des Reglers nur an PWR_HOLD und am Knopf, nicht an
 * VBUS: Die Waage geht auch am USB ganz aus, der Lader lädt weiter. Den
 * Deep Sleep danach erreicht sie nur, solange der Regler noch nachläuft
 * (etwa 1 s über R7/C6) oder auf einer Platine, die über USB versorgt
 * bleibt; wecken kann dann nur der Knopf (GPIO2, LP-GPIO).
 */
#ifndef STYR_SCHLAFEN_H
#define STYR_SCHLAFEN_H

/* Aus der Aufgabe "messen", kehrt beim Aufwachen zurück. */
void schlafen_schleife(void);

void schlafen_aus(void);

#endif
