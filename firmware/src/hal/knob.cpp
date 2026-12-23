#include "knob.h"

#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_timer.h>
#include <lvgl.h>

#include <atomic>

#include "encoder_accum.h"
#include "haptics.h"
#include "pins.h"
#include "switch_knob.h"

namespace {

// The knob is two switches with mechanical bounce (see switch_knob.h): the PCNT is no use, so the
// pins are sampled in software as the factory firmware does (every 3 ms there).
constexpr uint64_t kSamplePeriodUs = 1000;
constexpr uint32_t kReadPeriodMs = 15;

esp_timer_handle_t g_timer = nullptr;
SwitchKnobDecoder g_decoder;      // only touched by the timer callback
std::atomic<int> g_pulses{0};     // accumulated pulses (+ clockwise, − counterclockwise)
EncoderAccum g_accum(1);          // pulses → clicks; only touched by the LVGL task
void (*g_step_cb)(int) = nullptr;
int g_total = 0;

void sample_cb(void*) {
    const bool a_high = gpio_get_level(static_cast<gpio_num_t>(pins::ENC_A)) != 0;
    const bool b_high = gpio_get_level(static_cast<gpio_num_t>(pins::ENC_B)) != 0;
    const int step = g_decoder.sample(a_high, b_high);
    if (step != 0) g_pulses.fetch_add(step, std::memory_order_relaxed);
}

void read_cb(lv_timer_t*) {
    const int pulses = g_pulses.load(std::memory_order_relaxed);
    const int steps = g_accum.feed(pulses);
    if (steps == 0) return;
    g_total += steps;
    haptics_tick();  // one tick per reading, even if a fast turn brings several steps
    Serial.printf("[knob] pulses=%d steps=%+d total=%d\n", pulses, steps, g_total);
    if (g_step_cb) g_step_cb(steps);
}

}  // namespace

bool knob_begin(int counts_per_detent) {
    g_accum = EncoderAccum(counts_per_detent);

    gpio_config_t io_cfg = {};
    io_cfg.pin_bit_mask = (1ULL << pins::ENC_A) | (1ULL << pins::ENC_B);
    io_cfg.mode = GPIO_MODE_INPUT;
    io_cfg.pull_up_en = GPIO_PULLUP_ENABLE;
    io_cfg.intr_type = GPIO_INTR_DISABLE;
    if (gpio_config(&io_cfg) != ESP_OK) {
        Serial.println("[knob] gpio_config FAILED");
        return false;
    }

    esp_timer_create_args_t timer_args = {};
    timer_args.callback = sample_cb;
    timer_args.dispatch_method = ESP_TIMER_TASK;
    timer_args.name = "knob";
    if (esp_timer_create(&timer_args, &g_timer) != ESP_OK ||
        esp_timer_start_periodic(g_timer, kSamplePeriodUs) != ESP_OK) {
        Serial.println("[knob] timer FAILED");
        return false;
    }

    lv_timer_create(read_cb, kReadPeriodMs, nullptr);
    return true;
}

void knob_set_step_cb(void (*cb)(int)) { g_step_cb = cb; }
