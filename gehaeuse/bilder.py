"""Renderings der Styr-Waage ohne Effekte: flaches Licht, neutraler Grund.

python bilder.py [--variante ...] [--schema graphit|weiss|alle] [--nur gesamt|nah|innen]
Schreibt PNG nach bilder/.
"""
import argparse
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


def szene(teile, groesse):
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


SICHTBAR = {"gehaeuse", "front", "platte", "drehknopf", "display", "fuesse", "usb", "boden", "platine", "bauteile",
            "kragen"}


def auswahl(druck, zukauf, variante, schema, namen):
    teile = []
    for name, (form, rolle) in list(druck.items()) + list(zukauf.items()):
        if name not in namen:
            continue
        rgb = Z.farbe(rolle, schema, variante)
        glanz = 0.35 if name == "display" else 0.08
        teile.append((Z.spiegeln(form), rgb, glanz))
    return teile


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
        ziel = punkt(D_U1 - 2, D_V0 + 6, 0)
        o = (0.0, SIN, COS)
        richtung = (0.45 + o[0], 0.15 + o[1], o[2])
        kamera(ren, ziel, richtung, 190, winkel=14)
        d = BILDER / f"{variante}-{schema}-fuge.png"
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


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--variante", default="alle")
    ap.add_argument("--schema", default="alle")
    ap.add_argument("--nur", default=None)
    a = ap.parse_args()
    for v in (VARIANTEN if a.variante == "alle" else [a.variante]):
        gebaut = Z.baue(v)
        for s in (("graphit", "weiss") if a.schema == "alle" else [a.schema]):
            for d in rendere(v, s, a.nur, gebaut):
                print(d)
