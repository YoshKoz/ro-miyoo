# Build and deploy

**Honest status:** the repo alone does **not** reproduce a full device build. The host unit test builds from this repo alone. The ARM build needs external inputs listed under "Not in this repo".

## 1. Host unit test (reproducible from the repo; verified 2026-11-11)

Needs only gcc and libm.

```sh
gcc -std=c99 -O1 -g -Wall -Wextra -fsanitize=address,undefined -Iengine \
    -o build/ro_test engine/core.c engine/test_headless.c -lm
./build/ro_test        # expect: ALL TESTS PASSED
```

Result on the review-prep machine (Linux x86_64, gcc, ASan+UBSan): 14/14 checks pass, no sanitizer reports.

## 2. Host (PC preview) build

Needs `sdl2`, `SDL2_ttf`, `glesv2` dev packages (found via `pkg-config`).

```sh
./build.sh host     # -> build/ro_host
```

Verified only as a syntax/warning check (`gcc -fsyntax-only`, no warnings) on the review-prep machine. Not run: it needs converted assets and a GL context.

## 3. ARM cross build for Miyoo Mini Plus

Intended flow, taken from `build.sh` and `toolchain/build-wsl.sh`. **Not re-run during review prep** (no ARM toolchain on that machine).

```sh
toolchain/build-wsl.sh <WORKDIR>   # builds static SDL2 family into /tmp/sdlc/install
./build.sh arm                     # build/ro_miyoo (armv7 hard-float)
./build.sh package                 # build/ROMiyoo.zip
```

Install: unzip `build/ROMiyoo.zip` into `/mnt/SDCARD/App/` on the SD card; launch "RO Miyoo" from Apps (Onion OS). Controls: D-pad move, A attack, B potion, START pause, SELECT save+quit. Saves to `save.dat`, errors to `log.txt` in the app folder.

### Not in this repo (needed to reproduce)

| Input | Where the author has it | Note |
|---|---|---|
| Miyoo cross toolchain `miyoomini-toolchain.tar.xz` (GCC 8.3, 279 MB) | `C:\Development\Miyoo\toolchain\` | Expected at `/opt/miyoomini-toolchain/`. Origin/license not recorded in the repo. |
| `steward-fu/sdl2` @ `0631abc8` + `mini/` SDK libs + SwiftShader stubs | cloned to `/tmp/sdlc` | See `docs/sources.md`. Paths `/tmp/sdlc` are hardcoded in `build.sh` and `bench/build-bench.sh`. |
| SDL2_image / mixer / ttf, json-c tarballs | `steward/dependency/` | `build.sh` links only SDL2 + SDL2_ttf. |
| `data.grf` (Gravity's Ragnarok Online client data) | user-supplied | Never commit. 4.8 GB, iRO 0x300 format. |
| `extract-grf.mjs` GRF extractor | `C:\Tools\ragassets\` (348 KB) | **Not committed.** The asset pipeline cannot run without it. Authorship/license unknown; it also decrypts Gravity's custom 0x300 encryption, so check legality before adding. |
| `assets/fonts/LiberationSans-Regular.ttf`, `assets/icon.png` | system font / converter output | Staged by `./build.sh assets`. |

### Known build-script problems
- `toolchain/Dockerfile` was never built (no Docker on the dev host); `docs/progress.md` says the same steps ran under WSL instead.
- `build.sh`, `bench/build-bench.sh` hardcode `/tmp/sdlc`, `/opt/miyoomini-toolchain`, and `/mnt/c/Development/ro-miyoo`.
- `shellcheck` warnings: SC2043, SC2046 (`build.sh`), SC2034 (`build-wsl.sh`), SC2164/SC2086 (`launch.sh`). Not fixed.
- `.gitignore` excludes `*.png` and `assets/`, so `assets/icon.png` and all converted art must be regenerated.

## 4. Asset conversion (needs your own `data.grf`)

```sh
node extract-grf.mjs --extract data/raw --grf data.grf --match "<regex>"
node extract-grf.mjs --maps data/rawmaps --grf data.grf --map prt_fild08
uv run tools/ro_convert.py sprite|gat|gnd ...    # -> data/conv/
./build.sh assets
```

Not run during review prep (no `data.grf` on the review machine). Per `docs/progress.md`, M2 is "BLOCKED on assets" for the full gate; that file records a map and sprites as converted, so the author has run parts of it.
