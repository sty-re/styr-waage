#include "knopf.h"

#include <string.h>

void knopf_start(knopf_t *k)
{
	memset(k, 0, sizeof(*k));
}

void knopf_verwerfen(knopf_t *k)
{
	k->unten = true;
	k->roh = true;
	k->verbraucht = true;
	k->gestartet = true;
}

knopf_ereignis_t knopf_takt(knopf_t *k, bool unten, uint32_t jetzt_ms)
{
	if (!k->gestartet || unten != k->roh) {
		k->gestartet = true;
		k->roh = unten;
		k->roh_seit_ms = jetzt_ms;
	}
	if (k->roh != k->unten && (uint32_t)(jetzt_ms - k->roh_seit_ms) >= KNOPF_ENTPRELLEN_MS) {
		k->unten = k->roh;
		if (k->unten) {
			/* Der Druck begann mit der ersten Flanke, nicht nach dem Entprellen. */
			k->unten_seit_ms = k->roh_seit_ms;
			k->verbraucht = false;
		} else if (!k->verbraucht) {
			uint32_t dauer = k->roh_seit_ms - k->unten_seit_ms;
			return dauer >= KNOPF_LANG_MS ? KNOPF_LANG : KNOPF_KURZ;
		}
	}
	if (k->unten && !k->verbraucht && (uint32_t)(jetzt_ms - k->unten_seit_ms) >= KNOPF_AUS_MS) {
		k->verbraucht = true;
		return KNOPF_AUS;
	}
	return KNOPF_NICHTS;
}
