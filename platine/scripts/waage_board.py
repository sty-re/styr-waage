"""styr-waage.kicad_pcb aus der Netzliste: Umriss, Löcher, Lagen, Platzierung, Sperrflächen, Flächen, Druck.

  "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts/waage_board.py

Liest styr-waage.net (kicad-cli sch export netlist) und ../masse.toml. Umriss, Löcher und die Lage von
Displaysteckern, Drehgeber, Modul, USB-C und den beiden JST-Buchsen kommen aus masse.toml, Abschnitt
[platine] und [drehgeber]; alles andere ist hier festgelegt. Die Leiterbahnen legt scripts/route.py.

Koordinaten im Skript sind die der Front aus masse.toml: u nach rechts, v nach unten (die Schräge
hinab), in mm. Die Bestückungsseite zeigt zur Front, KiCads Draufsicht ist also der Blick von vorn
durch die Front auf die Platine, ohne Spiegelung. Auf der KiCad-Seite liegt die Platine bei (OX, OY).
"""
import math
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
# USB-C, 1,6 mm versenkt: Footprint um 90 Grad gedreht, Steckgesicht (Footprint y = 4,676) bei
# u_max + usb_ueberstand; das Gehäuse sitzt in einem Ausschnitt 9,30 mm breit ab Footprint y = -1,824.
USB_FACE = 4.676
USB = (U1 + PL["usb_ueberstand"] - USB_FACE, PL["usb_v"])
USB_NOTCH = (USB[0] - 1.824, USB[1] - 4.65, USB[1] + 4.65)          # u innen, v oben, v unten
# JST PH liegend: Steckseite (Fab-Umriss y = 4,4) bei v = 55,5, die Haltepads (bis y = 4,6) 0,3 mm vor der Kante
PH_V = V1 - 0.3 - 4.6
J_BAT = (PL["stecker_akku_u"], PH_V)
J_WZ = (PL["stecker_wiegezelle_u"], PH_V)


# Testpunkte: (u, v, Lage der Beschriftung relativ zum Pad (du, dv), Ausrichtung)
TP_AT = {
    "VBUS": (88.8, 54.2, (0, -1.8), None), "VBAT": (75.8, 45.6, (-1.4, 0), "right"),
    "VSYS": (84.6, 45.8, (-1.4, 0), "right"), "3V3": (48.6, 10.6, (-1.4, 0), "right"),
    "3V3A": (24.4, 44.2, (0, -1.8), None), "LED+": (-65.6, 14.2, (0, -1.8), None),
    "GND1": (48.6, 14.0, (-1.4, 0), "right"), "GND2": (-62.2, 14.2, (0, -1.8), None),
    "TX": (96.6, 10.2, (0, 1.8), None), "RX": (96.6, 14.2, (0, 1.8), None),
    "EN": (48.6, 17.4, (-1.4, 0), "right"), "BOOT": (48.6, 20.8, (-1.4, 0), "right"),
    "SCLK": (32.0, 30.0, (-1.4, 0), "right"), "DOUT": (32.0, 33.2, (-1.4, 0), "right"),
    "E+": (28.4, 46.6, (1.4, 0), "left"), "GNDA": (24.4, 47.0, (-1.4, 0), "right")}


def tp_key(i):
    label = S.TEST_PADS[i][1]
    if label == "GND":
        return "GND%d" % (1 + sum(1 for n, l in S.TEST_PADS[:i] if l == "GND"))
    return label


