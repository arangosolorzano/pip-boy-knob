#include "display.h"

#include <Arduino.h>
#include <esp_display_panel.hpp>
#include <esp_heap_caps.h>
#include <esp_timer.h>

#include "crt.h"
#include "pins.h"

using namespace esp_panel::drivers;

namespace {

constexpr int kWidth = 360;
constexpr int kHeight = 360;
constexpr int kBufRows = 40;
constexpr uint32_t kQspiHz = 80 * 1000 * 1000;
constexpr uint32_t kTickMs = 2;

const esp_panel_lcd_vendor_init_cmd_t kInitCmds[] = {
#include "st77916_init_cmds.inc"
};

LCD* g_lcd = nullptr;
BacklightPWM_LEDC* g_backlight = nullptr;
lv_display_t* g_disp = nullptr;
volatile uint8_t g_crt_strength = 0;
CrtNoise g_noise;  // this frame's noise; only the LVGL task uses it
uint16_t g_noise_color = 0;
volatile uint8_t g_brightness = 100;
volatile uint32_t g_frames = 0;
bool g_lit = false;  // the backlight turns on after the first frame (avoids showing uninitialised GRAM)

IRAM_ATTR bool on_draw_finish(void* user_data) {
    lv_display_flush_ready(static_cast<lv_display_t*>(user_data));
    return false;
}

void flush_cb(lv_display_t* disp, const lv_area_t* area, uint8_t* px_map) {
    if (lv_display_flush_is_last(disp)) g_frames = g_frames + 1;
    const int w = lv_area_get_width(area);
    const int h = lv_area_get_height(area);
    uint16_t* px = reinterpret_cast<uint16_t*>(px_map);
    static uint32_t rnd = esp_random() | 1;
    crt_noise(px, w, h, area->y1, g_noise, g_noise_color, rnd);
    crt_scanlines(px, w, h, area->y1, g_crt_strength);
    lv_draw_sw_rgb565_swap(px_map, (uint32_t)w * h);  // the panel expects big-endian RGB565
    if (!g_lcd->drawBitmap(area->x1, area->y1, w, h, px_map)) {
        lv_display_flush_ready(disp);
    }
}

// The noise is added on flush: everything is repainted during a burst, and once more to clean it up.
void noise_cb(lv_timer_t*) {
    static CrtNoiseClock clock(esp_random());
    const bool was = g_noise.active();
    g_noise = clock.update(millis(), g_crt_strength);
    if (was || g_noise.active()) lv_obj_invalidate(lv_screen_active());
}

void tick_cb(void*) { lv_tick_inc(kTickMs); }

void ui_task(void*) {
    for (;;) {
        uint32_t wait = lv_timer_handler();
        if (wait > 10) wait = 10;
        if (wait < 1) wait = 1;
        vTaskDelay(pdMS_TO_TICKS(wait));
    }
}

}  // namespace

// --- LVGL allocator (LV_STDLIB_CUSTOM): PSRAM, with internal SRAM as fallback ---
extern "C" {
void lv_mem_init(void) {}
void lv_mem_deinit(void) {}
lv_mem_pool_t lv_mem_add_pool(void*, size_t) { return nullptr; }
void lv_mem_remove_pool(lv_mem_pool_t) {}
void* lv_malloc_core(size_t size) {
    void* p = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return p ? p : heap_caps_malloc(size, MALLOC_CAP_8BIT);
}
void* lv_realloc_core(void* p, size_t new_size) {
    void* q = heap_caps_realloc(p, new_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    return q ? q : heap_caps_realloc(p, new_size, MALLOC_CAP_8BIT);
}
void lv_free_core(void* p) { heap_caps_free(p); }
void lv_mem_monitor_core(lv_mem_monitor_t* mon) {
    multi_heap_info_t info;
    heap_caps_get_info(&info, MALLOC_CAP_SPIRAM);
    mon->total_size = info.total_free_bytes + info.total_allocated_bytes;
    mon->free_size = info.total_free_bytes;
    mon->free_biggest_size = info.largest_free_block;
    mon->free_cnt = info.free_blocks;
    mon->max_used = info.total_allocated_bytes + info.total_free_bytes - info.minimum_free_bytes;
    mon->used_cnt = info.allocated_blocks;
    mon->used_pct = mon->total_size ? (uint8_t)(100 - (100ULL * mon->free_size) / mon->total_size) : 0;
    mon->frag_pct = 0;
}
lv_result_t lv_mem_test_core(void) { return LV_RESULT_OK; }
}

bool display_begin() {
    g_backlight = new BacklightPWM_LEDC(pins::LCD_BL, 1);
    if (!g_backlight->begin()) {
        Serial.println("[display] backlight begin FAILED");
        return false;
    }
    g_backlight->off();

    auto* bus = new BusQSPI(pins::LCD_CS, pins::LCD_SCK, pins::LCD_D0, pins::LCD_D1, pins::LCD_D2, pins::LCD_D3);
    bus->configQSPI_FreqHz(kQspiHz);

    g_lcd = new LCD_ST77916(bus, kWidth, kHeight, 16, pins::LCD_RST);
    g_lcd->configVendorCommands(kInitCmds, sizeof(kInitCmds) / sizeof(kInitCmds[0]));
    if (!g_lcd->begin() || !g_lcd->invertColor(true) || !g_lcd->displayOn()) {
        Serial.println("[display] LCD init FAILED");
        return false;
    }

    lv_init();
    g_disp = lv_display_create(kWidth, kHeight);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);

    const size_t buf_bytes = (size_t)kWidth * kBufRows * 2;
    void* buf1 = heap_caps_malloc(buf_bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    void* buf2 = heap_caps_malloc(buf_bytes, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    if (!buf1 || !buf2) {
        Serial.println("[display] DMA buffers FAILED");
        return false;
    }
    lv_display_set_buffers(g_disp, buf1, buf2, buf_bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(g_disp, flush_cb);
    g_lcd->attachDrawBitmapFinishCallback(on_draw_finish, g_disp);

    const esp_timer_create_args_t targs = {.callback = tick_cb, .arg = nullptr, .dispatch_method = ESP_TIMER_TASK,
                                           .name = "lv_tick", .skip_unhandled_events = true};
    esp_timer_handle_t timer;
    esp_timer_create(&targs, &timer);
    esp_timer_start_periodic(timer, kTickMs * 1000);
    return true;
}

void display_start_ui_task() {
    lv_timer_create(noise_cb, 40, nullptr);
    lv_refr_now(g_disp);  // first frame in the panel's GRAM before turning on the backlight
    g_lit = true;
    g_backlight->setBrightness(g_brightness);
    // Static stack: with little free memory at boot, a dynamic one could fail and leave the screen frozen.
    static StackType_t stack[8192];
    static StaticTask_t task;
    xTaskCreateStaticPinnedToCore(ui_task, "lvgl", sizeof(stack), nullptr, 2, stack, &task, 1);
}

void display_set_brightness(uint8_t pct) {
    g_brightness = pct > 100 ? 100 : pct;
    if (g_backlight && g_lit) g_backlight->setBrightness(g_brightness);
}

void display_set_crt(uint8_t strength) { g_crt_strength = strength; }

void display_set_noise_color(lv_color_t c) { g_noise_color = lv_color_to_u16(c); }

lv_display_t* display_get() { return g_disp; }

uint32_t display_frame_count() { return g_frames; }
