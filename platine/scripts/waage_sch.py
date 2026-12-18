"""Schaltplan, Projektdatei, Entwurfsregeln und Bibliothekstabellen der Styr-Waage rev A.

  python scripts/waage_sch.py

Schreibt styr-waage.kicad_sch mit vier Blättern (versorgung, rechner, display, wandler),
styr-waage.kicad_pro, styr-waage.kicad_dru, fp-lib-table, sym-lib-table und lib/StyrWaage.kicad_sym.
Die Teileliste unten ist die Schaltung: je Teil ein Aufruf mit Referenz, Symbol, Wert, Footprint,
LCSC-Nummer und Pin-zu-Netz-Tabelle. Neben jeder nicht offensichtlichen Verbindung steht die
Datenblattstelle. Netze auf mehreren Blättern werden globale Labels.
"""
import copy
import json
import os
import sys
import uuid

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import schlib as G  # noqa: E402
import gen_project  # noqa: E402

PROJECT = "styr-waage"
G.PROJECT = PROJECT
G.PROJLIB = "StyrWaage"
G.REV = "A"
G.NOT_IN_BOM = ("#", "TP", "H")
G.NS = uuid.UUID("5c1e0a7e-8b3d-4f21-9a6c-2d7e4b19c3a8")
G.ROOT_UUID = G.uid("styr-waage-root")
SHEETS = ["versorgung", "rechner", "display", "wandler"]
G.SHEET_UUID = {s: G.uid("sheet-" + s) for s in SHEETS}
G.POWER_NETS = {"GND": ("power", "GND"), "+3V3": ("power", "+3V3"), "VBUS": ("power", "VBUS"),
                "GNDA": ("power", "GNDA"), "SYS": ("StyrWaage", "SYS"), "VBAT": ("StyrWaage", "VBAT"),
                "+3V3A": ("StyrWaage", "+3V3A")}

LIB = "StyrWaage:"
R04 = "Resistor_SMD:R_0402_1005Metric"
R06 = "Resistor_SMD:R_0603_1608Metric"
C04 = "Capacitor_SMD:C_0402_1005Metric"
C08 = "Capacitor_SMD:C_0805_2012Metric"
SOT23 = "Package_TO_SOT_SMD:SOT-23"
SOT235 = "Package_TO_SOT_SMD:SOT-23-5"

PARTS = {}


def P(ref, lib, sym, value, fp, lcsc, sheet, conn, rot=0):
    assert ref not in PARTS, ref
    PARTS[ref] = dict(ref=ref, lib=lib, sym=sym, value=value, fp=fp, lcsc=lcsc, sheet=sheet, conn=conn, rot=rot,
                      extra={})


def R(ref, value, sheet, p1, p2, fp=R04, lcsc=None):
    P(ref, "Device", "R", value, fp, lcsc or L_R[value], sheet, {"1": p1, "2": p2}, rot=90)


def C(ref, value, sheet, p1, p2, fp=None, lcsc=None):
    P(ref, "Device", "C", value, fp or L_C[value][1], lcsc or L_C[value][0], sheet, {"1": p1, "2": p2}, rot=90)


# LCSC-Nummern (Basic, abgefragt 2026-12-18 mit werkzeuge/teile.py). Widerstände 0402 1 %.
L_R = {"22": "C25092", "100": "C25076", "470": "C25117", "1k": "C11702", "2.2k": "C25879", "4.7k": "C25900",
       "5.1k": "C25905", "10k": "C25744", "22k": "C25768", "100k": "C25741", "1M": "C26083", "0": "C17168"}
L_C = {"100n": ("C1525", C04), "10n": ("C15195", C04), "1u": ("C52923", C04),
       "10u 25V": ("C15850", C08), "22u 25V": ("C45783", C08), "1u 50V": ("C28323", C08)}
L_AO3401 = "C15127"   # AO3401A, P-FET SOT-23: 1 G, 2 S, 3 D (Datenblatt S. 1)
L_2N7002 = "C8545"    # 2N7002 SOT-23: 1 G, 2 S, 3 D
L_SS210 = "C14996"    # SS210 SMA, 100 V 2 A: Pad 1 Kathode
L_1N4148 = "C2128"    # 1N4148WS SOD-323: Pad 1 Kathode

