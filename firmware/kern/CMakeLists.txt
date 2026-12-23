# Kern der Waage: reines C11, gebaut als Komponente von ESP-IDF oder als
# Bibliothek für den PC (firmware/pc).
set(STYR_KERN_QUELLEN filter.c waage.c sse.c json.c stand.c protokoll.c vertrauen.c ota.c knopf.c anforderung.c funktionen.c entdecken.c ton.c aufnahme.c ablauf.c ablauf_aufnahme.c)

if(ESP_PLATFORM)
	idf_component_register(SRCS ${STYR_KERN_QUELLEN} INCLUDE_DIRS ".")
else()
	add_library(styr_kern STATIC ${STYR_KERN_QUELLEN})
	target_include_directories(styr_kern PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})
	if(NOT MSVC)
		target_link_libraries(styr_kern PUBLIC m)
	endif()
endif()
