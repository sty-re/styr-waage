"""Suche wie jlc_search.py, aber mit Preferred-Kennung und nur Teilen mit Bestand.
  python werkzeuge/suche.py "Stichwort" ... [--seiten 2] [--min 100]"""
import argparse, json, subprocess, sys
sys.stdout.reconfigure(encoding="utf-8")
URL = "https://jlcpcb.com/api/overseas-pcb-order/v1/shoppingCart/smtGood/selectSmtComponentList"
ap = argparse.ArgumentParser(); ap.add_argument("kw", nargs="+"); ap.add_argument("--seiten", type=int, default=2)
ap.add_argument("--min", type=int, default=100); ap.add_argument("--basic", action="store_true")
a = ap.parse_args()
for kw in a.kw:
    print("==", kw); seen = set()
    for pg in range(1, a.seiten + 1):
        q = {"keyword": kw, "currentPage": pg, "pageSize": 50}
        if a.basic: q["componentLibraryType"] = "base"
        r = subprocess.run(["curl", "-s", "--max-time", "60", "-X", "POST", URL, "-H", "Content-Type: application/json", "-d", json.dumps(q)], capture_output=True)
        L = (json.loads(r.stdout.decode()).get("data") or {}).get("componentPageInfo", {}).get("list") or []
        for it in L:
            if it["componentCode"] in seen or (it.get("stockCount") or 0) < a.min: continue
            seen.add(it["componentCode"])
            kl = it.get("componentLibraryType"); kl = "preferred" if kl == "expand" and it.get("preferredComponentFlag") else kl
            p = (it.get("componentPrices") or [{}])[0].get("productPrice")
            print("%-10s %-26s %-18s %-16s %-9s %-8s $%-7s %s" % (it["componentCode"], (it.get("componentModelEn") or "")[:26], (it.get("componentBrandEn") or "")[:18], (it.get("componentSpecificationEn") or "")[:16], kl, it.get("stockCount"), p, (it.get("describe") or "")[:60]))
        if len(L) < 50: break