# ----------------------------------------------------------------------------- eigene Symbole
GND_PADS = "+".join(str(p) for p in [1, 2, 26, 47, 48] + list(range(72, 91)) + [92, 93, 94, 95, 96, 97, 98, 99])
G.IC_SYMBOLS.update({
    # ESP32-S31-WROOM-3, Tabelle 3-1 im Moduldatenblatt v0.7 S. 14-15 (platine/datasheets/)
    "ESP32-S31-WROOM-3": ("U", LIB + "ESP32-S31-WROOM-3", "", "ESP32-S31 module, Wi-Fi 6, 16 MB flash, 16 MB PSRAM",
                          [("3+4", "3V3", "power_in"), ("5", "EN", "input"), None,
                           ("8", "IO0", "bidirectional"), ("9", "IO1", "bidirectional"),
                           ("6", "IO2", "bidirectional"), ("7", "IO3", "bidirectional"),
                           ("10", "IO4", "bidirectional"), ("11", "IO5", "bidirectional"),
                           ("12", "IO6", "bidirectional"), ("13", "IO7", "bidirectional"), None]
                          + [("%d" % (14 + i), "IO%d" % (8 + i), "bidirectional") for i in range(12)] + [None]
                          + [("%d" % (27 + i), "IO%d" % (20 + i), "bidirectional") for i in range(6)] + [None]
                          + [("33", "NC", "no_connect"), ("34", "NC", "no_connect"), ("35", "NC", "no_connect"),
                             ("36", "NC", "no_connect"), ("37", "NC", "no_connect"), ("38", "NC", "no_connect"),
                             ("39", "NC", "no_connect"), ("91", "NC", "no_connect"), None,
                             (GND_PADS, "GND", "power_in")],
                          [("40", "USB_DP", "bidirectional"), ("41", "USB_DM", "bidirectional"), None,
                           ("42", "IO33", "bidirectional"), ("43", "IO34", "bidirectional"),
                           ("44", "IO35", "bidirectional"), ("45", "IO36", "bidirectional"),
                           ("46", "IO37", "bidirectional"), ("49", "IO38", "bidirectional"),
                           ("50", "IO39", "bidirectional"), ("51", "IO40", "bidirectional"), None]
                          + [("%d" % (52 + i), "IO%d" % (42 + i), "bidirectional") for i in range(16)] + [None]
                          + [("68", "TX0", "bidirectional"), ("69", "RX0", "bidirectional"),
                             ("70", "IO60", "bidirectional"), ("71", "IO61", "bidirectional")]),
    # TI TLV62569DBV: 1 EN, 2 GND, 3 SW, 4 VIN, 5 FB (Datenblatt S. 3)
    "TLV62569DBV": ("U", "Package_TO_SOT_SMD:SOT-23-5", "", "2 A buck converter",
                    [("4", "VIN", "power_in"), ("1", "EN", "input"), ("2", "GND", "power_in")],
                    [("3", "SW", "power_out"), ("5", "FB", "input")]),
    # Richtek RT9080-33GJ5 TSOT-23-5: 1 VIN, 2 GND, 3 EN, 4 NC, 5 VOUT (Datenblatt S. 2)
    "RT9080-33": ("U", "Package_TO_SOT_SMD:TSOT-23-5", "", "600 mA LDO 3.3 V, 2 uA",
                  [("1", "VIN", "power_in"), ("3", "EN", "input"), ("2", "GND", "power_in")],
                  [("5", "VOUT", "power_out"), ("4", "NC", "no_connect")]),
    # Chipsea CS1237 SOP-8: 1 REFIN, 2 GND, 3 AINN, 4 AINP, 5 SCLK, 6 DRDY/DOUT, 7 VDD, 8 REFOUT (S. 9)
    "CS1237": ("U", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", "", "24-bit sigma-delta ADC, PGA 128",
               [("7", "VDD", "power_in"), ("1", "REFIN", "input"), ("4", "AINP", "input"), ("3", "AINN", "input"),
                ("2", "GND", "power_in")],
               [("5", "SCLK", "input"), ("6", "DRDY/DOUT", "bidirectional"), ("8", "REFOUT", "no_connect")]),
    # TOPPOWER TP4056 ESOP-8: 1 TEMP, 2 PROG, 3 GND, 4 VCC, 5 BAT, 6 STDBY, 7 CHRG, 8 CE, EP (S. 8 Pin Functions)
    "TP4056": ("U", LIB + "SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.3mm", "", "Li-Ion charger 1 A",
               [("4", "VCC", "power_in"), ("8", "CE", "input"), ("1", "TEMP", "input"), ("2", "PROG", "passive"),
                ("3+9", "GND", "power_in")],
               [("5", "BAT", "passive"), ("7", "~{CHRG}", "open_collector"), ("6", "~{STDBY}", "open_collector")]),
    # XySemi XB5353A SOT-23-5: 1 VT (nicht benutzen), 2 GND (Zellminus), 3 VDD, 4+5 VM (Packminus) (S. 2)
    "XB5353A": ("U", "Package_TO_SOT_SMD:SOT-23-5", "", "1-cell Li-Ion protection with MOSFET",
                [("3", "VDD", "power_in"), ("2", "GND", "power_in")],
                [("4+5", "VM", "passive"), ("1", "VT", "no_connect")]),
    # TI TPS61169 SC70-5: 1 SW, 2 GND, 3 FB, 4 CTRL, 5 VIN (S. 3)
    "TPS61169": ("U", "Package_TO_SOT_SMD:SOT-353_SC-70-5", "", "38 V boost WLED driver",
                 [("5", "VIN", "power_in"), ("4", "CTRL", "input"), ("2", "GND", "power_in")],
                 [("1", "SW", "passive"), ("3", "FB", "input")]),
    # hongjiacheng SRV05-4A SOT-23-6: 1, 3, 4, 6 I/O, 2 GND (VN), 5 VCC (VP) (S. 1)
    "SRV05-4A": ("U", "Package_TO_SOT_SMD:SOT-23-6", "", "4-line ESD array 5 V",
                 [("5", "VP", "passive"), ("1", "IO1", "passive"), ("3", "IO2", "passive"), ("2", "VN", "passive")],
                 [("6", "IO4", "passive"), ("4", "IO3", "passive")]),
    # TI TLV803S SOT-23-3 (DBZ): 1 GND, 2 RESET (offener Drain), 3 VDD; Schwelle 2,93 V (S. 3, S. 5)
    "TLV803S": ("U", SOT23, "", "voltage supervisor 2.93 V, open drain",
                [("3", "VDD", "power_in"), ("1", "GND", "power_in")], [("2", "~{RESET}", "open_collector")]),
    # USB-C, USB 2.0, 16 Pins (Belegung nach der USB-C-Norm, Pinnamen wie in JLCPCBs Teiledaten zu C2906290)
    "USB_C_HRO_16P": ("J", LIB + "USB_C_SHOU_TYPE-C-16P-CB1.6", "", "USB 2.0 Type-C receptacle",
                      [("A4+B9+A9+B4", "VBUS", "passive"), None, ("A5", "CC1", "bidirectional"),
                       ("B5", "CC2", "bidirectional"), None, ("A6+B6", "D+", "bidirectional"),
                       ("A7+B7", "D-", "bidirectional"), None, ("A8", "SBU1", "bidirectional"),
                       ("B8", "SBU2", "bidirectional")],
                      [("A1+A12+B1+B12", "GND", "passive"), None, ("SH", "SHIELD", "passive")]),
    # XUNPU FPC-05FB-40PH20: 40 Kontakte, 41/42 Haltepads
    "FPC40": ("J", LIB + "FPC_XUNPU_FPC-05FB-40PH20", "", "FPC 40P 0.5 mm",
              [("%d" % k, "P%d" % k, "passive") for k in range(1, 21)],
              [("%d" % k, "P%d" % k, "passive") for k in range(21, 41)] + [None, ("41+42", "MP", "passive")]),
    "FPC6": ("J", LIB + "FPC_Kinghelm_KH-FPC1.0-H2.0-6P", "", "FPC 6P 1.0 mm",
             [("%d" % k, "P%d" % k, "passive") for k in range(1, 7)], [("7+8", "MP", "passive")]),
    # Alps EC12D: A, B Spuren, C gemeinsam, D/E Taster (Katalog S. 288-289), MP Haltelaschen
    "EC12D": ("SW", LIB + "Alps_EC12D_Switch_Vertical", "", "rotary encoder with push switch",
              [("A", "A", "passive"), ("C", "C", "passive"), ("B", "B", "passive")],
              [("E", "S1", "passive"), ("D", "S2", "passive"), ("MP", "MP", "passive")]),
    "JST_PH_2": ("J", LIB + "JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal", "", "JST PH 2P side entry",
                 [("1", "1", "passive"), ("2", "2", "passive")], [("MP", "MP", "passive")]),
    "JST_PH_5": ("J", LIB + "JST_PH_S5B-PH-SM4-TB_1x05-1MP_P2.00mm_Horizontal", "", "JST PH 5P side entry",
                 [("1", "1", "passive"), ("2", "2", "passive"), ("3", "3", "passive"), ("4", "4", "passive"),
                  ("5", "5", "passive")], [("MP", "MP", "passive")]),
})
G.IC_WIDTH.update({"ESP32-S31-WROOM-3": 12.7, "FPC40": 7.62})

