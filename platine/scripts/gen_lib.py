"""Projektbibliothek der Styr-Waage: Footprints, die KiCad 10 nicht mitbringt oder die geändert werden.

  python scripts/gen_lib.py

Schreibt lib/StyrWaage.pretty und lib/3dmodels. Jede Zahl steht mit ihrer Quelle daneben. Die
Footprints sind in der Draufsicht auf die Bestückungsseite gezeichnet (KiCad: x nach rechts, y nach
unten). JLCPCBs eigene Footprints (fab/jlc_footprints, scripts/checks/easyeda_fp.py) sind die zweite
Quelle; jlc_fit.py prüft die Lage im Lauf des Fertigungsskripts gegen sie.
"""
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
sys.path.insert(0, HERE)
from sexp import parse, dump, child, children  # noqa: E402
import wrl  # noqa: E402

LIB = os.path.join(HW, "lib", "StyrWaage.pretty")
MODELS = os.path.join(HW, "lib", "3dmodels")
KICAD_FP = r"C:\Program Files\KiCad\10.0\share\kicad\footprints"
KICAD3D = "${KICAD10_3DMODEL_DIR}"
PRJ3D = "${KIPRJMOD}/lib/3dmodels"
SILK = 0.15                      # JLCPCB: Bestückungsdruck mindestens 0,15 mm breit


def f(v):
    s = ("%.4f" % v).rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


class FP:
    def __init__(self, name, descr, attr="smd"):
        self.name, self.descr, self.attr = name, descr, attr
        self.items = []

    def pad(self, num, x, y, w, h, kind="smd", shape="rect", rot=0, drill=None, paste=True, extra=""):
        if kind == "smd":
            layers = '"F.Cu" "F.Mask"' + (' "F.Paste"' if paste else "")
        else:
            layers = '"*.Cu" "*.Mask"'
        d = ""
        if drill is not None:
            d = " (drill %s)" % (f(drill) if not isinstance(drill, tuple) else "oval %s %s" % (f(drill[0]), f(drill[1])))
        self.items.append('(pad "%s" %s %s (at %s %s%s) (size %s %s)%s (layers %s)%s)'
                          % (num, kind, shape, f(x), f(y), (" " + f(rot)) if rot else "", f(w), f(h), d, layers, extra))

    def line(self, x1, y1, x2, y2, layer="F.SilkS", w=SILK):
        self.items.append('(fp_line (start %s %s) (end %s %s) (stroke (width %s) (type solid)) (layer "%s"))'
                          % (f(x1), f(y1), f(x2), f(y2), f(w), layer))

    def rect(self, x1, y1, x2, y2, layer, w):
        for a, b in (((x1, y1), (x2, y1)), ((x2, y1), (x2, y2)), ((x2, y2), (x1, y2)), ((x1, y2), (x1, y1))):
            self.line(a[0], a[1], b[0], b[1], layer, w)

    def poly(self, pts, layer="F.SilkS"):
        self.items.append('(fp_poly (pts %s) (stroke (width %s) (type solid)) (fill yes) (layer "%s"))'
                          % (" ".join("(xy %s %s)" % (f(x), f(y)) for x, y in pts), f(SILK), layer))

    def model(self, path, offset=(0, 0, 0), rot=(0, 0, 0)):
        self.items.append('(model "%s" (offset (xyz %s %s %s)) (scale (xyz 1 1 1)) (rotate (xyz %s %s %s)))'
                          % ((path,) + tuple(f(v) for v in offset) + tuple(f(v) for v in rot)))

    def text(self):
        attr = {"smd": "(attr smd)", "tht": "(attr through_hole)"}[self.attr]
        return ('(footprint "%s"\n\t(version 20241229)\n\t(generator "styr_gen_lib")\n\t(layer "F.Cu")\n'
                '\t(descr "%s")\n'
                '\t(property "Reference" "REF**" (at 0 0 0) (layer "F.Fab") (effects (font (size 0.6 0.6) (thickness 0.1))))\n'
                '\t(property "Value" "%s" (at 0 0 0) (layer "F.Fab") (hide yes) (effects (font (size 0.6 0.6) (thickness 0.1))))\n'
                '\t%s\n\t%s\n)\n' % (self.name, self.descr, self.name, attr, "\n\t".join(self.items)))


