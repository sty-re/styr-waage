"""Bestelldateien für JLCPCB und die Prüfungen der Styr-Waage rev A (nach dem Beispiel heizkreis-lite).

  "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts/waage_fab.py [--rueck] [--derive]

Ohne --rueck die Hauptplatine (4 Lagen, Standard-Bestückung, fab/jlcpcb-order, fab/checks.txt), mit --rueck die
Rückplatine (2 Lagen, Economic, fab/jlcpcb-order-rueck, fab/checks-rueck.txt).

Schreibt nach fab/jlcpcb-order/:
  styr-waage-gerbers.zip   4 Kupferlagen, Maske, Paste, Druck, Umriss, Bohrdateien (kicad-cli, Hilfsursprung)
  styr-waage-bom.csv       BOM der bestückten Teile (Comment, Designator, Footprint, LCSC Part #)
  styr-waage-cpl.csv       CPL derselben Teile (Designator, Mid X, Mid Y, Layer, Rotation)
  styr-waage-tht.csv       von Hand gelötete Teile mit LCSC-Nummer (wird nicht hochgeladen)
dazu fab/styr-waage-pos.csv und fab/checks.txt: Teilekosten, Gebühren für Standard- und Economic-Bestückung
bei 5 und 100 Platinen, Bauhöhen je Bereich, Gerber-, Bohr-, Umriss-, Druck- und Flächenprüfungen, am Ende
die Passung gegen JLCPCBs Footprints (checks/jlc_fit.py). Letzte Zeile: PROBLEMS.
"""
import csv
import json
import math
import os
import re
import shutil
import subprocess
import sys
import zipfile

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import wrl  # noqa: E402

RUECK = "--rueck" in sys.argv
NAME = "styr-waage-rueck" if RUECK else "styr-waage"
PCB = os.path.join(HW, NAME + ".kicad_pcb")
FAB = os.path.join(HW, "fab")
ORDER = os.path.join(FAB, "jlcpcb-order-rueck" if RUECK else "jlcpcb-order")
POS = os.path.join(FAB, NAME + "-pos.csv")
CPL = os.path.join(ORDER, NAME + "-cpl.csv")
BOM = os.path.join(ORDER, NAME + "-bom.csv")
THT = os.path.join(ORDER, NAME + "-tht.csv")
ZIP = os.path.join(ORDER, NAME + "-gerbers.zip")
CHECKS = os.path.join(FAB, "checks-rueck.txt" if RUECK else "checks.txt")
PARTS = os.path.join(FAB, "jlc_parts")
BIN = os.path.dirname(sys.executable)
KICAD_CLI = os.path.join(BIN, "kicad-cli.exe")
MODEL_DIR = os.path.join(os.path.dirname(BIN), "share", "kicad", "3dmodels")
LAYERS = ("F.Cu,B.Cu," if RUECK else "F.Cu,In1.Cu,In2.Cu,B.Cu,") + "F.Paste,B.Paste,F.SilkS,B.SilkS,F.Mask,B.Mask,Edge.Cuts"
OX, OY = 100.0, 20.0

# CPL-Korrekturen je LCSC-Nummer {LCSC: (Drehversatz, dx, dy)}, aus checks/jlc_fit.py --derive (JLCPCBs eigener
# Footprint auf die Pads der Platine gelegt). jlc_fit.py prüft die geschriebene CPL in jedem Lauf.
CPL_CORRECTIONS = {
    # Rückplatine (jlc_fit.py --rueck --derive, 2026-12-18)
    "C165948": (0, 0.0, 1.54),      # USB-C HRO: JLCPCBs Ursprung 1,54 mm zur Platine hin
    "C160352": (180, 0.0, -0.63),   # JST PH 2P stehend
    "C5123103": (0, 0.0, 0.0),      # FFC 24P Kinghelm
    "C15127": (180, 0.0, 0.0),      # AO3401A SOT-23
    "C8545": (180, 0.0, 0.0),       # 2N7002 SOT-23
    "C20615829": (270, 0.0, 0.0),   # SRV05-4A SOT-23-6
    "C16581": (270, 0.0, 0.0),      # TP4056 ESOP-8
    "C80628": (180, 0.0, 0.0),      # XB5353A SOT-23-5
    "C14996": (0, 0.0, 0.0),        # SS210 SMA
    "C15850": (0, 0.0, 0.0), "C45783": (0, 0.0, 0.0), "C1525": (0, 0.0, 0.0),               # Kondensatoren
    "C25905": (0, 0.0, 0.0), "C26083": (0, 0.0, 0.0), "C25900": (0, 0.0, 0.0), "C25744": (0, 0.0, 0.0),
    "C25741": (0, 0.0, 0.0), "C25879": (0, 0.0, 0.0), "C25076": (0, 0.0, 0.0),             # Widerstände
    "C3235557": (270, 0.0, 0.0),    # TPS2116 SOT-583-8 (zweite Runde)
    "C110293": (0, 0.0, 0.04),      # Alps SKRTLAE010, Reset-Taster der Rückplatine
    "C25867": (0, 0.0, 0.0),        # 1,5 k 0402
    "C77131": (0, 0.0, 0.0),        # NTC NCP15XH103F03RC 0402
    "C1523": (0, 0.0, 0.0),         # 1 nF 0402 (VBAT_ADC)
    "C910544": (270, 0.0, 0.0),     # MAX98357A TQFN-16
    "C54582899": (0, 0.0, -0.03),   # XYECONN S2B-PH-SM4-TB
    "C5218924": (180, 0.0, 0.0),    # TLV803EA30 SOT-23
    "C23630": (0, 0.0, 0.0),        # 2,2 uF 0603
    "C17477": (0, 0.0, 0.0),        # 0 Ohm 0805
    "C23137": (0, 0.0, 0.0),        # 330 k 0603
    # Hauptplatine (jlc_fit.py --derive, 2026-12-18); C15127, C14996, C5123103 und die gemeinsamen Passiven wie oben
    "C55371223": (0, 0.0, 0.0),     # ESP32-S31-WROOM-3
    "C141836": (180, 0.0, 0.0),     # TLV62569 SOT-23-5
    "C71045": (180, 0.0, 0.0),      # TPS61169 SC-70-5
    "C132016": (180, 0.0, 0.0),     # TLV803S SOT-23
    "C841192": (270, 0.0, 0.0),     # RT9080 TSOT-23-5
    "C7464028": (270, 0.0, 0.0),    # CS1237 SOP-8
    "C2856837": (0, 0.0, 0.0),      # FPC 40P XUNPU
    "C5123095": (0, 0.0, 0.0),      # FPC 6P Kinghelm
    "C265104": (180, 0.0, 0.07),    # JST PH 5P liegend
    "C83423": (0, 0.0, 0.0), "C48427": (0, 0.0, 0.0),                                       # Spulen 4 x 4
    "C2128": (0, 0.0, 0.0), "C2286": (0, 0.0, 0.0),                                         # 1N4148WS, LED
    "C318884": (0, 0.0, 0.0),                                                               # Taster
    "C28323": (0, 0.0, 0.0), "C15195": (0, 0.0, 0.0), "C52923": (0, 0.0, 0.0),             # Kondensatoren
    "C25768": (0, 0.0, 0.0), "C25197": (0, 0.0, 0.0), "C25117": (0, 0.0, 0.0), "C11702": (0, 0.0, 0.0),
    "C25092": (0, 0.0, 0.0), "C17168": (0, 0.0, 0.0),                                       # Widerstände
}


