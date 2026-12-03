# RO-Miyoo NPC-plaatsing en runtime-assets

Basis f8361bb5b4571e69f6be8a99417867de0af7aa2c. Eigenaar Codex/G14, lokaal. Scope #141/#161 en uitrustingsoverlays. Branch content/npc-runtime-20261202. Antigravity 823adbf wordt read-only gebruikt. Bronset g14-25map-candidate-01-with-bgm, ongewijzigd. Geen ontwikkelremote geconfigureerd.

## NPC-25 pilot

- Swift attempt 01 failed on the record offset. Attempt 02 incorrectly gated on facing. Attempt 03 produced the one-record patch. Codex tightened parsing, errors and file handling and wired the script into conversion. Gemma4 approved that applied diff.
- Commit 2a2d1ee55d3a15946cc9ad3658eb2c0d3e8784f8. Focused real RNPC tests PASS. Full content improved from 591/600 to 592/600, with the other eight known placement checks still open.
- Model evidence /home/g14/.local/state/ro-miyoo-model-evidence/NPC-25-placement

## NPC-25 remaining placements

- PASS commit 5f1eb2438afc2e7b558e0638b1ddb6300924718b. All nine baseline failures resolved. 23 gameplay records moved, two mercenary administration controls represented by internal records with identical bytecode and events. GAT files exactly reproduce the six RMAPs. The church tomb remains reachable through the Father Bamph quest warp.
- PASS 600/600 content checks, 35/35 real route checks, shops and 25-map region gate. Independent runtime placement scan reported zero blocked and zero stranded. Host with SDL, host suites and 1,025 ARMv7/QEMU core checks passed. Logs and corrected metadata checksums are adjacent to this report.
- Swift produced the script logic on call 07 after two scoped recoveries. Qwen supplied the shop record walker on call 09. Codex integrated and simplified the two outputs and wrote regression checks. Independent Gemma4 approved applied diff on call 10.

## WORLD map-name runtime regression

- PASS commit 17d1e1ef7ca3e034d9d7c0e4c1e0bef2ef7efa55. Swift generated the exact core patch. Codex added a red/green regression to traverse and reload an official-format map name with @ and -, while rejecting separators and dots. Gemma4 approved applied changes.
- Before 507/526 maps loaded. After 526/526 loaded with the production C parser. Host, SDL and 1,026 ARMv7/QEMU core checks PASS, 25-map content still 600/600.

## 526-map runtime inventory

- PASS 526 GAT/GND/RSW triplets from the pinned local GRF. 58 names use a client alias. 477 unique source layouts. The 27 batches and source/runtime SHA-256 files are indexed in world-batches.tsv and world-rmap-*.tsv.
- PASS all 526 RMAP/RINF pairs open in the native production engine. RNPC compiled for all 526, 8,288 compiled scripts, 176 left out with reasons in world-npc.json. The content migration repairs nine legacy placements still present in the regenerated assets. Across the complete regenerated world the runtime audit records 297 blocked NPC feet, including 61 with no walkable cell in talk range.
- PASS 526 ground meshes and PNG atlases with matching dimensions and no missing ground textures. Two dependency extractions initially failed with ENOMEM; restarted individually from the same GRF and both passed.
- PASS source scenery model references for all 526 maps. All extracted manifest references exist. Yuno has 82 model-texture names absent from the source extraction manifest. Sprite contract inventory found actual SPR/ACT sources for 514/516 monster stems and 411/460 NPC stems using the current lookup rules. The exact missing names are in world-sprite-coverage.tsv.
- Mapcheck PASS with zero dropped catalogue warps. Static region gate FAIL with 20 warp geometry findings, 311 reachability findings, and nine return-path findings. These are static warp results. Quest and instance transitions require separate execution evidence.
- BGM PASS for all 125 mapped tracks across 522 maps. Four rows lack a mapping in the source table.
- Geffen test batch geffen, geffen_in and gef_fild00 has complete staged terrain and decor. Host renderer produced 12 full frames. This is the visual sampling scope beyond the initial 25 maps. The 526-map bundle has not passed a full decor or gameplay run.
- Map test code 17d1e1ef7ca3e034d9d7c0e4c1e0bef2ef7efa55. All world output staged under world-runtime or explicit scratch roots, separate from the 25-map candidate.

## Equipment overlay validation

- PASS commit f8ff0683816aad88989a2d86dc54d6844a8c3b6d. The real novice Sword has no pixels in ACT group 10 and eight visible frames per direction in group 11. Swift implemented the selection and Z-order change. Codex integrated the exact snippets and fixtures. Gemma4 approved.
- Real SDL pixel-diff test with and without the layer. Before: Knife 8/8 and Sword 0/8. After: Knife 8/8 and Sword 8/8. Same equipped save, map, 12 attack frames and renderer in both lanes.
- PASS 600/600 content checks, full host and SDL tests, 66/66 render-memory checks and 1,026 ARMv7/QEMU core checks. All test logs are adjacent.
- Reproducible overlay test source and replay.sh are in overlay-test. Input screenshots use the validated 25-map geography and the separately generated RIT2 equipment database. The approved 25-map asset set remains outside the test stage.

- Replay PASS from a fresh extraction. 96 SDL captures and both weapons visible in eight attack directions. Asset checksums and the report cover only the local test stage.
- Model ledger /home/g14/.local/state/ro-miyoo-model-evidence/ro-miyoo-content-20261202-calls.tsv. There were 20 completed Ollama responses with 36,366 evaluated input tokens and 17,603 generated output tokens. Several responses needed focused correction, recorded alongside the raw streams.
