/*
 * LVGL-Einstellungen für den Simulator. Auf dem Gerät stehen dieselben
 * Werte als CONFIG_LV_* in firmware/sdkconfig.defaults; was die
 * Oberfläche braucht, muss in beiden gleich sein: 16 Bit Farbe, Bögen,
 * Beschriftungen, Knöpfe, Tastenfeld, Eingabefeld, Bilder.
 */
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565

#define LV_USE_STDLIB_MALLOC LV_STDLIB_CLIB
#define LV_USE_STDLIB_STRING LV_STDLIB_CLIB
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_CLIB

#define LV_USE_OS LV_OS_NONE
#define LV_DEF_REFR_PERIOD 16

#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF 1

/* Bildschirmfotos und das Probefoto im Kochschritt */
#define LV_USE_LODEPNG 1

#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

#define LV_USE_THEME_DEFAULT 1
#define LV_THEME_DEFAULT_DARK 1

#endif
