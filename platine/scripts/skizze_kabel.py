"""bilder/kabel-lage.png: Lage des Flachkabels zwischen Hauptplatine (J1) und Rückplatine (J3).

  python scripts/skizze_kabel.py

Links die Seitenansicht (y nach vorn, z nach oben) mit der Kontaktseite des Kabels, rechts die Draufsicht mit dem
seitlichen Versatz. Maße aus ../masse.toml; der Weg folgt dem Gehäusemodell (gehaeuse/zusammenbau.py, kabel_rueck)
mit dem Startpunkt an J3. Nur eine Skizze, keine Konstruktion.
"""
import math
import os
import tomllib

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

HW = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
M = tomllib.load(open(os.path.join(os.path.dirname(HW), "masse.toml"), "rb"))
GE, PL, RP = M["geraet"], M["platine"], M["rueckplatine"]
H, KNICK, W = GE["deck_hoehe"], GE["knick_y"], math.radians(GE["neigung_grad"])
SIN, COS = math.sin(W), math.cos(W)
Z_BODEN = GE["boden_unterkante"] + GE["boden_dicke"]
NV, D = PL["n_vorderseite"], PL["dicke"]
RZ0 = RP["unterseite_z"]
RZ1 = RZ0 + RP["dicke"]
GOLD, KABEL, PLATINE, GRAU = "#c9a227", "#333333", "#2f6b4f", "#9a9a9a"


def punkt(v, n):
    """Front (v, n) nach Gerät (y, z)."""
    return KNICK + v * COS - n * SIN, H - v * SIN - n * COS


