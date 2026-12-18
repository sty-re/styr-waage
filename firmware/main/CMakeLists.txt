set(quellen main.c geraet.c bildschirm.c netz.c speicher.c aktualisieren.c schlafen.c ton_i2s.c messprogramm.c)
if(CONFIG_STYR_BOARD_EIGENE)
	list(APPEND quellen board/eigene_platine.c)
else()
	list(APPEND quellen board/waveshare_s31_43c.c)
endif()

idf_component_register(
	SRCS ${quellen}
	INCLUDE_DIRS "." "board"
	REQUIRES kern oberflaeche wandler drehgeber beruehrung akku freigabe
	         esp_lcd esp_driver_gpio esp_driver_ledc esp_driver_i2c esp_driver_i2s esp_driver_jpeg
	         esp_wifi esp_netif esp_event esp_http_client esp_timer esp_app_format
	         nvs_flash nvs_sec_provider app_update mbedtls esp_hw_support)
