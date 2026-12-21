#include "foto.h"

void foto_fuellend(const uint16_t *q, int qb, int qh, int q_stride, uint16_t *z, int zb, int zh)
{
	if (qb <= 0 || qh <= 0 || zb <= 0 || zh <= 0) return;
	/* Ausschnitt der Quelle mit dem Seitenverhältnis des Ziels, mittig.
	 * Breiter als das Ziel: links und rechts weg, sonst oben und unten. */
	int ab, ah;
	if ((int64_t)qb * zh > (int64_t)qh * zb) {
		ah = qh;
		ab = (int)((int64_t)qh * zb / zh);
	} else {
		ab = qb;
		ah = (int)((int64_t)qb * zh / zb);
	}
	if (ab < 1) ab = 1;
	if (ah < 1) ah = 1;
	int x0 = (qb - ab) / 2, y0 = (qh - ah) / 2;
	for (int ty = 0; ty < zh; ty++) {
		int sy1 = y0 + (int)((int64_t)ty * ah / zh);
		int sy2 = y0 + (int)((int64_t)(ty + 1) * ah / zh);
		if (sy2 <= sy1) sy2 = sy1 + 1;
		for (int tx = 0; tx < zb; tx++) {
			int sx1 = x0 + (int)((int64_t)tx * ab / zb);
			int sx2 = x0 + (int)((int64_t)(tx + 1) * ab / zb);
			if (sx2 <= sx1) sx2 = sx1 + 1;
			uint32_t r = 0, g = 0, b = 0, n = 0;
			for (int y = sy1; y < sy2; y++) {
				const uint16_t *zeile = q + (int64_t)y * q_stride;
				for (int x = sx1; x < sx2; x++) {
					uint16_t p = zeile[x];
					r += p >> 11;
					g += (p >> 5) & 0x3F;
					b += p & 0x1F;
					n++;
				}
			}
			z[ty * zb + tx] = (uint16_t)(((r / n) << 11) | ((g / n) << 5) | (b / n));
		}
	}
}
