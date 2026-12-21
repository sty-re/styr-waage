"""Exportiert die Teile der Styr-Waage aus gehaeuse/ als feine Netze plus teile.json.

Aufruf (mit der Python-Umgebung von gehaeuse/):
    gehaeuse\.venv\Scripts\python.exe renderings\export.py [--variante blende|fenster|tasche|alle] [--platte petg|alu|stein]
        [--haube petg|metall]
"""
from __future__ import annotations

import argparse
import importlib
import json
import math
import pathlib
import subprocess
import sys

REPO = pathlib.Path(__file__).resolve().parent.parent
GEHAEUSE_DIR = REPO / "gehaeuse"
STANDARD_AUSGABE = pathlib.Path(__file__).resolve().parent / "build"

GEHAEUSE_DATEIEN = ("masse.py", "geometrie.py", "band.py", "teile.py", "zusammenbau.py")


def _lade_gehaeuse_aus_head(ziel_ordner: pathlib.Path) -> pathlib.Path:
    """Liest den letzten eingecheckten Stand von gehaeuse/ per git show HEAD:..."""
    ziel_ordner.mkdir(parents=True, exist_ok=True)
    for datei in GEHAEUSE_DATEIEN:
        res = subprocess.run(
            ["git", "show", f"HEAD:gehaeuse/{datei}"],
            cwd=str(REPO),
            capture_output=True,
            check=True,
        )
        (ziel_ordner / datei).write_bytes(res.stdout)
    # masse.py liest masse.toml aus parent.parent; Kopie im Fallback-Stamm ablegen
    res_toml = subprocess.run(
        ["git", "show", "HEAD:masse.toml"],
        cwd=str(REPO),
        capture_output=True,
        check=True,
    )
    (ziel_ordner.parent / "masse.toml").write_bytes(res_toml.stdout)
    return ziel_ordner


def _importiere_aus_pfad(pfad: pathlib.Path):
    for name in ("zusammenbau", "teile", "band", "geometrie", "masse"):
        sys.modules.pop(name, None)
    # Der Pfad bleibt stehen: teile.py laedt band.py erst beim Bauen nach.
    sys.path[:] = [p for p in sys.path if pathlib.Path(p).name not in ("gehaeuse", "gehaeuse_head")]
    sys.path.insert(0, str(pfad))
    m = importlib.import_module("masse")
    t = importlib.import_module("teile")
    z = importlib.import_module("zusammenbau")
    return m, t, z


def _importiere_module(ausgabe_dir: pathlib.Path, erzwinge_head: bool = False):
    """Importiert masse, teile und zusammenbau; weicht bei Fehlern auf HEAD aus."""
    if erzwinge_head:
        head_dir = _lade_gehaeuse_aus_head(ausgabe_dir / "_head_fallback" / "gehaeuse")
        return (*_importiere_aus_pfad(head_dir), "HEAD")
    try:
        return (*_importiere_aus_pfad(GEHAEUSE_DIR), "arbeitsverzeichnis")
    except Exception as exc:  # noqa: BLE001
        print(f"Warnung: gehaeuse/ nicht ladbar ({exc}), nutze HEAD-Fallback.", file=sys.stderr)
        head_dir = _lade_gehaeuse_aus_head(ausgabe_dir / "_head_fallback" / "gehaeuse")
        return (*_importiere_aus_pfad(head_dir), "HEAD")


def _schreibe_obj(pfad: pathlib.Path, punkte, dreiecke) -> tuple[int, int]:
    """Schreibt ein Dreiecksnetz als Wavefront OBJ (Koordinaten in mm)."""
    zeilen = [f"# {pfad.stem}, Einheit mm\n"]
    for p in punkte:
        zeilen.append(f"v {p.x:.5f} {p.y:.5f} {p.z:.5f}\n")
    for a, b, c in dreiecke:
        zeilen.append(f"f {a + 1} {b + 1} {c + 1}\n")
    pfad.write_text("".join(zeilen), encoding="utf-8")
    return len(punkte), len(dreiecke)


def _spiegel_punkt(p: tuple[float, float, float]) -> list[float]:
    return [round(float(p[0]), 4), round(float(-p[1]), 4), round(float(p[2]), 4)]


def _druck_achse_gespiegelt(name: str, sin_w: float, cos_w: float) -> list[float]:
    """Richtung der Druck-Z-Achse im gespiegelten Einbau-Koordinatensystem.
    Konvention: Druckbett liegt bei dot(Normal, druck_achse) == -1.0.
    """
    if name in ("gehaeuse", "platte", "unterrahmen", "kragen", "traeger", "akkudeckel", "stirnteil", "resethalter"):
        return [0.0, 0.0, -1.0]
    if name in ("front", "klemmrahmen", "drehknopf"):
        # Aussenseite auf dem Bett; Schichten wachsen in +n (ins Geraet).
        # Nach mirror("XZ") ist +n gleich (0, +sin, -cos).
        return [0.0, round(sin_w, 6), round(-cos_w, 6)]
    if name == "achsbund":
        # Flansch nach unten (aus_front ohne 180-Grad-Drehung) -> Druck-Z = -n = (0, -sin, +cos)
        return [0.0, round(-sin_w, 6), round(cos_w, 6)]
    return [0.0, 0.0, 1.0]