# ============================================================================= Versorgung
# USB-C, 1,6 mm versenkt (SHOU HAN TYPE-C 16P CB1.6, C2906290): Das Gehäuse verlangt die Buchse in der Platinenebene
# (masse.toml, usb_mitte_n). 5,1 k an CC1 und CC2 (Gerät, 5 V Standardstrom), ESD-Array an D+, D-, CC1, CC2.
P("J1", G.PROJLIB, "USB_C_HRO_16P", "TYPE-C 16P CB1.6", LIB + "USB_C_SHOU_TYPE-C-16P-CB1.6", "C2906290",
  "versorgung", {"A4": "VBUS", "B9": "VBUS", "A9": "VBUS", "B4": "VBUS", "A5": "CC1", "B5": "CC2", "A6": "USB_DP",
                 "B6": "USB_DP", "A7": "USB_DN", "B7": "USB_DN", "A8": "NC", "B8": "NC", "A1": "GND", "A12": "GND",
                 "B1": "GND", "B12": "GND", "SH": "GND"})
R("R1", "5.1k", "versorgung", "CC1", "GND")
R("R2", "5.1k", "versorgung", "CC2", "GND")
P("U2", G.PROJLIB, "SRV05-4A", "SRV05-4A", "Package_TO_SOT_SMD:SOT-23-6", "C20615829", "versorgung",
  {"1": "USB_DP", "3": "USB_DN", "4": "CC2", "6": "CC1", "2": "GND", "5": "VBUS"})
C("C1", "10u 25V", "versorgung", "VBUS", "GND")              # USB: höchstens 10 uF an VBUS
# Lastteilung: Schottky VBUS -> SYS; P-FET zwischen Akku und SYS, Gate an VBUS mit 100 k nach GND. Mit USB ist
# Vgs = VBUS - SYS = +Vf, der FET sperrt, seine Bodydiode (Drain = Akku) liegt in Sperrrichtung. Ohne USB zieht
# der 100 k das Gate auf GND, Vgs = -VBAT, der FET leitet.
P("D1", "Device", "D_Schottky", "SS210", "Diode_SMD:D_SMA", L_SS210, "versorgung", {"1": "SYS", "2": "VBUS"})
P("Q1", "Transistor_FET", "AO3401A", "AO3401A", SOT23, L_AO3401, "versorgung", {"1": "VBUS", "2": "SYS", "3": "VBAT"})
R("R3", "100k", "versorgung", "VBUS", "GND")
C("C2", "22u 25V", "versorgung", "SYS", "GND")
# Lader TP4056 (C16581): 2,2 k an PROG = 425 bis 575 mA (S. 4), TEMP an GND schaltet die Temperaturmessung ab
# (S. 8), CE an VCC
P("U3", G.PROJLIB, "TP4056", "TP4056", LIB + "SOIC-8-1EP_3.9x4.9mm_P1.27mm_EP2.41x3.3mm", "C16581", "versorgung",
  {"4": "VBUS", "8": "VBUS", "1": "GND", "2": "PROG", "3": "GND", "9": "GND", "5": "VBAT", "7": "CHG_N",
   "6": "STDBY_N"})
R("R4", "2.2k", "versorgung", "PROG", "GND")
C("C3", "10u 25V", "versorgung", "VBAT", "GND")
# Akku an JST PH 2-polig, liegend (C54582899): Pin 1 Plus, Pin 2 Minus (SparkFun-Belegung, docs/zukaufteile.md).
# XB5353A (C80628) auf der Minusseite: GND an Zellminus (BATN), VM an die Masse der Platine, VDD über 100 Ohm vom
# Pluspol, 100 nF zwischen VDD und GND (Typische Schaltung S. 1).
P("J2", G.PROJLIB, "JST_PH_2", "Akku PH2", LIB + "JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal", "C54582899",
  "versorgung", {"1": "VBAT", "2": "BATN", "MP": "NC"})
P("U4", G.PROJLIB, "XB5353A", "XB5353A", "Package_TO_SOT_SMD:SOT-23-5", "C80628", "versorgung",
  {"1": "NC", "2": "BATN", "3": "XB_VDD", "4": "GND", "5": "GND"})
