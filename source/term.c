#include "term.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "palette.h"

#define SB_LINES 1000
#define MAXC 80

typedef struct { int cols; VTermScreenCell cells[MAXC]; } SbLine;

static VTerm *vt;
static VTermScreen *vs;
static TermOut out_fn;
static void *out_user;
static bool big, dirty = true, cursor_visible = true;
static VTermPos cursor;
static SbLine *sb;
static int sb_head, sb_count, sb_off;   // sb_off: lines scrolled back

static void on_out(const char *s, size_t len, void *user) { if (out_fn) out_fn(s, len, out_user); }
static int cb_damage(VTermRect r, void *u) { dirty = true; return 1; }
static int cb_move(VTermPos p, VTermPos old, int visible, void *u) { cursor = p; dirty = true; return 1; }
static int cb_prop(VTermProp prop, VTermValue *v, void *u) {
	if (prop == VTERM_PROP_CURSORVISIBLE) cursor_visible = v->boolean;
	dirty = true;
	return 1;
}
static int cb_push(int cols, const VTermScreenCell *cells, void *u) {
	SbLine *l = &sb[sb_head];
	l->cols = cols > MAXC ? MAXC : cols;
	memcpy(l->cells, cells, sizeof(VTermScreenCell) * l->cols);
	sb_head = (sb_head + 1) % SB_LINES;
	if (sb_count < SB_LINES) sb_count++;
	return 1;
}
static const VTermScreenCallbacks cbs = { .damage = cb_damage, .movecursor = cb_move, .settermprop = cb_prop,
	.sb_pushline = cb_push };

void term_size(int *cols, int *rows) { *cols = big ? 66 : 80; *rows = big ? 24 : 30; }
bool term_zoomed(void) { return big; }

void term_reset(void) {
	if (vt) vterm_free(vt);
	int c, r;
	term_size(&c, &r);
	vt = vterm_new(r, c);
	vterm_set_utf8(vt, 1);
	vterm_output_set_callback(vt, on_out, NULL);
	vs = vterm_obtain_screen(vt);
	vterm_screen_set_callbacks(vs, &cbs, NULL);
	vterm_screen_enable_altscreen(vs, 1);
	vterm_screen_reset(vs, 1);
	cursor = (VTermPos){ 0, 0 };
	cursor_visible = true;
	sb_head = sb_count = sb_off = 0;
	dirty = true;
}

void term_init(TermOut out, void *user) {
	out_fn = out; out_user = user;
	sb = calloc(SB_LINES, sizeof(SbLine));
	term_reset();
}

void term_set_zoom(bool z) {
	big = z;
	int c, r;
	term_size(&c, &r);
	vterm_set_size(vt, r, c);
	dirty = true;
}

void term_feed(const char *b, size_t n) { vterm_input_write(vt, b, n); sb_off = 0; dirty = true; }
void term_key(VTermKey k, VTermModifier m) { vterm_keyboard_key(vt, k, m); sb_off = 0; }
void term_char(uint32_t c, VTermModifier m) { vterm_keyboard_unichar(vt, c, m); sb_off = 0; }
void term_scroll(int n) {
	sb_off += n;
	if (sb_off < 0) sb_off = 0;
	if (sb_off > sb_count) sb_off = sb_count;
	dirty = true;
}
bool term_take_dirty(void) { bool d = dirty; dirty = false; return d; }

void term_banner(const char *line, u32 color) {
	// ponytail: local lines go through the emulator like remote ones, so they scroll and clear the same way
	char buf[256];
	const char *sgr = color == P_AMBER ? "33" : color == P_ALERT ? "31" : color == P_DIM ? "90" : color == P_HI ? "97" : "32";
	int n = snprintf(buf, sizeof buf, "\x1b[%sm%s\x1b[0m\r\n", sgr, line);
	term_feed(buf, n);
}

// ---- color: the 16 ANSI colors onto the six, everything else tinted by brightness (docs/asset-bible.md)
static u32 ansi16(int i) {
	switch (i) {
	case 0: return P_BG; case 1: return P_ALERT; case 2: return P_TEXT; case 3: return P_AMBER;
	case 4: return P_DIM; case 5: return P_ALERT; case 6: return P_TEXT; case 7: return P_TEXT;
	case 8: return P_DIM; case 9: return P_ALERT; case 10: return P_HI; case 11: return P_AMBER;
	case 12: return P_TEXT; case 13: return P_AMBER; default: return P_HI;
	}
}

static u32 tint_rgb(int r, int g, int b) {
	int mx = r > g ? (r > b ? r : b) : (g > b ? g : b), mn = r < g ? (r < b ? r : b) : (g < b ? g : b);
	float sat = mx ? (mx - mn) / (float)mx : 0, lum = (0.299f * r + 0.587f * g + 0.114f * b) / 255.0f;
	if (sat > 0.5f && mx > 96 && r == mx) {
		if (g < r * 0.45f) return P_ALERT;                 // reds
		if (b < g * 0.6f) return P_AMBER;                  // yellows and oranges
	}
	return lum < 0.12f ? P_BG : lum < 0.35f ? P_DIM : lum < 0.75f ? P_TEXT : P_HI;
}

