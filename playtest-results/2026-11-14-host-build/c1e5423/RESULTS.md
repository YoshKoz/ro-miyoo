# PKG-007 host phase: pinned SDK, reproducible build, backends and package (`c1e5423`)

Task: the remaining host acceptance boxes of `docs/toolchain-startup-recovery.md`
(card `board/cards/PKG-007-fresh-checkout-device-build.md`), after the PR #46 round.
Host only: **no device was touched, nothing was installed, no SSH was opened.**

| | |
|---|---|
| Session | `01a1d92a-08c5-7163-ad73-1eb454bdd623` (`pi-local-01a1d92a`) |
| Receipt | `STARTED` in [PR #46 comment 6874549789](https://github.com/YoshKoz/ro-miyoo/pull/46#issuecomment-6874549789) before anything ran |
| Branch / candidate | `fix/pkg-007-host-verify`, commit `c1e5423cff75e554a75c837348f205f7dc394a3d` |
| Baseline | `main` `bd9a6f0` + PR #46 `ae2380c8`/`cf52b3f` (cherry-picks) + pin fix `c1e5423` |
| Host | CachyOS/Arch, Linux 7.3.0-2-cachyos-bore-lto, 16 cores, GCC 16.2.1 |
| ARM toolchain | `/opt/mini` GCC 8.2.1 (arm-rel-8.23), sysroot `/opt/mini/arm-buildroot-linux-gnueabihf/sysroot` |
| Build directories | `scratch/pr46-verify` (run 1, PR #46), `scratch/pkg007-run2`, `scratch/pkg007-run3` — all new, empty prefixes |
| Environment | [environment.txt](environment.txt) · inputs: [inputs-manifest.txt](inputs-manifest.txt) |
| Identity | [identity.txt](identity.txt) · backends: [backends.txt](backends.txt) |

Previous dossier: [../cf52b3f/RESULTS.md](../cf52b3f/RESULTS.md) (PR #46 round: `VERIFY_ONLY` and a full build).
This one does not repeat that run; it closes what was still open and corrects what that dossier could not know.

## 1. What was still open after PR #46

| Open box | This round |
|---|---|
| Video/audio backend not derived from the pinned source | ✅ §3, `backends.txt` |
| SDK/probe never rebuilt in a *second empty* directory | ✅ §4, two further directories, member-level comparison |
| Host regressions not re-run; no package manifest | ✅ §5, §6 — all suites green, package + helper hashes recorded |

## 2. First real failure this round: the pin suite was red on this host

Before any build: `bash toolchain/test-pins.sh` → **37 passed, 1 failed** ([raw log](test-pins-prefix-failure.log)).

```
FAIL steward without git (unknown provenance) (refused, but not with 'not a git checkout')
PIN FAIL: steward-fu/sdl2: …/last/steward is at 95da3634…, pinned ff91d06d…
```

Cause, not a guess: this host has `TMPDIR=/home/yoshkoz/tmp` and `$HOME` is itself a git work tree (dotfiles,
`HEAD` = `95da3634`). The fixture deletes `steward/.git` to test "unknown provenance", but `git -C <dir> rev-parse
HEAD` walks up out of the directory and answered with the *home* repository's commit. `pin_git_commit` accepted any
directory git could reach, so it reported a wrong commit as the steward provenance instead of refusing.

The pin still refused, so no bad SDK could have been built — but the security-relevant regression ("a directory that
is not a checkout must be refused as such") no longer held, and any host with a work tree above `TMPDIR` sees the
same red suite.

Fix, `c1e5423`:

- `toolchain/pins.sh`: `pin_git_commit` now requires the directory to be the top level of its own checkout
  (`git rev-parse --show-toplevel`) and otherwise refuses with `… is not its own git checkout (provenance unknown;
  top level <path>)`.
- `toolchain/test-pins.sh`: new regression "steward without git inside another work tree" builds exactly that
  situation, its positive counterpart "steward inside another work tree keeps its own provenance" locks out an
  over-refusing fix, and the fixture suite pins `GIT_CEILING_DIRECTORIES` so throw-away repositories cannot resolve
  against the host again.

Result: **40 passed, 0 failed** ([test-pins.log](test-pins.log)). No gameplay, engine or build-behaviour change.

The counts in this section are the whole story of the fix: 37/1 before it (the raw log above), 38/1 in the
intermediate state after adding the negative regression but before `GIT_CEILING_DIRECTORIES`, and 40/0 after it.
A first draft of this dossier printed 38/1 as the "before any build" number; review caught that the quoted log shows
37/1, so the raw log is now part of the dossier instead of a transcript.

## 3. Backend: what this SDL2 can actually open

Full evidence in [backends.txt](backends.txt); the short version:

- Generated `SDL_config.h` defines exactly `SDL_VIDEO_DRIVER_MINI` and `SDL_AUDIO_DRIVER_MINI`; all 51 other video and
  38 other audio drivers are `#undef`, including `DUMMY`, `OFFSCREEN`, `X11`, `KMSDRM` and `WAYLAND`.
- `libSDL2.a` contains no other bootstrap symbol than `Mini_VideoDriver` / `Mini_AudioDriver`, and no fallback driver
  strings.
- Derived target names (the pinned source compares case-insensitively but requires **equal length**):
  video `Mini`, audio **`Miyoo Mini`**.
- Practical consequence for QA-017: `SDL_AUDIODRIVER=mini` does *not* select the audio driver (4 ≠ 10 characters).
  Audio currently works only because neither the launcher nor the engine sets the variable and SDL walks its
  bootstrap list, where the Miyoo driver is the only entry. The startup gate must read back
  `SDL_GetCurrentVideoDriver() == "Mini"` and the opened audio device name, not an environment variable, a shipped
  file or a `READY` marker.

`toolchain/pins.sh` already enforces the positive and negative driver set on the generated header after the SDL2
install (`pin_sdl_backend`, asserted by five cases in `test-pins.sh`), so a fallback-configured SDL2 cannot be
installed into the prefix silently.

## 4. Reproducibility: same members, not the same archive bytes

Three independent build directories, all with fresh clones at the pin and empty prefixes:

| Directory | built | `libSDL2.a` archive sha256 | members identical to the others | `out/hello` |
|---|---|---|---|---|
| `scratch/pr46-verify` | 09:10Z | `e36008e6…` | 141/141 | `5a9d89a0…` |
| `scratch/pkg007-run2` | 09:30Z | `27569fcc…` | 141/141 | `5a9d89a0…` |
| `scratch/pkg007-run3` | 09:37Z | `3615e8c6…` | 141/141 | `5a9d89a0…` |

Member-by-member comparison (extract both archives, `cmp` every member, `ar t` order):

```
libSDL2.a        141/141 identical   order identical
libSDL2_image.a   20/20  identical
libSDL2_mixer.a   23/23  identical
libSDL2_ttf.a      1/1   identical
libjson-c.a       13/13  identical
libSDL2main.a      1/1   identical
generated SDL_config.h, SDL_revision.h   identical
out/hello, out/fulltest                  identical (same sha256 in all three runs)
```

The archive hashes differ only because `ar` stores each member's mtime (`Nov 14 09:10` vs `09:30` vs `09:37`).
**An archive sha256 is therefore not a reproducibility test for this family**; compare members, or the linked ELF.
`out/hello` and `out/fulltest` are identical across all three directories, which is the cheaper accepted check.

The game binary is reproducible for a fixed commit: two consecutive `build.sh arm` runs against the same prefix
produce the same `b67efdb4…`. Across commits it changes by design, because `build.sh:24` compiles
`-DRO_VERSION="$(git describe --always --dirty)"` into the binary.

## 5. Gates on this candidate

| Gate | Result | Evidence |
|---|---|---|
| `toolchain/test-pins.sh` | **PASS** 40/0 | [test-pins.log](test-pins.log) · [pre-fix 37/1](test-pins-prefix-failure.log) |
| `toolchain/build-wsl.sh` `VERIFY_ONLY=1` | **PASS** exit 0, six inputs + `env cleared: LDFLAGS=-fuse-ld=mold` | [verify-only.log](verify-only.log) |
| `toolchain/build-wsl.sh` full | **PASS** exit 0, 1011 lines, M0 gate ARM EABI5 hard-float | [build.log](build.log), [inputs-manifest.txt](inputs-manifest.txt) |
| `build.sh test` | **PASS** 181 checks, ASan+UBSan linked (`build/ro_test` links libasan) | [build-test.log](build-test.log) |
| `bash tools/hostcheck.sh` | **PASS** real SDL/main/UI/core path, 23+23+15+15 unit tests, negative cases rejected | [hostcheck.log](hostcheck.log) |
| `build.sh content` | **PASS** 63/63 — see the caveat below | [build-content.log](build-content.log) |
| `build.sh ui` | **PASS** 30/30 | [build-ui.log](build-ui.log) |
| `build.sh all` (assets, arm, bench, package) | **PASS** exit 0 | [build-all.log](build-all.log) |

Caveats, stated instead of averaged away:

- `build.sh content` and `build.sh ui` PASS **because privately staged real content was present on this host**
  (`data/conv/`, `assets/`). Those directories are gitignored and not in the repository, so a reviewer cannot
  reproduce these two lines without the owner's client data. In CI (no assets) `content` is exit 77 = NOT RUN, and
  that stays NOT RUN, not PASS.
- The sanitizer line is not printed by the build; it was confirmed afterwards on the artefact
  (`ldd build/ro_test | grep asan`, 27 dynamic ASan symbols), not assumed from the script.
- The `tool cmake` line in `inputs-manifest.txt` records **3.16.9**, the toolchain's CMake in `/opt/mini/bin`, because
  `build-wsl.sh` prepends that `bin` to `PATH`. The host's 4.5.0 is documented in `environment.txt`. Not a defect,
  but a manifest line a reviewer would otherwise misread.

## 6. Package and helper identity

ARM binaries, package and helper hashes: [identity.txt](identity.txt). Points that matter for review:

- The package `build/ROMiyoo-playtest.zip` holds 339 files, 38,440,527 bytes. Two consecutive
  `build.sh package` runs give **different zip sha256** (per-file mtimes) but an identical file set — compare
  `content-manifest-sha256 8b328db4f130c3696ac8569069a09567fdf5b910d0de07c505e2fefacb53466f`, not the zip hash.
- The zip contains real converted content and is therefore **not** committed, per the evidence rules.
- `rod` and `keytap` cross-compiled against this source for QA-017, both with their `*_OWNED_V1` marker and both
  reproducible; they are **not** in the zip. QA-017 has to place them next to `ro_miyoo` and re-hash them there, or
  the candidate identity check will refuse the install.

## 7. Not done here — explicitly

- **No device action of any kind.** No install, no SSH, no launch. `QA-017` startup gate: **NOT RUN** — it needs
  YoshKoz's explicit appointment of one LAN executor, and that appointment was not given for this round.
- `IDENTITY_OK` for a *device* install is **NOT RUN**: the candidate was only identified on the host.
- No shops, no camera matrix, no route, no soak, no map-object audit, no new features (paused scope).
- No merge of `main`, no PR #46 merge, no closing of #31, no repository settings, no monitoring.
- The earlier device segfault report (yaw 1–4 on `prt_fild08`) is untouched by this dossier and remains unresolved.

## 8. Discrepancies against the PR #46 dossier

| Item | `cf52b3f` dossier | This dossier | Why |
|---|---|---|---|
| `ro_miyoo` sha256 | `876d1530…` | `b67efdb4…` | `RO_VERSION` embeds the commit; engine sources identical |
| `libSDL2.a` sha256 | `e36008e6…` | `3615e8c6…` | member mtimes only; 141/141 members identical (§4) |
| `test-pins.sh` | "CI runs it" (not run locally) | run locally: was red, fixed, now 40/0 | §2 |

## 9. PKG-007 acceptance boxes

- [x] Actual compiler/sysroot/SDL/dependency provenance and checksums recorded — `environment.txt`,
      `inputs-manifest.txt`, [identity.txt](identity.txt)
- [x] First missing input/configure error fixed or precisely reported with full logs — inherited `LDFLAGS` cause,
      guard in `build-wsl.sh`, plus the pin defect found and fixed in §2
- [x] Pinned Miyoo backend and link inputs verified, no borrowed application SDL — §3, `backends.txt`, and
      `pin_sdl_backend` refusing fallbacks
- [x] SDK/probe rebuilt from pinned inputs in a second empty own build directory — §4, two further directories
- [x] Clean committed candidate and package manifest delivered; host regressions green — §5, §6

The card is finished for the host phase only: the runtime gate (`QA-017`) and therefore `DEVICE_READY` remain
NOT RUN until the owner appoints one LAN executor.
