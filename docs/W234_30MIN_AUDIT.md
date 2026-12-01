# W2/W3/W4: 30-minute real-content camera, asset and monster audit

> **Historical audit assignment.** This plan and its model/task assignment are
> not current authority. Read the current [AI workflow](ai-collaboration.md),
> [asset policy](asset-workflow.md) and [central instructions](../AGENTS.md)
> before any new run. The accepted asset set is currently **BLOCKED**.

**Koers (herhaal bij elk incident):** W2 [#160](https://github.com/YoshKoz/ro-miyoo/issues/160), W3 [#161](https://github.com/YoshKoz/ro-miyoo/issues/161), W4 [#162](https://github.com/YoshKoz/ro-miyoo/issues/162) → méér speelbare kaartregio's, juiste cameradraaien en spawns, correct gebruikte assets, minimaal geheugengebruik. Qwen bouwt en test, Gemma controleert; maximaal 3 betekenisvolle herstelrondes en pas dan een budgetbegrensde Codex-escalatie. Geen LAB-experimenten.

## Start op G14 / WSL

**Tijdsduur:** voorcontrole ongeveer 2–10 seconden. De daaropvolgende uitvoering heeft een **maximum van 30 minuten**, kan zinvol eerder stoppen wanneer echte assets of benodigde libraries ontbreken en kan door procesafsluiting enkele seconden verschil vertonen. De runner heeft een deadline, tijdslimieten per fase, logbestanden en procesgroepscleanup. Het model voert geen GitHub-push, merge of apparaat-SSH uit.

```bash
cd ~/projects/ro-miyoo-roadmap
git fetch origin feat/w234-thirty-minute-content-audit
git show origin/feat/w234-thirty-minute-content-audit:tools/w234_30min_content_audit.py > /tmp/w234_30min_content_audit.py
git show origin/feat/w234-thirty-minute-content-audit:tools/test_w234_30min_content_audit.py > /tmp/test_w234_30min_content_audit.py
python3 -m py_compile /tmp/w234_30min_content_audit.py /tmp/test_w234_30min_content_audit.py
python3 /tmp/test_w234_30min_content_audit.py
python3 -u /tmp/w234_30min_content_audit.py \
  --repo "$PWD" \
  --output "/tmp/ro-w234-$(date +%Y%m%d-%H%M%S)" \
  --minutes 30
```

If your legal client files live somewhere else, configure `RO_DATA` to a directory containing **all three**: `data.grf`, `extract-grf.mjs`, and `rathena/conf/maps_athena.conf`. Or set `RO_ASSET_ROOT` to an existing local directory containing `data/conv/maps/` or `assets/maps/`. The script discovers additional locations in common G14 WSL/Windows paths but cannot guarantee finding files outside these roots; **it never downloads or distributes copyrighted game assets**.

## Actual checks, in descending priority

1. **MAP-01:** time-bounded local search for converted assets, staged assets or a complete `data.grf`/extractor/rAthena trio. Uses only personal local files. When the trio is valid, attempts a bounded local conversion of Prontera, `prt_fild08`, `prt_in` first. Does not fabricate remaining regions.
2. **AST-01:** staged file counts and bytes per category, magic/header checks for `.rmap`, `.rinfo`, `.rdec`, `.rgnd`, `.rspr`, PNG; actual PNG decoding *if Pillow is installed*. Unsupported, untested and timed-out files count separately. Does not claim an image was visible merely because it decoded.
3. **W3/W4:** converter counts against the actual catalogue with `tools/mapcheck.py`; reachability/return checks of available initial Prontera maps with `tools/region_gate.py`; queue of 16 camera positions, spawn IDs/counts and asset readiness via `roadmap_map_matrix.py`.
4. **Engine:** once per run `bash build.sh test`; optional decor view/cache and real `build.sh content` checks if host SDL dev libraries exist.
5. **MAP-02:** build real native SDL host renderer and run every available map at camera yaw 0 first; then up to 15 more camera steps per map, with a unique log/exit code and parsed `prof`/`perf`/RSS evidence. Sample breadth first; 30 minutes cannot guarantee every angle of every map, especially with 25+ maps.
6. **MEM-01:** optional 60-second high-density demo monster run, 100 repeated map loads/warps and sustained 120-second high-density/map/render tests as time remains. Host RSS is not device RSS; the host 200 MiB *catastrophic ceiling* is not a substitute for the Miyoo's 48 MiB limit.
7. **Recovery:** every detected issue gets a W2/W3/W4 work package, evidence and suggested verification. The local Qwen3.5:9b and Gemma4:e4b pair may review these findings through Ollama **locally**, without premium calls. The resulting `AGENT_HANDOFF.md` is ready for the actual implementation supervisor.

## Evidence after execution

- `/tmp/ro-w234-*/report.json`: test statuses, assets, matrix per map×yaw, device `NOT_RUN`, host peaks, dependencies, findings and model diagnosis.
- `test_*.log`: exact command outputs (may contain local paths; private to G14).
- `mapcheck.json`, `region_gate.json`, `map_queue.json`: only if corresponding checks ran.
- `AGENT_HANDOFF.md`: scoped failure/fix work packages; does **not** by itself apply code edits.

No proprietary data or frames enter Git. The original source checkout is not modified; compilation and any conversion happen under a detached local worktree in the unique private output directory. Scripts can interact with existing files through symlinks, but only asset-file reads are planned after content discovery. No Miyoo hardware tests are run until current SDK/startup-device gate is explicitly cleared.

## Acceptance and limits

A host game process exiting cleanly with `prof`/`perf` does **not** prove every sprite/action/decor texture was visually correct or every map is fully playable. Pixel/visual QA and real-device `<48 MiB`/approximately 60 FPS remain open. The 30-minute run is best effort; cases not covered have `NOT_RUN`, not PASS.

**Important:** this tool performs discovery, conversion (where prerequisites exist), actual tests, and automatic creation of *diagnostic fix work packages*. It is not yet a trustworthy generic code-editing supervisor that will self-modify engine code, rebuild and retest every defect. Do not describe suggested Qwen/Gemma repairs as implemented until code and required tests exist.
