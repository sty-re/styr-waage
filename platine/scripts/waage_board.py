"""styr-waage.kicad_pcb aus der Netzliste: Umriss, Löcher, Lagen, Platzierung, Sperrflächen, Flächen, Druck.

  "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts/waage_board.py

Liest styr-waage.net (kicad-cli sch export netlist) und ../masse.toml. Umriss, Löcher und die Lage von
Displaysteckern, Drehgeber, Modul, Kabelstecker zur Rückplatine und Wiegezellenbuchse kommen aus masse.toml, Abschnitt
[platine] und [drehgeber]. Alle übrigen Teile, Testpunkte, die Analogfläche und der Titel hängen relativ an
diesen Ankern; ändert das Gehäuse eine Lage in masse.toml, genügt ein neuer Lauf von waage_board.py und route.py.
Die Leiterbahnen legt scripts/route.py.

Koordinaten im Skript sind die der Front aus masse.toml: u nach rechts, v nach unten (die Schräge
hinab), in mm. Die Bestückungsseite zeigt zur Front, KiCads Draufsicht ist also der Blick von vorn
durch die Front auf die Platine, ohne Spiegelung. Auf der KiCad-Seite liegt die Platine bei (OX, OY).
"""
import math
import re
import os
import sys
import tomllib

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from sexp import parse, children, child  # noqa: E402
import waage_sch as S  # noqa: E402

NETLIST = os.path.join(HW, "styr-waage.net")
OUT = os.path.join(HW, "styr-waage.kicad_pcb")
KICAD_FP = r"C:\Program Files\KiCad\10.0\share\kicad\footprints"
REV, REV_DATE = "A", "2026-12-18"

M = tomllib.load(open(os.path.join(os.path.dirname(HW), "masse.toml"), "rb"))
PL = M["platine"]
U0, U1, V0, V1 = PL["u_min"], PL["u_max"], PL["v_min"], PL["v_max"]
OX, OY = 100.0, 20.0                       # Platine auf der KiCad-Seite: x = OX + u, y = OY + v
HOLES = [tuple(h) for h in PL["loecher"]]
HOLE_KEEPOUT_R = 3.5                       # Kopf M3 ISO 14583 Ø 5,7 mm plus Rand
DISPLAY_U = (M["display"]["u_mitte"] - M["display"]["breite"] / 2, M["display"]["u_mitte"] + M["display"]["breite"] / 2)

mm = pcbnew.FromMM
SILK_MIN_W = 0.15


def V(u, v):
    return pcbnew.VECTOR2I(mm(OX + u), mm(OY + v))


# ----------------------------------------------------------------------------- feste Lagen aus masse.toml
# Modul: Mitte bei modul_u, Antenne über die Oberkante. Die Platinenkante liegt 12,05 mm über der Padfeldmitte
# (Datenblatt S. 67: Antennenbereich ab 12,0; Kante der oberen Pads bei 11,7, also 0,35 mm Kupfer zur Kante).
MOD_U = PL["modul_u"]
MOD_V = V0 + 12.05
# FPC-Stecker: (fpc_u, fpc_v) ist die Mitte der Padreihe; die Padreihe liegt im Footprint 1,625 (40P) bzw.
# 1,54 mm (6P) über dem Ursprung, die Öffnung zeigt nach +v (die Kabel kommen von unten).
FPC40 = (PL["fpc40_u"], PL["fpc40_v"] + 1.625)
FPC6 = (PL["fpc6_u"], PL["fpc6_v"] + 1.54)
ENC = (M["drehgeber"]["u"], M["drehgeber"]["v"])
# Kabel zur Rückplatine: FFC-Stecker 24P an der Unterkante, Öffnung nach unten (Footprint ungedreht, Pad 1 links).
# Die Öffnung (Footprint y = 3,5) liegt 0,6 mm innerhalb der Kante bei v_max; u = kabel_rueck_u aus masse.toml.
J_KABEL = (PL["kabel_rueck_u"], V1 - 0.6 - 3.5)
# JST PH liegend: Steckseite (Fab-Umriss y = 4,4) bei v = 55,5, die Haltepads (bis y = 4,6) 0,3 mm vor der Kante
PH_V = V1 - 0.3 - 4.6
J_WZ = (PL["stecker_wiegezelle_u"], PH_V)
# Lautsprecherbuchse J6, JST PH 2-polig liegend wie J5, rechts daneben und außerhalb des Displays
J_SPK = (PL["stecker_lautsprecher_u"], PH_V)


