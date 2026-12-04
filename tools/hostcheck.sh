#!/usr/bin/env bash
# Original fixtures + real SDL/main/UI loop; never SSH, client assets or personal saves.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
out=$(mktemp -d "$PWD/build/hostcheck-XXXXXXXX")
printf 'Host integration evidence: %s\n' "$out"
cc=${CC:-gcc}
# shellcheck disable=SC2054  # Commas belong to the single GCC sanitizer option.
san=(-fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all)
# Strict C99 on glibc needs this feature macro for the POSIX putenv declaration.
flags=(-std=c99 -D_DEFAULT_SOURCE -O1 -g -Wall -Wextra -Iengine "${san[@]}")
# Font install paths differ per distribution (Debian, Fedora, Arch); accept any
# of them, then fall back to fontconfig before giving up.
font=${FONT:-}
if [ -z "$font" ] || [ ! -f "$font" ]; then
    font=
    for candidate in \
        /usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf \
        /usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf \
        /usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf \
        /usr/share/fonts/liberation/LiberationSans-Regular.ttf \
        /usr/share/fonts/liberation2/LiberationSans-Regular.ttf; do
        if [ -f "$candidate" ]; then font=$candidate; break; fi
    done
fi
if [ -z "$font" ] && command -v fc-match >/dev/null 2>&1; then
    font=$(fc-match -f '%{file}' 'Liberation Sans' 2>/dev/null || true)
fi
if [ -z "$font" ] || [ ! -f "$font" ]; then
    echo "BLOCKED: install fonts-liberation or set FONT" >&2
    exit 2
fi
git rev-parse HEAD > "$out/commit.txt"
git status --porcelain > "$out/worktree-status.txt"
"$cc" --version > "$out/compiler-version.txt"
sha256sum engine/*.c engine/*.h tools/hostcheck.sh tools/*host*.py > "$out/source-sha256.txt"
# White-box cache regression uses only a one-cell original texture.
# shellcheck disable=SC2046
"$cc" "${flags[@]}" -o "$out/ro_ground_prof" engine/test_ground_prof.c \
    engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/atlas.c engine/soft_gfx.c \
    $(pkg-config --cflags --libs sdl2 SDL2_ttf) -lm
"$out/ro_ground_prof" > "$out/ground-prof.log" 2>&1
# shellcheck disable=SC2046
"$cc" "${flags[@]}" -Dmain=ro_game_main -c engine/main.c -o "$out/main.o" $(pkg-config --cflags sdl2)
# shellcheck disable=SC2046
"$cc" "${flags[@]}" -o "$out/ro_host_loop" "$out/main.o" \
    engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/atlas.c engine/soft_gfx.c engine/render.c engine/ui.c engine/audio.c engine/net.c \
    engine/test_host_loop.c $(pkg-config --cflags --libs sdl2 SDL2_ttf SDL2_mixer) -lm \
    -Wl,--wrap=SDL_PollEvent,--wrap=SDL_GetKeyboardState,--wrap=SDL_GetTicks64,--wrap=ro_tick
# shellcheck disable=SC2046
"$cc" "${flags[@]}" -o "$out/ro_host_edges" "$out/main.o" \
    engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/atlas.c engine/soft_gfx.c engine/render.c engine/ui.c engine/audio.c engine/net.c \
    engine/test_host_edges.c $(pkg-config --cflags --libs sdl2 SDL2_ttf SDL2_mixer) -lm \
    -Wl,--wrap=SDL_PollEvent,--wrap=SDL_GetKeyboardState,--wrap=SDL_GetTicks64,--wrap=ro_tick
for fault in none missing-warp missing-npc skip-buy missing-save; do
    case_dir=$out/$fault
    mkdir -p "$case_dir/assets/fonts"
    cp "$font" "$case_dir/assets/fonts/LiberationSans-Regular.ttf"
    if [[ "$fault" = missing-warp || "$fault" = missing-npc ]]; then
        python3 tools/gen_host_fixtures.py "$case_dir/assets" --fault "$fault"
    else
        python3 tools/gen_host_fixtures.py "$case_dir/assets"
    fi
    rc=0
    (cd "$case_dir" && timeout 60 "$out/ro_host_loop" "$fault") > "$case_dir/run.log" 2>&1 || rc=$?
    python3 tools/check_host_loop.py "$case_dir" "$rc" "$fault"
    if [ "$fault" = none ]; then
        rc=0
        (cd "$case_dir" && timeout 60 "$out/ro_host_loop" verify-reload) > "$case_dir/reload.log" 2>&1 || rc=$?
        python3 tools/check_host_loop.py "$case_dir" "$rc" verify-reload
        python3 tools/test_host_evidence.py "$case_dir"
        python3 -O tools/test_host_evidence.py "$case_dir"
    fi
done
for scenario in poor exact full stack stack-cap hold-buy cycles cancel; do
    case_dir=$out/edges/$scenario
    mkdir -p "$case_dir/assets/fonts"
    cp "$font" "$case_dir/assets/fonts/LiberationSans-Regular.ttf"
    python3 tools/gen_host_fixtures.py "$case_dir/assets"
    rc=0
    (cd "$case_dir" && timeout 60 "$out/ro_host_edges" "$scenario") > "$case_dir/normal.log" 2>&1 || rc=$?
    python3 tools/check_host_edges.py "$case_dir" "$rc" "$scenario" normal
    for cycle in 1 2 3 4 5; do
        rc=0
        (cd "$case_dir" && timeout 60 "$out/ro_host_edges" "$scenario" "reload-$cycle") > "$case_dir/reload-$cycle.log" 2>&1 || rc=$?
        python3 tools/check_host_edges.py "$case_dir" "$rc" "$scenario" "reload-$cycle"
    done
done
python3 tools/test_host_edges_evidence.py "$out/edges/stack"
python3 -O tools/test_host_edges_evidence.py "$out/edges/stack"
# ENG-008: held input across a map change, and a release that never arrives (dead injector).
hold_dir=$out/hold
mkdir -p "$hold_dir/assets/fonts"
cp "$font" "$hold_dir/assets/fonts/LiberationSans-Regular.ttf"
python3 tools/gen_host_fixtures.py "$hold_dir/assets"
# shellcheck disable=SC2046
"$cc" "${flags[@]}" -o "$out/ro_input_hold" "$out/main.o" \
    engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/atlas.c engine/soft_gfx.c engine/render.c engine/ui.c engine/audio.c engine/net.c \
    engine/test_input_hold.c $(pkg-config --cflags --libs sdl2 SDL2_ttf SDL2_mixer) -lm \
    -Wl,--wrap=SDL_PollEvent,--wrap=SDL_GetKeyboardState,--wrap=SDL_GetTicks64,--wrap=ro_tick
hold_rc=0
(cd "$hold_dir" && timeout 60 "$out/ro_input_hold") > "$hold_dir/run.log" 2>&1 || hold_rc=$?
python3 tools/check_input_hold.py "$hold_dir" "$hold_rc"
python3 tools/test_shot_transition.py
printf 'Host integration and all negative cases passed. Evidence: %s\n' "$out"
