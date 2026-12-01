#include "ui.h"
#include <3ds.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "font.h"
#include "palette.h"
#include "term.h"

int ui_panel = PANEL_HOSTS;
bool held_ctrl, held_shift;
static bool dirty = true, lat_ctrl, lat_alt, lat_shift, sym;
static const char *PANELS[PANEL_COUNT] = { "KEYS", "SPECS", "NET", "HOSTS", "NYX" };

enum { K_CHAR = 0, K_ESC, K_TAB, K_BKSP, K_ENTER, K_CTRL, K_ALT, K_SHIFT, K_SYM, K_SPACE,
	K_LEFT, K_UP, K_DOWN, K_RIGHT, K_F };

typedef struct {
	char label[8];
	char ch, sh;   // K_CHAR: the character, and with Shift
	int kind, fn;  // K_F: fn = 1..12
	short x, y, w, h;
} Key;

static Key keys[80];
static int nkeys;
static int pressed = -1;
static u64 pressed_until;

static Key *add(const char *label, int kind, int w, int h, int *x, int y) {
	Key *k = &keys[nkeys++];
	memset(k, 0, sizeof *k);
	snprintf(k->label, sizeof k->label, "%s", label);
	k->kind = kind; k->x = *x; k->y = y; k->w = w - 1; k->h = h;
	*x += w;
	return k;
}

static void row_chars(const char *lo, const char *hi, int *x, int y) {
	for (int i = 0; lo[i]; i++) {
		char l[2] = { lo[i], 0 };
		Key *k = add(l, K_CHAR, 20, 24, x, y);
		k->ch = lo[i]; k->sh = hi[i];
	}
}

void ui_init(void) {
	int x = 4;
	add("Esc", K_ESC, 24, 20, &x, 24);
	for (int i = 1; i <= 12; i++) { char l[4]; snprintf(l, sizeof l, "F%d", i); add(l, K_F, 24, 20, &x, 24)->fn = i; }
	x = 4; row_chars("`1234567890-=", "~!@#$%^&*()_+", &x, 46); add("Bksp", K_BKSP, 36, 24, &x, 46);
	x = 4; add("Tab", K_TAB, 28, 24, &x, 72); row_chars("qwertyuiop[]", "QWERTYUIOP{}", &x, 72);
	{ Key *k = add("\\", K_CHAR, 24, 24, &x, 72); k->ch = '\\'; k->sh = '|'; }
	x = 4; add("Ctrl", K_CTRL, 34, 24, &x, 98); row_chars("asdfghjkl;'", "ASDFGHJKL:\"", &x, 98); add("Enter", K_ENTER, 46, 24, &x, 98);
	x = 4; add("Shift", K_SHIFT, 44, 24, &x, 124); row_chars("zxcvbnm,./", "ZXCVBNM<>?", &x, 124); add("Shift", K_SHIFT, 36, 24, &x, 124);
	x = 4; add("Alt", K_ALT, 30, 24, &x, 150); add("Sym", K_SYM, 30, 24, &x, 150); add("", K_SPACE, 160, 24, &x, 150);
	add("\xe2\x86\x90", K_LEFT, 24, 24, &x, 150); add("\xe2\x86\x91", K_UP, 24, 24, &x, 150);
	add("\xe2\x86\x93", K_DOWN, 24, 24, &x, 150); add("\xe2\x86\x92", K_RIGHT, 24, 24, &x, 150);
}

bool ui_take_dirty(void) { bool d = dirty || (pressed >= 0 && osGetTime() >= pressed_until); if (pressed >= 0 && osGetTime() >= pressed_until) pressed = -1; dirty = false; return d; }

static void fire(int i) {
	Key *k = &keys[i];
	pressed = i;
	pressed_until = osGetTime() + 80;
	dirty = true;
	bool shift = lat_shift || held_shift;
	VTermModifier m = VTERM_MOD_NONE;
	if (lat_ctrl || held_ctrl) m |= VTERM_MOD_CTRL;
	if (lat_alt) m |= VTERM_MOD_ALT;
	switch (k->kind) {
	case K_CTRL: lat_ctrl = !lat_ctrl; return;
	case K_ALT: lat_alt = !lat_alt; return;
	case K_SHIFT: lat_shift = !lat_shift; return;
	case K_SYM: sym = !sym; return;
	case K_CHAR: term_char((unsigned char)(shift && !(m & VTERM_MOD_CTRL) ? k->sh : k->ch), m); break;
	case K_SPACE: term_char(' ', m); break;
	case K_ESC: term_key(VTERM_KEY_ESCAPE, m); break;
	case K_TAB: term_key(VTERM_KEY_TAB, m | (shift ? VTERM_MOD_SHIFT : 0)); break;
	case K_BKSP: term_key(VTERM_KEY_BACKSPACE, m); break;
	case K_ENTER: term_key(VTERM_KEY_ENTER, m); break;
	case K_F: term_key(VTERM_KEY_FUNCTION(k->fn), m | (shift ? VTERM_MOD_SHIFT : 0)); break;
	// Sym turns the arrows into Home, PgUp, PgDn, End (for less and man)
	case K_LEFT: term_key(sym ? VTERM_KEY_HOME : VTERM_KEY_LEFT, m | (shift ? VTERM_MOD_SHIFT : 0)); break;
	case K_UP: term_key(sym ? VTERM_KEY_PAGEUP : VTERM_KEY_UP, m | (shift ? VTERM_MOD_SHIFT : 0)); break;
	case K_DOWN: term_key(sym ? VTERM_KEY_PAGEDOWN : VTERM_KEY_DOWN, m | (shift ? VTERM_MOD_SHIFT : 0)); break;
	case K_RIGHT: term_key(sym ? VTERM_KEY_END : VTERM_KEY_RIGHT, m | (shift ? VTERM_MOD_SHIFT : 0)); break;
	}
	lat_ctrl = lat_alt = lat_shift = false;   // one-shot latches
}

