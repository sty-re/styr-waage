/*
 * Aktualisieren ohne Hardware: wann geladen wird, die Uhr aus dem
 * Date-Kopf und der Download gegen einen nachgebauten Server mit
 * Abrissen, falscher Größe, falscher Prüfsumme und Range.
 *
 * Der Download gegen einen echten HTTP-Server steht in
 * firmware/werkzeuge/ota-pruefen.py (ctest "ota_http").
 */
#include "../ota.h"
#include "pruefen.h"

/* --- Wann ------------------------------------------------------------- */

static ota_lage_t lage(void)
{
	ota_lage_t l = {
		.eigen = "1.0.0", .angebot = "1.0.1", .gesperrt = "", .jetzt_ms = 1000,
		.verbunden = true, .gewuenscht = true, .platte_leer = true, .unberuehrt = true,
		.usb = false, .akku = 80,
	};
	return l;
}

static void nur_neuere_fassung(void)
{
	PRUEFE(ota_neuer("1.0.1", "1.0.0"));
	PRUEFE(ota_neuer("1.0.10", "1.0.9"));
	PRUEFE(ota_neuer("2.0.0", "1.9.9"));
	PRUEFE(!ota_neuer("1.0.0", "1.0.0"));
	PRUEFE(!ota_neuer("0.9.9", "1.0.0"));
	PRUEFE(!ota_neuer("", "1.0.0"));
	PRUEFE(!ota_neuer(NULL, "1.0.0"));
	PRUEFE(!ota_neuer("1.0.1-test", "1.0.0"));
	PRUEFE(!ota_neuer("1.0", "1.0.0"));
	ota_grund_t g;
	ota_lage_t l = lage();
	l.angebot = "1.0.0";
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_NICHTS);
	l.angebot = "0.9.0";
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_NICHTS);
}

static void nur_auf_wunsch_oder_nachts(void)
{
	ota_grund_t g;
	ota_lage_t l = lage();
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_LADEN);
	l.gewuenscht = false;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_ANBIETEN);
	l.nacht = true;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_LADEN);
	/* Nachts, aber eben hat jemand gedrückt. */
	l.unberuehrt = false;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_ANBIETEN);
}

static void nie_beim_wiegen_oder_kochen(void)
{
	ota_grund_t g;
	ota_lage_t l = lage();
	l.kocht = true;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_WARTEN);
	PRUEFE_GLEICH(g, OTA_GRUND_KOCHT);
	l = lage();
	l.platte_leer = false;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_WARTEN);
	PRUEFE_GLEICH(g, OTA_GRUND_PLATTE);
	l = lage();
	l.verbunden = false;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_WARTEN);
	PRUEFE_GLEICH(g, OTA_GRUND_STYR);
}

static void akku_oder_usb(void)
{
	ota_grund_t g;
	ota_lage_t l = lage();
	l.akku = OTA_AKKU_MIN - 1;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_WARTEN);
	PRUEFE_GLEICH(g, OTA_GRUND_AKKU);
	l.usb = true;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_LADEN);
	l.usb = false;
	l.akku = -1; /* unbekannt: wie leer */
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_WARTEN);
	l.akku = OTA_AKKU_MIN;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_LADEN);
}

static void gesperrt_fuer_24h(void)
{
	ota_grund_t g;
	ota_lage_t l = lage();
	l.gesperrt = "1.0.1";
	l.gesperrt_ms = 1000;
	l.jetzt_ms = 1000 + OTA_SPERRE_MS - 1;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_NICHTS);
	l.jetzt_ms = 1000 + OTA_SPERRE_MS;
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_LADEN);
	/* Eine neuere Fassung ist nicht gesperrt. */
	l.jetzt_ms = 2000;
	l.angebot = "1.0.2";
	PRUEFE_GLEICH(ota_entscheiden(&l, &g), OTA_LADEN);
}

/* --- Uhr ------------------------------------------------------------- */

