"""JLCPCB-Teile abfragen: Klasse, Bestand, Preis bei einer Stückzahl.

  python werkzeuge/teile.py C2614351 C123 ... [--je 1] [--mengen 2,100]

Fragt jedes Teil frisch bei der Teile-API ab (über jlc_parts.query aus dem pcb-Skill), legt den
Datensatz in fab/jlc_parts/<LCSC>.json ab und druckt Klasse (base/expand, preferred), Bestand,
Bauart (componentProductType) und den Stückpreis für Platinen x --je, aufgerundet mit 10 % Verlust.
"""
import argparse
import datetime
import json
import math
import os
import sys

sys.stdout.reconfigure(encoding="utf-8")
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "scripts", "checks"))
import jlc_parts  # noqa: E402

OUT = os.path.join(os.getcwd(), "fab", "jlc_parts")


def preis(it, n):
    for p in it.get("componentPrices") or []:
        if p["startNumber"] <= n and (p["endNumber"] == -1 or n <= p["endNumber"]):
            return p["productPrice"]
    ps = it.get("componentPrices") or []
    return ps[0]["productPrice"] if ps else None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("codes", nargs="+")
    ap.add_argument("--je", type=int, default=1)
    ap.add_argument("--mengen", default="2,100")
    a = ap.parse_args()
    os.makedirs(OUT, exist_ok=True)
    mengen = [int(x) for x in a.mengen.split(",")]
    print("Abfrage", datetime.date.today().isoformat())
    for c in a.codes:
        it = jlc_parts.query(c)
        if not it:
            print("%-10s nicht gefunden" % c)
            continue
        json.dump(it, open(os.path.join(OUT, c + ".json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
        kl = it.get("componentLibraryType")
        if kl == "expand" and it.get("preferredComponentFlag"):
            kl = "preferred"
        ps = []
        for m in mengen:
            n = max(1, math.ceil(m * a.je * 1.1)) if a.je else 1
            ps.append("%d St.: $%s" % (m, preis(it, n)))
        print("%-10s %-28s %-20s %-18s %-9s Bestand %-8s Typ %s  %s" % (
            c, (it.get("componentModelEn") or "")[:28], (it.get("componentBrandEn") or "")[:20],
            (it.get("componentSpecificationEn") or "")[:18], kl, it.get("stockCount"),
            it.get("componentProductType"), "  ".join(ps)))


if __name__ == "__main__":
    main()
