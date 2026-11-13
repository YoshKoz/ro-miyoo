#!/usr/bin/env bash
# Original fixtures + real SDL/main/UI loop; never SSH, client assets or personal saves.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
out=$(mktemp -d "$PWD/build/hostcheck-XXXXXXXX")
printf 'Host integration evidence: %s\n' "$out"
# shellcheck disable=SC2054  # Commas belong to the single GCC sanitizer option.
san=(-fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all)
flags=(-std=c99 -O1 -g -Wall -Wextra -Iengine "${san[@]}")
font=${FONT:-/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf}
if [ ! -f "$font" ]; then
    font=/usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf
fi
[ -f "$font" ] || { echo "BLOCKED: install fonts-liberation or set FONT" >&2; exit 2; }
git rev-parse HEAD > "$out/commit.txt"
git status --porcelain > "$out/worktree-status.txt"
sha256sum engine/*.c engine/*.h tools/hostcheck.sh tools/*host*.py > "$out/source-sha256.txt"
# shellcheck disable=SC2046
gcc "${flags[@]}" -Dmain=ro_game_main -c engine/main.c -o "$out/main.o" $(pkg-config --cflags sdl2)
# shellcheck disable=SC2046
gcc "${flags[@]}" -o "$out/ro_host_loop" "$out/main.o" \
    engine/core.c engine/assets.c engine/atlas.c engine/soft_gfx.c engine/render.c engine/ui.c engine/audio.c \
    engine/test_host_loop.c $(pkg-config --cflags --libs sdl2 SDL2_ttf SDL2_mixer) -lm \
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
printf 'Host integration and all negative cases passed. Evidence: %s\n' "$out"