def wroom3():
    """ESP32-S31-WROOM-3, Land Pattern aus dem Moduldatenblatt v0.7, S. 67 (Bild 11-1), Werte wie in docs/modul.md.

    Ursprung Mitte des Padfelds. Im Datenblatt zeigt y zur Antenne; hier (KiCad) zeigt die Antenne nach -y.
    Pads 1-94: 0,4 mm entlang der Kante x 0,8 mm quer, Raster 0,85 mm, Reihen bei x = +-10,3 und y = +-11,3.
    Eckpads 96-99: 0,8 x 0,8 (JLCPCB zeichnet 0,7 x 0,7; das Datenblatt gilt). Massepad 95: neun
    Quadrate 1,8 mm, um 45 Grad gedreht, Raster 1,662 mm in x und y (gleich bei JLCPCB). In jedem Quadrat
    eine Durchkontaktierung 0,3 mm zur Massefläche (Anzahl und Bohrung nennt das Datenblatt nicht).
    Modulumriss x +-11, y_ds -12..+18, Antennenbereich y_ds +12..+18. Der Bestückungsdruck bleibt unter
    y_ds = +11,9, weil die Platinenkante dort liegt und die Antenne darüber hinausragt.
    """
    fp = FP("ESP32-S31-WROOM-3", "ESP32-S31-WROOM-3 module, 99 pads LGA, Espressif datasheet v0.7 p.67")
    for i in range(1, 26):                               # links, Pad 1 oben
        fp.pad(i, -10.3, -(10.2 - (i - 1) * 0.85), 0.8, 0.4)
    for i in range(26, 48):                              # unten, von links
        fp.pad(i, -8.925 + (i - 26) * 0.85, 11.3, 0.4, 0.8)
    for i in range(48, 73):                              # rechts, von unten
        fp.pad(i, 10.3, -(-10.2 + (i - 48) * 0.85), 0.8, 0.4)
    for i in range(73, 95):                              # oben, von rechts
        fp.pad(i, 8.925 - (i - 73) * 0.85, -11.3, 0.4, 0.8)
    for num, (x, yd) in {96: (-10.3, -11.3), 97: (10.3, -11.3), 98: (10.3, 11.3), 99: (-10.3, 11.3)}.items():
        fp.pad(num, x, -yd, 0.8, 0.8)
    g = 1.662
    for x, y in [(0, 0), (g, g), (-g, g), (g, -g), (-g, -g), (2 * g, 0), (-2 * g, 0), (0, 2 * g), (0, -2 * g)]:
        fp.pad(95, x, y, 1.8, 1.8, rot=45, extra=" (solder_paste_margin -0.2)")
        fp.pad(95, x, y, 0.6, 0.6, kind="thru_hole", shape="circle", drill=0.3)
    # Bestückungsdruck: Seiten und Unterkante, 0,2 mm neben den Pads; oben endet er vor der Platinenkante
    fp.line(-11.1, -10.9, -11.1, 12.1)
    fp.line(11.1, -10.9, 11.1, 12.1)
    fp.line(-11.1, 12.1, 11.1, 12.1)
    fp.poly([(-11.6, -10.2), (-12.2, -9.85), (-12.2, -10.55)])       # Pin-1-Dreieck links neben Pad 1
    fp.rect(-11, -18, 11, 12, "F.Fab", 0.1)
    fp.line(-11, -12, 11, -12, "F.Fab", 0.1)                         # Grenze Abschirmung/Antenne
    fp.rect(-11.25, -18.25, 11.25, 12.25, "F.CrtYd", 0.05)
    model = "ESP32-S31-WROOM-3.wrl"
    wrl.box_wrl(os.path.join(MODELS, model), [(-11, -18, 11, 12, 0, 0.8), (-10.5, -11.5, 10.5, 11.5, 0.8, 3.5)],
                color=(0.6, 0.6, 0.62))
    fp.model(PRJ3D + "/" + model)
    return fp