R("R5", "100", "versorgung", "VBAT", "XB_VDD")
C("C4", "100n", "versorgung", "XB_VDD", "BATN")
# Einschalten: Taster des Drehgebers zieht PWR_BTN auf GND. Q2 (P-FET, Source an SYS) schaltet dann EN_3V3 über D2
# ein. Der Rechner hält EN_3V3 über GPIO5 und D3. 1 M und 1 uF halten EN nach kurzem Druck etwa 1,4 s
# (bis EN unter 0,85 V fällt, TLV62569 S. 4), genug bis die Firmware GPIO5 setzt. GPIO2 liest den Taster über D4:
# gedrückt liegt er bei der Flussspannung (0,4 bis 0,6 V bei 33 uA) unter 0,25 x VDD.
R("R6", "4.7k", "versorgung", "SYS", "PWR_BTN")
C("C5", "100n", "versorgung", "PWR_BTN", "GND")
P("Q2", "Transistor_FET", "AO3401A", "AO3401A", SOT23, L_AO3401, "versorgung", {"1": "PWR_BTN", "2": "SYS",
                                                                               "3": "PWR_ON_D"})
P("D2", "Device", "D", "1N4148WS", "Diode_SMD:D_SOD-323", L_1N4148, "versorgung", {"1": "EN_3V3", "2": "PWR_ON_D"})
P("D3", "Device", "D", "1N4148WS", "Diode_SMD:D_SOD-323", L_1N4148, "versorgung", {"1": "EN_3V3", "2": "PWR_HOLD"})
P("D4", "Device", "D", "1N4148WS", "Diode_SMD:D_SOD-323", L_1N4148, "versorgung", {"1": "PWR_BTN", "2": "ENC_SW"})
R("R7", "1M", "versorgung", "EN_3V3", "GND")
C("C6", "1u", "versorgung", "EN_3V3", "GND")
R("R8", "100k", "versorgung", "+3V3", "ENC_SW")
# 3,3 V: TLV62569DBV (C141836), 2,2 uH und 22 uF nach Tabelle 4 (S. 9), FB-Teiler 100 k / 22 k:
# 0,6 V x (1 + 100/22) = 3,327 V (Gleichung 2, R2 <= 200 k)
P("U5", G.PROJLIB, "TLV62569DBV", "TLV62569", "Package_TO_SOT_SMD:SOT-23-5", "C141836", "versorgung",
  {"4": "SYS", "1": "EN_3V3", "2": "GND", "3": "SW_3V3", "5": "FB_3V3"})
C("C7", "10u 25V", "versorgung", "SYS", "GND")
P("L1", "Device", "L", "2.2u", "Inductor_SMD:L_Sunlord_SWPA4020S", "C83423", "versorgung",
  {"1": "SW_3V3", "2": "+3V3"}, rot=90)
C("C8", "22u 25V", "versorgung", "+3V3", "GND")
R("R9", "100k", "versorgung", "+3V3", "FB_3V3")
R("R10", "22k", "versorgung", "FB_3V3", "GND")
# Hintergrundlicht: TPS61169 (C71045) aus SYS, 4,7 uH, SS210 (100 V), 2 x 1 uF 50 V am Ausgang. RSET 5,1 Ohm:
# 0,204 V / 5,1 Ohm = 40 mA (S. 9 Gleichung 1). Ohne Display steigt SW bis zur LED-offen-Abschaltung bei 36 bis
# 39 V (S. 6, S. 8): Diode und Kondensatoren halten 50 V und mehr, SW verträgt 40 V.
P("U6", G.PROJLIB, "TPS61169", "TPS61169", "Package_TO_SOT_SMD:SOT-353_SC-70-5", "C71045", "versorgung",
  {"5": "SYS", "4": "BL_PWM", "2": "GND", "1": "SW_BL", "3": "LED_K"})
C("C9", "10u 25V", "versorgung", "SYS", "GND")
P("L2", "Device", "L", "4.7u", "Inductor_SMD:L_Sunlord_SWPA4020S", "C48427", "versorgung",
  {"1": "SYS", "2": "SW_BL"}, rot=90)
P("D5", "Device", "D_Schottky", "SS210", "Diode_SMD:D_SMA", L_SS210, "versorgung", {"1": "LED_A", "2": "SW_BL"})
C("C10", "1u 50V", "versorgung", "LED_A", "GND")
C("C11", "1u 50V", "versorgung", "LED_A", "GND")
R("R11", "5.1", "versorgung", "LED_K", "GND", fp=R06, lcsc="C25197")
for i, net in enumerate(("GND", "VBUS", "VBAT", "BATN", "SYS", "+3V3", "XB_VDD")):
    P("#FLG%d" % (i + 1), "power", "PWR_FLAG", "PWR_FLAG", "", None, "versorgung", {"1": net})

# ============================================================================= Rechner
LCD_IO = {"B3": "14", "B4": "15", "B5": "16", "B6": "17", "B7": "18", "G2": "19", "G3": "20", "G4": "21", "G5": "22",
          "G6": "23", "G7": "24", "R3": "25", "R4": "42", "R5": "43", "R6": "44", "R7": "45",
          "PCLK": "51", "DE": "53", "HSYNC": "54", "VSYNC": "55"}
# RGB565 über die festen IO-MUX-Pins des LCD-Controllers (Hardware Design Guidelines v0.4, Tabelle 11, S. 20):
# B3-B7 = GPIO8-12, G2-G7 = GPIO13-18, R3-R7 = GPIO19, 33, 34, 35, 36, PCLK 40, DE 43, HSYNC 44, VSYNC 45.
ESP = {"3": "+3V3", "4": "+3V3", "5": "CHIP_EN",
       "8": "WZ_SCLK", "9": "WZ_DOUT", "6": "ENC_SW", "7": "ENC_A", "10": "ENC_B", "11": "PWR_HOLD",
       "12": "VBUS_DET", "13": "WZ_EXC_N",
       "27": "TP_SDA", "28": "TP_SCL", "29": "TP_INT", "30": "TP_RST", "31": "LCD_DISP", "32": "BL_PWM",
       "40": "USB_DP", "41": "USB_DN", "46": "IO37_PD", "49": "NC", "50": "NC",
       "52": "BAT_MESS_EN", "56": "CHG_N", "57": "LED_STAT", "58": "VBAT_ADC", "59": "STDBY_N",
       "68": "TXD0_M", "69": "RXD0", "70": "STRAP60", "71": "BOOT"}