# Testpunkte: (u, v, Lage der Beschriftung relativ zum Pad (du, dv), Ausrichtung), je an einem Anker
mu, mv = MOD_U, MOD_V
fx, fy = FPC40
wx, wy = J_WZ
kx, ky = J_KABEL
TP_AT = {
    "VSYS": (mu + 7.5, mv + 23.0, (-1.4, 0), "right"), "3V3": (mu - 32.4, mv - 9.45, (-1.4, 0), "right"),

    "3V3A": (wx - 12.6, wy - 6.9, (0, -1.8), None), "LED+": (fx - 5.6, fy - 20.4, (0, -1.8), None),
    "GND1": (mu - 32.4, mv - 6.05, (-1.4, 0), "right"), "GND2": (fx - 2.2, fy - 20.4, (0, -1.8), None),
    "TX": (mu + 15.6, mv - 9.85, (0, 1.8), None), "RX": (mu + 15.6, mv - 5.85, (0, 1.8), None),
    "EN": (mu - 32.4, mv - 2.65, (-1.4, 0), "right"), "BOOT": (mu - 32.4, mv + 0.75, (-1.4, 0), "right"),
    "SCLK": (wx - 5, wy - 21.1, (-1.4, 0), "right"), "DOUT": (wx - 5, wy - 17.9, (-1.4, 0), "right"),
    "E+": (wx - 8.6, wy - 4.5, (1.4, 0), "left"), "GNDA": (wx - 12.6, wy - 4.1, (-1.4, 0), "right")}


def tp_key(i):
    label = S.TEST_PADS[i][1]
    if label == "GND":
        return "GND%d" % (1 + sum(1 for n, l in S.TEST_PADS[:i] if l == "GND"))
    return label


