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
]


def aendern(text):
    for alt, neu in ERSETZUNGEN:
        if neu in text:
            continue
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
