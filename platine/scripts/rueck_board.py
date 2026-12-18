"""styr-waage-rueck.kicad_pcb aus der Netzliste: Umriss mit Lasche, Löcher, Platzierung, Flächen, Druck.

  "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts/rueck_board.py

Koordinaten sind Gerätekoordinaten aus masse.toml (x nach rechts von vorn gesehen, y zum Benutzer), Draufsicht von
oben auf die Bestückungsseite; KiCad: x = OX + x, y = OY + y (KiCads y zeigt nach unten = zum Benutzer). Umriss,
Lasche, Löcher und die Lage der USB-C-Buchse kommen aus [rueckplatine]. Zwei Lagen, alles oben.
"""
import os
import sys
import tomllib

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import waage_board as WB  # noqa: E402  (Zeichenhilfen, Footprint-Laden)
import rueck_sch as S  # noqa: E402

NAME = "styr-waage-rueck"
NETLIST = os.path.join(HW, NAME + ".net")
OUT = os.path.join(HW, NAME + ".kicad_pcb")
WORK = os.path.join(HW, "fab", "route-rueck")
REV, REV_DATE = "A", "2026-12-18"

M = tomllib.load(open(os.path.join(os.path.dirname(HW), "masse.toml"), "rb"))
RP = M["rueckplatine"]
X0, X1, Y0, Y1 = RP["x_min"], RP["x_max"], RP["y_min"], RP["y_max"]
LX0, LX1 = RP["lasche_x"]
LY0 = RP["lasche_y_min"]
# Für route.py dieselben Namen wie die Hauptplatine: U = x, V = y
U0, U1, V0, V1 = X0, X1, Y0, Y1
OX, OY = 0.0, 160.0
HOLES = [tuple(h) for h in RP["loecher"]]
HOLE_KEEPOUT_R = 3.5
mm = pcbnew.FromMM
ANALOG_AREA = []
OUTLINE = [(X0, Y0), (LX0, Y0), (LX0, LY0), (LX1, LY0), (LX1, Y0), (X1, Y0), (X1, Y1), (X0, Y1)]
# USB-C: HRO-Footprint um 180 Grad gedreht (Steckgesicht bei Footprint y = 3,65 zeigt nach -y), Gesicht bei
# buchse_vorderkante_y
USB = (RP["buchse_x"], RP["buchse_vorderkante_y"] + 3.65)
# FFC-Stecker an der Vorderkante, Öffnung nach +y (Footprint y = 3,5 an der Kante), Pad 1 links (kleines x);
# x = kabel_x aus masse.toml, so weit rechts wie möglich (README, Kabel zur Rückplatine)
J_KABEL = (RP["kabel_x"], Y1 - 0.6 - 3.5)
LR_ORIGIN = (17.2, Y0 + 5.1)
# Reset-Taster SKRTLAE010 um 180 Grad gedreht: Stößel bei Footprint y = +2,04 zeigt nach -y zur Rückwand,
# Achse 1,7 mm über der Platine. Lage aus masse.toml (reset_x, reset_spitze_y), dort liest das Gehäuse sie.
SKRT_SPITZE, SKRT_ACHSE_Z = 2.04, 1.7
RESET = (RP["reset_x"], RP["reset_spitze_y"] + SKRT_SPITZE)


WB.OX, WB.OY = OX, OY                           # die Zeichenhilfen von waage_board rechnen mit diesem Versatz


def V(x, y):
    return pcbnew.VECTOR2I(mm(OX + x), mm(OY + y))


TP_AT = {"VBUS": (77.4, -117.4, (0, -1.8), None), "VBAT": (56.6, -116.4, (0, 1.8), None),
         "SYS": (46.0, -100.4, (-1.4, 0), "right"), "GND": (40.0, -100.4, (-1.4, 0), "right")}


