"""Renderings der Styr-Waage ohne Effekte: flaches Licht, neutraler Grund.

python bilder.py [--variante ...] [--schema graphit|weiss|alle] [--nur gesamt|nah|vorn|hinten|unten|innen|kabel]
python bilder.py --platten       # Gesamtansicht und Schnitt am Plattenrand mit Alu- und Steinplatte
python bilder.py --haube metall  # Metallhaube: Gesamtansicht mit jeder Platte, Fuge, Schnitte
Schreibt PNG nach bilder/.
"""
import argparse
import math
import pathlib

import numpy as np
import vtk
from vtk.util.numpy_support import numpy_to_vtk, numpy_to_vtkIdTypeArray

import zusammenbau as Z
from masse import *  # noqa: F401,F403

BILDER = pathlib.Path(__file__).resolve().parent / "bilder"
GRUND = (0.94, 0.94, 0.95)


def polydaten(form, tol=0.03):
    punkte, dreiecke = form.tessellate(tol, 0.15)
    p = np.array([[q.x, q.y, q.z] for q in punkte], dtype=float)
    d = np.array(dreiecke, dtype=np.int64)
    pd = vtk.vtkPolyData()
    pts = vtk.vtkPoints()
    pts.SetData(numpy_to_vtk(p, deep=True))
    pd.SetPoints(pts)
    zellen = np.hstack([np.full((len(d), 1), 3, dtype=np.int64), d]).ravel()
    ca = vtk.vtkCellArray()
    ca.ImportLegacyFormat(numpy_to_vtkIdTypeArray(zellen, deep=True))
    pd.SetPolys(ca)
    n = vtk.vtkPolyDataNormals()
    n.SetInputData(pd)
    n.SetFeatureAngle(30)
    n.SplittingOn()
    n.ConsistencyOn()
    n.Update()
    return n.GetOutput()


def szene(teile, groesse, kanten=True):
    ren = vtk.vtkRenderer()
    ren.SetBackground(*GRUND)
    ren.AutomaticLightCreationOff()
    for pos, staerke in (((0.3, -0.6, 1.0), 0.95), ((-0.6, -0.2, 0.6), 0.45), ((0.5, 0.8, 0.3), 0.25)):
        licht = vtk.vtkLight()
        licht.SetLightTypeToSceneLight()
        licht.SetPosition(*[1000 * c for c in pos])
        licht.SetFocalPoint(0, 0, 0)
        licht.SetIntensity(staerke)
        ren.AddLight(licht)
    for form, rgb, glanz in teile:
        m = vtk.vtkPolyDataMapper()
        pd = polydaten(form)
        m.SetInputData(pd)
        a = vtk.vtkActor()
        a.SetMapper(m)
        pr = a.GetProperty()
        pr.SetColor(*rgb)
        pr.SetAmbient(0.45)
        pr.SetDiffuse(0.75)
        pr.SetSpecular(glanz)
        pr.SetSpecularPower(30)
        ren.AddActor(a)
        if not kanten:
            continue
        # Kanten fein nachziehen, damit Fasen und Fugen lesbar bleiben
        k = vtk.vtkFeatureEdges()
        k.SetInputData(pd)
        k.BoundaryEdgesOff()
        k.ManifoldEdgesOff()
        k.NonManifoldEdgesOff()
        k.FeatureEdgesOn()
        k.SetFeatureAngle(35)
        km = vtk.vtkPolyDataMapper()
        km.SetInputConnection(k.GetOutputPort())
        km.ScalarVisibilityOff()
        ka = vtk.vtkActor()
        ka.SetMapper(km)
        hell = sum(rgb) / 3
        ka.GetProperty().SetColor(*([0.5] * 3 if hell < 0.3 else [0.62] * 3))
        ka.GetProperty().SetLineWidth(1.0)
        ka.GetProperty().SetLighting(False)
        ren.AddActor(ka)
    fenster = vtk.vtkRenderWindow()
    fenster.SetOffScreenRendering(1)
    fenster.SetMultiSamples(8)
    fenster.AddRenderer(ren)
    fenster.SetSize(*groesse)
    return ren, fenster


def speichern(fenster, datei):
    fenster.Render()
    f = vtk.vtkWindowToImageFilter()
    f.SetInput(fenster)
    f.SetInputBufferTypeToRGB()
    f.ReadFrontBufferOff()
    f.Update()
    w = vtk.vtkPNGWriter()
    w.SetFileName(str(datei))
    w.SetInputConnection(f.GetOutputPort())
    w.Write()