bool ui_press(const char *label) {
	if (strlen(label) == 1) {   // a character: find the key that types it, using Shift if needed
		for (int i = 0; i < nkeys; i++)
			if (keys[i].kind == K_CHAR && (keys[i].ch == label[0] || keys[i].sh == label[0])) {
				if (keys[i].sh == label[0] && keys[i].ch != label[0]) lat_shift = true;
				fire(i);
				return true;
			}
		if (label[0] == ' ') { for (int i = 0; i < nkeys; i++) if (keys[i].kind == K_SPACE) { fire(i); return true; } }
		return false;
	}
	static const char *named[] = { "Left", "Up", "Down", "Right" };
	for (int a = 0; a < 4; a++)
		if (!strcmp(label, named[a])) for (int i = 0; i < nkeys; i++) if (keys[i].kind == K_LEFT + a) { fire(i); return true; }
	for (int i = 0; i < nkeys; i++)
		if (keys[i].kind != K_CHAR && !strcmp(keys[i].label, label)) { fire(i); return true; }
	return false;
}

int ui_panel_by_name(const char *name) {
	for (int i = 0; i < PANEL_COUNT; i++) if (!strcasecmp(PANELS[i], name)) return i;
	return -1;
}

int ui_touch(int x, int y, const Host *hosts, int nhosts) {
	dirty = true;
	if (y < 16) { ui_panel = x / 64 < PANEL_COUNT ? x / 64 : PANEL_COUNT - 1; return -1; }
	if (ui_panel == PANEL_KEYS) {
		for (int i = 0; i < nkeys; i++)
			if (x >= keys[i].x && x < keys[i].x + keys[i].w && y >= keys[i].y && y < keys[i].y + keys[i].h) { fire(i); break; }
		return -1;
	}
	if (ui_panel == PANEL_HOSTS) {
		int i = (y - 32) / 16;
		if (y >= 32 && i < nhosts) return i;
	}
	if (ui_panel == PANEL_NYX && y > 200) ui_nyx_say();
	return -1;
}

// ---- NYX: the sysop's canned lines (too-many-packets scripts/gibson.gd NYX_LINES, ours, MIT)
static const char *NYX_LINES[] = { "still here.", "the line's quiet tonight.", "you type like you mean it.",
	"don't forget the logs.", "coffee's cold, isn't it.", "somebody's dialing in from 404. not you.",
	"i'd back that up first.", "nice and slow. nobody likes a typo at root.", "board's up 41 days. don't jinx it.",
	"the modem light's been blinking for an hour.", "ran out of greetz. send some." };
#define NYX_N (sizeof NYX_LINES / sizeof *NYX_LINES)
static const char *nyx_log[22];
static int nyx_count, nyx_last = -1;

void ui_nyx_say(void) {
	int i;
	do i = rand() % NYX_N; while (i == nyx_last && NYX_N > 1);
	nyx_last = i;
	if (nyx_count == 22) { memmove(nyx_log, nyx_log + 1, sizeof(nyx_log[0]) * 21); nyx_count--; }
	nyx_log[nyx_count++] = NYX_LINES[i];
	dirty = true;
}

// ---- drawing
static void text(int x, int y, const char *s, u32 c) { font_text(&font_small, x, y, s, c); }
static void box(int x, int y, int w, int h, u32 c) {
	C2D_DrawRectSolid(x, y, 0.5f, w, 1, c); C2D_DrawRectSolid(x, y + h - 1, 0.5f, w, 1, c);
	C2D_DrawRectSolid(x, y, 0.5f, 1, h, c); C2D_DrawRectSolid(x + w - 1, y, 0.5f, 1, h, c);
}
static void bar(int x, int y, int w, float frac, u32 c) {
	if (frac < 0) frac = 0;
	if (frac > 1) frac = 1;
	box(x, y, w, 7, P_DIM);
	C2D_DrawRectSolid(x + 1, y + 1, 0.5f, (w - 2) * frac, 5, c);
}
static void human(char *o, size_t n, double kb) {
	const char *u = "KMGT";
	int i = 0;
	while (kb >= 1024 && i < 3) { kb /= 1024; i++; }
	snprintf(o, n, kb < 10 ? "%.1f%c" : "%.0f%c", kb, u[i]);
}

