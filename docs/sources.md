# Sources

Every format, flag, and formula used in this project cites its source here
(file path or URL). Nothing is used from memory without a recorded source.

## Toolchain / SDL2 family (M0)
- Miyoo Mini Plus cross toolchain (GCC 8.3, armv7-a hard-float, EABI5):
  prebuilt at `/opt/miyoomini-toolchain/` (tarball
  `C:\Development\Miyoo\toolchain\miyoomini-toolchain.tar.xz`, 278,961,424
  bytes). Compiler: `arm-linux-gnueabihf-gcc (GNU Toolchain for the A-profile
  Architecture 8.3-2019.03 (arm-rel-8.36)) 8.3.0`.
- SDL2 (Miyoo mini video/audio port): https://github.com/steward-fu/sdl2 @
  0631abc8e8916db6f9bc7e2afd0c22913d092a29 (2026-04-19). Mini drivers:
  `src/video/mini/SDL_video_mini.c`, `src/audio/mini/`.
- SDL2_image 2.8.1: https://github.com/libsdl-org/SDL2_image (tag 2.8.1).
  PNG decode via vendored stb_image (`SDL2IMAGE_BACKEND_STB=ON`).
- SDL2_mixer 2.6.3: https://github.com/libsdl-org/SDL2_mixer (tag 2.6.3).
  MP3 via vendored dr_mp3 (`SDL2MIXER_MP3_DRMP3`), OGG Vorbis via vendored
  stb_vorbis (`SDL2MIXER_VORBIS=STB`).
- SDL2_ttf 2.20.2: https://github.com/libsdl-org/SDL2_ttf (tag 2.20.2).
  Freetype (system, from sysroot). harfbuzz OFF.
- json-c 0.15: https://github.com/json-c/json-c (static; required by SDL2).
- MI GFX SDK shared libs: `steward/mini/lib/` (libmi_gfx.so, libmi_sys.so,
  libmi_common.so, libmi_ao.so, libshmvar.so, libssgfx.so).
- EGL/GLES link-time stubs (PC only): `steward/prebuilt/640x480/`
  (libEGL.so, libGLESv2.so — swiftshader, 21.7 MB).

## Game rules / formulas (M4 — to be filled)
- rAthena (GPL-3) pre-renewal source — each formula cites file + function.

## Asset formats (M2 — to be filled)
- GRF (.grf) v0x200/0x300, .spr/.act, .rsw/.gnd/.gat — to be cited.
