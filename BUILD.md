# Build and install

You can run the core tests with GCC alone. A PC preview needs SDL development packages. A Miyoo build also needs an ARM toolchain and the Miyoo SDL port; those are not included here.

Client assets are local, versioned inputs, not an implicit part of a checkout.
The workspace currently has conflicting 14-map and 25-map converted copies, so
there is no accepted set to build against. Do not copy, regenerate or stage
real assets until [the lock](config/assets.lock.json) is accepted and the
[asset workflow](docs/asset-workflow.md) preflight passes. Without accepted
converted data, use the synthetic test map and placeholder graphics.

When building under WSL, clone into the Linux filesystem (for example `~/src/ro-miyoo`) rather than `/mnt/c/`. This keeps compiler, test and asset I/O on the same filesystem as the Linux tools. Open that checkout from Windows through `\\wsl$\<distribution>\home\<user>\src\ro-miyoo` or run `explorer.exe .` from its WSL shell.

## First build on a PC

Run `bash build.sh test` with GCC from a clean checkout. Follow [Run on a PC](#run-on-a-pc) to build a playable preview. For a synthetic SDL integration run, follow [the test instructions](#run-the-tests). Agent contributors should also read [AGENTS.md](AGENTS.md) before taking a task.

## Run the tests

```sh
./build.sh test
```

This runs the core, save and asset-loading, software drawing, and gameplay tests. It uses AddressSanitizer and UndefinedBehaviorSanitizer when the compiler supports them. Read the build output to see whether they were enabled.

For an asset-independent integration check through the real SDL/main/UI/render/core
path, install the SDL development packages and Liberation Sans, then run:

```sh
CC=gcc bash tools/hostcheck.sh
CC=clang bash tools/hostcheck.sh
```

This generates original town/field/store fixtures, tests travel, combat, shops,
save/reload and eight inventory/input edge scenarios, and checks that injected
faults are rejected. It never connects to the Miyoo or reads personal saves.
Evidence is written to a unique `build/hostcheck-*` directory. This is synthetic
host evidence, not proof of the appearance, performance or audio of real maps.
See the combined handoff.

The following checks need SDL development packages:

```sh
./build.sh ui        # menu and input checks; needs SDL2, SDL2_ttf and SDL2_mixer
./build.sh content   # checks the converted content staged in assets/
```

`content` returns exit code 77 when the required content is missing. That means the check was skipped, not passed. The latest verified host results are in the expanded-harness report. These checks do not replace playing on the handheld.

## Run on a PC

Install GCC, pkg-config, and development packages for SDL2, SDL2_ttf and SDL2_mixer. Then run:

```sh
./build.sh assets       # only after the accepted asset lock/preflight passes
./build.sh host
./build/ro_host            # --trace events.jsonl writes one JSON line per event
```

Without accepted converted client data, staging uses the synthetic playtest map
and placeholder sprites; it needs no GRF or extractor. `build.sh assets` must
not be used to accept or overwrite an asset set: its current presence-based
conversion gate is insufficient for completeness. The guard is being handled
separately; until it is integrated, use only a new empty isolated worktree for
conversion and never point it at existing `data/conv/` or `assets/` contents.
Set `FONT=/path/to/font.ttf` to choose the text font; otherwise the existing
font-subset rules apply.

The preview uses software drawing and does not need an OpenGL context. Arrow keys or WASD move; Space/J attacks, left Ctrl/K talks or drinks a potion, left Shift/L uses Bash, Enter/Escape opens the menu, right Ctrl/Q saves and quits, and Tab/Backspace turn the camera.

## Prepare game data

The conversion tools need Node 18+, uv, the owner's unchanged `data.grf`, an
external `extract-grf.mjs`, and rAthena data pinned in
[sources.md](docs/sources.md). The extractor is not included in this repository.
Before a map task, run the asset-version checker described in
[the environment guide](docs/development-environment.md). It must verify the
source identities, complete map/file set and every registered output checksum.
The current lock is blocked; do not treat these example commands as permission
to convert or replace an existing set.

Run conversion only in a new, empty isolated worktree after an accepted asset
lock exists and the owner has resolved any candidate differences. The current
`tools/ro_assets.sh` writes to `data/conv/` and does not provide a
non-overwrite destination option; do not run it against an existing output
directory. A future guarded invocation will be documented here after its
regressions pass.

Music is stored separately from the GRF. Omit `BGM_DIR` to build without music. The rAthena directory must contain:

- `db/pre-re/mob_db.yml` and `item_db_usable.yml`, `item_db_etc.yml`, `item_db_equip.yml` in that same directory.
- `npc/pre-re/mobs/fields/prontera.txt`.
- `npc/warps/cities/prontera.txt`, `npc/pre-re/warps/cities/prontera.txt` (castle, church and city gates) and `npc/pre-re/warps/fields/prontera_fild.txt`.
- `npc/re/warps/cities/izlude.txt`: a current client ships the rebuilt Izlude, so its warps come from the renewal file (`RENEWAL_LAYOUT` in `tools/ro_db.py`). Keep the rest of `npc/re/` out of the directory: `ro_db.py` reads every `.txt` it finds.

Keep all source inputs outside Git. Until the conversion gate is corrected,
`RO_DATA` automation is **BLOCKED** for real assets; the existing
presence-of-any-map check is not proof of a complete set. Never place
`data.grf` inside the repository.

```sh
# ~/ro-data/data.grf, ~/ro-data/extract-grf.mjs, ~/ro-data/rathena/, optional ~/ro-data/BGM/
# Only after a new output directory and accepted preflight are available:
RO_DATA=~/ro-data ./build.sh all
```

The private workflow may use a verified local asset set or directly sync an
accepted large set between authorized machines. Neither a playtest package nor
asset sync is public distribution. `package-release` remains a guarded
technical target, but publishing a public release is not currently planned and
requires a separate owner decision. Do not use it to bypass the asset policy.
See [local inputs](docs/local-client-inputs.md) and
[asset recovery](docs/asset-recovery.md).

## Run the ARM build offline (laptop emulator)

`bash tools/arm_qemu_test.sh` (or `bash build.sh armtest`) cross-compiles the SDL-free suites for
ARMv7 and runs them under `qemu-arm -cpu cortex-a7`, so the 32-bit ARM build is exercised without
the device. Needs a cross toolchain (`MIYOO_TOOLCHAIN`, default `~/miyoomini-toolchain`) and
`qemu-user`; exits **77 = NOT RUN** when either is missing.

It proves the simulation, save format, fuzzer and job tables run correctly on the target ISA, and —
when `build/ro_miyoo` exists — that the ARM game binary starts and loads real content. It does **not**
measure device frame cost (qemu is a TCG translator) and cannot run the renderer: SDL's Mini video
driver needs the device's `/dev/mi/*`, so only `--headless` completes under emulation.

## Build for Miyoo Mini Plus

The recorded Linux build used the steward-fu ARM toolchain (GCC 8.2, hard-float) and SDL port at `0631abc8`. An earlier setup used GCC 8.3. See [sources.md](docs/sources.md) for the recorded versions and remaining gaps in the toolchain's origin.

Prepare the toolchain and this dependency layout before running the SDL build script:

```text
sdlc/steward/sdl2/        Miyoo SDL2 source
sdlc/steward/mini/        SDK headers and libraries
sdlc/steward/prebuilt/   prebuilt libraries, including 640x480/
sdlc/steward/dependency/ SDL2_image, SDL2_mixer, SDL2_ttf and json-c archives
```

`toolchain/build-wsl.sh` builds the SDL libraries from that layout. It runs on Linux or WSL and needs the usual C build tools, Autoconf, Automake, Libtool and CMake. Packaging also needs zip, Python 3, uv and a Liberation Sans font, or a font supplied through `FONT`.

For the recorded `/opt/mini` toolchain layout:

```sh
export MIYOO_CROSS=/opt/mini/bin/arm-linux-gnueabihf-
export MIYOO_SYSROOT=/opt/mini/arm-buildroot-linux-gnueabihf/sysroot
export SDLC="$PWD/sdlc"
toolchain/build-wsl.sh "$SDLC"
./build.sh all
```

Set those variables to your actual paths. `MIYOO_CROSS` is a compiler prefix, not a directory. The script defaults are `/opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-`, `/opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot`, and `/tmp/sdlc`.

`all` stages assets, runs the core and content checks, builds the ARM game and
benchmarks, and creates `build/ROMiyoo-playtest.zip`. It allows the content
check to be skipped when data is absent. Asset-dependent checks are NOT RUN
unless the exact locked asset-set ID is present and verified. Run `./build.sh
ui` separately; it is not part of `all`.

The package includes the game, benchmarks, font, staged assets and required shared libraries that the firmware does not supply. The game draws in software and bundles a small EGL stub to satisfy SDL's loader dependency. The OpenGL benchmark bundles its own EGL/GLES libraries. Packaging fails if any shipped binary needs a library that is neither bundled nor a known firmware library.

## Install and test

For the guarded automated integration round, first read
[the repaired harness guide](docs/device-harness-hardening.md).
It requires a clean source commit, a matching local/installed package and
rebuilt `rod`/`keytap` helpers. `bash tools/devtest.sh --dry-run expanded`
shows the larger plan without SSH and intentionally returns 3 (NOT RUN).

Copy the ZIP's `App/` folder to the SD card root, then launch **RO Miyoo** from Onion's Apps menu. The benchmarks appear as **RO Bench**. Follow [the device instructions](packaging/PLAYTEST.md) and integration checklist.

Keep a copy of `save.dat` before replacing an existing installation. The game writes logs in its app folder and the launcher keeps three earlier logs. See the [README](README.md) for controls and the current test status.

## Local client inputs

Use [the asset policy](AGENTS.md#asset-safety),
[local-client-inputs.md](docs/local-client-inputs.md), and
[the machine-readable lock](config/assets.lock.json) for storage, checksums and
sync. Missing local inputs must be reported explicitly, not as complete test
success. Users independently provide their own legally obtained game assets.
Original and derived game data and corrections stay local and outside Git;
`asset-patches/` is not an allowed storage path. Users may transfer their own
accepted sets between their own authorized machines outside Git.

## Reproducible user-local WSL Ubuntu SDK (PKG-034)

The owner authorized local SDK installation on 20 November 2026. This WSL now
has an isolated official steward-fu GCC 8.2.1 toolchain and pinned Mini SDL family;
no Docker, global `/opt` links, shell-profile changes or AI configuration required.
The older GCC 8.3 archive mentioned in sources.md is a different historical input.

Current installed environment:

```sh
source /home/g14-user1/toolchains/ro-miyoo/20261120/env.sh
python3 toolchain/setup_wsl.py verify --root "$RO_MIYOO_SDK_ROOT" --sdlc "$SDLC"
CC=gcc EXTRA_CFLAGS=-Werror bash build.sh test
CC=clang EXTRA_CFLAGS=-Werror bash build.sh test
CC=gcc bash tools/hostcheck.sh
CC=clang bash tools/hostcheck.sh
ARM_CORE_ONLY=1 bash build.sh armtest
EXTRA_CFLAGS=-Werror RO_VERSION="$(git rev-parse HEAD)" bash build.sh arm
RO_VERSION="$(git rev-parse HEAD)" bash build.sh package
```

Use a named clean candidate for the package. Preserve a dirty primary checkout;
create your own worktree instead of resetting/cleaning it. Host tests continue
using native CC: env.sh exports only SDK-specific variables, not global CC/PATH.
The current SDLC is `.../20261120/sdlc-final`; always read env.sh rather than
assuming the historical `/tmp/sdlc` path. The first build and stopped partial
extraction are retained privately as diagnostics, not selected as the final SDK.

Bootstrap on another Linux/WSL host (Python >=3.12):

```sh
# Install missing Ubuntu host tools through the normal administrator route.
# On this PC only these five new packages were needed, with zero upgrades/removals:
# autoconf, automake, libtool, autotools-dev, m4.
sudo apt-get install --no-install-recommends autoconf automake libtool
bash toolchain/setup-wsl.sh plan --root "$HOME/toolchains/ro-miyoo/NEW-VERSION"
# Explicit install downloads software and requires a new destination; plan never writes.
bash toolchain/setup-wsl.sh install --root "$HOME/toolchains/ro-miyoo/NEW-VERSION"
source "$HOME/toolchains/ro-miyoo/NEW-VERSION/env.sh"
bash toolchain/setup-wsl.sh verify --root "$RO_MIYOO_SDK_ROOT" --sdlc "$SDLC"
```

Already installed host tools include GCC/G++, Make, CMake, Git, pkg-config,
file, tar and patch. The installer stops and names missing tools; it does not
run sudo or modify system packages itself. Existing destinations and partial
downloads are never overwritten/cleaned. If interrupted, keep logs and choose
a new version directory after fixing the cause. Do not rerun build-wsl.sh into
a dirty source or nonempty library prefix; its input guard correctly refuses.

`toolchain/miyoo-sdk-lock.json` pins the SDK release asset ID/size/observed SHA-256,
compiler backend hash and existing SDL/json-c pins. The SDK publisher supplies
no independent digest for this old asset; the lock records the bytes retrieved
from its official HTTPS URL, not a publisher signature. Later downloads must
match exactly. Unknown SDK archive roots, traversal, special files and escaping
links are refused; known absolute `/opt` and target-sysroot links are rebased
inside the new private SDK. The original download stays unchanged.

Vendor Buildroot wrappers hardcode `/opt/prebuilt`. Our auditable local wrappers
call the actual official compiler with the explicit sysroot and BFD linker.
They default to ARMv7/Cortex-A7/NEON/hard-float and respect explicit -march/-mcpu
choices so the vendor SDL build does not get conflicting CPU switches. The
bundled CMake 3.16.9 is scoped to cross builds; host CMake is not replaced.

Required bootstrap regressions: `python3 toolchain/test_setup_wsl.py` and the
same with `-O`, plus `bash toolchain/test-pins.sh`. SDK verification checks source
commits, input/archive/compiler/wrapper identities, the positive/negative Mini
backend set, all five static libraries and real ARM hard-float gate ELFs.
Archive mtimes may vary: `.a` hashes identify one installation, not bitwise
reproducibility across builds. Keep raw upstream warnings in build logs.

After building: inspect ARMv7 attributes, interpreter/NEEDED and package library
closure, record full source/tree/version and binary/ZIP/asset hashes, then bind
the candidate with tools/playtest_kit.py. ARM cross-compilation/linking is host
proof only; it does not establish device startup, audio, FPS, memory or physical
controls. Keep the device and Yoshi gates separate.

For SDL-free engine execution on the ARM ISA, this host also installs qemu-user
and its two Ubuntu base dependencies with no upgrades/removals; qemu-user-binfmt
is not installed. On another host: `sudo apt-get install --no-install-recommends
qemu-user`. `ARM_CORE_ONLY=1 bash build.sh armtest` now honors MIYOO_CROSS from
env.sh and runs five static Cortex-A7 engine suites. Missing compiler/emulator
returns 77, not PASS. Core-only explicitly does not run the legacy SDL shim:
no renderer/audio, timing, device-start or physical acceptance follows from QEMU.

Private packages are now written with tools/package_zip.py (Python standard
library) so Korean asset names carry the real ZIP UTF-8 flag. Info-ZIP on this
host omitted that flag even with -UN=UTF8; the real playtest binding detected
37 misdecoded names despite byte-identical files. No asset renaming/checker
loosening. Required regressions: tools/test_package_zip.py normally and -O;
writer preserves executable mode/empty directories and refuses existing outputs,
symlink inputs and save files. The package step still uses its own fresh build
staging area; never point it at a personal app directory.


## VIS-033: cameraviews en eigen fysieke kandidaat

`tools/ro_decor.py ... --views 8 --out <nieuwe-private-map>` is de nieuwe standaard:
RDE4, acht views voor niet-vlak/niet-rond decor en GND-wanden, één view voor
vlak/ronde types. `--views 1` schrijft legacy RDE3; bestaande RDE3-assets blijven
leesbaar. Alle RDE4-bitmaps hebben maximaal 1024px per zijde; per-typeviews delen
hun schaal en wereldanker. De RDE4-cache begrenst resident RGB565 op 6MiB; totale
RSS/PNGdecode vallen daarbuiten. Geen apparaatbudget-PASS uit hostmetingen afleiden.

Met bestaande NumPy/Pillow en SDL2/TTF: `bash build.sh decor-check`,
`python3 tools/test_decor.py` en `python3 -O tools/test_decor.py`.
Voor checkpointbeelden: compileer engine/test_decor_views.c met core.c/ro_jobs.c
als native helper en gebruik `python3 tools/decor_view_matrix.py --help`.
Cases/ruwe commando's staan in het VIS-dossier. Gebruik nieuwe outputmappen;
raak bestaande bronassets/persoonlijke saves/het oude pakket niet aan.

Nieuwe geteste bron: 3fc6955fd3ca1158ede10d8b7dc0d8693ba35eb6 (PR107), eigen
package/gebonden kit gereed. Fysiek nog NOT RUN. Afzonderlijke nieuwe uitgebreide
private upload wacht op expliciete toestemming. Het oude pakket blijft via de
geautoriseerde private release beschikbaar.