def run(cmd):
    r = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace")
    if r.returncode != 0:
        raise SystemExit("fehlgeschlagen: %s\n%s%s" % (" ".join(cmd), r.stdout, r.stderr))
    return r.stdout


def natural(s):
    return [int(t) if t.isdigit() else t for t in re.split(r"(\d+)", s)]


def lcsc(fp):
    return fp.GetFieldText("LCSC") if fp.HasField("LCSC") else ""


def assembled(fp):
    """Teile, die JLCPCB setzt: SMD-Footprints in der BOM."""
    return not fp.IsExcludedFromBOM() and bool(fp.GetAttributes() & pcbnew.FP_SMD)


# ------------------------------------------------------------------ Nutzen der Hauptplatine
# Standard-Bestückung braucht Transportränder, Passmarken und mindestens 70 x 70 mm (jlcpcb.com/capabilities/
# pcb-assembly-capabilities, gelesen 2026-12-18). Die Hauptplatine ist 173 x 48 mm, das Modul steht 5,95 mm über die
# Oberkante. Deshalb ein eigener Nutzen: oben und unten je ein 7 mm breiter Rand, verbunden über 5 mm breite Stege
# mit Bohrungen zum Ausbrechen (0,5 mm, Abstand 0,8 mm). Oben ein 8 mm breiter Schlitz, in dem die Antenne frei
# liegt; unten 2 mm. Stege nur dort, wo kein Kabel über die Kante läuft (Displaykabel, Wägezelle, Rückplatine) und
# nicht neben dem Modul. Drei Passmarken 1 mm (Maske 2 mm) 3,85 mm vom Rand, vier Fixierlöcher 2,0 mm.
NUTZEN = os.path.join(FAB, "nutzen", NAME + "-nutzen.kicad_pcb")
N_SCHLITZ_OBEN, N_SCHLITZ_UNTEN, N_RAND, N_STEG = 8.0, 2.0, 7.0, 5.0
N_STEGE_OBEN = [(-75.0, -70.0), (-2.5, 2.5), (93.0, 98.0)]          # u-Bereiche der Stege an der Oberkante
N_STEGE_UNTEN = [(-75.0, -70.0), (-42.5, -37.5), (-12.5, -7.5), (57.5, 62.5), (95.5, 98.0)]   # rechts schmal: Kabel bis 94,5
N_BOHR, N_TEILUNG = 0.5, 0.8


def make_panel():
    """Schreibt den Nutzen aus der fertigen Platine; Koordinaten wie die Platine (Hilfsursprung bleibt). Ohne Import
    von waage_board: danach liefert pcbnew in diesem Prozess nur noch rohe SWIG-Objekte."""
    import tomllib
    PLm = tomllib.load(open(os.path.join(os.path.dirname(HW), "masse.toml"), "rb"))["platine"]
    U0, U1, V0, V1 = PLm["u_min"], PLm["u_max"], PLm["v_min"], PLm["v_max"]
    OX, OY = 100.0, 20.0                                   # wie waage_board.py
    b = pcbnew.LoadBoard(PCB)

    def V(u, v):
        return pcbnew.VECTOR2I(pcbnew.FromMM(OX + u), pcbnew.FromMM(OY + v))

    def outline(u0, v0, u1, v1):
        pts = [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]
        for (x1, y1), (x2, y2) in zip(pts, pts[1:] + pts[:1]):
            sh = pcbnew.PCB_SHAPE(b)
            sh.SetShape(pcbnew.SHAPE_T_SEGMENT)
            sh.SetStart(V(x1, y1))
            sh.SetEnd(V(x2, y2))
            sh.SetLayer(pcbnew.Edge_Cuts)
            sh.SetWidth(pcbnew.FromMM(0.1))
            b.Add(sh)

    def footprint(x, y, pad):
        fp = pcbnew.FOOTPRINT(b)
        fp.SetReference("")
        for f in fp.GetFields():
            f.SetVisible(False)
        fp.Add(pad(fp))
        fp.SetPosition(V(x, y))
        fp.SetExcludedFromBOM(True)
        fp.SetExcludedFromPosFiles(True)
        b.Add(fp)

    def hole(d):
        def make(fp):
            pad = pcbnew.PAD(fp)
            pad.SetAttribute(pcbnew.PAD_ATTRIB_NPTH)
            pad.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
            pad.SetSize(pcbnew.VECTOR2I(pcbnew.FromMM(d), pcbnew.FromMM(d)))
            pad.SetDrillSize(pcbnew.VECTOR2I(pcbnew.FromMM(d), pcbnew.FromMM(d)))
            pad.SetLayerSet(pcbnew.PAD.UnplatedHoleMask())
            return pad
        return make

    def fiducial(fp):
        pad = pcbnew.PAD(fp)
        pad.SetAttribute(pcbnew.PAD_ATTRIB_SMD)
        pad.SetShape(pcbnew.PAD_SHAPE_CIRCLE)
        pad.SetSize(pcbnew.VECTOR2I(pcbnew.FromMM(1.0), pcbnew.FromMM(1.0)))
        ls = pcbnew.LSET()
        ls.AddLayer(pcbnew.F_Cu)
        ls.AddLayer(pcbnew.F_Mask)
        pad.SetLayerSet(ls)
        pad.SetLocalSolderMaskMargin(pcbnew.FromMM(0.5))      # Maskenöffnung 2 mm
        return pad

    for d in [d for d in b.GetDrawings() if d.GetLayer() == pcbnew.Edge_Cuts]:
        b.Delete(d)                                    # Remove() bringt die SWIG-Typen durcheinander
    top, bot = V0 - N_SCHLITZ_OBEN - N_RAND, V1 + N_SCHLITZ_UNTEN + N_RAND
    outline(U0, top, U1, bot)
    for stege, y0, y1, kante, aussen in ((N_STEGE_OBEN, V0 - N_SCHLITZ_OBEN, V0, V0, -1),
                                         (N_STEGE_UNTEN, V1, V1 + N_SCHLITZ_UNTEN, V1, 1)):
        for (a0, a1), (b0, b1) in zip(stege, stege[1:]):
            outline(a1, y0, b0, y1)                          # Schlitz zwischen zwei Stegen
        for a0, a1 in stege:                                 # Bohrungen zum Ausbrechen, am Platinenrand
            n = int((a1 - a0 - 0.8) / N_TEILUNG) + 1
            x0 = (a0 + a1 - (n - 1) * N_TEILUNG) / 2
            for i in range(n):
                footprint(x0 + i * N_TEILUNG, kante + aussen * N_BOHR / 2, hole(N_BOHR))
    for x, y in ((U0 + 5, top + 3.5), (U1 - 5, top + 3.5), (U0 + 5, bot - 3.5), (U1 - 5, bot - 3.5)):
        footprint(x, y, hole(2.0))
    for x, y in ((U0 + 15, top + 3.85), (U1 - 15, top + 3.85), (U0 + 15, bot - 3.85)):
        footprint(x, y, fiducial)
    os.makedirs(os.path.dirname(NUTZEN), exist_ok=True)
    b.Save(NUTZEN)
    return U1 - U0, bot - top