for k in GND_PADS.split("+"):
    ESP[k] = "GND"
for sig, pad in LCD_IO.items():
    ESP[pad] = "LCD_%s_M" % sig
for pad in range(60, 68):
    ESP[str(pad)] = "NC"
P("U1", G.PROJLIB, "ESP32-S31-WROOM-3", "ESP32-S31-WROOM-3-N16R16V", LIB + "ESP32-S31-WROOM-3", "C55371223",
  "rechner", ESP)
C("C12", "22u 25V", "rechner", "+3V3", "GND")                # Modul: 22 uF und 0,1 uF an 3V3 ([M] S. 62)
C("C13", "100n", "rechner", "+3V3", "GND")
# EN: 10 k nach 3V3, 1 uF nach GND ([H] S. 8), Reset-Taster, Spannungswächter TLV803S (2,93 V) mit offenem
# Drain ([H] S. 8: bei Akkubetrieb ein Wächter mit etwa 3,0 V Schwelle)
R("R12", "10k", "rechner", "+3V3", "CHIP_EN")
C("C14", "1u", "rechner", "CHIP_EN", "GND")
P("U7", G.PROJLIB, "TLV803S", "TLV803S", SOT23, "C132016", "rechner", {"3": "+3V3", "1": "GND", "2": "CHIP_EN"})
C("C15", "100n", "rechner", "+3V3", "GND")
TS1187 = LIB + "SW_Push_1P1T_XKB_TS-1187A"
P("SW1", "Switch", "SW_Push", "RESET", TS1187, "C318884", "rechner", {"1": "CHIP_EN", "2": "GND"})
P("SW2", "Switch", "SW_Push", "BOOT", TS1187, "C318884", "rechner", {"1": "BOOT", "2": "GND"})
# Strapping ([M] S. 18-22): GPIO61 = 1 Start aus dem Flash, 0 Download (nur mit GPIO60 = 1); GPIO60 und GPIO61
# je 10 k nach 3V3 ([H] S. 14: Pull-up an GPIO61, kein großer Kondensator). GPIO37 hat keinen Pull und wird erst
# mit gebranntem EFUSE_JTAG_SEL_ENABLE gelesen: 10 k nach GND legt ihn fest. GPIO36 zieht das Modul selbst hoch.
R("R13", "10k", "rechner", "+3V3", "BOOT")
R("R14", "10k", "rechner", "+3V3", "STRAP60")
R("R15", "10k", "rechner", "IO37_PD", "GND")
# UART0 auf Testpunkten, 470 Ohm in TX gegen Oberwellen ([H] S. 12 nennt 499 Ohm; 470 ist der nächste Basic-Wert)
R("R16", "470", "rechner", "TXD0_M", "TXD0")
# Status-LED rot (KT-0603R) gegen 3V3, aktiv low an GPIO47: (3,3 - 2,0) V / 1 k = 1,3 mA
P("D6", "Device", "LED", "rot", "LED_SMD:LED_0603_1608Metric", "C2286", "rechner", {"1": "LED_STAT_K", "2": "+3V3"})
R("R17", "1k", "rechner", "LED_STAT_K", "LED_STAT")
# Akkuspannung: Teiler 1 M / 1 M, Fußpunkt über 2N7002 abschaltbar, 100 nF am ADC-Pin ([H] S. 16).
P("Q3", "Transistor_FET", "2N7002", "2N7002", SOT23, L_2N7002, "rechner", {"1": "BAT_MESS_EN", "2": "GND",
                                                                         "3": "BATDIV_LO"})
R("R18", "1M", "rechner", "VBAT", "VBAT_ADC")
R("R19", "1M", "rechner", "VBAT_ADC", "BATDIV_LO")
R("R20", "1M", "rechner", "BAT_MESS_EN", "GND")
C("C16", "100n", "rechner", "VBAT_ADC", "GND")
# USB erkennen: 100 k / 100 k von VBUS, 2,5 bis 2,75 V am LP-GPIO6 (weckt beim Einstecken)
R("R21", "100k", "rechner", "VBUS", "VBUS_DET")
R("R22", "100k", "rechner", "VBUS_DET", "GND")
# Drehgeber EC12D (C112349, von Hand): C an GND, A und B mit 100 k nach 3V3 (in Rastlage kann ein Kontakt
# geschlossen sein: 33 uA statt 330 uA bei 10 k), 10 k / 10 nF als Entprellung (1,1 ms steigend, 0,1 ms fallend).
# Taster D-E zwischen GND und PWR_BTN.
P("SW3", G.PROJLIB, "EC12D", "EC12D1524403", LIB + "Alps_EC12D_Switch_Vertical", "C112349", "rechner",
  {"A": "ENC_A_RAW", "B": "ENC_B_RAW", "C": "GND", "E": "PWR_BTN", "D": "GND", "MP": "GND"})
R("R23", "100k", "rechner", "+3V3", "ENC_A_RAW")
R("R24", "100k", "rechner", "+3V3", "ENC_B_RAW")
R("R25", "10k", "rechner", "ENC_A_RAW", "ENC_A")
R("R26", "10k", "rechner", "ENC_B_RAW", "ENC_B")
C("C17", "10n", "rechner", "ENC_A", "GND")
C("C18", "10n", "rechner", "ENC_B", "GND")
P("#FLG8", "power", "PWR_FLAG", "PWR_FLAG", "", None, "rechner", {"1": "GNDA"})