def exportiere_variante(
    variante: str,
    ausgabe_dir: pathlib.Path,
    tol: float,
    ang: float,
    M,
    T,
    Z,
    quelle: str,
    platte: str = "petg",
    haube: str = "petg",
) -> pathlib.Path:
    ordner = variante if platte == "petg" else f"{variante}-{platte}"
    ziel = ausgabe_dir / (ordner if haube == "petg" else f"{ordner}-metall")
    ziel.mkdir(parents=True, exist_ok=True)

    farbe = Z.farbe
    if haube == "metall":
        import metallhaube as MH
        druck, zukauf = MH.baue(variante, platte)
        farbe = MH.farbe_metall
    else:
        druck, zukauf = Z.baue(variante, platte) if platte != "petg" else Z.baue(variante)
    hoehe = M.platte_oben(platte) if hasattr(M, "platte_oben") else M.H_PLATTE_OBEN
    schemata = list(M.GE.get("farben", ["graphit", "weiss"]))
    bewegt_set = set(getattr(Z, "BEWEGT", set()))

    teile_meta = {}
    alle = [(n, f, r, "metall" if r == "metall" else "druck") for n, (f, r) in druck.items()] + [
        (n, f, r, "zukauf") for n, (f, r) in zukauf.items()
    ]

    gesamt_min = [math.inf, math.inf, math.inf]
    gesamt_max = [-math.inf, -math.inf, -math.inf]

    for name, form, rolle, gruppe in alle:
        gespiegelt = Z.spiegeln(form)
        punkte, dreiecke = gespiegelt.tessellate(tol, ang)
        dateiname = f"{name}.obj"
        n_v, n_f = _schreibe_obj(ziel / dateiname, punkte, dreiecke)

        bb = gespiegelt.BoundingBox()
        bmin = [round(bb.xmin, 3), round(bb.ymin, 3), round(bb.zmin, 3)]
        bmax = [round(bb.xmax, 3), round(bb.ymax, 3), round(bb.zmax, 3)]
        for i in range(3):
            gesamt_min[i] = min(gesamt_min[i], bmin[i])
            gesamt_max[i] = max(gesamt_max[i], bmax[i])

        farben = {
            schema: [round(float(c), 4) for c in farbe(rolle, schema, variante)]
            for schema in schemata
        }
        teile_meta[name] = {
            "datei": dateiname,
            "gruppe": gruppe,
            "rolle": rolle,
            "bewegt": name in bewegt_set,
            "farben": farben,
            "druck_achse": _druck_achse_gespiegelt(name, M.SIN, M.COS) if gruppe == "druck" else None,
            "bbox_mm": {"min": bmin, "max": bmax},
            "vertices": n_v,
            "faces": n_f,
        }

    # Display-Geometrie exakt aus masse.py / teile.py ableiten (gespiegelt)
    n_glas, n_rueck, _, _ = T.display_lage(variante)
    au0, au1, av0, av1 = T.aktive_flaeche(0.0)
    # Ecken in Reihenfolge: unten-links, unten-rechts, oben-rechts, oben-links (UV: 00, 10, 11, 01)
    def _ecken_f(u0: float, u1: float, v0: float, v1: float, n: float) -> list[list[float]]:
        return [
            _spiegel_punkt(M.punkt(u0, v1, n)),
            _spiegel_punkt(M.punkt(u1, v1, n)),
            _spiegel_punkt(M.punkt(u1, v0, n)),
            _spiegel_punkt(M.punkt(u0, v0, n)),
        ]

    # Sichtflaeche Touch
    su0 = M.D_U0 + M.DI["rand_seite"]
    su1 = su0 + M.DI["sicht_breite"]
    sv0 = M.D_V0 + M.DI["rand_oben"]
    sv1 = sv0 + M.DI["sicht_hoehe"]

    front_normale_aussen = [0.0, round(-M.SIN, 6), round(M.COS, 6)]
    front_rechts = [1.0, 0.0, 0.0]
    front_oben = [0.0, round(M.COS, 6), round(M.SIN, 6)]

    knopf_u = getattr(T, "KNOPF_U", M.DG["u"])
    knopf_v = getattr(T, "KNOPF_V", M.DG["v"])
    knopf_luft = getattr(T, "KNOPF_LUFT", 0.6)
    usb_key = "usb_buchse" if "usb_buchse" in teile_meta else ("usb" if "usb" in teile_meta else None)
    if usb_key is not None:
        ubb = teile_meta[usb_key]["bbox_mm"]
        usb_mitte = [round((ubb["min"][i] + ubb["max"][i]) * 0.5, 4) for i in range(3)]
        usb_bbox = ubb
    elif hasattr(T, "USB_P"):
        usb_mitte = _spiegel_punkt(T.USB_P)
        usb_bbox = None
    else:
        usb_mitte = [0.0, 0.0, 0.0]
        usb_bbox = None

    meta = {
        "variante": variante,
        "platte": platte,
        "empfehlung": M.EMPFEHLUNG,
        "quelle": quelle,
        "einheit": "mm",
        "schemata": schemata,
        "tessellation": {"tol_mm": tol, "ang_rad": ang},
        "geraet": {
            "breite": M.BREITE,
            "tiefe": M.TIEFE,
            "hoehe": hoehe,
            "deck_hoehe": M.H,
            "knick_y_gespiegelt": -M.KNICK,
            "trennung_y": M.M.get("metallhaube", {}).get("trennung_y") if haube == "metall" else None,
            "neigung_grad": M.GE["neigung_grad"],
            "front_normale_aussen": front_normale_aussen,
            "front_rechts": front_rechts,
            "front_oben": front_oben,
            "platte_mitte": [M.PLATTE_X, -M.PLATTE_Y, hoehe],
            "knopf_mitte_front": _spiegel_punkt(M.punkt(knopf_u, knopf_v, 0.0)),
            "knopf_oberkante": _spiegel_punkt(
                M.punkt(knopf_u, knopf_v, -(knopf_luft + M.DG["knopf_hoehe"]))
            ),
            "knopf_durchmesser": M.DG["knopf_durchmesser"],
            "usb_mitte": usb_mitte,
            "usb_bbox_mm": usb_bbox,
            "fuesse_xy": [[x, -y] for x, y in getattr(T, "FUESSE", [])],
            "bbox_mm": {
                "min": [round(v, 3) for v in gesamt_min],
                "max": [round(v, 3) for v in gesamt_max],
            },
        },
        "display": {
            "n_glas": n_glas,
            "n_rueck": n_rueck,
            "rand": M.VARIANTEN[variante].get("rand"),
            "glas_uv_mm": [M.D_U0, M.D_U1, M.D_V0, M.D_V1],
            "aktiv_uv_mm": [au0, au1, av0, av1],
            "aktiv_ecken": _ecken_f(au0, au1, av0, av1, n_glas),
            "sicht_ecken": _ecken_f(su0, su1, sv0, sv1, n_glas),
            "glas_ecken": _ecken_f(M.D_U0, M.D_U1, M.D_V0, M.D_V1, n_glas),
            "mitte": _spiegel_punkt(M.punkt((au0 + au1) / 2, (av0 + av1) / 2, n_glas)),
            "glas_mitte": _spiegel_punkt(M.punkt((M.D_U0 + M.D_U1) / 2, (M.D_V0 + M.D_V1) / 2, n_glas)),
            "normale_aussen": front_normale_aussen,
        },
        "teile": teile_meta,
    }

    json_pfad = ziel / "teile.json"
    json_pfad.write_text(json.dumps(meta, indent=2, ensure_ascii=False), encoding="utf-8")
    print(f"Exportiert: {variante} ({len(teile_meta)} Teile, Quelle: {quelle}) -> {json_pfad}")
    return json_pfad