# ------------------------------------------------------------------ kicad-cli
def export():
    os.makedirs(ORDER, exist_ok=True)
    tmp = os.path.join(FAB, "gerbers")
    if os.path.exists(tmp):
        shutil.rmtree(tmp)
    os.makedirs(tmp)
    src = PCB
    if not RUECK:                       # Hauptplatine: Gerber und Bohrdateien vom Nutzen, CPL von der Platine
        # eigener Prozess: nach dem Import von waage_board liefert pcbnew hier sonst nur rohe SWIG-Objekte
        r = subprocess.run([sys.executable, os.path.abspath(__file__), "--nutzen"])
        if r.returncode != 0 or not os.path.exists(NUTZEN):
            raise SystemExit("Nutzen nicht erzeugt")
        src = NUTZEN
    run([KICAD_CLI, "pcb", "export", "gerbers", "--layers", LAYERS, "--subtract-soldermask", "--no-x2",
         "--use-drill-file-origin", "--check-zones", "-o", tmp + os.sep, src])
    run([KICAD_CLI, "pcb", "export", "drill", "--format", "excellon", "--excellon-separate-th", "--generate-map",
         "--map-format", "gerberx2", "--drill-origin", "plot", "-u", "mm", "-o", tmp + os.sep, src])
    run([KICAD_CLI, "pcb", "export", "pos", "--format", "csv", "--units", "mm", "--side", "both",
         "--use-drill-file-origin", "-o", POS, PCB])
    files = sorted(os.listdir(tmp))
    with zipfile.ZipFile(ZIP, "w", zipfile.ZIP_DEFLATED) as z:
        for f in files:
            z.write(os.path.join(tmp, f), f)
    shutil.rmtree(tmp)
    return files


# ------------------------------------------------------------------ BOM, CPL, Handlötliste
def write_cpl(board):
    fps = {fp.GetReference(): fp for fp in board.GetFootprints()}
    rows, unknown = [], []
    with open(POS, newline="", encoding="utf-8") as f:
        for r in csv.DictReader(f):
            fp = fps[r["Ref"]]
            if not assembled(fp):
                continue
            code = lcsc(fp)
            if code not in CPL_CORRECTIONS:
                unknown.append("%s (%s)" % (r["Ref"], code or "ohne LCSC"))
            off, dx, dy = CPL_CORRECTIONS.get(code, (0, 0.0, 0.0))
            bottom = r["Side"] != "top"
            jrot = (((180 - float(r["Rot"])) if bottom else float(r["Rot"])) + off) % 360
            a = math.radians(jrot)
            ox, oy = dx * math.cos(a) - dy * math.sin(a), dx * math.sin(a) + dy * math.cos(a)
            if bottom:
                ox = -ox
            rows.append({"Designator": r["Ref"], "Mid X": "%.4fmm" % (float(r["PosX"]) + ox),
                         "Mid Y": "%.4fmm" % (float(r["PosY"]) + oy),
                         "Layer": "Bottom" if bottom else "Top", "Rotation": "%.0f" % jrot})
    rows.sort(key=lambda d: (d["Layer"], natural(d["Designator"])))
    write_csv(CPL, rows, ["Designator", "Mid X", "Mid Y", "Layer", "Rotation"])
    return rows, unknown


def groups(board, keep):
    g = {}
    for fp in board.GetFootprints():
        if fp.IsExcludedFromBOM() or not keep(fp):
            continue
        key = (lcsc(fp), str(fp.GetFPID().GetLibItemName()))
        g.setdefault(key, []).append((fp.GetReference(), fp.GetValue()))
    rows = []
    for (code, fpname), members in g.items():
        members.sort(key=lambda m: natural(m[0]))
        vals = []
        for _, v in members:
            if v not in vals:
                vals.append(v)
        rows.append({"Comment": "/".join(vals), "Designator": ",".join(m[0] for m in members),
                     "Footprint": fpname, "LCSC Part #": code, "qty": len(members)})
    rows.sort(key=lambda d: natural(d["Designator"].split(",")[0]))
    return rows


def write_csv(path, rows, fields):
    with open(path, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, fieldnames=fields, extrasaction="ignore")
        w.writeheader()
        w.writerows(rows)


# ------------------------------------------------------------------ Kosten
def part_info(code):
    path = os.path.join(PARTS, code + ".json")
    return json.load(open(path, encoding="utf-8")) if os.path.exists(path) else None


def unit_price(info, n):
    best = None
    for p in info.get("componentPrices") or []:
        if n >= p["startNumber"] and (p["endNumber"] == -1 or n <= p["endNumber"]):
            best = p["productPrice"]
    if best is None and info.get("componentPrices"):
        best = info["componentPrices"][0]["productPrice"]
    return best


def libclass(info):
    lib = info.get("componentLibraryType", "")
    if lib == "expand" and info.get("preferredComponentFlag"):
        return "pref"
    return lib


