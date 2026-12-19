"""Schaltplan, Projekt und Regeln der Rückplatine der Styr-Waage (styr-waage-rueck.*, im selben Ordner wie die
Hauptplatine, damit beide dieselbe Bibliothek und dieselben 3D-Modelle benutzen).

  python scripts/rueck_sch.py

Die Rückplatine liegt waagerecht am Boden an der Rückwand (masse.toml, [rueckplatine]). Auf ihr sitzt alles, was mit
Strom von außen und dem Akku zu tun hat: USB-C mit CC-Widerständen und ESD, Lader TP4056, Lastteilung, Akkuschutz
XB5353A, Akkubuchse, VBUS-Erkennung und der Akkuteiler mit abschaltbarem Fußpunkt. Dazu, unbestückt, die
Erweiterung: Qwiic-Buchse (I2C), Stiftleiste mit 3V3, SYS, GND, zwei GPIOs und UART0, ein Lochrasterfeld. Das
Kabel zur Hauptplatine ist ein FFC 24P (Belegung CABLE24 in waage_sch.py, Kabelpin k = Steckerpad k hier).
Symbole und Hilfsfunktionen kommen aus waage_sch.py; die Teileliste hier ist eigene.
"""
import copy
import json
import os
import sys
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
PL = os.path.dirname(HERE)
HW = PL
sys.path.insert(0, HERE)
import waage_sch as W  # noqa: E402  (baut die Hauptplatine im Speicher, schreibt nichts)
import gen_project  # noqa: E402

G = W.G
PROJECT = "styr-waage-rueck"
G.PROJECT = PROJECT
G.REV = "A"
G.NOT_IN_BOM = ("#", "TP", "H", "LR", "J4", "J5")       # J4, J5: Erweiterung, unbestückt
G.NS = uuid.UUID("0b7d33a1-6f42-4c55-9e1a-77c2d1e90f13")
G.ROOT_UUID = G.uid("styr-waage-rueck-root")
SHEETS = ["usb_akku", "erweiterung"]
G.SHEET_UUID = {s: G.uid("sheet-" + s) for s in SHEETS}
G.PWR_COUNTER = 0
LIB = W.LIB
PARTS = {}


def P(ref, lib, sym, value, fp, lcsc, sheet, conn, rot=0):
    assert ref not in PARTS, ref
    PARTS[ref] = dict(ref=ref, lib=lib, sym=sym, value=value, fp=fp, lcsc=lcsc, sheet=sheet, conn=conn, rot=rot,
                      extra={})


def R(ref, value, sheet, p1, p2, fp=None, lcsc=None):
    P(ref, "Device", "R", value, fp or W.R04, lcsc or W.L_R[value], sheet, {"1": p1, "2": p2}, rot=90)


def C(ref, value, sheet, p1, p2):
    P(ref, "Device", "C", value, W.L_C[value][1], W.L_C[value][0], sheet, {"1": p1, "2": p2}, rot=90)


S1, S2 = SHEETS
# USB-C HRO TYPE-C-31-M-12 (C165948, masse.toml buchse): 5,1 k an CC1 und CC2, ESD-Array SRV05-4A an D+, D-, CC1,
# CC2 (Pins 1, 3, 4, 6 I/O, 2 GND, 5 VCC, S. 1), VCC an VBUS
P("J1", G.PROJLIB, "USB_C_HRO_16P", "TYPE-C-31-M-12", LIB + "USB_C_Receptacle_HRO_TYPE-C-31-M-12", "C165948", S1,
  {"A4": "VBUS", "B9": "VBUS", "A9": "VBUS", "B4": "VBUS", "A5": "CC1", "B5": "CC2", "A6": "USB_DP",
   "B6": "USB_DP", "A7": "USB_DN", "B7": "USB_DN", "A8": "NC", "B8": "NC", "A1": "GND", "A12": "GND",
   "B1": "GND", "B12": "GND", "SH": "GND"})
R("R1", "5.1k", S1, "CC1", "GND")
R("R2", "5.1k", S1, "CC2", "GND")
P("U1", G.PROJLIB, "SRV05-4A", "SRV05-4A", "Package_TO_SOT_SMD:SOT-23-6", "C20615829", S1,
  {"1": "USB_DP", "3": "USB_DN", "4": "CC2", "6": "CC1", "2": "GND", "5": "VBUS"})