def main() -> None:
    ap = argparse.ArgumentParser(description="Exportiert Netze und teile.json fuer Blender.")
    ap.add_argument("--variante", default="blende", help="blende, fenster, tasche oder alle")
    ap.add_argument("--tol", type=float, default=0.015, help="Linear-Toleranz in mm")
    ap.add_argument("--ang", type=float, default=0.08, help="Winkel-Toleranz in rad")
    ap.add_argument("--ausgabe", type=pathlib.Path, default=STANDARD_AUSGABE)
    ap.add_argument("--platte", default="petg", help="petg, alu oder stein")
    ap.add_argument("--haube", default="petg", help="petg oder metall (gehaeuse/metallhaube.py)")
    args = ap.parse_args()

    M, T, Z, quelle = _importiere_module(args.ausgabe)
    varianten = list(M.VARIANTEN.keys()) if args.variante == "alle" else [args.variante]
    try:
        for v in varianten:
            exportiere_variante(v, args.ausgabe, args.tol, args.ang, M, T, Z, quelle, args.platte, args.haube)
    except Exception as exc:  # noqa: BLE001
        if quelle == "HEAD":
            raise
        print(f"Warnung: gehaeuse/ Bau fehlgeschlagen ({exc}), weiche auf git HEAD aus.", file=sys.stderr)
        M, T, Z, quelle = _importiere_module(args.ausgabe, erzwinge_head=True)
        varianten = list(M.VARIANTEN.keys()) if args.variante == "alle" else [args.variante]
        for v in varianten:
            exportiere_variante(v, args.ausgabe, args.tol, args.ang, M, T, Z, quelle, args.platte, args.haube)


if __name__ == "__main__":
    main()
