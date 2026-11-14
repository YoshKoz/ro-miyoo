# shellcheck shell=bash
# pins.sh: the exact inputs of the Miyoo SDL2 family build (sourced by build-wsl.sh and test-pins.sh).
#
# Every input that goes into libSDL2*.a / libjson-c.a is checked against a pin before anything is built, so a
# moving clone, an unknown tarball or a library left behind by an earlier build cannot slip in unnoticed.
# Sources of the values: docs/sources.md and THIRD_PARTY.md (versions), the upstream repositories (commits),
# and the official release tarballs on github.com/libsdl-org and libsdl.org (identical sha256 on both).

# steward-fu/sdl2 (repository root = steward/; the SDL2 tree is steward/sdl2). SDL 2.0.20, video driver "Mini".
PIN_STEWARD_COMMIT=0631abc8e8916db6f9bc7e2afd0c22913d092a29
# json-c 0.15 (THIRD_PARTY.md). A plain `git clone` of json-c gives the moving default branch (0.19.99 in 11/2026).
PIN_JSONC_TAG=json-c-0.15-20200726
PIN_JSONC_COMMIT=9021cdcdd01fc9dbcbe1f06391848c2ac915212f
PIN_JSONC_URL=https://github.com/json-c/json-c
# name|sha256 of the tarballs in steward/dependency/
PIN_TARBALLS=(
    "SDL2_image-2.8.1.tar.gz|e4cab9a58c347a490c46723c17553b4e12233cd821d3b993a8475a50497f5a3e"
    "SDL2_mixer-2.6.3.tar.gz|7a6ba86a478648ce617e3a5e9277181bc67f7ce9876605eea6affd4a0d6eea8f"
    "SDL2_ttf-2.20.2.tar.gz|9dc71ed93487521b107a2c4a9ca6bf43fb62f6bddd5c26b055e6b91418a22053"
)
# The one local edit build-wsl.sh makes to the steward tree (drops an unused SDL_image.h include).
PIN_STEWARD_EDIT=sdl2/src/video/mini/SDL_video_mini.c

pin_fail() { printf 'PIN FAIL: %s\n' "$*" >&2; return 1; }

# pin_git_commit <dir> <expected commit> <label>: dir is a git checkout at exactly that commit
pin_git_commit() {
    local dir=$1 want=$2 label=$3 have top
    have=$(git -C "$dir" rev-parse --verify -q HEAD 2>/dev/null) || { pin_fail "$label: $dir is not a git checkout (provenance unknown)"; return 1; }
    # A directory without its own .git resolves through the parent work tree (a leftover $WORKDIR/steward under a
    # dotfiles repository, for instance) and would report that repository's HEAD as this directory's provenance.
    # Only a checkout that is its own top level proves where $dir came from.
    top=$(git -C "$dir" rev-parse --show-toplevel 2>/dev/null) || top=
    if [ -z "$top" ] || [ "$(cd "$top" && pwd -P)" != "$(cd "$dir" && pwd -P)" ]; then
        pin_fail "$label: $dir is not its own git checkout (provenance unknown; top level ${top:-unknown})"
        return 1
    fi
    [ "$have" = "$want" ] || { pin_fail "$label: $dir is at $have, pinned $want"; return 1; }
}

# pin_clean_tree <dir> <allowed paths, space separated, or ''> <label>: no tracked, untracked or ignored file differs
# from the checkout except the allowed ones. Ignored files count too: a configure/objects left by an earlier build would be reused.
pin_clean_tree() {
    local dir=$1 allow=$2 label=$3 line path bad=''
    while IFS= read -r line; do
        [ -n "$line" ] || continue
        path=${line:3}; path=${path%/}
        case " $allow " in *" $path "*) continue ;; esac
        bad="$bad $path"
    done < <(git -C "$dir" status --porcelain --untracked-files=normal --ignored=matching -- . 2>/dev/null)
    [ -z "$bad" ] || { pin_fail "$label: unexpected changes in $dir:$bad"; return 1; }
}

# pin_sha256 <file> <expected sha256>
pin_sha256() {
    local f=$1 want=$2 have
    [ -f "$f" ] || { pin_fail "missing input $f"; return 1; }
    have=$(sha256sum "$f" | cut -d' ' -f1)
    [ "$have" = "$want" ] || { pin_fail "$f: sha256 $have, pinned $want"; return 1; }
}

