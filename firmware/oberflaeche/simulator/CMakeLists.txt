# Simulator: LVGL mit einem Speicher-Display, ohne Fenster. Schreibt jede
# Seite als PNG nach firmware/bilder/.
#
# LVGL liegt nicht im Repo. STYR_LVGL zeigt auf eine Kopie von LVGL 9.6.1,
# vorgegeben ist .werkzeug/lvgl im Repo (siehe firmware/README.md).
set(STYR_LVGL "${CMAKE_CURRENT_LIST_DIR}/../../../.werkzeug/lvgl" CACHE PATH "LVGL 9.6.1")
if(NOT EXISTS "${STYR_LVGL}/lvgl.h")
	message(FATAL_ERROR "LVGL fehlt unter ${STYR_LVGL}: git clone --depth 1 --branch v9.6.1 https://github.com/lvgl/lvgl.git .werkzeug/lvgl")
endif()

# LVGL ist neun Zehntel des Baus. Die CI übersetzt es einmal und gibt die
# fertige Bibliothek danach hier an (.github/workflows/firmware.yml).
set(STYR_LVGL_BIB "" CACHE FILEPATH "fertige liblvgl_pc.a, leer: aus den Quellen bauen")
if(STYR_LVGL_BIB)
	add_library(lvgl_pc STATIC IMPORTED GLOBAL)
	set_target_properties(lvgl_pc PROPERTIES IMPORTED_LOCATION ${STYR_LVGL_BIB})
	target_include_directories(lvgl_pc INTERFACE ${STYR_LVGL} ${CMAKE_CURRENT_LIST_DIR})
	target_compile_definitions(lvgl_pc INTERFACE LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE)
else()
	file(GLOB_RECURSE LVGL_QUELLEN ${STYR_LVGL}/src/*.c)
	add_library(lvgl_pc STATIC ${LVGL_QUELLEN})
	target_include_directories(lvgl_pc PUBLIC ${STYR_LVGL} ${CMAKE_CURRENT_LIST_DIR})
	target_compile_definitions(lvgl_pc PUBLIC LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE)
	if(MSVC)
		target_compile_options(lvgl_pc PRIVATE /W0)
	else()
		target_compile_options(lvgl_pc PRIVATE -w)
	endif()
endif()

add_subdirectory(.. oberflaeche)

add_executable(simulator main.c messen.c)
target_link_libraries(simulator styr_oberflaeche)
target_compile_definitions(simulator PRIVATE
	STYR_BILDER="${CMAKE_CURRENT_LIST_DIR}/../../bilder"
	STYR_BEISPIELE="${CMAKE_CURRENT_LIST_DIR}/beispiele"
)

# Prüfung der Anordnung (ctest "layout", siehe layout.c).
add_executable(layout layout.c)
target_link_libraries(layout styr_oberflaeche)
