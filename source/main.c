// GIBSON POCKET: an SSH terminal for the New 3DS in GIBSON's skin. Top screen: the terminal over one still
// wireframe city. Bottom: the touch keyboard, folding into SPECS, NET, HOSTS and NYX.
// Buttons in a session: D-pad = arrows, L = Ctrl, R = Shift (so Ctrl+C is L + tap c), L+R = zoom,
// A = Enter, B = Backspace, X = Tab, Y = Esc, circle pad = scrollback, START+SELECT = hang up.
#include <3ds.h>
#include <citro2d.h>
#include <malloc.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#define BETALINE_IMPL
#include "betaline.h"
#include <libssh2.h>
#include "city.h"
#include "font.h"
#include "palette.h"
#include "ssh.h"
#include "term.h"
#include "ui.h"

#define MAX_HOSTS 16
static Host hosts[MAX_HOSTS];
static int nhosts;
static char status[80];
enum { S_HOSTS, S_KEYPROMPT, S_SESSION };
static int state = S_HOSTS;
static int cur_host = -1;
static C3D_RenderTarget *top, *bot;
static FILE *autolog_f;

static void autolog(const char *fmt, ...) {
	va_list ap;
	char line[256];
	va_start(ap, fmt);
	vsnprintf(line, sizeof line, fmt, ap);
	va_end(ap);
	beta_log("%s", line);
	if (autolog_f) { fprintf(autolog_f, "%llu %s\n", (unsigned long long)osGetTime(), line); fflush(autolog_f); }
}

static void set_status(const char *s) { snprintf(status, sizeof status, "%s", s); }

static const char HOSTS_SEED[] =
	"# GIBSON POCKET hosts, one per line:\n"
	"#   name  address  port  user  [key=<file in this folder>]  [pass=<password>]\n"
	"# Leave pass= out and it asks every time (a password here sits in plain text on the SD card).\n"
	"# Keys: ssh-keygen -m PEM -t rsa -f pocket   (PEM only), copy 'pocket' here, add key=pocket.\n"
	"# An example; change it to your own box:\n"
	"mybox 192.168.1.10 22 root\n";

static void load_hosts(void) {
	FILE *f = fopen(GP_DIR "/hosts.cfg", "r");
	if (!f) {
		f = fopen(GP_DIR "/hosts.cfg", "w");
		if (f) { fputs(HOSTS_SEED, f); fclose(f); }
		f = fopen(GP_DIR "/hosts.cfg", "r");
	}
	nhosts = 0;
	char line[256];
	while (f && nhosts < MAX_HOSTS && fgets(line, sizeof line, f)) {
		if (line[0] == '#' || line[0] == '\n' || line[0] == '\r') continue;
		Host *h = &hosts[nhosts];
		memset(h, 0, sizeof *h);
		h->port = 22;
		snprintf(h->user, sizeof h->user, "root");
		char *save, *tok = strtok_r(line, " \t\r\n", &save);
		for (int field = 0; tok; tok = strtok_r(NULL, " \t\r\n", &save)) {
			if (!strncmp(tok, "key=", 4)) snprintf(h->key, sizeof h->key, "%s", tok + 4);
			else if (!strncmp(tok, "pass=", 5)) snprintf(h->pass, sizeof h->pass, "%s", tok + 5);
			else if (field == 0) { snprintf(h->name, sizeof h->name, "%s", tok); field++; }
			else if (field == 1) { snprintf(h->addr, sizeof h->addr, "%s", tok); field++; }
			else if (field == 2) { h->port = atoi(tok); field++; }
			else if (field == 3) { snprintf(h->user, sizeof h->user, "%s", tok); field++; }
		}
		if (h->name[0] && h->addr[0]) nhosts++;
	}
	if (f) fclose(f);
	beta_log("hosts %d", nhosts);
}

static void out_cb(const char *b, size_t n, void *u) { ssh_send(b, n); }
static void feed_cb(const char *b, size_t n);

static void render(bool cursor_on) {
	C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
	C2D_TargetClear(top, P_BG);
	C2D_SceneBegin(top);
	city_draw();
	term_draw(cursor_on, state == S_SESSION);
	C2D_TargetClear(bot, P_BG);
	C2D_SceneBegin(bot);
	ui_draw(hosts, nhosts, state == S_SESSION, status);
	C3D_FrameEnd(0);
}

static char fp[80], keytype[32];

