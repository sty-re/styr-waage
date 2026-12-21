/*
 * Fotos auf ihre Größe auf dem Schirm bringen, einmal nach dem Dekodieren
 * und außerhalb der Bildschirmaufgabe. Danach zeichnet LVGL sie Pixel für
 * Pixel, ohne bei jedem Bild zu skalieren.
 */
#ifndef STYR_FOTO_H
#define STYR_FOTO_H

#include <stdint.h>

/* RGB565 von q (qb x qh, Zeilenabstand q_stride Pixel) nach z (zb x zh,
 * dicht): so verkleinert, dass es den Rahmen füllt, und mittig
 * beschnitten, wie LV_IMAGE_ALIGN_COVER. Beim Verkleinern ist jedes
 * Zielpixel der Mittelwert der Quellpixel, die es überdeckt; ist die
 * Quelle kleiner, wird das nächste Pixel genommen. */
void foto_fuellend(const uint16_t *q, int qb, int qh, int q_stride, uint16_t *z, int zb, int zh);

#endif
