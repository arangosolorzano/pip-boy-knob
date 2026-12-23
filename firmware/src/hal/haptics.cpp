#include "haptics.h"

#include <Adafruit_DRV2605.h>
#include <Arduino.h>

namespace {

constexpr uint8_t kEffectSharpTick1 = 24;
constexpr uint8_t kEffectBuzz1 = 47;

Adafruit_DRV2605 g_drv;
bool g_ok = false;
uint8_t g_loaded = 0;  // effect loaded in the sequence

void play(uint8_t effect) {
    if (!g_ok) return;
    if (effect != g_loaded) {
        g_drv.setWaveform(0, effect);
        g_loaded = effect;
    }
    g_drv.go();
}

}  // namespace

bool haptics_begin(TwoWire& wire) {
    if (!g_drv.begin(&wire)) {
        Serial.println("[haptics] DRV2605 not found");
        return false;
    }
    g_drv.useERM();
    g_drv.selectLibrary(1);  // library A: effects for ERM motors
    g_drv.setMode(DRV2605_MODE_INTTRIG);
    // The sequence is loaded once: each click only writes GO (one short I2C transaction).
    g_drv.setWaveform(0, kEffectSharpTick1);
    g_loaded = kEffectSharpTick1;
    g_drv.setWaveform(1, 0);  // end of the sequence
    g_ok = true;
    return true;
}

void haptics_tick() { play(kEffectSharpTick1); }
void haptics_alert() { play(kEffectBuzz1); }