static void draw_keys(void) {
	for (int pass = 0; pass < 2; pass++)
	for (int i = 0; i < nkeys; i++) {
		Key *k = &keys[i];
		bool latched = (k->kind == K_CTRL && (lat_ctrl || held_ctrl)) || (k->kind == K_ALT && lat_alt) ||
			(k->kind == K_SHIFT && (lat_shift || held_shift)) || (k->kind == K_SYM && sym);
		int y = k->y + (i == pressed ? 1 : 0);
		u32 fg = P_TEXT;
		if (i == pressed) { if (!pass) C2D_DrawRectSolid(k->x, y, 0.5f, k->w, k->h, P_HI); fg = P_BG; }
		else if (latched) { if (!pass) C2D_DrawRectSolid(k->x, y, 0.5f, k->w, k->h, P_TEXT); fg = P_BG; }
		else if (!pass) box(k->x, y, k->w, k->h, P_DIM);
		if (!pass) continue;
		const char *l = k->label;
		char tmp[2] = { 0 };
		if (k->kind == K_CHAR && (lat_shift || held_shift)) { tmp[0] = k->sh; l = tmp; }
		int len = k->kind >= K_LEFT && k->kind <= K_RIGHT ? 1 : (int)strlen(l);
		text(k->x + (k->w - len * 5) / 2, y + (k->h - 8) / 2, l, fg);
	}
}

static void draw_specs(bool connected) {
	char s[96], a[16], b[16];
	if (!connected) { text(4, 24, "SPECS", P_AMBER); text(4, 40, "not connected. pick a box on HOSTS.", P_DIM); return; }
	if (!stats.valid) { text(4, 24, "SPECS", P_AMBER); text(4, 40, "asking the box...", P_DIM); return; }
	snprintf(s, sizeof s, "SPECS  %s", stats.hostname); text(4, 22, s, P_AMBER);
	text(4, 34, "kernel", P_DIM); text(52, 34, stats.kernel, P_TEXT);
	long up = (long)stats.uptime_s;
	snprintf(s, sizeof s, "%ldd %02ld:%02ld", up / 86400, up / 3600 % 24, up / 60 % 60);
	text(4, 44, "uptime", P_DIM); text(52, 44, s, P_TEXT);
	text(4, 54, "cpu", P_DIM); snprintf(s, sizeof s, "%.56s", stats.cpu_model); text(52, 54, s, P_TEXT);
	snprintf(s, sizeof s, "%d cores  %3.0f%%  load %.2f %.2f %.2f", stats.cores, stats.cpu_pct, stats.load[0], stats.load[1], stats.load[2]);
	text(52, 64, s, stats.cpu_pct > 90 ? P_ALERT : P_TEXT);
	bar(52, 74, 264, stats.cpu_pct / 100, stats.cpu_pct > 90 ? P_ALERT : P_TEXT);
	long used = stats.mem_total_kb - stats.mem_avail_kb;
	human(a, sizeof a, used); human(b, sizeof b, stats.mem_total_kb);
	float mf = stats.mem_total_kb ? (float)used / stats.mem_total_kb : 0;
	text(4, 90, "memory", P_DIM); snprintf(s, sizeof s, "%s / %s", a, b); text(52, 90, s, mf > 0.9f ? P_ALERT : P_TEXT);
	bar(52, 100, 264, mf, mf > 0.9f ? P_ALERT : P_TEXT);
	if (stats.swap_total_kb) {
		human(a, sizeof a, stats.swap_total_kb - stats.swap_free_kb); human(b, sizeof b, stats.swap_total_kb);
		text(4, 112, "swap", P_DIM); snprintf(s, sizeof s, "%s / %s", a, b); text(52, 112, s, P_TEXT);
	}
	float df = stats.disk_total_kb ? (float)stats.disk_used_kb / stats.disk_total_kb : 0;
	human(a, sizeof a, stats.disk_used_kb); human(b, sizeof b, stats.disk_total_kb);
	text(4, 126, "disk /", P_DIM); snprintf(s, sizeof s, "%s / %s", a, b); text(52, 126, s, df > 0.9f ? P_ALERT : P_TEXT);
	bar(52, 136, 264, df, df > 0.9f ? P_ALERT : P_TEXT);
	snprintf(s, sizeof s, "%d ms", stats.rtt_ms);
	text(4, 150, "rtt", P_DIM); text(52, 150, s, stats.rtt_ms > 300 ? P_AMBER : P_TEXT);
}

