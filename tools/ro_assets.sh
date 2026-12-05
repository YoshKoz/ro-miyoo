#!/bin/bash
# Locally convert user-provided, legally obtained game assets (M2 pipeline). Output stays local in data/conv/.
#
#   tools/ro_assets.sh <data.grf> <extract-grf.mjs> <rathena dir> [MAP ...]
#   (default: prontera prt_fild00..prt_fild09 prt_in izlude izlude_in prt_church prt_castle prt_monk prt_gld
#    prt_maze01 gef_fild01 gef_fild02 mjolnir_09 mjolnir_10 mjolnir_11 moc_fild01)
#
# The default set is the Prontera slice plus every map a warp from it leads to (W3 in ROADMAP.md), so a warp
# through a city gate or field edge arrives on a real map instead of a dead end. Each extra map adds its own converted
# ground, decor, spawns and music to data/conv, so pass an explicit list to build a smaller slice.
#
# Needs node 18+ and uv. <rathena dir> is a full rAthena checkout at the commit pinned in docs/sources.md
# (a file subset still converts maps, without script NPCs). Item icons resolve ids through the client's iteminfo:
# ITEMINFO=<path> overrides the copy inside the GRF (data/luafiles514/lua files/datainfo/iteminfo.lub). Raw extracts go to data/raw*/, converted assets to
# data/conv/; neither is committed. Music is not in the GRF: BGM_DIR=<client>/BGM copies the tracks the maps play
# (the engine runs silent without them).
set -euo pipefail
script_dir=$(cd "$(dirname "$0")" && pwd)
default_maps=(prontera prt_fild00 prt_fild01 prt_fild02 prt_fild03 prt_fild04 prt_fild05 prt_fild06 prt_fild07 prt_fild08 prt_fild09 prt_in izlude izlude_in prt_church prt_castle prt_monk prt_gld prt_maze01 gef_fild01 gef_fild02 mjolnir_09 mjolnir_10 mjolnir_11 moc_fild01)
region=""
if [[ $# -ge 1 && $1 = --list-maps ]]; then
    if [[ $# -eq 3 && $2 = --region ]]; then
        exec python3 "$script_dir/ro_regions.py" --region "$3" --catalog "$script_dir/../catalog/world.json"
    elif [[ $# -eq 1 ]]; then
        printf '%s\n' "${default_maps[@]}"
        exit 0
    else
        echo "usage: $0 --list-maps [--region prontera|geffen|glastheim|payon|alberta|aldebaran|juno|midgard|world|all_sp]" >&2
        exit 2
    fi
fi
if [[ $# -ge 2 && $1 = --region ]]; then
    region=$2
    shift 2
fi
grf=$1 ex=$2 ra=$3
shift 3
maps=("$@")
if [ ${#maps[@]} -eq 0 ]; then
    if [ -n "$region" ]; then
        region_maps=$(python3 "$script_dir/ro_regions.py" --region "$region" --catalog "$script_dir/../catalog/world.json")
        if [ -z "$region_maps" ]; then
            echo "region $region resolved to no maps" >&2
            exit 2
        fi
        mapfile -t maps <<< "$region_maps"
    else
        maps=("${default_maps[@]}")
    fi
fi
cd "$(dirname "$0")/.."
mkdir -p data/conv/maps data/conv/sprites data/conv/db data/conv/icons data/conv/wav data/conv/bgm

# Ground extraction and gat/gnd conversion stay sequential (fast I/O). The CPU-bound decor
# render is isolated per map (data/rawmaps/<map>/manifest.json -> data/conv/decor/<map>/ and
# data/conv/maps/<map>.rdec), so it runs in parallel; JOBS caps the workers (default 8). Each
# map's decor is built exactly once. Run into a fresh, empty data/conv (e.g. a new worktree).
for m in "${maps[@]}"; do
    node "$ex" --maps data/rawmaps --grf "$grf" --map "$m" > /dev/null
    uv run --quiet tools/ro_convert.py gat "data/rawmaps/$m/$m.gat" "data/conv/maps/$m"
    uv run --quiet tools/ro_convert.py gnd "data/rawmaps/$m/$m.gnd" "data/rawmaps/$m/manifest.json" "data/conv/maps/$m"
done
printf '%s\n' "${maps[@]}" | xargs -P "${JOBS:-8}" -I{} uv run --quiet --with numpy --with pillow python tools/ro_decor.py "data/rawmaps/{}/manifest.json" --out data/conv > /dev/null

node "$ex" --extract data/raw --grf "$grf" --match '^data\\mp3nametable\.txt$' > /dev/null
uv run --quiet tools/ro_db.py --rathena "$ra" --mp3table data/raw/data/mp3nametable.txt --conv data/conv "${maps[@]}"
# NPC scripts -> <map>.rnpc bytecode for engine/npcvm.c; adds the script NPCs' sprites to npc_sprites.txt.
# They need a full rAthena checkout at the pinned commit (npc/, src/), the same tree tools/ro_db.py reads.
if [ -f "$ra/npc/pre-re/scripts_main.conf" ]; then
    python3 tools/ro_npc.py --rathena "$ra" --conv data/conv --report data/conv/db/npc_report.json "${maps[@]}"
else
    echo "npc scripts: NOT RUN ($ra is not a full rAthena checkout); maps get no script NPCs"
fi

# monster sprites named by the spawns, plus the novice. The client does not always use the lowercase AegisName
# (CHONCHON is chocho, some live in sprite\npc): npcidentity.lub gives the mob id's JT_ key, jobname.lub its sprite
# name. sprite_src.txt pairs "<aegis> <client>"; files are staged under the AegisName the engine loads.
node "$ex" --extract data/raw --grf "$grf" --match '^data\\luafiles514\\lua files\\datainfo\\(npcidentity|jobname)\.lub$' > /dev/null
uv run --quiet tools/ro_client_names.py "data/raw/data/luafiles514/lua files/datainfo/npcidentity.lub" \
    "data/raw/data/luafiles514/lua files/datainfo/jobname.lub" "$ra/db/pre-re/mob_db.yml" data/conv/db/sprites.txt \
    > data/conv/db/sprite_src.txt
mobs=$(cut -d' ' -f2 data/conv/db/sprite_src.txt | paste -sd'|')
node "$ex" --extract data/raw --grf "$grf" \
    --match "^data\\\\sprite\\\\((몬스터|npc)\\\\($mobs)|인간족\\\\몸통\\\\남\\\\(초보자|검사|기사)_남|인간족\\\\머리통\\\\남\\\\1_남)\\.(spr|act)\$" > /dev/null
# only the idle, walk and attack groups (8 directions each) that engine/render.c draws for a monster: the hit and
# death groups do not fit a 2048 px atlas for big sprites like Rocker, and cost memory for frames never shown
while read -r s c; do
    d=data/raw/data/sprite/몬스터
    [ -f "$d/$c.spr" ] || d=data/raw/data/sprite/npc
    uv run --quiet tools/ro_convert.py sprite "$d/$c.spr" "$d/$c.act" "data/conv/sprites/$s" --actions "$(seq -s, 0 23)"
done < data/conv/db/sprite_src.txt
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
    --match "^data\\\\wav\\\\((effect\\\\)?(_attack_dagger|_hit_dagger|_heal_effect|levelup|ef_bash|ef_portal|joblevelup|bs_refine_success|bs_refine_failed|ef_coin1|ef_beginspell)|($mobs)_(attack|damage|die|move))\\.wav\$" > /dev/null
find data/raw/data/wav -name '*.wav' -exec cp {} data/conv/wav/ \;
while read -r s c; do
    [ "$s" = "$c" ] && continue
    for k in attack damage die move; do
        [ ! -f "data/conv/wav/${c}_$k.wav" ] || cp "data/conv/wav/${c}_$k.wav" "data/conv/wav/${s}_$k.wav"
    done
done < data/conv/db/sprite_src.txt
echo "sfx: $(find data/conv/wav -name '*.wav' | wc -l) wav files"

# window chrome for the menu: the client's own tab slices, buttons and menu icons (tools/ro_ui.py turns the
# palettised BMPs with their magenta key into RGBA PNGs). Matched by directory + basename so the alternation
# does not need a path-anchored pattern: nested UI folders (rodexsystem/, roullette/) are not extracted.
node "$ex" --extract data/raw --grf "$grf" \
    --match "basic_interface\\\\[^\\\\]+\\.bmp\$|menu_icon\\\\[^\\\\]+\\.bmp\$" > /dev/null
uv run --quiet --with pillow python tools/ro_ui.py "data/raw/data/texture/유저인터페이스" data/conv/ui

# the warp effect: the client draws map warps as EF_WARPZONE2, cylinders textured with effect/ring_blue.tga
# (engine/render.c builds the animation from it). The TGA becomes a 64x64 RGBA PNG; nothing else is needed.
node "$ex" --extract data/raw --grf "$grf" --match "^data\\\\texture\\\\effect\\\\ring_blue\\.tga$" > /dev/null
mkdir -p data/conv/effects
uv run --quiet --with pillow python -c 'import sys; from PIL import Image; Image.open(sys.argv[1]).convert("RGBA").save(sys.argv[2])' \
    data/raw/data/texture/effect/ring_blue.tga data/conv/effects/ring_blue.png
if [ -n "${BGM_DIR:-}" ]; then
    sort -u data/conv/db/bgm.txt | while IFS= read -r t; do
        [ -n "$t" ] || continue
        if [ -f "$BGM_DIR/$t" ]; then
            cp "$BGM_DIR/$t" "data/conv/bgm/$t"
        else
            matches=()
            if [ -d "$BGM_DIR" ]; then
                # Literal case-insensitive basename match (no glob pattern from the table).
                for candidate in "$BGM_DIR"/*; do
                    [ -f "$candidate" ] || continue
                    basename=${candidate##*/}
                    [ "${basename,,}" = "${t,,}" ] && matches+=("$candidate")
                done
            fi
            if [ "${#matches[@]}" -eq 1 ]; then
                cp "${matches[0]}" "data/conv/bgm/$t"
            else
                echo "bgm: $t missing or ambiguous in $BGM_DIR"
            fi
        fi
    done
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
