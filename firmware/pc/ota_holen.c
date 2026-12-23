/*
 * Der Download einer neuen Fassung auf dem PC, mit demselben ota_holen()
 * wie auf der Waage (kern/ota.c). Statt esp_http_client ein kleiner
 * HTTP-Client über Sockets, statt esp_ota eine Datei, statt PSA eine
 * eigene SHA-256. Für firmware/werkzeuge/ota-pruefen.py.
 *
 *   ota_holen <basis> <platine> <fassung> <partition-bytes> <datei> [abbrechen-nach-bytes]
 *
 * basis ist http://host:port[/pfad], ohne https. Den Schlüssel nimmt es aus
 * STYR_SCHLUESSEL, sonst einen Platzhalter für den Testserver; so läuft es
 * auch gegen einen echten Styr (app/werkzeuge/waage-spielen.mjs). Ausgabe: eine Zeile mit
 * dem Ergebnis, Rückgabe 0 bei "gut", sonst die Nummer aus ota_ergebnis_t
 * (10, wenn schon die Auskunft scheitert).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET sock_t;
#define SOCK_UNGUELTIG INVALID_SOCKET
#define sock_zu closesocket
#else
#include <netdb.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int sock_t;
#define SOCK_UNGUELTIG (-1)
#define sock_zu close
#endif

#include "ota.h"
#include "protokoll.h"

/* --- SHA-256 (FIPS 180-4) ------------------------------------------------ */

typedef struct {
	uint32_t h[8];
	uint64_t laenge;
	uint8_t block[64];
	size_t n;
} sha_t;

