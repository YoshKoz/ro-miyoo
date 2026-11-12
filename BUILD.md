# Build and deploy

**Honest status:** the repo alone does **not** reproduce a full device build. The host unit test builds from this repo alone. The ARM build needs external inputs listed under "Not in this repo".

## 1. Host tests (reproducible from the repo; verified 2026-11-12)

Needs only gcc and libm.

```sh
./build.sh test        # expect: ALL TESTS PASSED + ALL REGRESSION TESTS PASSED
```

Builds `engine/test_headless.c` (gameplay) and `engine/test_regress.c`
(save/load, maps, inventory, asset parsers, incl. truncation and random
corruption fuzzing) with ASan + UBSan when available. Verified on Linux x86_64
and as ARM code under `qemu-arm -cpu cortex-a7`.

## 2. Host (PC preview) build

Needs `sdl2`, `SDL2_ttf`, `glesv2` dev packages (found via `pkg-config`).

```sh
./build.sh host     # -> build/ro_host
```

Verified only as a syntax/warning check (`gcc -fsyntax-only`, no warnings) on the review-prep machine. Not run: it needs converted assets and a GL context.

## 3. ARM cross build for Miyoo Mini Plus (verified 2026-11-12, Linux x86_64, no Docker)

All toolchain paths come from the environment (`MIYOO_CROSS`, `MIYOO_SYSROOT`,
`SDLC`); defaults match the union/Onion toolchain layout. Reproduced with the
public steward-fu toolchain:

```sh
# toolchain (GCC 8.2 armhf + buildroot sysroot, glibc 2.28) and SDL2 port
curl -LO https://github.com/steward-fu/website/releases/download/miyoo-mini/mini_toolchain-v1.0.tar.gz
tar xzf mini_toolchain-v1.0.tar.gz                    # -> mini/ prebuilt/
sudo ln -s "$PWD/mini" /opt/mini; sudo ln -s "$PWD/prebuilt" /opt/prebuilt
ln -sf /opt/prebuilt/arm-linux-gnueabihf/bin/ld.bfd /opt/prebuilt/arm-linux-gnueabihf/bin/ld
ln -sf /opt/prebuilt/arm-linux-gnueabihf/bin/ld.bfd /opt/prebuilt/bin/arm-linux-gnueabihf-ld
git clone https://github.com/steward-fu/sdl2 steward-sdl2 && git -C steward-sdl2 checkout 0631abc8
mkdir -p sdlc/steward && for d in sdl2 mini prebuilt; do ln -s "$PWD/steward-sdl2/$d" sdlc/steward/$d; done
ln -s "$PWD/steward-sdl2/sdl2/dependency" sdlc/steward/dependency
# host packages: build-essential autoconf automake libtool cmake zip python3 uv, Liberation Sans font

export MIYOO_CROSS=/opt/mini/bin/arm-linux-gnueabihf-
export MIYOO_SYSROOT=/opt/mini/arm-buildroot-linux-gnueabihf/sysroot
export SDLC=$PWD/sdlc
toolchain/build-wsl.sh "$SDLC"      # static SDL2 family into $SDLC/install
./build.sh all                       # assets, tests, ARM game + bench, package
```

Output: `build/ROMiyoo-playtest.zip` with `App/ROMiyoo` (game) and `App/ROBench`
(M1 benchmark), plus `PLAYTEST.md`. `package` copies every non-firmware shared
library the binaries need (found via `readelf`, transitively) from the sysroot.
Install and test steps: `packaging/PLAYTEST.md`.

### Not in this repo (needed to reproduce)

| Input | Where the author has it | Note |
|---|---|---|
| Miyoo cross toolchain `miyoomini-toolchain.tar.xz` (GCC 8.3, 279 MB) | `C:\Development\Miyoo\toolchain\` | Expected at `/opt/miyoomini-toolchain/`. Origin/license not recorded in the repo. |
| `steward-fu/sdl2` @ `0631abc8` + `mini/` SDK libs + SwiftShader stubs | cloned to `/tmp/sdlc` | See `docs/sources.md`. Paths `/tmp/sdlc` are hardcoded in `build.sh` and `bench/build-bench.sh`. |
| SDL2_image / mixer / ttf, json-c tarballs | `steward/dependency/` | `build.sh` links only SDL2 + SDL2_ttf. |
| `data.grf` (Gravity's Ragnarok Online client data) | user-supplied | Never commit. 4.8 GB, iRO 0x300 format. |
| `extract-grf.mjs` GRF extractor | `C:\Tools\ragassets\` (348 KB) | **Not committed.** The asset pipeline cannot run without it. Authorship/license unknown; it also decrypts Gravity's custom 0x300 encryption, so check legality before adding. |
| `assets/fonts/LiberationSans-Regular.ttf`, `assets/icon.png` | system font / converter output | Staged by `./build.sh assets`. |

### Known build-script limits
- `toolchain/Dockerfile` was never built; the identical steps run natively via `toolchain/build-wsl.sh`.
- `bench/build-bench.sh` now just calls `./build.sh bench`, which builds `robench` (software 2D) and `robench_gl` (GLES2 baseline).
- `.gitignore` excludes `*.png` and `assets/`; `./build.sh assets` regenerates the playtest map and icon.

## 4. Asset conversion (needs your own `data.grf`)

```sh
node extract-grf.mjs --extract data/raw --grf data.grf --match "<regex>"
node extract-grf.mjs --maps data/rawmaps --grf data.grf --map prt_fild08
uv run tools/ro_convert.py sprite|gat|gnd ...    # -> data/conv/
./build.sh assets
```

Not run during review prep (no `data.grf` on the review machine). Per `docs/progress.md`, M2 is "BLOCKED on assets" for the full gate; that file records a map and sprites as converted, so the author has run parts of it.
