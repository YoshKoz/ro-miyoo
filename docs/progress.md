# Progress log

One entry per working step: milestone, status, and the evidence (command output
or measured number) that proves it. Every "DONE" has a real command output
behind it. If something cannot be measured (e.g. the device is unreachable) it
is marked BLOCKED with the reason and work continues.

## M0 — Toolchain  [DONE]

Goal: GCC 8.3 armv7 hard-float + sysroot; build the SDL2 Miyoo port +
SDL2_image / SDL2_mixer / SDL2_ttf + zlib + an ogg/mp3 decoder. Gate = an ARM
hello-world SDL2 binary whose `file` shows `ELF 32-bit LSB, ARM, EABI5,
hard-float`.

### Environment
- Host: Windows (PowerShell). **Docker is not installed** on the host, so the
  canonical `toolchain/Dockerfile` could not be executed. The identical build
  was instead run under **WSL (Arch)** against the prebuilt Miyoo toolchain at
  `/opt/miyoomini-toolchain/`.
- Compiler: `arm-linux-gnueabihf-gcc (GNU Toolchain for the A-profile
  Architecture 8.3-2019.03 (arm-rel-8.36)) 8.3.0`.
- Sysroot: `/opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot`
  (device codec shared libs present: libz, libpng16, libjpeg, libtiff, libogg,
  libvorbis, libfreetype, libharfbuzz, libmp3lame).

### What was built (static, in /tmp/sdlc/install/lib)
| lib | bytes | notes |
|-----|-------|-------|
| libSDL2.a | 7,337,482 | mini video + audio drivers, static |
| libSDL2_image.a | 159,054 | PNG via vendored stb_image (no libpng) |
| libSDL2_mixer.a | 254,658 | MP3 via dr_mp3 + OGG via vendored stb_vorbis |
| libSDL2_ttf.a | 61,040 | Freetype (shared, from sysroot) |
| libjson-c.a | 97,846 | static, required by SDL2 |

- zlib: use the device shared `libz.so.1.3.2` (no build needed).
- OGG/MP3: self-contained in libSDL2_mixer.a (stb_vorbis + dr_mp3) — no
  separate libogg/libvorbis runtime dependency.

### SDL2 family sources
- SDL2 (Miyoo mini port): https://github.com/steward-fu/sdl2 @ 0631abc8
- SDL2_image 2.8.1, SDL2_mixer 2.6.3, SDL2_ttf 2.20.2: libsdl-org releases
  (tarballs in `steward/sdl2/dependency/`).

### Gate evidence
`/tmp/hello` (SDL2 only):
```
$ file /tmp/hello
/tmp/hello: ELF 32-bit LSB executable, ARM, EABI5 version 1 (SYSV),
  dynamically linked, interpreter /lib/ld-linux-armhf.so.3
```
`/tmp/fulltest` (full SDL2 family: SDL2 + image + mixer + ttf):
```
$ file /tmp/fulltest
/tmp/fulltest: ELF 32-bit LSB executable, ARM, EABI5 version 1 (SYSV),
  dynamically linked, interpreter /lib/ld-linux-armhf.so.3
```
NEEDED (fulltest) = device-provided shared libs only:
libmi_gfx.so, libmi_sys.so, libmi_common.so, libmi_ao.so, libshmvar.so,
libEGL.so, libGLESv2.so, libfreetype.so.6, libm.so.6, libpthread.so.0,
libdl.so.2, librt.so.1, libc.so.6, ld-linux-armhf.so.3.
No undefined SDL_/IMG_/Mix_/TTF_ symbols (all statically linked).

**M0 gate: PASS.**

### Commits
- `f6b01c0` M0: cross toolchain + static SDL2 family, gate ELF passes
- `fa9a714` Add GPLv3 LICENSE

### Notes / open items
- The mini video driver (`SDL_video_mini.c`) hard-wires GL context setup, so a
  pure 2D app still links `libEGL.so` + `libGLESv2.so` at link time. On device
  the OS provides small hardware-backed EGL/GLES; the prebuilt swiftshader
  copies (21.7 MB) are only for PC link-time. Deferred to M3: whether to patch
  `SDL_video_mini.c` to make GL optional.
- harfbuzz (better Korean text shaping) was left OFF for SDL2_ttf to minimize
  deps; can be enabled later if M5 text needs it.

## M1 — Device measurements  [pending]
## M2 — PC asset pipeline  [pending]
## M3 — Engine core  [pending]
## M4 — Combat / stats  [pending]
## M5 — Content slice  [pending]
## M6 — Polish  [pending]
