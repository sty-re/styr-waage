"""Trägt die Änderungen des Gehäuseskripts in masse.toml ein.

Arbeitet auf Textebene, damit Kommentare und fremde, noch nicht
committete Änderungen (Platinenskript) erhalten bleiben. Mit --index
wird nur die Fassung aus HEAD plus diese Änderungen committet.
"""
import subprocess, sys, pathlib, os, tempfile

WURZEL = pathlib.Path(__file__).resolve().parents[2]

ERSETZUNGEN = [
    ("#         Tischplatte.\n",
     "#         Tischplatte.\n"
     "#         Achtung: x rechts, y zum Benutzer und z oben ergeben ein\n"
     "#         linkshändiges System. CAD rechnet rechtshändig. Das\n"
     "#         Gehäuseskript rechnet mit den Zahlen dieser Datei und spiegelt\n"
     "#         beim Export y: In STEP und 3MF zeigt die Front nach -y.\n"),
    ("hoehe = 56.0            # mit Füßen und Platte, darf das Gehäuseskript bis 60 anheben\n",
     "hoehe = 60.0            # mit Füßen und Platte, Oberkante der Wiegeplatte\n"
     "# Vom Gehäuseskript auf 60 angehoben: Zwischen Deck und Platte liegen das\n"
     "# Labyrinth (Kragen 3 mm, Luft 1,5 mm darüber und darunter) und eine\n"
     "# 6,5 mm dicke Platte, die als Sandwich gedruckt steif genug ist.\n"
     "deck_hoehe = 52.0       # Oberseite des Decks hinter dem Knick\n"
     "knick_y = 58.0          # hier beginnt die Schräge, Oberkante der Front\n"
     "boden_unterkante = 3.6  # Füße 4,1 mm in 0,5 mm tiefen Senkungen\n"
     "boden_dicke = 2.4\n"),
    ("breite = 199.0          # u von -99.5 bis +99.5\n"
     "laenge = 74.5           # v von 0 bis 74.5\n",
     "# Die Front reicht vom Knick (v = 0) bis an die Innenkante der Fasen.\n"
     "# Ihre Fuge zum Gehäuse liegt damit in Körperkanten: oben im Knick,\n"
     "# seitlich und unten im Übergang von Fläche zu Fase. Gegenüber dem\n"
     "# Konzept liegt v = 0 dadurch 3,5 mm weiter oben (y = 58 statt 61),\n"
     "# Display, Drehgeber und Platine rücken mit und gewinnen unten Platz.\n"
     "breite = 200.0          # u von -100 bis +100\n"
     "laenge = 78.5           # v von 0 bis 78,5\n"),
    ("kabel_dicke = 0.3\n",
     "kabel_dicke = 0.3\n"
     "# Lage im Gehäuse (Gehäuseskript, empfohlene Frontvariante \"blende\"):\n"
     "# Das Glas liegt hinter einem 1,2 mm dicken Fensterrand, die Rückseite\n"
     "# des Moduls bei n = 5,9 (mit Dickentoleranz 6,2). Variante \"fenster\":\n"
     "# 1,5 und 6,2 (6,5). Variante \"tasche\": Glas bündig, 0 und 4,7 (5,0).\n"
     "n_glas = 1.2\n"
     "# Unter der Modulkante sind in v 3,5 mm für die Umlenkung um 180°\n"
     "# freigehalten. Nachgerechnet: Der tiefste Punkt des Kabelbogens liegt\n"
     "# 2,1 mm über der Innenseite des Bodens.\n"
     "kabel_biegeraum = 3.5\n"),
    ("# Platzhalter, noch nicht aus einer Zeichnung gelesen: Das Gehäuseskript\n"
     "# setzt hier die Werte aus docs/datenblaetter/Zemic-L6D.pdf ein.\n"
     "lochabstand_laengs = 106.0      # zwischen den beiden Lochpaaren\n"
     "lochabstand_paar = 15.0         # innerhalb eines Paars, entlang der Länge\n",
     "# Lochbild aus der Zeichnung der Zemic L6D, docs/datenblaetter/Zemic-L6D.pdf\n"
     "# Seite 3 (Nr. 2022.12 L6D Rev12). CZL601-standardloadcells.pdf Seite 1\n"
     "# zeigt dieselben Maße (106, 12, 15, 30). Je Ende zwei Gewinde M6-6H\n"
     "# durchgehend, das Paar liegt QUER zur Zelle, mittig auf der Breite.\n"
     "lochabstand_laengs = 106.0      # zwischen den beiden Lochpaaren\n"
     "lochabstand_paar = 15.0         # innerhalb eines Paars, quer zur Zelle\n"
     "loch_vom_ende = 12.0\n"
     "block_laenge = 25.0             # Befestigungsblock je Ende, dazwischen der Messteil\n"
     "# Einbau: Zelle längs x, festes Ende mit Kabel rechts (+x) auf dem Boden,\n"
     "# Lastende links. Der Träger reicht über den Messteil bis zur Mitte.\n"),
    ("dicke = 2.4\nspalt_rundum = 1.5\n",
     "dicke = 6.5             # als Sandwich gedruckt, 5 Decklagen, 20 % Füllung\n"
     "spalt_rundum = 1.5      # Luft zwischen Plattenunterseite und Deck\n"),
    ("fuss_hoehe = 4.1\n",
     "fuss_hoehe = 4.1\n"
     "fuss_senkung = 0.5\n"
     "schraube_kopf_durchmesser = 5.6   # ISO 14583 M3\n"
     "schraube_kopf_hoehe = 2.2\n"
     "kernloch = 2.5                    # M3 direkt in gedruckte Dome\n"
     "durchgang = 3.4\n"
     "einsatz_aussen = 4.6\n"
     "# Wiegezelle: Aluplatten zwischen Zelle und Druckteil (Zukaufteil,\n"
     "# AlMg3 4 mm, gesägt und gebohrt).\n"
     "aluplatte_dicke = 4.0\n"
     "schraube_zelle = \"ISO 7380-1 M6x16 10.9\"\n"
     "m6_kopf_durchmesser = 10.5\n"
     "m6_kopf_hoehe = 3.3\n"
     "anschlag_schraube = \"ISO 4026 M3x10 mit Polyamid-Klemmteil\"\n"
     "schaumband_dicke = 1.5             # PE geschlossenzellig, einseitig klebend\n"),
    ("dicke = 6.5             # als Sandwich gedruckt, 5 Decklagen, 20 % Füllung\n"
     "spalt_rundum = 1.5      # Luft zwischen Plattenunterseite und Deck\n",
     "dicke = 4.0             # liegt flächig auf dem Rippenträger (Spinne) unter dem Deck\n"
     "spalt_rundum = 1.5      # Luft zwischen Schürze der Platte und Deck\n"),
    ("# Labyrinth (Kragen 3 mm, Luft 1,5 mm darüber und darunter) und eine\n"
     "# 6,5 mm dicke Platte, die als Sandwich gedruckt steif genug ist.\n",
     "# Labyrinth (Kragenrahmen 2,5 mm über dem Deck, Luft 1,5 mm darüber und\n"
     "# darunter) und die 4 mm dicke Platte auf dem Rippenträger.\n"),
    ("anschlag_schraube = \"ISO 4026 M3x10 mit Polyamid-Klemmteil\"\n",
     "anschlag_schraube = \"ISO 4026 M3x6 mit Polyamid-Klemmteil\"\n"
     "magnet = \"Scheibenmagnet NdFeB N42, 10 x 3 mm\"   # 2 Stück im Rippenträger\n"
     "stahlscheibe = \"Scheibe 1.4016 (ferritisch), 12 x 1 mm\"   # 2 Stück in der Platte\n"
     "akku_polster = \"Schaumstoff PE 30 x 20 x 2 mm, einseitig klebend\"\n"),
    ("# Lage im Gehäuse (Gehäuseskript, empfohlene Frontvariante \"blende\"):\n"
     "# Das Glas liegt hinter einem 1,2 mm dicken Fensterrand, die Rückseite\n"
     "# des Moduls bei n = 5,9 (mit Dickentoleranz 6,2). Variante \"fenster\":\n"
     "# 1,5 und 6,2 (6,5). Variante \"tasche\": Glas bündig, 0 und 4,7 (5,0).\n"
     "n_glas = 1.2\n",
     "# Lage im Gehäuse (Gehäuseskript, empfohlene Frontvariante \"blende\"):\n"
     "# Glas bündig mit der Front (n = 0), Rückseite des Moduls bei n = 4,7\n"
     "# (mit Dickentoleranz 5,0). Ein Dichtband um die Modulkante schließt die\n"
     "# Fuge hinter dem Glas. Variante \"fenster\": Glas hinter 1,5 mm Rand.\n"
     "n_glas = 0.0\n"),
    ("u_mitte = -36.25        # Mitte des Moduls in der Front\nv_mitte = 37.25\n",
     "# Lage nach den Regeln für die Front (Gehäuseskript, 2026-12-18): sichtbare\n"
     "# Frontfläche v 0 bis 81,14 (Knick bis vordere Fase), u -100 bis +100\n"
     "# (Fasenkanten). Glas mit gleichem Rand oben, unten und links: 6,97 mm.\n"
     "# Die leuchtende Fläche sitzt damit 2,5 mm über der Mitte (Datenblatt:\n"
     "# aktive Fläche 31,11 statt 33,6 mm von oben). Bisher -36,25 / 37,25.\n"
     "u_mitte = -40.28        # Mitte des Moduls in der Front\nv_mitte = 40.57\n"),
    ("u = 52.0\nv = 37.25\n",
     "# Mitte zwischen rechter Glaskante (u 12,47) und rechter Frontkante (100),\n"
     "# auf der Mittellinie der Front. Bisher 52,0 / 37,25.\n"
     "u = 56.23\nv = 40.57\n"),
    ("loecher = [[-71.0, 12.0], [-44.0, 52.0], [24.0, 12.0], [24.0, 52.0], [93.5, 52.0]]\n",
     "# Vom Gehäuseskript (2026-12-18): Das Display rückt nach den Regeln für die\n"
     "# Front um du = -4,03 und dv = +3,32. Mit ihm wandern die beiden Kabel und\n"
     "# damit das Loch zwischen ihnen (bisher -44 / 52), die FPC-Stecker (bisher\n"
     "# -60 / 32 und -35 / 32) und die Sperrflächen. Platinenumriss und die\n"
     "# übrigen Löcher bleiben.\n"
     "loecher = [[-71.0, 12.0], [-48.16, 52.0], [24.0, 12.0], [24.0, 52.0], [93.5, 52.0]]\n"),
    ("fpc40_u = -60.0\nfpc40_v = 32.0\nfpc6_u = -35.0\nfpc6_v = 32.0\n",
     "fpc40_u = -64.03\nfpc40_v = 35.32\nfpc6_u = -39.03\nfpc6_v = 35.32\n"),
    ("sperr_vorderseite = [[-47.5, -40.5, 3.0, 55.0, 2.0], [-74.5, -67.5, 3.0, 15.5, 2.0], [-70.5, -49.5, 45.0, 56.0, 3.0]]\n",
     "sperr_vorderseite = [[-51.7, -44.6, 3.0, 55.0, 2.0], [-74.5, -67.5, 3.0, 15.5, 2.0], [-74.8, -53.3, 48.4, 56.0, 3.0]]\n"),
    ("unterseite_z = 10.5            # auf 4,5 mm hohen Domen über dem Boden (innen z = 6)\n",
     "unterseite_z = 12.0            # auf 6 mm hohen Domen: Kernloch endet 1,5 mm über der Unterseite\n"),
    ("knopf_durchmesser = 35.0\n",
     "knopf_durchmesser = 40.0       # 59,5 % der Glashöhe (bisher 35)\n"),
    ("# 2,1 mm über der Innenseite des Bodens.\n",
     "# 1,5 mm über der Innenseite des Bodens (Bauraum großzügig gerechnet).\n"),
    ('akku_polster = "Schaumstoff PE 30 x 20 x 2 mm, einseitig klebend"\n',
     'akku_polster = "Schaumstoff PE 30 x 20 x 2 mm, einseitig klebend"\n\n[rueckplatine]\n# Vom Gehäuseskript angelegt (2026-12-18). Zweite Platine mit USB-C-Buchse,\n# Lader, Akkuschutz und Akkustecker, waagerecht auf vier Domen des Bodens an\n# der Rückwand, Bauteile oben, Kabel mit Steckern zur Hauptplatine.\n# Gerätekoordinaten (siehe oben), die Buchse steckt nach hinten (-y).\n# Lage rechts hinten: frei von Wiegezelle, Füßen, Rippen und Fangbolzen; der\n# Akku liegt links daneben, sein Kabel bleibt kurz.\nx_min = 8.0\nx_max = 80.0\ny_min = -127.3                 # Hinterkante, 0,3 mm vor der Innenseite der Rückwand\ny_max = -97.3\ndicke = 1.6\nunterseite_z = 10.5            # auf 4,5 mm hohen Domen über dem Boden (innen z = 6)\n# Lasche unter der Buchse, reicht in eine Tasche der Rückwand\nlasche_x = [58.0, 70.0]\nlasche_y_min = -129.3\nloecher = [[55.5, -123.5], [72.5, -123.5], [12.0, -123.5], [12.0, -101.0]]   # M3, zwei neben der Buchse\n# Vom Platinenskript: Die Löcher neben der Buchse lagen bei x = 57 und 71. Ein\n# Schraubenkopf (5,6 mm) hätte dort das Buchsengehäuse (x 59,5 bis 68,5) um\n# 0,3 mm überdeckt und die hinteren Schirmlaschen berührt. Jetzt 1,2 mm Luft.\nloch_durchmesser = 3.2\nfreiraum_oben = 12.0           # über der Platine frei bis zum Rippenträger (dieser hält 1,5 mm Luft darüber)\nanschlag_y = -97.1             # Rippe des Bodens vor der Vorderkante, nimmt die Steckkraft\nbuchse = "HRO TYPE-C-31-M-12 (C165948), liegend"\nbuchse_x = 64.0\nbuchse_breite = 8.94\nbuchse_hoehe = 3.26\nbuchse_laenge = 7.35\nbuchse_ueberstand = 0.4        # über die Platinenkante (Datenblatt)\nbuchse_vorderkante_y = -129.7  # 0,3 mm hinter der Außenfläche der Rückwand\nschlitz = [9.4, 3.7]           # Langloch in der Rückwand, volle Endradien\n'),
    # Gruppe aus Glas und Knopf mittig auf der Front (2026-12-18, zweiter Schritt)
    ("# (Fasenkanten). Glas mit gleichem Rand oben, unten und links: 6,97 mm.\n"
     "# Die leuchtende Fläche sitzt damit 2,5 mm über der Mitte (Datenblatt:\n"
     "# aktive Fläche 31,11 statt 33,6 mm von oben). Bisher -36,25 / 37,25.\n"
     "u_mitte = -40.28        # Mitte des Moduls in der Front\n",
     "# (Fasenkanten). Glas oben und unten 6,97 mm vom Rand. Glas und Knopf\n"
     "# stehen als Gruppe mittig: Rand links = Abstand Knopf zur rechten Kante\n"
     "# = 15,37 mm, Glas zu Knopf 23,76 mm. Die leuchtende Fläche sitzt 2,5 mm\n"
     "# über der Mitte (Datenblatt: aktive Fläche 31,11 statt 33,6 mm von oben).\n"
     "# Bisher -36,25 / 37,25, im ersten Schritt -40,28 / 40,57.\n"
     "u_mitte = -31.88        # Mitte des Moduls in der Front\n"),
    ("# Mitte zwischen rechter Glaskante (u 12,47) und rechter Frontkante (100),\n"
     "# auf der Mittellinie der Front. Bisher 52,0 / 37,25.\n"
     "u = 56.23\n",
     "# Auf der Mittellinie der Front, 15,37 mm (Rand) von der rechten Kante bis\n"
     "# zum Knopf (Durchmesser 40). Bisher 52,0 / 37,25, im ersten Schritt 56,23.\n"
     "u = 64.63\n"),
    ("# Front um du = -4,03 und dv = +3,32. Mit ihm wandern die beiden Kabel und\n",
     "# Front um du = +4,37 und dv = +3,32 (Glas und Knopf als Gruppe mittig). Mit\n"
     "# ihm wandern die beiden Kabel und\n"),
    ("loecher = [[-71.0, 12.0], [-48.16, 52.0], [24.0, 12.0], [24.0, 52.0], [93.5, 52.0]]\n",
     "loecher = [[-71.0, 12.0], [-39.76, 52.0], [24.0, 12.0], [24.0, 52.0], [93.5, 52.0]]\n"),
    ("fpc40_u = -64.03\n", "fpc40_u = -55.63\n"),
    ("fpc6_u = -39.03\n", "fpc6_u = -30.63\n"),
    ("sperr_vorderseite = [[-51.7, -44.6, 3.0, 55.0, 2.0], [-74.5, -67.5, 3.0, 15.5, 2.0], [-74.8, -53.3, 48.4, 56.0, 3.0]]\n",
     "sperr_vorderseite = [[-43.3, -36.2, 3.0, 55.0, 2.0], [-74.5, -67.5, 3.0, 15.5, 2.0], [-66.4, -44.9, 48.4, 56.0, 3.0]]\n"),
    # Senkschrauben an der Zelle: unter der Aluplatte des festen Endes läuft das Flachkabel
    ('schraube_zelle = "ISO 7380-1 M6x16 10.9"\nm6_kopf_durchmesser = 10.5\n',
     '# Senkschrauben, bündig in den Aluplatten (90° gesenkt): unter der Platte am\n'
     '# festen Ende läuft das Flachkabel zur Rückplatine.\n'
     'schraube_zelle = "ISO 10642 M6x16 10.9"\nm6_kopf_durchmesser = 12.0\n'),
]


