# GIBSON POCKET asset bible

Pocket sibling of `tools/gibson` and of too-many-packets `scripts/gibson.gd` (GIBSON 0.9 skin).
Look: green-on-black textmode over one slow wireframe city. No music/SFX. No third-party art.

## 1. Visual spec (2026-12-01)

Palette, six colors, nothing else on screen:
BG 0a0f0c | TEXT 7fe08a | DIM 2e5a36 | AMBER e0b84a | ALERT e04a3a | HI e8efe6

Fonts: X11 misc-fixed 5x8 (80x30 on 400x240, default) and 6x10 (66x24, zoom). Public domain.
Bottom screen UI always 5x8. No antialiasing, no scaling.

### Top screen 400x240
- City: DIM 2e5a36 lines at alpha 0.45 over BG (composited ~1a2f20). Never above text. ⚑
- Geometry: 7x7 grid of boxes, 49 buildings, 4-unit footprint, 2-unit streets, heights 3-18 (fixed seed 0x6B1B50).
  Draw outlines only: 4 vertical edges + roof square. Ground grid every 6 units, 40% of city alpha.
- Camera: height 9, 30 units from center, pitch -12 deg, FOV 60. Fog: alpha fades linearly to 0 at 70 units.
- Idle: orbit yaw 1 deg/s (full turn 6 min). Freeze the instant a byte arrives; resume 2.0 s after last output.
  Redraw city only when it moves (idle max 15 fps); text layer independent.
- ANSI 16: default fg TEXT, default bg BG (transparent over city).
  0 black BG | 1 red ALERT | 2 green TEXT | 3 yellow AMBER | 4 blue DIM | 5 magenta ALERT | 6 cyan TEXT | 7 white TEXT
  8 brblack DIM | 9 ALERT | 10 HI | 11 AMBER | 12 TEXT | 13 AMBER | 14 HI | 15 HI.
  Bold = bright variant (2->10 etc.), no bold font. Dim/faint = DIM. Reverse = swap fg/bg.
- 256 cube and truecolor: tint, never pass through. Luma L (0-1): L<0.12 BG, <0.35 DIM, <0.75 TEXT, else HI;
  except saturated (chroma>0.25) red-hue (330-30 deg) -> ALERT, yellow/orange (30-75) -> AMBER. Grays 232-255 by same luma rule.
- Cursor: solid block, TEXT at 100%, char under it drawn in BG. Blink 530 ms on / 530 ms off; stays solid while typing, blink restarts 500 ms after last key. Unfocused/disconnected: hollow DIM box.

### Bottom screen 320x240
- Toggle strip: top, 16 px tall, 5 tabs x 64 px: KEYS SPECS NET HOSTS NYX (centered 5x8).
  Active: TEXT fill, label BG. Inactive: BG fill, label DIM, 1 px DIM divider. 1 px DIM line under strip.
- KEYS (area y 16-239). Key stride 20x26 px, drawn 19x24 (1 px gap). Widths below are stride. x starts at 4. Rows (y start):
  - y 24: Esc F1-F12 (13 keys, stride 24x20, drawn 23x18) = 312 px
  - y 46: ` 1 2 3 4 5 6 7 8 9 0 - = Bksp(36)
  - y 72: Tab(28) q w e r t y u i o p [ ] \(24)
  - y 98: Ctrl(34) a s d f g h j k l ; ' Enter(46)
  - y 124: Shift(44) z x c v b n m , . / Shift(36)
  - y 150: Alt(30) Sym(30) Space(160) Left Up Down Right (24 each)
  - Letter keys 20x24, x start 4. Unused y 176-239: status line (host, latency, 5x8 DIM) at y 228.
  Key face: 1 px DIM outline, label TEXT. Modifiers latched: TEXT fill, label BG. Pressed: HI fill, label BG, 1 px down offset, 80 ms min. Shift shows uppercase legends.
- Panels SPECS/NET/HOSTS/NYX: 5x8, 64 cols x 28 rows inside 4 px margin. Header line AMBER, labels DIM, values TEXT, warnings ALERT, selection = TEXT bar label BG. HOSTS: one host per row, tap row 16 px tall (two text lines: name TEXT, user@addr DIM). NYX: messages TEXT prefixed "NYX>" in AMBER, newest bottom, no glitch effects.

## Gates
- Palette check: every pixel of a screenshot is one of the six colors or a city blend of DIM over BG.
- Flash: ALERT flashes <= 2.5 Hz (as gibson.gd FLASH).

- **No #ffffff anywhere** (2026-12-01): HI is e8efe6. Pure white in a capture means the glyph tint broke (or the
  capture came from Azahar Vulkan, which draws tinted glyphs white; capture with the software renderer).