C("C1", "10u 25V", S1, "VBUS", "GND")                     # USB: höchstens 10 uF an VBUS
# CC1/CC2 über 10 k zur Hauptplatine (ADC2, GPIO50/51): Strom, den die Quelle anbietet (0,25-0,61 V Standard,
# 0,70-1,16 V 1,5 A, 1,31-2,04 V 3 A am 5,1-k-Rd)
R("R3", "10k", S1, "CC1", "CC1_ADC")
R("R4", "10k", S1, "CC2", "CC2_ADC")
# Lastteilung mit dem Power-Mux TPS2116 (C3235557, PRUEFUNG 2.1): VIN1 = VBUS hat Vorrang, VIN2 = Akku. MODE an
# VBUS (Prioritätsbetrieb), PR1 über 330 k / 100 k an VBUS: Umschalten bei VBUS = VREF x 4,3 = 3,96 bis 4,64 V
# (VREF 0,92 bis 1,08 V, S. 6). Umschalten ist break-before-make, typisch 6,2 bis 8 us (S. 7); der neue Kanal
# schaltet erst ein, wenn SYS auf seine Eingangsspannung gefallen ist (S. 12). SYS sinkt dabei höchstens um
# I x tSW / C unter den Umschaltpunkt: 1,2 A x 16 us (doppelte typische Zeit) / 56 uF (vier 22 uF, bei 4 V je
# etwa 13 uF, und die Eingangskondensatoren der Hauptplatine) = 0,34 V. USB abziehen: SYS >= min(VBAT, 3,96 -
# 0,34 = 3,62 V); USB anstecken: SYS >= VBAT - 0,34 V. Mit USB speist VBUS über 50 mOhm, der Akku lädt ohne Last.
# Ruhestrom aus dem Akku 1,35 uA typisch, 3,7 uA höchstens bis 85 °C (S. 5); kein Sperrstrom einer Schottkydiode.
P("U4", G.PROJLIB, "TPS2116", "TPS2116", "Package_TO_SOT_SMD:SOT-583-8", "C3235557", S1,
  {"3": "VBUS", "6": "VBAT", "4": "PR1", "5": "VBUS", "1": "GND", "2": "SYS", "7": "SYS", "8": "NC"})
R("R5", "330k", S1, "VBUS", "PR1", fp=W.R06, lcsc="C23137")
R("R15", "100k", S1, "PR1", "GND")
C("C2", "22u 25V", S1, "SYS", "GND")
C("C7", "22u 25V", S1, "SYS", "GND")
C("C8", "22u 25V", S1, "SYS", "GND")
# Lader TP4056 (C16581): 2,2 k an PROG = 425 bis 575 mA (S. 4), CE an VCC. TEMP mit NTC: Unter 45 % oder über
# 80 % von VCC hält er das Laden an (S. 5: 43 bis 45 % und 80 bis 82 %; S. 10 bis 11). R1 = 4,7 k + 1,5 k = 6,2 k
# von VBUS, NTC Murata NCP15XH103F03RC (10 k, B25/50 = 3380 K, 1 %) nach GND, ohne R2 (S. 11: nur eine Grenze
# wichtig). Heiß: 45 % von VCC bei R_NTC = 0,818 x 6,2 k = 5,07 k, also 42,7 °C; bei 43 % (Grenze) 4,68 k, 45,2 °C.
# Kalt: 80 % bei R_NTC = 4 x 6,2 k = 24,8 k, etwa +3 °C, bei 82 % 28,2 k, etwa 0 °C. Der Teiler hängt an VBUS:
# ohne USB fließt nichts aus dem Akku. Der NTC sitzt am linken Rand neben dem Akku, weit vom TP4056.
P("U2", G.PROJLIB, "TP4056", "TP4056", LIB + "SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.3mm", "C16581", S1,
  {"4": "VBUS", "8": "VBUS", "1": "TEMP", "2": "PROG", "3": "GND", "9": "GND", "5": "VBAT", "7": "CHG_N",
   "6": "STDBY_N"})
