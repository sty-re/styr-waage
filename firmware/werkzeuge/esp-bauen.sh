#!/bin/sh
# Baut die Firmware in Docker mit ESP-IDF v6.1.1 (docs/modul.md), ohne
# lokales ESP-IDF. Aus firmware/ aufrufen:
#
#   sh werkzeuge/esp-bauen.sh                    alle drei Fassungen
#   sh werkzeuge/esp-bauen.sh testboard          nur eine
#
# Ergebnis in build-<fassung>/styr-waage-<kennzeichen>.bin (testboard,
# platine-a, testboard-messen; firmware/CMakeLists.txt).
set -e
BILD=espressif/idf:v6.1.1
for f in ${*:-testboard platine messen}; do
	case $f in
	testboard) d="sdkconfig.defaults;sdkconfig.testboard" ;;
	platine) d="sdkconfig.defaults;sdkconfig.platine" ;;
	messen) d="sdkconfig.defaults;sdkconfig.testboard;sdkconfig.messen" ;;
	*) echo "unbekannte Fassung: $f" >&2; exit 2 ;;
	esac
	echo "=== $f"
	docker run --rm -v "$PWD":/projekt -w /projekt -e HOME=/tmp "$BILD" \
		idf.py -B "build-$f" -D SDKCONFIG="build-$f/sdkconfig" -D SDKCONFIG_DEFAULTS="$d" set-target esp32s31 build
	ls -l "build-$f"/styr-waage-*.bin
done
