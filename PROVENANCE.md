# Provenance

Everything in this repo, where it came from, and its license. No GPL or LGPL code is linked.

## Linked into the .3dsx

| Library | Version | License | How it gets here |
|---|---|---|---|
| libssh2 | tag `libssh2-1.11.1` (a312b433) | BSD-3-Clause | submodule `third_party/libssh2-src`; built by `third_party/libssh2-3ds/Makefile` with our `libssh2_config.h` and a 4-line `sys/uio.h` shim |
| libvterm | neovim/libvterm mirror @ 934bc2f (2025-11-20) | MIT (Paul Evans) | submodule `third_party/libvterm-src`; built by `third_party/libvterm-3ds/Makefile` |
| mbedtls | 2.28.8 (devkitPro `3ds-mbedtls`) | Apache-2.0 | the devkitarm image's portlib, linked statically |
| libctru | devkitarm image | zlib | toolchain |
| citro2d, citro3d | devkitarm image | zlib | toolchain |
| newlib / libgcc | devkitARM | BSD-style / GCC runtime exception | toolchain |

mpg123 (LGPL) and every other portlib aren't linked (see `factory/notebook/license-devkitpro-3ds.md`).

## Data

| File | Source | License | SHA-256 |
|---|---|---|---|
| `data/font5x8.bdf` | X11 misc-fixed `5x8.bdf`, [xorg/font/misc-misc](https://gitlab.freedesktop.org/xorg/font/misc-misc) @ c4e2af05 (Markus Kuhn's ucs-fonts) | public domain ("Public domain font. Share and enjoy.") | 72dbfa5359a1f327ce87b9db6371bdc98c057619605532c0010550ac76b08a35 |
| `data/font6x10.bdf` | X11 misc-fixed `6x10.bdf`, same repo and commit | public domain | 99abf27fa2ca5a5171cad3df13aed2d4c55e73698cb141981b3e2268c733f64c |

## Ours

- All of `source/` except `betaline.h` is new code in this repo (MIT). `source/betaline.h` is copied unchanged from
  shelf-3ds@bc2bd2b (ours).
- The six colors, the NYX lines and the toys' look come from too-many-packets `scripts/gibson.gd` and
  sp00nznet/gibson (both ours, MIT).
- The wireframe city is drawn in code. There are no image, audio or model assets.
- `common.mk` is shelf-3ds's copy of the devkitPro 3DS application template Makefile (examples/3ds/templates), with a
  `.bdf` data rule added.
- `build.sh` follows ashcombe-3ds/build.sh (ours). `tools/azahar_run.py` follows ashcombe-3ds/tools/azahar_run.py (ours).

## Read for facts only, no code taken

DSSH (no stated license), 3dssh (no license) and budgieSSH (GPL-3) are other 3DS SSH clients. None of their code
is in this repo. The facts used were the limits of libssh2 on mbedtls 2.28: no ed25519, and PEM keys only.
