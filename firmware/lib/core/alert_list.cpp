#include "alert_list.h"

void AlertList::add(const AlertItem& item) {
    for (size_t i = 0; i < items_.size(); ++i) {
        if (items_[i].text != item.text) continue;
        items_.erase(items_.begin() + i);
        break;
    }
    items_.insert(items_.begin(), item);
    if (items_.size() > max_) items_.resize(max_);
}
