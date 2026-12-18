# ESP-IDF-Projekt der Waage, ESP-IDF v6.1, Ziel esp32s31 (docs/modul.md).
# Kern und Oberfläche sind Komponenten, die auch auf dem PC bauen
# (firmware/pc). Bauen siehe README.md.
cmake_minimum_required(VERSION 3.22)
set(PROJECT_VER "1.0.0")
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/kern ${CMAKE_CURRENT_LIST_DIR}/oberflaeche)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# Kennzeichen der Platine. Es steht als Projektname styr-waage-<kennzeichen>
# in der App-Beschreibung des Abbilds (esp_app_desc_t): Styr liest es beim
# Hochladen und hält je Platine eine Fassung bereit, die Waage nennt es beim
# Abfragen (docs/schnittstelle.md › Aktualisieren). Es folgt aus den
# sdkconfig-Dateien, damit Abbild und Platine nicht auseinanderlaufen.
if(NOT STYR_PLATINE)
	if(SDKCONFIG_DEFAULTS MATCHES "sdkconfig\\.platine")
		set(STYR_PLATINE platine-a)
	else()
		set(STYR_PLATINE testboard)
	endif()
	# Das Messprogramm spricht nicht mit Styr; Styr nimmt es nicht an.
	if(SDKCONFIG_DEFAULTS MATCHES "sdkconfig\\.messen")
		string(APPEND STYR_PLATINE "-messen")
	endif()
endif()
project(styr-waage-${STYR_PLATINE})
if((CONFIG_STYR_BOARD_EIGENE AND NOT STYR_PLATINE MATCHES "^platine-a")
   OR (CONFIG_STYR_BOARD_WAVESHARE AND NOT STYR_PLATINE MATCHES "^testboard"))
	message(FATAL_ERROR "Kennzeichen ${STYR_PLATINE} passt nicht zur Platine in sdkconfig")
endif()

# Styr nimmt höchstens 4 MB an (FIRMWARE_HOECHSTENS in lib/server/waage_geraet.ts),
# die Partition fasst 5 MB. Der Bau bricht ab, bevor ein Abbild die 4 MB
# reißt, und warnt ab 3,5 MB.
set(STYR_ABBILD_GRENZE 4194304 CACHE STRING "Höchstgröße des Abbilds in Byte")
set(STYR_ABBILD_WARNUNG 3670016 CACHE STRING "Ab hier warnt der Bau")
add_custom_target(abbild_groesse ALL
	COMMAND ${CMAKE_COMMAND} -DDATEI=${CMAKE_BINARY_DIR}/${CMAKE_PROJECT_NAME}.bin
	        -DGRENZE=${STYR_ABBILD_GRENZE} -DWARNUNG=${STYR_ABBILD_WARNUNG}
	        -P ${CMAKE_CURRENT_LIST_DIR}/werkzeuge/abbild-groesse.cmake
	DEPENDS gen_project_binary
	VERBATIM)