# JLCPCB-Bestückungsgebühren laut jlcpcb.com/help/article/pcb-assembly-price (Seite vom 2026-10-22, gelesen
# 2026-12-18). Standard: jeder Teiletyp (Basic und Extended) kostet Rüstgebühr; die Seite sagt nicht ausdrücklich
# "je Typ", gerechnet wird je Teiletyp wie bei Economic. Mindestaufschlag Standard gegen Economic 14,93 $.
STD = {"setup": 25.56, "stencil": 8.21, "feeder": 1.53, "joint": 0.0016, "confirm": 0.45, "min_extra": 14.93,
       "pack_base": 0.50, "pack_cm2": 0.00003}
ECO = {"setup": 8.18, "stencil": 1.53, "ext": 3.07, "joint": 0.0016, "confirm": 0.45}
# Handlöten bei JLCPCB (nur als Vergleich): 0,0164 $ je Lötstelle bis 10 000 und 3,58 $ Arbeit je Bestellung
HAND = {"joint": 0.0164, "labour": 3.58}
# Leiterplatte, 4 Lagen, 173 x 48 mm: kein Angebot abgefragt (Angebotsrechner nur im Browser). JLCPCB nennt für
# kleine Mengen 4-lagig 70,60 $ je m2 Plattenpreis (jlcpcb.com/news/discount-on-quality-4-layer-pcbs, 2024) und
# nennt keine Fixkosten. Gerechnet wird nur der Flächenanteil, im Bericht als Untergrenze bezeichnet.
PCB_M2 = 70.60
# Rückplatine, 2 Lagen, 72 x 32 mm: JLCPCBs Sonderpreis 2,00 $ für 5 Stück bis 100 x 100 mm (jlcpcb.com, Startseite
# und references/jlcpcb.md, kein Angebot). Für 100 Stück ist kein Preis veröffentlicht: der Flächenanteil der
# vierlagigen Rate dient als obere Schätzung und ist so bezeichnet.
PCB_2L_5 = 2.00


def cost_table(rows, boards):
    lines, total, missing = [], 0.0, []
    for r in rows:
        info = part_info(r["LCSC Part #"])
        if not info:
            missing.append(r["Designator"])
            continue
        buy = int(math.ceil(r["qty"] * boards * 1.1))
        p = unit_price(info, buy)
        total += buy * p
        stock = info.get("stockCount", 0)
        lines.append("  %-10s %-26s x%-3d %-5s %8.4f $  %8.2f $  Bestand %-8d%s" % (
            r["LCSC Part #"], r["Comment"][:26], r["qty"], libclass(info), p, buy * p, stock,
            "  ZU WENIG (%d nötig)" % buy if stock < buy else ""))
    return lines, total, missing


def order_cost(smd, tht, joints, area_cm2, boards, mod_joints=0):
    out = []
    pl, parts, miss = cost_table(smd, boards)
    tl, tparts, tmiss = cost_table(tht, boards)
    types = len(smd)
    ext_fee_types = [r["LCSC Part #"] for r in smd if part_info(r["LCSC Part #"]) and
                     libclass(part_info(r["LCSC Part #"])) == "expand"]
    pcb = PCB_M2 * area_cm2 / 1e4 * boards
    std_fees = STD["setup"] + STD["stencil"] + STD["feeder"] * types + STD["joint"] * joints * boards + \
        STD["confirm"] + STD["pack_base"] + STD["pack_cm2"] * area_cm2 * boards
    eco_fees = ECO["setup"] + ECO["stencil"] + ECO["ext"] * len(ext_fee_types) + ECO["joint"] * joints * boards + \
        ECO["confirm"]
    std_fees = max(std_fees, eco_fees + STD["min_extra"])
    if RUECK:
        pcb = PCB_2L_5 if boards <= 5 else PCB_M2 * area_cm2 / 1e4 * boards
        out.append("  Teile SMD %.2f $, von Hand %.2f $" % (parts, tparts))
        out.append("  Economic-Bestückung: Rüsten %.2f + Schablone %.2f + %d Extended-Typen x %.2f (%s) + %d Lötstellen x "
                   "%d x %.4f + Bestätigung %.2f = %.2f $" % (ECO["setup"], ECO["stencil"], len(ext_fee_types), ECO["ext"],
                                                             ", ".join(ext_fee_types), joints, boards, ECO["joint"],
                                                             ECO["confirm"], eco_fees))
        out.append("  Leiterplatte 2 Lagen: %s = %.2f $" % ("Sonderpreis 5 Stück" if boards <= 5 else
                                                          "Schätzung Flächenanteil %.1f cm2 x %d x %.2f $/m2" % (area_cm2, boards, PCB_M2), pcb))
        tot = parts + tparts + eco_fees + pcb
        out.append("  Summe Economic: %.2f $ je Bestellung, %.2f $ je Platine (ohne Versand, Zoll, Steuer)" % (tot, tot / boards))
        out.append("  Zum Vergleich Standard: %.2f $ Gebühren statt %.2f $" % (std_fees, eco_fees))
        return pl, tl, out, miss + tmiss, tot
    out.append("  Teile SMD %.2f $ (davon Modul siehe Zeile C55371223), von Hand %.2f $" % (parts, tparts))
    out.append("  Standard-Bestückung: Rüsten %.2f + Schablone %.2f + %d Teiletypen x %.2f + %d Lötstellen x %d x %.4f"
               " + Bestätigung %.2f + Verpackung = %.2f $" % (STD["setup"], STD["stencil"], types, STD["feeder"],
                                                          joints, boards, STD["joint"], STD["confirm"], std_fees))
    # Economic kann das Modul nicht bestücken (nur Standard): ohne seine Extended-Gebühr und seine Lötstellen, das Modul
    # wird nach der Lieferung selbst eingelötet. Sein Teilepreis bleibt in der Summe (Kauf bei LCSC).
    ext_ohne = [c for c in ext_fee_types if c != "C55371223"]
    eco_ohne = ECO["setup"] + ECO["stencil"] + ECO["ext"] * len(ext_ohne) + ECO["joint"] * (joints - mod_joints) * boards +         ECO["confirm"]
    out.append("  Economic zum Vergleich, Modul nicht bestückt: Rüsten %.2f + Schablone %.2f + %d Extended-Typen x %.2f"
               " + %d Lötstellen x %d x %.4f + Bestätigung %.2f = %.2f $" % (
                   ECO["setup"], ECO["stencil"], len(ext_ohne), ECO["ext"], joints - mod_joints, boards, ECO["joint"],
                   ECO["confirm"], eco_ohne))
    out.append("  Leiterplatte 4 Lagen, nur Flächenanteil %.1f cm2 x %d x %.2f $/m2 = %.2f $ (Untergrenze, ohne Fixkosten)"
               % (area_cm2, boards, PCB_M2, pcb))
    tot = parts + tparts + std_fees + pcb
    out.append("  Summe Standard: %.2f $ je Bestellung, %.2f $ je Platine (ohne Versand, Zoll, Steuer, "
               "Leiterplatten-Fixkosten)" % (tot, tot / boards))
    out.append("  Mehrkosten Standard gegen Economic ohne Modul: %.2f $ je Bestellung, %.2f $ je Platine; dafür lötet "
               "JLCPCB das Modul (%d Pads, alle unter dem Modul ohne Lötkante: von Hand nur mit Heißluft oder Heizplatte)"
               % (std_fees - eco_ohne, (std_fees - eco_ohne) / boards, mod_joints))
    return pl, tl, out, miss + tmiss, tot


