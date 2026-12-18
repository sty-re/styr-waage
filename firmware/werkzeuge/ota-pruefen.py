"""Prüft den Download einer neuen Fassung von Ende zu Ende auf dem PC.

Startet einen kleinen HTTP-Server, der /waage/v1/firmware/testboard so
beantwortet wie Styr (app/src/routes/waage/v1/firmware im Styr-Repo: Range
mit 206 und Content-Range, 416 außerhalb, ETag mit dem SHA-256), und streut
Fehler ein:
Abrisse mitten im Abbild, kein Range, falsche Größe, falsche Prüfsumme, zu
groß für die Partition, ein anderes Abbild zwischen zwei Teilen. Dagegen
läuft firmware/pc/ota_holen, das denselben Kern benutzt wie die Waage.

    python firmware/werkzeuge/ota-pruefen.py firmware/pc/build/Release/ota_holen.exe

Läuft auch als ctest "ota_http".
"""

import hashlib
import os
import random
import re
import socket
import subprocess
import sys
import tempfile
import threading
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

GROESSE = 1_000_000
PARTITION = 5 * 1024 * 1024

zufall = random.Random(7)
ABBILD = bytes([0xE9]) + bytes(zufall.getrandbits(8) for _ in range(GROESSE - 1))
SHA = hashlib.sha256(ABBILD).hexdigest()
ANDERES = bytes([0xE9]) + bytes(zufall.getrandbits(8) for _ in range(GROESSE - 1))

# Fall: was die Auskunft sagt und wie das Abbild ausgeliefert wird.
FAELLE = {
    "gut": {},
    "abriss": {"abriss": [300_000, 200_000]},
    "ohne_range": {"range": False, "abriss": [400_000]},
    "bit_gekippt": {"kaputt": True},
    "auskunft_passt_nicht": {"sha": hashlib.sha256(b"anders").hexdigest(), "etag": SHA},
    "zu_gross": {"groesse": PARTITION + 1},
    "mehr_als_angekuendigt": {"groesse": GROESSE - 1000, "etag": None},
    "weniger_als_angekuendigt": {"groesse": GROESSE + 1000, "etag": None},
    "immer_abriss": {"abriss": [100_000] * 10},
    "anderes_abbild_unterwegs": {"abriss": [300_000], "danach": ANDERES},
    "abbrechen": {},
}

ERWARTET = {
    "gut": "gut",
    "abriss": "gut",
    "ohne_range": "gut",
    "bit_gekippt": "falsche Pruefsumme",
    "auskunft_passt_nicht": "falsche Antwort",
    "zu_gross": "zu gross",
    "mehr_als_angekuendigt": "falsche Groesse",
    "weniger_als_angekuendigt": "falsche Groesse",
    "immer_abriss": "keine Verbindung",
    "anderes_abbild_unterwegs": "falsche Antwort",
    "abbrechen": "abgebrochen",
}

verbindungen = {}
bereiche = {}


class Styr(BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"

    def log_message(self, *a):
        pass

    def do_GET(self):
        m = re.match(r"^/([a-z_]+)(/waage/v1/firmware/testboard(?:/(\d+\.\d+\.\d+)\.bin)?)$", self.path)
        if not m or m.group(1) not in FAELLE:
            self.send_error(404)
            return
        name, fall = m.group(1), FAELLE[m.group(1)]
        if not self.headers.get("Authorization", "").startswith("Bearer styrw_"):
            self.send_error(401)
            return
        if m.group(3) is None:
            text = '{"fassung":"1.0.1","groesse":%d,"sha256":"%s"}' % (
                fall.get("groesse", GROESSE),
                fall.get("sha", SHA),
            )
            self.antwort(200, text.encode(), {"Content-Type": "application/json"})
            return

        k = verbindungen.get(name, 0)
        verbindungen[name] = k + 1
        daten = ABBILD if k == 0 or "danach" not in fall else fall["danach"]
        if fall.get("kaputt"):
            daten = bytearray(daten)
            daten[GROESSE // 2] ^= 0x40
            daten = bytes(daten)
        etag = fall.get("etag", SHA)
        if "danach" in fall and k > 0:
            etag = hashlib.sha256(daten).hexdigest()
        koepfe = {"Content-Type": "application/octet-stream", "Accept-Ranges": "bytes"}
        if etag:
            koepfe["ETag"] = '"%s"' % etag
        status, von = 200, 0
        r = self.headers.get("Range")
        if r and fall.get("range", True):
            bereiche.setdefault(name, []).append(r)
            mm = re.match(r"^bytes=(\d+)-$", r)
            von = int(mm.group(1)) if mm else 0
            if von >= len(daten):
                self.antwort(416, b"", {"Content-Range": "bytes */%d" % len(daten)})
                return
            status = 206
            koepfe["Content-Range"] = "bytes %d-%d/%d" % (von, len(daten) - 1, len(daten))
        teil = daten[von:]
        abrisse = fall.get("abriss", [])
        abriss = abrisse[k] if k < len(abrisse) else None
        self.send_response(status)
        for a, b in koepfe.items():
            self.send_header(a, b)
        self.send_header("Content-Length", str(len(teil)))
        self.send_header("Connection", "close")
        self.end_headers()
        if abriss is not None and abriss < len(teil):
            self.wfile.write(teil[:abriss])
            self.wfile.flush()
            self.connection.shutdown(socket.SHUT_RDWR)
            self.close_connection = True
            return
        self.wfile.write(teil)

    def antwort(self, status, koerper, koepfe):
        self.send_response(status)
        for a, b in koepfe.items():
            self.send_header(a, b)
        self.send_header("Content-Length", str(len(koerper)))
        self.send_header("Connection", "close")
        self.end_headers()
        self.wfile.write(koerper)


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    programm = os.path.abspath(sys.argv[1])
    server = ThreadingHTTPServer(("127.0.0.1", 0), Styr)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    port = server.server_address[1]
    fehler = 0
    with tempfile.TemporaryDirectory() as ordner:
        for name in FAELLE:
            datei = os.path.join(ordner, name + ".bin")
            befehl = [programm, "http://127.0.0.1:%d/%s" % (port, name), "testboard", "1.0.1", str(PARTITION), datei]
            if name == "abbrechen":
                befehl.append("300000")
            p = subprocess.run(befehl, capture_output=True, text=True, timeout=60)
            ergebnis = p.stdout.strip()
            ok = ergebnis == ERWARTET[name]
            if ok and ergebnis == "gut":
                with open(datei, "rb") as f:
                    ok = f.read() == ABBILD
            if ok and name in ("abriss", "anderes_abbild_unterwegs"):
                ok = bool(bereiche.get(name)) and bereiche[name][0] == "bytes=300000-"
            zusatz = " Range: " + ", ".join(bereiche[name]) if name in bereiche else ""
            print("%-26s %-20s %s%s" % (name, ergebnis, "ok" if ok else "FEHLER, erwartet " + ERWARTET[name], zusatz))
            fehler += not ok
    server.shutdown()
    print("ota_http: %d Fälle, %d gescheitert" % (len(FAELLE), fehler))
    sys.exit(1 if fehler else 0)


if __name__ == "__main__":
    main()
