# Integratiegids voor `ro_mob_scan.py` (WP-07)

Deze losse Python-tool verzamelt alle unieke monster-ID's en `AegisName` sprite-namen uit rAthena `npc/pre-re/mobs/` en `db/pre-re/mob_db.yml` voor een gekozen maplijst (standaard de 14 mappen van `TASK-04`).

## Koppeling door de GitHub-AI bij `WP-07`
1. Verplaats `ro_mob_scan.py` naar `tools/ro_mob_scan.py` en `test_mob_scan.py` naar `tools/test_mob_scan.py`.
2. Draai `python3 tools/test_mob_scan.py` om de parser-tests te verifiëren.
3. Gebruik `python3 tools/ro_mob_scan.py --spawns "$RATHENA/npc/pre-re/mobs" --mob-db "$RATHENA/db/pre-re/mob_db.yml" --maps "$@" --format aegis` vanuit `tools/ro_assets.sh` zodat niet langer alleen de vaste lijst van 4 monsters wordt geëxtraheerd en geconverteerd, maar elk monster dat op de gekozen mappen spawnt.
