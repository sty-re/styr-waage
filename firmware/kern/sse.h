/*
 * Zeilenleser für Server-Sent Events (GET /waage/v1/live).
 *
 * Nimmt Bytes in beliebigen Stücken, wie sie aus dem Socket kommen.
 * Zeilen enden auf LF, CRLF oder CR. Felder nach der Norm von WHATWG:
 * "event" setzt die Art, jede "data"-Zeile hängt an (mit Zeilenumbruch
 * dazwischen), eine Leerzeile schickt das Ereignis ab. Zeilen mit ":"
 * vorne sind Kommentare; Styr schickt alle 20 s ": da" als Lebenszeichen.
 *
 * Ein Ereignis, das nicht in den Puffer passt, wird verworfen, nicht
 * abgeschnitten weitergegeben.
 */
#ifndef STYR_SSE_H
#define STYR_SSE_H

#include <stdbool.h>
#include <stddef.h>

#define SSE_ZEILE_MAX 8192
#define SSE_DATEN_MAX 8192
#define SSE_ART_MAX 32

typedef void (*sse_ereignis_fn)(void *ctx, const char *art, const char *daten, size_t laenge);
typedef void (*sse_kommentar_fn)(void *ctx, const char *text);

typedef struct {
	char zeile[SSE_ZEILE_MAX];
	size_t zeile_laenge;
	bool zeile_zu_lang;
	bool nach_cr;
	bool anfang;          /* noch kein Byte gelesen (BOM überspringen) */
	int bom_gelesen;

	char art[SSE_ART_MAX];
	char daten[SSE_DATEN_MAX];
	size_t daten_laenge;
	bool daten_da;
	bool daten_zu_lang;

	sse_ereignis_fn bei_ereignis;
	sse_kommentar_fn bei_kommentar;
	void *ctx;
} sse_t;

void sse_start(sse_t *s, sse_ereignis_fn ereignis, sse_kommentar_fn kommentar, void *ctx);
void sse_lesen(sse_t *s, const char *bytes, size_t n);

#endif