static void datum_aus_dem_kopf(void)
{
	int64_t s;
	PRUEFE(http_datum_lesen("Mon, 01 Jan 2001 00:00:00 GMT", &s));
	PRUEFE_GLEICH(s, 978307200LL);
	PRUEFE(http_datum_lesen("Fri, 18 Dec 2026 01:44:37 GMT", &s));
	PRUEFE_GLEICH(s, 1797558277LL);
	PRUEFE(http_datum_lesen("Tue, 29 Feb 2028 12:00:00 GMT", &s));
	PRUEFE_GLEICH(s, 1835438400LL);
	PRUEFE(!http_datum_lesen("gestern", &s));
	PRUEFE(!http_datum_lesen("Fri, 18 Dez 2026 01:44:37 GMT", &s));
	PRUEFE(!http_datum_lesen("Fri, 18 Dec 2026 01:44:37 CET", &s));
}

static void ortszeit_mit_sommerzeit(void)
{
	int64_t s;
	/* Winter: UTC+1. */
	http_datum_lesen("Fri, 18 Dec 2026 01:44:37 GMT", &s);
	PRUEFE_GLEICH(ortszeit_stunde(s), 2);
	PRUEFE(ota_nacht(ortszeit_stunde(s)));
	/* 2026 stellt Europa am 29. März um 1 Uhr UTC vor. */
	http_datum_lesen("Sun, 29 Mar 2026 00:59:59 GMT", &s);
	PRUEFE_GLEICH(ortszeit_stunde(s), 1);
	http_datum_lesen("Sun, 29 Mar 2026 01:00:00 GMT", &s);
	PRUEFE_GLEICH(ortszeit_stunde(s), 3);
	/* ... und am 25. Oktober um 1 Uhr UTC zurück. */
	http_datum_lesen("Sun, 25 Oct 2026 00:59:59 GMT", &s);
	PRUEFE_GLEICH(ortszeit_stunde(s), 2);
	http_datum_lesen("Sun, 25 Oct 2026 01:00:00 GMT", &s);
	PRUEFE_GLEICH(ortszeit_stunde(s), 2);
	/* Sommer: 1 Uhr UTC ist 3 Uhr, 3 Uhr UTC ist 5 Uhr und nicht mehr Nacht. */
	http_datum_lesen("Wed, 15 Jul 2026 03:00:00 GMT", &s);
	PRUEFE_GLEICH(ortszeit_stunde(s), 5);
	PRUEFE(!ota_nacht(5));
	PRUEFE(!ota_nacht(1));
	PRUEFE(ota_nacht(4));
}

/* --- Download gegen einen nachgebauten Server -------------------------- */

#define ABBILD_MAX 40000

typedef struct {
	/* Server */
	uint8_t abbild[ABBILD_MAX];
	uint32_t groesse;          /* was der Server wirklich hat */
	bool range;                /* versteht Range */
	const char *etag;
	uint32_t abriss_nach[4];   /* je Verbindung: nach so vielen Bytes reißt sie ab, 0 nie */
	int verbindungen;
	int status_erzwingen;      /* !=0: jede Antwort mit diesem Status */
	bool weg;                  /* keine Antwort */
	/* laufende Verbindung */
	uint32_t pos, ende, gesendet, abriss;
	/* Gerät */
	uint8_t partition[ABBILD_MAX];
	uint32_t geschrieben;
	uint32_t summe;            /* einfache Summe statt SHA-256, ota_holen vergleicht nur */
	int abbrechen_nach;        /* so viele Bytes, dann jemand wiegt, -1 nie */
	int gewartet;
} welt_t;

static welt_t w;

static int w_oeffnen(void *ctx, uint32_t ab, int64_t *bereich_ab, char *etag, size_t n)
{
	(void)ctx;
	int k = w.verbindungen++;
	if (w.weg) return 0;
	snprintf(etag, n, "%s", w.etag ? w.etag : "");
	w.gesendet = 0;
	w.abriss = k < 4 ? w.abriss_nach[k] : 0;
	if (w.status_erzwingen) {
		w.pos = w.ende = 0;
		return w.status_erzwingen;
	}
	if (ab > 0 && w.range) {
		if (ab >= w.groesse) return 416;
		w.pos = ab;
		w.ende = w.groesse;
		*bereich_ab = ab;
		return 206;
	}
	w.pos = 0;
	w.ende = w.groesse;
	return 200;
}