# ------------------------------------------------------------------ Höhen
def step_points(path):
    data = open(path, encoding="utf-8", errors="ignore").read()
    pts = {}
    for m in re.finditer(r"#(\d+)\s*=\s*CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-+0-9.Ee]+)\s*,\s*([-+0-9.Ee]+)"
                         r"\s*,\s*([-+0-9.Ee]+)\s*\)", data):
        pts[m.group(1)] = (float(m.group(2)), float(m.group(3)), float(m.group(4)))
    refs = re.findall(r"VERTEX_POINT\s*\(\s*'[^']*'\s*,\s*#(\d+)", data)
    return [pts[r] for r in refs if r in pts] or list(pts.values())


def model_height(m):
    path = m.m_Filename.replace("${KICAD10_3DMODEL_DIR}", MODEL_DIR).replace("${KIPRJMOD}", HW)
    if not os.path.exists(path):
        return None, path
    if path.endswith(".wrl"):
        boxes = wrl.read_boxes(path)
        return (max(b[5] for b in boxes) if boxes else None), path
    rx, ry, rz = (math.radians(-a) for a in (m.m_Rotation.x, m.m_Rotation.y, m.m_Rotation.z))
    zs = []
    for x, y, z in step_points(path):
        y, z = y * math.cos(rx) - z * math.sin(rx), y * math.sin(rx) + z * math.cos(rx)
        x, z = x * math.cos(ry) + z * math.sin(ry), -x * math.sin(ry) + z * math.cos(ry)
        zs.append(z * m.m_Scale.z + m.m_Offset.z)
    return max(zs), path


def heights(board, limits):
    """Bauhöhe je Teil gegen masse.toml: hinter dem Display (u bis display_u1) 4,5 mm, sonst 4,0 mm, die
    JST-Buchsen 5,5 mm (stecker_hoehe), der Drehgeber ist ausgenommen."""
    lines, problems, rows = [], [], []
    for fp in board.GetFootprints():
        models = list(fp.Models())
        if not models:
            continue
        h, path = model_height(models[0])
        ref = fp.GetReference()
        if h is None:
            problems.append("%s: 3D-Modell fehlt (%s)" % (ref, path))
            continue
        bb = fp.GetBoundingBox(False)
        u_right = pcbnew.ToMM(bb.GetRight()) - OX
        u0_, v0_ = pcbnew.ToMM(bb.GetLeft()) - OX, pcbnew.ToMM(bb.GetTop()) - OY
        v1_ = pcbnew.ToMM(bb.GetBottom()) - OY
        if ref.startswith("SW3"):
            lim, why = None, "Drehgeber"
        elif ref in ("J2", "J5", "J6"):
            lim, why = limits["stecker"], "JST-Buchse"
        elif u_right <= limits["display_u1"]:
            lim, why = limits["display"], "hinter dem Display"
        else:
            lim, why = limits["sonst"], "außerhalb"
        # Sperrbereiche des Gehäuses (masse.toml, sperr_vorderseite): u_min, u_max, v_min, v_max, Höhe
        for su0, su1, sv0, sv1, sh in limits["sperr"]:
            if u0_ < su1 and u_right > su0 and v0_ < sv1 and v1_ > sv0 and (lim is None or sh < lim):
                lim, why = sh, "Sperrbereich Gehäuse"

        rows.append((h, ref, why, lim))
        if lim is not None and h > lim + 1e-6:
            problems.append("%s ist %.2f mm hoch, erlaubt %.1f mm (%s)" % (ref, h, lim, why))
    rows.sort(reverse=True)
    for h, ref, why, lim in rows[:12]:
        lines.append("  %-5s %5.2f mm  %-20s Grenze %s" % (ref, h, why, "-" if lim is None else "%.1f mm" % lim))
    return lines, problems


# ------------------------------------------------------------------ Prüfungen der Bestelldateien
SILK_MIN_W, SILK_MIN_H = 0.15, 1.0
NEEDED = {"F_Cu.gtl": 5000, "B_Cu.gbl": 5000, "F_Mask.gts": 500, "B_Mask.gbs": 500,
          "F_Paste.gtp": 500, "F_Silkscreen.gto": 500, "Edge_Cuts.gm1": 100, "PTH.drl": 100, "NPTH.drl": 50}