def glatt(pts, n=24):
    """Catmull-Rom durch die Punkte, für eine ruhige Linie."""
    out = []
    p = [pts[0]] + pts + [pts[-1]]
    for i in range(1, len(p) - 2):
        p0, p1, p2, p3 = p[i - 1], p[i], p[i + 1], p[i + 2]
        for k in range(n):
            t = k / n
            out.append(tuple(0.5 * ((2 * p1[j]) + (-p0[j] + p2[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t * t
                                    + (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t ** 3) for j in range(2)))
    out.append(pts[-1])
    return out


def versatz(pts, d):
    """Linie um d rechts der Laufrichtung (in y-z: rechts = Laufrichtung um -90 Grad gedreht)."""
    out = []
    for i, (y, z) in enumerate(pts):
        a, b = pts[max(i - 1, 0)], pts[min(i + 1, len(pts) - 1)]
        dy, dz = b[0] - a[0], b[1] - a[1]
        L = math.hypot(dy, dz) or 1
        out.append((y + d * dz / L, z - d * dy / L))
    return out


fig, (ax, bx) = plt.subplots(1, 2, figsize=(13, 5.2), gridspec_kw={"width_ratios": [1.6, 1]})

# Seitenansicht
v0, v1 = PL["v_min"], PL["v_max"]
for n, farbe in ((NV, PLATINE), (NV + D, PLATINE)):
    a, b = punkt(v0, n), punkt(v1, n)
    ax.plot([a[0], b[0]], [a[1], b[1]], color=farbe, lw=2)
ax.plot([-130, KNICK], [Z_BODEN, Z_BODEN], color=GRAU, lw=1)
fa, fb = punkt(0, 0), punkt(M["front"]["laenge"], 0)
ax.plot([fa[0], fb[0]], [fa[1], fb[1]], color=GRAU, lw=1)
ax.plot([RP["y_min"], RP["y_max"]], [RZ1, RZ1], color=PLATINE, lw=2)
ax.plot([RP["y_min"], RP["y_max"]], [RZ0, RZ0], color=PLATINE, lw=2)
zr = Z_BODEN + 5.0
weg = [punkt(v1 - 2.7, NV - 1.0), punkt(v1 - 0.6, NV - 1.0), punkt(v1 + 6.0, NV - 1.5), punkt(v1 + 12.0, NV - 2.5),
       (98.0, 9.0), (60.0, 12.0), (25.0, zr), (-55.0, 12.0), (-75.0, zr), (-90.0, 16.5), (RP["y_max"] + 2.0, RZ1 + 1.0),
       (RP["y_max"] - 2.7, RZ1 + 1.0)]
# Laufrichtung von J1 zur Rückplatine
s = glatt(weg)
ax.plot([p[0] for p in s], [p[1] for p in s], color=KABEL, lw=1.6)
g = versatz(s, 0.9)
ax.plot([p[0] for p in g], [p[1] for p in g], color=GOLD, lw=2.4)
j1, j3 = weg[0], weg[-1]
ax.annotate("J1 Hauptplatine\nKontakte zur Platine", xy=j1, xytext=(j1[0] - 70, j1[1] + 22),
            arrowprops=dict(arrowstyle="-", color="black", lw=0.6), fontsize=9)
ax.annotate("J3 Rückplatine\nKontakte oben", xy=j3, xytext=(j3[0] + 5, j3[1] + 22),
            arrowprops=dict(arrowstyle="-", color="black", lw=0.6), fontsize=9)
ax.text(-60, 3, "Boden", fontsize=8, color=GRAU)
ax.text(KNICK + 10, H - 10, "Front", fontsize=8, color=GRAU, rotation=-30)
ax.plot([], [], color=GOLD, lw=2.4, label="Kontaktseite des Kabels")
ax.legend(loc="upper left", fontsize=8, frameon=False)
ax.set_aspect("equal")
ax.set_xlim(-140, 140)
ax.set_ylim(-2, 70)
ax.set_xlabel("y (mm, nach vorn)")
ax.set_ylabel("z (mm)")
ax.set_title("Seitenansicht", fontsize=10)

# Draufsicht
xk, xm = RP["kabel_x"], PL["kabel_rueck_u"]
yj3, yj1 = RP["y_max"], weg[0][0]
bx.add_patch(plt.Rectangle((RP["x_min"], RP["y_min"]), RP["x_max"] - RP["x_min"], RP["y_max"] - RP["y_min"],
                           color=PLATINE, alpha=0.35))
bx.text(RP["x_min"] + 2, RP["y_min"] + 3, "Rückplatine", fontsize=8)
bx.add_patch(plt.Rectangle((PL["u_min"], yj1 - 3), PL["u_max"] - PL["u_min"], 6, color=PLATINE, alpha=0.35))
bx.text(PL["u_min"] + 2, yj1 + 5, "Hauptplatine (Unterkante)", fontsize=8)
w = 12.5
y_f1, y_f2 = -80.0, -80.0 + (xm - xk)
band = [(xk - w, yj3), (xk - w, y_f1), (xm - w, y_f2), (xm - w, yj1), (xm + w, yj1), (xm + w, y_f2), (xk + w, y_f1),
        (xk + w, yj3)]
bx.add_patch(plt.Polygon(band, closed=True, facecolor="#e8d9a8", edgecolor=KABEL, lw=1))
bx.plot([xk - w + 1, xk - w + 1, xm - w + 1, xm - w + 1], [yj3, y_f1, y_f2, yj1], color="#b00000", lw=1)
bx.text(xk - w - 2, yj3 + 4, "Ader 1", fontsize=8, color="#b00000", ha="right")
bx.text(xm - w - 2, yj1 - 8, "Ader 1", fontsize=8, color="#b00000", ha="right")
bx.text(xm + w + 2, (y_f1 + y_f2) / 2, "zwei Falten,\nje 45 Grad,\nVersatz %.0f mm" % (xm - xk), fontsize=8, va="center")
bx.set_aspect("equal")
bx.set_xlim(0, 135)
bx.set_ylim(-135, 110)
bx.set_xlabel("x (mm, nach rechts)")
bx.set_ylabel("y (mm)")
bx.set_title("Draufsicht", fontsize=10)

fig.tight_layout()
out = os.path.join(HW, "bilder", "kabel-lage.png")
fig.savefig(out, dpi=160)
print(out)
