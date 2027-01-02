#include "health_log.h"

#include <stdio.h>

namespace {

int max_value(HealthItem item) { return item == HEALTH_STEPS ? 999999 : 99; }

}  // namespace

// Conversion between civil date and days (Howard Hinnant's algorithm).
void civil_date(int day, int& y, int& m, int& d) {
    const int z = day + 719468;
    const int era = (z >= 0 ? z : z - 146096) / 146097;
    const int doe = z - era * 146097;
    const int yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    const int doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp < 10 ? mp + 3 : mp - 9;
    y = yoe + era * 400 + (m <= 2);
}

int day_number(int year, int month, int day) {
    const int y = month <= 2 ? year - 1 : year;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const int yoe = y - era * 400;
    const int doy = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    return era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
}

int weekday(int day) { return ((day + 4) % 7 + 7) % 7; }

int HealthLog::get(int day, HealthItem item) const {
    const auto it = days_.find(day);
    return it == days_.end() ? 0 : it->second.v[item];
}

void HealthLog::set(int day, HealthItem item, int value) {
    const int max = max_value(item);
    days_[day].v[item] = value < 0 ? 0 : (value > max ? max : value);
    while (days_.size() > static_cast<size_t>(kMaxDays)) days_.erase(days_.begin());
}

int HealthLog::add(int day, HealthItem item, int delta) {
    set(day, item, get(day, item) + delta);
    return get(day, item);
}

int HealthLog::week_total(int last_day, HealthItem item) const {
    int total = 0;
    for (int i = 0; i < 7; ++i) total += get(last_day - i, item);
    return total;
}

std::string HealthLog::week_text(int last_day) const {
    std::string out;
    for (int day = last_day - 6; day <= last_day; ++day) {
        if (!out.empty()) out += ';';
        out += std::to_string(day);
        for (int i = 0; i < HEALTH_ITEMS; ++i) out += ',' + std::to_string(get(day, static_cast<HealthItem>(i)));
    }
    return out;
}

std::string HealthLog::serialize() const {
    std::string out;
    for (const auto& e : days_) {
        int y, m, d;
        civil_date(e.first, y, m, d);
        char line[80];
        snprintf(line, sizeof(line), "%04d-%02d-%02d,%d,%d,%d,%d\n", y, m, d, e.second.v[0], e.second.v[1],
                 e.second.v[2], e.second.v[3]);
        out += line;
    }
    return out;
}

void HealthLog::parse(const std::string& text) {
    days_.clear();
    size_t pos = 0;
    while (pos < text.size()) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        int y, m, d, v[HEALTH_ITEMS];
        if (sscanf(line.c_str(), "%d-%d-%d,%d,%d,%d,%d", &y, &m, &d, &v[0], &v[1], &v[2], &v[3]) != 7) continue;
        if (y < 2000 || y > 2100 || m < 1 || m > 12 || d < 1 || d > 31) continue;
        for (int i = 0; i < HEALTH_ITEMS; ++i) set(day_number(y, m, d), static_cast<HealthItem>(i), v[i]);
    }
}