def order_file_checks(board, width, height):
    lines, problems = [], []
    if not RUECK:
        NEEDED.update({"In1_Cu": 5000, "In2_Cu": 5000})
    with zipfile.ZipFile(ZIP) as z:
        names = {n: z.getinfo(n).file_size for n in z.namelist()}
        drl = {n: z.read(n).decode("ascii", "replace") for n in names if n.endswith(".drl")}
        bpaste = [z.read(n).decode("ascii", "replace") for n in names if "B_Paste" in n]
    for key, least in NEEDED.items():
        hit = [n for n in names if key in n]
        if not hit or names[hit[0]] < least:
            problems.append("Gerber-Zip: %s fehlt oder ist leer" % key)
    if bpaste and "D03*" in bpaste[0]:

        problems.append("Paste auf der Rückseite, dort wird nichts bestückt")
    holes = {"PTH": 0, "NPTH": 0}
    for n, text in drl.items():
        kind = "NPTH" if "NPTH" in n else "PTH"
        if "METRIC" not in text:
            problems.append("%s ist nicht metrisch" % n)
        holes[kind] += len(re.findall(r"^X-?[0-9.]+Y-?[0-9.]+", text, re.M))
        tools = sorted(float(t) for t in re.findall(r"^T\d+C([0-9.]+)", text, re.M))
        lines.append("%s: metrisch, Werkzeuge %s mm" % (n, ", ".join("%g" % t for t in tools)))
        if tools and tools[0] < (0.5 if kind == "NPTH" else 0.3):
            problems.append("%s: Werkzeug %g mm unter JLCPCBs Minimum" % (n, tools[0]))
    want = {"PTH": 0, "NPTH": 0}
    for fp in board.GetFootprints():
        for p in fp.Pads():
            if p.GetDrillSize().x > 0:
                want["NPTH" if p.GetAttribute() == pcbnew.PAD_ATTRIB_NPTH else "PTH"] += 1
    want["PTH"] += len([t for t in board.GetTracks() if t.GetClass() == "PCB_VIA"])
    lines.append("Löcher in den Bohrdateien: %d durchkontaktiert, %d ohne Hülse (Platine: %d, %d)" % (
        holes["PTH"], holes["NPTH"], want["PTH"], want["NPTH"]))
    if holes != want:
        problems.append("Bohrdateien haben %s Löcher, die Platine %s" % (holes, want))
    ends = {}
    segs = [d for d in board.GetDrawings() if d.GetLayer() == pcbnew.Edge_Cuts]
    for d in segs:
        for q in (d.GetStart(), d.GetEnd()):
            ends[(q.x, q.y)] = ends.get((q.x, q.y), 0) + 1
    closed = bool(segs) and all(v == 2 for v in ends.values())
    bb = board.GetBoardEdgesBoundingBox()
    w, h = pcbnew.ToMM(bb.GetWidth()) - 0.1, pcbnew.ToMM(bb.GetHeight()) - 0.1
    lines.append("Umriss: %d Segmente, %s, %.2f x %.2f mm" % (len(segs), "geschlossen" if closed else "OFFEN", w, h))
    if not closed:
        problems.append("Umriss nicht geschlossen")
    if abs(w - width) > 0.01 or abs(h - height) > 0.01:
        problems.append("Umriss %.2f x %.2f mm, masse.toml verlangt %.2f x %.2f" % (w, h, width, height))
    silk = (pcbnew.F_SilkS, pcbnew.B_SilkS)
    items = [d for d in board.GetDrawings() if d.GetLayer() in silk]
    items += [g for fp in board.GetFootprints() for g in fp.GraphicalItems() if g.GetLayer() in silk]
    items += [f for fp in board.GetFootprints() for f in fp.GetFields() if f.IsVisible() and f.GetLayer() in silk]
    widths, hts, texts = [], [], []
    for it in items:
        if it.GetClass() in ("PCB_TEXT", "PCB_FIELD"):
            hts.append(pcbnew.ToMM(it.GetTextHeight()))
            widths.append(pcbnew.ToMM(it.GetTextThickness()))
            texts.append(it.GetText())
            if "JLCJLC" in it.GetText():
                problems.append("Platzhalter JLCJLCJLCJLC im Druck (JLCPCB druckt seit Mai 2026 keine Nummer)")
        elif it.GetWidth() > 0:
            widths.append(pcbnew.ToMM(it.GetWidth()))
    lines.append("Bestückungsdruck: %d Elemente, dünnste Linie %.2f mm, kleinste Schrift %.2f mm (JLCPCB %.2f, %.1f)"
                 % (len(items), min(widths), min(hts), SILK_MIN_W, SILK_MIN_H))
    if min(widths) < SILK_MIN_W - 1e-6:
        problems.append("Drucklinie %.3f mm, Minimum %.2f" % (min(widths), SILK_MIN_W))
    if min(hts) < SILK_MIN_H - 1e-6:
        problems.append("Druckschrift %.2f mm hoch, Minimum %.1f" % (min(hts), SILK_MIN_H))
    rev_text = "Styr-Waage Rueckplatine rev A" if RUECK else "Styr-Waage rev A"
    if rev_text not in texts:
        problems.append("Revision '%s' fehlt im Druck" % rev_text)
    if not any(re.fullmatch(r"\d{4}-\d{2}-\d{2}", t) for t in texts):
        problems.append("Datum fehlt im Druck")
    if any(it.GetLayer() == pcbnew.B_SilkS for it in items if it.GetClass() in ("PCB_TEXT", "PCB_SHAPE")):
        lines.append("Rückseite: Druck vorhanden")
    # Flächen: jedes Stück berührt ein Via oder Bohrpad seines Netzes, wenigstens ein SMD-Pad oder eine Bahn. Geprüft
    # wird die Überschneidung der Kupferformen, nicht nur die Padmitte (ein Stück am Padrand hängt auch).
    lines_, problems_ = pour_pieces(board)
    return lines + lines_, problems + problems_


def _shape(item, layer):
    ps = pcbnew.SHAPE_POLY_SET()
    item.TransformShapeToPolygon(ps, layer, 0, pcbnew.FromMM(0.005), pcbnew.ERROR_INSIDE)
    return ps


def pour_pieces(board):
    lines, problems = [], []
    for z in board.Zones():
        if z.GetIsRuleArea():
            continue
        net = z.GetNetname()
        for layer in (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu):
            if not z.IsOnLayer(layer):
                continue
            strong, weak = [], []
            for t in board.GetTracks():
                if t.GetNetname() == net and t.IsOnLayer(layer):
                    (strong if t.GetClass() == "PCB_VIA" else weak).append(_shape(t, layer))
            for fp in board.GetFootprints():
                for p in fp.Pads():
                    if p.GetNetname() == net and p.IsOnLayer(layer):
                        (strong if p.GetDrillSize().x > 0 else weak).append(_shape(p, layer))
            polys = z.GetFilledPolysList(layer)
            n = polys.OutlineCount()

            def touches(i, shapes):
                bb = polys.Outline(i).BBox()
                one = pcbnew.SHAPE_POLY_SET()
                one.AddOutline(polys.Outline(i))
                for sh in shapes:
                    if not bb.Intersects(sh.BBox()):
                        continue
                    x = one.CloneDropTriangulation()
                    x.BooleanIntersection(sh)
                    if x.OutlineCount():
                        return True
                return False
            loose = [i for i in range(n) if not touches(i, strong)]
            bare = [i for i in loose if not touches(i, weak)]
            small = min(polys.Outline(i).Area() for i in range(n)) / 1e12 if n else 0
            lines.append("Fläche %-8s (%s): %d Stück(e), kleinstes %.1f mm2, nur an SMD-Pad oder Bahn: %d, ohne Halt: %d"
                         % (z.GetZoneName(), net, n, small, len(loose) - len(bare), len(bare)))
            if not n:
                problems.append("Fläche %s ist leer" % z.GetZoneName())
            if bare:
                problems.append("Fläche %s: %d Stück(e) ohne Pad, Bahn oder Via von %s" % (z.GetZoneName(), len(bare), net))
    return lines, problems



