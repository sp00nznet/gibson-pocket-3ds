# Changelog

## [Unreleased]

### Changed
- Tagged releases are full releases, not prereleases: 0.1.2 runs on a real console.

## [0.1.2] - 2026-12-05

### Added
- GitHub Actions builds the .3dsx on every push and PR. A `v*` tag publishes a release zip containing the .3dsx,
  the example hosts.cfg and the license notices.
- `LICENSES/COPYING.NEWLIB` (newlib's notices, needed for binary releases).

### Changed
- The first-run hosts.cfg example is a generic `mybox 192.168.1.10 22 pi`.
- `azahar_run.py badkey` makes its own throwaway key instead of scanning a second host.

## [0.1.1] - 2026-12-01

### Fixed
- Glyphs use citro2d's multiply tint (`C2D_TintMult`), so they come out in exactly the palette color.
- The city no longer runs behind a character: every cell holding one gets a BG rect (art director's sign-off).
- The autopilot script is deleted after it's read, so a forgotten `auto.txt` can't trust host keys on a later start.
- The status line says START+SELECT hangs up.

### Changed
- Screenshots re-captured on Azahar's software renderer (Vulkan shows tinted glyphs as white).

## [0.1.0] - 2026-12-01

First usable.

### Added
- SSH over libssh2 1.11.1 on mbedtls 2.28: connects with an 8 s timeout. On first connect it shows the host key's
  SHA256 fingerprint and saves the key to `sdmc:/3ds/gibson-pocket/known_hosts`. A changed key is refused.
  Password auth (from `hosts.cfg` or the system keyboard) and PEM key auth. Keepalive every 30 s.
- Terminal emulation by libvterm: xterm-256color, alternate screen, cursor keys and resize. Proven in Azahar with
  bash, htop, vim, less and tmux. 80x30 at 5x8, and L+R zooms to 66x24 at 6x10 (sent to the server as a pty
  resize). 1000 lines of scrollback.
- Top screen: GIBSON's six colors over a still wireframe city that drifts only when the line is quiet.
- Bottom screen: a touch QWERTY with Esc, Tab, Ctrl, Alt, Sym, F1-F12 and arrows, plus D-pad = arrows, L = Ctrl and
  R = Shift. The toggle strip opens the KEYS, SPECS, NET, HOSTS and NYX panels.
- SPECS and NET, live over a second exec channel every 2 s.
- HOSTS from `sdmc:/3ds/gibson-pocket/hosts.cfg`. The first run seeds it with an example line.
- NYX: the sysop's canned lines.
- Lid shut in a session: sleep is held off and the backlights go off (not yet tried on hardware).
- BETA LINE logging, `build.sh` with the PULLDOWN publish, and `tools/azahar_run.py` proof runs (firstusable,
  badkey, badpass, noanswer).
