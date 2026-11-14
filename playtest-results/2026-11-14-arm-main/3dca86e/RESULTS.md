# Host suites and pinned ARM package on `main` (`3dca86e`)

Round after PKG-007 closed its host boxes at `c1e5423` (PR #48). `main` has moved
twice since (`51839e4` docs, `3dca86e` PR #47 test), so this round re-runs the host
suites and rebuilds the whole ARM package from the pins against the **current**
commit. Host only: no device was touched, no SSH was opened, nothing was installed.

| | |
|---|---|
| Session | `01a1d968-d70f-7635-b807-8dfb4843f9b8` (`pi-local`) |
| Commit | `3dca86e39fb2f9e4b684c8588b273cb555cbde44` |
| Host | CachyOS, Linux 7.3.0-2-cachyos-bore-lto, x86_64, 16 cores |
| Host compiler | GCC 16.2.1, Clang (see [environment.txt](environment.txt)) |
| ARM toolchain | `/opt/mini` GCC 8.2.1 (arm-rel-8.23), sysroot `/opt/mini/arm-buildroot-linux-gnueabihf/sysroot` |
| Build directories | `~/scratch/arm-main` (A), `~/scratch/arm-main-b` (B) — both fresh clones, fresh empty prefixes |
| Device | **NOT RUN** — 192.168.178.41 off the network (ping 2/2 lost) |

## 1. Host suites: all green on the current commit

| Suite | Result | Log |
|---|---|---|
| `./build.sh test` | **PASS** 181 checks, `ALL GAMEPLAY TESTS PASSED`, no warnings | [build-test.log](build-test.log) |
| `CC=gcc tools/hostcheck.sh` | **PASS** 54 `PASS` blocks, negative cases green, exit 0 | [hostcheck-gcc.log](hostcheck-gcc.log) |
| `CC=clang tools/hostcheck.sh` | **PASS** 54 `PASS` blocks, exit 0 | [hostcheck-clang.log](hostcheck-clang.log) |
| `./build.sh ui` (real maps) | **PASS** 30/30, 20 travel cycles, 40 fps avg, clean exit/save/restart | [build-ui.log](build-ui.log) |
| `./build.sh content` (staged assets) | **PASS** 63/63, 80 warps, shop edge cases | [build-content.log](build-content.log) |
| `bash toolchain/test-pins.sh` | **PASS** 39 passed, 0 failed | [test-pins.log](test-pins.log) |

Label: **host**. Synthetic and converted-content host checks; they say nothing about
hand-feel, audio or device frame times.

## 2. Pinned SDK rebuilt from scratch (two independent directories)

`toolchain/build-wsl.sh` with `MIYOO_CROSS=/opt/mini/bin/arm-linux-gnueabihf-` and
`MIYOO_SYSROOT=/opt/mini/arm-buildroot-linux-gnueabihf/sysroot`:

- **A** `~/scratch/arm-main`: `git clone https://github.com/steward-fu/sdl2.git` at
  pinned `0631abc8…`, the three pinned tarballs downloaded fresh, empty prefix.
  → [sdk-build-a.log](sdk-build-a.log), [inputs-manifest-a.txt](inputs-manifest-a.txt)
- **B** `~/scratch/arm-main-b`: a second clone of the same repository at the same
  pin, tarballs copied after sha256 check, separate empty prefix.
  → [sdk-build-b.log](sdk-build-b.log), [inputs-manifest-b.txt](inputs-manifest-b.txt)

Both runs: input guard passed before any compile (`input steward-fu/sdl2 0631abc8…`,
three tarball hashes, `input prefix … (empty)`), the inherited `LDFLAGS=-fuse-ld=mold`
was cleared and recorded, and the M0 gate produced an ARM EABI5 hard-float ELF.

Backends in the configured `SDL_config.h`: `SDL_VIDEO_DRIVER_MINI 1` and
`SDL_AUDIO_DRIVER_MINI 1` only — every fallback (`DUMMY`, `OFFSCREEN`, `X11`,
`KMSDRM`, `WAYLAND`) is `#undef`. See [backends.txt](backends.txt).

### Reproducibility: members, not archive bytes

[compare.txt](compare.txt) — as in the `c1e5423` round, the archive sha256 is
mtime-dependent and is **not** a reproducibility test.

```text
libSDL2.a        141/141 identical   libSDL2_ttf.a    1/1   identical
libSDL2_image.a   20/20  identical   libjson-c.a     13/13  identical
libSDL2_mixer.a   23/23  identical   libSDL2main.a    1/1   identical
generated SDL_config.h, SDL_revision.h   identical
out/hello, out/fulltest                  byte-identical (0c30b451…, 52b3f065…)
```

Archive sha256 differ between A and B (`165e83d5…` vs `acd54883…`) for the mtime
reason alone; every extracted member is identical.

## 3. Game binary and package from the current commit

```text
build.sh arm   → build/ro_miyoo
  ELF32 ARM EABI5, hard-float, PIE, stripped, 1,412,380 bytes
  sha256 11c91600c1d0fc25d61d694e0e5d9b3396e7a5b18d093c993ac593b266bfed1f
```

NEEDED: `libmi_gfx.so libmi_sys.so libmi_common.so libmi_ao.so libshmvar.so
libEGL.so libfreetype.so.6 libm.so.6 libpthread.so.0 libdl.so.2 librt.so.1 libc.so.6
ld-linux-armhf.so.3` — SDL2 is static, no application SDL is borrowed.
Two consecutive `build.sh arm` runs against the same prefix produced the **same**
sha256, so the game ELF is reproducible for this commit.

```text
build.sh package → build/ROMiyoo-playtest.zip
  sha256 428dc32479817c4a3515c46dc48f0db6b0b34dd1d6489c157bf747c319cd1578
  38,440,518 bytes
  bundled libs (ROMiyoo): libfreetype.so.6 libbz2.so.1.0 libpng16.so.16 libz.so.1
                          + libEGL.so libGLESv2.so (prebuilt 640x480)
```

The `libmi_*`/`libshmvar` libraries are deliberately not bundled: `DEVICE_LIBS`
treats them as firmware libraries, which is why the two ROBench lines report an
empty bundle list. Logs: [build-arm.log](build-arm.log), [package.log](package.log).

## 4. What changed in the inputs (one real finding)

`docs/sources.md` points at `https://github.com/libsdl-org/SDL2_image` (and
`SDL2_mixer`, `SDL2_ttf`). Those repositories are now `libsdl-org/SDL_image`,
`SDL_mixer`, `SDL_ttf`; the tarball URL under the old name answers `404` with a
9-byte body. The pin check caught it immediately (`missing input`/sha256 mismatch)
instead of building from garbage. The working URLs recorded here:

```text
https://github.com/libsdl-org/SDL_image/releases/download/release-2.8.1/SDL2_image-2.8.1.tar.gz   e4cab9a58c347a49…
https://github.com/libsdl-org/SDL_mixer/releases/download/release-2.6.3/SDL2_mixer-2.6.3.tar.gz   7a6ba86a478648ce…
https://github.com/libsdl-org/SDL_ttf/releases/download/release-2.20.2/SDL2_ttf-2.20.2.tar.gz     9dc71ed93487521b…
```

All three hashes equal `toolchain/pins.sh`, so the archive bytes are the same ones
the earlier rounds used. The docs line is stale, not the pin.

## 5. Packaging findings, and the fix that landed in this round

Checked by walking every bundled ELF's `NEEDED` list against
`build/ROMiyoo-playtest/App/ROMiyoo/lib/` and `DEVICE_LIBS` in `build.sh`.

1. **`libGLESv2.so` is 41.6 MiB of dead weight.** Nothing in the package lists it
   as `NEEDED` (`ro_miyoo` needs `libEGL.so` only, and `libEGL.so`'s own `NEEDED`
   list does not include it). It ships twice — `App/ROMiyoo/lib` and
   `App/ROBench/lib`, 20.8 MiB each — out of 64.0 MiB uncompressed / 37 MiB zip.
   `libEGL.so` does carry a `dlopen`-style reference (`libGLESv2.so`,
   `libGLESv2_swiftshader`), so dropping it is a runtime change that needs a
   device check, not a host guess.
2. **The shipped `libEGL.so` needs `libstdc++.so.6`, which nobody bundles.**
   NEEDED set of the prebuilt 640x480 stub: `libdl libpthread libz
   libstdc++.so.6 libm libgcc_s libc ld-linux-armhf`. `libgcc_s` is in
   `DEVICE_LIBS` (firmware), `libstdc++` is not — so the package silently relies
   on a firmware library it never declares. Earlier device runs (`3caeda0`) show
   the firmware has it, which is why nobody noticed.
3. **The EGL dependency itself is unavoidable at link time.** `ro_miyoo` has 11
   undefined `egl*` symbols inherited from the static `libSDL2.a`, so
   `-Wl,--as-needed` cannot drop `-lEGL`; the engine never calls them.

### What changed

`build.sh package` no longer copies the prebuilt `libEGL.so` / `libGLESv2.so`
into either app: nothing `NEEDED`s `libGLESv2.so`, the firmware supplies
hardware-backed EGL/GLES (`DEVICE_LIBS`, and `docs/progress.md` from the M0
round), and the stubs were 21 MiB each while shadowing the firmware copies on
`LD_LIBRARY_PATH`. A new `verify_package_closure` walks the `NEEDED` list of
every ELF it is about to ship and **fails the package** when a library is
neither bundled nor a known firmware one, so this class of bug cannot ship
silently again. Negative tests: a bare `ro_miyoo` and a `ro_miyoo` plus a
`libfreetype.so.6` without its own dependencies both make the guard refuse.

| | before | after |
|---|---|---|
| ROMiyoo payload (uncompressed) | 64.0 MiB | 24.0 MiB |
| `ROMiyoo-playtest.zip` | 38,440,518 B (`428dc324…`) | 20,560,708 B (`079be776…`) |
| bundled libs | + `libEGL.so`, `libGLESv2.so` | `libfreetype libbz2 libpng16 libz` |
| closure check | none | `package: closure ok: ROMiyoo` / `ROBench` |
| game binary | `11c91600…` on `3dca86e` | `4db3dd53…` with the UI change in #50 |

`11c91600` is `build.sh arm` on plain `3dca86e`; `4db3dd53` is the same commit plus
PR #50 (HUD text and menu chrome), so the binary hash moves with that PR and not
with this one. Neither binary has been run on the handheld.

Device behaviour with the firmware's own EGL/GLES is **NOT RUN**: the handheld
is off the network, so the OpenGL benchmark (the only binary that touches GL)
has not been run against the hardware libraries.

## 6. Still not verified

| Item | State |
|---|---|
| Device run of this build (`11c91600…`) | **NOT RUN** — Miyoo off the network |
| Shops, camera timings, map routes, soak, visual audit | **NOT RUN** here; unchanged from earlier rounds |
| Audio (mixer path on the Mini) | **NOT RUN** — host only |
| Physical checks M01–M06 | **NOT RUN** — owner hand-play only |

Nothing in this dossier upgrades a device or physical gate. It says the pinned
toolchain still reproduces and that the current `main` builds and passes every
host suite that can run without the handheld.
