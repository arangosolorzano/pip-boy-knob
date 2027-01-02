#include "update_client.h"

#include <Arduino.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_ota_ops.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>

#include <atomic>
#include <mutex>

#include "ai_talk.h"
#include "fw_update.h"
#include "radio_player.h"
#include "tls_memory.h"
#include "update_key.h"
#include "wifi_manager.h"

#ifndef KNOB_UPDATE_URL
#define KNOB_UPDATE_URL "https://github.com/arangosolorzano/pip-boy-knob/releases/latest/download/"
#endif

// The Arduino core would accept the new firmware before it has done anything: update_keep_this() decides.
extern "C" bool verifyRollbackLater() { return true; }

namespace {

constexpr uint32_t kStack = 12 * 1024, kWriterStack = 6 * 1024;
constexpr size_t kCard = 2048;   // longest knob.txt
constexpr size_t kBlock = 4096;  // a flash sector
enum Job : uint32_t { JOB_CHECK = 1, JOB_INSTALL = 2 };

TaskHandle_t g_task = nullptr;
std::atomic<UpdatePhase> g_phase{UpdatePhase::Idle};
std::atomic<int> g_percent{0};
std::mutex g_mutex;  // protects g_update
FwUpdate g_update;

// Downloads to memory, following redirections. Returns the HTTP status, or 0 if it broke; got is what arrived.
int download(const char* url, uint8_t* to, size_t room, size_t& got, bool progress) {
    got = 0;
    esp_http_client_config_t cfg = {};
    cfg.url = url;
    cfg.timeout_ms = 15000;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    cfg.user_agent = "PipBoyKnob";
    cfg.buffer_size = cfg.buffer_size_tx = 4096;  // the address of the second server is very long
    const esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return 0;
    int status = 0;
    for (int hop = 0; hop < 5; ++hop) {
        status = 0;
        if (esp_http_client_open(c, 0) != ESP_OK || esp_http_client_fetch_headers(c) < 0) break;
        status = esp_http_client_get_status_code(c);
        if (status < 300 || status >= 400) break;
        if (esp_http_client_set_redirection(c) != ESP_OK) break;
        esp_http_client_close(c);
    }
    while (status == 200 && got < room) {
        const int n = esp_http_client_read(c, reinterpret_cast<char*>(to) + got, std::min(room - got, kBlock));
        if (n < 0) status = 0;
        if (n <= 0) break;
        got += n;
        if (progress) g_percent = got * 100 / room;
    }
    esp_http_client_close(c);
    esp_http_client_cleanup(c);
    return status;
}

bool signature_ok(const FwUpdate& u) {
    const std::string text = u.signed_text();
    uint8_t hash[32];
    mbedtls_sha256(reinterpret_cast<const uint8_t*>(text.data()), text.size(), hash, 0);
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    const bool ok =
        mbedtls_pk_parse_public_key(&key, reinterpret_cast<const uint8_t*>(kUpdateKey), sizeof(kUpdateKey)) == 0 &&
        mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, hash, sizeof(hash),
                          reinterpret_cast<const uint8_t*>(u.signature.data()), u.signature.size()) == 0;
    mbedtls_pk_free(&key);
    return ok;
}

UpdatePhase check() {
    if (!wifi_connected()) return UpdatePhase::Failed;
    std::string card(kCard, '\0');
    size_t got = 0;
    const int status = download(KNOB_UPDATE_URL "knob.txt", reinterpret_cast<uint8_t*>(&card[0]), card.size(), got, false);
    card.resize(got);
    Serial.printf("[update] check http=%d bytes=%u\n", status, (unsigned)got);
    if (status == 404) return UpdatePhase::Latest;  // nothing published yet
    FwUpdate u;
    if (status != 200 || !parse_update(card, u)) return UpdatePhase::Failed;
    if (!signature_ok(u)) {
        Serial.println("[update] signature REFUSED");
        return UpdatePhase::Failed;
    }
    if (!newer_version(u.version, kFirmwareVersion)) return UpdatePhase::Latest;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_update = u;
    return UpdatePhase::Available;
}

struct Writing {
    const uint8_t* data;
    size_t size;
    TaskHandle_t caller;
    bool ok;
};