R("R6", "2.2k", S1, "PROG", "GND")
R("R17", "4.7k", S1, "VBUS", "TEMP_R")
R("R18", "1.5k", S1, "TEMP_R", "TEMP")
P("TH1", "Device", "Thermistor_NTC", "10k B3380", W.R04, "C77131", S1, {"1": "TEMP", "2": "GND"})
C("C3", "10u 25V", S1, "VBAT", "GND")
# Akku an JST PH 2-polig stehend (C160352): Pin 1 Plus, Pin 2 Minus (SparkFun-Belegung, docs/zukaufteile.md).
# XB5353A (C80628) auf der Minusseite: GND an Zellminus (BATN), VM an die Masse der Platine, VDD über 100 Ohm vom
# Pluspol, 100 nF zwischen VDD und GND (Typische Schaltung S. 1).
P("J2", G.PROJLIB, "JST_PH_2", "Akku PH2", LIB + "JST_PH_B2B-PH-SM4-TB_1x02-1MP_P2.00mm_Vertical", "C160352", S1,
  {"1": "VBAT", "2": "BATN", "MP": "NC"})
P("U3", G.PROJLIB, "XB5353A", "XB5353A", "Package_TO_SOT_SMD:SOT-23-5", "C80628", S1,
  {"1": "NC", "2": "BATN", "3": "XB_VDD", "4": "GND", "5": "GND"})
R("R7", "100", S1, "VBAT", "XB_VDD")
C("C4", "100n", S1, "XB_VDD", "BATN")
# USB erkennen: 100 k / 100 k von VBUS, 2,5 bis 2,75 V am LP-GPIO6 der Hauptplatine (weckt beim Einstecken)
R("R8", "100k", S1, "VBUS", "VBUS_DET")
R("R9", "100k", S1, "VBUS_DET", "GND")
# Akkuspannung: Teiler 1 M / 1 M, Fußpunkt über 2N7002 abschaltbar (BAT_MESS_EN, GPIO42), 1 nF hier und am
# ADC-Pin der Hauptplatine: 500 k x 2 nF = 1 ms
P("Q2", "Transistor_FET", "2N7002", "2N7002", W.SOT23, W.L_2N7002, S1, {"1": "BAT_MESS_EN", "2": "GND", "3": "BATDIV_LO"})
R("R10", "1M", S1, "VBAT", "VBAT_ADC")
R("R11", "1M", S1, "VBAT_ADC", "BATDIV_LO")
R("R12", "1M", S1, "BAT_MESS_EN", "GND")
C("C5", "1n", S1, "VBAT_ADC", "GND")
# Kabel zur Hauptplatine: FFC 24P, Kabelpin k = Steckerpad k (Pad 1 links, Öffnung zur Vorderkante)
conn = {str(k): net for k, net in W.CABLE24.items()}
conn["25"] = conn["26"] = "GND"
P("J3", G.PROJLIB, "FPC24", "KH-FPC1.0-24P", LIB + "FPC_Kinghelm_KH-FPC1.0-H2.0-24P", "C5123103", S1, conn)
C("C6", "100n", S1, "+3V3", "GND")
# Reset-Taster hinter einem Nadelloch in der Rückwand: Alps SKRTLAE010 (C110293), seitlich betätigt, Stößel zur
# Rückwand. Zieht RST_KABEL (Kabelpin 3) auf GND; auf der Hauptplatine liegt R78 (470 Ohm) direkt an J1 Pad 3
# zwischen Kabel und CHIP_EN (10 k nach 3V3 und 1 uF): 3,33 V x 470 / 10,47 k = 0,15 V, unter VIL_nRST = 0,15 x VDD
# = 0,49 V bei 3,24 V (Chipdatenblatt S. 90). Die 470 Ohm begrenzen den Entladestrom der 1 uF auf 7 mA. Haltepads
# und Kontakt 1/3 an GND, Kontakt 2 an RST_KABEL: Ein Funke über die Büroklammer an den Kunststoffstößel springt
# auf GND oder geht über 470 Ohm in die 1 uF an EN (8 kV aus 150 pF heben sie um höchstens 1,2 V); keine ESD-Diode.
P("SW1", G.PROJLIB, "SKRT", "RESET", LIB + "SW_Push_1P1T-MP_NO_Horizontal_Alps_SKRTLAE010", "C110293",
  S1, {"1": "GND", "MP": "GND", "2": "RST_KABEL"})
for i, net in enumerate(("GND", "VBUS", "VBAT", "BATN", "XB_VDD", "+3V3")):
    P("#FLG%d" % (i + 1), "power", "PWR_FLAG", "PWR_FLAG", "", None, S1, {"1": net})

