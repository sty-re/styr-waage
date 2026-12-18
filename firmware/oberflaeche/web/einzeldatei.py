"""Legt die Web-Demo zusammen.

    einzeldatei.py <bauordner> <seitenordner> <zielordner>

Kopiert die Seite mit styr-waage.js und .wasm in den Zielordner und baut
daraus styr-waage-demo.html, in der CSS, Skripte, Wasm, Schriften und
Fotos stecken (aus styr-waage-einzeln.js, mit -sSINGLE_FILE gebaut).
"""
import pathlib
import shutil
import sys

GRENZE = 12 * 1024 * 1024


def einbetten(text: str) -> str:
    # Ein "</script" im Skript würde das Element vorzeitig schließen.
    return text.replace("</script", "<\\/script")


def main() -> int:
    bau, seite, ziel = (pathlib.Path(p) for p in sys.argv[1:4])
    ziel.mkdir(parents=True, exist_ok=True)
    for name in ("index.html", "waage.css", "waage.js"):
        shutil.copyfile(seite / name, ziel / name)
    for name in ("styr-waage.js", "styr-waage.wasm"):
        shutil.copyfile(bau / name, ziel / name)

    html = (seite / "index.html").read_text(encoding="utf-8")
    css = (seite / "waage.css").read_text(encoding="utf-8")
    js = (seite / "waage.js").read_text(encoding="utf-8")
    modul = (bau / "styr-waage-einzeln.js").read_text(encoding="utf-8")
    ersetzen = {
        '<link rel="stylesheet" href="waage.css">': "<style>\n" + css + "</style>",
        '<script src="styr-waage.js"></script>': "<script>\n" + einbetten(modul) + "\n</script>",
        '<script src="waage.js"></script>': "<script>\n" + einbetten(js) + "</script>",
    }
    for alt, neu in ersetzen.items():
        if alt not in html:
            print(f"index.html enthält {alt} nicht", file=sys.stderr)
            return 1
        html = html.replace(alt, neu)
    datei = ziel / "styr-waage-demo.html"
    datei.write_text(html, encoding="utf-8", newline="\n")

    groesse = datei.stat().st_size
    for p in sorted(ziel.iterdir()):
        print(f"{p.stat().st_size / 1024:9.0f} kB  {p.name}")
    if groesse > GRENZE:
        print(f"styr-waage-demo.html ist größer als {GRENZE // (1024 * 1024)} MB", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