def fpc40():
    """XUNPU FPC-05FB-40PH20 (C2856837), 40 Kontakte 0,5 mm, oben und unten, Klappdeckel, 2,0 mm hoch.

    Das LCSC-Datenblatt dieser Teilenummer ist als PDF beschädigt (keine Seite lesbar, auch nicht die
    Geschwister C2856812 und C2856836). Pads deshalb aus JLCPCBs eigenem Footprint (easyeda_fp.py
    C2856837): 40 Pads 0,3 x 1,2 mm im Raster 0,5, Haltepads 2,0 x 1,8 mm bei x = +-11,3, 3,25 mm
    hinter der Padreihe. Gehäuse 23,5 x 4,9 mm, die Padreihe an einer Längsseite. Pad 1 liegt am
    rechten Ende, wenn die Padreihe oben ist. Die Öffnung für das Kabel liegt auf der anderen
    Längsseite (unten): so bei der gleichen Bauart von Kinghelm (C5123095, Zeichnung S. 1: Kabel von
    vorn, Lötfahnen und Deckelgelenk hinten).
    """
    fp = FP("FPC_XUNPU_FPC-05FB-40PH20", "FPC 40P 0.5mm dual contact flip, XUNPU FPC-05FB-40PH20, JLCPCB footprint")
    for k in range(1, 41):
        fp.pad(k, 9.75 - (k - 1) * 0.5, -1.625, 0.3, 1.2)
    fp.pad(41, -11.3, 1.625, 2.0, 1.8)
    fp.pad(42, 11.3, 1.625, 2.0, 1.8)
    fp.line(-10.25, -0.6, -10.25, 0.45)
    fp.line(10.25, -0.6, 10.25, 0.45)
    fp.line(-10.0, 3.55, 10.0, 3.55)
    fp.poly([(10.45, -1.625), (11.05, -1.975), (11.05, -1.275)])     # Pin-1-Dreieck rechts neben Pad 1
    fp.rect(-11.75, -1.4, 11.75, 3.5, "F.Fab", 0.1)
    fp.rect(-12.55, -2.5, 12.55, 3.8, "F.CrtYd", 0.05)
    model = "FPC_40P_0.5_H2.0.wrl"
    wrl.box_wrl(os.path.join(MODELS, model), [(-11.75, -1.4, 11.75, 3.5, 0, 2.0)], color=(0.85, 0.85, 0.8))
    fp.model(PRJ3D + "/" + model)
    return fp


def fpc_kh(n):
    """Kinghelm KH-FPC1.0-H2.0SMT-nP-QCHF (6P C5123095, 24P C5123103), 1,0 mm, Kontakte oben und unten, 2,0 mm hoch.

    Zeichnung des 6P (S. 1, für die Baureihe): Raster 1,00, Lötfahnen hinten (Seitenansicht: Kabel von links,
    Fahne rechts unten), Haltepads seitlich vorn. Lage aus JLCPCBs Footprints beider Größen: Pads bei y = -1,54,
    Haltepads 1,6 x 2,8 bei x = +-((n-1)/2 + 2,5), y = +1,54 (6P: +-5,0; 24P: +-14,0), Pad 1 links, wenn die
    Padreihe oben ist; Haltepad n+1 rechts, n+2 links. Padbreite 0,5 statt JLCPCBs 0,3 (mehr Lot, 0,5 mm Abstand).
    """
    h = (n - 1) / 2.0
    fp = FP("FPC_Kinghelm_KH-FPC1.0-H2.0-%dP" % n, "FPC %dP 1.0mm dual contact, Kinghelm KH-FPC1.0-H2.0SMT-%dP-QCHF" % (n, n))
    for k in range(1, n + 1):
        fp.pad(k, -h + (k - 1) * 1.0, -1.54, 0.5, 1.3)
    fp.pad(n + 1, h + 2.5, 1.54, 1.6, 2.8)
    fp.pad(n + 2, -h - 2.5, 1.54, 1.6, 2.8)
    fp.line(-h - 2.5, -0.95, -h - 1.1, -0.95)
    fp.line(h + 1.1, -0.95, h + 2.5, -0.95)
    fp.line(-h - 1.5, 3.55, h + 1.5, 3.55)
    fp.poly([(-h - 0.7, -1.54), (-h - 1.3, -1.89), (-h - 1.3, -1.19)])   # Pin-1-Dreieck links neben Pad 1
    fp.rect(-h - 2.5, -1.4, h + 2.5, 3.5, "F.Fab", 0.1)
    fp.rect(-h - 3.55, -2.45, h + 3.55, 3.8, "F.CrtYd", 0.05)
    model = "FPC_%dP_1.0_H2.0.wrl" % n
    wrl.box_wrl(os.path.join(MODELS, model), [(-h - 3.0, -1.4, h + 3.0, 3.5, 0, 2.0)], color=(0.85, 0.85, 0.8))
    fp.model(PRJ3D + "/" + model)
    return fp


