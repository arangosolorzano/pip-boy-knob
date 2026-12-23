#include "ui_prefs.h"

#include <Arduino.h>
#include <Preferences.h>

#include "config_files.h"
#include "config_parser.h"
#include "hal/storage.h"
#include "shell_nav.h"

UiPrefs ui_prefs_load() {
    UiPrefs u;
    auto kv = parse_key_values(storage_read_text(kSettingsFile, kConfigMaxBytes).c_str());
    if (kv["THEME"] == "amber") u.theme = Theme::Amber;
    if (!kv["BRIGHTNESS"].empty()) u.brightness = atoi(kv["BRIGHTNESS"].c_str());
    u.lang = parse_language(kv["LANGUAGE"]);
    Preferences p;
    if (p.begin("ui", true)) {
        u.theme = p.getUChar("theme", u.theme == Theme::Amber) ? Theme::Amber : Theme::Green;
        u.brightness = p.getUChar("bright", step_value(u.brightness, 0, 1, 5, 100));
        u.crt = p.getUChar("crt", u.crt);
        const uint8_t lights = p.getUChar("lights", static_cast<uint8_t>(u.lights));
        if (lights < static_cast<uint8_t>(LedMode::Count)) u.lights = static_cast<LedMode>(lights);
        const uint8_t lang = p.getUChar("lang", static_cast<uint8_t>(u.lang));
        if (lang < static_cast<uint8_t>(Lang::Count)) u.lang = static_cast<Lang>(lang);
        p.end();
    }
    u.brightness = step_value(u.brightness, 0, 1, 5, 100);
    u.crt = step_value(u.crt, 0, 1, 0, 128);
    return u;
}

void ui_prefs_save(const UiPrefs& u) {
    const uint8_t theme = u.theme == Theme::Amber;
    Preferences p;
    if (!p.begin("ui", false)) return;
    if (p.getUChar("theme", 255) != theme) p.putUChar("theme", theme);
    if (p.getUChar("bright", 255) != u.brightness) p.putUChar("bright", u.brightness);
    if (p.getUChar("crt", 255) != u.crt) p.putUChar("crt", u.crt);
    const uint8_t lights = static_cast<uint8_t>(u.lights);
    if (p.getUChar("lights", 255) != lights) p.putUChar("lights", lights);
    const uint8_t lang = static_cast<uint8_t>(u.lang);
    if (p.getUChar("lang", 255) != lang) p.putUChar("lang", lang);
    p.end();
}
