// The bottom screen: the toggle strip (KEYS SPECS NET HOSTS NYX), the touch keyboard, and the panels.
#pragma once
#include <stdbool.h>
#include "ssh.h"

enum { PANEL_KEYS, PANEL_SPECS, PANEL_NET, PANEL_HOSTS, PANEL_NYX, PANEL_COUNT };

extern int ui_panel;
extern bool held_ctrl, held_shift;   // L and R

void ui_init(void);
// a touch at (x, y) on the bottom screen; returns the host index tapped on HOSTS, or -1
int ui_touch(int x, int y, const Host *hosts, int nhosts);
// press a keyboard key by its label ("a", "Enter", "Esc", "F10", "Up"...), as a tap would; false if unknown
bool ui_press(const char *label);
void ui_draw(const Host *hosts, int nhosts, bool connected, const char *status);
bool ui_take_dirty(void);
void ui_nyx_say(void);               // one canned NYX line into the panel's log
int ui_panel_by_name(const char *name);