def kamera(ren, ziel, richtung, abstand, winkel=18.0):
    """Ziel und Richtung im System von masse.toml; y wird wie die Teile gespiegelt."""
    ziel = (ziel[0], -ziel[1], ziel[2])
    richtung = (richtung[0], -richtung[1], richtung[2])
    c = ren.GetActiveCamera()
    c.SetFocalPoint(*ziel)
    r = np.array(richtung, dtype=float)
    r /= np.linalg.norm(r)
    c.SetPosition(*(np.array(ziel) + abstand * r))
    c.SetViewUp(0, 0, 1)
    c.SetViewAngle(winkel)
    ren.ResetCameraClippingRange()


SICHTBAR = {"gehaeuse", "front", "platte", "unterrahmen", "deckplatte", "kleber", "drehknopf", "display", "fuesse",
            "boden", "kragen", "kappen", "usb_buchse", "achsbund"}


def auswahl(druck, zukauf, variante, schema, namen, farbe=None):
    teile = []
    for name, (form, rolle) in list(druck.items()) + list(zukauf.items()):
        if name not in namen:
            continue
        rgb = (farbe or Z.farbe)(rolle, schema, variante)
        glanz = 0.35 if name == "display" else 0.45 if rolle == "metall" else 0.08
        teile.append((Z.spiegeln(form), rgb, glanz))
    return teile


KABEL_BODEN = {"boden", "rueckplatine", "usb_buchse", "kabel_rueck", "kabel_zelle", "kabel_akku", "zelle_fest",
               "zelle_mitte", "zelle_last", "buegel", "zwischenlage", "alu_last", "m6_fest", "m6_last", "akkudeckel",
               "stecker_rueck", "stecker_zelle", "anschlagschraube", "fangschraube"}
KABEL_SEITE = (KABEL_BODEN - {"boden", "akkudeckel", "kabel_zelle", "kabel_akku"}) | {"platine", "bauteile", "loetseite", "drehgeber", "display",
                                                       "displaykabel"}


def kabelweg(druck, zukauf, variante, schema):
    """Weg des Flachkabels: von oben ohne Gehäuse, Front, Träger und Platte; von rechts ohne Boden."""
    ren, fe = szene(auswahl(druck, zukauf, variante, schema, KABEL_BODEN), (1200, 1500))
    c = ren.GetActiveCamera()
    c.SetFocalPoint(30.0, 0.0, 8.0)
    c.SetPosition(30.0, 0.0, 900.0)
    c.SetViewUp(0, 1, 0)                     # gespiegelt: hinten oben im Bild, die Front unten
    c.SetViewAngle(18.0)
    ren.ResetCameraClippingRange()
    a = BILDER / "kabelweg-oben.png"
    speichern(fe, a)
    ren, fe = szene(auswahl(druck, zukauf, variante, schema, KABEL_SEITE), (1800, 700))
    kamera(ren, (66.0, 4.0, 20.0), (1.0, 0.0, 0.12), 640, winkel=11)
    b = BILDER / "kabelweg-seite.png"
    speichern(fe, b)
    return [a, b]