// "shot <name>": both screens out of the framebuffers into GP_DIR/shots/<name>.bmp (400x480, top over bottom),
// so the proof doesn't depend on grabbing the emulator's window. Rendered twice so both buffers hold the frame.
static void dump_shot(const char *name) {
	render(true);
	render(true);
	gspWaitForVBlank();
	mkdir(GP_DIR "/shots", 0777);
	char path[160];
	snprintf(path, sizeof path, GP_DIR "/shots/%s.bmp", name);
	FILE *f = fopen(path, "wb");
	if (!f) return;
	const int W = 400, H = 480, row = W * 3;
	u8 hdr[54] = { 'B', 'M' };
	u32 size = 54 + row * H;
	memcpy(hdr + 2, &size, 4);
	hdr[10] = 54; hdr[14] = 40;
	memcpy(hdr + 18, &W, 4);
	int negh = -H;   // top-down rows
	memcpy(hdr + 22, &negh, 4);
	hdr[26] = 1; hdr[28] = 24;
	fwrite(hdr, 1, 54, f);
	u8 *line = malloc(row);
	u16 fw, fh;
	u8 *top_fb = gfxGetFramebuffer(GFX_TOP, GFX_LEFT, &fw, &fh), *bot_fb = gfxGetFramebuffer(GFX_BOTTOM, GFX_LEFT, NULL, NULL);
	for (int y = 0; y < H; y++) {
		memset(line, 0, row);
		bool is_top = y < 240;
		int sy = is_top ? y : y - 240, w = is_top ? 400 : 320, ox = is_top ? 0 : 40;
		u8 *fb = is_top ? top_fb : bot_fb;
		for (int x = 0; x < w; x++) {   // the framebuffers are 240 tall columns, rotated, BGR
			u8 *px = fb + (x * 240 + (239 - sy)) * 3;
			memcpy(line + (ox + x) * 3, px, 3);
		}
		fwrite(line, 1, row, f);
	}
	free(line);
	fclose(f);
}

static void hang_up(const char *why) {
	ssh_close();
	term_banner(why, P_AMBER);
	term_banner("NO CARRIER", P_DIM);
	state = S_HOSTS;
	ui_panel = PANEL_HOSTS;
	set_status("");
	aptSetSleepAllowed(true);
	autolog("state hosts (%s)", why);
}

static void start_session(void) {
	Host *h = &hosts[cur_host];
	char err[160], pw[64];
	snprintf(pw, sizeof pw, "%s", h->pass);
	if (!pw[0] && !h->key[0]) {
		SwkbdState kb;
		swkbdInit(&kb, SWKBD_TYPE_NORMAL, 2, sizeof pw - 1);
		swkbdSetPasswordMode(&kb, SWKBD_PASSWORD_HIDE_DELAY);
		char hint[64];
		snprintf(hint, sizeof hint, "password for %s@%s", h->user, h->name);
		swkbdSetHintText(&kb, hint);
		if (swkbdInputText(&kb, pw, sizeof pw) != SWKBD_BUTTON_CONFIRM) { hang_up("cancelled."); return; }
	}
	set_status("logging in...");
	render(false);
	if (!ssh_auth(h, pw, err, sizeof err)) { memset(pw, 0, sizeof pw); term_banner(err, P_ALERT); hang_up("login failed."); return; }
	memset(pw, 0, sizeof pw);
	int cols, rows;
	term_size(&cols, &rows);
	term_reset();
	if (!ssh_shell(cols, rows, err, sizeof err)) { term_banner(err, P_ALERT); hang_up("no shell."); return; }
	state = S_SESSION;
	ui_panel = PANEL_KEYS;
	aptSetSleepAllowed(false);   // keep the line up with the lid shut
	snprintf(status, sizeof status, "%s@%s   START+SELECT hangs up", h->user, h->name);
	autolog("state session %s", h->name);
}

static void dial(int i) {
	if (i < 0 || i >= nhosts) return;
	cur_host = i;
	Host *h = &hosts[i];
	char line[160], err[160];
	snprintf(line, sizeof line, "ATDT %s ... %s:%d", h->name, h->addr, h->port);
	term_banner(line, P_TEXT);
	set_status("dialing...");
	render(false);
	autolog("dial %s", h->name);
	int r = ssh_open(h, err, sizeof err, fp, sizeof fp, keytype, sizeof keytype);
	if (r == HK_MATCH) { start_session(); return; }
	if (r == HK_NEW) {
		term_banner("first contact. the host key is:", P_AMBER);
		snprintf(line, sizeof line, "  %s %s", keytype, fp);
		term_banner(line, P_HI);
		term_banner("A: trust it and log in   B: hang up", P_AMBER);
		state = S_KEYPROMPT;
		set_status("A trust / B hang up");
		autolog("state keyprompt %s", fp);
		return;
	}
	term_banner(err, P_ALERT);
	autolog("dial failed: %s", err);
	hang_up(r == HK_CHANGED ? "refused." : "no connection.");
}

// ---- autopilot: sdmc:/3ds/gibson-pocket/auto.txt drives the same paths as the buttons and the touch screen
static char **auto_lines;
static int auto_n, auto_at;
static u64 auto_wait_until, auto_deadline;

