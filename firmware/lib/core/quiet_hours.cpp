#include "quiet_hours.h"

#include <stdio.h>

bool parse_quiet(const std::string& text, QuietHours& out) {
    int on, from, to, end = 0;
    if (sscanf(text.c_str(), "%d,%d,%d%n", &on, &from, &to, &end) != 3 || end != static_cast<int>(text.size())) return false;
    if (on < 0 || on > 1 || from < 0 || from > 1439 || to < 0 || to > 1439) return false;
    out = {on == 1, from, to};
    return true;
}

std::string quiet_text(const QuietHours& q) {
    return std::to_string(q.on) + "," + std::to_string(q.from) + "," + std::to_string(q.to);
}
