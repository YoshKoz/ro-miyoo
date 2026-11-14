#!/usr/bin/env bash
# shellcheck disable=SC1091,SC2015,SC2016  # fixtures are sourced from temp dirs; ok/bad always succeed
# test-pins.sh: offline tests for toolchain/pins.sh and the input guard in build-wsl.sh (PKG-007).
#
# Builds throw-away git repos and tarballs in a temp dir, points a copy of the pins at them and checks that good
# inputs pass and every known bad input is refused before anything is built. Needs only bash, git and sha256sum;
# no ARM toolchain, network or SDK. Run: bash toolchain/test-pins.sh
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
export GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_NOSYSTEM=1
# Keep git from walking out of the fixtures: a host whose TMPDIR lives inside a work tree ($HOME/tmp in a dotfiles
# repository, for example) would otherwise resolve the throw-away directories against that repository.
export GIT_CEILING_DIRECTORIES="$T"
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@t GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@t
pass=0; fail=0
ok()  { pass=$((pass + 1)); echo "ok   $*"; }
bad() { fail=$((fail + 1)); echo "FAIL $*"; }

# --- fixtures -------------------------------------------------------------------------------------------------------
mkrepo() {  # mkrepo <dir> <file>...: git repo with one commit holding the given files
    local d=$1; shift
    mkdir -p "$d"; git -C "$d" init -q
    for f in "$@"; do mkdir -p "$d/$(dirname "$f")"; echo "$f" > "$d/$f"; done
    git -C "$d" add -A; git -C "$d" commit -qm init
}
fixture() {  # fixture <workdir>: fresh steward checkout + dependency/ with tarballs + pins pointing at them
    local w=$1
    mkrepo "$w/steward" sdl2/src/video/mini/SDL_video_mini.c sdl2/configure.ac mini/lib/x prebuilt/640x480/x
    printf 'sdl2/build/\nsdl2/configure\n' > "$w/steward/.gitignore"
    git -C "$w/steward" add .gitignore; git -C "$w/steward" commit -qm ignore
    mkdir -p "$w/steward/dependency"
    local n
    for n in SDL2_image-2.8.1 SDL2_mixer-2.6.3 SDL2_ttf-2.20.2; do
        mkdir -p "$w/src/$n"; echo "$n" > "$w/src/$n/README"
        tar -czf "$w/steward/dependency/$n.tar.gz" -C "$w/src" "$n"
    done
    mkrepo "$w/jsonc-upstream" CMakeLists.txt
    git -C "$w/jsonc-upstream" tag json-c-test
    {
        cat "$HERE/pins.sh"
        echo "PIN_STEWARD_COMMIT=$(git -C "$w/steward" rev-parse HEAD)"
        echo "PIN_JSONC_TAG=json-c-test"
        echo "PIN_JSONC_COMMIT=$(git -C "$w/jsonc-upstream" rev-parse HEAD)"
        echo "PIN_JSONC_URL=file://$w/jsonc-upstream"
        echo "PIN_TARBALLS=("
        for n in SDL2_image-2.8.1 SDL2_mixer-2.6.3 SDL2_ttf-2.20.2; do
            echo "  \"$n.tar.gz|$(sha256sum "$w/steward/dependency/$n.tar.gz" | cut -d' ' -f1)\""
        done
        echo ")"
    } > "$w/pins.sh"
}
verify() {  # verify <workdir> [prefix]: run pin_verify_inputs in a subshell with the fixture pins
    local w=$1 p=${2:-$1/install}
    ( . "$w/pins.sh"; pin_verify_inputs "$w/steward" "$w/steward/dependency" "$p" ) > "$w/verify.log" 2>&1
}
expect_pass() { local name=$1; shift; if "$@"; then ok "$name"; else bad "$name (expected pass)"; cat "$T/last/verify.log" 2>/dev/null || true; fi; }
expect_refuse() {  # expect_refuse <name> <log pattern> <cmd...>: command fails and says why
    local name=$1 pat=$2; shift 2
    if "$@"; then bad "$name (bad input accepted)"; return; fi
    if grep -q -- "$pat" "$T/last/verify.log"; then ok "$name"; else bad "$name (refused, but not with '$pat')"; cat "$T/last/verify.log"; fi
}
new() { rm -rf "$T/last"; fixture "$T/last"; W=$T/last; }

# --- positives ------------------------------------------------------------------------------------------------------
new; expect_pass "fresh pinned inputs pass" verify "$W"
new; echo edit >> "$W/steward/$( . "$W/pins.sh"; echo "$PIN_STEWARD_EDIT")"
expect_pass "the one allowed steward edit passes" verify "$W"
new; ( . "$W/pins.sh"; pin_clone_jsonc "$W/steward/dependency/json-c" ) > "$W/verify.log" 2>&1 && ok "pin_clone_jsonc clones the pinned tag" || bad "pin_clone_jsonc"
expect_pass "pinned json-c checkout passes" verify "$W"
new; mkdir -p "$W/install/include"; expect_pass "existing prefix without libraries passes" verify "$W"
new; git -C "$W" init -q; echo x > "$W/marker"; git -C "$W" add -A; git -C "$W" commit -qm outer
expect_pass "steward inside another work tree keeps its own provenance" verify "$W"

