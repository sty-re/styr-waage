#include "ota.h"

#include <stdio.h>
#include <string.h>

/* --- Wann ------------------------------------------------------------- */

/* "1.0.2" in drei Zahlen. Styr nimmt nur diese Form an. */
static bool fassung_lesen(const char *s, unsigned long t[3])
{
	if (!s) return false;
	for (int i = 0; i < 3; i++) {
		if (*s < '0' || *s > '9') return false;
		unsigned long x = 0;
		int stellen = 0;
		while (*s >= '0' && *s <= '9' && stellen < 4) {
			x = x * 10 + (unsigned long)(*s++ - '0');
			stellen++;
		}
		t[i] = x;
		if (i < 2 && *s++ != '.') return false;
	}
	return *s == '\0';
}

bool ota_neuer(const char *angebot, const char *eigen)
{
	unsigned long a[3], e[3];
	if (!fassung_lesen(angebot, a) || !fassung_lesen(eigen, e)) return false;
	for (int i = 0; i < 3; i++)
		if (a[i] != e[i]) return a[i] > e[i];
	return false;
}

ota_urteil_t ota_entscheiden(const ota_lage_t *l, ota_grund_t *grund)
{
	*grund = OTA_GRUND_KEINER;
	if (!ota_neuer(l->angebot, l->eigen)) return OTA_NICHTS;
	if (l->gesperrt && l->gesperrt[0] && strcmp(l->gesperrt, l->angebot) == 0 &&
	    (uint32_t)(l->jetzt_ms - l->gesperrt_ms) < OTA_SPERRE_MS)
		return OTA_NICHTS;
	/* Nachts nur, wenn seit einer Minute niemand an der Waage war. */
	bool will = l->gewuenscht || (l->nacht && l->unberuehrt);
	if (!will) return OTA_ANBIETEN;
	if (!l->verbunden) *grund = OTA_GRUND_STYR;
	else if (!l->usb && l->akku < OTA_AKKU_MIN) *grund = OTA_GRUND_AKKU;
	else if (l->kocht) *grund = OTA_GRUND_KOCHT;
	else if (!l->platte_leer) *grund = OTA_GRUND_PLATTE;
	return *grund == OTA_GRUND_KEINER ? OTA_LADEN : OTA_WARTEN;
}

/* --- Uhr ---------------------------------------------------------------- */

/* Tage seit 1970-01-01 für ein Datum im gregorianischen Kalender. */
static int64_t tage_seit_1970(int64_t j, int m, int t)
{
	j -= m <= 2;
	int64_t era = (j >= 0 ? j : j - 399) / 400;
	int64_t jde = j - era * 400;
	int64_t jt = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + t - 1;
	int64_t ed = jde * 365 + jde / 4 - jde / 100 + jt;
	return era * 146097 + ed - 719468;
}

bool http_datum_lesen(const char *text, int64_t *sekunden)
{
	static const char *MONATE = "JanFebMarAprMayJunJulAugSepOctNovDec";
	char wt[4], mon[4], zone[4];
	int t, j, h, mi, s;
	if (!text || sscanf(text, "%3s, %d %3s %d %d:%d:%d %3s", wt, &t, mon, &j, &h, &mi, &s, zone) != 8) return false;
	const char *p = strstr(MONATE, mon);
	if (!p || (p - MONATE) % 3 != 0 || strcmp(zone, "GMT") != 0) return false;
	int m = (int)(p - MONATE) / 3 + 1;
	if (t < 1 || t > 31 || j < 2000 || j > 2200 || h > 23 || mi > 59 || s > 60 || h < 0 || mi < 0 || s < 0) return false;
	*sekunden = tage_seit_1970(j, m, t) * 86400 + h * 3600 + mi * 60 + s;
	return true;
}

/* Letzter Sonntag eines Monats, 1 Uhr UTC: dort wechselt die EU die Zeit. */
static int64_t umstellung(int64_t jahr, int monat)
{
	int64_t letzter = tage_seit_1970(jahr, monat, 31);
	int64_t wochentag = ((letzter % 7) + 7 + 4) % 7; /* 1970-01-01 war ein Donnerstag, 0 = Sonntag */
	return (letzter - wochentag) * 86400 + 3600;
}

int ortszeit_stunde(int64_t s)
{
	int64_t tage = s >= 0 ? s / 86400 : (s - 86399) / 86400;
	/* Jahr aus den Tagen, über den Kalender zurück. */
	int64_t z = tage + 719468;
	int64_t era = (z >= 0 ? z : z - 146096) / 146097;
	int64_t doe = z - era * 146097;
	int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
	int64_t jahr = yoe + era * 400;
	int64_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
	if (doy >= 306) jahr++; /* Jan, Feb gehören zum nächsten Jahr */
	bool sommer = s >= umstellung(jahr, 3) && s < umstellung(jahr, 10);
	int64_t lokal = s + (sommer ? 7200 : 3600);
	int64_t sek_tag = ((lokal % 86400) + 86400) % 86400;
	return (int)(sek_tag / 3600);
}

bool ota_nacht(int stunde)
{
	return stunde >= OTA_NACHT_VON && stunde < OTA_NACHT_BIS;
}

/* --- Download -------------------------------------------------------- */

