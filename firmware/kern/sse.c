#include "sse.h"

#include <string.h>

static const unsigned char BOM[3] = {0xEF, 0xBB, 0xBF};

void sse_start(sse_t *s, sse_ereignis_fn ereignis, sse_kommentar_fn kommentar, void *ctx)
{
	memset(s, 0, sizeof(*s));
	s->anfang = true;
	s->bei_ereignis = ereignis;
	s->bei_kommentar = kommentar;
	s->ctx = ctx;
}

static void ereignis_leeren(sse_t *s)
{
	s->art[0] = '\0';
	s->daten_laenge = 0;
	s->daten[0] = '\0';
	s->daten_da = false;
	s->daten_zu_lang = false;
}

static void abschicken(sse_t *s)
{
	if (s->daten_da && !s->daten_zu_lang && s->bei_ereignis) {
		s->daten[s->daten_laenge] = '\0';
		s->bei_ereignis(s->ctx, s->art[0] ? s->art : "message", s->daten, s->daten_laenge);
	}
	ereignis_leeren(s);
}

static void daten_anhaengen(sse_t *s, const char *wert, size_t n)
{
	size_t noetig = n + (s->daten_da ? 1 : 0);
	if (s->daten_zu_lang || s->daten_laenge + noetig >= SSE_DATEN_MAX) {
		s->daten_zu_lang = true;
		s->daten_da = true;
		return;
	}
	if (s->daten_da) s->daten[s->daten_laenge++] = '\n';
	memcpy(s->daten + s->daten_laenge, wert, n);
	s->daten_laenge += n;
	s->daten_da = true;
}

static void zeile_fertig(sse_t *s)
{
	if (s->zeile_zu_lang) {
		/* Was in der Zeile stand, ist verloren. Das Ereignis taugt nicht. */
		s->daten_zu_lang = true;
		s->daten_da = true;
		s->zeile_zu_lang = false;
		s->zeile_laenge = 0;
		return;
	}
	size_t n = s->zeile_laenge;
	s->zeile[n] = '\0';
	s->zeile_laenge = 0;

	if (n == 0) {
		abschicken(s);
		return;
	}
	if (s->zeile[0] == ':') {
		const char *text = s->zeile + 1;
		if (*text == ' ') text++;
		if (s->bei_kommentar) s->bei_kommentar(s->ctx, text);
		return;
	}

	char *feld = s->zeile;
	char *wert = memchr(s->zeile, ':', n);
	size_t wert_laenge = 0;
	if (wert) {
		*wert++ = '\0';
		if (*wert == ' ') wert++;
		wert_laenge = n - (size_t)(wert - s->zeile);
	} else {
		wert = s->zeile + n;
	}

	if (strcmp(feld, "event") == 0) {
		size_t k = wert_laenge < SSE_ART_MAX - 1 ? wert_laenge : SSE_ART_MAX - 1;
		memcpy(s->art, wert, k);
		s->art[k] = '\0';
	} else if (strcmp(feld, "data") == 0) {
		daten_anhaengen(s, wert, wert_laenge);
	}
	/* "id" und "retry" braucht die Waage nicht: Sie fängt nach einem
	 * Abriss mit dem ganzen Stand neu an und wartet nach eigener Regel. */
}

void sse_lesen(sse_t *s, const char *bytes, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		unsigned char c = (unsigned char)bytes[i];
		if (s->anfang) {
			if (c == BOM[s->bom_gelesen]) {
				if (++s->bom_gelesen == 3) s->anfang = false;
				continue;
			}
			s->anfang = false;
			/* Kein BOM: angefangene Bytes zählen als Text. */
			for (int k = 0; k < s->bom_gelesen; k++) {
				if (s->zeile_laenge < SSE_ZEILE_MAX - 1) s->zeile[s->zeile_laenge++] = (char)BOM[k];
			}
		}
		if (c == '\n') {
			if (s->nach_cr) {
				s->nach_cr = false;
				continue;
			}
			zeile_fertig(s);
		} else if (c == '\r') {
			zeile_fertig(s);
			s->nach_cr = true;
		} else {
			s->nach_cr = false;
			if (s->zeile_laenge < SSE_ZEILE_MAX - 1) s->zeile[s->zeile_laenge++] = (char)c;
			else s->zeile_zu_lang = true;
		}
	}
}
