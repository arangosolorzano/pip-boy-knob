#include "shell_nav.h"

namespace {
int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
}  // namespace

ShellNav::ShellNav(int tabs) : tabs_(clamp(tabs, 1, kMaxTabs)) {}

int ShellNav::add_subtab(int tab) {
    if (tab < 0 || tab >= tabs_) return -1;
    return sub_count_[tab]++;
}

NavEvent ShellNav::on_gesture(Gesture g, int /*x0*/, int y0, bool on_control) {
    if (on_control) return NavEvent::None;
    if (panel_) {
        if (g != Gesture::LongPress && g != Gesture::SwipeDown) return NavEvent::None;
        panel_ = false;
        return NavEvent::PanelClosed;
    }
    switch (g) {
        case Gesture::SwipeLeft:
        case Gesture::SwipeRight:
            tab_ = (tab_ + (g == Gesture::SwipeLeft ? 1 : tabs_ - 1)) % tabs_;
            sub_mode_ = false;
            return NavEvent::TabChanged;
        case Gesture::SwipeUpFromBottom:
            panel_ = true;
            sub_mode_ = false;
            return NavEvent::PanelOpened;
        case Gesture::Tap:
            if (y0 >= kTopArcY) return NavEvent::None;
            sub_mode_ = !sub_mode_;
            return NavEvent::ModeChanged;
        case Gesture::LongPress:  // back: first the mode, then the subtab
            if (sub_mode_) {
                sub_mode_ = false;
                return NavEvent::ModeChanged;
            }
            if (sub_[tab_] != 0) {
                sub_[tab_] = 0;
                return NavEvent::SubTabChanged;
            }
            return NavEvent::None;
        default: return NavEvent::None;
    }
}

NavEvent ShellNav::go_to(int tab, int subtab) {
    if (tab < 0 || tab >= tabs_) return NavEvent::None;
    tab_ = tab;
    sub_[tab] = clamp(subtab, 0, sub_count_[tab] > 0 ? sub_count_[tab] - 1 : 0);
    sub_mode_ = false;
    return NavEvent::TabChanged;
}

NavEvent ShellNav::on_knob(int steps) {
    if (mode() != KnobMode::SubTab || sub_count_[tab_] == 0) return NavEvent::None;
    const int next = clamp(sub_[tab_] + steps, 0, sub_count_[tab_] - 1);
    if (next == sub_[tab_]) return NavEvent::None;
    sub_[tab_] = next;
    return NavEvent::SubTabChanged;
}

int step_value(int value, int steps, int inc, int min, int max) { return clamp(value + steps * inc, min, max); }
