# Integration playtest plan

## Current execution entry point

For a new candidate use [PLAYTEST-AI.md](PLAYTEST-AI.md): the private fixture/route/session kit,
current ARM binding and verifiable results export. Start with SAMENWERKING.md on current main.
Use P01–P06 consistently; older M labels remain historical (DEV-005 save/reload is P05).
The old structural checker is retained for old dossiers only, not new kit acceptance.
No current ARM package is implied by host preparation. PKG-034 remains the SDK-host dependency.

## Historical results so far

The first run used build `3caeda0`. Its [results and device logs](../playtest-results/2026-11-12-integration/3caeda0/RESULTS.md)
cover the automated checks and the later interactive session. That session
confirmed entry into the Tool Dealer shop, returning to Onion, and loading a
save. It did not complete the physical checks in M01–M06. YoshKoz should record
the observations for each check; anything not observed stays open.

The plan below describes the original test round. For another run, record the
new build's full commit ID and keep its results separate.

## Gates

- **Automated gate, per change:** `./build.sh test`, `./build.sh content`
  (exit 77 means not run, not passed) and `./build.sh ui` where the SDL
  development libraries are available. A failing check blocks the change.
- **Physical gate, per release candidate:** the P01–P06 observations in
  [the playtest checklist](../packaging/PLAYTEST.md) and the P01–P06 dossier in
  [physical-closeout.md](physical-closeout.md), checked with
  the new `tools/playtest_kit.py` workflow (legacy checker only for old dossiers). This gates a release or a hand-off to
  testers. It does not block content work, which merges behind the automated
  gate.

## Test work

Prepare and execute the automated parts of this plan, then deliver one
versioned Miyoo package and a short manual checklist to the tester. Preparing
the package does not mean it has passed the physical checks.
Do not change game code on the branch under test. Fix blockers on a separate
branch, add regressions, and rebuild with a new identity before retesting.
Content work on other branches is not blocked by this test round.

Baseline inspected when writing this plan: `48211e9` (main after content,
menu/shop, decor/cache and audio merges). At execution, resolve current main
to a full SHA and record it. Use that same candidate for all test evidence.
If it changes, distinguish old results from the new candidate.

## Preparation and implementation work

- Read `build.sh`, `engine/test_gameplay.c`, `engine/test_ui.c`,
  `engine/main.c`, and `packaging/launch.sh` first. Extend the existing test
  harness rather than maintaining a second fake version of gameplay.
- Run `./build.sh test` and `./build.sh ui`; save full output and exit codes.
  Record actual check counts; do not copy counts from previous PRs.
  Confirm that sanitizer instrumentation was enabled, since the build script
  can fall back when unsupported.
- Check coverage of map travel, shop transactions, stat spending, death,
  and save/reload. Add deterministic regression tests for missing cases.
  Use a fixed RNG seed where feasible, record it, and assert before/after
  state rather than only checking messages or screenshots.
- Prepare two separate disposable save cases: a fresh character, and a
  progressed current-format save. State explicitly which older save versions
  are supported or rejected; do not silently claim migration works.
  Back up the tester's existing save outside the app directory. Never commit
  personal saves. Test invalid/truncated saves in temporary directories only.
- Build in clean staging directories with the user's converted assets.
  Do not ship stale files left by previous `assets` runs. Verify sprites,
  ground, decor, map metadata, mobs/items DB, NPCs, item icons, BGM and SFX
  used by the chosen route. Report missing/fallback assets by name.
  Keep all Gravity assets local, outside git.
- Produce a manifest: full SHA, dirty/clean state, RO_VERSION, toolchain,
  dependency versions, binary and ZIP SHA-256, and an asset file/hash inventory.
  Record the source data.grf hash locally, not its contents. Set
  `RO_VERSION=<candidate identity>` explicitly for a git-archive build.
  Keep the detailed asset manifest local; commit only a small summary if safe.
- Make sure the package contains the correct test instructions, not just the
  earlier benchmark/profile-only instructions. Preserve the normal Onion
  launcher, including MainUI and audioserver restoration.

Deliver the package privately, identify its checksum in the result notes,
and point the tester to this plan. A git PR does not automatically deliver
a compiled binary. Do not upload proprietary assets to a public release.

## Automated acceptance cases