def rendere(variante, schema, nur=None, gebaut=None):
    BILDER.mkdir(exist_ok=True)
    druck, zukauf = gebaut or Z.baue(variante)
    dateien = []
    if nur in (None, "gesamt"):
        ren, fe = szene(auswahl(druck, zukauf, variante, schema, SICHTBAR), (1600, 1100))
        kamera(ren, (0, 5, 22), (0.62, 1.0, 0.78), 720)
        d = BILDER / f"{variante}-{schema}-gesamt.png"
        speichern(fe, d)
        dateien.append(d)
    if nur in (None, "nah"):
        ren, fe = szene(auswahl(druck, zukauf, variante, schema, SICHTBAR), (1400, 1000))
        ziel = punkt(D_U1 + 4, D_V0 + 4, 0)
        o = (0.0, SIN, COS)
        richtung = (0.35 + o[0], 0.25 + o[1], o[2])
        kamera(ren, ziel, richtung, 260, winkel=14)
        d = BILDER / f"{variante}-{schema}-fuge.png"
        speichern(fe, d)
        dateien.append(d)
    if nur in (None, "vorn"):
        ren, fe = szene(auswahl(druck, zukauf, variante, schema, SICHTBAR), (1600, 900))
        ziel = punkt(0, 40, 0)
        kamera(ren, ziel, (0.0, SIN, COS), 900, winkel=14)
        d = BILDER / f"{variante}-{schema}-front.png"
        speichern(fe, d)
        dateien.append(d)
    if nur == "kabel":
        dateien += kabelweg(druck, zukauf, variante, schema)
    if nur in (None, "hinten") and variante == EMPFEHLUNG:
        ren, fe = szene(auswahl(druck, zukauf, variante, schema, SICHTBAR), (1600, 700))
        kamera(ren, (0, -TIEFE / 2, 24), (0.0, -1.0, 0.12), 620, winkel=14)
        d = BILDER / f"{variante}-{schema}-hinten.png"
        speichern(fe, d)
        dateien.append(d)
    if nur in (None, "unten") and variante == EMPFEHLUNG:
        ren, fe = szene(auswahl(druck, zukauf, variante, schema, SICHTBAR), (1200, 1500))
        c = ren.GetActiveCamera()
        c.SetFocalPoint(0.0, 0.0, 3.6)
        c.SetPosition(0.0, 0.0, -1000.0)
        c.SetViewUp(0, 1, 0)                 # Rückwand oben im Bild
        c.SetViewAngle(17.0)
        ren.ResetCameraClippingRange()
        d = BILDER / f"{variante}-{schema}-unten.png"
        speichern(fe, d)
        dateien.append(d)
    if nur == "innen":
        namen = set(druck) | set(zukauf)
        namen -= {"gehaeuse", "platte", "kragen"}
        ren, fe = szene(auswahl(druck, zukauf, variante, schema, namen), (1600, 1100))
        kamera(ren, (0, 0, 20), (0.5, 0.8, 0.9), 760)
        d = BILDER / f"{variante}-{schema}-innen.png"
        speichern(fe, d)
        dateien.append(d)
    return dateien


# Schnittbilder ------------------------------------------------------------

SCHNITT_FARBEN = {
    "stirnteil": (0.10, 0.10, 0.11), "resethalter": (0.58, 0.48, 0.68), "kleber_stirn": (0.85, 0.65, 0.20),
    "gehaeuse": (0.30, 0.30, 0.33), "boden": (0.55, 0.42, 0.30), "front": (0.10, 0.10, 0.11),
    "platte": (0.80, 0.80, 0.83), "traeger": (0.30, 0.45, 0.62), "kragen": (0.62, 0.30, 0.30),
    "akkudeckel": (0.40, 0.58, 0.40), "klemmrahmen": (0.58, 0.48, 0.68), "drehknopf": (0.15, 0.15, 0.16),
}

SCHNITTE = [
    # Name, Ebenenpunkt, Normale (Blickrichtung von dort), Bildmitte, halbe Bildhöhe in mm, Teile oder None (alle)
    ("schnitt-boden-gehaeuse", (0, 20, 0), (0, 1, 0), (95, 20, 10), 9, None),
    ("schnitt-knick", (40, 0, 0), (1, 0, 0), (40, 57, 48), 6, None),
    ("schnitt-front-unten", (-60, 0, 0), (1, 0, 0), (-60, 120, 12), 12, None),
    ("schnitt-seitenfuge", (0, 0, 30), (0, 0, 1), (97, 58, 30), 8, None),
    ("schnitt-display-unterkante", (-20, 0, 0), (1, 0, 0), (-20, 116, 15), 8, None),
    ("schnitt-knopf", (DG["u"], 0, 0), (1, 0, 0), punkt(DG["u"], DG["v"], -2), 14, None),
    ("schnitt-usb", (64, 0, 0), (1, 0, 0), (64, -127, 15), 8, None),
    ("schnitt-akkudeckel", (-14, 0, 0), (1, 0, 0), (-14, -86, 14), 14, None),
    ("schnitt-platte-kragen", (0, -36, 0), (0, 1, 0), (86, -36, 52), 8, None),
    ("schnitt-platte-stift", (0, -70, 0), (0, 1, 0), (-55, -70, 52), 9, None),
    ("schnitt-wiegezelle", (0, -36, 0), (0, 1, 0), (0, -36, 28), 40, None),
    # Überlastbügel: quer durch die Madenschrauben unter dem Lastblock, längs durch eine M6 der Zelle
    ("schnitt-anschlag-quer", (BG["anschlag_x"], 0, 0), (1, 0, 0), (BG["anschlag_x"], -36, 22), 24, None),
    ("schnitt-buegel-laengs", (0, -43.5, 0), (0, 1, 0), (6, -43.5, 26), 62, None),
    ("schnitt-buegel-schenkel", (0, -54.5, 0), (0, 1, 0), (6, -54.5, 26), 62, None),
    ("schnitt-fangbolzen", (40, 0, 0), (1, 0, 0), (40, -89, 15), 10, None),
    # Nadelloch, Zunge und Reset-Taster, längs durch die Achse und quer vor dem Stößel
    ("schnitt-reset", (46, 0, 0), (1, 0, 0), (46, -126.5, 16), 6, None),
    ("schnitt-reset-quer", (0, -126.4, 0), (0, 1, 0), (46, -126.4, 16), 6, None),
    # Lautsprecher in seiner Tasche, Schlitze darunter, Haken für die Litze
    ("schnitt-lautsprecher", (0, 108.5, 0), (0, 1, 0), (72, 108.5, 9), 18, None),
    ("schnitt-lautsprecher-laengs", (71.8, 0, 0), (1, 0, 0), (71.8, 113, 10), 14, None),
    # Flachkabel unter dem Steg des Bügels am festen Ende, durch eine M6-Senkschraube
    ("schnitt-band-buegel", (0, -43.5, 0), (0, 1, 0), (64, -43.5, 10), 9, None),
    # Flachkabel: Schlaufe über der vorderen Rippe, Falten, Bogen in J1
    ("schnitt-band-vorn", (70, 0, 0), (1, 0, 0), (70, 80, 16), 22, None),
]


