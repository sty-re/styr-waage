"""Bausteine für die Teile: Körper mit Fase, Frontsystem, Grundformen."""
import math

import cadquery as cq
from OCP.BRepBuilderAPI import BRepBuilderAPI_GTransform
from OCP.gp import gp_GTrsf, gp_Mat, gp_XYZ

from masse import BREITE, ECK, H, KNICK, TAN, TIEFE

V = cq.Vector


def eckig(b, t, r, x=0.0, y=0.0):
    """Rechteck mit runden Ecken als Skizze, Mitte (x, y)."""
    s = cq.Sketch().rect(b, t)
    if r > 0:
        s = s.vertices().fillet(min(r, b / 2 - 0.01, t / 2 - 0.01))
    return s.moved(cq.Location(V(x, y, 0))) if (x or y) else s


def platte_xy(b, t, r, z0, z1, x=0.0, y=0.0):
    """Senkrechtes Prisma mit rundem Rechteck als Grundriss."""
    return cq.Workplane().workplane(offset=z0).placeSketch(eckig(b, t, r, x, y)).extrude(z1 - z0).val()


def kasten(x0, x1, y0, y1, z0, z1):
    return cq.Solid.makeBox(x1 - x0, y1 - y0, z1 - z0, pnt=V(x0, y0, z0))


def walze(x, y, r, z0, z1):
    return cq.Solid.makeCylinder(r, z1 - z0, pnt=V(x, y, z0))


def umriss(einzug, z0, z1):
    """Grundriss des Geräts, um einzug nach innen versetzt."""
    return platte_xy(BREITE - 2 * einzug, TIEFE - 2 * einzug, ECK - einzug, z0, z1)


def _mit_fase(einzug, h, fase, unten, fase_hoch=None):
    """Prisma bis h mit Fase an der Oberkante: fase waagrecht, fase_hoch senkrecht (sonst 45°)."""
    b, t, r = BREITE - 2 * einzug, TIEFE - 2 * einzug, ECK - einzug
    fh = fase if fase_hoch is None else fase_hoch
    winkel = math.degrees(math.atan2(fase, fh))
    unter = cq.Workplane().workplane(offset=unten).placeSketch(eckig(b, t, r)).extrude(h - fh - unten)
    kappe = cq.Workplane().workplane(offset=h - fh).placeSketch(eckig(b, t, r)).extrude(fh, taper=winkel)
    return unter.union(kappe).val()


def scheren(form, y0=KNICK, steigung=TAN):
    """Schert z um -steigung*(y - y0): eine waagrechte Fläche wird zur Schräge.

    Ein waagrechter Abstand bleibt dabei waagrecht, deshalb bleibt die
    Fase in der Draufsicht so breit wie am Deck.
    """
    g = gp_GTrsf()
    g.SetVectorialPart(gp_Mat(1, 0, 0, 0, 1, 0, 0, -steigung, 1))
    g.SetTranslationPart(gp_XYZ(0, 0, steigung * y0))
    return cq.Shape.cast(BRepBuilderAPI_GTransform(form.wrapped, g, True).Shape())


def koerper(einzug, h_deck, fase_deck, h_schraege, fase_schraege, unten):
    """Der Gerätekörper: Deck bis zum Knick, dann 30° Schräge, Fasen rundum."""
    deck = _mit_fase(einzug, h_deck, fase_deck, unten)
    schraege = scheren(_mit_fase(einzug, h_schraege, fase_schraege, unten - 250))
    return deck.intersect(schraege)


# Frontsystem: lokal x = u, y = v, z = -n. in_front() setzt es ins Gerät.
def in_front(form):
    return form.rotate(V(0, 0, 0), V(1, 0, 0), -math.degrees(math.atan(TAN))).translate(V(0, KNICK, H))


def kasten_f(u0, u1, v0, v1, n0, n1):
    """Quader im Frontsystem, n0 < n1 (n ins Gerät)."""
    return in_front(cq.Solid.makeBox(u1 - u0, v1 - v0, n1 - n0, pnt=V(u0, v0, -n1)))


def walze_f(u, v, r, n0, n1):
    """Zylinder senkrecht zur Front zwischen n0 und n1."""
    return in_front(cq.Solid.makeCylinder(r, n1 - n0, pnt=V(u, v, -n1)))


def platte_f(b, t, r, u, v, n0, n1):
    return in_front(platte_xy(b, t, r, -n1, -n0, u, v))


def halbraum_f(n_grenze, aussen=True):
    """Alles mit n < n_grenze (aussen=True) im Frontsystem, als großer Quader."""
    if aussen:
        return kasten_f(-400, 400, -400, 400, n_grenze - 400, n_grenze)
    return kasten_f(-400, 400, -400, 400, n_grenze, n_grenze + 400)


def vereinige(formen):
    """Vereinigt alle Formen in einem Schritt und prüft das Volumen.

    Nacheinander ausgeführt verliert OCC gelegentlich einen Körper,
    deshalb ein Aufruf mit allen Formen und eine Kontrolle danach.
    """
    if len(formen) == 1:
        return formen[0]
    erg = formen[0].fuse(*formen[1:]).clean()
    groesste = max(f.Volume() for f in formen)
    if erg.Volume() < groesste - 1e-3:
        raise RuntimeError(f"Vereinigung fehlerhaft: {erg.Volume():.1f} < {groesste:.1f}")
    return erg


def abziehen(form, werkzeuge):
    if not werkzeuge:
        return form
    erg = form.cut(*werkzeuge).clean()
    if erg.Volume() > form.Volume() + 1e-3 or erg.Volume() < 0.3 * form.Volume():
        raise RuntimeError(f"Abziehen fehlerhaft: {form.Volume():.1f} -> {erg.Volume():.1f}")
    return erg


def umdrehen(profil_rz, z_achse=(0.0, 0.0)):
    """Drehkörper aus einem Profil [(r, z), ...] um die senkrechte Achse bei (x, y)."""
    w = cq.Workplane("XZ").polyline(profil_rz).close().revolve(360, (0, 0, 0), (0, 1, 0))
    return w.val().translate(V(z_achse[0], z_achse[1], 0))


def polygon_yz(punkte, x0, x1):
    """Prisma längs x aus einem Polygon in der y-z-Ebene."""
    w = cq.Workplane("YZ", origin=(x0, 0, 0)).polyline(punkte).close().extrude(x1 - x0)
    return w.val()