static u32 map_color(const VTermColor *c, bool fg, bool bold) {
	if (fg && VTERM_COLOR_IS_DEFAULT_FG(c)) return bold ? P_HI : P_TEXT;
	if (!fg && VTERM_COLOR_IS_DEFAULT_BG(c)) return 0;   // 0 = default: the city shows through
	if (VTERM_COLOR_IS_INDEXED(c) && c->indexed.idx < 16) {
		int i = c->indexed.idx;
		if (fg && bold && i < 8) i += 8;
		return ansi16(i);
	}
	VTermColor rgb = *c;
	vterm_screen_convert_color_to_rgb(vs, &rgb);
	return tint_rgb(rgb.rgb.red, rgb.rgb.green, rgb.rgb.blue);
}

// pass 0: backgrounds, 1: glyphs, 2: underlines. citro2d flushes a draw call every time it switches between
// solid shapes and textured glyphs, so a colored screen (htop) drawn cell by cell overflows the GPU command buffer.
static void draw_cell(const VTermScreenCell *cell, float x, float y, Font *f, bool is_cursor, int pass) {
	u32 fg = map_color(&cell->fg, true, cell->attrs.bold), bg = map_color(&cell->bg, false, false);
	if (cell->attrs.reverse) { u32 t = fg; fg = bg ? bg : P_BG; bg = t; }
	if (is_cursor) { bg = P_TEXT; fg = P_BG; }
	float w = f->cw * (cell->width > 1 ? cell->width : 1);
	if (pass == 0 && bg) C2D_DrawRectSolid(x, y, 0.4f, w, f->ch, bg);
	else if (pass == 0 && cell->chars[0] && cell->chars[0] != ' ') C2D_DrawRectSolid(x, y, 0.4f, w, f->ch, P_BG);   // the city never runs behind a character
	if (pass == 1 && !cell->attrs.conceal && cell->chars[0]) font_glyph(f, cell->chars[0], x, y, fg);
	if (pass == 2 && cell->attrs.underline) C2D_DrawRectSolid(x, y + f->ch - 1, 0.5f, w, 1, fg);
}

void term_draw(bool cursor_on, bool connected) {
	Font *f = big ? &font_big : &font_small;
	int cols, rows;
	term_size(&cols, &rows);
	float x0 = (400 - cols * f->cw) / 2, y0 = (240 - rows * f->ch) / 2;
	for (int pass = 0; pass < 3; pass++)
		for (int r = 0; r < rows; r++) {
			int src = r - sb_off;   // < 0: from the scrollback
			float y = y0 + r * f->ch;
			if (src < 0) {
				SbLine *l = &sb[((sb_head + src) % SB_LINES + SB_LINES) % SB_LINES];
				for (int c = 0; c < l->cols && c < cols; c++) draw_cell(&l->cells[c], x0 + c * f->cw, y, f, false, pass);
				continue;
			}
			for (int c = 0; c < cols; c++) {
				VTermScreenCell cell;
				vterm_screen_get_cell(vs, (VTermPos){ src, c }, &cell);
				bool cur = cursor_on && connected && cursor_visible && sb_off == 0 && cursor.row == src && cursor.col == c;
				draw_cell(&cell, x0 + c * f->cw, y, f, cur, pass);
				if (cell.width > 1) c += cell.width - 1;
			}
		}
	if (!connected && sb_off == 0) {   // disconnected: a hollow DIM box
		float x = x0 + cursor.col * f->cw, y = y0 + cursor.row * f->ch;
		C2D_DrawRectSolid(x, y, 0.6f, f->cw, 1, P_DIM);
		C2D_DrawRectSolid(x, y + f->ch - 1, 0.6f, f->cw, 1, P_DIM);
		C2D_DrawRectSolid(x, y, 0.6f, 1, f->ch, P_DIM);
		C2D_DrawRectSolid(x + f->cw - 1, y, 0.6f, 1, f->ch, P_DIM);
	}
	if (sb_off) {
		char s[32];
		snprintf(s, sizeof s, "[-%d]", sb_off);
		font_text(&font_small, 400 - 5 * strlen(s) - 2, 2, s, P_AMBER);
	}
}

static int cell_utf8(uint32_t c, char *o) {
	if (c < 0x80) { o[0] = c ? c : ' '; return 1; }
	if (c < 0x800) { o[0] = 0xC0 | c >> 6; o[1] = 0x80 | (c & 0x3F); return 2; }
	o[0] = 0xE0 | c >> 12; o[1] = 0x80 | ((c >> 6) & 0x3F); o[2] = 0x80 | (c & 0x3F); return 3;
}

void term_last_screen(char *out, size_t cap) {
	int cols, rows;
	term_size(&cols, &rows);
	size_t n = 0;
	for (int r = 0; r < rows; r++) {
		size_t line_start = n;
		for (int c = 0; c < cols && n + 4 < cap; c++) {
			VTermScreenCell cell;
			vterm_screen_get_cell(vs, (VTermPos){ r, c }, &cell);
			n += cell_utf8(cell.chars[0], out + n);
		}
		while (n > line_start && out[n - 1] == ' ') n--;
		if (n + 1 < cap) out[n++] = '\n';
	}
	out[n < cap ? n : cap - 1] = 0;
}

bool term_contains(const char *text) {
	static char buf[80 * 30 * 3 + 64];
	term_last_screen(buf, sizeof buf);
	return strstr(buf, text) != NULL;
}