def masse_commit():
    """Letzter Commit von masse.toml und ob die Arbeitskopie davon abweicht; steht in checks.txt."""
    root = os.path.dirname(HW)
    try:
        h = subprocess.run(["git", "log", "-1", "--format=%h", "--", "masse.toml"], cwd=root, capture_output=True,
                           text=True).stdout.strip()
        dirty = subprocess.run(["git", "diff", "--quiet", "HEAD", "--", "masse.toml"], cwd=root).returncode
    except OSError:
        return "git fehlt"
    return "masse.toml aus %s%s" % (h, ", Arbeitskopie geändert" if dirty else "")


def masse_check(board, M):
    """Die Platine passt zum heutigen masse.toml: jedes Teil liegt dort, wo waage_board.py es aus masse.toml
    hinlegen würde (fängt eine Platine ab, die vor einer Änderung an masse.toml gebaut wurde), und die
    Displaystecker in [platine] folgen aus [display]: u = linke Modulkante + kabel40/6_mitte_von_links,
    v = Modulunterkante - 38,85."""
    probs = []
    D, PL = M["display"], M["platine"]
    left, bottom = D["u_mitte"] - D["breite"] / 2, D["v_mitte"] + D["hoehe"] / 2
    for key, want in (("fpc40_u", left + D["kabel40_mitte_von_links"]), ("fpc6_u", left + D["kabel6_mitte_von_links"]),
                      ("fpc40_v", bottom - 38.85), ("fpc6_v", bottom - 38.85)):
        if abs(PL[key] - want) > 0.02:
            probs.append("masse.toml: %s = %.2f, aus [display] folgt %.2f" % (key, PL[key], want))
    import waage_board as WB          # liest masse.toml beim Import selbst
    P = WB.placement()
    for fp in board.GetFootprints():
        ref = fp.GetReference()
        if ref not in P:
            continue
        u, v, rot = P[ref]
        q = fp.GetPosition()
        du, dv = pcbnew.ToMM(q.x) - WB.OX - u, pcbnew.ToMM(q.y) - WB.OY - v
        if math.hypot(du, dv) > 0.01:
            probs.append("%s liegt %.2f mm neben der Lage aus masse.toml (Platine neu bauen)" % (ref, math.hypot(du, dv)))
    return probs


def reset_check(board, RP):
    """Reset-Taster der Rückplatine gegen masse.toml: SW1 liegt bei reset_x und reset_spitze_y (Stößel 2,04 mm vor
    dem Ursprung, um 180 Grad gedreht), die Spitze endet 0,5 bis 1,5 mm vor der Innenseite der Rückwand (0,3 mm
    hinter y_min), reset_z ist Platinenoberseite + 1,7 mm (Achse des Stößels, Datenblatt SKRTLAE010), und die
    Achse liegt mindestens 12 mm neben der Buchse. Gibt Textzeile und Probleme zurück."""
    probs = []
    sw = board.FindFootprintByReference("SW1")
    q = sw.GetPosition()
    x, y = pcbnew.ToMM(q.x), pcbnew.ToMM(q.y) - 160.0          # OY der Rückplatine
    tip = y - 2.04
    wall = RP["y_min"] - 0.3
    if math.hypot(x - RP["reset_x"], tip - RP["reset_spitze_y"]) > 0.01 or             abs(sw.GetOrientationDegrees() % 360 - 180) > 0.01:
        probs.append("SW1 liegt nicht bei reset_x / reset_spitze_y aus masse.toml (Platine neu bauen)")
    if not 0.5 <= tip - wall <= 1.5:
        probs.append("Stößel endet %.2f mm vor der Rückwand, verlangt 0,5 bis 1,5" % (tip - wall))
    z = RP["unterseite_z"] + RP["dicke"] + 1.7
    if abs(RP["reset_z"] - z) > 0.01:
        probs.append("reset_z = %.2f, aus Platine und Taster folgt %.2f" % (RP["reset_z"], z))
    if abs(RP["reset_x"] - RP["buchse_x"]) < 12.0:
        probs.append("Reset-Taster nur %.1f mm neben der Buchse" % abs(RP["reset_x"] - RP["buchse_x"]))
    line = "Reset-Taster SW1: Achse x = %.2f, z = %.2f, Spitze y = %.2f, %.2f mm vor der Rückwand, %.1f mm neben "         "der Buchse: %s" % (x, z, tip, tip - wall, abs(x - RP["buchse_x"]), "; ".join(probs) if probs else "ok")
    return line, probs


def gnda_tie_check(board):
    """GNDA darf GND nur über R60 berühren: kein Teil außer R60 hat Pads an beiden Netzen."""
    probs = []
    for fp in board.GetFootprints():
        nets = {p.GetNetname() for p in fp.Pads()}
        if {"GND", "GNDA"} <= nets and fp.GetReference() != "R60":
            probs.append("%s verbindet GND und GNDA" % fp.GetReference())
    return probs


