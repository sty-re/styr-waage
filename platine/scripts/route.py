"""styr-waage.kicad_pcb mit Freerouting verdrahten, Flächen füllen, Masse vernähen (nach dem Beispiel heizkreis-lite).

  "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts/route.py [Durchgänge]

Braucht Freerouting 2.6.0 und eine Java-25-Laufzeit über FREEROUTING_JAR und FREEROUTING_JAVA (nichts wird
installiert). Ablauf:
1. Platine laden, freie Leiterbahnen und die Flächen der Außenlagen löschen. Die GND-Fläche auf In1 und die
   3V3-Fläche auf In2 bleiben: beide sind Versorgungslagen (LT_POWER), Freerouting verbindet GND und 3V3 über Vias
   mit ihnen und legt dort keine Bahnen. Gesperrte Bahnen (Schaltknoten) bleiben stehen. DSN nach fab/route/ schreiben, mit den Klassenabständen des Analogteils (add_class_class).
2. Freerouting laufen lassen, Sitzung einlesen, zu dünne Bahnen auf das Minimum verbreitern.
3. Flächen wieder anlegen (waage_board.add_pours), füllen; GND-Vias auf einem Raster außerhalb des Analogteils,
   GNDA-Vias im Analogteil, ein Via in jedes Flächenstück ohne Halt, dann mit der DRC offene GND-Pads anbinden.
"""
import json
import math
import os
import subprocess
import sys

import pcbnew

HERE = os.path.dirname(os.path.abspath(__file__))
HW = os.path.dirname(HERE)
sys.path.insert(0, HERE)
# route.py [rueck] [Durchgänge]: ohne "rueck" die Hauptplatine
RUECK = len(sys.argv) > 1 and sys.argv[1] == "rueck"
if RUECK:
    sys.argv.pop(1)
    import rueck_board as B  # noqa: E402
else:
    import waage_board as B  # noqa: E402

NAME = "styr-waage-rueck" if RUECK else "styr-waage"
BOARD = os.path.join(HW, NAME + ".kicad_pcb")
WORK = os.path.join(HW, "fab", "route-rueck" if RUECK else "route")
KICAD_CLI = os.path.join(os.path.dirname(sys.executable), "kicad-cli.exe")
mm = pcbnew.FromMM
VIA_D, VIA_DRILL, GRID = 0.6, 0.3, 4.0
MIN_TRACK = 0.15
CU = (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu)
OUTER = (pcbnew.F_Cu, pcbnew.B_Cu)


def fill(board):
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())


class Copper:
    """Kupfer auf allen Lagen, für Kollisionstests neuer Vias und Bahnen (Zonen zählen nicht)."""

    def __init__(self, board):
        self.items = []
        self.cls = {}
        for fp in board.GetFootprints():
            for pad in fp.Pads():
                for layer in CU:
                    if pad.IsOnLayer(layer):
                        self.items.append((pad.GetNetname(), layer, pad.GetEffectiveShape(layer), pad))
        for t in board.GetTracks():
            for layer in CU:
                if t.IsOnLayer(layer):
                    self.items.append((t.GetNetname(), layer, t.GetEffectiveShape(layer), t))
                    self.cls[t.GetNetname()] = t.GetNetClassName()

    def free(self, layer, test, own, own_gap=0.25, other_gap=0.4):
        for net, lay, shp, it in self.items:
            if lay != layer:
                continue
            gap = own_gap if net == own else other_gap
            # GNDA-Vias halten die Regel analog_abstand (1,5 mm) zu Bahnen der lauten Klassen ein
            if own == "GNDA" and net != own and self.cls.get(net, "").split(",")[0] in LAUT:
                gap = 1.6
            if test(shp, mm(gap)):
                return False
        return True



LAUT = ("LCD", "HV", "USB", "AUDIO")       # laute Klassen: 1,6 mm Abstand zu ANALOG


def inside(poly, x, y):
    c = False
    for (x1, y1), (x2, y2) in zip(poly, poly[1:] + poly[:1]):
        if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * (x2 - x1) / (y2 - y1):
            c = not c
    return c


