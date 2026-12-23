#pragma once
#include <string>
#include <vector>

struct AlertItem {
    std::string time, text;
    bool done = false;
};

// Phone alerts, newest first. A repeated text moves up instead of being duplicated.
class AlertList {
public:
    explicit AlertList(size_t max) : max_(max) {}
    void add(const AlertItem& item);
    void toggle(int index);
    size_t size() const { return items_.size(); }
    const AlertItem& at(size_t i) const { return items_[i]; }
    std::string serialize() const;  // one line per alert: done, time and text separated by tabs
    void parse(const std::string& text);

private:
    size_t max_;
    std::vector<AlertItem> items_;
};

// Whether the alert comes from a reminders app, by its name in English or Spanish.
bool is_reminder(const std::string& source);