const char *ota_ergebnis_text(ota_ergebnis_t e)
{
	switch (e) {
	case OTA_GUT: return "gut";
	case OTA_ABGEBROCHEN: return "abgebrochen";
	case OTA_KEINE_VERBINDUNG: return "keine Verbindung";
	case OTA_ZU_GROSS: return "zu gross";
	case OTA_FALSCHE_GROESSE: return "falsche Groesse";
	case OTA_FALSCHE_SUMME: return "falsche Pruefsumme";
	case OTA_FALSCHE_ANTWORT: return "falsche Antwort";
	case OTA_SCHREIBFEHLER: return "Schreibfehler";
	}
	return "?";
}

static bool hex_gleich(const uint8_t summe[32], const char *hex)
{
	static const char HEX[] = "0123456789abcdef";
	if (strlen(hex) != 64) return false;
	for (int i = 0; i < 32; i++) {
		char a = hex[2 * i], b = hex[2 * i + 1];
		if (a >= 'A' && a <= 'F') a = (char)(a - 'A' + 'a');
		if (b >= 'A' && b <= 'F') b = (char)(b - 'A' + 'a');
		if (a != HEX[summe[i] >> 4] || b != HEX[summe[i] & 15]) return false;
	}
	return true;
}

ota_ergebnis_t ota_holen(const ota_io_t *io, const firmware_info_t *info, uint32_t partition_groesse,
                         uint8_t *puffer, size_t puffer_groesse)
{
	const uint32_t groesse = info->groesse;
	if (groesse == 0 || groesse > partition_groesse) return OTA_ZU_GROSS;
	if (strlen(info->sha256) != 64) return OTA_FALSCHE_ANTWORT;

	uint32_t geschrieben = 0;
	int abrisse = 0, zuletzt = -1;
	for (;;) {
		if (io->abbrechen(io->ctx)) return OTA_ABGEBROCHEN;
		int64_t bereich_ab = -1;
		char etag[80] = "";
		int status = io->oeffnen(io->ctx, geschrieben, &bereich_ab, etag, sizeof(etag));
		uint32_t ueberlesen = 0;
		if (status == 0) {
			io->schliessen(io->ctx);
			if (++abrisse > OTA_VERSUCHE) return OTA_KEINE_VERBINDUNG;
			io->warten(io->ctx, OTA_PAUSE_MS);
			continue;
		}
		if (status == 416) {
			/* Der Server hat weniger, als er angekündigt hat. */
			io->schliessen(io->ctx);
			return OTA_FALSCHE_GROESSE;
		}
		/* Ein anderes Abbild als angekündigt: nicht mischen. */
		bool etag_falsch = etag[0] && !(strlen(etag) == 64 && strncmp(etag, info->sha256, 64) == 0);
		if (etag_falsch || (status != 200 && status != 206) ||
		    (status == 206 && bereich_ab != (int64_t)geschrieben)) {
			io->schliessen(io->ctx);
			return OTA_FALSCHE_ANTWORT;
		}
		if (status == 200) ueberlesen = geschrieben; /* ohne Range: von vorn, den Anfang überlesen */

		for (;;) {
			if (io->abbrechen(io->ctx)) {
				io->schliessen(io->ctx);
				return OTA_ABGEBROCHEN;
			}
			int n = io->lesen(io->ctx, puffer, puffer_groesse);
			if (n <= 0) break; /* Ende oder Abriss, beides geht unten weiter */
			const uint8_t *d = puffer;
			size_t r = (size_t)n;
			if (ueberlesen > 0) {
				size_t weg = r < ueberlesen ? r : ueberlesen;
				ueberlesen -= (uint32_t)weg;
				d += weg;
				r -= weg;
			}
			if (r == 0) continue;
			if ((uint64_t)geschrieben + r > groesse) {
				io->schliessen(io->ctx);
				return OTA_FALSCHE_GROESSE;
			}
			if (!io->schreiben(io->ctx, d, r)) {
				io->schliessen(io->ctx);
				return OTA_SCHREIBFEHLER;
			}
			io->summe(io->ctx, d, r);
			geschrieben += (uint32_t)r;
			int p = (int)((uint64_t)geschrieben * 100 / groesse);
			if (p != zuletzt) io->fortschritt(io->ctx, zuletzt = p);
		}
		io->schliessen(io->ctx);
		if (geschrieben == groesse) break; /* mehr Bytes hätte die Schleife oben abgelehnt */
		/* Abriss oder zu früh zu Ende: ab dem letzten Byte weiter. Hat der
		 * Server wirklich weniger, antwortet er darauf mit 416. */
		if (++abrisse > OTA_VERSUCHE) return OTA_KEINE_VERBINDUNG;
		io->warten(io->ctx, OTA_PAUSE_MS);
	}

	uint8_t summe[32];
	io->summe_ende(io->ctx, summe);
	return hex_gleich(summe, info->sha256) ? OTA_GUT : OTA_FALSCHE_SUMME;
}

/* --- Bestätigen ----------------------------------------------------------- */

probe_urteil_t ota_probe(const ota_probe_t *p, uint32_t jetzt_ms)
{
	if (!p->offen) return PROBE_WARTEN;
	if (p->anzeige && p->wandler && p->styr) return PROBE_BESTAETIGEN;
	if ((uint32_t)(jetzt_ms - p->start_ms) >= OTA_BESTAETIGEN_MS) return PROBE_ZURUECK;
	return PROBE_WARTEN;
}