def edge_dist(poly, x, y):
    best = 1e9
    for (x1, y1), (x2, y2) in zip(poly, poly[1:] + poly[:1]):
        dx, dy = x2 - x1, y2 - y1
        t = max(0.0, min(1.0, ((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy)))
        best = min(best, math.hypot(x - x1 - t * dx, y - y1 - t * dy))
    return best


def add_via(board, net, x_nm, y_nm):
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(pcbnew.VECTOR2I(int(x_nm), int(y_nm)))
    v.SetWidth(mm(VIA_D))
    v.SetDrill(mm(VIA_DRILL))
    v.SetNet(net)
    board.Add(v)
    return v


def holes_of(board):
    h = [(p.GetPosition(), max(p.GetDrillSize().x, p.GetDrillSize().y))
         for fp in board.GetFootprints() for p in fp.Pads() if p.GetDrillSize().x > 0]
    h += [(v.GetPosition(), v.GetDrill()) for v in board.GetTracks() if v.GetClass() == "PCB_VIA"]
    return h


def in_keepout(x, y):
    if any(math.hypot(x - hx, y - hy) < B.HOLE_KEEPOUT_R + 0.6 for hx, hy in B.HOLES):
        return True
    return False


def no_via_areas(board):
    """Sperrflächen, die Vias verbieten (Löcher, Kanten, Antenne, Lochraster)."""
    return [z for z in board.Zones() if z.GetIsRuleArea() and z.GetDoNotAllowVias()]


def in_no_via(areas, c):
    return any(z.Outline().Collide(c, mm(VIA_D / 2 + 0.05)) for z in areas)


def stitch(board):
    """Vias auf einem Raster: GND außerhalb, GNDA innerhalb des Analogteils; jedes Via geht durch alle Lagen,
    also nur dort, wo auf allen vier Lagen nichts Fremdes im Weg ist."""
    nets = {"GND": board.FindNet("GND"), "GNDA": board.FindNet("GNDA")}
    cu = Copper(board)
    holes = holes_of(board)
    areas = no_via_areas(board)
    added = {"GND": 0, "GNDA": 0}
    u = B.U0 + 2.0
    while u < B.U1:
        v = B.V0 + 2.0
        while v < B.V1:
            if inside(B.OUTLINE, u, v) and edge_dist(B.OUTLINE, u, v) > 1.0 and not in_keepout(u, v):
                ana = inside(B.ANALOG_AREA, u, v)
                if ana and edge_dist(B.ANALOG_AREA, u, v) < 1.0:
                    v += GRID / 2
                    continue
                net = "GNDA" if ana else "GND"
                c = B.V(u, v)
                ok = all((c - h).EuclideanNorm() >= mm(VIA_DRILL / 2 + 0.6) + d / 2 for h, d in holes) and                     not in_no_via(areas, c)
                if ok:
                    for layer in CU:
                        if layer == pcbnew.In1_Cu and net == "GND":
                            continue
                        if not cu.free(layer, lambda shp, g: shp.Collide(c, g + mm(VIA_D / 2)), net, 0.3, 0.4):
                            ok = False
                            break
                if ok:
                    add_via(board, nets[net], c.x, c.y)
                    holes.append((c, mm(VIA_DRILL)))
                    added[net] += 1
            v += GRID / 2
        u += GRID
    return added


def stitch_islands(board):
    """ein Via in jedes Stück der GND- und GNDA-Füllung auf den Außenlagen, das kein Via und kein
    durchkontaktiertes Pad seines Netzes hält (wo eines hineinpasst)."""
    holes = holes_of(board)
    cu = Copper(board)
    areas = no_via_areas(board)
    added = 0
    for z in board.Zones():
        if z.GetIsRuleArea() or z.GetNetname() not in ("GND", "GNDA"):
            continue
        net = z.GetNetname()
        anchors = [t.GetPosition() for t in board.GetTracks() if t.GetClass() == "PCB_VIA" and t.GetNetname() == net]
        anchors += [p.GetPosition() for f in board.GetFootprints() for p in f.Pads()
                    if p.GetNetname() == net and p.GetDrillSize().x > 0]
        for layer in OUTER:
            if not z.IsOnLayer(layer):
                continue
            polys = z.GetFilledPolysList(layer)
            for i in range(polys.OutlineCount()):
                o = polys.Outline(i)
                if any(o.PointInside(a) for a in anchors):
                    continue
                bb = o.BBox()
                step = mm(0.25)
                done = False
                y = bb.GetTop() + step
                while y < bb.GetBottom() and not done:
                    x = bb.GetLeft() + step
                    while x < bb.GetRight() and not done:
                        c = pcbnew.VECTOR2I(int(x), int(y))
                        if o.PointInside(c) and not in_no_via(areas, c) and \
                                all((c - h).EuclideanNorm() >= mm(VIA_DRILL / 2 + 0.6) + d / 2 for h, d in holes) and \
                                all(cu.free(l_, lambda shp, g: shp.Collide(c, g + mm(VIA_D / 2)), net, 0.0, 0.4)
                                    for l_ in CU if not (l_ == pcbnew.In1_Cu and net == "GND")) and \
                                all(o.PointInside(pcbnew.VECTOR2I(int(c.x + mm(VIA_D / 2) * dx), int(c.y + mm(VIA_D / 2) * dy)))
                                    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                            add_via(board, board.FindNet(net), c.x, c.y)
                            holes.append((c, mm(VIA_DRILL)))
                            anchors.append(c)
                            added += 1
                            done = True
                        x += step
                    y += step
    return added


def drc_report():
    rpt = os.path.join(WORK, "drc.json")
    subprocess.run([KICAD_CLI, "pcb", "drc", "--format", "json", "--severity-all", "-o", rpt, BOARD], capture_output=True)
    return json.load(open(rpt, encoding="utf-8"))


def join_pairs(board, pairs, netname):
    """Paare (x, y) in mm Seitenkoordinaten von Teilen desselben Netzes, die die DRC als offen meldet: mit einer
    0,3-mm-Bahn auf einer Außenlage verbinden, wenn sie nichts berührt."""
    cu = Copper(board)
    net = board.FindNet(netname)
    joined = 0
    for a, b in pairs:
        pa, pb = pcbnew.VECTOR2I(mm(a[0]), mm(a[1])), pcbnew.VECTOR2I(mm(b[0]), mm(b[1]))
        if (pa - pb).EuclideanNorm() > mm(4.0):
            continue
        seg = pcbnew.SHAPE_SEGMENT(pa, pb, mm(0.3))
        for layer in OUTER:
            ia = [it for n, lay, shp, it in cu.items if lay == layer and n == netname and shp.Collide(pa, 0)]
            ib = [it for n, lay, shp, it in cu.items if lay == layer and n == netname and shp.Collide(pb, 0)]
            if not ia or not ib:
                continue
            if all(n == netname or not shp.Collide(seg, mm(0.3)) for n, lay, shp, it in cu.items if lay == layer):
                t = pcbnew.PCB_TRACK(board)
                t.SetStart(pa)
                t.SetEnd(pb)
                t.SetWidth(mm(0.3))
                t.SetLayer(layer)
                t.SetNet(net)
                board.Add(t)
                cu.items.append((netname, layer, t.GetEffectiveShape(layer), t))
                joined += 1
                break
    return joined


# Breite nach dem Routen, wo sie über der Klassenbreite liegt: Rückplatine POWER wird mit 0,3 mm geroutet (Pins
# des TPS2116) und danach so weit wie möglich auf 0,6 mm gebracht
ZIELBREITE = {"POWER": 0.6} if RUECK else {}


def widen_tracks(board, ziel=True):
    """Freerouting schnürt Bahnen ein, wo es eng wird, im Ausweichlauf "continue-auto-neck" auch ganze Strecken.
    Jede Bahn unter der Breite ihrer Netzklasse wird wieder auf diese Breite gesetzt (oder so breit, wie es geht),
    wenn sie dabei 0,25 mm von fremdem Kupfer bleibt, zwischen Analog- und lauten Klassen 1,6 mm."""
    pro = json.load(open(os.path.join(HW, NAME + ".kicad_pro"), encoding="utf-8"))
    breite = {c["name"]: mm(c["track_width"]) for c in pro["net_settings"]["classes"] if c.get("track_width")}
    cu = Copper(board)
    n = 0
    for t in [t for t in board.GetTracks() if t.GetClass() == "PCB_TRACK"]:
        cls = t.GetNetClassName().split(",")[0]
        want = max(breite.get(cls, breite.get("Default", t.GetWidth())), mm(ZIELBREITE.get(cls, 0)) if ziel else 0)
        have = t.GetWidth()
        if have >= want:
            continue
        own, own_cls = t.GetNetname(), t.GetNetClassName().split(",")[0]
        layer = t.GetLayer()
        for w in sorted({want, (want + have) // 2, want * 3 // 4, max(have, want // 2)}, reverse=True):
            if w <= have:
                continue
            seg = pcbnew.SHAPE_SEGMENT(t.GetStart(), t.GetEnd(), w)
            ok = True
            for net, lay, shp, it in cu.items:
                if lay != layer or net == own or it is t:
                    continue
                other_cls = cu.cls.get(net, "").split(",")[0]
                gap = 1.6 if ((own_cls == "ANALOG" and other_cls in LAUT) or
                              (own_cls in LAUT and other_cls == "ANALOG")) else 0.25
                if shp.Collide(seg, mm(gap)):
                    ok = False
                    break
            if ok:
                t.SetWidth(w)
                cu.items.append((own, layer, t.GetEffectiveShape(layer), t))
                n += 1
                break
    return n


VERSORGUNG = ("POWER", "SYSPWR", "HV")


def eingeschnuert(board):
    """Versorgungsbahnen, die nach widen_tracks noch unter drei Vierteln ihrer Klassenbreite liegen: Länge je Netz,
    wenn mehr als 2 mm (kurze Engstellen an feinen Pads bleiben erlaubt)."""
    pro = json.load(open(os.path.join(HW, NAME + ".kicad_pro"), encoding="utf-8"))
    breite = {c["name"]: mm(c["track_width"]) for c in pro["net_settings"]["classes"] if c.get("track_width")}
    lang = {}
    for t in board.GetTracks():
        cls = t.GetNetClassName().split(",")[0]
        if t.GetClass() == "PCB_TRACK" and cls in VERSORGUNG and t.GetWidth() < breite[cls] * 3 // 4:
            lang[t.GetNetname()] = lang.get(t.GetNetname(), 0.0) + t.GetLength() / 1e6
    return {n: round(v, 1) for n, v in lang.items() if v > 2.0}


def merge_close_vias(board):
    """Freerouting hält zwischen Vias desselben Netzes keinen Lochabstand ein. Liegen zwei näher als 0,3 mm Loch zu
    Loch (DRU via_via), entfällt eines; seine Bahnen enden dann am anderen."""
    vias = [t for t in board.GetTracks() if t.GetClass() == "PCB_VIA"]
    gone = set()
    n = 0
    for i, a in enumerate(vias):
        if id(a) in gone:
            continue
        for b in vias[i + 1:]:
            if id(b) in gone or a.GetNetname() != b.GetNetname():
                continue
            if (a.GetPosition() - b.GetPosition()).EuclideanNorm() < (a.GetDrill() + b.GetDrill()) / 2 + mm(0.3):
                pb = b.GetPosition()
                for t in board.GetTracks():
                    if t.GetClass() == "PCB_TRACK" and t.GetNetname() == b.GetNetname():
                        if t.GetStart() == pb:
                            t.SetStart(a.GetPosition())
                        if t.GetEnd() == pb:
                            t.SetEnd(a.GetPosition())
                board.Delete(b)
                gone.add(id(b))
                n += 1
    return n


def finish():
    board = pcbnew.LoadBoard(BOARD)
    print("zusammengelegte Vias:", merge_close_vias(board))
    print("Stich-Vias:", stitch(board))
    fill(board)
    print("Inselvias:", stitch_islands(board))
    fill(board)
    board.Save(BOARD)
    for _ in range(3):
        rep = drc_report()
        un = rep.get("unconnected_items", [])
        pairs = {}
        for v in un:
            its = v.get("items", [])
            for netname in ("GND", "GNDA"):
                if len(its) == 2 and all("[%s]" % netname in it.get("description", "") for it in its):
                    pts = [(it["pos"]["x"], it["pos"]["y"]) for it in its if "Zone" not in it.get("description", "")
                           and "Fläche" not in it.get("description", "")]
                    if len(pts) == 2:
                        pairs.setdefault(netname, []).append(tuple(pts))
        print("offen:", len(un), "Paare:", {k: len(v) for k, v in pairs.items()})
        if not pairs:
            break
        board = pcbnew.LoadBoard(BOARD)
        n = sum(join_pairs(board, p, k) for k, p in pairs.items())
        if not n:
            break
        fill(board)
        board.Save(BOARD)
    # Vias, die die DRC als hängend meldet (eine Lage, keine Bahn), entfallen
    rep = drc_report()
    dangling = [(it["pos"]["x"], it["pos"]["y"]) for v in rep.get("violations", []) if v.get("type") == "via_dangling"
                for it in v.get("items", [])]
    if dangling:
        board = pcbnew.LoadBoard(BOARD)
        drop = [t for t in board.GetTracks() if t.GetClass() == "PCB_VIA" and
                any(abs(pcbnew.ToMM(t.GetPosition().x) - x) < 0.01 and abs(pcbnew.ToMM(t.GetPosition().y) - y) < 0.01
                    for x, y in dangling)]
        for t in drop:
            board.Delete(t)
        fill(board)
        board.Save(BOARD)
        print("hängende Vias entfernt:", len(drop))
    rep = drc_report()
    fehler = [v for v in rep.get("violations", []) if v.get("severity") == "error"]
    if fehler:
        print("DRC-Fehler:", len(fehler), sorted({v.get("type") for v in fehler}))
    return len(rep.get("unconnected_items", [])) + len(fehler)


CLASS_CLASS = [("ANALOG", c, 1600) for c in LAUT] + [("RESET", "LCD", 400)]   # CHIP_EN nicht dicht neben PCLK


def add_class_class(dsn):
    """Freerouting liest die DRU-Regel analog_abstand nicht; dieselbe Regel als Specctra class_class, mit Rand."""
    s = open(dsn, encoding="utf-8").read()
    rules = "".join("    (class_class (classes %s %s)\n      (rule (clearance %d))\n    )\n" % c for c in CLASS_CLASS)
    i = s.index("  (wiring")
    j = s.rindex("  )", 0, i)
    s = s[:j] + rules + s[j:]
    open(dsn, "w", encoding="utf-8").write(s)


def main():
    """Routet bis zu dreimal, solange eine Versorgung auf ganzer Strecke eingeschnürt bleibt, Verbindungen offen
    sind oder die DRC Fehler meldet. Die Ausweichstrategie
    "continue-auto-neck" von Freerouting 2.6.0 lässt sich nicht abschalten; route_once() routet die Versorgungen
    deshalb vorab und sperrt sie, die Prüfung fängt den Rest."""
    sys.stdout.reconfigure(line_buffering=True)
    for versuch in (1, 2, 3):
        schmal = route_once()
        offen = finish()
        if not schmal and not offen:
            break
        print("Versuch %d: Versorgung eingeschnürt (mm unter 3/4 der Klassenbreite): %s, offen: %d"
              % (versuch, schmal, offen))
    if schmal or offen:
        raise SystemExit("nach drei Versuchen: eingeschnürt %s, offen %d" % (schmal, offen))


def route_once():
    """Zwei Läufe: erst nur die Versorgungen (Klassen in VERSORGUNG), die danach auf Klassenbreite gesetzt und
    gesperrt werden, dann alles Übrige. Freerouting kann sie im zweiten Lauf nicht mehr einschnüren. Am Ende sind
    sie wieder frei, damit der nächste Lauf von vorn beginnt; gesperrt bleiben nur die festen Bahnen aus
    waage_board.py."""
    passes = sys.argv[1] if len(sys.argv) > 1 else "40"
    jar = os.environ.get("FREEROUTING_JAR")
    java = os.environ.get("FREEROUTING_JAVA", "java")
    if not jar or not os.path.exists(jar):
        raise SystemExit("FREEROUTING_JAR auf freerouting-2.6.0.jar setzen (und FREEROUTING_JAVA auf ein Java-25-java.exe)")
    os.makedirs(WORK, exist_ok=True)
    pro = json.load(open(os.path.join(HW, NAME + ".kicad_pro"), encoding="utf-8"))
    klassen = [c["name"] for c in pro["net_settings"]["classes"]]
    # Klassennamen im DSN: KiCads Default heißt dort kicad_default
    signale = ",".join("kicad_default" if k == "Default" else k for k in klassen if k not in VERSORGUNG)

    board = pcbnew.LoadBoard(BOARD)
    for t_ in [t_ for t_ in board.GetTracks() if not t_.IsLocked()]:
        board.Delete(t_)
    fest = {t_.m_Uuid.AsString() for t_ in board.GetTracks()}          # feste Bahnen aus waage_board.py
    board.Save(BOARD)

    for lauf, ignorieren in ((1, signale), (2, None)):
        dsn = os.path.join(WORK, "%s-%d.dsn" % (NAME, lauf))
        ses = os.path.join(WORK, "%s-%d.ses" % (NAME, lauf))
        board = pcbnew.LoadBoard(BOARD)
        for z in [z for z in board.Zones() if not z.GetIsRuleArea() and z.GetZoneName() not in ("GND_IN1", "3V3_IN2")]:
            board.Delete(z)
        # Aussparungen der 3,3-V-Fläche auf In2 (Analogteil, unter den Spulen): Freerouting hält In2 dort sonst für
        # vorhanden und setzt +3V3-Vias hinein, die nichts verbinden. Nur für den Export auch Vias verbieten; die
        # Platine wird nach Freerouting neu geladen, dort gelten wieder die Regeln aus waage_board.py.
        for z in board.Zones():
            if z.GetIsRuleArea() and (z.GetZoneName().startswith("analog_in2") or z.GetZoneName().startswith("spule_in2")):
                z.SetDoNotAllowVias(True)
        fill(board)
        if not pcbnew.ExportSpecctraDSN(board, dsn):
            raise SystemExit("DSN-Export fehlgeschlagen")
        if not RUECK:
            add_class_class(dsn)
        print("DSN", dsn, flush=True)
        if os.path.exists(ses):
            os.remove(ses)
        # Immer ausdrücklich setzen: Freerouting speichert Einstellungen der Befehlszeile in seiner Benutzerdatei
        # (freerouting.json), ein Lauf ohne den Schalter erbte sonst die Liste des ersten Laufs.
        cmd = [java, "-jar", jar, "-de", dsn, "-do", ses, "-l", "en", "--router.autorouter.max_passes=" + passes,
               "--router.autorouter.ignore_net_classes=" + (ignorieren or "")]
        print(" ".join(cmd), flush=True)
        r = subprocess.run(cmd, cwd=WORK)
        if r.returncode != 0 or not os.path.exists(ses):
            raise SystemExit("Freerouting fehlgeschlagen (%s)" % r.returncode)

        board = pcbnew.LoadBoard(BOARD)
        for t_ in [t_ for t_ in board.GetTracks() if not t_.IsLocked()]:
            board.Delete(t_)
        for z in [z for z in board.Zones() if not z.GetIsRuleArea() and z.GetZoneName() not in ("GND_IN1", "3V3_IN2")]:
            board.Delete(z)                     # add_pours legt sie neu an, sonst lägen sie doppelt
        def schluessel(t_):
            s_, e_ = t_.GetStart(), t_.GetEnd()
            return (t_.GetNetname(), t_.GetClass(), t_.GetLayer(), s_.x, s_.y, e_.x, e_.y)
        vorher = {t_.m_Uuid.AsString() for t_ in board.GetTracks()}
        da = {schluessel(t_) for t_ in board.GetTracks()}
        if not pcbnew.ImportSpecctraSES(board, ses):
            raise SystemExit("SES-Import fehlgeschlagen")
        # Was Freerouting für gesperrte Bahnen zurückschreibt, liegt schon auf der Platine
        doppelt = [t_ for t_ in board.GetTracks() if t_.m_Uuid.AsString() not in vorher and schluessel(t_) in da]
        for t_ in doppelt:
            board.Delete(t_)
        print("Lauf %d: doppelte Bahnen entfernt: %d" % (lauf, len(doppelt)), flush=True)
        thin = [t_ for t_ in board.GetTracks() if t_.GetClass() == "PCB_TRACK" and t_.GetWidth() < mm(MIN_TRACK)]
        for t_ in thin:
            if t_.GetNetname() in ("GND", "GNDA") and t_.GetLength() < mm(1.0):
                board.Delete(t_)            # kurzer eingeschnürter Massestummel: die Fläche verbindet, finish() prüft
            else:
                t_.SetWidth(mm(MIN_TRACK))
        print("Lauf %d: auf %.2f mm verbreitert: %d" % (lauf, MIN_TRACK, len(thin)), flush=True)
        # Verbreitern über die Klassenbreite hinaus (ZIELBREITE) erst am Ende, wenn alle Bahnen liegen
        print("Lauf %d: auf die Breite der Netzklasse zurück: %d" % (lauf, widen_tracks(board, ziel=lauf == 2)),
              flush=True)
        if lauf == 1:
            for t_ in board.GetTracks():
                if t_.GetNetClassName().split(",")[0] in VERSORGUNG:
                    t_.SetLocked(True)
        else:
            for t_ in board.GetTracks():
                if t_.m_Uuid.AsString() not in fest:
                    t_.SetLocked(False)
            B.add_pours(board)
            fill(board)
        board.Save(BOARD)
    return eingeschnuert(board)


if __name__ == "__main__":
    main()
