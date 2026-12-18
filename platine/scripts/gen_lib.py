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


def fpc6():
    """Kinghelm KH-FPC1.0-H2.0SMT-6P-QCHF (C5123095), 6 Kontakte 1,0 mm, oben und unten, 2,0 mm hoch.

    Zeichnung S. 1: Raster 1,00, Lötfahnen hinten (Seitenansicht: Kabel von links, Fahne rechts unten),
    Haltepads seitlich. Lage aus JLCPCBs Footprint: Pads bei y = -1,54, Haltepads 1,6 x 2,8 bei
    x = +-5,0, y = +1,54. Pad 1 links, wenn die Padreihe oben ist. Padbreite 0,5 statt JLCPCBs 0,3
    (mehr Lot, 0,5 mm Abstand bleibt).
    """
    fp = FP("FPC_Kinghelm_KH-FPC1.0-H2.0-6P", "FPC 6P 1.0mm dual contact, Kinghelm KH-FPC1.0-H2.0SMT-6P-QCHF")
    for k in range(1, 7):
        fp.pad(k, -2.5 + (k - 1) * 1.0, -1.54, 0.5, 1.3)
    fp.pad(7, 5.0, 1.54, 1.6, 2.8)
    fp.pad(8, -5.0, 1.54, 1.6, 2.8)
    fp.line(-5.0, -0.95, -3.6, -0.95)
    fp.line(3.6, -0.95, 5.0, -0.95)
    fp.line(-4.0, 3.55, 4.0, 3.55)
    fp.poly([(-3.2, -1.54), (-3.8, -1.89), (-3.8, -1.19)])           # Pin-1-Dreieck links neben Pad 1
    fp.rect(-5.0, -1.4, 5.0, 3.5, "F.Fab", 0.1)
    fp.rect(-6.05, -2.45, 6.05, 3.8, "F.CrtYd", 0.05)
    model = "FPC_6P_1.0_H2.0.wrl"
    wrl.box_wrl(os.path.join(MODELS, model), [(-5.5, -1.4, 5.5, 3.5, 0, 2.0)], color=(0.85, 0.85, 0.8))
    fp.model(PRJ3D + "/" + model)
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


def usb_cb16():
    """SHOU HAN TYPE-C 16P CB1.6 073 (C2906290), USB-C 16 Pins, 1,6 mm in die Platine versenkt.

    Zeichnung S. 1 (platine/datasheets/lcsc_C2906290_...): Gehäuse 8,94 breit, 6,5 lang, 3,16 hoch; die Lötfahnen
    liegen 1,60 über der Unterkante, das Gehäuse sitzt also 1,6 mm unter der Bestückungsseite in einem
    Ausschnitt der Platine. Pads und Schlitze aus JLCPCBs Footprint (easyeda_fp.py C2906290, gleiche Lage wie
    die Zeichnung: Schlitzabstand 4,00, vorderer Schlitz 2,10 vor dem Steckgesicht): 16 Pads 0,3 x 1,1 bei
    y = -2,575 (A1 und B12, A4 und B9, B4 und A9, B1 und A12 liegen 0,3 mm auseinander und gehören je zum
    selben Netz), Schlitze bei x = +-5,62, y = -1,425 (Pad 1,0 x 1,7) und y = +2,575 (Pad 1,0 x 2,1).
    Ausschnitt 9,30 mm breit von y = -1,824 bis zur Kante; Steckgesicht bei y = +4,676. Den Ausschnitt zeichnet
    waage_board.py in den Platinenumriss. Ursprung wie bei JLCPCB.
    """
    fp = FP("USB_C_SHOU_TYPE-C-16P-CB1.6", "USB-C 16P mid mount sink 1.6 mm, SHOU HAN TYPE-C 16P CB1.6 073")
    xs = {"A1": -3.35, "B12": -3.05, "A4": -2.55, "B9": -2.25, "B8": -1.75, "A5": -1.25, "B7": -0.75, "A6": -0.25,
          "A7": 0.25, "B6": 0.75, "A8": 1.25, "B5": 1.75, "B4": 2.25, "A9": 2.55, "B1": 3.05, "A12": 3.35}
    for num, x in xs.items():
        fp.pad(num, x, -2.575, 0.3, 1.1)
    for x in (-5.62, 5.62):
        fp.pad("SH", x, -1.425, 1.0, 1.7, kind="thru_hole", shape="oval", drill=(0.6, 1.2))
        fp.pad("SH", x, 2.575, 1.0, 2.1, kind="thru_hole", shape="oval", drill=(0.6, 1.4))
    fp.rect(-4.47, -1.824, 4.47, 4.676, "F.Fab", 0.1)           # kein Druck: die Buchse steckt im Ausschnitt

    fp.rect(-6.4, -3.4, 6.4, 4.9, "F.CrtYd", 0.05)
    model = "USB_C_CB1.6.wrl"
    wrl.box_wrl(os.path.join(MODELS, model), [(-4.47, -1.824, 4.47, 4.676, -1.6, 1.56)], color=(0.75, 0.75, 0.78))
    fp.model(PRJ3D + "/" + model)
    return fp


def kicad(lib, name, out_name=None, drop_silk=None, model_box=None, model=None):
    """Footprint aus KiCads Bibliothek, Bestückungsdruck auf 0,15 mm verbreitert; optional Linien
    entfernen (drop_silk(start, end) -> True) und ein Ersatzmodell (Quader über dem Fab-Umriss,
    Höhe model_box) oder ein anderes KiCad-Modell (model = (Pfad, Versatz)) setzen."""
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
    for fp in (wroom3(), fpc40(), fpc6(), ec12d(), usb_cb16()):
        out.append((fp.name, fp.text()))

    # JST PH liegend (S2B, S5B), XKB TS-1187A und ESOP-8 haben in KiCad 10 kein 3D-Modell: Quader in der
    # Höhe aus dem jeweiligen Datenblatt (JST PH S. 1: 5,5 mm; TS-1187A 1,5 mm; ESOP-8 1,75 mm)
    out.append(kicad("Connector_JST", "JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal", model_box=5.5))
    out.append(kicad("Connector_JST", "JST_PH_S5B-PH-SM4-TB_1x05-1MP_P2.00mm_Horizontal", model_box=5.5))
    out.append(kicad("Button_Switch_SMD", "SW_Push_1P1T_XKB_TS-1187A", model_box=1.5))
    out.append(kicad("Package_SO", "SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.3mm", model_box=1.75))
    for name, text in out:
        open(os.path.join(LIB, name + ".kicad_mod"), "w", encoding="utf-8").write(text)
        print("geschrieben", name)


if __name__ == "__main__":
    main()