def placement():
    P = {}
    # Jede Gruppe hängt an ihrem Anker aus masse.toml und wandert mit ihm: Modul, 40- und 6-poliger
    # Displaystecker, Drehgeber, Wiegezellenbuchse
    mu, mv = MOD_U, MOD_V
    fx, fy = FPC40
    tx, ty = FPC6
    ex, ey = ENC
    wx, wy = J_WZ
    P["U1"] = (mu, mv, 0)
    P["J3"] = FPC40 + (0,)
    P["J4"] = FPC6 + (0,)
    P["SW3"] = ENC + (0,)
    P["J1"] = J_KABEL + (0,)
    P["C2"] = (J_KABEL[0] - 7.0, J_KABEL[1] - 5.7, 0)         # SYS am Kabelstecker (Pins 1, 2 links)
    P["R78"] = (J_KABEL[0] - 10.0, J_KABEL[1] - 4.5, 180)       # 470 Ohm direkt an Pad 3 (RST_KABEL zu CHIP_EN)
    P["J5"] = J_WZ + (0,)
    # Verstärker über der Lautsprecherbuchse, um 270 Grad gedreht: OUTP/OUTN unten zu J6 (3 mm), VDD links mit
    # 22 uF und 100 nF, I2S rechts zum Modul, GAIN und SD oben. Rückstrom über In1 nach rechts zum Kabelstecker,
    # nicht am Analogteil vorbei.
    sx, sy = J_SPK
    P["J6"] = J_SPK + (0,)
    P["U10"] = (sx + 0.5, sy - 9.1, 270)
    P["C42"] = (sx - 2.2, sy - 8.8, 270)          # SYS_AMP oben, GND unten zum festen Via (fixed_tracks)
    P["C41"] = (sx - 3.7, sy - 8.8, 270)
    P["R75"] = (sx - 3.5, sy - 12.5, 270)         # SYS oben, SYS_AMP unten zu den Kondensatoren
    P["R76"] = (sx + 1.9, sy - 12.3, 90)
    P["C43"] = (sx - 0.3, sy - 12.3, 90)
    P["R77"] = (sx - 0.3, sy - 14.3, 90)
    for i, (x, y) in enumerate(HOLES):
        P["H%d" % (i + 1)] = (x, y, 0)
    for i in range(len(S.TEST_PADS)):
        u, v, _, _ = TP_AT[tp_key(i)]
        P["TP%d" % (i + 1)] = (u, v, 0)

    # --- Rechner: Abblockung am 3V3 (Pads 3/4 links oben), EN mit Wächter, Taster und Status-LED links
    P["C12"] = (mu - 13.6, mv - 8.15, 90)
    P["C13"] = (mu - 12, mv - 8.35, 90)
    P["U7"] = (mu - 17.4, mv - 4.65, 0)
    P["C15"] = (mu - 20.2, mv - 4.65, 90)
    P["R70"] = (mu - 15.6, mv - 8.15, 90)                     # Messbrücke Modul, zwischen Wandler und C12
    P["R12"] = (mu - 14.1, mv - 5.45, 0)
    P["C14"] = (mu - 14.1, mv - 3.95, 0)
    P["SW1"] = (mu - 25.5, mv - 6.65, 0)
    P["SW2"] = (mu - 25.5, mv + 1.55, 0)
    P["D6"] = (mu - 32.4, mv + 4.55, 0)
    P["R17"] = (mu - 32.4, mv + 6.15, 0)
    P["C16"] = (mu + 14.4, mv + 1.75, 0)                                  # 100 nF am ADC-Pin VBAT_ADC (Pad 58)
    # Strapping, UART rechts vom Modul (Pads 68-71 bei u = mu + 10,3)

    P["R13"] = (mu + 12.4, mv - 9.65, 180)                    # 3V3-Pad außen, dort Platz für das Via zur Fläche
    P["R14"] = (mu + 12.4, mv - 8.45, 180)
    P["R16"] = (mu + 12.4, mv - 6.85, 0)
    P["R15"] = (mu + 9.2, mv + 13.35, 90)
    # Serienwiderstände der Displayleitungen, zweireihig am Modul: links (B3..R3, Pads 14-25), unten (R4..R7,
    # Pads 42-45), rechts (PCLK, DE, HSYNC, VSYNC, Pads 51, 53-55)
    order = list(S.LCD_IO)
    for i, sig in enumerate(["B3", "B4", "B5", "B6", "B7", "G2", "G3", "G4", "G5", "G6", "G7", "R3"]):
        pad = 14 + i
        v = mv - (10.2 - (pad - 1) * 0.85)
        P["R%d" % (30 + order.index(sig))] = (mu - 12.9 - (2.0 if i % 2 else 0.0), v, 0)
    for sig, pad in (("R4", 42), ("R5", 43), ("R6", 44), ("R7", 45)):
        P["R%d" % (30 + order.index(sig))] = (mu - 8.925 + (pad - 26) * 0.85, mv + 13.3 + (2.0 if pad % 2 else 0.0), 90)
    for sig, pad in (("PCLK", 51), ("DE", 53), ("HSYNC", 54), ("VSYNC", 55)):
        v = mv - (-10.2 + (pad - 48) * 0.85)
        P["R%d" % (30 + order.index(sig))] = (mu + 12.4 + (2.0 if pad % 2 else 0.0), v, 0)

    # 3,3-V-Abwärtswandler und Einschalten unter dem Modul, rechts vom Drehgeber, über dem Kabelstecker.
    # In u am Drehgeber (rechte Kante des Gehäuses bei ex + 7), in v am Modul.
    bx, by = ex + 11.9, mv + 21.0
    P["U5"] = (bx, by, 180)                                    # SW (Pin 3) oben rechts, zur Spule
    P["C7"] = (bx - 3.2, by + 0.2, 90)
    P["L1"] = (bx + 4.6, by + 0.4, 0)
    P["C8"] = (bx + 4.6, by + 4.4, 0)
    P["R9"] = (bx, by - 2.8, 0)
    P["R10"] = (bx, by + 2.4, 0)
    # Einschalten: obere Reihe unter den Display-Widerständen am Modul, untere Reihe über dem Kabelstecker links
    # vom Loch rechts unten
    qx, qy = ex + 21.4, mv + 18.0
    P["Q2"] = (qx, qy, 0)
    P["D2"] = (qx + 3.2, qy + 0.4, 90)
    P["D3"] = (qx + 5.2, qy + 0.4, 90)
    P["R7"] = (qx + 7.0, qy + 0.4, 90)
    P["C6"] = (qx + 8.4, qy + 0.4, 90)
    P["D7"] = (ex + 15.9, mv + 15.3, 0)                       # VBUS_DET an EN_3V3, unter dem Modul
    P["R8"] = (qx - 2.4, qy + 7.0, 90)
    P["C5"] = (qx - 1.4, qy + 8.75, 0)
    P["R74"] = (mu - 17.4, mv + 0.3, 0)                       # SYS zu SYS_S
    P["D4"] = (qx + 1.4, qy + 8.75, 0)
    P["R6"] = (qx + 3.6, qy + 8.75, 90)

    # Drehgeber-Entprellung: A links, B rechts neben dem Gehäuse
    P["R23"] = (ex - 8.4, ey - 6.85, 90)
    P["R25"] = (ex - 9.5, ey - 6.85, 90)
    P["C17"] = (ex - 9, ey - 9.65, 0)
    P["R24"] = (ex + 8.6, ey - 5.4, 90)
    P["R26"] = (ex + 9.8, ey - 5.4, 90)
    P["C18"] = (ex + 11.0, ey - 5.4, 90)

    # --- Hintergrundlicht links oben, über dem linken Ende des 40-poligen Steckers (LED-Pins)
    P["L2"] = (fx - 12.3, fy - 15.125, 270)                   # SW-Pad unten, direkt über U6 Pin 1
    P["D5"] = (fx - 7.9, fy - 15.225, 270)                    # Anode unten, auf Höhe des SW-Pads von L2
    P["U6"] = (fx - 12.8, fy - 10.025, 0)
    P["C9"] = (fx - 10.2, fy - 9.225, 90)
    P["C10"] = (fx - 7.9, fy - 8.725, 90)
    P["C11"] = (fx - 5.8, fy - 8.725, 90)
    P["C40"] = (fx - 3.7, fy - 8.725, 90)
    P["R11"] = (fx - 12.8, fy - 6.825, 90)
    # Schalter der Panel-Logik über dem 40-poligen Stecker
    P["Q5"] = (fx, fy - 16.625, 0)
    P["R68"] = (fx, fy - 14.025, 0)
    P["R73"] = (fx - 2.4, fy - 14.025, 0)                     # Gate-RC für sanften Anlauf
    P["C38"] = (fx + 2.4, fy - 14.025, 0)
    P["R71"] = (fx + 3.0, fy - 16.625, 90)                    # Messbrücke Panel-Logik
    # Displayversorgung links neben dem Stecker

    P["C19"] = (fx - 13.8, fy - 2.025, 90)
    P["C20"] = (fx - 13.8, fy + 0.775, 90)
    P["R50"] = (tx - 9, ty - 6.54, 90)
    # Touch: Pull-ups über dem 6-poligen Stecker
    for ref, dx in (("C21", -4.2), ("R51", -2.6), ("R52", -1.4), ("R53", 1.4), ("R54", 2.6)):
        P[ref] = (tx + dx, ty - 5.2, 90)

    # --- Wandler bei der Wiegezellenbuchse, außerhalb des Displays
    P["U9"] = (wx, wy - 15.8, 90)          # CS1237: unten von links REFIN, GND, AINN, AINP
    P["C32"] = (wx - 2, wy - 20.7, 0)
    P["R61"] = (wx + 3.6, wy - 21.1, 0)
    P["R62"] = (wx + 3.6, wy - 19.9, 0)
    P["C37"] = (wx - 2, wy - 10.9, 0)
    P["C35"] = (wx + 0.3, wy - 10.8, 90)
    P["C36"] = (wx + 2.6, wy - 10.9, 0)
    P["R65"] = (wx - 2, wy - 8.5, 90)         # S- (Pin 2, u 35) -> AINN
    P["R64"] = (wx, wy - 8.5, 90)         # S+ (Pin 3, u 37) -> AINP
    P["Q4"] = (wx - 6.4, wy - 9.9, 0)
    P["R63"] = (wx - 6.4, wy - 12.5, 0)
    P["C33"] = (wx - 8.4, wy - 7.1, 90)
    P["C34"] = (wx - 7.2, wy - 7.1, 90)
    P["U8"] = (wx - 10.4, wy - 13.9, 0)           # RT9080 analog
    P["C30"] = (wx - 13.2, wy - 13.9, 90)
    P["R72"] = (wx - 13.2, wy - 17.9, 90)                     # Messbrücke Wandler (SYS zum RT9080)
    P["C31"] = (wx - 10.4, wy - 10.7, 0)
    P["R60"] = (wx - 13.6, wy - 10.5, 0)          # der eine Massepunkt GNDA-GND
    return P


