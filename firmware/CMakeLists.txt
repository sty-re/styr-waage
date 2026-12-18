# ESP-IDF-Projekt der Waage, ESP-IDF v6.1, Ziel esp32s31 (docs/modul.md).
# Kern und Oberfläche sind Komponenten, die auch auf dem PC bauen
# (firmware/pc). Bauen siehe README.md.
cmake_minimum_required(VERSION 3.22)
set(PROJECT_VER "1.0.0")
set(EXTRA_COMPONENT_DIRS ${CMAKE_CURRENT_LIST_DIR}/kern ${CMAKE_CURRENT_LIST_DIR}/oberflaeche)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(styr-waage)