# --- negatives ------------------------------------------------------------------------------------------------------
new; echo x > "$W/steward/sdl2/new.c"; git -C "$W/steward" add -A; git -C "$W/steward" commit -qm moved
expect_refuse "steward at another commit" "pinned" verify "$W"
new; rm -rf "$W/steward/.git"; expect_refuse "steward without git (unknown provenance)" "not a git checkout" verify "$W"
new; git -C "$W" init -q; echo x > "$W/marker"; git -C "$W" add -A; git -C "$W" commit -qm outer
rm -rf "$W/steward/.git"
expect_refuse "steward without git inside another work tree" "not its own git checkout" verify "$W"
new; echo x >> "$W/steward/sdl2/configure.ac"; expect_refuse "unexpected tracked edit in steward" "unexpected changes" verify "$W"
new; echo x > "$W/steward/sdl2/stray.c"; expect_refuse "untracked file in steward" "unexpected changes" verify "$W"
new; mkdir -p "$W/steward/sdl2/build"; echo o > "$W/steward/sdl2/build/SDL.lo"
expect_refuse "ignored objects of an earlier build in steward" "unexpected changes" verify "$W"
new; echo x > "$W/steward/sdl2/configure"; expect_refuse "stale generated configure in steward" "unexpected changes" verify "$W"
new; echo tamper >> "$W/steward/dependency/SDL2_ttf-2.20.2.tar.gz"; expect_refuse "tarball with wrong sha256" "sha256" verify "$W"
new; rm "$W/steward/dependency/SDL2_mixer-2.6.3.tar.gz"; expect_refuse "missing tarball" "missing input" verify "$W"
new; mkdir -p "$W/steward/dependency/SDL2_ttf-2.20.2"; expect_refuse "extracted tree of an earlier run" "not a pinned input" verify "$W"
new; git clone -q "$W/jsonc-upstream" "$W/steward/dependency/json-c"
echo x > "$W/jsonc-upstream/next.c"; git -C "$W/jsonc-upstream" add -A; git -C "$W/jsonc-upstream" commit -qm next
git -C "$W/steward/dependency/json-c" pull -q
expect_refuse "json-c on the moving default branch" "pinned" verify "$W"
new; ( . "$W/pins.sh"; pin_clone_jsonc "$W/steward/dependency/json-c" ) >/dev/null 2>&1
mkdir -p "$W/steward/dependency/json-c/build"; echo o > "$W/steward/dependency/json-c/build/CMakeCache.txt"
expect_refuse "json-c with an old build directory" "unexpected changes" verify "$W"
new; mkdir -p "$W/install/lib"; echo a > "$W/install/lib/libSDL2.a"; expect_refuse "prefix with a library of an earlier build" "already holds libraries" verify "$W"
new; mkdir -p "$W/sys/lib"; echo a > "$W/sys/lib/libSDL2-2.0.so.0"; expect_refuse "prefix holding a foreign SDL runtime" "already holds libraries" verify "$W" "$W/sys"

# --- backend check on SDL_config.h ----------------------------------------------------------------------------------
cfg() { mkdir -p "$T/last"; printf '%s\n' "$@" > "$T/last/SDL_config.h"; ( . "$HERE/pins.sh"; pin_sdl_backend "$T/last/SDL_config.h" ) > "$T/last/verify.log" 2>&1; }
expect_pass "Mini video+audio config passes" cfg '#define SDL_VIDEO_DRIVER_MINI 1' '#define SDL_AUDIO_DRIVER_MINI 1' '/* #undef SDL_VIDEO_DRIVER_DUMMY */'
expect_refuse "config without the Mini video driver" "SDL_VIDEO_DRIVER_MINI is not enabled" cfg '#define SDL_AUDIO_DRIVER_MINI 1' '#define SDL_VIDEO_DRIVER_DUMMY 1'
expect_refuse "config without the Mini audio driver" "SDL_AUDIO_DRIVER_MINI is not enabled" cfg '#define SDL_VIDEO_DRIVER_MINI 1'
expect_refuse "config with a dummy fallback" "SDL_VIDEO_DRIVER_DUMMY" cfg '#define SDL_VIDEO_DRIVER_MINI 1' '#define SDL_AUDIO_DRIVER_MINI 1' '#define SDL_VIDEO_DRIVER_DUMMY 1'
expect_refuse "config with an X11 fallback" "SDL_VIDEO_DRIVER_X11" cfg '#define SDL_VIDEO_DRIVER_MINI 1' '#define SDL_AUDIO_DRIVER_MINI 1' '#define SDL_VIDEO_DRIVER_X11 1'
rm -f "$T/last/SDL_config.h"
( . "$HERE/pins.sh"; pin_sdl_backend "$T/last/SDL_config.h" ) > "$T/last/verify.log" 2>&1 && bad "missing SDL_config.h accepted" || ok "missing SDL_config.h refused"

