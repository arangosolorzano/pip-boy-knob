#include "alerts_view.h"

#include <lvgl.h>

#include "alert_list.h"
#include "net/wifi_manager.h"
#include "phone_text.h"
#include "shell.h"

namespace {

constexpr int kRowChars = 14;  // what fits next to the time

AlertList g_history(20);
int g_history_tab = 0;

void refresh() {
    shell_clear_rows(TAB_ALERTS, g_history_tab);
    lv_obj_t* content = shell_subtab_content(TAB_ALERTS, g_history_tab);
    for (size_t i = 0; i < g_history.size(); ++i) {
        const AlertItem& a = g_history.at(i);
        shell_add_row(content, clean_text(a.text, kRowChars).c_str(), a.time.c_str());
    }
    if (g_history.size() == 0) shell_add_row(content, tr(Txt::NoAlerts), "");
}

void on_history_tap(int index) {
    if (index >= static_cast<int>(g_history.size())) return;
    const AlertItem& a = g_history.at(index);
    shell_toast(a.time.c_str(), a.text.c_str(), 6000);
}

void on_timer(lv_timer_t*) {
    static Lang lang = language();
    if (lang == language()) return;
    lang = language();
    refresh();
}

}  // namespace

void alerts_view_begin() {
    g_history_tab = shell_add_subtab(TAB_ALERTS, Txt::History);
    shell_set_row_tap_cb(TAB_ALERTS, g_history_tab, on_history_tap);
    refresh();
    lv_timer_create(on_timer, 500, nullptr);
}

void alerts_view_add(const PhoneAlert& alert) {
    if (alert.call) return;
    g_history.add({clock_text(), alert.text});
    refresh();
}