def placement():
    P = {}
    mu, mv = MOD_U, MOD_V
    P["U1"] = (mu, mv, 0)
    P["J3"] = FPC40 + (0,)
    P["J4"] = FPC6 + (0,)
    P["SW3"] = ENC + (0,)
    P["J1"] = USB + (90,)
    P["J2"] = J_BAT + (0,)
    P["J5"] = J_WZ + (0,)
    for i, (x, y) in enumerate(HOLES):
        P["H%d" % (i + 1)] = (x, y, 0)
    for i in range(len(S.TEST_PADS)):
        u, v, _, _ = TP_AT[tp_key(i)]
        P["TP%d" % (i + 1)] = (u, v, 0)

    # --- Rechner: Abblockung am 3V3 (Pads 3/4 links oben), EN mit Wächter, Taster und Status-LED links
    P["C12"] = (67.4, 11.9, 90)
    P["C13"] = (69.0, 11.7, 90)
    P["U7"] = (63.6, 15.4, 0)
    P["C15"] = (60.8, 15.4, 90)
    P["R12"] = (66.9, 14.6, 0)
    P["C14"] = (66.9, 16.1, 0)
    P["SW1"] = (55.5, 13.4, 0)
    P["SW2"] = (55.5, 21.6, 0)
    P["D6"] = (48.6, 24.6, 0)
    P["R17"] = (48.6, 26.2, 0)
    # Strapping, UART rechts vom Modul (Pads 68-71 bei u = mu + 10,3)
    P["R13"] = (93.4, 10.4, 0)
    P["R14"] = (93.4, 11.6, 0)
    P["R16"] = (93.4, 13.2, 0)
    P["R15"] = (90.2, 33.4, 90)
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
    # Akkuteiler rechts unter den Display-Widerständen
    P["Q3"] = (96.0, 31.0, 0)

    P["C16"] = (93.4, 30.4, 90)
    P["R18"] = (92.6, 33.9, 0)
    P["R19"] = (95.4, 33.6, 0)
    P["R20"] = (95.4, 34.8, 0)

    # USB-Erkennung unter dem Modul
    P["R21"] = (77.6, 33.4, 90)
    P["R22"] = (78.8, 33.4, 90)

    # --- USB, ESD, Lader, Lastteilung (rechts unten)
    ux, uy = USB
    P["U2"] = (87.6, uy, 90)
    P["R1"] = (88.4, uy - 4.3, 0)
    P["R2"] = (88.4, uy + 4.3, 0)
    P["C1"] = (88.0, 49.0, 90)
    P["D1"] = (82.0, 49.6, 0)
    P["U3"] = (79.6, 40.6, 90)
    P["R4"] = (75.6, 41.6, 90)
    P["C3"] = (75.0, 38.2, 90)
    P["Q1"] = (80.4, 53.6, 90)
    P["R3"] = (83.6, 53.8, 0)
    P["C2"] = (77.4, 52.0, 90)
    # Akkuschutz rechts neben der Akkubuchse
    P["U4"] = (72.8, 49.6, 90)
    P["R5"] = (72.8, 47.0, 0)
    P["C4"] = (72.8, 52.9, 0)
    # 3,3-V-Abwärtswandler unter dem Modul links
    P["U5"] = (66.2, 37.0, 0)
    P["C7"] = (63.0, 37.2, 90)
    P["L1"] = (70.8, 37.4, 0)
    P["C8"] = (74.6, 34.6, 90)
    P["R9"] = (66.2, 34.2, 0)
    P["R10"] = (66.2, 39.4, 0)
    # Einschalten zwischen Drehgeber und Akkubuchse
    P["Q2"] = (61.4, 42.0, 0)
    P["D2"] = (64.4, 42.4, 90)
    P["D3"] = (66.4, 42.4, 90)
    P["R7"] = (68.4, 42.4, 90)
    P["C6"] = (69.8, 42.4, 90)
    P["C5"] = (60.0, 45.4, 90)
    P["D4"] = (60.2, 48.3, 90)
    P["R6"] = (59.6, 51.3, 90)
    P["R8"] = (59.6, 53.7, 90)

    # Drehgeber-Entprellung: A links, B rechts neben dem Gehäuse
    ex, ey = ENC
    P["R23"] = (43.6, 30.4, 90)
    P["R25"] = (42.5, 30.4, 90)
    P["C17"] = (43.0, 27.6, 0)
    P["R24"] = (ex + 8.6, ey - 7.4, 90)
    P["R26"] = (ex + 9.8, ey - 7.4, 90)
    P["C18"] = (ex + 11.0, ey - 7.4, 90)

    # --- Hintergrundlicht links oben, über dem linken Ende des 40-poligen Steckers (LED-Pins)
    P["L2"] = (-72.3, 18.5, 90)
    P["D5"] = (-67.9, 18.9, 90)
    P["U6"] = (-72.8, 23.6, 0)
    P["C9"] = (-70.2, 24.4, 90)
    P["C10"] = (-67.9, 24.9, 90)
    P["C11"] = (-65.8, 24.9, 90)
    P["R11"] = (-72.8, 26.8, 90)
    # Displayversorgung links neben dem Stecker
    P["C19"] = (-73.8, 31.6, 90)
    P["C20"] = (-73.8, 34.4, 90)
    P["R50"] = (-44.0, 27.0, 90)
    # Touch: Pull-ups über dem 6-poligen Stecker
    tx, ty = FPC6
    for ref, dx in (("C21", -4.2), ("R51", -2.6), ("R52", -1.4), ("R53", 1.4), ("R54", 2.6)):
        P[ref] = (tx + dx, ty - 5.2, 90)

    # --- Wandler bei der Wiegezellenbuchse, außerhalb des Displays
    P["U9"] = (37.0, 35.3, 90)          # CS1237: unten von links REFIN, GND, AINN, AINP
    P["C32"] = (35.0, 30.4, 0)
    P["R61"] = (40.6, 30.0, 0)
    P["R62"] = (40.6, 31.2, 0)
    P["C37"] = (35.0, 40.2, 0)
    P["C35"] = (37.3, 40.3, 90)
    P["C36"] = (39.6, 40.2, 0)
    P["R65"] = (35.0, 42.6, 90)         # S- (Pin 2, u 35) -> AINN
    P["R64"] = (37.0, 42.6, 90)         # S+ (Pin 3, u 37) -> AINP
    P["Q4"] = (30.6, 41.2, 0)
    P["R63"] = (30.6, 38.6, 0)
    P["C33"] = (28.6, 44.0, 90)
    P["C34"] = (29.8, 44.0, 90)
    P["U8"] = (26.6, 37.2, 0)           # RT9080 analog
    P["C30"] = (23.8, 37.2, 90)
    P["C31"] = (26.6, 40.4, 0)
    P["R60"] = (23.4, 40.6, 0)          # der eine Massepunkt GNDA-GND
    return P