# ----------------------------------------------------------------------------- Netzliste und Footprints
def read_netlist():
    # kicad-cli schreibt den absoluten Pfad des Schaltplans in die Netzliste; im Repo steht nur der Dateiname
    text = open(NETLIST, encoding="utf-8").read()
    clean = re.sub(r'\(source "[^"]*[\\/]([^"\\/]+\.kicad_sch)"\)', r'(source "\1")', text)
    if clean != text:
        open(NETLIST, "w", encoding="utf-8", newline="").write(clean)
    n = parse(clean)
    comps = []
    for c in children(child(n, "components"), "comp"):
        fields = {}
        for f_ in children(child(c, "fields") or [], "field"):
            fields[str(child(f_, "name")[1])] = str(f_[2]) if len(f_) > 2 else ""
        sheet = child(c, "sheetpath")
        comps.append(dict(ref=str(child(c, "ref")[1]), value=str(child(c, "value")[1]),
                          footprint=str(child(c, "footprint")[1]), fields=fields,
                          sheet_tstamps=str(child(sheet, "tstamps")[1]), tstamp=str(child(c, "tstamps")[1])))
    nets = []
    for net in children(child(n, "nets"), "net"):
        name = str(child(net, "name")[1])
        nodes = [(str(child(x, "ref")[1]), str(child(x, "pin")[1])) for x in children(net, "node")]
        nets.append((name, nodes))
    return comps, nets


def lib_path(nick):
    if nick == "StyrWaage":
        return os.path.join(HW, "lib", "StyrWaage.pretty")
    return os.path.join(KICAD_FP, nick + ".pretty")


