#include "anforderung.h"

bool anforderung_an(anforderung_t *a)
{
	return a->anzahl++ == 0;
}

bool anforderung_aus(anforderung_t *a)
{
	if (a->anzahl == 0) return false;
	return --a->anzahl == 0;
}
