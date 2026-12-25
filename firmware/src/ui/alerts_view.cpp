#include "alerts_view.h"

#include <Arduino.h>
#include <Preferences.h>
#include <lvgl.h>

#include "alert_list.h"
#include "hal/haptics.h"
#include "net/wifi_manager.h"
#include "phone_text.h"
#include "shell.h"

namespace {

constexpr int kRowChars = 14;  // what fits next to the time

AlertList g_reminders(15), g_history(20);
int g_reminders_tab = 0, g_history_tab = 0;

void fill(int subtab, const AlertList& list, Txt empty, bool with_mark) {
    shell_clear_rows(TAB_ALERTS, subtab);
    lv_obj_t* content = shell_subtab_content(TAB_ALERTS, subtab);
    for (size_t i = 0; i < list.size(); ++i) {
        const AlertItem& a = list.at(i);
        const std::string mark = with_mark ? (a.done ? "[x] " : "[ ] ") : "";
        const std::string text = clean_text(a.text, kRowChars - static_cast<int>(mark.size()));
        shell_add_row(content, (mark + text).c_str(), a.time.c_str());
    }
    if (list.size() == 0) shell_add_row(content, tr(empty), "");
}

void refresh() {
    fill(g_reminders_tab, g_reminders, Txt::NoReminders, true);
    fill(g_history_tab, g_history, Txt::NoAlerts, false);
}

void save() {
    Preferences p;
    if (!p.begin("alerts", false)) return;
    p.putString("rem", g_reminders.serialize().c_str());
    p.end();
}

void show(const AlertItem& a) { shell_toast(a.time.c_str(), a.text.c_str(), 6000); }

void on_reminder_tap(int index) {
    if (index >= static_cast<int>(g_reminders.size())) return;
    haptics_tick();
    g_reminders.toggle(index);
    save();
    // Only the mark changes: rebuilding the list here would delete the row being tapped.
    const AlertItem& a = g_reminders.at(index);
    lv_obj_t* row = lv_obj_get_child(shell_subtab_content(TAB_ALERTS, g_reminders_tab), index);
    lv_label_set_text(lv_obj_get_child(row, 0), ((a.done ? "[x] " : "[ ] ") + clean_text(a.text, kRowChars - 4)).c_str());
    show(a);
}

void on_history_tap(int index) {
    if (index < static_cast<int>(g_history.size())) show(g_history.at(index));
}

void on_timer(lv_timer_t*) {
    static Lang lang = language();
    if (lang == language()) return;
    lang = language();
    refresh();
}

}  // namespace

void alerts_view_begin() {
    Preferences p;
    if (p.begin("alerts", true)) {
        g_reminders.parse(p.getString("rem", "").c_str());
        p.end();
    }
    g_reminders_tab = shell_add_subtab(TAB_ALERTS, Txt::Reminders);
    g_history_tab = shell_add_subtab(TAB_ALERTS, Txt::History);
    shell_set_row_tap_cb(TAB_ALERTS, g_reminders_tab, on_reminder_tap);
    shell_set_row_tap_cb(TAB_ALERTS, g_history_tab, on_history_tap);
    refresh();
    lv_timer_create(on_timer, 500, nullptr);
}

void alerts_view_add(const PhoneAlert& alert) {
    if (alert.call) return;
    const AlertItem item = {clock_text(), alert.text, false};
    const std::string reminder = reminder_text(alert.app, alert.title, alert.text);
    if (!reminder.empty()) {
        g_reminders.add({item.time, reminder, false});
        save();
    }
    g_history.add(item);
    refresh();
}
