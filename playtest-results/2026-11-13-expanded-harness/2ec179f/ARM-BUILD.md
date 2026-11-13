# ARM build evidence for the combined candidate

Source commit: `2ec179f08ea640aa1c7a19a8477e36e3a0ccbc73` (branch
`integration/expanded-candidate-final`, merged into `main` as `5694ee0`).
The device work below used the same package for every phase.

This file records what the earlier hand-off did not: **which SDK, which
libraries and which link command produced the ARM binary**. It is build
evidence, not a claim that shops, camera or visuals are accepted.

## Toolchain

| Item | Value |
|---|---|
| Compiler | `arm-linux-gnueabihf-gcc` (GNU Toolchain for the A-profile, arm-rel-8.23) 8.2.1 20180802 |
| Prefix | `/opt/mini/bin/arm-linux-gnueabihf-` → `/home/yoshkoz/mini_extract/mini` |
| Sysroot | `/opt/mini/arm-buildroot-linux-gnueabihf/sysroot` (glibc 2.28) |
| Target flags | `-march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard` (`ARMFLAGS` in `build.sh`) |

## SDL2 family

Built from `steward-fu/sdl2` at commit `0631abc8e8916db6f9bc7e2afd0c22913d092a29`
(the commit named in `BUILD.md`) with `toolchain/build-wsl.sh`. The upstream
repository is a bundle: `sdl2/` (source), `mini/` (MI SDK headers + libs) and
`prebuilt/640x480/` (EGL/GLES stubs).

Provenance check against that commit (raw.githubusercontent.com):

| File | Result |
|---|---|
| `sdl2/src/audio/mini/SDL_audio_mini.c` | byte-identical |
| `sdl2/configure.ac` | byte-identical |
| `sdl2/src/video/mini/SDL_video_mini.c` | identical **after** the one-line `sed -i '/#include "SDL_image.h"/d'` that `build-wsl.sh` applies |