# ============================================================================= Display
# Serienwiderstände 22 Ohm am Modul für Daten, PCLK, DE, HSYNC, VSYNC. Basic hat keine Widerstandsnetzwerke unter
# 470 Ohm (jlc_search 2026-12-18: nur 470 R, 1 k, 4,7 k, 10 k), deshalb einzelne 0402.
for i, sig in enumerate(LCD_IO):
    R("R%d" % (30 + i), "22", "display", "LCD_%s_M" % sig, "LCD_%s" % sig)
# 40-poliges Kabel, Belegung Datenblatt S. 4-5 (docs/display.md). Das Kabel kommt nach der Faltung von unten in
# den Stecker; von vorn gesehen liegt Kabelpin 1 links. Der Stecker hat mit der Öffnung nach unten Pad 1 rechts
# (gen_lib.fpc40): Steckerpad p trägt Kabelpin 41 - p.
CABLE40 = {1: "LED_K", 2: "LED_A", 3: "GND", 4: "+3V3",
           5: "LCD_R5", 6: "LCD_R6", 7: "LCD_R7",                     # R0-R2 an R5-R7 gebrückt
           8: "LCD_R3", 9: "LCD_R4", 10: "LCD_R5", 11: "LCD_R6", 12: "LCD_R7",
           13: "LCD_G6", 14: "LCD_G7",                                # G0-G1 an G6-G7
           15: "LCD_G2", 16: "LCD_G3", 17: "LCD_G4", 18: "LCD_G5", 19: "LCD_G6", 20: "LCD_G7",
           21: "LCD_B5", 22: "LCD_B6", 23: "LCD_B7",                  # B0-B2 an B5-B7
           24: "LCD_B3", 25: "LCD_B4", 26: "LCD_B5", 27: "LCD_B6", 28: "LCD_B7",
           29: "GND", 30: "LCD_PCLK", 31: "LCD_DISP", 32: "LCD_HSYNC", 33: "LCD_VSYNC", 34: "LCD_DE",
           35: "GND", 36: "GND", 37: "NC", 38: "NC", 39: "NC", 40: "NC"}
FPC40_PAD_OF_CABLE = {c: 41 - c for c in CABLE40}
conn = {str(FPC40_PAD_OF_CABLE[c]): net for c, net in CABLE40.items()}
conn["41"] = conn["42"] = "GND"
P("J3", G.PROJLIB, "FPC40", "FPC-05FB-40PH20", LIB + "FPC_XUNPU_FPC-05FB-40PH20", "C2856837", "display", conn)
C("C19", "10u 25V", "display", "+3V3", "GND")               # Panel-Logik 80 bis 240 mA (Datenblatt S. 6)
C("C20", "100n", "display", "+3V3", "GND")
R("R50", "100k", "display", "LCD_DISP", "GND")               # DISP bleibt bis zur Firmware low (Standby)
# Touch-Kabel 6-polig, Pad k = Kabelpin k (Pin 1 von vorn links, Stecker Pad 1 links): 1 VDD, 2 GND, 3 SCL,
# 4 SDA, 5 /INT, 6 /RESET (S. 5). I2C 4,7 k, INT 10 k nach 3V3, RESET 100 k nach GND ("Do not tie to VDD", S. 17)
P("J4", G.PROJLIB, "FPC6", "KH-FPC1.0-6P", LIB + "FPC_Kinghelm_KH-FPC1.0-H2.0-6P", "C5123095", "display",
  {"1": "+3V3", "2": "GND", "3": "TP_SCL", "4": "TP_SDA", "5": "TP_INT", "6": "TP_RST", "7": "GND", "8": "GND"})
C("C21", "100n", "display", "+3V3", "GND")
R("R51", "4.7k", "display", "+3V3", "TP_SDA")
R("R52", "4.7k", "display", "+3V3", "TP_SCL")
R("R53", "10k", "display", "+3V3", "TP_INT")
R("R54", "100k", "display", "TP_RST", "GND")

# ============================================================================= Wandler
# Eigener RT9080-33 (C841192) aus SYS nur für CS1237 und Brücke, EN an 3V3. GND des Analogteils (GNDA) hängt an
# genau einer Stelle über R60 (0 Ohm) an GND.
P("U8", G.PROJLIB, "RT9080-33", "RT9080-33", "Package_TO_SOT_SMD:TSOT-23-5", "C841192", "wandler",
  {"1": "SYS", "3": "+3V3", "2": "GNDA", "5": "+3V3A", "4": "NC"})
C("C30", "1u", "wandler", "SYS", "GND")
C("C31", "10u 25V", "wandler", "+3V3A", "GNDA")              # mindestens 1 uF wirksam (S. 3)
R("R60", "0", "wandler", "GNDA", "GND")
# CS1237 (C77801): VDD an 3V3A, REFIN an der Brückenspeisung EXC (ratiometrisch), REFOUT offen (Firmware setzt
# REFO_OFF = 1, Config-Bit 6, S. 17). Brücke über P-FET Q4 aus 3V3A, Gate an LP-GPIO7 (low = an), 100 k hält aus.
P("U9", G.PROJLIB, "CS1237", "CS1237", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", "C77801", "wandler",
  {"7": "+3V3A", "1": "EXC", "4": "WZ_INP", "3": "WZ_INN", "2": "GNDA", "5": "WZ_SCLK_A", "6": "WZ_DOUT_A",
   "8": "NC"})