# --- build-wsl.sh end to end (VERIFY_ONLY, against a copy that sources the fixture pins) ----------------------------
wsl() {  # wsl <workdir> [prefix]
    local w=$1
    mkdir -p "$w/tc"; cp "$HERE/build-wsl.sh" "$w/tc/build-wsl.sh"; cp "$w/pins.sh" "$w/tc/pins.sh"
    VERIFY_ONLY=1 MIYOO_CROSS="$w/no-such-cross-" MIYOO_SYSROOT="$w/sysroot" bash "$w/tc/build-wsl.sh" "$w" ${2:+"$2"} > "$w/verify.log" 2>&1
}
new; expect_pass "build-wsl.sh VERIFY_ONLY passes on pinned inputs" wsl "$W"
grep -q '^input steward-fu/sdl2 ' "$W/out/inputs-manifest.txt" && grep -q '^tool cc ' "$W/out/inputs-manifest.txt" \
    && ok "inputs-manifest.txt written" || bad "inputs-manifest.txt"
new; LDFLAGS=-fuse-ld=mold CFLAGS=-O0 expect_pass "build-wsl.sh with inherited host flags passes the input check" wsl "$W"
grep -q '^env cleared: CFLAGS=-O0 LDFLAGS=-fuse-ld=mold$' "$W/out/inputs-manifest.txt" \
    && ok "inherited CFLAGS/LDFLAGS cleared and recorded" || { bad "inherited flags not cleared"; grep '^env' "$W/out/inputs-manifest.txt" || true; }
new; ( unset CFLAGS CXXFLAGS CPPFLAGS LDFLAGS LIBS CMAKE_TOOLCHAIN_FILE PKG_CONFIG_PATH PKG_CONFIG_LIBDIR; wsl "$W" ) \
    && grep -q '^env cleared: none$' "$W/out/inputs-manifest.txt" && ok "clean environment records nothing cleared" || bad "clean environment manifest"
new; mkdir -p "$W/install/lib"; echo a > "$W/install/lib/libjson-c.a"
expect_refuse "build-wsl.sh refuses a reused libjson-c.a (e.g. copied from the sysroot)" "already holds libraries" wsl "$W"
grep -q "nothing built" "$W/verify.log" && [ ! -e "$W/out/inputs-manifest.txt" ] && ok "refusal leaves no manifest" || bad "refusal leaves no manifest"
new; echo tamper >> "$W/steward/dependency/SDL2_image-2.8.1.tar.gz"; expect_refuse "build-wsl.sh refuses a wrong tarball" "sha256" wsl "$W"

# --- static checks on build-wsl.sh: the original fault must stay gone ------------------------------------------------
S=$HERE/build-wsl.sh
if grep -Eq 'git clone[^|]*json-c' "$S"; then bad "build-wsl.sh still clones json-c directly (unpinned)"; else ok "no direct json-c clone in build-wsl.sh"; fi
grep -q 'pin_clone_jsonc' "$S" && ok "json-c comes from pin_clone_jsonc" || bad "pin_clone_jsonc not used"
grep -q 'pin_sdl_backend "$PREFIX/include/SDL2/SDL_config.h"' "$S" && ok "backend checked after the SDL2 install" || bad "backend check missing"
v=$(grep -n 'pin_verify_inputs' "$S" | head -n1 | cut -d: -f1); b=$(grep -n '^# --- 1\.' "$S" | head -n1 | cut -d: -f1)
[ -n "$v" ] && [ -n "$b" ] && [ "$v" -lt "$b" ] && ok "inputs verified before step 1" || bad "pin_verify_inputs not before the first build step"
c=$(grep -n 'unset "\$v"' "$S" | head -n1 | cut -d: -f1)
[ -n "$c" ] && [ -n "$b" ] && [ "$c" -lt "$b" ] && ok "inherited flags cleared before step 1" || bad "inherited flags not cleared before the first build step"
# the guard catches what the original script let through: its json-c clone line, fed to the static check above
orig='  [ -d "$DEPS/json-c" ] || git clone --depth 1 https://github.com/json-c/json-c "$DEPS/json-c"'
printf '%s\n' "$orig" | grep -Eq 'git clone[^|]*json-c' && ok "static check rejects the original unpinned clone line" || bad "static check misses the original line"

echo "pins: $pass passed, $fail failed"
[ "$fail" = 0 ]
