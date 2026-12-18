/*
 * Gemeinsamer Ausgang für Akkumessung und Lautsprecher (kern/anforderung.h).
 */
#include "../anforderung.h"
#include "pruefen.h"

/* Die Akkumessung endet mitten im Ton: Der Verstärker bleibt an. */
static void messung_schaltet_ton_nicht_ab(void)
{
	anforderung_t a = {0};
	bool hoch = false;
	if (anforderung_an(&a)) hoch = true;  /* Ton */
	PRUEFE(hoch);
	PRUEFE(!anforderung_an(&a));          /* Messung, schon hoch */
	PRUEFE(!anforderung_aus(&a));         /* Messung fertig */
	PRUEFE_GLEICH(a.anzahl, 1);
	PRUEFE(anforderung_aus(&a));          /* Ton fertig: jetzt tief */
	PRUEFE_GLEICH(a.anzahl, 0);
}

static void ton_endet_waehrend_der_messung(void)
{
	anforderung_t a = {0};
	PRUEFE(anforderung_an(&a));           /* Messung */
	PRUEFE(!anforderung_an(&a));          /* Ton */
	PRUEFE(!anforderung_aus(&a));         /* Ton fertig, Messung läuft */
	PRUEFE(anforderung_aus(&a));
}

static void ueberzaehliges_aus_zaehlt_nicht(void)
{
	anforderung_t a = {0};
	PRUEFE(!anforderung_aus(&a));
	PRUEFE_GLEICH(a.anzahl, 0);
	PRUEFE(anforderung_an(&a));           /* geht danach normal hoch */
}

int main(void)
{
	LAUF(messung_schaltet_ton_nicht_ab);
	LAUF(ton_endet_waehrend_der_messung);
	LAUF(ueberzaehliges_aus_zaehlt_nicht);
	return pruef_ende("test_anforderung");
}