SDL2 configure (the script's own flags, Miyoo video/audio only):

```
./configure --host=arm-linux-gnueabihf --prefix=$SDLC/install \
  --disable-shared --enable-static --enable-video-mini --enable-audio-mini \
  --disable-oss --disable-alsa --disable-video-opengl --disable-video-opengles \
  --disable-video-opengles2 --disable-joystick-virtual --disable-jack --disable-power \
  --disable-ime --disable-dbus --disable-fcitx --disable-hidapi --disable-libudev \
  --disable-video-x11 --disable-video-kmsdrm --disable-video-vulkan \
  --disable-video-wayland --disable-video-dummy --disable-sndio --disable-diskaudio \
  --disable-pulseaudio --disable-dummyaudio --disable-pipewire
CFLAGS="-I$SDLC/install/include -I$SDLC/steward/mini/inc" LDFLAGS="-L$SDLC/steward/mini/lib"
```

SDL2_ttf 2.20.2, SDL2_mixer 2.6.3 and SDL2_image 2.8.1 were built from the
released tarballs by the same script (CMake, static, prefix `$SDLC/install`).
`json-c` was **not** rebuilt: the sysroot's static `libjson-c.a` was placed in
`$SDLC/install/lib` first, so the script skipped that step.

Host environment note: this shell exports `LDFLAGS=-fuse-ld=mold`, which CMake
duly passed to GCC 8.2.1 ("unrecognized command line option"). The build was run
with `env -u LDFLAGS -u CFLAGS -u CXXFLAGS`, which is the only deviation from
the plain script invocation.

Library hashes actually linked (SHA-256):

| Library | SHA-256 |
|---|---|
| `libSDL2.a` | `ee11bdc648539b14dd2e383146f605670b217748d252ec2206b96ac7fb54cec1` |
| `libSDL2_ttf.a` | `dbce57d00b7211149fb40ebc8d8dc0d433e1f30d23448a47032685eacd5cbe0f` |
| `libSDL2_mixer.a` | `e26ae9645690e0a600d728e58e99b3b3dfac89d4461f6279f691b66dc20346fb` |
| `libjson-c.a` (sysroot) | `c3b468340af979be53b13c1ea588db7514833ea1fd325e18cb888fafae55ca44` |

## Link command

Exactly `build.sh arm` with
`MIYOO_CROSS=/opt/mini/bin/arm-linux-gnueabihf-`,
`MIYOO_SYSROOT=/opt/mini/arm-buildroot-linux-gnueabihf/sysroot`,
`SDLC=<workdir>/.private/sdlc`:

```
arm-linux-gnueabihf-gcc -std=c99 -O2 -Wall -Wextra -Iengine \
  -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
  -DRO_VERSION="2ec179f" -I$SDLC/install/include \
  -I$SDLC/steward/sdl2/src/video/khronos -o build/ro_miyoo \
  engine/core.c engine/assets.c engine/atlas.c engine/soft_gfx.c engine/render.c \
  engine/ui.c engine/audio.c engine/main.c \
  $SDLC/install/lib/libSDL2_ttf.a $SDLC/install/lib/libSDL2_mixer.a $SDLC/install/lib/libSDL2.a \
  -L$SDLC/install/lib -ljson-c -L$SDLC/steward/mini/lib \
  -lmi_gfx -lmi_sys -lmi_common -lmi_ao -lshmvar \
  -L$SDLC/steward/prebuilt/640x480 -lEGL -Wl,--as-needed -lGLESv2 -Wl,--no-as-needed \
  --sysroot=$SYSROOT -L$SYSROOT/usr/lib -lfreetype -lm -lpthread -ldl -lrt
arm-linux-gnueabihf-strip build/ro_miyoo
```

Helpers, from `docs/device-harness-hardening.md`:

```
arm-linux-gnueabihf-gcc -std=gnu99 -O2 -Iengine tools/device/rod.c \
  engine/core.c engine/assets.c -lm -o <pkg>/rod
arm-linux-gnueabihf-gcc -std=gnu99 -O2 tools/device/keytap.c -o <pkg>/keytap
```

## Resulting binary

| Property | Value |
|---|---|
| SHA-256 | `023a19dc39daf428cf866be6de9a3805fde2a09e68230a0bc1bcbfe1d0e01540` |
| Size | 1,412,396 bytes (stripped) |
| `file` | ELF 32-bit LSB pie executable, ARM, EABI5, dynamically linked, interpreter `/lib/ld-linux-armhf.so.3` |
| `.comment` | `GCC: (GNU Toolchain for the A-profile Architecture 8.2-2018-08 (arm-rel-8.23)) 8.2.1 20180802` |
| `NEEDED` | `libmi_gfx.so libmi_sys.so libmi_common.so libmi_ao.so libshmvar.so libEGL.so libfreetype.so.6 libm.so.6 libpthread.so.0 libdl.so.2 librt.so.1 libc.so.6 ld-linux-armhf.so.3` |
| Telemetry markers | `map=%s yaw=%d`, `ground_submits/frame`, `ROD_OWNED_V1` (rod), `KEYTAP_OWNED_V1` (keytap) |

## Why this build differs from the installed one

The binary installed on the card identifies as `a9e8591` (3,031,532 bytes;
text 2,988,910). Ours is `2ec179f` (1,412,396 bytes; text 1,383,107). The
`NEEDED` list is identical, so the difference is in the static part, not in
the runtime contract.

Neither the installed build's SDK commit, configure flags nor link line is
recorded anywhere in the repository — that is the gap this file closes for the
candidate. The measured difference (≈1.6 MiB more `.text`) is consistent with a
fuller static link on the installed side (for example the SDL2_image family,
which `build.sh arm` does not link) but that is an inference, not a proven
cause: the installed build cannot be reproduced from the recorded information.

## How the earlier failed attempts differed

| Attempt | Result | Cause |
|---|---|---|
| sysroot SDL2 2.0.16 from `/opt/mini` | link error | `undefined reference to SDL_GetTicks64` (added in SDL 2.0.18) |
| device SDL2 2.0.18 runtime from another SD app | links, will not start | no Miyoo video backend: `SDL_Init: No available video device` |
| steward `0631abc8` static build (this document) | starts, renders | matches the documented port |

No engine code was changed for any of this; only `tools/hostcheck.sh`,
`build.sh ui` and documentation were edited on the candidate.