# Erweiterung: Qwiic (JST SH 4P, SparkFun-Belegung 1 GND, 2 3V3, 3 SDA, 4 SCL) und Stiftleiste 1 x 7, beide
# unbestückt; I2C-Pull-ups 4,7 k bestückt (eigener Bus, GPIO54/55)
P("J4", G.PROJLIB, "JST_SH_4", "Qwiic", "Connector_JST:JST_SH_SM04B-SRSS-TB_1x04-1MP_P1.00mm_Horizontal", "C160404",
  S2, {"1": "GND", "2": "+3V3", "3": "EXT_SDA", "4": "EXT_SCL", "MP": "GND"})
P("J5", "Connector_Generic", "Conn_01x07", "Erweiterung", "Connector_PinHeader_2.54mm:PinHeader_1x07_P2.54mm_Vertical",
  "", S2, {"1": "+3V3", "2": "SYS", "3": "GND", "4": "EXT_IO1", "5": "EXT_IO2", "6": "TXD0", "7": "RXD0"})
R("R13", "4.7k", S2, "+3V3", "EXT_SDA")
R("R14", "4.7k", S2, "+3V3", "EXT_SCL")
P("LR1", "Mechanical", "MountingHole", "Lochraster", LIB + "Lochraster_7x7_P2.54mm", "", S2, {})
TEST_PADS = (("VBUS", "VBUS"), ("VBAT", "VBAT"), ("SYS", "SYS"), ("GND", "GND"))
for i, (net, label) in enumerate(TEST_PADS):
    P("TP%d" % (i + 1), "Connector", "TestPoint", label, W.TP_FP, "", S2, {"1": net})
for i in range(1, 5):
    P("H%d" % i, "Mechanical", "MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3", "", S2, {})


for p in PARTS.values():
    if p["ref"].startswith("#"):
        continue
    if p["lcsc"]:
        path = os.path.join(PL, "fab", "jlc_parts", p["lcsc"] + ".json")
        d = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
        p["extra"]["MPN"] = d.get("componentModelEn") or ""
        if not p["extra"]["MPN"]:
            raise SystemExit("keine MPN für %s (%s)" % (p["ref"], p["lcsc"]))
    else:
        p["extra"]["MPN"] = "n/a"

_sheets_of = {}
for p in PARTS.values():
    for net in p["conn"].values():
        if net != "NC" and net not in G.POWER_NETS:
            _sheets_of.setdefault(net, set()).add(p["sheet"])
G.GLOBAL_NETS = {n for n, s in _sheets_of.items() if len(s) > 1}

NOTES = {
    "usb_akku": "USB-C mit ESD, Lader TP4056 500 mA, Lastteilung mit Power-Mux TPS2116, Akku an JST PH mit XB5353A, "
                "VBUS-Erkennung, Akkuteiler mit abschaltbarem Fußpunkt, FFC 24P zur Hauptplatine.",
    "erweiterung": "Unbestückt: Qwiic (I2C, GPIO54/55), Stiftleiste 3V3, SYS, GND, GPIO52, GPIO53, TX0, RX0; "
                   "Lochraster 7 x 7.",
}


