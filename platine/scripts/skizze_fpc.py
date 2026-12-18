"""Skizze: Lage von Kabelpin 1 und 40 am Display, nach der Faltung und am Stecker der Platine.

  python scripts/skizze_fpc.py      (schreibt bilder/fpc40-pin1.png)

Alle drei Ansichten sind von vorn gesehen (durch die Front auf Display und Platine). Maße aus
masse.toml und der Display-Zeichnung S. 4; die Steckerpads aus lib/StyrWaage.pretty (gen_lib.fpc40).
"""
import os
import tomllib

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
M = tomllib.load(open(os.path.join(os.path.dirname(HW), "masse.toml"), "rb"))
D = M["display"]
S = 6.0                                    # Pixel je mm
W, H = 1560, 1020
im = Image.new("RGB", (W, H), "white")
dr = ImageDraw.Draw(im)
f = ImageFont.truetype("arial.ttf", 22)
fb = ImageFont.truetype("arialbd.ttf", 24)
INK, GREY, RED, BLUE, GOLD = (20, 20, 20), (150, 150, 150), (200, 40, 40), (40, 80, 200), (205, 160, 40)


def box(x0, y0, x1, y1, **kw):
    dr.rectangle([min(x0, x1), min(y0, y1), max(x0, x1), max(y0, y1)], **kw)


def cable(x0, y0, length, contacts_visible, label_y, pin1_left=True, S=S):
    """Kabelende 20,5 mm breit; Kontaktfinger gezeichnet, wenn sie zum Betrachter zeigen."""
    wpx = 20.5 * S
    box(x0, y0, x0 + wpx, y0 + length * S, outline=INK, width=2, fill=(235, 225, 200))
    for k in range(40):
        cx = x0 + (0.5 * S) + k * 0.5 * S
        if contacts_visible:
            box(cx - 0.15 * S, y0 + (length - 3.5) * S, cx + 0.15 * S, y0 + length * S, fill=GOLD)
    p1 = x0 + 0.5 * S if pin1_left else x0 + wpx - 0.5 * S
    p40 = x0 + wpx - 0.5 * S if pin1_left else x0 + 0.5 * S
    dr.text((p1, label_y), "1", font=fb, fill=RED, anchor="mm")
    dr.text((p40, label_y), "40", font=fb, fill=BLUE, anchor="mm")


# 1) Display von vorn, Kabel flach nach unten ausgelegt (Datenblatt S. 4, Vorderansicht)
ox, oy = 60, 90
dw, dh = D["breite"] * S, D["hoehe"] * S
dr.text((ox, 30), "1  Display von vorn, Kabel flach ausgelegt (Datenblatt S. 4)", font=fb, fill=INK)
box(ox, oy, ox + dw, oy + dh, outline=INK, width=3, fill=(245, 245, 245))
dr.text((ox + dw / 2, oy + dh / 2), "Sichtseite", font=f, fill=GREY, anchor="mm")
cx0 = ox + (D["kabel40_mitte_von_links"] - D["kabel40_breite"] / 2) * S
cable(cx0, oy + dh, 12, True, oy + dh + 12 * S + 22)
dr.text((cx0 + 21 * S, oy + dh + 30), "Kontakte zeigen zum Betrachter", font=f, fill=INK)
dr.text((ox, oy + dh + 12 * S + 50), "Pin 1 links, Pin 40 rechts (Beschriftung 1 ... 40 in der Zeichnung)",
        font=f, fill=INK)

# 2) Nach der Faltung um die Unterkante: Kabel liegt hinter dem Display, Kontakte zur Platine
ox2 = 60
oy2 = 760
dr.text((ox2, oy2 - 60), "2  Um 180 Grad nach hinten gefaltet, von vorn durch das Display gesehen", font=fb, fill=INK)
box(ox2, oy2, ox2 + dw, oy2 + 18 * S, outline=GREY, width=2)
dr.text((ox2 + dw * 0.72, oy2 + 9 * S), "Display (durchsichtig gedacht)", font=f, fill=GREY, anchor="mm")
cx2 = ox2 + (D["kabel40_mitte_von_links"] - D["kabel40_breite"] / 2) * S
cable(cx2, oy2 + 6 * S, 8, False, oy2 + 4.6 * S)
dr.text((ox2, oy2 + 18 * S + 10), "Faltachse entlang der Unterkante: links bleibt links. Pin 1 weiter links,",
        font=f, fill=INK)
dr.text((ox2, oy2 + 18 * S + 38), "die Kontakte zeigen jetzt nach hinten zur Platine (Stecker mit Kontakt unten).",
        font=f, fill=INK)

# 3) Stecker auf der Platine von vorn: Öffnung unten, Pads oben, Steckerpad 1 rechts (größerer Maßstab)
S3 = 14.0
ox3, oy3 = 830, 200
dr.text((ox3, 30), "3  Stecker J3 auf der Platine, von vorn", font=fb, fill=INK)
bw, bh = 23.5 * S3, 4.9 * S3
box(ox3, oy3, ox3 + bw, oy3 + bh, outline=INK, width=3, fill=(230, 230, 230))
for k in range(1, 41):
    px = ox3 + bw / 2 + (9.75 - (k - 1) * 0.5) * S3
    box(px - 0.15 * S3, oy3 - 0.7 * S3, px + 0.15 * S3, oy3 + 0.5 * S3, fill=(190, 120, 60))
pad1 = ox3 + bw / 2 + 9.75 * S3
pad40 = ox3 + bw / 2 - 9.75 * S3
dr.text((pad1, oy3 - 40), "Pad 1", font=f, fill=INK, anchor="mm")
dr.text((pad40, oy3 - 40), "Pad 40", font=f, fill=INK, anchor="mm")
dr.text((ox3 + bw / 2, oy3 + bh / 2), "Öffnung unten", font=f, fill=INK, anchor="mm")
cable(ox3 + bw / 2 - 10.25 * S3, oy3 + bh + 20, 6, False, oy3 + bh + 20 + 6 * S3 + 24, S=S3)
ty = oy3 + bh + 20 + 6 * S3 + 70
dr.text((ox3, ty), "Kabel von unten, Kontakte zur Platine", font=f, fill=INK)
dr.text((ox3, ty + 34), "Kabelpin 1 trifft Steckerpad 40 (LED-)", font=f, fill=RED)
dr.text((ox3, ty + 64), "Kabelpin 40 trifft Steckerpad 1 (NC)", font=f, fill=BLUE)
dr.text((ox3, ty + 98), "Netzliste: Steckerpad p = Kabelpin 41 - p", font=fb, fill=INK)
dr.text((ox3, ty + 132), "Bestückungsdruck: \"1\" links, \"40\" rechts (Kabelpins)", font=f, fill=INK)

out = os.path.join(HW, "bilder", "fpc40-pin1.png")
os.makedirs(os.path.dirname(out), exist_ok=True)
im.save(out)
print("geschrieben", out)
