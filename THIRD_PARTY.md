# Third-party software

GIBSON POCKET's own code is ours, MIT (LICENSE). libssh2 and libvterm are built from git submodules;
the rest are linked statically by devkitARM from the installed toolchain and portlibs (see PROVENANCE.md).
Ship this file and LICENSES/ next to any .3dsx handed to anyone outside the two devs.
Checked by legal on 2026-12-01 (notebook `license-devkitpro-3ds.md`).

| Library | License | Notes |
|---|---|---|
| [libssh2](https://libssh2.org) 1.11.1 | BSD-3-Clause | SSH; notice below |
| [libvterm](https://www.leonerd.org.uk/code/libvterm/) (neovim/libvterm @ 934bc2f) | MIT | terminal emulation; notice below |
| [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 2.28.8 (devkitPro `3ds-mbedtls`) | Apache-2.0 (taken under Apache; upstream is Apache-2.0 OR GPL-2.0-or-later) | crypto for libssh2; unmodified; full text in `LICENSES/Apache-2.0.txt` |
| [libctru](https://github.com/devkitPro/libctru), [citro2d](https://github.com/devkitPro/citro2d), [citro3d](https://github.com/devkitPro/citro3d) | zlib | 3DS system, graphics |
| newlib (devkitARM's C library) | BSD-style (`COPYING.NEWLIB`) | paste its notices from `$DEVKITPRO` / [COPYING.NEWLIB](https://github.com/mirror/newlib-cygwin/blob/master/COPYING.NEWLIB) before the first outside copy |
| libgcc | GPL-3.0 with the GCC Runtime Library Exception | linking doesn't make the app GPL |
| X11 misc-fixed 5x8, 6x10 fonts | public domain ("Public domain font.  Share and enjoy.") | `data/*.bdf` |

## libssh2

Copyright (C) 2004-2007 Sara Golemon <sarag@libssh2.org>
Copyright (C) 2005,2006 Mikhail Gusarov <dottedmag@dottedmag.net>
Copyright (C) 2006-2007 The Written Word, Inc.
Copyright (C) 2007 Eli Fant <elifantu@mail.ru>
Copyright (C) 2009-2023 Daniel Stenberg
Copyright (C) 2008, 2009 Simon Josefsson
Copyright (C) 2000 Markus Friedl
Copyright (C) 2015 Microsoft Corp.
All rights reserved.

Redistribution and use in source and binary forms,
with or without modification, are permitted provided
that the following conditions are met:

  Redistributions of source code must retain the above
  copyright notice, this list of conditions and the
  following disclaimer.

  Redistributions in binary form must reproduce the above
  copyright notice, this list of conditions and the following
  disclaimer in the documentation and/or other materials
  provided with the distribution.

  Neither the name of the copyright holder nor the names
  of any other contributors may be used to endorse or
  promote products derived from this software without
  specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING,
BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING
NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE
USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY
OF SUCH DAMAGE.


## libvterm



The MIT License

Copyright (c) 2008 Paul Evans <leonerd@leonerd.org.uk>

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
