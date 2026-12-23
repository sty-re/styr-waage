# Alles, was ohne ESP-IDF auf dem PC läuft: Kern mit Tests und der
# Simulator der Oberfläche, der jede Seite als PNG schreibt.
#
#   cmake -S firmware/pc -B firmware/pc/build
#   cmake --build firmware/pc/build --config Release
#   ctest --test-dir firmware/pc/build -C Release
cmake_minimum_required(VERSION 3.20)
project(styr_waage_pc C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(MSVC)
	add_compile_options(/utf-8 /W3)
	add_compile_definitions(_CRT_SECURE_NO_WARNINGS)
else()
	add_compile_options(-Wall -Wextra -Wno-unused-parameter)
endif()

# Kern und Tests mit AddressSanitizer und UBSan (GCC, Clang), so in der CI.
option(STYR_SANITIZER "Fehler im Speicher und undefiniertes Verhalten melden" OFF)
if(STYR_SANITIZER AND NOT MSVC)
	add_compile_options(-fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer -g -O1)
	add_link_options(-fsanitize=address,undefined)
endif()

set(STYR_FIRMWARE ${CMAKE_CURRENT_SOURCE_DIR}/..)
add_subdirectory(${STYR_FIRMWARE}/kern kern)

enable_testing()
foreach(name filter waage protokoll ota knopf anforderung funktionen entdecken ton aufnahme ablauf zufall)
	add_executable(test_${name} ${STYR_FIRMWARE}/kern/tests/test_${name}.c ${STYR_FIRMWARE}/kern/tests/pruefen.c)
	target_link_libraries(test_${name} styr_kern)
	add_test(NAME ${name} COMMAND test_${name})
endforeach()

option(STYR_SIMULATOR "Simulator der Oberfläche bauen (braucht LVGL)" ON)
if(STYR_SIMULATOR)
	add_subdirectory(${STYR_FIRMWARE}/oberflaeche/simulator simulator)
	# Nichts verschiebt sich, Zonen, Tabellenziffern, Drehknopf; bekannte
	# Befunde in layout-erwartet.txt.
	add_test(NAME layout COMMAND layout --erwartet ${STYR_FIRMWARE}/oberflaeche/simulator/layout-erwartet.txt)
endif()

# Der Download einer neuen Fassung gegen einen HTTP-Testserver, mit
# demselben Kern wie auf der Waage (werkzeuge/ota-pruefen.py).
add_executable(ota_holen ota_holen.c)
target_link_libraries(ota_holen styr_kern)
if(WIN32)
	target_link_libraries(ota_holen ws2_32)
endif()
# Der Kern als Programm, für werkzeuge/aufnahme-pruefen.mjs gegen ein
# laufendes Styr. Kein ctest, dafür braucht es einen Server.
add_executable(waage_leitung waage_leitung.c)
target_link_libraries(waage_leitung styr_kern)
find_package(Python3 COMPONENTS Interpreter)
if(Python3_FOUND)
	add_test(NAME ota_http COMMAND Python3::Interpreter ${STYR_FIRMWARE}/werkzeuge/ota-pruefen.py $<TARGET_FILE:ota_holen>)
	# Pins der eigenen Platine gegen ihre Netzliste (werkzeuge/pins-pruefen.py).
	add_test(NAME pins COMMAND Python3::Interpreter ${STYR_FIRMWARE}/werkzeuge/pins-pruefen.py)
endif()