def schnittbild(gebaut, name, punkt0, normale, mitte, halb, teile=None, variante=EMPFEHLUNG):
    """Schneidet alle Teile an einer Ebene und blickt senkrecht auf die Schnittfläche."""
    import cadquery as cq
    druck, zukauf = gebaut
    n = cq.Vector(*normale)
    # Halbraum vor der Ebene (in Blickrichtung) wird entfernt
    gross = 1000.0
    box = cq.Solid.makeBox(gross, gross, 0.3, pnt=cq.Vector(-gross / 2, -gross / 2, -0.3))
    # Box so drehen, dass ihre +z-Achse auf n zeigt
    z = cq.Vector(0, 0, 1)
    achse = z.cross(n)
    if achse.Length > 1e-9:
        winkel = math.degrees(math.acos(max(-1.0, min(1.0, z.dot(n)))))
        box = box.rotate(cq.Vector(0, 0, 0), achse, winkel)
    elif n.z < 0:
        box = box.rotate(cq.Vector(0, 0, 0), cq.Vector(1, 0, 0), 180)
    box = box.translate(cq.Vector(*punkt0))
    liste = []
    for nm, (form, rolle) in list(druck.items()) + list(zukauf.items()):
        if teile and nm not in teile:
            continue
        bb = form.BoundingBox()
        if (bb.xmax < mitte[0] - 3 * halb or bb.xmin > mitte[0] + 3 * halb or bb.ymax < mitte[1] - 3 * halb
                or bb.ymin > mitte[1] + 3 * halb or bb.zmax < mitte[2] - 3 * halb or bb.zmin > mitte[2] + 3 * halb):
            continue
        try:
            rest = form.intersect(box)
        except Exception:  # noqa: BLE001
            continue
        if rest.Volume() < 1e-3:
            continue
        rgb = SCHNITT_FARBEN.get(nm, Z.farbe(rolle, "graphit", variante))
        liste.append((Z.spiegeln(rest), rgb, 0.0))
    ren, fe = szene(liste, (1200, 900), kanten=False)
    c = ren.GetActiveCamera()
    c.ParallelProjectionOn()
    ziel = (mitte[0], -mitte[1], mitte[2])
    r = (normale[0], -normale[1], normale[2])
    c.SetFocalPoint(*ziel)
    c.SetPosition(*(np.array(ziel) + 500 * np.array(r)))
    c.SetViewUp(*((0, -1, 0) if abs(normale[2]) > 0.9 else (0, 0, 1)))
    c.SetParallelScale(halb)
    ren.ResetCameraClippingRange()
    d = BILDER / f"{name}.png"
    speichern(fe, d)
    return d


