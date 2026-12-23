#include "usb_pc.h"

#include <Arduino.h>

#if PIPBOY_PC_MODE
#include <USB.h>
#include <USBHIDConsumerControl.h>
#include <tusb.h>

#include <algorithm>
#include <atomic>

namespace {

USBHIDConsumerControl g_hid;
std::atomic<bool> g_active{false};
std::atomic<PcKey> g_key{PcKey::None};
std::atomic<int> g_volume{0};

void press(uint16_t usage) {
    g_hid.press(usage);
    g_hid.release();
}

void pc_task(void*) {
    constexpr uint16_t usages[] = {0, CONSUMER_CONTROL_MUTE, CONSUMER_CONTROL_SCAN_PREVIOUS,
                                   CONSUMER_CONTROL_PLAY_PAUSE, CONSUMER_CONTROL_SCAN_NEXT};
    for (;;) {
        const PcKey key = g_key.exchange(PcKey::None);
        const int volume = std::max(-50, std::min(50, g_volume.exchange(0)));
        if (tud_mounted()) {
            if (key != PcKey::None) press(usages[static_cast<int>(key)]);
            for (int i = 0; i < abs(volume); ++i) {
                press(volume > 0 ? CONSUMER_CONTROL_VOLUME_INCREMENT : CONSUMER_CONTROL_VOLUME_DECREMENT);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

}  // namespace

bool usb_pc_begin() {
    if (g_active) return true;
    Serial.println("[usb] switching to PC mode: serial port closes");
    Serial.flush();
    USB.productName("Pip-Boy Knob");
    USB.manufacturerName("Pip-Boy");
    g_hid.begin();
    if (!USB.begin()) return false;
    g_active = xTaskCreatePinnedToCore(pc_task, "usb_pc", 3072, nullptr, 2, nullptr, 0) == pdPASS;
    return g_active;
}

bool usb_pc_active() { return g_active; }
bool usb_pc_ready() { return g_active && tud_mounted(); }
void usb_pc_key(PcKey key) { g_key = key; }
void usb_pc_volume(int steps) { g_volume += steps; }
#else

bool usb_pc_begin() { return false; }
bool usb_pc_active() { return false; }
bool usb_pc_ready() { return false; }
void usb_pc_key(PcKey) {}
void usb_pc_volume(int) {}

#endif

void usb_pc_exit() { ESP.restart(); }
bool usb_pc_just_exited() { return esp_reset_reason() == ESP_RST_SW; }
