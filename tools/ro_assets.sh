#!/bin/bash
# Build every converted asset the engine needs from your own data.grf (M2 pipeline). Output: data/conv/.
#
#   tools/ro_assets.sh <data.grf> <extract-grf.mjs> <rathena dir> [MAP ...]
#   (default: prontera prt_fild01..prt_fild08 prt_in izlude izlude_in prt_church prt_castle)
#
# The default set is the Prontera slice plus every map a Prontera, Izlude or castle exit leads to, so a warp
# through a city gate arrives on a real map instead of a dead end. Each extra map adds its own converted
# ground, decor, spawns and music to data/conv, so pass an explicit list to build a smaller slice.
#
# Needs node 18+ and uv. <rathena dir> is a full rAthena checkout at the commit pinned in docs/sources.md
# (a file subset still converts maps, without script NPCs). Item icons resolve ids through the client's iteminfo:
# ITEMINFO=<path> overrides the copy inside the GRF (data/luafiles514/lua files/datainfo/iteminfo.lub). Raw extracts go to data/raw*/, converted assets to
# data/conv/; neither is committed. Music is not in the GRF: BGM_DIR=<client>/BGM copies the tracks the maps play
# (the engine runs silent without them).
set -euo pipefail
grf=$1 ex=$2 ra=$3
shift 3
maps=("$@")
[ ${#maps[@]} -gt 0 ] || maps=(prontera prt_fild01 prt_fild02 prt_fild03 prt_fild04 prt_fild05 prt_fild06 prt_fild07 prt_fild08 prt_in izlude izlude_in prt_church prt_castle)
cd "$(dirname "$0")/.."
mkdir -p data/conv/maps data/conv/sprites data/conv/db data/conv/icons data/conv/wav data/conv/bgm

for m in "${maps[@]}"; do
    node "$ex" --maps data/rawmaps --grf "$grf" --map "$m" > /dev/null
    uv run --quiet tools/ro_convert.py gat "data/rawmaps/$m/$m.gat" "data/conv/maps/$m"
    uv run --quiet tools/ro_convert.py gnd "data/rawmaps/$m/$m.gnd" "data/rawmaps/$m/manifest.json" "data/conv/maps/$m"
    uv run --quiet --with numpy --with pillow python tools/ro_decor.py "data/rawmaps/$m/manifest.json" --out data/conv > /dev/null
done

node "$ex" --extract data/raw --grf "$grf" --match '^data\\mp3nametable\.txt$' > /dev/null
uv run --quiet tools/ro_db.py --rathena "$ra" --mp3table data/raw/data/mp3nametable.txt --conv data/conv "${maps[@]}"
# NPC scripts -> <map>.rnpc bytecode for engine/npcvm.c; adds the script NPCs' sprites to npc_sprites.txt.
# They need a full rAthena checkout at the pinned commit (npc/, src/), the same tree tools/ro_db.py reads.
if [ -f "$ra/npc/pre-re/scripts_main.conf" ]; then
    python3 tools/ro_npc.py --rathena "$ra" --conv data/conv --report data/conv/db/npc_report.json "${maps[@]}"
else
    echo "npc scripts: NOT RUN ($ra is not a full rAthena checkout); maps get no script NPCs"
fi

# monster sprites named by the spawns (lowercase AegisName = client sprite name), plus the novice
mobs=$(paste -sd'|' data/conv/db/sprites.txt)
node "$ex" --extract data/raw --grf "$grf" \
    --match "^data\\\\sprite\\\\(몬스터\\\\($mobs)|인간족\\\\몸통\\\\남\\\\(초보자|검사|기사)_남|인간족\\\\머리통\\\\남\\\\1_남)\\.(spr|act)\$" > /dev/null
# only the idle, walk and attack groups (8 directions each) that engine/render.c draws for a monster: the hit and
# death groups do not fit a 2048 px atlas for big sprites like Rocker, and cost memory for frames never shown
while read -r s; do
    uv run --quiet tools/ro_convert.py sprite "data/raw/data/sprite/몬스터/$s.spr" "data/raw/data/sprite/몬스터/$s.act" \
        "data/conv/sprites/$s" --actions "$(seq -s, 0 23)"
done < data/conv/db/sprites.txt
npcs=$(paste -sd'|' data/conv/db/npc_sprites.txt)
if [ -n "$npcs" ]; then
    node "$ex" --extract data/raw --grf "$grf" --match "^data\\\\sprite\\\\npc\\\\($npcs)\\.(spr|act)\$" > /dev/null
    # rAthena names some sprites the client has no npc/ file for (guild_flag): those NPCs keep the placeholder
    missing=()
    while read -r s; do
        if [ ! -f "data/raw/data/sprite/npc/$s.spr" ] || [ ! -f "data/raw/data/sprite/npc/$s.act" ]; then
            missing+=("$s")
            continue
        fi
        uv run --quiet tools/ro_convert.py sprite "data/raw/data/sprite/npc/$s.spr" "data/raw/data/sprite/npc/$s.act" \
            "data/conv/sprites/npc_$s"
    done < data/conv/db/npc_sprites.txt
    [ ${#missing[@]} -eq 0 ] || echo "npc sprites not in the GRF (placeholder): ${missing[*]}"
fi

# 24x24 inventory icons keyed by item id (only the ids items.rdb has)
if [ -z "${ITEMINFO:-}" ]; then
    node "$ex" --extract data/raw --grf "$grf" --match '^data\\luafiles514\\lua files\\datainfo\\iteminfo\.lub$' > /dev/null
    ITEMINFO="data/raw/data/luafiles514/lua files/datainfo/iteminfo.lub"
fi
node "$ex" --icons data/rawicons --grf "$grf" --iteminfo "$ITEMINFO" > /dev/null
n_icons=0
while read -r id; do
    for f in "data/rawicons/$id.png" "data/rawicons/item/$id.png" "data/rawicons/items/$id.png"; do
        if [ -f "$f" ]; then cp "$f" "data/conv/icons/$id.png"; n_icons=$((n_icons + 1)); break; fi
    done
done < data/conv/db/item_ids.txt
echo "icons: $n_icons of $(wc -l < data/conv/db/item_ids.txt) items"

# sound effects: the knife swing/hit, Bash, healing, level up, portal, and each monster's attack/damage/die/move
node "$ex" --extract data/raw --grf "$grf" \
    --match "^data\\\\wav\\\\((effect\\\\)?(_attack_dagger|_hit_dagger|_heal_effect|levelup|ef_bash|ef_portal)|($mobs)_(attack|damage|die|move))\\.wav\$" > /dev/null
find data/raw/data/wav -name '*.wav' -exec cp {} data/conv/wav/ \;
echo "sfx: $(find data/conv/wav -name '*.wav' | wc -l) wav files"

# window chrome for the menu: the client's own tab slices, buttons and menu icons (tools/ro_ui.py turns the
# palettised BMPs with their magenta key into RGBA PNGs). Matched by directory + basename so the alternation
# does not need a path-anchored pattern: nested UI folders (rodexsystem/, roullette/) are not extracted.
node "$ex" --extract data/raw --grf "$grf" \
    --match "basic_interface\\\\[^\\\\]+\\.bmp\$|menu_icon\\\\[^\\\\]+\\.bmp\$" > /dev/null
uv run --quiet --with pillow python tools/ro_ui.py "data/raw/data/texture/유저인터페이스" data/conv/ui

# the warp portal effect sprite, drawn at every warp cell: only the first of its 8 near-identical swirls, at half
# resolution, because an effect that is 0.54 zoom on screen does not need native pixels under a 48 MiB budget
node "$ex" --extract data/raw --grf "$grf" --match "^data\\\\sprite\\\\npc\\\\portal\\.(spr|act)$" > /dev/null
# All 20 frames of action 0 (one full 2 s swirl at the act's 100 ms delay), not one of them: the renderer animates
# the portal with the action's own delay. Half scale keeps the 20 frames at ~0.5 MiB of RGB565.
uv run --quiet tools/ro_convert.py sprite data/raw/data/sprite/npc/portal.spr data/raw/data/sprite/npc/portal.act \
    data/conv/sprites/npc_portal --scale 0.5
if [ -n "${BGM_DIR:-}" ]; then
    while read -r t; do
        if [ -f "$BGM_DIR/$t" ]; then cp "$BGM_DIR/$t" data/conv/bgm/; else echo "bgm: $t not in $BGM_DIR"; fi
    done < data/conv/db/bgm.txt
fi
echo "bgm: $(find data/conv/bgm -name '*.mp3' | wc -l) tracks"

uv run --quiet tools/ro_convert.py sprite "data/raw/data/sprite/인간족/몸통/남/초보자_남.spr" \
    "data/raw/data/sprite/인간족/몸통/남/초보자_남.act" data/conv/sprites/novice_m_body
uv run --quiet tools/ro_convert.py sprite "data/raw/data/sprite/인간족/머리통/남/1_남.spr" \
    "data/raw/data/sprite/인간족/머리통/남/1_남.act" data/conv/sprites/novice_m_head
# Job bodies the renderer swaps in by job id (engine/ro_jobs.h): job1 Swordman (검사), job7 Knight (기사)
for jb in 1:검사 7:기사; do
    id=${jb%%:*} kr=${jb#*:}
    uv run --quiet tools/ro_convert.py sprite "data/raw/data/sprite/인간족/몸통/남/${kr}_남.spr" \
        "data/raw/data/sprite/인간족/몸통/남/${kr}_남.act" "data/conv/sprites/job${id}_m_body"
done

# Colour variants (data/palette, a 256-entry remap of the same .spr): index 0 is the base sheet above, 1..6 are
# staged as <sprite>_p<n>. The Look tab in the game picks one; RO_MAX_PAL in engine/core.h is the limit, and a
# variant that is not staged just draws the base sprite, so an incomplete palette set is not an error.
pal_max=$(( $(sed -n 's/^#define RO_MAX_PAL \([0-9]*\).*/\1/p' engine/core.h) - 1 ))
node "$ex" --extract data/raw --grf "$grf" \
    --match '^data\\palette\\(몸통\\남\\(초보자|검사|기사)_남|머리통\\남\\1_남)_[0-9]+\.pal$' > /dev/null || true
for part in novice_m_body:몸통/남/초보자_남 novice_m_head:머리통/남/1_남 job1_m_body:몸통/남/검사_남 job7_m_body:몸통/남/기사_남; do
    out=${part%%:*} stem=${part#*:}
    dir="data/raw/data/palette/${stem%/*}" base=${stem##*/}
    [ -d "$dir" ] || continue
    for pal in "$dir/$base"_*.pal; do
        [ -f "$pal" ] || continue
        n=${pal##*_}; n=${n%.pal}
        case $n in ''|*[!0-9]*) continue ;; esac
        if [ "$n" -lt 1 ] || [ "$n" -gt "$pal_max" ]; then continue; fi
        uv run --quiet tools/ro_convert.py sprite "data/raw/data/sprite/인간족/${stem}.spr" \
            "data/raw/data/sprite/인간족/${stem}.act" "data/conv/sprites/${out}_p$n" --pal "$pal"
    done
done
echo "palette: $(find data/conv/sprites -name '*_m_*_p*' | wc -l) files (base palette is the plain sprite)"
du -sh data/conv
