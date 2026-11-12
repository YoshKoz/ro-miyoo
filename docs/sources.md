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

## Map decor (tools/ro_decor.py)
- RSM (GRSM v1.4) layout, as parsed by `tools/ro_decor.py`: header (anim length, shade type, alpha byte, 16 reserved),
  40-byte texture names, then per node: names, texture ids, 3x3 offset matrix + offset, pos, rotation axis/angle,
  scale, vertices, texcoords (colour u32 + u, v), faces (3 vertex ids, 3 texcoord ids, texture id, two-sided,
  smooth group), then keyframes. Checked by parsing the 7 nature models of prt_fild08 to their last byte.
- RSW v2.1 model records of the 0x300 client are 252 bytes: type i, name[40], anim type i, speed f, block i,
  file[80], node[80], pos/rot/scale 3f each. The public spec says 40-byte names; this client does not.
  Found by dumping a record; 570 models parse and match the manifest. Not independently confirmed beyond this map.
- RSW -> GAT cell: `gat_x = gnd_w + x/5`, `gat_y = gnd_h - z/5`. Verified: of the 8 sign/axis-order variants only this
  one puts tree centres on dark lightmap cells (mean luminance 165 vs 226 map-wide).
