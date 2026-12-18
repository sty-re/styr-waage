/*
 * I2S-Mono-Lautsprechertreiber (z. B. MAX98357A) für ESP-IDF v6.1.1.
 *
 * - Bindet das Tonmodul aus kern/ton.h über ton_ausgabe_t an.
 * - Ohne konfigurierte Pins (Testboard oder Platzhalter -1) laufen alle
 *   Aufrufe still ins Leere.
 * - Der Verstärker (board.ton_sd, geteilt mit der Akkumessung über
 *   components/freigabe) und der I2S-Kanal sind in Ruhe und im Schlaf
 *   abgeschaltet und laufen nur während eines Klangs. Reihenfolge und
 *   Wartezeiten nach dem Datenblatt stehen in ton_i2s.c.
 */
#ifndef STYR_TON_I2S_H
#define STYR_TON_I2S_H

#include <stdbool.h>

#include "ton.h"

void ton_i2s_start(ton_ausgabe_t *ausgabe);
void ton_i2s_ruhe(bool an);
/* Ein Klang läuft gerade (dann misst die Akkumessung nicht). */
bool ton_i2s_spielt(void);

#endif