# ------------------------------------------------------------------ main
def main():
    import tomllib
    M = tomllib.load(open(os.path.join(os.path.dirname(HW), "masse.toml"), "rb"))
    PL = M["platine"]
    if RUECK:
        RP = M["rueckplatine"]
        width, height = RP["x_max"] - RP["x_min"], RP["y_max"] - RP["lasche_y_min"]
        limits = {"display": RP["freiraum_oben"], "sonst": RP["freiraum_oben"], "stecker": RP["freiraum_oben"],
                  "display_u1": -1e9, "sperr": []}
    else:
        width, height = PL["u_max"] - PL["u_min"], PL["v_max"] - PL["v_min"]
        disp_u1 = M["display"]["u_mitte"] + M["display"]["breite"] / 2
        limits = {"display": 4.5, "sonst": PL["hoehe_bauteile_max"], "stecker": PL["stecker_hoehe"],
                  "display_u1": disp_u1, "sperr": PL.get("sperr_vorderseite", [])}


    files = export()
    board = pcbnew.LoadBoard(PCB)
    cpl, unknown = write_cpl(board)
    smd = groups(board, assembled)
    tht = groups(board, lambda fp: not assembled(fp))
    write_csv(BOM, smd, ["Comment", "Designator", "Footprint", "LCSC Part #"])
    write_csv(THT, tht, ["Comment", "Designator", "Footprint", "LCSC Part #", "qty"])

    out = ["Styr-Waage %s rev A, Fertigungsprüfungen (scripts/waage_fab.py%s)" % (
        "Rückplatine" if RUECK else "Hauptplatine", " --rueck" if RUECK else ""), ""]
    out.append("Gerber-Zip: %d Dateien: %s" % (len(files), ", ".join(files)))
    out.append("CPL-Zeilen: %d (%s)" % (len(cpl), "alle oben" if all(r["Layer"] == "Top" for r in cpl) else "BEIDE SEITEN"))
    out.append("BOM-Zeilen (von JLCPCB bestückt): %d, Teile %d" % (len(smd), sum(r["qty"] for r in smd)))
    out.append("Von Hand: %d Zeilen, %d Teile: %s" % (len(tht), sum(r["qty"] for r in tht),
                                                     "; ".join("%s %s %s" % (r["Designator"], r["Comment"], r["LCSC Part #"]) for r in tht)))
    nolcsc = [r["Designator"] for r in smd + tht if not r["LCSC Part #"]]
    out.append("Zeilen ohne LCSC-Nummer: %s" % (nolcsc or "keine"))
    out.append("CPL-Teile ohne JLCPCB-Korrektur: %s" % (", ".join(unknown) or "keine"))
    bom_refs = {d for r in smd for d in r["Designator"].split(",")}
    cpl_refs = {r["Designator"] for r in cpl}
    if bom_refs != cpl_refs:
        out.append("BOM und CPL weichen ab: %s" % sorted(bom_refs ^ cpl_refs))

    joints = sum(len([p for p in fp.Pads() if p.GetNumber() and p.GetDrillSize().x == 0])
                 for fp in board.GetFootprints() if assembled(fp))
    u1 = None if RUECK else board.FindFootprintByReference("U1")
    mod_joints = len({p.GetNumber() for p in u1.Pads() if p.GetNumber() and p.GetDrillSize().x == 0}) if u1 else 0
    area = width * height / 100.0
    if not RUECK:                       # JLCPCB berechnet den ganzen Nutzen mit seinen Rändern
        area = width * (height + N_SCHLITZ_OBEN + N_SCHLITZ_UNTEN + 2 * N_RAND) / 100.0
    if RUECK:
        area = (width * (RP["y_max"] - RP["y_min"]) + (RP["lasche_x"][1] - RP["lasche_x"][0]) *
                (RP["y_min"] - RP["lasche_y_min"])) / 100.0
    problems = []
    totals = {}
    for boards in (5, 100):
        pl, tl, ol, miss, tot = order_cost(smd, tht, joints, area, boards, mod_joints)
        totals[boards] = tot
        out.append("")
        out.append("Kosten für %d Platinen (Teilepreis der Staffel für Platinen x Menge x 1,1, JLCPCB-API, fab/jlc_parts):"
                   % boards)
        out.append(" SMD:")
        out += pl
        out.append(" von Hand:")
        out += tl
        out += ol
        problems += ["keine Preisdaten: %s" % m for m in miss]
        short = [l for l in pl + tl if "ZU WENIG" in l]
        if short and boards == 5:
            problems += ["Bestand reicht nicht für 5 Platinen: %s" % l.split()[0] for l in short]
        elif short:
            out.append("  Bestand reicht nicht für %d Platinen: %s" % (boards, ", ".join(l.split()[0] for l in short)))

    hl, hp = heights(board, limits)
    out.append("")
    out.append("Bauhöhen (3D-Modell über der Platine) und Grenzen aus masse.toml:")
    out += hl
    if RUECK:
        ol, op = order_file_checks(board, width, height)
    else:
        # Gerber und Bohrdateien kommen vom Nutzen: gegen ihn prüfen, die Platine selbst gegen masse.toml
        pboard = pcbnew.LoadBoard(NUTZEN)
        pw = width
        ph = height + N_SCHLITZ_OBEN + N_SCHLITZ_UNTEN + 2 * N_RAND
        ol, op = order_file_checks(pboard, pw, ph)
        bb = board.GetBoardEdgesBoundingBox()
        bw, bh = pcbnew.ToMM(bb.GetWidth()) - 0.1, pcbnew.ToMM(bb.GetHeight()) - 0.1
        ol.insert(0, "Nutzen %.1f x %.1f mm (Platine %.2f x %.2f mm, Ränder oben und unten %.0f mm, Schlitz oben "
                     "%.0f mm, unten %.0f mm, Stege oben %d, unten %d)" % (pw, ph, bw, bh, N_RAND, N_SCHLITZ_OBEN,
                                                                     N_SCHLITZ_UNTEN, len(N_STEGE_OBEN),
                                                                     len(N_STEGE_UNTEN)))
        if abs(bw - width) > 0.01 or abs(bh - height) > 0.01:
            op.append("Platine %.2f x %.2f mm, masse.toml verlangt %.2f x %.2f" % (bw, bh, width, height))
        if pw < 70 or ph < 70:
            op.append("Nutzen %.1f x %.1f mm unter JLCPCBs 70 x 70 mm für Standard-Bestückung" % (pw, ph))
    out.append("")
    out += ol
    tie = [] if RUECK else gnda_tie_check(board)
    if RUECK:
        line, tie = reset_check(board, RP)
        out.append(line)
    if not RUECK:
        out.append("GNDA-Verbindung zu GND: nur R60%s" % ("" if not tie else " NICHT: " + "; ".join(tie)))
        mc = masse_check(board, M)
        tie += mc
        out.append("Lagen und Displaystecker gegen masse.toml (%s): %s" % (masse_commit(), "; ".join(mc) if mc else "ok"))
    problems += hp + op + tie + ["CPL: keine JLCPCB-Korrektur für %s" % u for u in unknown] + \
        ["keine LCSC-Nummer: %s" % n for n in nolcsc]
    if bom_refs != cpl_refs:
        problems.append("BOM und CPL weichen ab")
    out.append("")
    out.append("PROBLEMS: %s" % ("; ".join(problems) if problems else "none"))
    open(CHECKS, "w", encoding="utf-8").write("\n".join(out) + "\n")
    print("\n".join(out))
    fit = subprocess.run([sys.executable, os.path.join(HERE, "checks", "jlc_fit.py")] +
                         [a for a in sys.argv[1:] if a in ("--derive", "--rueck")])
    return 1 if problems or fit.returncode else 0


if __name__ == "__main__":
    if "--nutzen" in sys.argv:
        make_panel()
        sys.exit(0)
    sys.exit(main())
