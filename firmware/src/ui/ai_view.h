#pragma once

// AI tab: the title is the button to talk, the page holds the question and the answer; and the screen to set it up from a browser. The microphone only works while the tab is in view.
// The tab offers the setup only while there is no key; afterwards it is in STAT > SYSTEM.
void ai_view_begin();
void ai_view_setup_show();
bool ai_view_setup_open();
