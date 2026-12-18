#include "vertrauen.h"

einrichten_urteil_t vertrauen_einrichten(pruefung_t p, const char **grund)
{
	*grund = "";
	switch (p) {
	case PRUEFUNG_OEFFENTLICH: return EINRICHTEN_KOPPELN;
	case PRUEFUNG_EIGENE_CA: return EINRICHTEN_FRAGEN;
	case PRUEFUNG_OHNE_CA: *grund = "Zertifikat nicht pr\xC3\xBC" "fbar"; return EINRICHTEN_FEHLER;
	case PRUEFUNG_KEINE_VERBINDUNG:
	default: *grund = "Styr antwortet nicht"; return EINRICHTEN_FEHLER;
	}
}

zertifikat_lage_t vertrauen_abgelehnt(bool ca_gespeichert)
{
	return ca_gespeichert ? ZERTIFIKAT_GEAENDERT : ZERTIFIKAT_UNGUELTIG;
}

const char *zertifikat_titel(zertifikat_lage_t l)
{
	return l == ZERTIFIKAT_GEAENDERT ? "Zertifikat ge\xC3\xA4" "ndert" : "Zertifikat ung\xC3\xBC" "ltig";
}

const char *zertifikat_grund(zertifikat_lage_t l)
{
	return l == ZERTIFIKAT_GEAENDERT ? "Styr zeigt eine andere CA" : "Styr l\xC3\xA4sst sich nicht pr\xC3\xBC" "fen";
}

void abdruck_text(const uint8_t abdruck[ABDRUCK_LAENGE], char *aus, size_t groesse)
{
	static const char HEX[] = "0123456789ABCDEF";
	size_t n = 0;
	if (groesse == 0) return;
	/* Je Gruppe ein Trenner und vier Zeichen, dahinter das Ende. */
	for (int i = 0; i < ABDRUCK_LAENGE && n + 6 <= groesse; i += 2) {
		if (i > 0) aus[n++] = (i % 8 == 0) ? '\n' : ' ';
		aus[n++] = HEX[abdruck[i] >> 4];
		aus[n++] = HEX[abdruck[i] & 15];
		aus[n++] = HEX[abdruck[i + 1] >> 4];
		aus[n++] = HEX[abdruck[i + 1] & 15];
	}
	aus[n] = '\0';
}