def placement():
    P = {}
    P["J1"] = USB + (180,)
    P["J3"] = J_KABEL + (0,)
    for i, (x, y) in enumerate(HOLES):
        P["H%d" % (i + 1)] = (x, y, 0)
    for i, (net, label) in enumerate(S.TEST_PADS):
        x, y, _, _ = TP_AT[label]
        P["TP%d" % (i + 1)] = (x, y, 0)
    ux = USB[0]
    # USB: ESD und CC direkt hinter der Buchse
    P["U1"] = (ux, -117.6, 0)
    P["R1"] = (ux - 3.6, -118.0, 90)
    P["R2"] = (ux + 3.6, -118.0, 90)
    P["R3"] = (ux - 4.8, -118.0, 90)
    P["R4"] = (ux + 4.8, -118.0, 90)
    P["C1"] = (ux + 4.0, -115.4, 0)
    # Lader; Lastteilung mit dem Power-Mux U4, SYS-Kondensatoren zwischen U4 und dem Kabelstecker
    P["U2"] = (66.0, -110.4, 0)
    P["R6"] = (61.4, -109.2, 90)
    P["C3"] = (60.0, -112.6, 0)
    P["U4"] = (74.0, -113.0, 0)
    P["R5"] = (77.8, -113.4, 90)
    P["R15"] = (78.6, -110.9, 90)
    P["C2"] = (72.0, -108.0, 90)
    P["C7"] = (74.4, -108.0, 90)
    P["C8"] = (76.8, -108.0, 90)
    # Akkubuchse stehend und Akkuschutz
    P["J2"] = (49.9, -114.6, 0)
    P["U3"] = (43.2, -113.4, 270)
    P["R7"] = (43.2, -109.6, 0)
    P["C4"] = (43.2, -117.2, 0)
    # VBUS-Erkennung und Akkuteiler am Kabelstecker
    P["R8"] = (58.0, -106.6, 90)
    P["R9"] = (59.2, -106.6, 90)
    P["Q2"] = (52.6, -107.4, 0)
    P["R10"] = (48.6, -107.4, 90)
    P["R11"] = (49.8, -107.4, 90)
    P["R12"] = (55.0, -107.4, 90)
    P["C5"] = (47.4, -107.4, 90)
    P["C6"] = (72.5, -105.0, 0)
    # Temperatur beim Laden: Teiler an TEMP neben dem TP4056, NTC am linken Rand neben dem Akku, 55 mm vom Lader
    P["R17"] = (57.0, -110.2, 90)
    P["R18"] = (55.8, -110.2, 90)
    P["TH1"] = (11.0, -112.0, 90)
    # Reset-Taster an der Hinterkante, Widerstand davor
    P["SW1"] = RESET + (180,)
    P["R16"] = (RESET[0] + 2.6, RESET[1] + 3.2, 0)
    # Erweiterung links: Lochraster, Stiftleiste, Qwiic mit Pull-ups
    P["LR1"] = LR_ORIGIN + (0,)
    P["J5"] = (36.0, Y0 + 5.1, 0)
    P["J4"] = (21.0, -101.4, 0)
    P["R13"] = (26.0, -102.4, 90)
    P["R14"] = (27.2, -102.4, 90)
    return P


def read_netlist():
    WB.NETLIST = NETLIST
    return WB.read_netlist()


def add_pours(board):
    gnd = board.FindNet("GND")
    for layer, nm in ((pcbnew.F_Cu, "GND_F"), (pcbnew.B_Cu, "GND_B")):
        WB.add_zone(board, (layer,), OUTLINE, gnd, nm, priority=0)


def silkscreen(board, P):
    T = WB.add_text
    T(board, "Styr-Waage Rueckplatine rev A", 17.0, Y0 + 1.9, size=1.0, thick=0.15, justify="left")
    T(board, REV_DATE, 25.6, Y1 - 1.3, size=1.0, thick=0.15, justify="left")    # hinten steht der Taster
    x, y = RESET
    T(board, "RESET", x - 1.0, y + 3.2, size=1.0, thick=0.15)
    # Akku: Plus und Minus groß unter den Pins (Polung käuflicher Akkus nicht genormt)
    j2 = board.FindFootprintByReference("J2")
    for pad in j2.Pads():
        if pad.GetNumber() in ("1", "2"):
            q = pad.GetPosition()
            T(board, "+" if pad.GetNumber() == "1" else "-", pcbnew.ToMM(q.x) - OX,
              pcbnew.ToMM(pad.GetBoundingBox().GetBottom()) - OY + 1.4, size=1.6, thick=0.3, bold=True)
    x, y, _ = P["J2"]
    T(board, "AKKU", x, y - 5.4, size=1.0, thick=0.15)
    x, y = J_KABEL
    T(board, "1", x - 11.5, y - 3.1, size=1.0, thick=0.15)
    T(board, "24", x + 11.5, y - 3.1, size=1.0, thick=0.15)
    # Kabellage (README, Kabel zur Rückplatine): Kontakte des Kabels zeigen hier nach oben
    T(board, "KONTAKTE OBEN", x, y - 3.1, size=1.0, thick=0.15)
    x, y, _ = P["J5"]
    for k, lab in enumerate(("3V3", "SYS", "GND", "IO52", "IO53", "TX", "RX")):
        T(board, lab, x + 1.8, y + k * 2.54, size=1.0, thick=0.15, justify="left")
    x, y, _ = P["J4"]
    T(board, "QWIIC", 15.4, y, size=1.0, thick=0.15, angle=90)
    for i, (net, label) in enumerate(S.TEST_PADS):
        x, y, _ = P["TP%d" % (i + 1)]
        _, _, (du, dv), just = TP_AT[label]
        T(board, label, x + du, y + dv, size=1.0, thick=0.15, justify=just)