def schematic():
    out = {}
    for name in SHEETS:
        sh = G.Sheet(name)
        sh.flow([p for p in PARTS.values() if p["sheet"] == name], xmax=400.0)
        extra = ('\t(text "%s" (exclude_from_sim no) (at 22.86 20.32 0) (effects (font (size 2 2)) (justify left bottom)) '
                 '(uuid "%s"))\n' % (NOTES[name], G.uid("note/" + name)))
        out[name] = sh.render(G.title_block("Styr-Waage Rückplatine - " + name), extra).replace('(paper "A4")',
                                                                                              '(paper "A3")')
    root = G.Sheet("root")
    items = []
    x, y = 38.1, 40.64
    for i, name in enumerate(SHEETS):
        items.append(
            '(sheet (at %s %s) (size 50.8 25.4) (exclude_from_sim no) (in_bom yes) (on_board yes) (dnp no) '
            '(fields_autoplaced yes) (stroke (width 0.1524) (type solid)) (fill (color 0 0 0 0.0000)) (uuid "%s") '
            '(property "Sheetname" "%s" (at %s %s 0) (effects (font (size 1.27 1.27)) (justify left bottom))) '
            '(property "Sheetfile" "%s.kicad_sch" (at %s %s 0) (effects (font (size 1.27 1.27)) (justify left top))) '
            '(instances (project "%s" (path "/%s" (page "%d")))))'
            % (G.fmt(x), G.fmt(y), G.SHEET_UUID[name], name, G.fmt(x), G.fmt(y - 0.7), name, G.fmt(x),
               G.fmt(y + 25.4 + 0.6), PROJECT, G.ROOT_UUID, i + 2))
        x += 76.2
    items.append('(text "Styr-Waage Rückplatine rev A: USB-C, Lader, Akku, Erweiterung. 2 Lagen, 72 x 30 mm." '
                 '(exclude_from_sim no) (at 38.1 100 0) (effects (font (size 1.5 1.5)) (justify left bottom)) (uuid "%s"))'
                 % G.uid("root-note"))
    root.items = items
    out[PROJECT] = root.render(G.title_block("Styr-Waage Rückplatine"))
    return out


def project():
    pro = copy.deepcopy(gen_project.pro)
    pro["meta"]["filename"] = PROJECT + ".kicad_pro"
    nc = gen_project.netclass
    # POWER mit 0,3 mm: passt an die Pins des TPS2116 (0,5 mm Raster). route.py verbreitert die Bahnen danach auf
    # 0,6 mm, wo Platz ist (ZIELBREITE dort)
    pro["net_settings"]["classes"] = [nc("Default", 0.2, 0.15, 2147483647), nc("POWER", 0.3, 0.2, 0),
                                      nc("USB", 0.2, 0.2, 2)]
    pats = {"POWER": ["VBUS", "SYS", "VBAT", "BATN"], "USB": ["USB_DP", "USB_DN"]}
    pro["net_settings"]["netclass_patterns"] = [{"netclass": c, "pattern": q} for c, ps in pats.items() for p in ps
                                                for q in (p, "*/" + p)]
    pro["board"]["design_settings"]["track_widths"] = [0.0, 0.2, 0.3, 0.6]
    # JLCPCB 2 Lagen (references/jlcpcb.md, Seite gelesen 2026-12-18): wie die Hauptplatine
    pro["board"]["design_settings"]["rules"].update({
        "min_clearance": 0.15, "min_track_width": 0.15, "min_hole_clearance": 0.3, "min_hole_to_hole": 0.5,
        "min_copper_edge_clearance": 0.3, "min_via_diameter": 0.6, "min_through_hole_diameter": 0.3,
        "min_via_annular_width": 0.15, "min_text_height": 1.0, "min_text_thickness": 0.15,
        "min_silk_clearance": 0.15})
    return pro


DRU = '''(version 1)

# Styr-Waage Rückplatine: JLCPCB-Ring um durchkontaktierte Bauteilbohrungen, Via zu Via 0,3 mm.
(rule "pth_annular_ring"
    (condition "A.Type == 'pad' && A.isPlated() && A.Hole_Size_X > 0.4mm")
    (constraint annular_width (min 0.2mm)))
(rule "via_via"
    (condition "A.Type == 'via' && B.Type == 'via'")
    (constraint hole_to_hole (min 0.3mm)))
# Reset-Taster SKRTLAE010: Haltepads 0,9 mm lang wie in JLCPCBs Footprint, sie nehmen die Kraft der Büroklammer
# auf. Zu den Löchern der eigenen Zapfen bleiben 0,15 mm.
(rule "skrt_haltepads"
    (condition "A.memberOfFootprint('SW1') && B.memberOfFootprint('SW1')")
    (constraint hole_clearance (min 0.15mm)))
'''


def main():
    files = schematic()
    for name, text in files.items():
        open(os.path.join(HW, name + ".kicad_sch"), "w", encoding="utf-8").write(text)
    print("%d Blätter, %d Teile" % (len(files), len([r for r in PARTS if not r.startswith("#")])))
    json.dump(project(), open(os.path.join(HW, PROJECT + ".kicad_pro"), "w", encoding="utf-8"), indent=2)
    open(os.path.join(HW, PROJECT + ".kicad_dru"), "w", encoding="utf-8").write(DRU)



if __name__ == "__main__":
    main()