def aendern(text):
    for alt, neu in ERSETZUNGEN:
        alte_zeilen = set(alt.splitlines())
        neue = [z for z in neu.splitlines() if z.strip() and z not in alte_zeilen]
        kennung = neue[0] if neue else neu
        if neu in text or kennung in text:
            continue    # schon eingetragen, auch wenn später weiter geändert
        n = text.count(alt)
        if n == 0:
            continue    # von einer späteren Änderung schon ersetzt
        if n != 1:
            raise SystemExit(f"Stelle nicht eindeutig gefunden:\n{alt}")
        text = text.replace(alt, neu)
    return text


def git(*a, eingabe=None, env=None):
    return subprocess.run(["git", "-C", str(WURZEL), *a], input=eingabe, capture_output=True, encoding="utf-8",
                          text=True, check=True, env=env).stdout.strip()


if __name__ == "__main__":
    datei = WURZEL / "masse.toml"
    datei.write_text(aendern(datei.read_text(encoding="utf-8")), encoding="utf-8", newline="\n")
    if "--commit" in sys.argv:
        nachricht = sys.argv[sys.argv.index("--commit") + 1]
        kopf = git("rev-parse", "HEAD")
        alt = git("cat-file", "-p", "HEAD:masse.toml").replace(chr(13), "")
        neu = aendern(alt + "\n").rstrip("\n") + "\n"
        with tempfile.TemporaryDirectory() as tmp:
            roh = pathlib.Path(tmp) / "masse.toml"
            roh.write_bytes(neu.replace(chr(13), "").encode("utf-8"))
            blob = git("hash-object", "-w", str(roh))
            env = dict(os.environ, GIT_INDEX_FILE=str(pathlib.Path(tmp) / "index"))
            git("read-tree", "HEAD", env=env)
            git("update-index", "--cacheinfo", f"100644,{blob},masse.toml", env=env)
            baum = git("write-tree", env=env)
        commit = git("commit-tree", baum, "-p", kopf, "-m", nachricht)
        git("update-ref", "refs/heads/main", commit, kopf)
        git("update-index", "--cacheinfo", f"100644,{blob},masse.toml")
        print(commit)