def lochraster(nx=7, ny=7):
    """Lochrasterfeld für Erweiterungen: nx x ny Lötaugen im Raster 2,54 mm, Bohrung 1,0, Ring 0,4, ohne Netz."""
    fp = FP("Lochraster_%dx%d_P2.54mm" % (nx, ny), "prototyping grid, unconnected plated holes", "tht")
    for i in range(nx):
        for j in range(ny):
            fp.pad("", i * 2.54, j * 2.54, 1.8, 1.8, kind="thru_hole", shape="circle", drill=1.0)
    w, h = (nx - 1) * 2.54, (ny - 1) * 2.54
    fp.rect(-1.5, -1.5, w + 1.5, h + 1.5, "F.CrtYd", 0.05)
    fp.rect(-1.3, -1.3, w + 1.3, h + 1.3, "F.Fab", 0.1)
    return fp


def ec12d():
    """Alps EC12D1524403 (C112349), Drehgeber mit Taster, bedrahtet. Ursprung in der Achse.

    Lochbild aus dem Alps-Katalog S. 289, Bild Nr. 5 (von der Bestückungsseite gesehen): A, B 11,1 mm
    auseinander, 4,15 mm über der Linie der Haltelaschen; C 4,15 mm darunter unter A; D 5,95 mm rechts der
    Achse, 3,45 mm darunter; E in der Achse, 6,85 mm darüber; Laschen 13,3 mm über alles bei 2,05 mm
    Breite (Mitte +-5,625). Fünf Löcher 1,05 mm. Laschenschlitz 2,05 x 2,30 mm wie bei JLCPCB (das Alps-
    Bild zeigt nur die Breite). JLCPCBs Footprint hat dieselben Lagen bis 0,001 mm.
    Achsende 17,5 mm über der Platine (S. 289, Seitenansicht), Gehäuse 12,5 x 11,7 mm.
    """
    fp = FP("Alps_EC12D_Switch_Vertical", "Alps EC12D rotary encoder with push switch, catalogue p.289 no.5", "tht")
    for num, (x, y) in {"A": (-5.55, -4.15), "B": (5.55, -4.15), "C": (-5.55, 4.15), "D": (5.95, 3.45),
                        "E": (0.0, -6.85)}.items():
        fp.pad(num, x, y, 1.8, 1.8, kind="thru_hole", shape="circle", drill=1.05)
    fp.pad("MP", -5.625, 0, 2.9, 3.2, kind="thru_hole", shape="oval", drill=(2.05, 2.3))
    fp.pad("MP", 5.625, 0, 2.9, 3.2, kind="thru_hole", shape="oval", drill=(2.05, 2.3))
    fp.line(-6.25, -6.0, -1.3, -6.0)
    fp.line(1.3, -6.0, 6.25, -6.0)
    fp.line(-6.25, 5.85, 6.25, 5.85)
    fp.line(-6.25, -6.0, -6.25, -5.2)
    fp.line(6.25, -6.0, 6.25, -5.2)
    fp.rect(-6.25, -6.0, 6.25, 5.85, "F.Fab", 0.1)
    fp.rect(-7.35, -8.0, 7.35, 6.15, "F.CrtYd", 0.05)
    model = "Alps_EC12D.wrl"
    wrl.box_wrl(os.path.join(MODELS, model), [(-6.25, -6.0, 6.25, 5.85, 0, 6.8), (-3.4, -3.4, 3.4, 3.4, 6.8, 12.5),
                                              (-3.0, -3.0, 3.0, 3.0, 12.5, 17.5)], color=(0.3, 0.3, 0.32))
    fp.model(PRJ3D + "/" + model)
    return fp


