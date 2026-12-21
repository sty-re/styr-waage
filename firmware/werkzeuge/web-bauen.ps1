# Baut die Web-Demo nach firmware/web-demo/ (wie web-bauen.sh), für
# PowerShell unter Windows. Braucht Docker und git.
#
#   powershell -File firmware/werkzeuge/web-bauen.ps1
$ErrorActionPreference = 'Stop'

$emsdk = 'emscripten/emsdk:4.0.10'
$lvglFassung = 'v9.6.1'

$repo = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if (-not (Test-Path (Join-Path $repo '.werkzeug\lvgl\lvgl.h'))) {
	git clone --depth 1 --branch $lvglFassung https://github.com/lvgl/lvgl.git (Join-Path $repo '.werkzeug\lvgl')
	if ($LASTEXITCODE -ne 0) { throw 'LVGL ließ sich nicht holen' }
}

# .werkzeug ist in einem Worktree oft eine Junction auf den Haupt-Checkout.
# Docker folgt ihr nicht, deshalb das echte Ziel zusätzlich einhängen.
$werkzeug = Get-Item (Join-Path $repo '.werkzeug')
$werkzeugPfad = if ($werkzeug.LinkType) { [string]($werkzeug.Target | Select-Object -First 1) } else { $werkzeug.FullName }

$befehl = @'
set -e
emcmake cmake -S firmware/oberflaeche/web -B firmware/build-web -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build firmware/build-web -j "$(nproc)"
python3 firmware/oberflaeche/web/einzeldatei.py firmware/build-web firmware/oberflaeche/web/seite firmware/web-demo
'@
docker run --rm -v "${repo}:/repo" -v "${werkzeugPfad}:/repo/.werkzeug" -w /repo $emsdk sh -c $befehl
if ($LASTEXITCODE -ne 0) { throw 'Bau der Web-Demo fehlgeschlagen' }