# pin_only_tarballs <dependency dir>: nothing but the pinned tarballs and an optional json-c checkout, so no source
# tree or build directory extracted by an earlier run is reused
pin_only_tarballs() {
    local deps=$1 e name t ok
    [ -d "$deps" ] || { pin_fail "missing dependency directory $deps"; return 1; }
    for e in "$deps"/* "$deps"/.[!.]*; do
        [ -e "$e" ] || continue
        name=$(basename "$e"); ok=0
        [ "$name" = json-c ] && ok=1
        for t in "${PIN_TARBALLS[@]}"; do [ "$name" = "${t%%|*}" ] && ok=1; done
        [ "$ok" = 1 ] || { pin_fail "$deps/$name is not a pinned input (left by an earlier build?); start from a fresh dependency directory"; return 1; }
    done
}

# pin_fresh_prefix <prefix>: the install prefix holds no library yet, so nothing from an earlier build is reused
pin_fresh_prefix() {
    local p=$1 found
    [ -d "$p" ] || return 0
    found=$(find "$p" \( -name '*.a' -o -name '*.so*' \) -print 2>/dev/null | head -n 3)
    [ -z "$found" ] || { pin_fail "install prefix $p already holds libraries (e.g. $(printf '%s' "$found" | head -n1)); use a new empty prefix"; return 1; }
}

# pin_sdl_backend <SDL_config.h>: the configured SDL2 has the Miyoo "Mini" video+audio drivers and no fallback
pin_sdl_backend() {
    local h=$1 d
    [ -f "$h" ] || { pin_fail "missing $h"; return 1; }
    for d in SDL_VIDEO_DRIVER_MINI SDL_AUDIO_DRIVER_MINI; do
        grep -Eq "^#define $d 1" "$h" || { pin_fail "$h: $d is not enabled"; return 1; }
    done
    for d in SDL_VIDEO_DRIVER_DUMMY SDL_VIDEO_DRIVER_OFFSCREEN SDL_VIDEO_DRIVER_X11 SDL_VIDEO_DRIVER_KMSDRM SDL_VIDEO_DRIVER_WAYLAND; do
        if grep -Eq "^#define $d 1" "$h"; then pin_fail "$h: fallback video driver $d is enabled"; return 1; fi
    done
}

# pin_verify_inputs <steward dir> <dependency dir> <prefix>: all pre-build checks; prints one line per input
pin_verify_inputs() {
    local steward=$1 deps=$2 prefix=$3 t name sum
    pin_git_commit "$steward" "$PIN_STEWARD_COMMIT" steward-fu/sdl2 || return 1
    # dependency/ is not part of steward-fu/sdl2; it is checked entry by entry below
    pin_clean_tree "$steward" "$PIN_STEWARD_EDIT dependency" steward-fu/sdl2 || return 1
    pin_only_tarballs "$deps" || return 1
    printf 'input steward-fu/sdl2 %s\n' "$PIN_STEWARD_COMMIT"
    if [ -e "$deps/json-c" ]; then
        pin_git_commit "$deps/json-c" "$PIN_JSONC_COMMIT" json-c || return 1
        pin_clean_tree "$deps/json-c" '' json-c || return 1
        printf 'input json-c %s (%s)\n' "$PIN_JSONC_COMMIT" "$PIN_JSONC_TAG"
    else
        printf 'input json-c %s (%s, to be cloned)\n' "$PIN_JSONC_COMMIT" "$PIN_JSONC_TAG"
    fi
    for t in "${PIN_TARBALLS[@]}"; do
        name=${t%%|*}; sum=${t#*|}
        pin_sha256 "$deps/$name" "$sum" || return 1
        printf 'input %s %s\n' "$name" "$sum"
    done
    pin_fresh_prefix "$prefix" || return 1
    printf 'input prefix %s (empty)\n' "$prefix"
}

# pin_clone_jsonc <dest>: shallow clone of exactly the pinned tag, verified
pin_clone_jsonc() {
    git clone -q --depth 1 --branch "$PIN_JSONC_TAG" "$PIN_JSONC_URL" "$1" && pin_git_commit "$1" "$PIN_JSONC_COMMIT" json-c
}
