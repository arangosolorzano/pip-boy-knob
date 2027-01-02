#pragma once
#include <lvgl.h>

#include "gesture.h"
#include "i18n.h"
#include "ui_prefs.h"

// Pip-Boy shell: arc tabs, subtabs, central list, status arc and quick panel.
// All these functions touch LVGL: only from the UI task (or before display_start_ui_task()).

enum ShellTab { TAB_STAT, TAB_HEALTH, TAB_WEATHER, TAB_ALERTS, TAB_MAP, TAB_RADIO, TAB_AI, TAB_COUNT };
// STAT > SYSTEM rows, in display order.
enum SysRow { SYS_DISPLAY, SYS_KNOB, SYS_HAPTICS, SYS_SD, SYS_WIFI, SYS_BLUETOOTH, SYS_AI, SYS_MIC, SYS_AUDIO, SYS_LIGHTS, SYS_COMPUTER, SYS_FIND };

void shell_begin();  // builds the UI and hooks into gestures and knob
UiPrefs shell_prefs();                        // what the quick panel shows
void shell_set_prefs(const UiPrefs& p);       // applies and stores it
void shell_set_language(Lang l);  // changes the language and repaints the shell texts

// Bottom arc text; right may be "" (not shown).
void shell_set_status(const char* left, const char* right);
// Notice over the screen for ms milliseconds; a new one replaces the previous one.
void shell_toast(const char* title, const char* body, uint32_t ms);
void shell_hide_toast();

// Full screens above the tabs (notices stay on top). While one is open, taps and the
// knob go to its callbacks and there is no navigation.
lv_obj_t* shell_add_modal();
void shell_open_modal(lv_obj_t* modal, void (*knob)(int steps), void (*tap)(lv_obj_t* obj),
                      void (*hold)(lv_obj_t* obj) = nullptr);
void shell_close_modal();
lv_obj_t* shell_modal();  // the open one, or nullptr
lv_point_t shell_touch_point();  // where the last tap or hold started

void shell_go_to(int tab_index, int subtab = 0);
int shell_add_subtab(int tab_index, Txt name);                   // returns the index (-1 if it does not fit)
lv_obj_t* shell_tab_content(int tab_index);                      // central area of that tab's active subtab
lv_obj_t* shell_subtab_content(int tab_index, int subtab);       // central area of a given subtab
// Free page (no rows): everything is placed by hand in a 246 x 188 area. tap gets the tapped object; if knob is not
// nullptr, the knob calls it instead of moving a selection.
lv_obj_t* shell_add_page(int tab_index, Txt name, void (*knob)(int steps) = nullptr, void (*tap)(lv_obj_t* obj) = nullptr);
// Turns the name of a page into its button: tap is called instead of changing what the knob does.
void shell_set_title_tap_cb(int tab_index, int subtab, void (*tap)());
void shell_set_title(int tab_index, int subtab, const char* text, bool active);  // active: amber, like a selection
void shell_add_row(lv_obj_t* content, const char* name, const char* value);  // list row; value may be ""
void shell_clear_rows(int tab_index, int subtab);                 // empties a list to fill it again
void shell_set_row_tap_cb(int tab_index, int subtab, void (*cb)(int row));  // on tapping a row of that list
void shell_set_sys(SysRow row, const char* value);               // changes the value of a STAT › SYSTEM row
void shell_set_sys_tap_cb(void (*cb)(SysRow row));               // on tapping a STAT › SYSTEM row
void shell_set_reset_tap_cb(void (*cb)());                        // on tapping RESET in the settings panel
void shell_set_status_tap_cb(void (*cb)());                       // on tapping the bottom arc

// Inputs: called by the touch controller, the knob and the test remote control.
void shell_on_gesture(Gesture g, int x0, int y0);
void shell_on_knob(int steps);
