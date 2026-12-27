#include "factory_reset.h"

#include <Arduino.h>
#include <Preferences.h>
#include <nvs_flash.h>

void factory_reset_request() {
    Preferences p;
    const bool ok = p.begin("reset", false) && p.putBool("pending", true);
    p.end();
    Serial.printf("[reset] requested %s\n", ok ? "OK" : "FAILED");
    delay(100);
    ESP.restart();
}

void factory_reset_run() {
    Preferences p;
    if (!p.begin("reset", true)) return;  // never requested
    const bool pending = p.getBool("pending", false);
    p.end();
    if (!pending) return;
    String health;
    if (p.begin("health", true)) {
        health = p.getString("log", "");
        p.end();
    }
    // The whole partition, not key by key: a deleted key leaves its contents, such as passwords, in the flash.
    nvs_flash_deinit();
    const bool erased = nvs_flash_erase() == ESP_OK && nvs_flash_init() == ESP_OK;
    bool kept = health.isEmpty();
    if (!kept && p.begin("health", false)) {
        kept = p.putString("log", health) == health.length();
        p.end();
    }
    Serial.printf("[reset] erased=%s health=%s\n", erased ? "OK" : "FAILED", kept ? "OK" : "LOST");
}