def kicad(lib, name, out_name=None, drop_silk=None, model_box=None, model=None, pad_y=None):
    """Footprint aus KiCads Bibliothek, Bestückungsdruck auf 0,15 mm verbreitert; optional Linien
    entfernen (drop_silk(start, end) -> True) und ein Ersatzmodell (Quader über dem Fab-Umriss,
    Höhe model_box) oder ein anderes KiCad-Modell (model = (Pfad, Versatz)) setzen. pad_y = {Padnummer: (y_min,
    y_max)} kürzt Pads in y."""
    node = parse(open(os.path.join(KICAD_FP, lib + ".pretty", name + ".kicad_mod"), encoding="utf-8").read())
    keep = []
    fab = []
    for c in node:
        if isinstance(c, list) and c and c[0] == "fp_line" and child(c, "layer")[1] == "F.SilkS":
            s, e = [tuple(float(v) for v in child(c, k)[1:3]) for k in ("start", "end")]
            if drop_silk and drop_silk(s, e):
                continue
        if isinstance(c, list) and c and c[0] in ("fp_line", "fp_rect", "fp_circle", "fp_poly", "fp_arc"):
            st = child(c, "stroke")
            if st and child(c, "layer")[1] in ("F.SilkS", "B.SilkS"):
                w = child(st, "width")
                if float(w[1]) < SILK:
                    w[1] = SILK
            if child(c, "layer")[1] == "F.Fab" and c[0] in ("fp_line", "fp_rect"):
                for k in ("start", "end"):
                    fab.append(tuple(float(v) for v in child(c, k)[1:3]))
            if child(c, "layer")[1] == "F.Fab" and c[0] == "fp_poly":
                fab += [tuple(float(v) for v in q[1:3]) for q in children(child(c, "pts"), "xy")]
        if isinstance(c, list) and c and c[0] == "pad" and pad_y and c[1] in pad_y:
            y0, y1 = pad_y[c[1]]
            child(c, "at")[2] = f((y0 + y1) / 2)
            child(c, "size")[2] = f(y1 - y0)
        if isinstance(c, list) and c and c[0] == "model" and (model_box or model):
            continue
        keep.append(c)
    if out_name:
        keep[1] = out_name
    text = dump(keep) + "\n"
    name = out_name or name
    if model_box:
        xs, ys = [p[0] for p in fab], [p[1] for p in fab]
        mfile = name + ".wrl"
        wrl.box_wrl(os.path.join(MODELS, mfile), [(min(xs), min(ys), max(xs), max(ys), 0, model_box)])
        mtxt = '\t(model "%s/%s" (offset (xyz 0 0 0)) (scale (xyz 1 1 1)) (rotate (xyz 0 0 0)))\n' % (PRJ3D, mfile)
        i = text.rstrip().rfind(")")
        text = text[:i] + mtxt + ")\n"
    elif model:
        mtxt = '\t(model "%s" (offset (xyz %s %s %s)) (scale (xyz 1 1 1)) (rotate (xyz 0 0 0)))\n' % (
            (model[0],) + tuple(f(v) for v in model[1]))
        i = text.rstrip().rfind(")")
        text = text[:i] + mtxt + ")\n"
    return name, text


