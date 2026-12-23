# Oberfläche der Waage: LVGL 9 und der Kern, sonst nichts. Als Komponente
# von ESP-IDF oder als Bibliothek für den Simulator (simulator/).
# Auf dem PC sieht der Bau neue und gelöschte Schriften von selbst. ESP-IDF
# liest diese Datei auch im Skriptmodus, dort geht CONFIGURE_DEPENDS nicht;
# es liest sie neu, sobald sich eine CMakeLists.txt ändert.
if(ESP_PLATFORM)
	file(GLOB STYR_SCHRIFTEN ${CMAKE_CURRENT_LIST_DIR}/schriften/*.c)
else()
	file(GLOB STYR_SCHRIFTEN CONFIGURE_DEPENDS ${CMAKE_CURRENT_LIST_DIR}/schriften/*.c)
endif()
set(STYR_OBERFLAECHE_QUELLEN
	oberflaeche.c seite_teile.c seite_wiegen.c seite_kochen.c seite_zustand.c seite_werkzeuge.c
	seite_einstellungen.c seite_einrichten.c seite_entdecken.c seite_aufnehmen.c
	stil.c bausteine.c tastatur.c messung.c foto.c ${STYR_SCHRIFTEN})

if(ESP_PLATFORM)
	idf_component_register(SRCS ${STYR_OBERFLAECHE_QUELLEN} INCLUDE_DIRS "." REQUIRES kern lvgl)
	# Kleinere Tabellen für das Messen auf dem Gerät (internes RAM).
	target_compile_definitions(${COMPONENT_LIB} PRIVATE LV_LVGL_H_INCLUDE_SIMPLE MESSUNG_ABSCHNITTE=56 MESSUNG_WERTE=64)
else()
	add_library(styr_oberflaeche STATIC ${STYR_OBERFLAECHE_QUELLEN})
	target_include_directories(styr_oberflaeche PUBLIC ${CMAKE_CURRENT_LIST_DIR})
	target_compile_definitions(styr_oberflaeche PUBLIC LV_LVGL_H_INCLUDE_SIMPLE)
	target_link_libraries(styr_oberflaeche PUBLIC styr_kern lvgl_pc)
endif()
