#!/bin/sh
# Baut die Web-Demo nach firmware/web-demo/: Kern, Oberfläche und LVGL mit
# Emscripten in Docker, ohne lokale Werkzeuge außer Docker und git.
#
#   sh firmware/werkzeuge/web-bauen.sh
#
# Ergebnis: index.html, waage.css, waage.js, styr-waage.js, styr-waage.wasm
# und die Einzeldatei styr-waage-demo.html, die ohne Server läuft.
set -eu

EMSDK=emscripten/emsdk:4.0.10
LVGL_FASSUNG=v9.6.1

repo=$(cd "$(dirname "$0")/../.." && pwd)
if [ ! -f "$repo/.werkzeug/lvgl/lvgl.h" ]; then
	git clone --depth 1 --branch "$LVGL_FASSUNG" https://github.com/lvgl/lvgl.git "$repo/.werkzeug/lvgl"
fi

# Git Bash unter Windows: Docker braucht den Windows-Pfad und keine
# Umschreibung der Pfade im Befehl.
quelle=$(cd "$repo" && (pwd -W 2>/dev/null || pwd))
# .werkzeug ist in einem Worktree oft eine Junction oder ein Symlink auf
# den Haupt-Checkout. Docker folgt ihr nicht, deshalb das echte Ziel
# zusätzlich an dieselbe Stelle einhängen.
werkzeug=$(cd "$repo/.werkzeug" && cd "$(pwd -P)" && (pwd -W 2>/dev/null || pwd))
benutzer=""
case "$(uname -s)" in
Linux*) benutzer="-u $(id -u):$(id -g)" ;;
esac

# shellcheck disable=SC2086
MSYS_NO_PATHCONV=1 docker run --rm $benutzer -v "$quelle:/repo" -v "$werkzeug:/repo/.werkzeug" -w /repo "$EMSDK" sh -c '
	set -e
	emcmake cmake -S firmware/oberflaeche/web -B firmware/build-web -DCMAKE_BUILD_TYPE=Release >/dev/null
	cmake --build firmware/build-web -j "$(nproc)"
	python3 firmware/oberflaeche/web/einzeldatei.py firmware/build-web firmware/oberflaeche/web/seite firmware/web-demo
'