def main():
    os.makedirs(LIB, exist_ok=True)
    os.makedirs(MODELS, exist_ok=True)
    out = []
    for fp in (wroom3(), fpc40(), fpc_kh(6), fpc_kh(24), ec12d(), lochraster()):
        out.append((fp.name, fp.text()))
    # USB-C HRO TYPE-C-31-M-12 (C165948) auf der Rückplatine: KiCads Footprint. Die Buchse steht 0,4 mm über die
    # Kante der Lasche (masse.toml, buchse_ueberstand; vordere Laschen bei y = 1,05 +- 0,8, Steckgesicht bei 3,65).
    # Bestückungsdruck jenseits y = 1,9 fällt weg, weil er über der Kante läge.
    out.append(kicad("Connector_USB", "USB_C_Receptacle_HRO_TYPE-C-31-M-12",
                     drop_silk=lambda s, e: max(s[1], e[1]) > 1.9,
                     model=(KICAD3D + "/Connector_USB.3dshapes/USB_C_Receptacle_GCT_USB4105-xx-A_16P_TopMnt_Horizontal.step",
                            (0, 0.365, 0))))
    # JST PH stehend für den Akku auf der Rückplatine (JST PH S. 1: 6,6 mm hoch ohne Stecker)
    out.append(kicad("Connector_JST", "JST_PH_B2B-PH-SM4-TB_1x02-1MP_P2.00mm_Vertical", model_box=6.6))


    # Reset-Taster Alps SKRTLAE010 (C110293) auf der Rückplatine. KiCads Lötbild (wie das von Alps und EasyEDA)
    # legt die Kontaktpads 0,08 mm und die Haltepads 0,15 mm neben die Löcher der Zapfen. Kontaktpads enden
    # deshalb 0,5 mm vor der Lochmitte statt bei 0 (Rand 0,32 mm); die Anschlüsse treten bei y = -1,35 aus dem
    # Gehäuse, die Pads reichen weiter 1,3 mm darunter und 0,45 mm davor. Die Haltepads bleiben 0,9 mm lang wie
    # bei KiCad und JLCPCB, weil sie die Kraft der Büroklammer aufnehmen; für sie gilt eine eigene DRC-Regel mit
    # 0,15 mm zum Loch (rueck_sch.py, DRU).
    # KiCad 10 hat kein 3D-Modell dazu: Gehäuse 4,5 x 2,56 x 3,3 mm (y -1,35 bis 1,21), Stößel 2 x 2 mm um die Achse
    # 1,7 mm über der Platine bis y = 2,04 (Datenblatt S. 1).
    wrl.box_wrl(os.path.join(MODELS, "SKRTLAE010.wrl"), [(-2.25, -1.35, 2.25, 1.21, 0, 3.3)], color=(0.75, 0.75, 0.75))
    wrl.box_wrl(os.path.join(MODELS, "SKRTLAE010_stoessel.wrl"), [(-1.0, 1.21, 1.0, 2.04, 0.7, 2.7)],
                color=(0.15, 0.15, 0.15))
    name, text = kicad("Button_Switch_SMD", "SW_Push_1P1T-MP_NO_Horizontal_Alps_SKRTLAE010",
                       pad_y={"1": (-1.8, -0.5), "2": (-1.8, -0.5)},
                       model=(PRJ3D + "/SKRTLAE010.wrl", (0, 0, 0)))
    i = text.rstrip().rfind(")")
    stoessel = ('\t(model "%s/SKRTLAE010_stoessel.wrl" (offset (xyz 0 0 0)) (scale (xyz 1 1 1)) '
                '(rotate (xyz 0 0 0)))\n' % PRJ3D)
    text = text[:i] + stoessel + ")\n"
    out.append((name, text))
    # MAX98357A (TQFN-16 3 x 3, Maxim T1633): KiCad 10 hat zu diesem Footprint kein 3D-Modell; das Gehäuse ist
    # dasselbe wie beim TQFN-16 mit 1,6-mm-Pad (3 x 3 x 0,75 mm), nur das Pad darunter ist kleiner.
    out.append(kicad("Package_DFN_QFN", "TQFN-16-1EP_3x3mm_P0.5mm_EP1.23x1.23mm",
                     model=(KICAD3D + "/Package_DFN_QFN.3dshapes/TQFN-16-1EP_3x3mm_P0.5mm_EP1.6x1.6mm.step", (0, 0, 0))))
    # JST PH liegend (S2B, S5B), XKB TS-1187A und ESOP-8 haben in KiCad 10 kein 3D-Modell: Quader in der
    # Höhe aus dem jeweiligen Datenblatt (JST PH S. 1: 5,5 mm; TS-1187A 1,5 mm; ESOP-8 1,75 mm)
    out.append(kicad("Connector_JST", "JST_PH_S5B-PH-SM4-TB_1x05-1MP_P2.00mm_Horizontal", model_box=5.5))
    out.append(kicad("Connector_JST", "JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal", model_box=5.5))
    out.append(kicad("Button_Switch_SMD", "SW_Push_1P1T_XKB_TS-1187A", model_box=1.5))
    out.append(kicad("Package_SO", "SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.3mm", model_box=1.75))
    for name, text in out:
        open(os.path.join(LIB, name + ".kicad_mod"), "w", encoding="utf-8").write(text)
        print("geschrieben", name)


if __name__ == "__main__":
    main()