static void auto_load(void) {
	FILE *f = fopen(GP_DIR "/auto.txt", "r");
	if (!f) return;
	char line[256];
	while (fgets(line, sizeof line, f)) {
		line[strcspn(line, "\r\n")] = 0;
		if (!line[0] || line[0] == '#') continue;
		auto_lines = realloc(auto_lines, sizeof(char *) * (auto_n + 1));
		auto_lines[auto_n++] = strdup(line);
	}
	fclose(f);
	remove(GP_DIR "/auto.txt");   // one run only: a forgotten script can't trust host keys on a later start
	autolog_f = fopen(GP_DIR "/log.txt", "w");
	autolog("autopilot %d lines", auto_n);
}

static void type_text(const char *s) {
	for (; *s; s++) {
		if (*s == '\\' && s[1]) {
			s++;
			if (*s == 'r' || *s == 'n') ui_press("Enter");
			else if (*s == 'e') ui_press("Esc");
			else if (*s == 't') ui_press("Tab");
			else { char c[2] = { *s, 0 }; ui_press(c); }
			continue;
		}
		char c[2] = { *s, 0 };
		ui_press(c);
	}
}

static bool zoom_toggle(void);
static bool quit_now;

static void auto_step(void) {
	if (auto_at >= auto_n) return;
	u64 now = osGetTime();
	if (now < auto_wait_until) return;
	char *l = auto_lines[auto_at], arg[200] = "";
	char cmd[32] = "";
	sscanf(l, "%31s", cmd);
	if (strlen(l) > strlen(cmd)) snprintf(arg, sizeof arg, "%s", l + strlen(cmd) + 1);   // keeps spaces
	if (!strcmp(cmd, "waitfor")) {   // the visible screen holds the text, or 20 s pass
		if (!auto_deadline) auto_deadline = now + 20000;
		if (!term_contains(arg)) {
			if (now < auto_deadline) return;
			autolog("timeout waitfor %s", arg);
		}
		auto_deadline = 0;
	} else if (!strcmp(cmd, "waitstate")) {
		if (!auto_deadline) auto_deadline = now + 30000;
		int want = !strcmp(arg, "session") ? S_SESSION : !strcmp(arg, "keyprompt") ? S_KEYPROMPT : S_HOSTS;
		if (state != want) {
			if (now < auto_deadline) return;
			autolog("timeout waitstate %s", arg);
		}
		auto_deadline = 0;
	} else if (!strcmp(cmd, "wait")) auto_wait_until = now + atoi(arg);
	else if (!strcmp(cmd, "dial")) {
		for (int i = 0; i < nhosts; i++) if (!strcmp(hosts[i].name, arg)) { auto_at++; dial(i); return; }
		autolog("failed: no host %s", arg);
	} else if (!strcmp(cmd, "button")) {   // A or B at the host key prompt
		if (state == S_KEYPROMPT) {
			if (arg[0] == 'A') { if (ssh_trust()) start_session(); else hang_up("couldn't save known_hosts."); }
			else hang_up("hung up.");
		}
	} else if (!strcmp(cmd, "type")) type_text(arg);
	else if (!strcmp(cmd, "key")) { if (!ui_press(arg)) autolog("failed: no key %s", arg); }
	else if (!strcmp(cmd, "ctrl")) {   // hold L (Ctrl) and tap a key: "ctrl c" is L+C
		held_ctrl = true; ui_press(arg); held_ctrl = false;
	} else if (!strcmp(cmd, "zoom")) zoom_toggle();
	else if (!strcmp(cmd, "panel")) { int p = ui_panel_by_name(arg); if (p >= 0) ui_panel = p; }
	else if (!strcmp(cmd, "nyx")) ui_nyx_say();
	else if (!strcmp(cmd, "scroll")) term_scroll(atoi(arg));
	else if (!strcmp(cmd, "shot")) { dump_shot(arg); autolog("shot %s", arg); auto_wait_until = now + 300; }
	else if (!strcmp(cmd, "screen")) {   // dump the visible screen into the log (proof for text checks)
		static char buf[80 * 30 * 3 + 64];
		term_last_screen(buf, sizeof buf);
		autolog("screen begin");
		for (char *p = buf, *e; *p; p = e + 1) { e = strchr(p, '\n'); if (!e) break; *e = 0; autolog("| %s", p); }
		autolog("screen end");
	} else if (!strcmp(cmd, "log")) autolog("%s", arg);
	else if (!strcmp(cmd, "quit")) { autolog("quit"); quit_now = true; }
	auto_at++;
}

static bool zoom_toggle(void) {
	term_set_zoom(!term_zoomed());
	int c, r;
	term_size(&c, &r);
	if (state == S_SESSION) ssh_resize(c, r);
	autolog("zoom %dx%d", c, r);
	return true;
}