static void graph(int x, int y, int w, int h, const unsigned *v, int at, u32 c, unsigned *peak_out) {
	unsigned peak = 1;
	for (int i = 0; i < 60; i++) if (v[i] > peak) peak = v[i];
	box(x, y, w, h, P_DIM);
	float bw = (w - 2) / 60.0f;
	for (int i = 0; i < 60; i++) {
		unsigned val = v[(at + i) % 60];   // oldest first
		float bh = (h - 2) * (float)val / peak;
		if (bh > 0) C2D_DrawRectSolid(x + 1 + i * bw, y + h - 1 - bh, 0.5f, bw > 1 ? bw - 0.5f : bw, bh, c);
	}
	if (peak_out) *peak_out = peak;
}

static void draw_net(bool connected) {
	char s[96], a[16], b[16];
	text(4, 22, "NET  this session, last 60 s", P_AMBER);
	if (!connected) { text(4, 40, "not connected.", P_DIM); return; }
	unsigned peak;
	graph(4, 34, 312, 34, stats.rx_hist, stats.hist_at, P_TEXT, &peak);
	human(a, sizeof a, stats.rx_hist[(stats.hist_at + 59) % 60] / 1024.0);
	human(b, sizeof b, stats.rx_total / 1024.0);
	snprintf(s, sizeof s, "in  %s/s  total %s", a, b); text(6, 36, s, P_HI);
	graph(4, 72, 312, 34, stats.tx_hist, stats.hist_at, P_AMBER, &peak);
	human(a, sizeof a, stats.tx_hist[(stats.hist_at + 59) % 60] / 1024.0);
	human(b, sizeof b, stats.tx_total / 1024.0);
	snprintf(s, sizeof s, "out %s/s  total %s", a, b); text(6, 74, s, P_HI);
	graph(4, 110, 312, 24, stats.rtt_hist, stats.hist_at, P_DIM, &peak);
	snprintf(s, sizeof s, "rtt %d ms (peak %u)", stats.rtt_ms, peak); text(6, 112, s, P_TEXT);
	text(4, 140, "remote interfaces            rx        tx", P_DIM);
	for (int i = 0; i < stats.nifs && i < 7; i++) {
		human(a, sizeof a, stats.ifs[i].rx / 1024.0); human(b, sizeof b, stats.ifs[i].tx / 1024.0);
		snprintf(s, sizeof s, "%-24.24s %9s %9s", stats.ifs[i].name, a, b);
		text(4, 150 + i * 10, s, P_TEXT);
	}
}

static void draw_hosts(const Host *h, int n, bool connected) {
	text(4, 22, connected ? "HOSTS  (connected: type exit to hang up)" : "HOSTS  tap one to dial", P_AMBER);
	for (int i = 0; i < n && i < 12; i++) {
		char s[96];
		int y = 32 + i * 16;
		text(8, y, h[i].name, P_TEXT);
		snprintf(s, sizeof s, "%s@%s:%d%s", h[i].user, h[i].addr, h[i].port, h[i].key[0] ? "  key" : "");
		text(8, y + 8, s, P_DIM);
	}
	if (!n) text(8, 40, "no hosts. edit " GP_DIR "/hosts.cfg", P_ALERT);
	text(4, 220, "edit " GP_DIR "/hosts.cfg", P_DIM);
}

static void draw_nyx(void) {
	text(4, 22, "NYX  sysop", P_AMBER);
	for (int i = 0; i < nyx_count; i++) {
		text(4, 34 + i * 8, "NYX>", P_AMBER);
		text(28, 34 + i * 8, nyx_log[i], P_TEXT);
	}
	box(4, 206, 312, 16, P_DIM);
	text(8, 210, "tap: say something.  (chat with a local model comes later)", P_DIM);
}

void ui_draw(const Host *hosts, int nhosts, bool connected, const char *status) {
	for (int i = 0; i < PANEL_COUNT; i++) {
		int x = i * 64;
		if (i == ui_panel) C2D_DrawRectSolid(x, 0, 0.5f, 64, 16, P_TEXT);
		text(x + (64 - 5 * (int)strlen(PANELS[i])) / 2, 4, PANELS[i], i == ui_panel ? P_BG : P_DIM);
	}
	switch (ui_panel) {
	case PANEL_KEYS: draw_keys(); break;
	case PANEL_SPECS: draw_specs(connected); break;
	case PANEL_NET: draw_net(connected); break;
	case PANEL_HOSTS: draw_hosts(hosts, nhosts, connected); break;
	case PANEL_NYX: draw_nyx(); break;
	}
	if (status && *status) text(4, 230, status, P_DIM);
}
