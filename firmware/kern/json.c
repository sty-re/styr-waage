#include "json.h"

#include <stdio.h>
#include <string.h>

#define TIEFE_MAX 16

typedef struct {
	json_t *j;
	size_t pos;
	int tiefe;
} leser_t;

static void leer(leser_t *l)
{
	while (l->pos < l->j->laenge) {
		char c = l->j->text[l->pos];
		if (c != ' ' && c != '\t' && c != '\n' && c != '\r') break;
		l->pos++;
	}
}

static int neue_marke(leser_t *l, json_art_t art, size_t anfang)
{
	if (l->j->anzahl >= JSON_MARKEN_MAX) return -1;
	int i = l->j->anzahl++;
	json_marke_t *m = &l->j->marken[i];
	m->art = art;
	m->anfang = (uint32_t)anfang;
	m->ende = (uint32_t)anfang;
	m->kinder = 0;
	m->danach = 0;
	return i;
}

static bool ist_hex(char c)
{
	return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

static bool text_lesen(leser_t *l, int *index)
{
	const char *t = l->j->text;
	size_t n = l->j->laenge;
	if (l->pos >= n || t[l->pos] != '"') return false;
	int i = neue_marke(l, JSON_TEXT, l->pos + 1);
	if (i < 0) return false;
	l->pos++;
	while (l->pos < n) {
		unsigned char c = (unsigned char)t[l->pos];
		if (c == '"') {
			l->j->marken[i].ende = (uint32_t)l->pos;
			l->pos++;
			l->j->marken[i].danach = (uint16_t)l->j->anzahl;
			if (index) *index = i;
			return true;
		}
		if (c < 0x20) return false;
		if (c == '\\') {
			if (l->pos + 1 >= n) return false;
			char e = t[l->pos + 1];
			if (e == 'u') {
				if (l->pos + 5 >= n) return false;
				for (int k = 2; k < 6; k++)
					if (!ist_hex(t[l->pos + k])) return false;
				l->pos += 6;
				continue;
			}
			if (!strchr("\"\\/bfnrt", e)) return false;
			l->pos += 2;
			continue;
		}
		l->pos++;
	}
	return false;
}

static bool zahl_lesen(leser_t *l)
{
	const char *t = l->j->text;
	size_t n = l->j->laenge;
	size_t a = l->pos;
	if (l->pos < n && t[l->pos] == '-') l->pos++;
	size_t ziffern = 0;
	while (l->pos < n && t[l->pos] >= '0' && t[l->pos] <= '9') l->pos++, ziffern++;
	if (ziffern == 0) return false;
	if (l->pos < n && t[l->pos] == '.') {
		l->pos++;
		ziffern = 0;
		while (l->pos < n && t[l->pos] >= '0' && t[l->pos] <= '9') l->pos++, ziffern++;
		if (ziffern == 0) return false;
	}
	if (l->pos < n && (t[l->pos] == 'e' || t[l->pos] == 'E')) {
		l->pos++;
		if (l->pos < n && (t[l->pos] == '+' || t[l->pos] == '-')) l->pos++;
		ziffern = 0;
		while (l->pos < n && t[l->pos] >= '0' && t[l->pos] <= '9') l->pos++, ziffern++;
		if (ziffern == 0) return false;
	}
	int i = neue_marke(l, JSON_ZAHL, a);
	if (i < 0) return false;
	l->j->marken[i].ende = (uint32_t)l->pos;
	l->j->marken[i].danach = (uint16_t)l->j->anzahl;
	return true;
}

static bool wort_lesen(leser_t *l, const char *wort, json_art_t art)
{
	size_t k = strlen(wort);
	if (l->pos + k > l->j->laenge || memcmp(l->j->text + l->pos, wort, k) != 0) return false;
	int i = neue_marke(l, art, l->pos);
	if (i < 0) return false;
	l->pos += k;
	l->j->marken[i].ende = (uint32_t)l->pos;
	l->j->marken[i].danach = (uint16_t)l->j->anzahl;
	return true;
}

static bool wert_lesen(leser_t *l);

static bool sammlung_lesen(leser_t *l, bool objekt)
{
	if (++l->tiefe > TIEFE_MAX) return false;
	int i = neue_marke(l, objekt ? JSON_OBJEKT : JSON_LISTE, l->pos);
	if (i < 0) return false;
	char zu = objekt ? '}' : ']';
	l->pos++;
	leer(l);
	if (l->pos < l->j->laenge && l->j->text[l->pos] == zu) {
		l->pos++;
	} else {
		for (;;) {
			leer(l);
			if (objekt) {
				if (!text_lesen(l, NULL)) return false;
				leer(l);
				if (l->pos >= l->j->laenge || l->j->text[l->pos] != ':') return false;
				l->pos++;
			}
			if (!wert_lesen(l)) return false;
			l->j->marken[i].kinder++;
			leer(l);
			if (l->pos >= l->j->laenge) return false;
			char c = l->j->text[l->pos++];
			if (c == ',') continue;
			if (c == zu) break;
			return false;
		}
	}
	l->j->marken[i].ende = (uint32_t)l->pos;
	l->j->marken[i].danach = (uint16_t)l->j->anzahl;
	l->tiefe--;
	return true;
}

static bool wert_lesen(leser_t *l)
{
	leer(l);
	if (l->pos >= l->j->laenge) return false;
	char c = l->j->text[l->pos];
	switch (c) {
	case '{': return sammlung_lesen(l, true);
	case '[': return sammlung_lesen(l, false);
	case '"': return text_lesen(l, NULL);
	case 't': return wort_lesen(l, "true", JSON_WAHR);
	case 'f': return wort_lesen(l, "false", JSON_FALSCH);
	case 'n': return wort_lesen(l, "null", JSON_NULL);
	default: return zahl_lesen(l);
	}
}

json_t *json_unter_sperre(void)
{
	static json_t arbeit;
	return &arbeit;
}

int json_lesen(json_t *j, const char *text, size_t laenge)
{
	j->text = text;
	j->laenge = laenge;
	j->anzahl = 0;
	leser_t l = {.j = j, .pos = 0, .tiefe = 0};
	if (!wert_lesen(&l)) return -1;
	leer(&l);
	if (l.pos != laenge) return -2;
	return 0;
}

static bool schluessel_gleich(const json_t *j, int i, const char *s)
{
	const json_marke_t *m = &j->marken[i];
	size_t k = strlen(s);
	return m->ende - m->anfang == k && memcmp(j->text + m->anfang, s, k) == 0;
}

int json_feld(const json_t *j, int objekt, const char *schluessel)
{
	if (!json_ist(j, objekt, JSON_OBJEKT)) return -1;
	int i = objekt + 1;
	for (int k = 0; k < j->marken[objekt].kinder; k++) {
		int wert = i + 1;
		if (schluessel_gleich(j, i, schluessel)) return wert;
		i = j->marken[wert].danach;
	}
	return -1;
}

int json_element(const json_t *j, int liste, int n)
{
	if (!json_ist(j, liste, JSON_LISTE) || n < 0 || n >= j->marken[liste].kinder) return -1;
	int i = liste + 1;
	for (int k = 0; k < n; k++) i = j->marken[i].danach;
	return i;
}

static int hex_wert(char c)
{
	if (c >= '0' && c <= '9') return c - '0';
	if (c >= 'a' && c <= 'f') return c - 'a' + 10;
	return c - 'A' + 10;
}

static uint32_t hex4(const char *p)
{
	return (uint32_t)(hex_wert(p[0]) << 12 | hex_wert(p[1]) << 8 | hex_wert(p[2]) << 4 | hex_wert(p[3]));
}

/* Schreibt ein Zeichen als UTF-8, wenn es ganz passt. */
static bool utf8_setzen(char *aus, size_t groesse, size_t *n, uint32_t cp)
{
	char b[4];
	size_t k;
	if (cp < 0x80) {
		b[0] = (char)cp;
		k = 1;
	} else if (cp < 0x800) {
		b[0] = (char)(0xC0 | (cp >> 6));
		b[1] = (char)(0x80 | (cp & 0x3F));
		k = 2;
	} else if (cp < 0x10000) {
		b[0] = (char)(0xE0 | (cp >> 12));
		b[1] = (char)(0x80 | ((cp >> 6) & 0x3F));
		b[2] = (char)(0x80 | (cp & 0x3F));
		k = 3;
	} else {
		b[0] = (char)(0xF0 | (cp >> 18));
		b[1] = (char)(0x80 | ((cp >> 12) & 0x3F));
		b[2] = (char)(0x80 | ((cp >> 6) & 0x3F));
		b[3] = (char)(0x80 | (cp & 0x3F));
		k = 4;
	}
	if (*n + k >= groesse) return false;
	memcpy(aus + *n, b, k);
	*n += k;
	return true;
}

bool json_text(const json_t *j, int i, char *aus, size_t groesse)
{
	if (!json_ist(j, i, JSON_TEXT) || groesse == 0) return false;
	const char *t = j->text;
	size_t p = j->marken[i].anfang, ende = j->marken[i].ende, n = 0;
	while (p < ende) {
		unsigned char c = (unsigned char)t[p];
		if (c != '\\') {
			/* Rohes UTF-8: das ganze Zeichen oder keins. */
			size_t k = c < 0x80 ? 1 : (c >> 5) == 6 ? 2 : (c >> 4) == 14 ? 3 : (c >> 3) == 30 ? 4 : 1;
			/* Bricht es ab, zählen nur seine echten Folgebytes: Dahinter kann
			 * schon ein Rückstrich stehen. */
			size_t da = 1;
			while (da < k && p + da < ende && ((unsigned char)t[p + da] & 0xC0) == 0x80) da++;
			k = da;
			if (n + k >= groesse) break;
			memcpy(aus + n, t + p, k);
			n += k;
			p += k;
			continue;
		}
		char e = t[p + 1];
		uint32_t cp;
		p += 2;
		switch (e) {
		case 'b': cp = '\b'; break;
		case 'f': cp = '\f'; break;
		case 'n': cp = '\n'; break;
		case 'r': cp = '\r'; break;
		case 't': cp = '\t'; break;
		case 'u':
			cp = hex4(t + p);
			p += 4;
			if (cp >= 0xD800 && cp <= 0xDBFF && p + 6 <= ende && t[p] == '\\' && t[p + 1] == 'u') {
				uint32_t lo = hex4(t + p + 2);
				if (lo >= 0xDC00 && lo <= 0xDFFF) {
					cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
					p += 6;
				}
			}
			if (cp >= 0xD800 && cp <= 0xDFFF) cp = 0xFFFD;
			break;
		default: cp = (unsigned char)e; break;
		}
		if (!utf8_setzen(aus, groesse, &n, cp)) break;
	}
	aus[n] = '\0';
	return true;
}

bool json_zahl(const json_t *j, int i, double *aus)
{
	if (!json_ist(j, i, JSON_ZAHL)) return false;
	const char *p = j->text + j->marken[i].anfang;
	const char *ende = j->text + j->marken[i].ende;
	double v = 0.0, teil = 0.1;
	bool neg = false;
	if (p < ende && *p == '-') neg = true, p++;
	while (p < ende && *p >= '0' && *p <= '9') v = v * 10.0 + (*p++ - '0');
	if (p < ende && *p == '.') {
		p++;
		while (p < ende && *p >= '0' && *p <= '9') v += (*p++ - '0') * teil, teil *= 0.1;
	}
	if (p < ende && (*p == 'e' || *p == 'E')) {
		p++;
		bool eneg = false;
		int ex = 0;
		if (*p == '+' || *p == '-') eneg = *p++ == '-';
		while (p < ende && *p >= '0' && *p <= '9' && ex < 400) ex = ex * 10 + (*p++ - '0');
		while (ex-- > 0) v = eneg ? v / 10.0 : v * 10.0;
	}
	*aus = neg ? -v : v;
	return true;
}

bool json_bool(const json_t *j, int i, bool *aus)
{
	if (json_ist(j, i, JSON_WAHR)) return *aus = true, true;
	if (json_ist(j, i, JSON_FALSCH)) return *aus = false, true;
	return false;
}

bool json_feld_text(const json_t *j, int objekt, const char *schluessel, char *aus, size_t groesse)
{
	int i = json_feld(j, objekt, schluessel);
	if (!json_text(j, i, aus, groesse)) {
		if (groesse) aus[0] = '\0';
		return false;
	}
	return true;
}

double json_feld_zahl(const json_t *j, int objekt, const char *schluessel, double vorgabe)
{
	double v;
	return json_zahl(j, json_feld(j, objekt, schluessel), &v) ? v : vorgabe;
}

bool json_feld_bool(const json_t *j, int objekt, const char *schluessel, bool vorgabe)
{
	bool v;
	return json_bool(j, json_feld(j, objekt, schluessel), &v) ? v : vorgabe;
}

/* --- Schreiber ----------------------------------------------------- */

static void roh(json_schreiber_t *s, const char *t, size_t k)
{
	if (s->voll || s->laenge + k >= s->groesse) {
		s->voll = true;
		return;
	}
	memcpy(s->puffer + s->laenge, t, k);
	s->laenge += k;
	s->puffer[s->laenge] = '\0';
}

static void roh_text(json_schreiber_t *s, const char *t) { roh(s, t, strlen(t)); }

static void text_escaped(json_schreiber_t *s, const char *t)
{
	roh(s, "\"", 1);
	for (; *t; t++) {
		unsigned char c = (unsigned char)*t;
		if (c == '"') roh(s, "\\\"", 2);
		else if (c == '\\') roh(s, "\\\\", 2);
		else if (c == '\n') roh(s, "\\n", 2);
		else if (c < 0x20) {
			char b[8];
			snprintf(b, sizeof(b), "\\u%04x", c);
			roh_text(s, b);
		} else roh(s, (const char *)&c, 1);
	}
	roh(s, "\"", 1);
}

static void schluessel(json_schreiber_t *s, const char *k)
{
	if (!s->erstes) roh(s, ",", 1);
	s->erstes = false;
	text_escaped(s, k);
	roh(s, ":", 1);
}

void json_schreiben_start(json_schreiber_t *s, char *puffer, size_t groesse)
{
	s->puffer = puffer;
	s->groesse = groesse;
	s->laenge = 0;
	s->voll = groesse == 0;
	s->erstes = true;
	if (groesse) puffer[0] = '\0';
}

void json_objekt_auf(json_schreiber_t *s)
{
	roh(s, "{", 1);
	s->erstes = true;
}

void json_objekt_zu(json_schreiber_t *s)
{
	roh(s, "}", 1);
	s->erstes = false;
}

void json_feld_text_schreiben(json_schreiber_t *s, const char *k, const char *wert)
{
	schluessel(s, k);
	text_escaped(s, wert);
}

void json_feld_ganz_schreiben(json_schreiber_t *s, const char *k, int64_t wert)
{
	char b[24];
	snprintf(b, sizeof(b), "%lld", (long long)wert);
	schluessel(s, k);
	roh_text(s, b);
}

void json_feld_bool_schreiben(json_schreiber_t *s, const char *k, bool wert)
{
	schluessel(s, k);
	roh_text(s, wert ? "true" : "false");
}

void json_feld_null_schreiben(json_schreiber_t *s, const char *k)
{
	schluessel(s, k);
	roh_text(s, "null");
}

void json_feld_tausendstel_schreiben(json_schreiber_t *s, const char *k, int64_t t)
{
	char b[32];
	int n = snprintf(b, sizeof(b), "%lld.%03d", (long long)(t / 1000), (int)(t % 1000));
	while (n > 0 && b[n - 1] == '0') n--;
	if (n > 0 && b[n - 1] == '.') n--;
	b[n] = '\0';
	schluessel(s, k);
	roh_text(s, b);
}

size_t json_schreiben_ende(json_schreiber_t *s)
{
	return s->voll ? 0 : s->laenge;
}

size_t utf8_kuerzen(const char *s, size_t laenge, size_t max)
{
	if (laenge <= max) return laenge;
	size_t n = max;
	while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
	return n;
}