# ----------------------------------------------------------------------------- Netzliste und Footprints
def read_netlist():
    n = parse(open(NETLIST, encoding="utf-8").read())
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


# Umriss mit dem Ausschnitt für die USB-C-Buchse in der rechten Kante
OUTLINE = [(U0, V0), (U1, V0), (U1, USB_NOTCH[1]), (USB_NOTCH[0], USB_NOTCH[1]), (USB_NOTCH[0], USB_NOTCH[2]),
           (U1, USB_NOTCH[2]), (U1, V1), (U0, V1)]

# Analogteil (Wandler, Analogregler, Buchse): eigene GNDA-Fläche auf den Außenlagen
ANALOG_AREA = [(22.0, 29.2), (41.6, 29.2), (41.6, 44.6), (44.3, 44.6), (44.3, V1 - 0.6), (22.0, V1 - 0.6)]
# Kabelbereiche unter den FPC-Steckern: die Kabel liegen dort auf, keine Bauteile
CABLE40 = rect(FPC40[0] - 10.75, FPC40[1] + 3.9, FPC40[0] + 10.75, V1)
CABLE6 = rect(FPC6[0] - 4.0, FPC6[1] + 3.9, FPC6[0] + 4.0, V1)



# ----------------------------------------------------------------------------- Bestückungsdruck
def silkscreen(board, P):
    T = add_text
    # Titel mit Revision und Datum, hinter dem Display (dort ist Platz)
    T(board, "Styr-Waage rev A", -12.0, 12.6, size=1.5, thick=0.22, justify="left", bold=True)
    T(board, REV_DATE, -12.0, 15.0, size=1.0, thick=0.15, justify="left")
    # Akku: Plus und Minus groß neben den Pins, die Polung käuflicher Akkus ist nicht genormt
    bx, by = J_BAT
    T(board, "+", bx - 1.0, by - 6.1, size=1.6, thick=0.3, bold=True)
    T(board, "-", bx + 1.0, by - 6.1, size=1.6, thick=0.3, bold=True)
    T(board, "AKKU", bx - 4.9, by + 1.8, size=1.0, thick=0.15, angle=90)


    # Wiegezelle: Aderfunktion über jedem Pin
    wx, wy = J_WZ
    for pin, role in S.WZ_ROLES:
        T(board, role, wx - 4.0 + (pin - 1) * 2.0, wy - 5.6, size=1.0, thick=0.15)
    T(board, "WIEGEZELLE", wx + 9.6, wy - 3.0, size=1.0, thick=0.15, angle=90)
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
    GNDA (höhere Priorität); In2 3V3 überall, wo Freerouting keine Bahn gelegt hat."""
    gnd, gnda, v33 = board.FindNet("GND"), board.FindNet("GNDA"), board.FindNet("+3V3")
    for layer, nm in ((pcbnew.F_Cu, "GND_F"), (pcbnew.B_Cu, "GND_B")):
        add_zone(board, (layer,), OUTLINE, gnd, nm, priority=0)
        add_zone(board, (layer,), ANALOG_AREA, gnda, nm.replace("GND", "GNDA"), priority=2)
    add_zone(board, (pcbnew.In2_Cu,), OUTLINE, v33, "3V3_IN2", priority=0)


def build():

    comps, nets = read_netlist()
    if os.path.exists(OUT):
        os.remove(OUT)
    board = pcbnew.NewBoard(OUT)
    board.SetCopperLayerCount(4)
    board.SetLayerType(pcbnew.In1_Cu, pcbnew.LT_POWER)       # durchgehende Massefläche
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
    # Freerouting kennt die 0,3-mm-Kantenregel an Innenecken nicht: Sperrfläche 0,4 mm um den USB-Ausschnitt
    nu, nv0, nv1 = USB_NOTCH
    add_keepout(board, rect(nu - 0.4, nv0 - 0.4, U1 + 1.0, nv1 + 0.4), "usb_ausschnitt", fill=False)
    add_keepout(board, CABLE40, "kabel40", layers=(pcbnew.F_Cu,), tracks=False, vias=False, fill=False,

                footprints=True)
    add_keepout(board, CABLE6, "kabel6", layers=(pcbnew.F_Cu,), tracks=False, vias=False, fill=False,
                footprints=True)

    # In1: GND durchgehend (bleibt auch beim Routen stehen, route.py)
    add_zone(board, (pcbnew.In1_Cu,), OUTLINE, netinfo["GND"], "GND_IN1", priority=0, clearance=0.25)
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
