#!/usr/bin/env bash
# Build ro-miyoo. Usage: ./build.sh [assets|catalog|test|content|route|shops|host|ui|yaw|monsters|decor-check|playtest-fixtures|arm|armtest|soak|bench|package|package-release|all]
#
# Paths are configurable through the environment (defaults in brackets):
#   MIYOO_CROSS    cross prefix        [/opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-]
#   MIYOO_SYSROOT  target sysroot      [/opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot]
#   SDLC           SDL2 build dir from toolchain/build-wsl.sh (install/ + steward/) [/tmp/sdlc]
#   FONT           TTF to use as the game's text font; overrides the Malgun Gothic subset built from
#                  data/raw/fonts/malgun.ttf, and falls back to the first Liberation Sans found
# steward-fu mini_toolchain example:
#   MIYOO_CROSS=/opt/mini/bin/arm-linux-gnueabihf- \
#   MIYOO_SYSROOT=/opt/mini/arm-buildroot-linux-gnueabihf/sysroot ./build.sh all
set -euo pipefail
cd "$(dirname "$0")"

SRC=(engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/atlas.c engine/soft_gfx.c engine/render.c engine/ui.c engine/audio.c engine/net.c engine/main.c)
# CC picks the host compiler (gcc or clang); the ARM build always uses the cross prefix below.
CC="${CC:-gcc}"
# EXTRA_CFLAGS appends flags for a stricter local or CI run, e.g. EXTRA_CFLAGS=-Werror.
EXTRA=()
if [ -n "${EXTRA_CFLAGS:-}" ]; then
    read -r -a EXTRA <<< "$EXTRA_CFLAGS"
fi
CFLAGS=(-std=c99 -O2 -Wall -Wextra -Iengine "${EXTRA[@]}")
ARMFLAGS=(-march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard)
CROSS="${MIYOO_CROSS:-/opt/miyoomini-toolchain/usr/bin/arm-linux-gnueabihf-}"
SYSROOT="${MIYOO_SYSROOT:-/opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot}"
SDLC="${SDLC:-/tmp/sdlc}"
# safe.directory: on WSL the checkout under /mnt/c is owned by another uid and
# plain `git describe` fails there (the 2026-11-12 device log said "unknown").
VERSION="${RO_VERSION:-$(git -c safe.directory='*' describe --always --dirty 2>/dev/null || echo unknown)}"

find_font() {
    if [ -n "${FONT:-}" ]; then echo "$FONT"; return; fi
    for f in /usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf \
             /usr/share/fonts/truetype/liberation2/LiberationSans-Regular.ttf \
             /usr/share/fonts/liberation/LiberationSans-Regular.ttf \
             /usr/share/fonts/liberation-sans/LiberationSans-Regular.ttf; do
        [ -f "$f" ] && { echo "$f"; return; }
    done
    # fontconfig may supply a compatible installed face on distributions without Liberation.
    if command -v fc-match >/dev/null 2>&1; then
        f=$(fc-match -f '%{file}' 'Liberation Sans' 2>/dev/null || true)
        [ -f "$f" ] && { echo "$f"; return; }
    fi
    echo "no usable system font found; set FONT=" >&2
    return 1
}

