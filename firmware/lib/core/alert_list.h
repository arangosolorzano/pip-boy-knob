#pragma once
#include <string>
#include <vector>

struct AlertItem {
    std::string time, text;
};

// Phone alerts, newest first. A repeated text moves up instead of being duplicated.
class AlertList {
public:
    explicit AlertList(size_t max) : max_(max) {}
    void add(const AlertItem& item);
    size_t size() const { return items_.size(); }
    const AlertItem& at(size_t i) const { return items_[i]; }

private:
    size_t max_;
    std::vector<AlertItem> items_;
};
