# Web-Demo: Kern, Oberfläche und LVGL mit Emscripten nach WebAssembly.
# Gebaut von werkzeuge/web-bauen.sh (Docker, emscripten/emsdk), nicht von
# firmware/pc. Zwei Ziele mit denselben Bibliotheken:
#   styr-waage          .js und .wasm nebeneinander, für die Website
#   styr-waage-einzeln  alles in einer .js, für die Einzeldatei
cmake_minimum_required(VERSION 3.20)
project(styr_waage_web C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_FLAGS_RELEASE "-O2 -DNDEBUG")
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release)
endif()

set(STYR_FIRMWARE ${CMAKE_CURRENT_SOURCE_DIR}/../..)
set(STYR_LVGL "${STYR_FIRMWARE}/../.werkzeug/lvgl" CACHE PATH "LVGL 9.6.1")
if(NOT EXISTS "${STYR_LVGL}/lvgl.h")
	message(FATAL_ERROR "LVGL fehlt unter ${STYR_LVGL}")
endif()

# Fassung wie auf dem Gerät (PROJECT_VER in firmware/CMakeLists.txt).
file(STRINGS ${STYR_FIRMWARE}/CMakeLists.txt STYR_VER_ZEILE REGEX "set\\(PROJECT_VER")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" STYR_FASSUNG "${STYR_VER_ZEILE}")

add_subdirectory(${STYR_FIRMWARE}/kern kern)

# LVGL mit denselben Einstellungen wie der Simulator (simulator/lv_conf.h).
file(GLOB_RECURSE LVGL_QUELLEN ${STYR_LVGL}/src/*.c)
add_library(lvgl_pc STATIC ${LVGL_QUELLEN})
target_include_directories(lvgl_pc PUBLIC ${STYR_LVGL} ${STYR_FIRMWARE}/oberflaeche/simulator)
target_compile_definitions(lvgl_pc PUBLIC LV_CONF_INCLUDE_SIMPLE LV_LVGL_H_INCLUDE_SIMPLE)
target_compile_options(lvgl_pc PRIVATE -w)

add_subdirectory(${STYR_FIRMWARE}/oberflaeche oberflaeche)

set(STYR_WEB_QUELLEN haupt.c styr.c aufnahme.c rezepte.c)
set(STYR_WEB_LINK
	-sMODULARIZE=1
	-sEXPORT_NAME=StyrWaage
	-sENVIRONMENT=web
	-sINITIAL_MEMORY=64MB
	-sALLOW_MEMORY_GROWTH=0
	-sSTACK_SIZE=1MB
	-sEXPORTED_FUNCTIONS=_main,_web_start,_web_rgba,_web_zeiger,_web_knopf,_web_drehen,_web_last,_web_styr,_web_vorrat,_web_zuruecksetzen,_web_lage,_web_messung
	-sEXPORTED_RUNTIME_METHODS=ccall,HEAPU8,HEAP16
	--embed-file ${STYR_FIRMWARE}/oberflaeche/simulator/beispiele@/beispiele
)

foreach(ziel styr-waage styr-waage-einzeln)
	add_executable(${ziel} ${STYR_WEB_QUELLEN})
	set_target_properties(${ziel} PROPERTIES SUFFIX ".js")
	target_compile_definitions(${ziel} PRIVATE STYR_FASSUNG="${STYR_FASSUNG}")
	target_compile_options(${ziel} PRIVATE -Wall -Wextra -Wno-unused-parameter)
	target_link_libraries(${ziel} styr_oberflaeche)
	target_link_options(${ziel} PRIVATE ${STYR_WEB_LINK})
endforeach()
target_link_options(styr-waage-einzeln PRIVATE -sSINGLE_FILE=1)