// Flash cannot be written from a stack in PSRAM: this task is short-lived and has its own in internal memory.
void writer_task(void* arg) {
    Writing& w = *static_cast<Writing*>(arg);
    const esp_partition_t* slot = esp_ota_get_next_update_partition(nullptr);
    esp_ota_handle_t ota = 0;
    bool ok = slot && esp_ota_begin(slot, OTA_WITH_SEQUENTIAL_WRITES, &ota) == ESP_OK;
    for (size_t at = 0; ok && at < w.size; at += kBlock) {
        ok = esp_ota_write(ota, w.data + at, std::min(kBlock, w.size - at)) == ESP_OK;
        g_percent = (at + kBlock) * 100 / (w.size + kBlock);
        vTaskDelay(1);  // the screen and Bluetooth stop while the flash is busy
    }
    if (ota) ok = (ok ? esp_ota_end(ota) : esp_ota_abort(ota)) == ESP_OK && ok;
    ok = ok && esp_ota_set_boot_partition(slot) == ESP_OK;
    Serial.printf("[update] written %s, stack left=%u\n", ok ? "OK" : "FAILED", (unsigned)uxTaskGetStackHighWaterMark(nullptr));
    w.ok = ok;
    xTaskNotifyGive(w.caller);
    vTaskDelete(nullptr);
}

bool install(const FwUpdate& u) {
    radio_stop();
    ai_talk_stop();
    g_percent = 0;
    g_phase = UpdatePhase::Downloading;
    auto* data = static_cast<uint8_t*>(heap_caps_malloc(u.size, MALLOC_CAP_SPIRAM));
    if (!data) return false;
    size_t got = 0;
    const int status = download(KNOB_UPDATE_URL "knob.bin", data, u.size, got, true);
    uint8_t hash[32] = {};
    bool ok = status == 200 && got == u.size;
    if (ok) mbedtls_sha256(data, u.size, hash, 0);
    ok = ok && memcmp(hash, u.sha256.data(), sizeof(hash)) == 0;
    Serial.printf("[update] download http=%d bytes=%u checked=%d\n", status, (unsigned)got, ok);
    if (ok) {
        g_percent = 0;
        g_phase = UpdatePhase::Installing;
        ulTaskNotifyTake(pdTRUE, 0);  // a tap that arrived meanwhile is not the writer's answer
        Writing w = {data, u.size, xTaskGetCurrentTaskHandle(), false};
        ok = xTaskCreatePinnedToCore(writer_task, "writer", kWriterStack, &w, 2, nullptr, 0) == pdPASS;
        if (ok) {
            ulTaskNotifyTakeIndexed(0, pdTRUE, portMAX_DELAY);
            ok = w.ok;
        }
    }
    heap_caps_free(data);
    return ok;
}

std::atomic<uint32_t> g_job{0};

void update_task(void*) {
    tls_memory_in_psram();
    for (;;) {
        const uint32_t job = g_job.exchange(0);
        if (!job) {
            vTaskDelay(pdMS_TO_TICKS(200));
            continue;
        }
        if (job == JOB_CHECK) {
            g_phase = UpdatePhase::Checking;
            g_phase = check();
        } else if (g_phase == UpdatePhase::Available) {
            std::unique_lock<std::mutex> lock(g_mutex);
            const FwUpdate u = g_update;
            lock.unlock();
            const bool ok = install(u);
            g_phase = ok ? UpdatePhase::Restarting : UpdatePhase::Failed;
            if (ok) {
                delay(2500);  // the phone and the screen hear about it
                ESP.restart();
            }
        }
    }
}

bool busy() {
    const UpdatePhase p = g_phase;
    return p == UpdatePhase::Checking || p == UpdatePhase::Downloading || p == UpdatePhase::Installing || p == UpdatePhase::Restarting;
}

}  // namespace

void update_begin() {
    if (xTaskCreatePinnedToCoreWithCaps(update_task, "update", kStack, nullptr, 1, &g_task, 0, MALLOC_CAP_SPIRAM) != pdPASS)
        Serial.println("[update] task FAILED");
}
void update_check() {
    if (!busy()) g_job = JOB_CHECK;
}
void update_install() {
    if (!busy()) g_job = JOB_INSTALL;
}
UpdatePhase update_phase() { return g_phase; }
int update_percent() { return g_percent; }
std::string update_version() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_update.version;
}

void update_keep_this() {
    esp_ota_img_states_t state;
    if (esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) != ESP_OK || state != ESP_OTA_IMG_PENDING_VERIFY) return;
    Serial.printf("[update] this firmware stays: %s\n", esp_ota_mark_app_valid_cancel_rollback() == ESP_OK ? "OK" : "FAILED");
}
