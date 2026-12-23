#include "alert_list.h"

#include <ctype.h>

namespace {

std::string one_line(std::string s) {
    for (char& c : s) {
        if (c == '\t' || c == '\n' || c == '\r') c = ' ';
    }
    return s;
}

}  // namespace

void AlertList::add(const AlertItem& item) {
    for (size_t i = 0; i < items_.size(); ++i) {
        if (items_[i].text != item.text) continue;
        items_.erase(items_.begin() + i);
        break;
    }
    items_.insert(items_.begin(), item);
    if (items_.size() > max_) items_.resize(max_);
}

void AlertList::toggle(int index) {
    if (index < 0 || index >= static_cast<int>(items_.size())) return;
    items_[index].done = !items_[index].done;
}

std::string AlertList::serialize() const {
    std::string out;
    for (const AlertItem& i : items_) {
        out += std::string(i.done ? "1" : "0") + "\t" + one_line(i.time) + "\t" + one_line(i.text) + "\n";
    }
    return out;
}

void AlertList::parse(const std::string& text) {
    items_.clear();
    size_t pos = 0;
    while (pos < text.size() && items_.size() < max_) {
        size_t end = text.find('\n', pos);
        if (end == std::string::npos) end = text.size();
        const std::string line = text.substr(pos, end - pos);
        pos = end + 1;
        const size_t a = line.find('\t');
        const size_t b = a == std::string::npos ? a : line.find('\t', a + 1);
        if (b == std::string::npos) continue;
        items_.push_back({line.substr(a + 1, b - a - 1), line.substr(b + 1), line[0] == '1'});
    }
}

bool is_reminder(const std::string& source) {
    std::string s = source;
    for (char& c : s) c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s.find("reminder") != std::string::npos || s.find("recordatorio") != std::string::npos;
}
