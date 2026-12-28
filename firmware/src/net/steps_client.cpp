#include "steps_client.h"

#include <Arduino.h>
#include <Preferences.h>
#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>

#include <atomic>
#include <mutex>

#include "ai_talk.h"
#include "health_log.h"
#include "tls_memory.h"
#include "wifi_manager.h"

namespace {

constexpr uint32_t kRefreshMs = 15 * 60 * 1000;
constexpr uint32_t kRetryMs = 2 * 60 * 1000;
constexpr int kDays = 14;  // both weeks of the chart
constexpr int kAnswer = 16 * 1024;
constexpr uint32_t kStack = 12 * 1024;

std::mutex g_mutex;  // protects the three below
StepsAccount g_account;
std::vector<DaySteps> g_days;
bool g_new = false;
std::atomic<bool> g_ask{false}, g_changed{false};
std::atomic<StepsState> g_state{StepsState::NoAccount};

// Returns the HTTP status, or 0 without an answer. answer has room for kAnswer bytes.
int post(const char* url, const char* type, const std::string& bearer, const std::string& body, char* answer, int& len) {
    len = 0;
    esp_http_client_config_t cfg = {};
    cfg.url = url;
    cfg.method = HTTP_METHOD_POST;
    cfg.timeout_ms = 10000;
    cfg.crt_bundle_attach = esp_crt_bundle_attach;
    cfg.buffer_size = cfg.buffer_size_tx = 4096;  // the headers must fit; this size goes to PSRAM
    const esp_http_client_handle_t c = esp_http_client_init(&cfg);
    if (!c) return 0;
    esp_http_client_set_header(c, "Content-Type", type);
    if (!bearer.empty()) esp_http_client_set_header(c, "Authorization", ("Bearer " + bearer).c_str());
    int status = 0;
    if (esp_http_client_open(c, body.size()) == ESP_OK &&
        esp_http_client_write(c, body.data(), body.size()) == static_cast<int>(body.size()) &&
        esp_http_client_fetch_headers(c) >= 0) {
        len = esp_http_client_read_response(c, answer, kAnswer);
        if (len >= 0) status = esp_http_client_get_status_code(c);
        else len = 0;
    }
    esp_http_client_close(c);
    esp_http_client_cleanup(c);
    return status;
}

bool refused(int status) { return status == 400 || status == 401 || status == 403; }

// Only the status and the number of days go to the log.
bool fetch(const StepsAccount& account, StepsToken& token, uint32_t& token_ms, int today, char* answer) {
    int len = 0;
    if (token.access.empty() || millis() - token_ms > (token.seconds - 120) * 1000u) {
        const int status = post(kStepsTokenUrl, "application/x-www-form-urlencoded", "", steps_token_form(account), answer, len);
        const bool ok = status == 200 && steps_token(answer, len, token);
        if (!ok) {
            token = {};
            if (refused(status)) g_state = StepsState::Refused;
            Serial.printf("[steps] sign-in FAILED http=%d\n", status);
            return false;
        }
        token_ms = millis();
    }
    const int status = post(kStepsUrl, "application/json", token.access, steps_request(today, kDays), answer, len);
    std::vector<DaySteps> days;
    if (status == 200) days = steps_parse(answer, len);
    else token = {};
    Serial.printf("[steps] http=%d days=%u\n", status, (unsigned)days.size());
    if (refused(status)) g_state = StepsState::Refused;
    if (status != 200) return false;
    g_state = StepsState::Ready;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_days.swap(days);
    g_new = true;
    return true;
}

void steps_task(void*) {
    char* const answer = static_cast<char*>(heap_caps_malloc(kAnswer, MALLOC_CAP_SPIRAM));
    if (!answer) {
        Serial.println("[steps] memory FAILED");
        vTaskDeleteWithCaps(nullptr);
    }
    tls_memory_in_psram();
    StepsToken token;
    uint32_t token_ms = 0, last = 0, wait = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        std::unique_lock<std::mutex> lock(g_mutex);
        const StepsAccount account = g_account;
        lock.unlock();
        struct tm now;
        // A conversation with the AI needs the radio and the memory.
        if (!account.valid() || !wifi_connected() || !local_now(now) || ai_talk_state() != AiState::Off) continue;
        if (!g_ask.exchange(false) && millis() - last < wait) continue;
        if (g_changed.exchange(false)) token = {};
        const int today = day_number(now.tm_year + 1900, now.tm_mon + 1, now.tm_mday);
        wait = fetch(account, token, token_ms, today, answer) ? kRefreshMs : kRetryMs;
        last = millis();
    }
}

}  // namespace

void steps_client_begin() {
    Preferences p;
    if (p.begin("steps", true)) {
        g_account = {p.getString("id", "").c_str(), p.getString("secret", "").c_str(), p.getString("token", "").c_str()};
        p.end();
    }
    if (g_account.valid()) g_state = StepsState::Ready;
    // Its stack goes to PSRAM: this task never writes to flash.
    if (xTaskCreatePinnedToCoreWithCaps(steps_task, "steps", kStack, nullptr, 1, nullptr, 0, MALLOC_CAP_SPIRAM) != pdPASS)
        Serial.println("[steps] task FAILED");
}

bool steps_client_set_account(const StepsAccount& a) {
    if (!a.valid()) return false;
    Preferences p;
    if (!p.begin("steps", false)) return false;
    const bool ok = p.putString("id", a.client_id.c_str()) == a.client_id.size() &&
                    p.putString("secret", a.client_secret.c_str()) == a.client_secret.size() &&
                    p.putString("token", a.refresh_token.c_str()) == a.refresh_token.size();
    p.end();
    std::lock_guard<std::mutex> lock(g_mutex);
    g_account = a;
    g_state = StepsState::Ready;
    g_changed = g_ask = true;
    return ok;
}

void steps_client_refresh() { g_ask = true; }
StepsState steps_client_state() { return g_state; }

bool steps_client_take(std::vector<DaySteps>& days) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (!g_new) return false;
    g_new = false;
    days.swap(g_days);
    g_days.clear();
    return true;
}