static u64 last_rx;
static void feed_cb(const char *b, size_t n) { term_feed(b, n); last_rx = osGetTime(); }

int main(void) {
	gfxInitDefault();
	osSetSpeedupEnable(true);
	psInit();
	ptmuInit();
	gspLcdInit();
	u32 *socbuf = memalign(0x1000, 0x100000);
	socInit(socbuf, 0x100000);
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C2D_Init(8192);
	C2D_Prepare();
	C2D_SetTintMode(C2D_TintMult);   // the glyph atlas is white: multiply gives exactly the palette color
	top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
	bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
	beta_init("gibson-pocket");
	mkdir("sdmc:/3ds", 0777);
	mkdir(GP_DIR, 0777);
	srand(time(NULL));
	font_init();
	city_init();
	ui_init();
	term_init(out_cb, NULL);
	load_hosts();
	auto_load();
	term_banner("GIBSON POCKET 0.1 // ph0sphor labs", P_AMBER);
	term_banner("pick a box on HOSTS (bottom screen).", P_DIM);
	beta_log("libssh2 %s", libssh2_version(0));
	ui_nyx_say();

	u64 last_key = 0, next_nyx = osGetTime() + 60000, next_city = 0;
	bool blink = true, lid_open = true;
	int frame = 0;
	while (aptMainLoop() && !quit_now) {
		hidScanInput();
		u32 down = hidKeysDown(), held = hidKeysHeld();
		u64 now = osGetTime();
		held_ctrl = held & KEY_L;
		held_shift = held & KEY_R;
		bool dirty = false;
		if ((down & (KEY_L | KEY_R)) && (held & KEY_L) && (held & KEY_R)) { zoom_toggle(); dirty = true; }
		if ((held & KEY_START) && (held & KEY_SELECT) && state == S_SESSION) hang_up("hung up.");
		else if ((down & KEY_START) && state != S_SESSION && !auto_n) break;

		if (state == S_KEYPROMPT) {
			if (down & KEY_A) { if (ssh_trust()) start_session(); else hang_up("couldn't save known_hosts."); }
			else if (down & KEY_B) hang_up("hung up.");
		} else if (state == S_SESSION) {
			static const struct { u32 key; const char *label; } btn[] = { { KEY_DUP, "Up" }, { KEY_DDOWN, "Down" },
				{ KEY_DLEFT, "Left" }, { KEY_DRIGHT, "Right" }, { KEY_A, "Enter" }, { KEY_B, "Bksp" }, { KEY_X, "Tab" },
				{ KEY_Y, "Esc" } };
			for (unsigned i = 0; i < sizeof btn / sizeof *btn; i++)
				if (down & btn[i].key) { ui_press(btn[i].label); last_key = now; }
			if (held & KEY_CPAD_UP) { if (frame % 3 == 0) term_scroll(1); }
			else if (held & KEY_CPAD_DOWN) { if (frame % 3 == 0) term_scroll(-1); }
		}
		if (down & KEY_TOUCH) {
			touchPosition t;
			hidTouchRead(&t);
			int pick = ui_touch(t.px, t.py, hosts, nhosts);
			last_key = now;
			if (pick >= 0 && state == S_HOSTS) dial(pick);
		}
		auto_step();
		if (state == S_SESSION && ssh_pump(feed_cb) < 0) hang_up("connection closed.");
		if (state == S_SESSION && now >= next_nyx) { ui_nyx_say(); next_nyx = now + 45000 + rand() % 45000; }

		if (frame % 30 == 0) {   // lid shut in a session: backlights off, the line stays up
			u8 shell = 1;
			if (R_SUCCEEDED(PTMU_GetShellState(&shell)) && (bool)shell != lid_open) {
				lid_open = shell;
				if (!lid_open && state == S_SESSION) GSPLCD_PowerOffAllBacklights();
				if (lid_open) GSPLCD_PowerOnAllBacklights();
				beta_log("lid %s", lid_open ? "open" : "shut");
			}
		}
		// the city holds still while text prints, drifts again 2 s after the last byte, at most 15 fps
		if (now - last_rx > 2000 && now >= next_city) { city_step(0.067f); next_city = now + 67; dirty = true; }   // 1 degree a second
		bool b = now - last_key < 500 || (now / 530) % 2 == 0;
		if (b != blink) { blink = b; dirty = true; }
		if (term_take_dirty()) dirty = true;
		if (ui_take_dirty()) dirty = true;
		if (dirty && lid_open) render(blink);
		else gspWaitForVBlank();
		beta_frame();
		frame++;
	}
	ssh_close();
	beta_close();
	if (autolog_f) fclose(autolog_f);
	libssh2_exit();
	C2D_Fini();
	C3D_Fini();
	socExit();
	gspLcdExit();
	ptmuExit();
	psExit();
	gfxExit();
	return 0;
}