# Stage engine assets. Converted RO assets (data/conv, from your own data.grf)
# are used when present; the asset-free playtest map is always generated.
# RO_DATA=<dir> with data.grf, extract-grf.mjs, rathena/ (and optionally BGM/) converts that client data into
# data/conv first when no map is converted yet. data/ and assets/ are local only and never committed.
assets() {
    local wanted
    wanted=$(tools/ro_assets.sh --list-maps)
    # "any .rmap exists" is not "the set is ready": a partial or stale inventory used to stop the
    # first-ring conversion for good. Convert unless the gate says the wanted set is complete and
    # every decoration file is in a format this build reads (tools/asset_gate.py).
    if [ -n "${RO_DATA:-}" ] && ! python3 tools/asset_gate.py --conv data/conv --maps "$wanted" >/dev/null 2>&1; then
        local need
        for need in "$RO_DATA/data.grf" "$RO_DATA/extract-grf.mjs" "$RO_DATA/rathena"; do
            [ -e "$need" ] || { echo "assets: RO_DATA has no $need" >&2; return 1; }
        done
        if [ -z "${BGM_DIR:-}" ] && [ -d "$RO_DATA/BGM" ]; then export BGM_DIR="$RO_DATA/BGM"; fi
        tools/ro_assets.sh "$RO_DATA/data.grf" "$RO_DATA/extract-grf.mjs" "$RO_DATA/rathena"
    fi
    mkdir -p assets/sprites assets/maps assets/fonts
    if compgen -G "data/conv/sprites/*.rspr" >/dev/null; then
        cp data/conv/sprites/*.png data/conv/sprites/*.rspr assets/sprites/
        echo "assets: RO sprites from data/conv"
    else
        echo "assets: no data/conv sprites, engine will use placeholder sprites"
    fi
    # every converted map: walk grid, ground, decor, spawns/warps/bgm (tools/ro_assets.sh)
    for f in data/conv/maps/*.rmap; do
        [ -f "$f" ] || continue
        m=$(basename "$f" .rmap)
        for ext in .rmap .rgnd _ground.png .rdec .rinfo .rnpc; do
            [ -f "data/conv/maps/$m$ext" ] && cp "data/conv/maps/$m$ext" assets/maps/
        done
        if [ -d "data/conv/decor/$m" ]; then
            mkdir -p "assets/decor/$m"
            cp "data/conv/decor/$m"/*.png "assets/decor/$m/"
        fi
        echo "assets: map $m from data/conv"
    done
    if compgen -G "data/conv/icons/*.png" >/dev/null; then
        mkdir -p assets/icons
        cp data/conv/icons/*.png assets/icons/
        echo "assets: $(find assets/icons -name '*.png' | wc -l) item icons from data/conv"
    fi
    # window chrome (tools/ro_ui.py): basic_interface/ flat, menu_icon/ as its own subdirectory
    if compgen -G "data/conv/ui/basic_interface/*.png" >/dev/null; then
        mkdir -p assets/ui
        rm -f assets/ui/*.png                      # a shrunk conversion must not leave stale pieces behind
        cp data/conv/ui/basic_interface/*.png assets/ui/
        if [ -d data/conv/ui/menu_icon ]; then
            rm -rf assets/ui/menu_icon
            cp -r data/conv/ui/menu_icon assets/ui/
        fi
        echo "assets: $(find assets/ui -name '*.png' | wc -l) ui bitmaps from data/conv"
    fi
    if [ -f data/conv/effects/ring_blue.png ]; then
        mkdir -p assets/effects
        cp data/conv/effects/ring_blue.png assets/effects/
    fi
    for d in wav bgm; do
        if [ -d "data/conv/$d" ] && [ -n "$(ls -A "data/conv/$d")" ]; then
            mkdir -p "assets/$d"
            cp "data/conv/$d"/* "assets/$d/"
            echo "assets: $(find "assets/$d" -type f | wc -l) $d files from data/conv"
        fi
    done
    if [ -f data/conv/db/mobs.rdb ]; then
        mkdir -p assets/db
        cp data/conv/db/mobs.rdb data/conv/db/items.rdb assets/db/
        echo "assets: game db from data/conv"
    fi
    python3 tools/gen_playtest_map.py assets/maps/playtest.txt
    # text font: Malgun Gothic (the Windows face that replaced Gulim, which the client uses) subset to the glyphs
    # the game prints; FONT= overrides with any TTF, and without either source Liberation Sans is used.
    if [ -n "${FONT:-}" ]; then
        cp "$FONT" assets/fonts/ro_font.ttf
    elif [ -f data/raw/fonts/malgun.ttf ] && python3 -c "import fontTools" 2>/dev/null; then
        python3 tools/ro_font.py data/raw/fonts/malgun.ttf assets/fonts/ro_font.ttf
    elif [ -f data/raw/fonts/malgun.ttf ] && command -v uv >/dev/null 2>&1; then
        uv run --quiet --with fonttools python tools/ro_font.py data/raw/fonts/malgun.ttf assets/fonts/ro_font.ttf
    else
        local fallback_font
        fallback_font=$(find_font)
        cp "$fallback_font" assets/fonts/ro_font.ttf
        printf 'assets: no usable Malgun subsetter/source; using %s (override with FONT=)\n' "$fallback_font"
    fi
    rm -f assets/fonts/LiberationSans-Regular.ttf   # the name the font had before tools/ro_font.py
    # Report what actually got staged against the wanted set. rc 3 means every check ran and the set
    # is short (a partial slice is a normal state), so this never fails the asset step.
    python3 tools/asset_gate.py --conv assets --maps "$wanted" || true
    # The Onion app icon is cosmetic: without uv or Pillow, stage without one instead of failing the
    # asset step, so `assets` (and the CI golden-frame job) needs no network or Python packages.
    if [ -f data/conv/icon.png ]; then cp data/conv/icon.png assets/icon.png
    elif command -v uv >/dev/null 2>&1; then uv run --quiet tools/gen_icon.py assets/icon.png
    else rm -f assets/icon.png; echo "assets: no uv, staging without an app icon"; fi
    du -sh assets
}

# ASan/UBSan flags into san[] when the host compiler supports them, else empty.
sanitizers() {
    # shellcheck disable=SC2054  # the comma is part of the -fsanitize value
    san=(-fsanitize=address,undefined,float-cast-overflow -fno-sanitize-recover=all)
    if ! echo 'int main(void){return 0;}' | "$CC" -x c - "${san[@]}" -o build/.santest 2>/dev/null; then san=(); fi
    rm -f build/.santest
}

# Catalogue gate: a missing or stale row means content is untracked. Needs the
# local converted assets; without them the gate is NOT RUN, never a pass.
catalog() {
    if [ ! -d data/conv ]; then
        echo "catalog: NOT RUN (no data/conv)"
        return 0
    fi
    python3 tools/ro_catalog.py check --drift
}

# Unit + regression tests, with ASan/UBSan when the host compiler supports it.
test_() {
    mkdir -p build
    catalog
    python3 tools/test_ro_catalog.py
    local san; sanitizers
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_test engine/core.c engine/npcvm.c engine/ro_jobs.c engine/test_headless.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_regress engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/test_regress.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_soft engine/soft_gfx.c engine/test_soft.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_gameplay engine/core.c engine/npcvm.c engine/ro_jobs.c engine/test_gameplay.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_monsters engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/test_monsters.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_mvp_combat engine/core.c engine/npcvm.c engine/ro_jobs.c engine/test_mvp_combat.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_jobs engine/ro_jobs.c engine/test_jobs.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_uiwin engine/core.c engine/npcvm.c engine/ro_jobs.c engine/ui.c engine/test_ui_windows.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_skills engine/core.c engine/npcvm.c engine/ro_jobs.c engine/ui.c engine/test_skills.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_rule_bounds engine/core.c engine/npcvm.c engine/ro_jobs.c engine/test_rule_bounds.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_db_scale engine/core.c engine/npcvm.c engine/ro_jobs.c engine/test_db_scale.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_items_sys engine/core.c engine/npcvm.c engine/ro_jobs.c engine/test_items_systems.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_net engine/core.c engine/npcvm.c engine/ro_jobs.c engine/net.c engine/test_net.c -lm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_save_v11 engine/core.c engine/npcvm.c engine/ro_jobs.c \
        engine/test_save_v11.c -lm
    (cd build && ./ro_test && ./ro_regress && ./ro_soft && ./ro_gameplay && ./ro_monsters && ./ro_mvp_combat && ./ro_jobs && ./ro_uiwin && ./ro_skills && ./ro_rule_bounds && ./ro_db_scale && ./ro_items_sys && ./ro_net && ./ro_save_v11)
    # NPC scripts: compiler unit tests, then the engine runs scripts that tools/ro_npc.py compiled from a fixture
    python3 tools/test_ro_npc.py
    python3 tools/test_script_census.py
    rm -rf build/npcvm
    python3 tools/test_ro_npc.py --fixture build/npcvm
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_npcvm engine/core.c engine/npcvm.c engine/ro_jobs.c engine/ui.c \
        engine/test_npcvm.c -lm
    build/ro_npcvm build/npcvm/conv/maps/testmap.rmap
    rm -rf build/route_fix
    python3 tools/gen_route_fixture.py build/route_fix
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_route engine/core.c engine/npcvm.c engine/ro_jobs.c engine/ui.c \
        engine/test_route.c -lm
    build/ro_route --fixture build/route_fix
    rm -rf build/quests
    python3 tools/gen_quest_fixture.py build/quests
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_quests engine/core.c engine/npcvm.c engine/ro_jobs.c engine/ui.c \
        engine/test_quests.c -lm
    (cd build && ./ro_quests quests/conv/maps/town.rmap)
    rm -rf build/job_quests
    python3 tools/gen_job_quest_fixture.py build/job_quests
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_job_quests engine/core.c engine/npcvm.c engine/ro_jobs.c engine/ui.c \
        engine/test_job_quests.c -lm
    (cd build && ./ro_job_quests job_quests/conv/maps/jobhall.rmap)
    python3 tools/test_mob_scan.py
    python3 tools/test_ro_world.py
    python3 tools/test_bgm_coverage.py
    python3 tools/test_mapcheck_reachability.py
    python3 tools/test_mapcheck_inventory.py
    python3 tools/test_region_gate_io.py
    python3 tools/test_region_gate.py
    python3 tools/test_atlas_storage.py
    python3 tools/test_atlas_catalog.py
    python3 tools/test_atlas_summary.py
    python3 tools/test_atlas_graph.py
    python3 tools/test_world_graph.py
    python3 tools/test_ro_regions.py
    python3 tools/test_save_dump.py
    python3 tools/test_asset_gate.py
    python3 tools/test_release_guard.py
    playtest_fixtures
    python3 tools/test_physical_evidence.py
    python3 tools/test_hw_telemetry.py
    python3 tools/test_playtest_kit.py
    # the decor tests need numpy/pillow, which the CI's system python lacks
    if python3 -c 'import numpy, PIL' 2>/dev/null; then python3 tools/test_decor.py
    elif command -v uv >/dev/null 2>&1; then uv run --quiet --with numpy --with pillow python tools/test_decor.py
    else echo "test_decor: NOT RUN (needs numpy + pillow, or uv)"; fi
    python3 tools/test_decor_view_matrix.py
    python3 tools/test_yaw_matrix.py
    if python3 -c 'import yaml, PIL' 2>/dev/null; then python3 tools/test_ro_monster_audit.py
    elif command -v uv >/dev/null 2>&1; then uv run --quiet --with pyyaml --with pillow python tools/test_ro_monster_audit.py
    else echo "test_ro_monster_audit: NOT RUN (needs pyyaml + pillow, or uv)"; fi
    if pkg-config --exists sdl2 SDL2_ttf; then
        # shellcheck disable=SC2046  # pkg-config emits separate compiler/linker arguments
        "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_render_mem \
            engine/test_render_mem.c engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/atlas.c engine/soft_gfx.c \
            $(pkg-config --cflags --libs sdl2 SDL2_ttf) -lm
        (cd build && ./ro_render_mem)
        # shellcheck disable=SC2046  # pkg-config emits separate compiler/linker arguments
        "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_coop_render \
            engine/test_coop_render.c engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/atlas.c \
            engine/soft_gfx.c $(pkg-config --cflags --libs sdl2 SDL2_ttf) -lm
        (cd build && ./ro_coop_render)
    else
        echo "render mem: NOT RUN (needs host SDL2/TTF)"
        echo "co-op render: NOT RUN (needs host SDL2/TTF)"
    fi
    if pkg-config --exists sdl2 SDL2_ttf && python3 -c 'import PIL' 2>/dev/null; then
        decor_check
    else
        echo "decor cache: NOT RUN (needs host SDL2/TTF and Pillow)"
    fi
}

# Complete early-game Prontera route on converted assets (prontera -> prt_fild08 -> prontera -> prt_in). Exit 77 = NOT RUN.
route() {
    local dir="${1:-assets}"
    mkdir -p build
    local san; sanitizers
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_route engine/core.c engine/npcvm.c engine/ro_jobs.c engine/ui.c \
        engine/test_route.c -lm
    ./build/ro_route --real "$dir"
}

# Packaged-content tests: the real maps and db staged in assets/ (run `assets` first). Exit 77 = NOT RUN.
content() {
    mkdir -p build
    local san; sanitizers
    # shellcheck disable=SC2046  # pkg-config output must word-split into flags
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_content engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/audio.c engine/test_content.c \
        $(pkg-config --cflags --libs sdl2 SDL2_mixer) -lm
    ./build/ro_content
}

# Shop acceptance S01-S07 plus the access route, through the real UI on the packaged content. Exit 77 = NOT RUN.
shops() {
    if [ ! -f assets/maps/prt_in.rmap ] || [ ! -f assets/db/items.rdb ]; then
        echo "shops: no packaged prt_in/db (run ./build.sh assets first): NOT RUN" >&2
        return 77
    fi
    mkdir -p build
    local san; sanitizers
    # shellcheck disable=SC2046  # pkg-config output must word-split into flags
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_shop engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/ui.c engine/render.c \
        engine/soft_gfx.c engine/atlas.c engine/test_shop.c $(pkg-config --cflags --libs sdl2 SDL2_ttf) -lm
    ./build/ro_shop "$@"
}

# Native helper only: creates disposable saves and reads route/state data through the real core API.
playtest_fixtures() {
    mkdir -p build
    "$CC" "${CFLAGS[@]}" -o build/playtest_fixture engine/core.c engine/npcvm.c engine/ro_jobs.c engine/tool_playtest_fixture.c -lm
}

host() {
    mkdir -p build
    # shellcheck disable=SC2046  # pkg-config output must word-split into flags
    "$CC" "${CFLAGS[@]}" -o build/ro_host "${SRC[@]}" $(pkg-config --cflags --libs sdl2 SDL2_ttf SDL2_mixer) -lm
    echo "host: build/ro_host"
}

# Host render matrix: every camera step on every staged map, one process per cell.
# Needs a staged asset set; without one the tool reports NOT RUN (exit 77), never a verdict.
yaw_matrix() {
    local assets=assets
    if [ "$#" -gt 0 ]; then assets="$1"; fi
    host
    python3 tools/ro_yaw_matrix.py --assets "$assets"
}

# Original synthetic PNGs exercise camera reload, byte bound and malformed-view paths.
# Monster audit on a staged asset set: the engine's own census (species + spawns) and, when a
# pre-renewal rAthena tree is pointed at, the Python cross-check. Missing inputs are exit 77.
monsters() {
    local dir=assets
    if [ "$#" -gt 0 ]; then dir="$1"; fi
    mkdir -p build
    local san; sanitizers
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_monsters \
        engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/test_monsters.c -lm
    ./build/ro_monsters --audit-assets "$dir"
    local rc=$?
    if [ -n "${RATHENA:-}" ] && [ -d "$RATHENA" ]; then
        python3 tools/ro_monster_audit.py --assets "$dir" --catalog catalog/world.json \
            --rathena "$RATHENA" --json "build/monster-audit-$(date +%Y%m%d-%H%M%S).json" || rc=$?
    else
        echo "monster audit: set RATHENA=<pre-renewal rAthena tree> for the source cross-check: NOT RUN" >&2
    fi
    return "$rc"
}

decor_check() {
    mkdir -p build
    local san; sanitizers
    # shellcheck disable=SC2046  # pkg-config emits separate compiler/linker arguments
    "$CC" "${CFLAGS[@]}" "${san[@]}" -DVIS033_CACHE_TEST -o build/decor_cache \
        engine/test_decor_views.c engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/atlas.c engine/soft_gfx.c \
        $(pkg-config --cflags --libs sdl2 SDL2_ttf) -lm
    VIS033_CACHE_HELPER="$PWD/build/decor_cache" python3 tools/test_decor_view_matrix.py
}

arm() {
    mkdir -p build
    "${CROSS}gcc" "${CFLAGS[@]}" "${ARMFLAGS[@]}" -DRO_VERSION="\"$VERSION\"" \
        -I"$SDLC/install/include" -I"$SDLC/steward/sdl2/src/video/khronos" \
        -o build/ro_miyoo "${SRC[@]}" \
        "$SDLC/install/lib/libSDL2_ttf.a" "$SDLC/install/lib/libSDL2_mixer.a" "$SDLC/install/lib/libSDL2.a" \
        -L"$SDLC/install/lib" -ljson-c \
        -L"$SDLC/steward/mini/lib" -lmi_gfx -lmi_sys -lmi_common -lmi_ao -lshmvar \
        -L"$SDLC/steward/prebuilt/640x480" -lEGL -Wl,--as-needed -lGLESv2 -Wl,--no-as-needed \
        --sysroot="$SYSROOT" -L"$SYSROOT/usr/lib" -lfreetype -lm -lpthread -ldl -lrt
    "${CROSS}strip" build/ro_miyoo
    file build/ro_miyoo
}

bench() {
    mkdir -p build
    local common=(-std=c99 -O2 -Wall -Wextra "${ARMFLAGS[@]}" -Iengine -Ibench -DRO_VERSION="\"$VERSION\""
                  -I"$SDLC/install/include" --sysroot="$SYSROOT")
    local sdl=("$SDLC/install/lib/libSDL2.a" -L"$SDLC/install/lib" -ljson-c
               -L"$SDLC/steward/mini/lib" -lmi_gfx -lmi_sys -lmi_common -lmi_ao -lshmvar
               -L"$SDLC/steward/prebuilt/640x480")
    # robench: software 2D path. libSDL2.a still references EGL (its GL
    # backend), so libEGL stays NEEDED; libGLESv2 is dropped when unused.
    "${CROSS}gcc" "${common[@]}" bench/meminfo.c bench/soft.c bench/main.c engine/soft_gfx.c \
        "${sdl[@]}" -lEGL -Wl,--as-needed -lGLESv2 -Wl,--no-as-needed \
        -L"$SYSROOT/usr/lib" -lm -lpthread -ldl -lrt -o build/robench
    # robench_gl: the GLES2 / SwiftShader baseline.
    "${CROSS}gcc" "${common[@]}" -DBENCH_GL -DSDL_USE_BUILTIN_OPENGL_DEFINITIONS \
        bench/meminfo.c bench/gles.c bench/main.c "${sdl[@]}" -lEGL -lGLESv2 \
        -L"$SYSROOT/usr/lib" -lm -lpthread -ldl -lrt -o build/robench_gl
    "${CROSS}strip" build/robench build/robench_gl
    file build/robench build/robench_gl
}

# Libraries the device firmware already provides; everything else that a
# binary needs (transitively) is copied from the sysroot into the app's lib/.
# libEGL/libGLESv2 are NOT firmware libraries: a Miyoo Mini Plus on Onion has neither in /config/lib, /customer/lib
# or /lib, and a package that assumed so died at start with "libEGL.so: cannot open shared object file" (exit 127,
# 2026-11-20). The closure gate must therefore see them, and package() bundles them explicitly.
DEVICE_LIBS='^(libc|libm|libpthread|libdl|librt|ld-linux-armhf|libmi_[a-z]+|libshmvar|libgcc_s)\.so'

# bundle_egl_stub <dest-lib-dir>: the engine links libEGL only because libSDL2.a references it; it draws in
# software and never calls into EGL. An inert ARM stub with that SONAME satisfies the loader without shipping the
# 21 MiB swiftshader library and its libstdc++ closure, and a program that ever did call EGL fails loudly.
bundle_egl_stub() {
    mkdir -p build/eglstub
    printf 'int egl_stub_unused;\n' > build/eglstub/stub.c
    "${CROSS}gcc" "${ARMFLAGS[@]}" -shared -fPIC -nostdlib -Wl,-soname,libEGL.so \
        -o build/eglstub/libEGL.so build/eglstub/stub.c
    cp build/eglstub/libEGL.so "$1/libEGL.so"
    echo "package: libEGL.so is an inert stub (the engine draws in software and never initialises EGL)"
}

copy_needed() { # <elf> <dest-lib-dir>
    local queue=("$1") seen=" " f lib
    while [ ${#queue[@]} -gt 0 ]; do
        f="${queue[0]}"; queue=("${queue[@]:1}")
        while read -r lib; do
            [[ "$lib" =~ $DEVICE_LIBS ]] && continue
            [[ "$seen" == *" $lib "* ]] && continue
            seen+="$lib "
            # Already placed deliberately (the EGL stub, ROBench's prebuilt GL libraries): never replace it with
            # the sysroot copy, whose own dependencies (Mesa's gbm/glapi/drm for libEGL) would follow it in.
            [ -f "$2/$lib" ] && continue
            local src
            src="$(find "$SYSROOT/usr/lib" "$SYSROOT/lib" -maxdepth 1 -name "$lib" 2>/dev/null | head -1)"
            [ -n "$src" ] || { echo "package: $lib not found in sysroot" >&2; return 1; }
            cp -L "$src" "$2/"
            queue+=("$2/$lib")
        done < <("${CROSS}readelf" -d "$f" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p')
    done
    echo "package: bundled libs:${seen}"
}

# verify_package_closure <app dir>: every ELF in the app may only need a library that is bundled in <dir>/lib or that
# the firmware supplies (DEVICE_LIBS). A library copied into lib/ without its own dependencies is how a ROM ships
# something that only fails once the loader touches it on the device, which no host test can see.
verify_package_closure() {
    local dir=$1 elf lib bad=0
    for elf in "$dir"/* "$dir"/lib/*; do
        [ -f "$elf" ] || continue
        readelf -h "$elf" >/dev/null 2>&1 || continue   # launch.sh, config.json, icon and assets are not ELF
        while read -r lib; do
            [ -n "$lib" ] || continue
            [[ "$lib" =~ $DEVICE_LIBS ]] && continue
            [ -f "$dir/lib/$lib" ] && continue
            echo "package: $(basename "$elf") needs $lib, which is neither bundled nor a firmware library" >&2
            bad=1
        done < <(readelf -d "$elf" 2>/dev/null | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p')
    done
    [ "$bad" = 0 ] || { echo "package: library closure incomplete, refusing to ship this app" >&2; return 1; }
    echo "package: closure ok: $(basename "$dir")"
}

# package [assets dir] [name]: the default is the local playtest package, which carries your converted client
# data and ROBench. It is for your own device only; package_release builds what may be published.
package() {
    local src=${1:-assets} name=${2:-ROMiyoo-playtest}
    local root="build/$name" out app
    rm -rf "$root" "build/$name.zip"
    out="$root/App/ROMiyoo"
    mkdir -p "$out/lib"
    cp build/ro_miyoo "$out/"
    cp -r "$src" "$out/assets"
    rm -f "$out/assets/icon.png"
    bundle_egl_stub "$out/lib"
    copy_needed build/ro_miyoo "$out/lib"
    verify_package_closure "$out"
    sed 's/\r$//' packaging/launch.sh > "$out/launch.sh"
    cp packaging/config.json "$out/"
    if [ -f "$src/icon.png" ]; then cp "$src/icon.png" "$out/icon.png"
    else echo "package: no $src/icon.png, Onion shows its default icon" >&2; fi
    chmod +x "$out/launch.sh" "$out/ro_miyoo"
    # ROBench carries the vendor's prebuilt GL libraries: local package only.
    if [ "$name" = ROMiyoo-playtest ] && [ -f build/robench ]; then
        app="$root/App/ROBench"
        mkdir -p "$app/lib"
        cp build/robench build/robench_gl "$app/"
        # robench_gl really renders through EGL/GLES2, so ROBench carries the prebuilt libraries it links against.
        cp -L "$SDLC/steward/prebuilt/640x480/libEGL.so" "$SDLC/steward/prebuilt/640x480/libGLESv2.so" "$app/lib/"
        copy_needed "$app/lib/libEGL.so" "$app/lib"
        copy_needed "$app/lib/libGLESv2.so" "$app/lib"
        copy_needed build/robench "$app/lib"
        copy_needed build/robench_gl "$app/lib"
        verify_package_closure "$app"
        sed 's/\r$//' packaging/bench/launch.sh > "$app/launch.sh"
        cp packaging/bench/config.json "$app/"
        if command -v uv >/dev/null 2>&1; then uv run --quiet tools/gen_icon.py "$app/icon.png" BENCH
        else echo "package: no uv, RO Bench has no icon" >&2; fi
        chmod +x "$app/launch.sh" "$app/robench" "$app/robench_gl"
    fi
    sed "s/@VERSION@/$VERSION/" packaging/PLAYTEST.md > "$root/PLAYTEST.md"
    python3 tools/package_zip.py "$root" "build/$name.zip"
    du -sh "$root" "build/$name.zip"
}

# Publishable package: the engine plus asset-free content built from an allow-list (the synthetic playtest map,
# an OFL system font, the generated icon). Never data/conv or the Malgun subset. The ZIP is then checked
# against the same allow-list, so a later change to package() cannot slip client data in.
package_release() {
    local rel=build/release-assets font
    rm -rf "$rel"
    mkdir -p "$rel/maps" "$rel/fonts"
    python3 tools/gen_playtest_map.py "$rel/maps/playtest.txt"
    font=$(FONT='' find_font)
    cp "$font" "$rel/fonts/ro_font.ttf"
    if command -v uv >/dev/null 2>&1; then uv run --quiet tools/gen_icon.py "$rel/icon.png"; fi
    package "$rel" ROMiyoo-release
    python3 tools/release_guard.py build/ROMiyoo-release.zip
}

# Offline button + HUD test: the real game on SDL's dummy video driver, driven by scripted Miyoo
# key events (engine/test_ui.c). Needs host sdl2 + SDL2_ttf and staged assets; frames go to build/ui/.
ui() {
    # assets/ carries the maps, sprites and font the UI loop draws. Without it the
    # run cannot start, which is NOT RUN (77), not a failed check.
    if [ ! -f assets/maps/playtest.txt ]; then
        echo "ui: no staged assets (run ./build.sh assets first): NOT RUN" >&2
        return 77
    fi
    mkdir -p build/ui
    local san; sanitizers
    # Character select/creation: a pure UI state machine. It needs no assets, but linking ui.c pulls in the drawing API.
    # shellcheck disable=SC2046  # pkg-config output must word-split into flags
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_select engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/ui.c engine/render.c \
        engine/soft_gfx.c engine/atlas.c engine/test_select.c $(pkg-config --cflags --libs sdl2 SDL2_ttf) -lm
    ./build/ro_select
    # shellcheck disable=SC2046  # pkg-config output must word-split into flags
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -Dmain=ro_game_main -c engine/main.c -o build/ui/main.o $(pkg-config --cflags sdl2)
    # shellcheck disable=SC2046
    "$CC" "${CFLAGS[@]}" -O1 -g "${san[@]}" -o build/ro_ui build/ui/main.o engine/core.c engine/npcvm.c engine/ro_jobs.c engine/assets.c engine/atlas.c \
        engine/soft_gfx.c engine/render.c engine/ui.c engine/audio.c engine/net.c engine/test_ui.c $(pkg-config --cflags --libs sdl2 SDL2_ttf SDL2_mixer) -lm \
        -Wl,--wrap=SDL_PollEvent,--wrap=SDL_GetKeyboardState,--wrap=SDL_GetTicks64,--wrap=SDL_UpdateTexture,--wrap=ro_tick
    rm -f build/ui/save.dat build/ui/save.dat.bad-* build/ui/*.ppm
    # Two checks draw real converted content (a shop NPC on prontera, travel across the real maps).
    # With only the synthetic playtest map they cannot run: report NOT RUN (77) instead of a failed
    # check, and keep a real failure a failure.
    local out rc
    set +e
    out=$(./build/ro_ui build/ui/save.dat build/ui 2>&1)
    rc=$?
    set -e
    printf '%s\n' "$out"
    [ "$rc" -eq 0 ] && return 0
    if [ ! -f assets/maps/prontera.rmap ] && ! printf '%s\n' "$out" | grep '^FAIL ' | grep -qvE '^FAIL (shop NPC on the start map|20 travel cycles \(real maps\))'; then
        echo "ui: real maps not converted, 2 checks NOT RUN (run ./build.sh content first)" >&2
        return 77
    fi
    return "$rc"
}

case "${1:-all}" in
    assets) assets ;;
    catalog) catalog ;;
    test) test_ ;;
    content) content ;;
    route) shift; route "$@" ;;
    shops) shift; shops "$@" ;;
    host) host ;;
    playtest-fixtures) playtest_fixtures ;;
    decor-check) decor_check ;;
    yaw) shift; yaw_matrix "$@" ;;
    monsters) shift; monsters "$@" ;;
    ui) ui ;;
    arm) arm ;;
    armtest) bash tools/arm_qemu_test.sh ;;
    soak)   # offline warp soak: 800 map loads, resident memory must stay flat (host renderer, and ARM core under qemu)
        mkdir -p build
        font=$(find assets/fonts -name '*.ttf' 2>/dev/null | head -1)
        [ -n "$font" ] && [ -f assets/maps/prontera.rmap ] || { echo "soak: NOT RUN (needs staged assets, run ./build.sh assets)"; exit 77; }
        # shellcheck disable=SC2046  # pkg-config prints separate flags
        "$CC" -std=gnu99 -O2 -Wall -Wextra -Iengine -o build/warp_soak engine/test_warp_soak.c engine/core.c engine/ro_jobs.c \
            engine/assets.c engine/atlas.c engine/soft_gfx.c engine/render.c $(pkg-config --cflags --libs sdl2 SDL2_ttf) -lm
        SDL_VIDEODRIVER=dummy build/warp_soak assets "$font" 100 2048 | tail -1
        if [ -x "${CROSS}gcc" ] && command -v qemu-arm >/dev/null; then
            "${CROSS}gcc" -std=gnu99 -O2 -Wall -Wextra -Iengine -march=armv7-a -mtune=cortex-a7 -mfpu=neon-vfpv4 -mfloat-abi=hard \
                -DWARP_SOAK_CORE_ONLY -o build/warp_soak_arm engine/test_warp_soak.c engine/core.c engine/npcvm.c \
                engine/ro_jobs.c engine/assets.c -static -lm
            qemu-arm -cpu cortex-a7 build/warp_soak_arm assets none 100 2048 | tail -1
        else echo "soak ARM: NOT RUN (no cross compiler or qemu-arm)"; fi ;;
    bench) bench ;;
    package) package ;;
    package-release) package_release ;;
    all) assets; test_; content || [ $? -eq 77 ]; shops || [ $? -eq 77 ]; arm; bench; package ;;
    *) echo "unknown target $1" >&2; exit 2 ;;
esac
