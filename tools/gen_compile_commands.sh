#!/bin/bash
# Write compile_commands.json for the host build, so clangd-based tools analyse
# every source with the flags build.sh actually uses instead of guessing.
#
# Why this exists: a language server with no compile command falls back to
# "-x objective-c++-header" for a bare .h and then rejects -std=c99, so every
# engine header reported "Invalid argument '-std=c99' not allowed with
# 'Objective-C++'", and bench/soft.c could not find "soft_gfx.h" because the
# -Iengine include path was missing. A compile_commands.json gives the real
# per-file command and both problems disappear at the source.
#
#   tools/gen_compile_commands.sh          # writes compile_commands.json
#
# Regenerate after adding a source file or changing build.sh's CFLAGS. The file
# is not committed; it is a local editor aid.
set -euo pipefail
cd "$(dirname "$0")/.."

sdl=$(pkg-config --cflags sdl2 SDL2_ttf SDL2_mixer 2>/dev/null || true)
cflags="-std=c99 -O2 -Wall -Wextra -Iengine -D_DEFAULT_SOURCE"

json='[' first=1
emit() {   # emit <file> <extra flags>
    [ $first -eq 1 ] || json+=','
    first=0
    local esc=${1//\"/\\\"}
    json+=$'\n  {"directory": "'"$PWD"'", "file": "'"$esc"'", "command": "gcc '"$cflags"' '"$2"' -fsyntax-only '"$esc"'"}'
}
# bench sources include the engine headers by bare name: they need -Iengine -Ibench too.
# bench/gles.c is skipped: it is the device OpenGL benchmark and needs the pinned ARM
# toolchain's EGL/GLES headers, so a host command would analyse it with the wrong flags.
for f in bench/*.c; do
    [ -e "$f" ] && [ "$(basename "$f")" != "gles.c" ] && emit "$f" "-Ibench"
done
for f in engine/*.c; do emit "$f" "$sdl"; done
for f in tools/device/*.c; do emit "$f" "-I. -I../../engine"; done
# Headers get an explicit entry of their own. A .h that no translation unit's command covers
# falls back to "-x objective-c++-header", which is what rejected -std=c99; naming the header
# language here is what keeps the engine headers parsing as the C99 they are.
for f in engine/*.h; do emit "$f" "-xc-header $sdl"; done
for f in tools/device/*.h; do [ -e "$f" ] && emit "$f" "-xc-header -I. -I../../engine"; done
json+=$'\n]\n'
printf '%s' "$json" > compile_commands.json
echo "compile_commands.json: $(grep -c '"file"' compile_commands.json) entries"
