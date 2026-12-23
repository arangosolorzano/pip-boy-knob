#pragma once
#include "i18n.h"
#include "led_effects.h"
#include "theme.h"

// Quick panel settings. What is changed on the knob is stored in NVS and overrides settings.txt,
// which only gives the initial values (THEME, BRIGHTNESS, LANGUAGE).
struct UiPrefs {
    Theme theme = Theme::Green;
    int brightness = 100;
    int crt = 64;
    LedMode lights = LedMode::Pulse;
    Lang lang = Lang::En;
};

UiPrefs ui_prefs_load();
void ui_prefs_save(const UiPrefs& p);  // only writes if something changed