static int w_lesen(void *ctx, uint8_t *p, size_t n)
{
	(void)ctx;
	if (w.abriss && w.gesendet >= w.abriss) return -1;
	uint32_t rest = w.ende - w.pos;
	if (rest == 0) return 0;
	if (n > 1000) n = 1000;
	if (n > rest) n = rest;
	if (w.abriss && w.gesendet + n > w.abriss) n = w.abriss - w.gesendet;
	memcpy(p, w.abbild + w.pos, n);
	w.pos += (uint32_t)n;
	w.gesendet += (uint32_t)n;
	return (int)n;
}

static void w_schliessen(void *ctx) { (void)ctx; }

static bool w_schreiben(void *ctx, const uint8_t *d, size_t n)
{
	(void)ctx;
	if (w.geschrieben + n > ABBILD_MAX) return false;
	memcpy(w.partition + w.geschrieben, d, n);
	w.geschrieben += (uint32_t)n;
	return true;
}

static void w_summe(void *ctx, const uint8_t *d, size_t n)
{
	(void)ctx;
	for (size_t i = 0; i < n; i++) w.summe = w.summe * 31u + d[i];
}

static void w_summe_ende(void *ctx, uint8_t aus[32])
{
	(void)ctx;
	memset(aus, 0, 32);
	memcpy(aus, &w.summe, sizeof(w.summe));
}

static bool w_abbrechen(void *ctx)
{
	(void)ctx;
	return w.abbrechen_nach >= 0 && w.geschrieben >= (uint32_t)w.abbrechen_nach;
}

static void w_fortschritt(void *ctx, int p) { (void)ctx; (void)p; }
static void w_warten(void *ctx, uint32_t ms) { (void)ctx; (void)ms; w.gewartet++; }

static const ota_io_t IO = {
	NULL, w_oeffnen, w_lesen, w_schliessen, w_schreiben, w_summe, w_summe_ende, w_abbrechen, w_fortschritt, w_warten,
};

/* Die "SHA-256" des Abbilds, wie Styr sie ankündigen würde. */
static void summe_hex(const uint8_t *d, uint32_t n, char aus[65])
{
	uint32_t s = 0;
	for (uint32_t i = 0; i < n; i++) s = s * 31u + d[i];
	uint8_t b[32] = {0};
	memcpy(b, &s, sizeof(s));
	for (int i = 0; i < 32; i++) snprintf(aus + 2 * i, 3, "%02x", b[i]);
}

static firmware_info_t welt(uint32_t groesse)
{
	memset(&w, 0, sizeof(w));
	zufall_t z;
	zufall_start(&z, groesse);
	for (uint32_t i = 0; i < groesse; i++) w.abbild[i] = (uint8_t)(zufall_gleich(&z) * 256);
	w.abbild[0] = 0xE9;
	w.groesse = groesse;
	w.range = true;
	w.abbrechen_nach = -1;
	firmware_info_t info;
	snprintf(info.fassung, sizeof(info.fassung), "1.0.1");
	info.groesse = groesse;
	summe_hex(w.abbild, groesse, info.sha256);
	static char etag[65];
	memcpy(etag, info.sha256, 65);
	w.etag = etag;
	return info;
}

static uint8_t puffer[4096];

static void laedt_ganz(void)
{
	firmware_info_t info = welt(30000);
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_GUT);
	PRUEFE_GLEICH(w.geschrieben, 30000);
	PRUEFE(memcmp(w.partition, w.abbild, 30000) == 0);
	PRUEFE_GLEICH(w.verbindungen, 1);
}

static void setzt_nach_abriss_fort(void)
{
	firmware_info_t info = welt(30000);
	w.abriss_nach[0] = 12345;
	w.abriss_nach[1] = 7000;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_GUT);
	PRUEFE_GLEICH(w.verbindungen, 3);
	PRUEFE(memcmp(w.partition, w.abbild, 30000) == 0);
	PRUEFE_GLEICH(w.gewartet, 2);
}

static void ohne_range_von_vorn_ueberlesen(void)
{
	firmware_info_t info = welt(30000);
	w.range = false;
	w.abriss_nach[0] = 10000;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_GUT);
	PRUEFE_GLEICH(w.geschrieben, 30000);
	PRUEFE(memcmp(w.partition, w.abbild, 30000) == 0);
}

