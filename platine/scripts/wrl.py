"""Einfache 3D-Ersatzmodelle als VRML-Quader für Teile, für die KiCad 10 kein Modell mitbringt.

Ein Modell ist eine Liste von Quadern (x0, y0, x1, y1, z0, z1) in mm im Footprint-Rahmen von KiCad
(x nach rechts, y nach unten, z nach oben ab Platinenoberseite). KiCad liest VRML in Einheiten von
0,1 Zoll (2,54 mm) mit y nach oben; box_wrl rechnet das um. Das Fertigungsskript liest dieselben
Quader zurück (read_boxes), um die Bauhöhe zu prüfen.
"""

U = 2.54


def box_wrl(path, boxes, color=(0.2, 0.2, 0.2)):
    out = ["#VRML V2.0 utf8", "# Styr-Waage Ersatzmodell, boxes in mm (KiCad frame): " +
           "; ".join("%.3f %.3f %.3f %.3f %.3f %.3f" % b for b in boxes)]
    for x0, y0, x1, y1, z0, z1 in boxes:
        cx, cy, cz = (x0 + x1) / 2 / U, -(y0 + y1) / 2 / U, (z0 + z1) / 2 / U
        sx, sy, sz = abs(x1 - x0) / U, abs(y1 - y0) / U, abs(z1 - z0) / U
        out.append("Transform { translation %.5f %.5f %.5f children [ Shape { appearance Appearance { material "
                   "Material { diffuseColor %.2f %.2f %.2f } } geometry Box { size %.5f %.5f %.5f } } ] }"
                   % (cx, cy, cz, color[0], color[1], color[2], sx, sy, sz))
    open(path, "w", encoding="utf-8").write("\n".join(out) + "\n")


def read_boxes(path):
    for line in open(path, encoding="utf-8"):
        if line.startswith("# Styr-Waage Ersatzmodell"):
            spec = line.split(":", 1)[1]
            return [tuple(float(v) for v in part.split()) for part in spec.split(";") if part.strip()]
    return []
