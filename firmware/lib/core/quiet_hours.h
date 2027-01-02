#pragma once
#include <string>

// Hours without notices on screen. They still go to the history, and calls always show.
struct QuietHours {
    bool on = false;
    int from = 22 * 60, to = 7 * 60;  // minutes of the day; the same one twice means all day
};

constexpr bool quiet_now(const QuietHours& q, int minute) {  // minute: -1 if the time is not known
    if (!q.on || minute < 0) return false;
    return q.from < q.to ? minute >= q.from && minute < q.to : minute >= q.from || minute < q.to;
}

bool parse_quiet(const std::string& text, QuietHours& out);  // "on,from,to"; false, without touching out, if it is wrong
std::string quiet_text(const QuietHours& q);