def load_footprint(c):
    nick, name = c["footprint"].split(":", 1)
    fp = pcbnew.FootprintLoad(lib_path(nick), name)
    if fp is None:
        raise SystemExit("Footprint fehlt: " + c["footprint"])
    fp.SetFPID(pcbnew.LIB_ID(nick, name))
    fp.SetReference(c["ref"])
    fp.SetPath(pcbnew.KIID_PATH(c["sheet_tstamps"].rstrip("/") + "/" + c["tstamp"]))
    fp.SetValue(c["value"])
    for fname, fval in c["fields"].items():
        if fname in ("Footprint",):
            continue
        fp.SetField(fname, fval)
    for field in fp.GetFields():
        if field.GetName() != "Reference":
            field.SetLayer(pcbnew.F_Fab)
            field.SetVisible(False)
    for g in fp.GraphicalItems():
        if g.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS) and g.GetClass() == "PCB_SHAPE" and \
                0 < g.GetWidth() < mm(SILK_MIN_W):
            g.SetWidth(mm(SILK_MIN_W))
    fp.Reference().SetLayer(pcbnew.F_Fab)
    fp.Reference().SetTextSize(pcbnew.VECTOR2I(mm(0.5), mm(0.5)))
    fp.Reference().SetTextThickness(mm(0.08))
    return fp


# ----------------------------------------------------------------------------- Zeichenhilfen
def add_line(board, x1, y1, x2, y2, layer=pcbnew.F_SilkS, width=0.15):
    s = pcbnew.PCB_SHAPE(board)
    s.SetShape(pcbnew.SHAPE_T_SEGMENT)
    s.SetStart(V(x1, y1))
    s.SetEnd(V(x2, y2))
    s.SetLayer(layer)
    s.SetWidth(mm(width))
    board.Add(s)
    return s


def add_text(board, text, x, y, layer=pcbnew.F_SilkS, size=1.0, thick=0.15, angle=0, justify=None, bold=False):
    t = pcbnew.PCB_TEXT(board)
    t.SetText(text)
    t.SetPosition(V(x, y))
    t.SetLayer(layer)
    t.SetTextSize(pcbnew.VECTOR2I(mm(size), mm(size)))
    t.SetTextThickness(mm(thick))
    t.SetTextAngleDegrees(angle)
    t.SetBold(bold)
    if justify == "left":
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT)
    elif justify == "right":
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_RIGHT)
    board.Add(t)
    return t


def lset(*layers):
    ls = pcbnew.LSET()
    for l_ in layers:
        ls.addLayer(l_)
    return ls


def add_zone(board, layers, pts, net, name, priority=0, clearance=0.3, solid=False):
    z = pcbnew.ZONE(board)
    z.SetLayerSet(lset(*layers))
    o = z.Outline()
    o.NewOutline()
    for x, y in pts:
        o.Append(V(x, y))
    z.SetNet(net)
    z.SetAssignedPriority(priority)
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL if solid else pcbnew.ZONE_CONNECTION_THERMAL)
    z.SetLocalClearance(mm(clearance))
    z.SetMinThickness(mm(0.25))
    z.SetThermalReliefGap(mm(0.35))
    z.SetThermalReliefSpokeWidth(mm(0.4))
    z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
    z.SetZoneName(name)
    board.Add(z)
    return z


ALL_CU = (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu)


def add_keepout(board, pts, name, layers=ALL_CU, tracks=True, vias=True, fill=True, footprints=False):
    z = pcbnew.ZONE(board)
    z.SetLayerSet(lset(*layers))
    o = z.Outline()
    o.NewOutline()
    for x, y in pts:
        o.Append(V(x, y))
    z.SetIsRuleArea(True)
    z.SetDoNotAllowTracks(tracks)
    z.SetDoNotAllowVias(vias)
    z.SetDoNotAllowZoneFills(fill)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(footprints)
    z.SetZoneName(name)
    board.Add(z)