static const uint32_t K[64] = {
	0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
	0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
	0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
	0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
	0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
	0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
	0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
	0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

#define ROT(x, n) (((x) >> (n)) | ((x) << (32 - (n))))

static void sha_block(sha_t *s, const uint8_t *b)
{
	uint32_t w[64];
	for (int i = 0; i < 16; i++)
		w[i] = (uint32_t)b[4 * i] << 24 | (uint32_t)b[4 * i + 1] << 16 | (uint32_t)b[4 * i + 2] << 8 | b[4 * i + 3];
	for (int i = 16; i < 64; i++) {
		uint32_t s0 = ROT(w[i - 15], 7) ^ ROT(w[i - 15], 18) ^ (w[i - 15] >> 3);
		uint32_t s1 = ROT(w[i - 2], 17) ^ ROT(w[i - 2], 19) ^ (w[i - 2] >> 10);
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}
	uint32_t a = s->h[0], b2 = s->h[1], c = s->h[2], d = s->h[3], e = s->h[4], f = s->h[5], g = s->h[6], h = s->h[7];
	for (int i = 0; i < 64; i++) {
		uint32_t t1 = h + (ROT(e, 6) ^ ROT(e, 11) ^ ROT(e, 25)) + ((e & f) ^ (~e & g)) + K[i] + w[i];
		uint32_t t2 = (ROT(a, 2) ^ ROT(a, 13) ^ ROT(a, 22)) + ((a & b2) ^ (a & c) ^ (b2 & c));
		h = g;
		g = f;
		f = e;
		e = d + t1;
		d = c;
		c = b2;
		b2 = a;
		a = t1 + t2;
	}
	s->h[0] += a;
	s->h[1] += b2;
	s->h[2] += c;
	s->h[3] += d;
	s->h[4] += e;
	s->h[5] += f;
	s->h[6] += g;
	s->h[7] += h;
}

static void sha_start(sha_t *s)
{
	static const uint32_t H0[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a,
	                               0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
	memcpy(s->h, H0, sizeof(H0));
	s->laenge = 0;
	s->n = 0;
}

static void sha_dazu(sha_t *s, const uint8_t *d, size_t n)
{
	s->laenge += n;
	while (n--) {
		s->block[s->n++] = *d++;
		if (s->n == 64) {
			sha_block(s, s->block);
			s->n = 0;
		}
	}
}

static void sha_ende(sha_t *s, uint8_t aus[32])
{
	uint64_t bits = s->laenge * 8;
	uint8_t eins = 0x80, null = 0;
	sha_dazu(s, &eins, 1);
	while (s->n != 56) sha_dazu(s, &null, 1);
	for (int i = 7; i >= 0; i--) {
		uint8_t b = (uint8_t)(bits >> (8 * i));
		sha_dazu(s, &b, 1);
	}
	for (int i = 0; i < 8; i++) {
		aus[4 * i] = (uint8_t)(s->h[i] >> 24);
		aus[4 * i + 1] = (uint8_t)(s->h[i] >> 16);
		aus[4 * i + 2] = (uint8_t)(s->h[i] >> 8);
		aus[4 * i + 3] = (uint8_t)s->h[i];
	}
}

/* --- HTTP über Sockets --------------------------------------------------- */

typedef struct {
	char host[128];
	char port[8];
	char pfad[256];      /* ohne / am Ende */
} basis_t;

typedef struct {
	basis_t basis;
	char platine[24];
	char fassung[24];
	char auth[96];
	sock_t s;
	uint8_t rest[8192];  /* nach den Köpfen schon gelesener Körper */
	size_t rest_n, rest_pos;
	long long noch;      /* Bytes des Körpers, die noch kommen müssen */
	FILE *datei;
	uint32_t partition;
	sha_t sha;
	long long abbrechen_nach;
	uint32_t geschrieben;
} pc_t;

static bool basis_lesen(const char *url, basis_t *b)
{
	if (strncmp(url, "http://", 7) != 0) return false;
	const char *h = url + 7, *p = strchr(h, '/');
	char hostport[160];
	size_t n = p ? (size_t)(p - h) : strlen(h);
	if (n >= sizeof(hostport)) return false;
	memcpy(hostport, h, n);
	hostport[n] = 0;
	char *dp = strchr(hostport, ':');
	snprintf(b->port, sizeof(b->port), "%s", dp ? dp + 1 : "80");
	if (dp) *dp = 0;
	snprintf(b->host, sizeof(b->host), "%.*s", (int)sizeof(b->host) - 1, hostport);
	snprintf(b->pfad, sizeof(b->pfad), "%s", p ? p : "");
	size_t l = strlen(b->pfad);
	if (l && b->pfad[l - 1] == '/') b->pfad[l - 1] = 0;
	return true;
}

static sock_t verbinden(const basis_t *b)
{
	struct addrinfo hint = {0}, *r = NULL;
	hint.ai_family = AF_UNSPEC;
	hint.ai_socktype = SOCK_STREAM;
	if (getaddrinfo(b->host, b->port, &hint, &r) != 0) return SOCK_UNGUELTIG;
	sock_t s = SOCK_UNGUELTIG;
	for (struct addrinfo *a = r; a; a = a->ai_next) {
		s = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
		if (s == SOCK_UNGUELTIG) continue;
		if (connect(s, a->ai_addr, (int)a->ai_addrlen) == 0) break;
		sock_zu(s);
		s = SOCK_UNGUELTIG;
	}
	freeaddrinfo(r);
	return s;
}

static int kopf_gleich(const char *a, const char *b, size_t n)
{
	for (size_t i = 0; i < n; i++) {
		char x = a[i], y = b[i];
		if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
		if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
		if (x != y) return x < y ? -1 : 1;
		if (!x) return 0;
	}
	return 0;
}

/* GET; liest die Köpfe. Status, 0 ohne Antwort. */
static int get(pc_t *pc, const char *pfad, uint32_t ab, int64_t *bereich_ab, char *etag, size_t etag_n)
{
	pc->s = verbinden(&pc->basis);
	if (pc->s == SOCK_UNGUELTIG) return 0;
	char anfrage[600], range[48] = "";
	if (ab > 0) snprintf(range, sizeof(range), "Range: bytes=%lu-\r\n", (unsigned long)ab);
	int n = snprintf(anfrage, sizeof(anfrage),
	                 "GET %s%s HTTP/1.1\r\nHost: %s\r\nAuthorization: Bearer %s\r\n%sConnection: close\r\n\r\n",
	                 pc->basis.pfad, pfad, pc->basis.host, pc->auth, range);
	if (send(pc->s, anfrage, n, 0) != n) return 0;
	/* Köpfe bis zur Leerzeile. */
	char kopf[4096];
	size_t k = 0;
	char *ende = NULL;
	while (!ende) {
		if (k == sizeof(kopf) - 1) return 0;
		int r = recv(pc->s, kopf + k, (int)(sizeof(kopf) - 1 - k), 0);
		if (r <= 0) return 0;
		k += (size_t)r;
		kopf[k] = 0;
		ende = strstr(kopf, "\r\n\r\n");
	}
	size_t kopf_n = (size_t)(ende - kopf) + 4;
	pc->rest_n = k - kopf_n;
	pc->rest_pos = 0;
	memcpy(pc->rest, kopf + kopf_n, pc->rest_n);
	*ende = 0;
	int status = 0;
	if (sscanf(kopf, "HTTP/1.%*d %d", &status) != 1) return 0;
	pc->noch = -1;
	if (bereich_ab) *bereich_ab = -1;
	if (etag && etag_n) etag[0] = 0;
	for (char *z = strstr(kopf, "\r\n"); z; z = strstr(z, "\r\n")) {
		z += 2;
		if (kopf_gleich(z, "content-length:", 15) == 0) pc->noch = atoll(z + 15);
		else if (bereich_ab && kopf_gleich(z, "content-range:", 14) == 0) {
			unsigned long long v;
			if (sscanf(z + 14, " bytes %llu-", &v) == 1) *bereich_ab = (int64_t)v;
		} else if (etag && kopf_gleich(z, "etag:", 5) == 0) {
			const char *v = z + 5;
			while (*v == ' ') v++;
			if (strncmp(v, "W/", 2) == 0) v += 2;
			if (*v == '"') v++;
			size_t i = 0;
			while (v[i] && v[i] != '"' && v[i] != '\r' && i + 1 < etag_n) {
				etag[i] = v[i];
				i++;
			}
			etag[i] = 0;
		}
	}
	return status;
}

static int koerper_lesen(pc_t *pc, uint8_t *p, size_t n)
{
	if (pc->noch == 0) return 0;
	if (pc->noch > 0 && (long long)n > pc->noch) n = (size_t)pc->noch;
	int r;
	if (pc->rest_pos < pc->rest_n) {
		r = (int)(pc->rest_n - pc->rest_pos < n ? pc->rest_n - pc->rest_pos : n);
		memcpy(p, pc->rest + pc->rest_pos, (size_t)r);
		pc->rest_pos += (size_t)r;
	} else {
		r = recv(pc->s, (char *)p, (int)n, 0);
		/* Zu früh zu: Abriss, wenn eine Länge angekündigt war. */
		if (r == 0) return pc->noch > 0 ? -1 : 0;
		if (r < 0) return -1;
	}
	if (pc->noch > 0) pc->noch -= r;
	return r;
}

static void zu(pc_t *pc)
{
	if (pc->s != SOCK_UNGUELTIG) sock_zu(pc->s);
	pc->s = SOCK_UNGUELTIG;
}

/* --- ota_io_t ------------------------------------------------------------- */

static int p_oeffnen(void *c, uint32_t ab, int64_t *bereich_ab, char *etag, size_t n)
{
	pc_t *pc = c;
	char pfad[96];
	snprintf(pfad, sizeof(pfad), "/waage/v1/firmware/%s/%s.bin", pc->platine, pc->fassung);
	return get(pc, pfad, ab, bereich_ab, etag, n);
}

static int p_lesen(void *c, uint8_t *p, size_t n) { return koerper_lesen(c, p, n); }
static void p_schliessen(void *c) { zu(c); }

static bool p_schreiben(void *c, const uint8_t *d, size_t n)
{
	pc_t *pc = c;
	if (pc->geschrieben + n > pc->partition) return false;
	pc->geschrieben += (uint32_t)n;
	return fwrite(d, 1, n, pc->datei) == n;
}

static void p_summe(void *c, const uint8_t *d, size_t n) { sha_dazu(&((pc_t *)c)->sha, d, n); }
static void p_summe_ende(void *c, uint8_t aus[32]) { sha_ende(&((pc_t *)c)->sha, aus); }

static bool p_abbrechen(void *c)
{
	pc_t *pc = c;
	return pc->abbrechen_nach >= 0 && (long long)pc->geschrieben >= pc->abbrechen_nach;
}

static void p_fortschritt(void *c, int p) { (void)c; (void)p; }

static void p_warten(void *c, uint32_t ms)
{
	(void)c;
	(void)ms; /* der Testserver braucht keine Pause */
}

int main(int argc, char **argv)
{
	if (argc < 6) {
		fprintf(stderr, "ota_holen <basis> <platine> <fassung> <partition-bytes> <datei> [abbrechen-nach]\n");
		return 2;
	}
#ifdef _WIN32
	WSADATA wsa;
	WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
	static pc_t pc;
	pc.s = SOCK_UNGUELTIG;
	if (!basis_lesen(argv[1], &pc.basis)) return 2;
	snprintf(pc.platine, sizeof(pc.platine), "%s", argv[2]);
	snprintf(pc.fassung, sizeof(pc.fassung), "%s", argv[3]);
	pc.partition = (uint32_t)strtoul(argv[4], NULL, 10);
	pc.abbrechen_nach = argc > 6 ? atoll(argv[6]) : -1;
	const char *schluessel = getenv("STYR_SCHLUESSEL");
	snprintf(pc.auth, sizeof(pc.auth), "%s", schluessel && schluessel[0] ? schluessel : "styrw_pruefen");

	/* Auskunft wie auf der Waage. */
	static uint8_t puffer[4096];
	char antwort[512], auskunft[64];
	snprintf(auskunft, sizeof(auskunft), "/waage/v1/firmware/%s", pc.platine);
	int status = get(&pc, auskunft, 0, NULL, NULL, 0);
	int n = 0, r;
	while (status == 200 && n < (int)sizeof(antwort) - 1 &&
	       (r = koerper_lesen(&pc, (uint8_t *)antwort + n, sizeof(antwort) - 1 - (size_t)n)) > 0)
		n += r;
	antwort[n] = 0;
	zu(&pc);
	firmware_info_t info;
	if (status != 200 || !antwort_firmware(antwort, (size_t)n, &info) || strcmp(info.fassung, pc.fassung) != 0) {
		printf("keine Auskunft (%d)\n", status);
		return 10;
	}

	pc.datei = fopen(argv[5], "wb");
	if (!pc.datei) return 2;
	sha_start(&pc.sha);
	const ota_io_t io = {&pc,         p_oeffnen, p_lesen,     p_schliessen,  p_schreiben,
	                     p_summe,     p_summe_ende, p_abbrechen, p_fortschritt, p_warten};
	ota_ergebnis_t e = ota_holen(&io, &info, pc.partition, puffer, sizeof(puffer));
	fclose(pc.datei);
	printf("%s\n", ota_ergebnis_text(e));
	return (int)e;
}
