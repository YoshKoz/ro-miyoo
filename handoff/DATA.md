# Assets, published data and missing inputs

The code requires authorized Ragnarok Online client inputs for real-content conversion and a pinned pre-renewal rAthena tree for catalogue/DB/script inputs. The project’s historical input revision for this audit was rAthena `1ca3e7700939ea40120cb51a777f8681ba5e84ae`. Upstream records local rAthena modifications and unresolved converter provenance in its [asset lock](../config/assets.lock.json). Keep the source GRF outside Git and use fresh output directories for any reconversion.

## Included

- Conversion and staging source in the [commit registry](commits.tsv), including `ro_assets.sh`, `ro_db.py`, `ro_regions.py`, `ro_npc.py`, `ro_npc_placements.py`, `ro_decor.py`, `ro_mob_scan.py`, BGM tools, world catalogue changes and the small `catalog/npc-placements.tsv` correction recipe in `5f1eb24`.
- [Candidate manifests](data/asset-identities.json) with exact original manifest SHA-256, candidate ID, integrity status, original file counts and individual map output hashes. The output content stays with its original candidate.
- [World evidence](data/world) with 27 batch summaries, map/runtime hashes, layouts and alias selection, warp/gate and runtime findings, NPC/monster/art/audio coverage, and placement/overlay diagnostics. The [external file list](external-files.tsv) gives original SHA-256 for each transferred report and recipe.
- [Overlay replay source](experiments/tools/ro-miyoo-content-20261202-Mp0H7q/overlay-test) and [input/result notes](reports/overlay/README.md). Historical G14 paths in the archived replay are examples to bind to approved local inputs and a scratch engine checkout. The save generator creates fixtures locally.

## Local-only material

| Material | Reason and documented route |
| --- | --- |
| Original `data.grf`, extracted `GAT/GND/RSW/RSM`, `SPR/ACT`, textures, fonts, BGM/SFX, generated RMAP/RINF/RGND/RDE/RNPC/atlases/RIT2 and packs | Third-party client content or outputs containing it. Redistribution permission for this upload is unestablished. Rebuild with authorized input, pinned converter and recipes, then compare hashes. |
| 3-map legacy, 14-map, three shared 25-map variants, corrected 25-map content stage, world-runtime 526 and overlay experiment | Large procedural outputs and private variants. The manifest or scope and associated source appear in the archive. Keep the 3-map legacy RDE2 set distinct. A corrected 25-map stage has its own identity, and the 526 experiment has per-batch hashes and diagnostics. |
| Unpublished private rAthena working-tree edits or local input configurations | Upstream lock records an unresolved provenance dependency. Verify a clean pinned checkout or identify separately authorized source fixes before using the output as a canonical candidate. |
| Personal saves, device/environment identity, raw AI prompt/reply/event streams, tokens, cache databases, installers built locally, scratch executables, screenshots containing client art, benchmark archives | Kept local. Summaries, scripts that generate synthetic fixtures and selected structured evidence are transferred. Raw data and runtime files under private logs are outside the evidence bundle. |
| Canceled/model scratch attempts with empty or unparseable patches | The [file registry](external-files.tsv) identifies the affected files and their SHA-256. Affected source present in a verified Git object or applied patch is available through the registry. |

## 526-map experiment versus a playable world

`17d1e1e` fixes the C runtime acceptance of official IDs. The separate historical content run opened 526/526 RMAP/RINF pairs versus 507 before the fix. Its source inventory maps 526 catalogue maps to 477 unique layouts and 58 client aliases. It reported 8,288 compiled scripts, 176 omitted, 297 blocked NPC feet and 61 stranded NPCs. It checked 526 terrain/atlas sets and reported 82 Yuno scenery texture names absent from the source extraction manifest. Sprite coverage was 514/516 monster stems and 411/460 NPC stems under the tested lookup rules. Static region gating failed with 20 geometry, 311 reachability and nine return findings. The renderer sampled 12 frames across three Geffen maps beyond the initial region. Follow the [content report](reports/ro-miyoo-content-20261202-Mp0H7q-progress.md) and [test boundaries](VERIFICATION.md) before treating any of these as full gameplay coverage.
