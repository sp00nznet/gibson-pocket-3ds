// The terminal: libvterm's screen, a scrollback ring, and drawing it on the top screen in GIBSON's colors.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <vterm.h>
#include "font.h"

typedef void (*TermOut)(const char *bytes, size_t len, void *user);

void term_init(TermOut out, void *user);
void term_reset(void);
void term_feed(const char *bytes, size_t len);   // bytes from the remote side
void term_size(int *cols, int *rows);
bool term_zoomed(void);
void term_set_zoom(bool big);                   // 80x30 at 5x8, or 66x24 at 6x10
void term_key(VTermKey key, VTermModifier mod);
void term_char(uint32_t c, VTermModifier mod);
void term_scroll(int lines);                    // into the scrollback, + is up
bool term_take_dirty(void);
bool term_contains(const char *text);           // the visible screen holds this text (autopilot)
void term_last_screen(char *out, size_t cap);   // the visible screen as text
void term_draw(bool cursor_on, bool connected);
void term_banner(const char *line, u32 color);  // a local line, not from the remote side
