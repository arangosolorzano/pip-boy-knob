#pragma once
#include "gesture.h"

// What the knob moves: the list selection, the subtab or the quick panel settings.
enum class KnobMode { List, SubTab, Panel };

// What changed after a gesture or a turn (the UI only redraws that).
enum class NavEvent { None, TabChanged, SubTabChanged, ModeChanged, PanelOpened, PanelClosed };

// Shell navigation state, free of LVGL: active tab and subtab, panel and knob mode.
class ShellNav {
public:
    static constexpr int kMaxTabs = 8;
    static constexpr int kTopArcY = 90;  // a tap above this changes the knob mode

    explicit ShellNav(int tabs);

    int add_subtab(int tab);  // index of the new subtab, or -1 if the tab does not exist

    // on_control: the gesture started on a draggable control (slider), so it does not navigate.
    NavEvent on_gesture(Gesture g, int x0, int y0, bool on_control);
    NavEvent go_to(int tab);  // straight to the first subtab of a tab
    NavEvent on_knob(int steps);  // only acts in SubTab mode

    int tab() const { return tab_; }
    int subtab() const { return sub_[tab_]; }
    int subtab(int tab) const { return sub_[tab]; }  // valid tab: 0..tab_count()-1
    int subtab_count() const { return sub_count_[tab_]; }
    int subtab_count(int tab) const { return sub_count_[tab]; }
    int tab_count() const { return tabs_; }
    KnobMode mode() const { return panel_ ? KnobMode::Panel : (sub_mode_ ? KnobMode::SubTab : KnobMode::List); }
    bool panel_open() const { return panel_; }

private:
    int tabs_;
    int tab_ = 0;
    int sub_[kMaxTabs] = {};
    int sub_count_[kMaxTabs] = {};
    bool sub_mode_ = false;
    bool panel_ = false;
};

// Moves a value by `steps` steps of size `inc`, clamped to [min, max].
int step_value(int value, int steps, int inc, int min, int max);
