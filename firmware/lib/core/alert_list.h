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

// What to write in REMINDERS for a phone alert, or "" if it is not a reminder. `text` is "title: body".
// Recognised by a name with "reminder" or "recordatorio", or by the shape of a Samsung reminder: Chronos does
// not name its app ("Message"), the title is the reminder and the body is only its time ("6:04 pm").
std::string reminder_text(const std::string& app, const std::string& title, const std::string& text);
