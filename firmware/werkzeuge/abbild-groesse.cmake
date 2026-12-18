# Prüft nach dem Bau die Größe des Abbilds (aus firmware/CMakeLists.txt).
# Styr nimmt höchstens 4 MB an; darüber bricht der Bau ab, ab der Warnschwelle
# meldet er sich.
#
#   cmake -DDATEI=build/styr-waage-testboard.bin -DGRENZE=4194304 -DWARNUNG=3670016 -P abbild-groesse.cmake
if(NOT EXISTS "${DATEI}")
	message(FATAL_ERROR "Abbild fehlt: ${DATEI}")
endif()
file(SIZE "${DATEI}" groesse)
math(EXPR kb "${groesse} / 1024")
math(EXPR grenze_kb "${GRENZE} / 1024")
if(groesse GREATER GRENZE)
	message(FATAL_ERROR "Abbild ${kb} KB, Styr nimmt höchstens ${grenze_kb} KB an (FIRMWARE_HOECHSTENS)")
elseif(groesse GREATER WARNUNG)
	message(WARNING "Abbild ${kb} KB, nah an der Grenze von ${grenze_kb} KB, die Styr annimmt")
else()
	message(STATUS "Abbild ${kb} KB von höchstens ${grenze_kb} KB")
endif()
