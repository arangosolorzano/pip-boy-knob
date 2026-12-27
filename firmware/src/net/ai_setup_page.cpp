#include "ai_setup_page.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_http_server.h>
#include <esp_random.h>

#include <memory>
#include <mutex>

#include "ai_setup.h"
#include "i18n.h"

namespace {

constexpr size_t kMaxForm = 1024;

httpd_handle_t g_server = nullptr;
std::mutex g_mutex;  // protects the two below
std::unique_ptr<SetupCode> g_code;
std::string g_key;

std::string page(const std::string& message, bool form, const std::string& code) {
    const auto t = [](Txt id) { return std::string(tr(id)); };
    std::string s =
        "<!doctype html><html lang=" + std::string(language() == Lang::Es ? "es" : "en") +
        "><meta charset=utf-8><meta name=viewport content='width=device-width'><title>Pip-Boy Knob</title><style>"
        "body{background:#061006;color:#4dff6a;font:18px/1.5 monospace;max-width:28em;margin:2em auto;padding:0 1em}"
        "input,button{font:inherit;color:inherit;background:#0c200f;border:2px solid;padding:.6em;width:100%;"
        "box-sizing:border-box;margin:.2em 0 1em}button{background:#4dff6a;color:#061006}a{color:#ffb642}b{color:#ffb642}"
        "</style><h1>PIP-BOY KNOB</h1>";
    if (!message.empty()) s += "<p><b>" + message + "</b>";
    if (!form) return s;
    return s + "<p>" + t(Txt::WebIntro) + "<p><a href='https://aistudio.google.com/apikey' target=_blank rel=noreferrer>" +
           t(Txt::WebWhere) + "</a><p>" + t(Txt::WebPrivacy) +
           "<form method=post action=/ autocomplete=off><label>" + t(Txt::WebCode) +
           "<input name=code inputmode=numeric maxlength=6 required value='" + code + "'></label><label>" + t(Txt::WebKey) +
           " (Gemini)<input name=key type=password maxlength=300 required></label><button>" + t(Txt::WebSave) + "</button></form>";
}

esp_err_t answer(httpd_req_t* r, const std::string& html) {
    httpd_resp_set_type(r, "text/html; charset=utf-8");
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    httpd_resp_set_hdr(r, "Referrer-Policy", "no-referrer");
    return httpd_resp_send(r, html.data(), html.size());
}

// The address in the QR brings the code; anything that is not six digits is ignored, so it cannot carry HTML.
esp_err_t on_get(httpd_req_t* r) {
    char query[32] = "", code[8] = "";
    if (httpd_req_get_url_query_str(r, query, sizeof(query)) == ESP_OK) httpd_query_key_value(query, "c", code, sizeof(code));
    if (strlen(code) != 6 || strspn(code, "0123456789") != 6) code[0] = 0;
    return answer(r, page("", true, code));
}

esp_err_t on_post(httpd_req_t* r) {
    if (r->content_len == 0 || r->content_len > kMaxForm) return httpd_resp_send_err(r, HTTPD_400_BAD_REQUEST, nullptr);
    std::string body(r->content_len, '\0');
    for (size_t at = 0; at < body.size();) {
        const int got = httpd_req_recv(r, &body[at], body.size() - at);
        if (got <= 0) return ESP_FAIL;
        at += got;
    }
    const std::string key = clean_ai_key(form_field(body, "key"));
    const std::string code = form_field(body, "code");
    std::fill(body.begin(), body.end(), '\0');
    std::unique_lock<std::mutex> lock(g_mutex);
    const bool right = g_code && g_code->check(code);
    const bool locked = g_code && g_code->locked();
    if (right && !key.empty()) g_key = key;
    lock.unlock();
    if (!right) return answer(r, page(tr(locked ? Txt::WebLocked : Txt::WebBadCode), !locked, ""));
    if (key.empty()) return answer(r, page(tr(Txt::WebBadKey), true, code));
    return answer(r, page(tr(Txt::WebDone), false, ""));
}

}  // namespace

bool ai_setup_page_start() {
    ai_setup_page_stop();
    {
        std::lock_guard<std::mutex> lock(g_mutex);
        g_code.reset(new SetupCode(esp_random()));
        g_key.clear();
    }
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.task_caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;  // nothing here writes to flash
    cfg.stack_size = 8192;
    cfg.core_id = 0;
    cfg.max_open_sockets = 3;
    cfg.max_req_hdr_len = 2048;  // phones send long ones
    cfg.lru_purge_enable = true;
    if (httpd_start(&g_server, &cfg) != ESP_OK) {
        g_server = nullptr;
        Serial.println("[ai] setup page FAILED");
        return false;
    }
    httpd_uri_t get = {}, post = {};
    get.uri = post.uri = "/";
    get.method = HTTP_GET;
    get.handler = on_get;
    post.method = HTTP_POST;
    post.handler = on_post;
    httpd_register_uri_handler(g_server, &get);
    httpd_register_uri_handler(g_server, &post);
    return true;
}

void ai_setup_page_stop() {
    if (!g_server) return;
    httpd_stop(g_server);
    g_server = nullptr;
    std::lock_guard<std::mutex> lock(g_mutex);
    g_code.reset();
}

std::string ai_setup_page_url() { return std::string("http://") + WiFi.localIP().toString().c_str(); }
std::string ai_setup_page_code() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_code ? g_code->text() : "";
}
bool ai_setup_page_locked() {
    std::lock_guard<std::mutex> lock(g_mutex);
    return g_code && g_code->locked();
}
bool ai_setup_page_take(std::string& key) {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_key.empty()) return false;
    key.swap(g_key);
    g_key.clear();
    return true;
}