C("C32", "100n", "wandler", "+3V3A", "GNDA")
R("R61", "100", "wandler", "WZ_SCLK", "WZ_SCLK_A")
R("R62", "100", "wandler", "WZ_DOUT", "WZ_DOUT_A")
P("Q4", "Transistor_FET", "AO3401A", "AO3401A", SOT23, L_AO3401, "wandler", {"1": "WZ_EXC_N", "2": "+3V3A", "3": "EXC"})
R("R63", "100k", "wandler", "+3V3A", "WZ_EXC_N")
C("C33", "1u", "wandler", "EXC", "GNDA")
C("C34", "100n", "wandler", "EXC", "GNDA")
# Eingangsfilter: Das Datenblatt nennt keine Werte, nur den internen EMV-Filter 450 Ohm / 18 pF (S. 11). Je 100 Ohm
# in Serie, 100 nF differentiell (8 kHz), je 10 nF gegen GNDA (160 kHz, Gleichtakt zehnmal kleiner als
# differentiell, damit ungleiche Kondensatoren kein Gleichtaktsignal in ein differentielles verwandeln).
R("R64", "100", "wandler", "WZ_SP", "WZ_INP")
R("R65", "100", "wandler", "WZ_SN", "WZ_INN")
C("C35", "100n", "wandler", "WZ_INP", "WZ_INN")
C("C36", "10n", "wandler", "WZ_INP", "GNDA")
C("C37", "10n", "wandler", "WZ_INN", "GNDA")
# Wiegezelle CZL601 an JST PH 5-polig liegend (C265104): 1 E+ rot, 2 S- weiß, 3 S+ grün, 4 E- schwarz, 5 Schirm
# (Adern laut docs/datenblaetter/CZL-601-D.pdf S. 2, Kabel "4-core shielded"). Der Stecker wird selbst gecrimpt,
# die Reihenfolge ist frei: S- vor S+, damit die Eingänge in der Reihenfolge der CS1237-Pins 3 (AINN) und 4 (AINP)
# ankommen und sich nicht kreuzen.
WZ_ROLES = ((1, "E+"), (2, "S-"), (3, "S+"), (4, "E-"), (5, "SH"))
P("J5", G.PROJLIB, "JST_PH_5", "Wiegezelle PH5", LIB + "JST_PH_S5B-PH-SM4-TB_1x05-1MP_P2.00mm_Horizontal", "C265104",
  "wandler", {"1": "EXC", "2": "WZ_SN", "3": "WZ_SP", "4": "GNDA", "5": "GNDA", "MP": "GNDA"})

# ============================================================================= Testpunkte, Löcher
TP_FP = "TestPoint:TestPoint_Pad_D1.5mm"
TEST_PADS = (("VBUS", "VBUS"), ("VBAT", "VBAT"), ("SYS", "VSYS"), ("+3V3", "3V3"), ("+3V3A", "3V3A"),
             ("LED_A", "LED+"), ("GND", "GND"), ("GND", "GND"), ("TXD0", "TX"), ("RXD0", "RX"), ("CHIP_EN", "EN"),
             ("BOOT", "BOOT"), ("WZ_SCLK", "SCLK"), ("WZ_DOUT", "DOUT"), ("EXC", "E+"), ("GNDA", "GNDA"))
for i, (net, label) in enumerate(TEST_PADS):
    P("TP%d" % (i + 1), "Connector", "TestPoint", label, TP_FP, "", "rechner", {"1": net})
for i in range(1, 6):
    P("H%d" % i, "Mechanical", "MountingHole", "M3", "MountingHole:MountingHole_3.2mm_M3", "", "rechner", {})

# ----------------------------------------------------------------------------- MPN aus den JLC-Antworten
for p in PARTS.values():
    if p["ref"].startswith("#"):
        continue
    if p["lcsc"]:
        path = os.path.join(HW, "fab", "jlc_parts", p["lcsc"] + ".json")
        d = json.load(open(path, encoding="utf-8")) if os.path.exists(path) else {}
        p["extra"]["MPN"] = d.get("componentModelEn") or ""
        if not p["extra"]["MPN"]:
            raise SystemExit("keine MPN für %s (%s): python scripts/checks/jlc_parts.py %s" % (p["ref"], p["lcsc"],
                                                                                              p["lcsc"]))
    else:
        p["extra"]["MPN"] = "n/a"

_sheets_of = {}
for p in PARTS.values():
    for net in p["conn"].values():
        if net != "NC" and net not in G.POWER_NETS:
            _sheets_of.setdefault(net, set()).add(p["sheet"])
G.GLOBAL_NETS = {n for n, s in _sheets_of.items() if len(s) > 1}

NOTES = {
    "versorgung": "USB-C 5 V mit ESD, Lader TP4056 500 mA, Lastteilung SS210 + AO3401A, Akku an JST PH mit XB5353A, "
                  "Einschalten über den Drehgebertaster mit Selbsthaltung, TLV62569 3,3 V, TPS61169 Hintergrundlicht.",
    "rechner": "ESP32-S31-WROOM-3, EN mit RC, Reset-Taster und TLV803S, BOOT an GPIO61, UART0 auf Testpunkten, "
               "Akkuteiler mit abschaltbarem Fußpunkt, Drehgeber, Status-LED, Testpunkte.",
    "display": "RGB565 über die IO-MUX-Pins mit 22 Ohm, 40-poliges FPC (Steckerpad p = Kabelpin 41 - p), Touch-FPC.",
    "wandler": "CS1237 ratiometrisch an der schaltbaren Brückenspeisung, eigener RT9080-33, GNDA an einem Punkt an GND.",
}


def schematic():
    out = {}
    for name in SHEETS:
        sh = G.Sheet(name)
        parts = [p for p in PARTS.values() if p["sheet"] == name]
        sh.flow(parts, xmax=400.0)
        extra = ('\t(text "%s" (exclude_from_sim no) (at 22.86 20.32 0) (effects (font (size 2 2)) (justify left bottom)) '
                 '(uuid "%s"))\n' % (NOTES[name], G.uid("note/" + name)))
        out[name] = sh.render(G.title_block("Styr-Waage - " + name), extra).replace('(paper "A4")', '(paper "A3")')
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
    items.append('(text "Styr-Waage rev A: ESP32-S31-WROOM-3, 4,3-Zoll-Display 800 x 480 RGB565, CS1237 an der Wiegezelle, '
                 'LiPo mit Lader, USB-C. 4 Lagen, 173 x 48 mm." (exclude_from_sim no) (at 38.1 100 0) '
                 '(effects (font (size 1.5 1.5)) (justify left bottom)) (uuid "%s"))' % G.uid("root-note"))
    root.items = items
    out[PROJECT] = root.render(G.title_block("Styr-Waage"))
    return out


