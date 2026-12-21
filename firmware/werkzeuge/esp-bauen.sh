#!/bin/sh
# Baut die Firmware in Docker mit ESP-IDF v6.1.1 (docs/modul.md), ohne
# lokales ESP-IDF. Aus firmware/ aufrufen:
#
#   sh werkzeuge/esp-bauen.sh                    alle drei Fassungen
#   sh werkzeuge/esp-bauen.sh testboard          nur eine
#
# Ergebnis in build-<fassung>/styr-waage-<kennzeichen>.bin (testboard,
# platine-a, testboard-messen; firmware/CMakeLists.txt).
#
# set-target löscht den Bauordner und baut alles neu (etwa 30 min). Es
# läuft nur, wenn der Ordner noch für kein oder ein anderes Ziel
# eingerichtet ist; sonst baut idf.py nur, was sich geändert hat.
set -e
BILD=espressif/idf:v6.1.1
ZIEL=esp32s31
for f in ${*:-testboard platine messen}; do
	case $f in
	testboard) d="sdkconfig.defaults;sdkconfig.testboard" ;;
	platine) d="sdkconfig.defaults;sdkconfig.platine" ;;
	messen) d="sdkconfig.defaults;sdkconfig.testboard;sdkconfig.messen" ;;
	*) echo "unbekannte Fassung: $f" >&2; exit 2 ;;
	esac
	schritte=build
	if ! grep -qx "CONFIG_IDF_TARGET=\"$ZIEL\"" "build-$f/sdkconfig" 2>/dev/null; then
		schritte="set-target $ZIEL build"
	fi
	echo "=== $f ($schritte)"
	# shellcheck disable=SC2086
	MSYS_NO_PATHCONV=1 docker run --rm -v "$(pwd -W 2>/dev/null || pwd)":/projekt -w /projekt -e HOME=/tmp "$BILD" \
		idf.py -B "build-$f" -D SDKCONFIG="build-$f/sdkconfig" -D SDKCONFIG_DEFAULTS="$d" $schritte
	ls -l "build-$f"/styr-waage-*.bin
done
