# GIBSON POCKET

## What it is

A real SSH terminal for the New 3DS, in [GIBSON](https://github.com/sp00nznet/gibson)'s skin: green text on
black over one slow wireframe city on the top screen, and a touch keyboard on the bottom that folds away into
live panels for the remote box (SPECS, NET), your saved hosts (HOSTS) and NYX, the sysop. It is the pocket sibling
of GIBSON and reports to it. A free tool, not sold.

Notes and plan: game-ideas [`ideas/3ds.md`](https://github.com/sp00nznet/game-ideas/blob/main/ideas/3ds.md), row 35
("GIBSON, pocket").

## Status

**0.1.1, first usable (alpha).** In Azahar 2126.2 it connects to a real OpenSSH 10 server
(the lab's Debian 13 VM): it checks and saves the host key, logs in with a password, and runs bash, htop, vim, less
and tmux correctly. The touch keyboard, D-pad, L = Ctrl and R = Shift all work, and so does the L+R zoom (the
server sees the resize). SPECS and NET update live, and the app goes back to HOSTS when the session ends. Proven by
`tools/azahar_run.py` (below).

**Not yet run on real hardware.** The lid-shut behavior (sleep held off, backlights off) is written but unproven,
because Azahar has no lid. Key auth from an SD-card file is written but hasn't been tested end to end. Not in this
build: generating a key on the console, NYX chat with a local model (canned lines only), dial/scan/nfo/red alert,
and scrollback search. See [ROADMAP.md](ROADMAP.md).

## Screenshots

Real captures, taken from the console's own framebuffer in Azahar against the lab's sshd (top screen over bottom):

| htop, KEYS | htop, SPECS | htop, NET |
|---|---|---|
| ![htop](docs/screenshots/htop.png) | ![specs](docs/screenshots/specs.png) | ![net](docs/screenshots/net.png) |
| **vim** | **after `:wq`** (alternate screen restored) | **less** |
| ![vim](docs/screenshots/vim.png) | ![after vim](docs/screenshots/after-vim.png) | ![less](docs/screenshots/less.png) |
| **first contact** (host key) | **a changed key, refused** | **L+R zoom: 66x24** |
| ![hostkey](docs/screenshots/hostkey.png) | ![refused](docs/screenshots/refused.png) | ![zoom](docs/screenshots/zoom66.png) |

## Getting Started

### Quick start (on the console)

1. You need a New 3DS or New 2DS XL running homebrew (Luma3DS plus the Homebrew Launcher), and Wi-Fi.
2. If you have PULLDOWN (shelf-3ds), open it and pick **gibson-pocket**. Otherwise copy `gibson-pocket.3dsx` from
   the builds folder (`https://builds.example.net:8443/builds/gibson-pocket-3ds/`) to `sdmc:/3ds/` on the SD card.
3. Start it from the Homebrew Launcher. The first run writes `sdmc:/3ds/gibson-pocket/hosts.cfg` with one example line.
4. Edit `hosts.cfg` on the SD card (or over FTP) so it lists your own boxes (format below).
5. Start it again, tap a host on **HOSTS**, check the fingerprint it shows against your server
   (`ssh-keygen -lf /etc/ssh/ssh_host_ecdsa_key.pub`), and press **A** to trust it. Type the password when the
   system keyboard asks.

### Step by step (building it yourself)

1. Prerequisites: Docker (any recent version) and git. Nothing else: the toolchain is the `devkitpro/devkitarm`
   image (devkitARM, libctru, citro2d/citro3d, and the `3ds-mbedtls` 2.28 portlib).
2. `git clone --recursive https://github.com/sp00nznet/gibson-pocket-3ds` (or `git submodule update --init`
   afterwards). This pulls in libssh2 1.11.1 and libvterm.
3. `NOPUB=1 ./build.sh` builds `gibson-pocket.3dsx` (about 1 MB) in the container. A plain `./build.sh` also copies
   it to `F:/builds/gibson-pocket-3ds/<version>/` and to the PULLDOWN share (`/y/releases/3ds/gibson-pocket/`).
4. Try it in Azahar: open `gibson-pocket.3dsx`, or run `python tools/azahar_run.py title`.

Trip-ups: a clone without `--recursive` fails at `make deps` (the submodules are empty). If Azahar says "OpenGL
not available" (a locked or remote desktop), set `AZAHAR_API=0` for the runner. That switches it to the software
renderer, which matches the hardware's colors. Avoid Vulkan (`2`) for screenshots: Azahar 2126.2's Vulkan renderer draws
citro2d's tinted glyphs as white.

## Usage

**hosts.cfg** (`sdmc:/3ds/gibson-pocket/hosts.cfg`), one host per line:

    # name  address  port  user  [key=<file in this folder>]  [pass=<password>]
    pihole  192.168.1.10   22  pi
    nas     nas.lan      2222  admin  key=pocket

- Leave `pass=` out and it asks each time. A password in this file sits in plain text on the SD card.
- Keys: mbedtls reads **PEM** keys only, so make one with `ssh-keygen -m PEM -t rsa -f pocket`. Copy `pocket` to
  `sdmc:/3ds/gibson-pocket/`, add `pocket.pub` to the server's `authorized_keys`, and put `key=pocket` on the line.
  ed25519 keys don't work (the mbedtls backend has no ed25519). Anyone who has the SD card has the key.
- Host keys are kept in `sdmc:/3ds/gibson-pocket/known_hosts` (OpenSSH format). A key that changes is refused.
  If the change is expected, delete that host's line.

**Controls** in a session:

| | |
|---|---|
| touch keyboard | everything, including Esc, Tab, Ctrl, Alt, F1-F12 and the arrows. Ctrl/Alt/Shift latch for one key |
| Sym | the arrows become Home, PgUp, PgDn, End |
| D-pad | arrows |
| L / R (held) | Ctrl / Shift: **L + tap c** is Ctrl+C |
| L + R | zoom: 80x30 (5x8 font) or 66x24 (6x10); the server is told the new size |
| A / B / X / Y | Enter / Backspace / Tab / Esc |
| circle pad up/down | scrollback (1000 lines) |
| START + SELECT | hang up |
| toggle strip | KEYS, SPECS (CPU, memory, disk, uptime, load), NET (this session's traffic and round trip, the remote interfaces), HOSTS, NYX |

SPECS and NET come from a second SSH exec channel every 2 s (`/proc/loadavg`, `/proc/meminfo`, `df`, `/proc/net/dev`,
`/proc/stat`), so they need a Linux server. With the lid shut in a session the console doesn't sleep and the
backlights go off, so the link stays up (unproven on hardware). Logs go to `sdmc:/3ds/beta/logs/gibson-pocket/`
(BETA LINE), and PULLDOWN uploads them.

**Proof runs** (Windows, Azahar 2126.2 at `F:/tools/azahar`, a test user on an sshd):

    python tools/azahar_run.py firstusable --host <ip> --user <user> --pwfile <file>   # host key, htop, vim, less, tmux, Ctrl+C, zoom, panels, exit
    python tools/azahar_run.py badkey  --host <ip> --user <user>   # a changed host key is refused
    python tools/azahar_run.py badpass --host <ip> --user <user>   # a wrong password goes back to HOSTS
    python tools/azahar_run.py noanswer                            # a host that doesn't answer gives up after 8 s

Each one writes `auto.txt` into the emulator's SD card, and the app's autopilot drives the same code paths as the
buttons and the touch screen. Screenshots go to `docs/screenshots/`. Each prints PASS or FAIL.

## Building from source

See Step by step above. The layout:

- `source/`: the app (C). `main.c` (states, input, autopilot), `term.c` (libvterm, scrollback, colors), `ssh.c`
  (libssh2), `ui.c` (keyboard and panels), `city.c` (the wireframe), `font.c` (BDF fonts to a GPU atlas),
  `betaline.h` (copied unchanged from shelf-3ds).
- `third_party/libssh2-src`, `third_party/libvterm-src`: submodules. `third_party/libssh2-3ds`,
  `third_party/libvterm-3ds`: small Makefiles that build them as static libs for the 3DS (the pattern of shelf-3ds's
  `third_party/libnfs-3ds`).
- `data/`: the misc-fixed 5x8 and 6x10 BDF fonts (public domain), parsed at startup.

## License

MIT, see [LICENSE](LICENSE). Linked libraries and their licenses are listed in [PROVENANCE.md](PROVENANCE.md); their notices are in [THIRD_PARTY.md](THIRD_PARTY.md). No GPL code.
