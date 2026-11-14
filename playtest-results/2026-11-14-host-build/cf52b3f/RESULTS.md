# Fresh host build of the SDL2 family on PR #46 (`cf52b3f`)

Task: the build assignment from
[PR #46](https://github.com/YoshKoz/ro-miyoo/pull/46#issuecomment-6874328453),
"Open, alleen lokaal uit te voeren". Host only: **no device action was taken**.

| | |
|---|---|
| Session | `YoshKoz-appointed-local-pi` (the owner's appointed local executor) |
| Receipt | `STARTED` posted in the PR comment linked above, before anything ran |
| Branch / commit | `fix/toolchain-input-pins` at `cf52b3f09115a0e4e2821e007db464ba767e4692` |
| Host | CachyOS/Arch, Linux 7.3.0-2-cachyos-bore-lto, 16 cores, GCC 16.2.1, CMake 4.5.0 |
| ARM toolchain | `/opt/mini` GCC 8.2.1 (arm-rel-8.23), sysroot `/opt/mini/arm-buildroot-linux-gnueabihf/sysroot` |
| Workdir | `/home/yoshkoz/scratch/pr46-verify` (fresh: `git clone` of steward-fu/sdl2 at `0631abc8…`, clean tree) |
| Prefix | `/home/yoshkoz/scratch/pr46-verify/prefix` (did not exist before this run) |

Invocation, with no `env -u` workaround and no sysroot json-c:

```
MIYOO_CROSS=/opt/mini/bin/arm-linux-gnueabihf- \
MIYOO_SYSROOT=/opt/mini/arm-buildroot-linux-gnueabihf/sysroot \
[VERIFY_ONLY=1] bash toolchain/build-wsl.sh \
  /home/yoshkoz/scratch/pr46-verify /home/yoshkoz/scratch/pr46-verify/prefix
```

## 1. `VERIFY_ONLY=1`: PASS

Exit 0, [log](verify-only.log). All six inputs matched the pins: steward commit,
json-c `9021cdcd…`, the three tarball sha256s, empty prefix. Two lines matter
beyond "it passed":

```
tool cc arm-linux-gnueabihf-gcc (GNU Toolchain for the A-profile Architecture 8.2-2018-08 (arm-rel-8.23)) 8.2.1 20180802
env cleared: LDFLAGS=-fuse-ld=mold
```

This host shell really did export `LDFLAGS=-fuse-ld=mold`; the new guard cleared
it and recorded it. That is the mechanism the PR predicted, observed instead of
inferred.

One discrepancy worth a reviewer's eye: the manifest records
`tool cmake cmake version 3.16.9`, not this host's 4.5.0. `build-wsl.sh` prepends
the cross-toolchain `bin` to `PATH`, and `/opt/mini/bin/cmake` exists, so the
toolchain's CMake wins. The build is consistent with its own manifest, but the
"host tool versions" line documents the toolchain CMake, not the system one.

## 2. Full build: PASS

Exit 0, 1011 lines, [full log](build.log), [manifest](inputs-manifest.txt).
The M0 gate produced both ARM hard-float ELFs and `readelf` confirms
`Machine: ARM`, `Version5 EABI, hard-float ABI`.

```
hello    5a9d89a032fabfbc0f6afeafa724057f26572c99e41f96bf841f047ad595cb81
fulltest 7cb1875b0f323342fc616394c2a29132d449dd2f5c2d1854db326493bec1d9ec
```

json-c was built from the pin (`json-c-0.15-20200726`, commit `9021cdcd…`), not
taken from the sysroot. It configured and built **without any flag workaround**,
which settles the open question from the device dossier: the earlier json-c
configure failure is explained by the inherited `LDFLAGS`, not by ARM, by CMake
or by json-c itself.

Produced libraries:

| Library | SHA-256 |
|---|---|
| `libSDL2.a` | `e36008e668494f04f224c584097fc242db424bb3520e8cc30a377ccbc20fdf8d` |
| `libSDL2_image.a` | `88b462905738874c1c1ab4d1a6ae5e8d6bc57cab82d15548732568b5ac6f9bee` |
| `libSDL2_mixer.a` | `553ae140cc3a2cfd4f0000e1857a2de9011eaff9db3bcac893e7deb3de9c576f` |
| `libSDL2_ttf.a` | `ff83edea8d0a71557f2920a00117c92e66ae11875495d3de8518d760cacca401` |
| `libjson-c.a` | `66dcfa1e26646f208658082ee95b450852f7e88b3f1e40ebd54c23f83df89a69` |

`libSDL2.a` differs from the `ee11bdc6…` recorded in `ARM-BUILD.md`. The binary
diff is understood, and it is not a code difference.

## 3. Why `libSDL2.a` differs from `ee11bdc6…`

Both archives hold 141 members. Extracting them shows **140 members are
byte-identical**; only `SDL.o` differs (5600 vs 5640 bytes of text, 1874 bytes
different). The extra content is the baked revision string that `src/SDL.c`
compiles in:

```
https://github.com/steward-fu/sdl2@0631abc8e8916db6f9bc7e2afd0c22913d092a29 548a530774413b
```

The earlier prefix was produced from a non-git copy of the same sources, so
`SDL_REVISION` carried no commit URL; this run used a real checkout at the pinned
commit, as `pin_git_commit` now requires. Same compiler (`GCC 8.2.1`, confirmed
in both archives), same options, same code.

Consequence for review: an archive sha256 is **not** a reproducibility test for
this family, because build metadata lives inside `SDL.o`. Compare member objects
(as done here) or the linked game binary instead. The `inputs-manifest.txt` is
the right place to pin inputs; the output hashes are only a fingerprint of one
build under one workdir.

## 4. Warnings

Eight compiler/configure warnings, none fatal. The three that a reviewer might
want tracked:

```
warning: refs/tags/json-c-0.15-20200726 da405092… is not a commit!   (annotated tag, expected)
configure.ac:328: warning: The macro `AC_HEADER_STDC' is obsolete.   (steward tree, upstream)
sdl2/src/audio/mini/SDL_audio_mini.h:10: warning: "_THIS" redefined  (upstream port)
```

## 5. Not done here

- No device access, no installs, no changes to the card.
- No ARM build of the game against this new prefix inside the verified run: the
  assignment asked for the SDL2 family and its manifest. It was done afterwards as
  an extra link check and is recorded below.

## 6. Extra: does the pinned prefix link the game?

`SDLC=<workdir> bash build.sh arm` against this prefix (symlink `install -> prefix`)
exits 0 and produces a stripped ARM hard-float `build/ro_miyoo`:

| | |
|---|---|
| SHA-256 | `876d153079b7c13d586e818c4ec49ea22fb5691b2af2231cadc87605f7181f9e` |
| Size | 1,412,380 bytes (documented build: 1,412,396) |
| `NEEDED` | identical list to `ARM-BUILD.md` (13 entries, verified with `diff`) |
| `.comment` | same GCC 8.2.1 arm-rel-8.23 |
| Embedded revision | `https://github.com/steward-fu/sdl2@0631abc8…548a530…` |

The binary hash differs from `023a19dc…` by design: `SDL_GetRevision()`'s string is
compiled in, and this tree is a real checkout. That also makes a byte-level `cmp`
useless once the string length changes (every later offset shifts), so the useful
checks are the `NEEDED` list, the compiler stamp and the embedded revision.

This says nothing about runtime behaviour: **no device action was taken**, so the
startup gate for this binary is NOT RUN.
- The host test suites were not re-run by me for this branch; CI runs
  `toolchain/test-pins.sh` in the lint job.
