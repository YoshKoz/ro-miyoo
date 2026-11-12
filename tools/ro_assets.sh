#!/bin/bash
# Build every converted asset the engine needs from your own data.grf (M2 pipeline). Output: data/conv/.
#
#   tools/ro_assets.sh <data.grf> <extract-grf.mjs> <rathena dir> [MAP ...]     (default maps: prontera prt_fild08)
#
# Needs node 18+ and uv. <rathena dir> holds the rAthena files listed in tools/ro_db.py at the commit pinned in
# docs/sources.md. Raw extracts go to data/raw*/, converted assets to data/conv/; neither is committed.
set -euo pipefail
grf=$1 ex=$2 ra=$3
shift 3
maps=("$@")
[ ${#maps[@]} -gt 0 ] || maps=(prontera prt_fild08)
cd "$(dirname "$0")/.."
mkdir -p data/conv/maps data/conv/sprites data/conv/db

for m in "${maps[@]}"; do
    node "$ex" --maps data/rawmaps --grf "$grf" --map "$m" > /dev/null
    uv run --quiet tools/ro_convert.py gat "data/rawmaps/$m/$m.gat" "data/conv/maps/$m"
    uv run --quiet tools/ro_convert.py gnd "data/rawmaps/$m/$m.gnd" "data/rawmaps/$m/manifest.json" "data/conv/maps/$m"
    uv run --quiet --with numpy --with pillow python tools/ro_decor.py "data/rawmaps/$m/manifest.json" --out data/conv > /dev/null
done

node "$ex" --extract data/raw --grf "$grf" --match '^data\\mp3nametable\.txt$' > /dev/null
uv run --quiet tools/ro_db.py --rathena "$ra" --mp3table data/raw/data/mp3nametable.txt --conv data/conv "${maps[@]}"

# monster sprites named by the spawns (lowercase AegisName = client sprite name), plus the novice
mobs=$(paste -sd'|' data/conv/db/sprites.txt)
node "$ex" --extract data/raw --grf "$grf" \
    --match "^data\\\\sprite\\\\(몬스터\\\\($mobs)|인간족\\\\몸통\\\\남\\\\초보자_남|인간족\\\\머리통\\\\남\\\\1_남)\\.(spr|act)\$" > /dev/null
while read -r s; do
    uv run --quiet tools/ro_convert.py sprite "data/raw/data/sprite/몬스터/$s.spr" "data/raw/data/sprite/몬스터/$s.act" \
        "data/conv/sprites/$s"
done < data/conv/db/sprites.txt
uv run --quiet tools/ro_convert.py sprite "data/raw/data/sprite/인간족/몸통/남/초보자_남.spr" \
    "data/raw/data/sprite/인간족/몸통/남/초보자_남.act" data/conv/sprites/novice_m_body
uv run --quiet tools/ro_convert.py sprite "data/raw/data/sprite/인간족/머리통/남/1_남.spr" \
    "data/raw/data/sprite/인간족/머리통/남/1_남.act" data/conv/sprites/novice_m_head
du -sh data/conv