NETCLASS_PATTERNS = {
    "POWER": ["VBUS", "SYS", "VBAT", "BATN", "+3V3", "SW_3V3"],
    "HV": ["LED_A", "SW_BL", "LED_K"],
    "USB": ["USB_DP", "USB_DN"],
    "LCD": ["LCD_*"],
    "ANALOG": ["+3V3A", "GNDA", "EXC", "WZ_INP", "WZ_INN", "WZ_SP", "WZ_SN"],
}


def project():
    pro = copy.deepcopy(gen_project.pro)
    pro["meta"]["filename"] = PROJECT + ".kicad_pro"
    nc = gen_project.netclass
    pro["net_settings"]["classes"] = [
        nc("Default", 0.2, 0.15, 2147483647),
        nc("POWER", 0.5, 0.2, 0),
        nc("HV", 0.4, 0.2, 1),            # bis 39 V: 0,2 mm reichen (IPC-2221 B2 0,1 mm bis 50 V)
        nc("USB", 0.2, 0.2, 2, diff_pair_width=0.2, diff_pair_gap=0.2),
        nc("LCD", 0.15, 0.15, 3),
        nc("ANALOG", 0.25, 0.2, 4),
    ]
    # lokale Netze heißen /blatt/NAME, globale NAME: beide Formen
    pro["net_settings"]["netclass_patterns"] = [{"netclass": c, "pattern": q}
                                                for c, ps in NETCLASS_PATTERNS.items() for p in ps
                                                for q in (p, "*/" + p)]
    pro["board"]["design_settings"]["track_widths"] = [0.0, 0.15, 0.2, 0.25, 0.4, 0.5, 0.8]
    # JLCPCB, 4 Lagen (jlcpcb.com/capabilities/pcb-capabilities, gelesen 2026-12-18): Leiterbahn und Abstand
    # 0,09 mm (innen und außen bei 1 oz), Via 0,3/0,6 ohne Aufpreis, Bohrung zu Leiter 0,28 mm, Loch zu Loch
    # 0,45 mm, Kupfer zur Fräskante 0,2 mm, Bestückungsdruck 1,0 mm hoch mit 0,15 mm Strich, Abstand zu Pads
    # 0,15 mm. Die Regeln hier sind mindestens so streng wie die zweilagigen (references/jlcpcb.md).
    pro["board"]["design_settings"]["rules"].update({
        "min_clearance": 0.15, "min_track_width": 0.15, "min_hole_clearance": 0.3, "min_hole_to_hole": 0.5,
        "min_copper_edge_clearance": 0.3, "min_via_diameter": 0.6, "min_through_hole_diameter": 0.3,
        "min_via_annular_width": 0.15, "min_text_height": 1.0, "min_text_thickness": 0.15,
        "min_silk_clearance": 0.15})
    return pro


DRU = '''(version 1)

# Styr-Waage: Regeln, die die Projekteinstellungen nicht ausdrücken.

# USB-C-Buchse im Ausschnitt: Die Pads liegen nach Hersteller-Land-Pattern 0,2 mm vor der Ausschnittkante
# (JLCPCB-Minimum Kupfer zur Fräskante 0,2 mm). Sonst gilt 0,3 mm aus der Projektdatei.
(rule "usb_ausschnitt"
    (condition "A.Type == 'pad' && A.memberOfFootprint('J1')")
    (constraint edge_clearance (min 0.2mm)))

# JLCPCB: Ring um eine durchkontaktierte Bauteilbohrung mindestens 0,18 mm, empfohlen 0,25 mm.

(rule "pth_annular_ring"
    (condition "A.Type == 'pad' && A.isPlated() && A.Hole_Size_X > 0.4mm")
    (constraint annular_width (min 0.2mm)))

# Analogteil: Leiterbahnen und Vias der lauten Klassen (Display, Hintergrundlicht, USB) bleiben 1,5 mm von Bahnen und Pads des Wandlers weg
# (route.py gibt Freerouting dieselbe Regel mit 1,6 mm).
(rule "analog_abstand"
    (condition "A.NetClass == 'ANALOG' && (B.NetClass == 'LCD' || B.NetClass == 'HV' || B.NetClass == 'USB') && B.Type != 'pad' && B.Type != 'zone'")
    (constraint clearance (min 1.5mm)))

'''


def main():
    files = schematic()
    for name, text in files.items():
        open(os.path.join(HW, name + ".kicad_sch"), "w", encoding="utf-8").write(text)
    print("%d Blätter, %d Teile" % (len(files), len([r for r in PARTS if not r.startswith("#")])))
    json.dump(project(), open(os.path.join(HW, PROJECT + ".kicad_pro"), "w", encoding="utf-8"), indent=2)
    open(os.path.join(HW, PROJECT + ".kicad_dru"), "w", encoding="utf-8").write(DRU)
    open(os.path.join(HW, "fp-lib-table"), "w", encoding="utf-8").write(
        '(fp_lib_table\n\t(version 7)\n\t(lib (name "StyrWaage") (type "KiCad") (uri "${KIPRJMOD}/lib/StyrWaage.pretty") '
        '(options "") (descr "Styr-Waage Footprints"))\n)\n')
    open(os.path.join(HW, "sym-lib-table"), "w", encoding="utf-8").write(
        '(sym_lib_table\n\t(version 7)\n\t(lib (name "StyrWaage") (type "KiCad") (uri "${KIPRJMOD}/lib/StyrWaage.kicad_sym") '
        '(options "") (descr "Styr-Waage Symbole"))\n)\n')
    G.write_project_lib(os.path.join(HW, "lib", "StyrWaage.kicad_sym"),
                        list(G.IC_SYMBOLS) + ["SYS", "VBAT", "+3V3A"])


if __name__ == "__main__":
    main()
