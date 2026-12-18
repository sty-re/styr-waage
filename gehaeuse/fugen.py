"""Fugen der Styr-Waage: Lippe vorhanden, Luft gemessen, Sollbereich geprüft.

Jede Fuge wird am Modell gemessen (kleinster Abstand zwischen den Flächen,
die sich gegenüberstehen), nicht aus den Parametern abgeschrieben.
"""
import teile as T
from geometrie import kasten, kasten_f, umriss, walze, walze_f
from masse import *  # noqa: F401,F403


def _abstand(a, b):
    from OCP.BRepExtrema import BRepExtrema_DistShapeShape
    d = BRepExtrema_DistShapeShape(a.wrapped, b.wrapped)
    d.Perform()
    return d.Value()


def _teil(form, werkzeug):
    rest = form.intersect(werkzeug)
    return rest if rest.Volume() > 1e-4 else None


def fugen(alle):
    """Liste von (Fuge, Messung, gemessen, soll_min, soll_max, Lippe)."""
    erg = []

    def f(n):
        return alle[n][0]

    def mess(fuge, was, a, b, lo, hi, lippe=""):
        d = _abstand(a, b) if a is not None and b is not None else float("nan")
        erg.append((fuge, was, round(d, 3), lo, hi, lippe))

    boden, geh, front = f("boden"), f("gehaeuse"), f("front")
    lippe_txt = f"{LIPPE} x {LIPPE_H} mm, Einführschräge {EINFUEHR} mm"
    # Gehäuse und Front auf dem Boden: Lippe innen an der Wand
    lippe = _teil(boden, kasten(-200, 200, -200, 200, Z_BODEN + 0.05, Z_BODEN + LIPPE_H))
    mess("Gehäuse/Boden", "Lippe zur Wand des Gehäuses", lippe, geh, 0.15, 0.25, lippe_txt)
    mess("Front/Boden", "Lippe zur Schürze der Front", lippe, front, 0.15, 0.3, lippe_txt)
    ring = umriss(0.0, Z_UNTEN + 0.5, Z_BODEN - 0.5).cut(umriss(0.05, Z_UNTEN, Z_BODEN))
    erg.append(("Gehäuse/Boden", "Boden bündig: Material im äußersten 0,05-mm-Ring (mm³)",
                round(boden.intersect(ring).Volume(), 3), 1.0, None, "bündig"))
    # Gehäuse/Front: Decklippe über der Oberkante, Zungen in den Schürzen
    mess("Gehäuse/Front", "Fuge am Knick (sichtbar)",
         _teil(front, kasten(-90, 90, KNICK - 2, KNICK + 2, H - 2.0, 200)),
         _teil(geh, kasten(-90, 90, KNICK - 2, KNICK + 2, H - 2.0, 200)), SCHATTEN - 0.03, SCHATTEN + 0.03, "")
    mess("Gehäuse/Front", "Lippe unter der Leiste am Knick (Dichtband)",
         _teil(front, kasten(-90, 90, KNICK - 4, KNICK - 0.5, 40, H - 2.5)), geh,
         T.KNICK_DICHT - 0.05, T.KNICK_DICHT + 0.05, f"{LIPPE} mm, 45°, Dichtband 1,5 mm")
    for sx in (-1, 1):
        zunge = _teil(geh, kasten(-200, 200, T.Y_HAUBE, 200, -50, 200).intersect(
            kasten(sx * (BREITE / 2 - WAND - 0.6) if sx > 0 else -200, 200 if sx > 0 else -(BREITE / 2 - WAND - 0.6),
                   -200, 200, -50, 200)))
        mess("Gehäuse/Front", f"Zunge {'rechts' if sx > 0 else 'links'} in der Schürze", zunge, front, 0.15, 0.25,
             f"{LIPPE} mm, {T.ZUNGE_L} mm lang")
    seite = kasten(BREITE / 2 - 1.0, 200, -200, 200, Z_BODEN + 5, 40)
    mess("Gehäuse/Front", "Fuge an der Seitenwand (senkrecht)", _teil(front, seite), _teil(geh, seite),
         SCHATTEN - 0.03, SCHATTEN + 0.03, "")
    # Akkudeckel/Fach
    mess("Akkudeckel/Fach", "Lippe zur Fachwand",
         _teil(f("akkudeckel"), kasten(-200, 200, -200, 200, 0, T.FACH_O - 0.1)), boden, 0.15, 0.25,
         f"{LIPPE} x {T.FACH_DECKELLIPPE} mm")
    # Klemmrahmen/Front: Senkung über den Zentrierdomen
    _, _, n0, _ = T.display_lage(EMPFEHLUNG)
    for u, v in T.RAHMEN_ZENTRIER:
        ring = walze_f(u, v, 4.5, n0 - 0.1, n0 + 0.75).cut(walze_f(u, v, 3.0 + LIPPE_LUFT - 0.05, n0 - 1, n0 + 1))
        mess("Klemmrahmen/Front", f"Senkung am Zapfen u={u:.0f} v={v:.0f}", _teil(f("klemmrahmen"), ring),
             front, 0.15, 0.25, "Senkung 0,8 mm tief")
    # Kragen/Deck
    mess("Kragen/Deck", "Zapfen im Durchbruch", _teil(f("kragen"), kasten(-200, 200, -200, 200, 0, H - 0.05)), geh,
         0.15, 0.25, f"2,0 x {WAND} mm, Einführschräge {EINFUEHR} mm")
    # Platte/Träger: Kegel liegt an, Bohrung und Langloch, Labyrinth
    platte, spinne = f("platte"), f("traeger")
    x, y = T.STIFT_1
    mess("Platte/Träger", "Stift 1 im Kegel (Anlage)", _teil(platte, walze(x, y, 6, 40, PLATTE_U - 0.01)), spinne,
         0.0, 0.05, "Kegel 45°")
    mess("Platte/Träger", "Stift 1 zylindrisch zur Bohrung",
         _teil(platte, walze(x, y, 6, PLATTE_U - T.STIFT_LANG + 2.3, PLATTE_U - 0.05)), spinne, 0.15, 0.25, "")
    x, y = T.STIFT_2
    mess("Platte/Träger", "Stift 2 im Langloch (Anlage an der V-Flanke)",
         _teil(platte, walze(x, y, 6, 40, PLATTE_U - 0.01)), spinne, 0.0, 0.05, "")
    schuerze = _teil(platte, kasten(-200, 200, -200, 200, 0, PLATTE_U - 0.05))
    mess("Platte/Kragen", "Schürze zum Kragen (seitlich und unten)", schuerze, f("kragen"), LUFT - 0.02, LUFT + 0.3,
         "Labyrinth")
    mess("Platte/Deck", "Schürze zum Deck (senkrecht)", schuerze, geh, LUFT - 0.02, LUFT + 0.3, "")
    mess("Träger/Kragen", "Spinne zum Kragen (seitlich)", spinne, f("kragen"), LUFT - 0.02, LUFT + 0.3, "")
    # Knopf/Bund: Schirm über Kragen
    mess("Knopf/Bund", "Schirm des Knopfs zum Bund", f("drehknopf"), f("achsbund"), 0.4, 0.8, "Überdeckung 3 mm")
    # Wiegezelle: Aluplatten im Rand
    rand = _teil(boden, kasten(-200, 200, -200, 200, Z_BODEN + PAD + 0.05, Z_BODEN + PAD + 1.5))
    mess("Wiegezelle/Boden", "Aluplatte zum Rand", f("alu_fest"), rand, 0.15, 0.25, "Rand 1,5 mm")
    mess("Wiegezelle/Träger", "Aluplatte zum Rand des Fußes", f("alu_last"),
         _teil(spinne, kasten(-200, 200, -200, 200, 0, TRAEGER_U - 0.05)), 0.15, 0.25, "Rand 1,0 mm")
    return erg


def bewerten(erg):
    fehler = []
    for fuge, was, d, lo, hi, _ in erg:
        if hi is None:          # Volumenprobe: muss Material zeigen
            if not d > 0.0:
                fehler.append(f"{fuge}: {was} leer")
            continue
        if not (lo - 1e-3 <= d <= hi + 1e-3):
            fehler.append(f"{fuge}: {was} {d} mm, soll {lo} bis {hi}")
    return fehler
