// LVGL 9 configuration for Pip-Boy Knob (ST77916 360x360, RGB565).
// Anything not defined here takes the default from lv_conf_internal.h.
#if 1
#ifndef LV_CONF_H
#define LV_CONF_H

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565
#define LV_USE_FLOAT 1  // without this, arc text rounds angles to degrees and letters pile up

// LVGL memory in PSRAM (implemented in src/hal/display.cpp).
#define LV_USE_STDLIB_MALLOC  LV_STDLIB_CUSTOM
#define LV_USE_STDLIB_STRING  LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_BUILTIN

#define LV_USE_OS LV_OS_NONE  // LVGL is only touched from the UI task (core 1)

#define LV_DEF_REFR_PERIOD 15  // ~66 Hz max.; the default (33 ms) tops out at 30 FPS
#define LV_DPI_DEF 130

#define LV_USE_SYSMON 1
#define LV_USE_PERF_MONITOR 0  // FPS goes to Serial: on screen it would cover the status arc

// No LVGL themes: the default theme paints the focused element blue (FOCUS_KEY state).
// All colours come from src/ui/theme.cpp.
#define LV_USE_THEME_DEFAULT 0
#define LV_USE_THEME_SIMPLE 0
#define LV_USE_THEME_MONO 0

#define LV_USE_QRCODE 1  // address of the AI setup page
#define LV_USE_SNAPSHOT 1  // screenshots over Serial (src/debug_remote.cpp)

#define LV_USE_LOG 1
#define LV_LOG_LEVEL LV_LOG_LEVEL_WARN
#define LV_LOG_PRINTF 1

// Own fonts (src/ui/fonts, Latin-1): Roboto Mono and Roboto Condensed, OFL 1.1 licence.
#define LV_FONT_MONTSERRAT_14 0
#define LV_FONT_CUSTOM_DECLARE        \
    LV_FONT_DECLARE(font_mono_16)     \
    LV_FONT_DECLARE(font_mono_20)     \
    LV_FONT_DECLARE(font_mono_28)     \
    LV_FONT_DECLARE(font_cond_20)     \
    LV_FONT_DECLARE(font_icons_20)    \
    LV_FONT_DECLARE(font_media_36)    \
    LV_FONT_DECLARE(font_clock_64)
#define LV_FONT_DEFAULT &font_mono_16

#endif
#endif