def build():
    comps, nets = read_netlist()
    if os.path.exists(OUT):
        os.remove(OUT)
    board = pcbnew.NewBoard(OUT)
    board.SetCopperLayerCount(2)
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
    bds.SetAuxOrigin(V(X0, Y1))
    bds.SetGridOrigin(V(X0, Y1))
    netinfo = {}
    for name, nodes in nets:
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        netinfo[name] = ni
    node_net = {(ref, pin): name for name, nodes in nets for ref, pin in nodes}
    board.SynchronizeNetsAndNetClasses(True)
    P = placement()
    for c in comps:
        fp = WB.load_footprint(c)
        board.Add(fp)
        for pad in fp.Pads():
            key = (c["ref"], pad.GetNumber())
            if key in node_net:
                pad.SetNet(netinfo[node_net[key]])
        if c["ref"] not in P:
            raise SystemExit("keine Lage für " + c["ref"])
        if c["ref"].startswith(S.G.NOT_IN_BOM):
            fp.SetExcludedFromBOM(True)            # Erweiterung und Lochraster werden nicht bestückt
            fp.SetExcludedFromPosFiles(True)
        x, y, rot = P[c["ref"]]
        fp.SetPosition(V(x, y))
        fp.SetOrientationDegrees(rot)
        fp.Reference().SetTextAngleDegrees(0)
    missing = set(P) - {c["ref"] for c in comps}
    if missing:
        raise SystemExit("platziert, aber nicht in der Netzliste: %s" % sorted(missing))
    for (x1, y1), (x2, y2) in zip(OUTLINE, OUTLINE[1:] + OUTLINE[:1]):
        WB.add_line(board, x1, y1, x2, y2, pcbnew.Edge_Cuts, 0.1)
    for x, y in HOLES:
        WB.add_keepout(board, WB.circle(x, y, HOLE_KEEPOUT_R), "loch", layers=(pcbnew.F_Cu, pcbnew.B_Cu))
    for r in (WB.rect(X0, Y1 - 0.5, X1, Y1), WB.rect(X0, Y0, X0 + 0.5, Y1), WB.rect(X1 - 0.5, Y0, X1, Y1)):
        WB.add_keepout(board, r, "kante", layers=(pcbnew.F_Cu, pcbnew.B_Cu), fill=False)
    # Lochraster: keine Bahnen und Vias in der freien Fläche, Masse darf
    lx, ly = LR_ORIGIN
    WB.add_keepout(board, WB.rect(lx - 1.8, ly - 1.8, lx + 6 * 2.54 + 1.8, ly + 6 * 2.54 + 1.8), "lochraster",
                   layers=(pcbnew.F_Cu, pcbnew.B_Cu), fill=False)
    add_pours(board)
    # Unter dem Stößel kein Kupfer (Datenblatt SKRTLAE010, Lötbild)
    x, y = RESET
    WB.add_keepout(board, WB.rect(x - 1.0, y - 1.6, x + 1.0, y - 0.3), "stoessel", layers=(pcbnew.F_Cu,))
    silkscreen(board, P)
    tb = board.GetTitleBlock()
    tb.SetTitle("Styr-Waage Rückplatine")
    tb.SetRevision(REV)
    tb.SetDate(REV_DATE)
    board.SetTitleBlock(tb)
    board.Save(OUT)
    print("gespeichert", OUT, "Footprints:", len(board.GetFootprints()), "Netze:", len(nets))


if __name__ == "__main__":
    build()