def platten_bilder(schema="graphit"):
    """Alu- und Steinplatte: Gesamtansicht und Schnitt durch Plattenrand, Kleberfuge und Labyrinth."""
    dateien = []
    for art in ("alu", "stein"):
        druck, zukauf = Z.baue(EMPFEHLUNG, art)
        ren, fe = szene(auswahl(druck, zukauf, EMPFEHLUNG, schema, SICHTBAR), (1600, 1100))
        kamera(ren, (0, 12, 24), (0.62, 1.0, 0.78), 830)
        d = BILDER / f"{EMPFEHLUNG}-{schema}-gesamt-{art}.png"
        speichern(fe, d)
        dateien.append(d)
        dateien.append(schnittbild((druck, zukauf), f"schnitt-platte-{art}", (0, -36, 0), (0, 1, 0), (86, -36, 56), 10))
    return dateien


METALL_SCHNITTE = [
    # Trennfuge Metall/Stirnteil: längs durch die Seitenwand mit Falz, längs durch das Deck neben dem Durchbruch
    ("metall-schnitt-falz", (0, 0, 30), (0, 0, 1), (100, 38, 30), 7, None),
    ("metall-schnitt-trennfuge-deck", (95, 0, 0), (1, 0, 0), (95, 39, 48), 5, None),
    # Erdung: Öse unter dem Dom hinten mittig, Passleiste und Lippe des Bodens
    ("metall-schnitt-erdung", (0, -123.1, 0), (0, 1, 0), (0, -123.1, 9), 7, None),
    # Reset: Nadelloch im Metall, Resethalter mit Zunge
    ("metall-schnitt-reset", (46, 0, 0), (1, 0, 0), (46, -126.5, 18), 7, None),
    # USB-C in der Rückwand aus Metall
    ("metall-schnitt-usb", (64, 0, 0), (1, 0, 0), (64, -127, 15), 8, None),
]


def metall_bilder(schema="graphit"):
    """Metallhaube: Gesamtansicht mit jeder Platte, Nahaufnahme der Trennfuge, Schnitte."""
    import metallhaube as MH
    sichtbar = SICHTBAR | {"stirnteil", "kleber_stirn"}
    dateien = []
    for art in PLATTE_ARTEN:
        gebaut = MH.baue(EMPFEHLUNG, art)
        druck, zukauf = gebaut
        ren, fe = szene(auswahl(druck, zukauf, EMPFEHLUNG, schema, sichtbar, MH.farbe_metall), (1600, 1100))
        kamera(ren, (0, 12, 24), (0.62, 1.0, 0.78), 830)
        d = BILDER / f"metall-{schema}-gesamt-{art}.png"
        speichern(fe, d)
        dateien.append(d)
        if art == "petg":
            ren, fe = szene(auswahl(druck, zukauf, EMPFEHLUNG, schema, sichtbar, MH.farbe_metall), (1400, 1000))
            kamera(ren, (100, MH.Y_TRENN, 42), (0.9, 0.35, 0.45), 190, winkel=14)
            d = BILDER / f"metall-{schema}-fuge.png"
            speichern(fe, d)
            dateien.append(d)
            alt = SCHNITT_FARBEN["gehaeuse"]
            SCHNITT_FARBEN["gehaeuse"] = (0.50, 0.56, 0.64)       # Edelstahl stahlblau, PETG dunkel
            dateien += [schnittbild(gebaut, *s_) for s_ in METALL_SCHNITTE]
            SCHNITT_FARBEN["gehaeuse"] = alt
    return dateien


def alle_schnitte(variante=EMPFEHLUNG):
    import math as _m  # noqa: F401
    gebaut = Z.baue(variante)
    return [schnittbild(gebaut, *s, variante=variante) for s in SCHNITTE]


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--variante", default="alle")
    ap.add_argument("--schema", default="alle")
    ap.add_argument("--nur", default=None)
    ap.add_argument("--schnitte", action="store_true")
    ap.add_argument("--platten", action="store_true")
    ap.add_argument("--haube", default="petg", choices=["petg", "metall"])
    a = ap.parse_args()
    if a.haube == "metall":
        for d in metall_bilder():
            print(d)
        raise SystemExit
    if a.platten:
        for d in platten_bilder():
            print(d)
        raise SystemExit
    if a.schnitte:
        for d in alle_schnitte():
            print(d)
        raise SystemExit
    for v in (VARIANTEN if a.variante == "alle" else [a.variante]):
        gebaut = Z.baue(v)
        for s in (("graphit", "weiss") if a.schema == "alle" else [a.schema]):
            for d in rendere(v, s, a.nur, gebaut):
                print(d)