| ID | Scenario | Assertion |
|---|---|---|
| A01 | Fresh start with and without converted data | Correct start/map/DB selection; deliberate fallback is identified, not mistaken for real-content coverage. |
| A02 | Travel between prontera, prt_fild08 and prt_in | Valid walkable destination; no immediate warp loop; player progression/inventory preserved; correct map identity after save/reload. |
| A03 | Combat, Bash, recovery and death | Damage/SP/cooldown behavior is asserted; death/respawn works without corrupting inventory or leaving invalid targets after map change. |
| A04 | Buy/sell and healing | Known item ID, count and price; exact zeny delta; insufficient funds/full inventory rejected without partial charge or duplication; used item count and HP change correctly. |
| A05 | Status menu | Cost/points/stat before and after; insufficient points rejected; opening/closing menu and tabs does not accidentally consume or buy an item. |
| A06 | Save current progress then reload | Compare map, position, level/EXP, zeny, item IDs/counts, base stats/status points and relevant HP/SP state according to the documented save contract. |
| A07 | Unsupported/corrupt save | Clear documented behavior, no crash, no accidental overwrite of the only original copy; valid saves remain loadable. |
| A08 | Repeated transitions and UI/audio lifecycle | At least 20 travel cycles in a deterministic host scenario; no sanitizer errors; assets/audio resources released or bounded by documented caches. |

Separate fixture-driven tests from tests of the packaged real assets.
Where the current APIs cannot test an assertion, implement the smallest
test seam or mark the case BLOCKED with the reason. Do not mark it PASS.

## Manual Miyoo test: approximately 20 minutes

Before starting: record Onion/firmware, device model, volume, CPU governor,
frequency policy and build identity. Keep the same policy as the previous
test; do not overclock just to pass. Start normally via Apps, with sound on.
Back up the existing save and use the prepared disposable test case.
The tester records approximate elapsed times for each phase.

| ID | Duration | Action and observation |
|---|---|---|
| M01 | 2 min | Fresh start: verify actual player/monster artwork versus named fallbacks, colours/orientation, HUD, movement and all physical buttons. |
| M02 | 4 min | Walk town → field → town → interior → town, repeating where possible. Confirm entrances/exits, no trapping or warp loops, correct music changes, trees/buildings and player visibility. AI supplies verified route/coordinates before the test. |
| M03 | 5 min | Fight several monsters in view, move through dense decor, use Bash repeatedly and collect drops. Note fps, held-button response, sound effects and any pauses/stutters. A single-target demo cannot substitute for this load. |
| M04 | 4 min | Buy a known potion, use it while injured, sell a spare item and spend status points. Record exact item/count/zeny/stat deltas and verify the menu really pauses gameplay. |
| M05 | 2 min | Note position/map, level/EXP, zeny, inventory and stats; SELECT to save/exit. Verify Onion and its sound return; relaunch and compare recorded state. |
| M06 | 3 min | Repeat a short travel/combat/menu cycle with the reloaded save. Exit normally and verify MainUI/audio restoration again. |

After any crash preserve the log before another launch: launch.sh overwrites
`log.txt`. For save/reload runs copy each session's log to a uniquely named file.
Document physical-button and audible-audio checks separately from SSH-injected
input and automated captures.

## Acceptance and escalation

- No crash, freeze, save/progression loss, invalid warp, item duplication or
  incorrect currency transaction in the scenarios above.
- Report every 10-second fps interval for active combat. Candidate target:
  every measured active-combat interval >=30 fps and peak process RSS <48 MiB.
  Report worst-frame time separately; do not hide individual stalls behind
  average fps. Explain missing samples or loading periods explicitly.
- Track `perf` and `prof` with phase timestamps. Compare ground, decor,
  sprites/HUD, tick, copy and present costs. Do not infer the bottleneck from
  fps alone. Distinguish input, game logic, drawing and display waiting.
- Memory must settle after warm-up and repeated map cycles. Report RSS/HWM
  and MemAvailable, swap if available. HWM is a historical maximum, not proof
  of a leak. An increasing cache may be bounded; unexplained persistent growth
  requires investigation. Do not demand 64 MiB free as a universal gate.
- A failing automated check blocks a "ready for manual test" declaration
  unless explicitly documented and agreed. Crash/data-loss/transaction bugs
  block acceptance. Other defects are listed with reproduction and severity.
- After fixes, repeat the failed scenario and affected regressions. Run a
  new 10-minute soak on the final combined candidate, not just the old PR #8
  build. Keep a manual multi-monster session alongside the lighter demo soak.

## Evidence and follow-up

Create `playtest-results/<date>-integration/<short-sha>/` with a filled copy of
`docs/archive/integration-results-template.md`, host test outputs, device session logs
and allowed screenshots. No raw client assets or personal saves in git.
Use PASS / FAIL / BLOCKED / NOT RUN and state evidence type for every claim.

Publish a results/fix PR to main with a concise recommendation. Do not merge
it or start new content merely because the tests were prepared. GitHub does
not guarantee an AI starts when this PR appears: YoshKoz must hand this
assignment to his AI or have a configured trigger.