static void gibt_nach_drei_abrissen_auf(void)
{
	firmware_info_t info = welt(30000);
	for (int i = 0; i < 4; i++) w.abriss_nach[i] = 1000;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_KEINE_VERBINDUNG);
	info = welt(30000);
	w.weg = true;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_KEINE_VERBINDUNG);
	PRUEFE_GLEICH(w.verbindungen, OTA_VERSUCHE + 1);
}

static void falsche_groesse(void)
{
	/* Der Server hat mehr als angekündigt. */
	firmware_info_t info = welt(30000);
	info.groesse = 29000;
	summe_hex(w.abbild, 29000, info.sha256);
	w.etag = NULL;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_FALSCHE_GROESSE);
	/* ... oder weniger: der Rest antwortet 416. */
	info = welt(30000);
	info.groesse = 31000;
	w.etag = NULL;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_FALSCHE_GROESSE);
}

static void falsche_pruefsumme(void)
{
	firmware_info_t info = welt(30000);
	w.abbild[20000] ^= 0x40; /* ein Bit unterwegs gekippt */
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_FALSCHE_SUMME);
}

static void zu_gross_fuer_die_partition(void)
{
	firmware_info_t info = welt(30000);
	PRUEFE_GLEICH(ota_holen(&IO, &info, 29999, puffer, sizeof(puffer)), OTA_ZU_GROSS);
	PRUEFE_GLEICH(w.verbindungen, 0);
	info.groesse = 0;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_ZU_GROSS);
}

static void anderes_abbild_unterwegs(void)
{
	/* Zwischen zwei Teilen hat jemand eine neue Fassung hochgeladen. */
	firmware_info_t info = welt(30000);
	w.abriss_nach[0] = 5000;
	static char anderes[65];
	memset(anderes, 'a', 64);
	anderes[64] = 0;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_GUT);
	info = welt(30000);
	w.etag = anderes;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_FALSCHE_ANTWORT);
	info = welt(30000);
	w.status_erzwingen = 404;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_FALSCHE_ANTWORT);
}

static void abbruch_wenn_jemand_wiegt(void)
{
	firmware_info_t info = welt(30000);
	w.abbrechen_nach = 8000;
	PRUEFE_GLEICH(ota_holen(&IO, &info, ABBILD_MAX, puffer, sizeof(puffer)), OTA_ABGEBROCHEN);
	PRUEFE(w.geschrieben < 30000);
}

/* --- Bestätigen ---------------------------------------------------------- */

static void probe_nach_dem_start(void)
{
	ota_probe_t p = {.offen = true, .start_ms = 100};
	PRUEFE_GLEICH(ota_probe(&p, 200), PROBE_WARTEN);
	p.anzeige = p.wandler = true;
	PRUEFE_GLEICH(ota_probe(&p, 100 + OTA_BESTAETIGEN_MS - 1), PROBE_WARTEN);
	PRUEFE_GLEICH(ota_probe(&p, 100 + OTA_BESTAETIGEN_MS), PROBE_ZURUECK);
	p.styr = true;
	PRUEFE_GLEICH(ota_probe(&p, 300), PROBE_BESTAETIGEN);
	p.offen = false;
	PRUEFE_GLEICH(ota_probe(&p, 100 + 2 * OTA_BESTAETIGEN_MS), PROBE_WARTEN);
}

int main(void)
{
	LAUF(nur_neuere_fassung);
	LAUF(nur_auf_wunsch_oder_nachts);
	LAUF(nie_beim_wiegen_oder_kochen);
	LAUF(akku_oder_usb);
	LAUF(gesperrt_fuer_24h);
	LAUF(datum_aus_dem_kopf);
	LAUF(ortszeit_mit_sommerzeit);
	LAUF(laedt_ganz);
	LAUF(setzt_nach_abriss_fort);
	LAUF(ohne_range_von_vorn_ueberlesen);
	LAUF(gibt_nach_drei_abrissen_auf);
	LAUF(falsche_groesse);
	LAUF(falsche_pruefsumme);
	LAUF(zu_gross_fuer_die_partition);
	LAUF(anderes_abbild_unterwegs);
	LAUF(abbruch_wenn_jemand_wiegt);
	LAUF(probe_nach_dem_start);
	return pruef_ende("test_ota");
}