def circle(x, y, r, n=32):
    return [(x + r * math.cos(2 * math.pi * i / n), y + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def rect(u0, v0, u1, v1):
    return [(u0, v0), (u1, v0), (u1, v1), (u0, v1)]


OUTLINE = rect(U0, V0, U1, V1)

# Analogteil (Wandler, Analogregler, Buchse): eigene GNDA-Fläche auf den Außenlagen
ANALOG_AREA = [(wx - 15.0, wy - 21.9), (wx + 4.6, wy - 21.9), (wx + 4.6, wy - 6.5), (wx + 7.3, wy - 6.5),
               (wx + 7.3, V1 - 0.6), (wx - 15.0, V1 - 0.6)]
# Kabelbereiche unter den FPC-Steckern: die Kabel liegen dort auf, keine Bauteile
CABLE40 = rect(FPC40[0] - 10.75, FPC40[1] + 3.9, FPC40[0] + 10.75, V1)
CABLE6 = rect(FPC6[0] - 4.0, FPC6[1] + 3.9, FPC6[0] + 4.0, V1)



# ----------------------------------------------------------------------------- Bestückungsdruck
def silkscreen(board, P):
    T = add_text
    # Titel mit Revision und Datum, hinter dem Display (dort ist Platz)
    T(board, "Styr-Waage rev A", FPC6[0] + 11.0, V1 - 8.4, size=1.5, thick=0.22, justify="left", bold=True)
    T(board, REV_DATE, FPC6[0] + 11.0, V1 - 5.8, size=1.0, thick=0.15, justify="left")
    # Kabel zur Rückplatine: Kabelpin 1 und 24 an den Enden (Steckerpad p = Kabelpin p)
    kx, ky = J_KABEL
    T(board, "1", kx - 11.5, ky - 3.4, size=1.0, thick=0.15)
    T(board, "24", kx + 11.5, ky - 3.4, size=1.0, thick=0.15)
    # Kabellage (README, Kabel zur Rückplatine): Kontakte des Kabels zeigen hier zur Platine
    T(board, "KONTAKTE ZUR PLATINE", kx - 0.5, ky - 3.4, size=1.0, thick=0.15)


    # Wiegezelle: Aderfunktion über jedem Pin
    wx, wy = J_WZ
    for pin, role in S.WZ_ROLES:
        T(board, role, wx - 4.0 + (pin - 1) * 2.0, wy - 5.6, size=1.0, thick=0.15)
    T(board, "WIEGEZELLE", wx, wy - 7.0, size=1.0, thick=0.15)
    sx, sy = J_SPK
    T(board, "LAUTSPRECHER", sx - 0.3, sy - 5.7, size=1.0, thick=0.15)
    # Display: Kabelpin 1 und 40 an den Enden des 40-poligen Steckers, Pin 1 und 6 am Touchstecker
    fx, fy = FPC40
    T(board, "1", fx - 9.75, fy + 4.6, size=1.0, thick=0.15)
    T(board, "40", fx + 9.75, fy + 4.6, size=1.0, thick=0.15)
    T(board, "DISPLAY", fx, fy + 4.6, size=1.0, thick=0.15)
    tx, ty = FPC6
    T(board, "1", tx - 2.5, ty + 4.6, size=1.0, thick=0.15)
    T(board, "6", tx + 2.5, ty + 4.6, size=1.0, thick=0.15)
    T(board, "TOUCH", tx, ty + 6.0, size=1.0, thick=0.15)
    for ref, label, dy in (("SW1", "RESET", -3.6), ("SW2", "BOOT", 3.6)):
        x, y, _ = P[ref]
        T(board, label, x, y + dy, size=1.0, thick=0.15)
    x, y, _ = P["D6"]
    T(board, "LED", x - 1.6, y, size=1.0, thick=0.15, justify="right")
    for i, (net, label) in enumerate(S.TEST_PADS):
        x, y, _ = P["TP%d" % (i + 1)]
        _, _, (du, dv), just = TP_AT[tp_key(i)]
        T(board, label, x + du, y + dv, size=1.0, thick=0.15, justify=just)


def add_pours(board):
    """Flächen, die route.py vor dem Routen entfernt und danach wieder anlegt: Außenlagen GND, im Analogteil
    GNDA (höhere Priorität). In1 (GND) und In2 (3V3) legt build() an, sie bleiben beim Routen stehen."""
    gnd, gnda = board.FindNet("GND"), board.FindNet("GNDA")
    for layer, nm in ((pcbnew.F_Cu, "GND_F"), (pcbnew.B_Cu, "GND_B")):
        add_zone(board, (layer,), OUTLINE, gnd, nm, priority=0)
        add_zone(board, (layer,), ANALOG_AREA, gnda, nm.replace("GND", "GNDA"), priority=2)


def pad_xy(board, ref, num):
    q = board.FindFootprintByReference(ref).FindPadByNumber(num).GetPosition()
    return pcbnew.ToMM(q.x) - OX, pcbnew.ToMM(q.y) - OY


def fixed_tracks(board):
    """Schaltknoten fest auf F.Cu und so kurz wie möglich (PRUEFUNG 2.6); route.py lässt gesperrte Bahnen stehen."""
    def track(a, b, ref, num, w):
        t = pcbnew.PCB_TRACK(board)
        t.SetStart(V(*a))
        t.SetEnd(V(*b))
        t.SetWidth(mm(w))
        t.SetLayer(pcbnew.F_Cu)
        t.SetNet(board.FindFootprintByReference(ref).FindPadByNumber(num).GetNet())
        t.SetLocked(True)
        board.Add(t)

    # TLV62569 (U5 um 180 Grad gedreht): SW an Pin 3 oben rechts, waagrecht in Pad 1 von L1
    a, b = pad_xy(board, "U5", "3"), pad_xy(board, "L1", "1")
    track(a, (b[0], a[1]), "U5", "3", 0.5)
    # TPS61169: SW an U6 Pin 1 senkrecht in das untere Pad von L2, von dort waagrecht in die Anode von D5
    a, l2, d5 = pad_xy(board, "U6", "1"), pad_xy(board, "L2", "2"), pad_xy(board, "D5", "2")
    track(a, (a[0], l2[1]), "U6", "1", 0.4)
    track(l2, (d5[0], l2[1]), "U6", "1", 0.4)
    # Displaystecker: jedes Massepad der Padreihe (0,5 bzw. 1,0 mm Raster) bekommt ein festes Via 1,6 mm darunter,
    # benachbarte Massepads ein gemeinsames. Sonst kann Freerouting ein Massepad zwischen fremden Bahnen einschließen,
    # und finish() findet keinen Platz mehr für ein Via.
    for ref in ("J3", "J4"):
        fp = board.FindFootprintByReference(ref)
        gnd = sorted((pad_xy(board, ref, p.GetNumber()), p.GetNumber()) for p in fp.Pads()
                     if p.GetNetname() == "GND" and p.GetNumber().isdigit() and p.GetSize().y > p.GetSize().x)
        gruppen = []
        for xy, num in gnd:
            if gruppen and xy[0] - gruppen[-1][-1][0][0] < 0.6 and abs(xy[1] - gruppen[-1][-1][0][1]) < 0.01:
                gruppen[-1].append((xy, num))
            else:
                gruppen.append([(xy, num)])
        for g in gruppen:
            via_xy = (sum(xy[0] for xy, _ in g) / len(g), g[0][0][1] + 1.6)
            v = pcbnew.PCB_VIA(board)
            v.SetPosition(V(*via_xy))
            v.SetDrill(mm(0.3))
            v.SetWidth(mm(0.6))
            v.SetNet(board.FindNet("GND"))
            v.SetLocked(True)
            board.Add(v)
            for xy, num in g:
                track(xy, via_xy, ref, num, 0.25)
    # Verstärker: vier Vias 0,3 mm im Exposed Pad (Datenblatt S. 15: feste Massefläche), 2 x 2 mit 0,6 mm Teilung,
    # ganz innerhalb des 1,23-mm-Pads
    ep = pad_xy(board, "U10", "17")
    for dx in (-0.3, 0.3):
        for dy in (-0.3, 0.3):
            v = pcbnew.PCB_VIA(board)
            v.SetPosition(V(ep[0] + dx, ep[1] + dy))
            v.SetDrill(mm(0.3))
            v.SetWidth(mm(0.6))
            v.SetNet(board.FindNet("GND"))
            v.SetLocked(True)
            board.Add(v)
    # Verstärker: Massepads von C41 und C42 auf ein festes Via darunter, zwischen ihnen und der Lautsprecherbuchse
    c41, c42 = pad_xy(board, "C41", "2"), pad_xy(board, "C42", "2")
    via_xy = ((c41[0] + c42[0]) / 2, c41[1] + 1.1)
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(V(*via_xy))
    v.SetDrill(mm(0.3))
    v.SetWidth(mm(0.6))
    v.SetNet(board.FindNet("GND"))
    v.SetLocked(True)
    board.Add(v)
    track(c41, via_xy, "C41", "2", 0.4)
    track(c42, via_xy, "C42", "2", 0.4)


def build():

    comps, nets = read_netlist()
    if os.path.exists(OUT):
        os.remove(OUT)
    board = pcbnew.NewBoard(OUT)
    board.SetCopperLayerCount(4)
    board.SetLayerType(pcbnew.In1_Cu, pcbnew.LT_POWER)       # durchgehende Massefläche
    # In2 ist reine 3,3-V-Lage (PRUEFUNG 2.6, 2.7): Freerouting legt dort keine Bahnen. Signale laufen auf F.Cu über
    # der Masse In1 (0,21 mm Prepreg) oder auf B.Cu über der 3,3-V-Fläche In2 (0,21 mm), JLCPCBs Lagenaufbau.
    board.SetLayerType(pcbnew.In2_Cu, pcbnew.LT_POWER)
    board.SetLayerName(pcbnew.In1_Cu, "In1.Cu")
    board.SetLayerName(pcbnew.In2_Cu, "In2.Cu")
    bds = board.GetDesignSettings()
    bds.m_TrackMinWidth = mm(0.15)
    bds.m_MinClearance = mm(0.15)
    bds.m_ViasMinSize = mm(0.6)
    bds.m_MinThroughDrill = mm(0.3)
    bds.m_HoleToHoleMin = mm(0.5)
    bds.m_HoleClearance = mm(0.3)
    bds.m_ViasMinAnnularWidth = mm(0.15)
    bds.m_CopperEdgeClearance = mm(0.3)
    bds.m_SolderMaskExpansion = mm(0.05)
    bds.m_SolderMaskMinWidth = mm(0.0)
    bds.m_MinSilkTextHeight = mm(1.0)
    bds.m_MinSilkTextThickness = mm(0.15)
    bds.m_SilkClearance = mm(0.15)
    bds.SetAuxOrigin(V(U0, V1))
    bds.SetGridOrigin(V(U0, V1))

    netinfo = {}
    for name, nodes in nets:
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        netinfo[name] = ni
    node_net = {(ref, pin): name for name, nodes in nets for ref, pin in nodes}
    board.SynchronizeNetsAndNetClasses(True)

    P = placement()
    for c in comps:
        fp = load_footprint(c)
        board.Add(fp)
        for pad in fp.Pads():
            key = (c["ref"], pad.GetNumber())
            if key in node_net:
                pad.SetNet(netinfo[node_net[key]])
        if c["ref"] not in P:
            raise SystemExit("keine Lage für " + c["ref"])
        x, y, rot = P[c["ref"]]
        fp.SetPosition(V(x, y))
        fp.SetOrientationDegrees(rot)
        fp.Reference().SetTextAngleDegrees(0)
    missing = set(P) - {c["ref"] for c in comps}
    if missing:
        raise SystemExit("platziert, aber nicht in der Netzliste: %s" % sorted(missing))

    for (x1, y1), (x2, y2) in zip(OUTLINE, OUTLINE[1:] + OUTLINE[:1]):
        add_line(board, x1, y1, x2, y2, pcbnew.Edge_Cuts, 0.1)
    for x, y in HOLES:
        add_keepout(board, circle(x, y, HOLE_KEEPOUT_R), "loch")
    # Freerouting hält die Kantenregel nicht sicher ein: 0,5 mm breiter Streifen ohne Bahnen und Vias an allen Kanten
    for r in (rect(U0, V0, U1, V0 + 0.5), rect(U0, V1 - 0.5, U1, V1), rect(U0, V0, U0 + 0.5, V1),
              rect(U1 - 0.5, V0, U1, V1)):
        add_keepout(board, r, "kante", fill=False)
    # Antenne: links und rechts neben dem Modul an der Oberkante keine Bahnen und Vias (Masse darf bleiben,
    # [H] S. 28). Über den Modulpads selbst nicht, dort liegen die Massepads der oberen Reihe.
    add_keepout(board, rect(MOD_U - 25.0, V0, MOD_U - 11.3, V0 + 2.2), "antenne_links", fill=False)
    add_keepout(board, rect(MOD_U + 11.3, V0, U1, V0 + 1.4), "antenne_rechts", fill=False)

    # Analogteil: auf In2 keine Bahnen und keine 3V3-Fläche, damit dort keine Displayleitung durchläuft
    add_keepout(board, ANALOG_AREA, "analog_in2", layers=(pcbnew.In2_Cu,), tracks=True, vias=False, fill=True)
    add_keepout(board, CABLE40, "kabel40", layers=(pcbnew.F_Cu,), tracks=False, vias=False, fill=False,

                footprints=True)
    add_keepout(board, CABLE6, "kabel6", layers=(pcbnew.F_Cu,), tracks=False, vias=False, fill=False,
                footprints=True)

    # In1: GND durchgehend (bleibt auch beim Routen stehen, route.py)
    add_zone(board, (pcbnew.In1_Cu,), OUTLINE, netinfo["GND"], "GND_IN1", priority=0, clearance=0.25)
    add_zone(board, (pcbnew.In2_Cu,), OUTLINE, netinfo["+3V3"], "3V3_IN2", priority=0, clearance=0.25)
    # Unter den Spulen keine 3,3-V-Fläche (PRUEFUNG 2.6)
    for ref in ("L1", "L2"):
        bb = board.FindFootprintByReference(ref).GetBoundingBox(False)
        add_keepout(board, rect(pcbnew.ToMM(bb.GetLeft()) - OX - 0.5, pcbnew.ToMM(bb.GetTop()) - OY - 0.5,
                                pcbnew.ToMM(bb.GetRight()) - OX + 0.5, pcbnew.ToMM(bb.GetBottom()) - OY + 0.5),
                    "spule_in2_" + ref, layers=(pcbnew.In2_Cu,), tracks=True, vias=False, fill=True)
    fixed_tracks(board)
    add_pours(board)
    silkscreen(board, P)

    tb = board.GetTitleBlock()
    tb.SetTitle("Styr-Waage")
    tb.SetRevision(REV)
    tb.SetDate(REV_DATE)
    board.SetTitleBlock(tb)
    board.Save(OUT)
    print("gespeichert", OUT, "Footprints:", len(board.GetFootprints()), "Netze:", len(nets))


if __name__ == "__main__":
    build()
