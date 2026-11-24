# Pull requests

Complete index of the pull requests opened against this repository, oldest number
first. Taken from the GitHub API on 2026-11-14; update the states here when a pull
request changes. Issue #31 is not a pull request and is listed below the table.

| State | Meaning |
|---|---|
| merged | Merged into `main`. The merge commit is on `main`. |
| closed | Closed without merging. Its plan or scope did not land. |
| open | Still under review. Not evidence of anything until it is merged and tested. |

| # | opened | author | state | title |
|---|---|---|---|---|
| #1 | 2026-11-12 | jaaperror | merged | Fix core stability bugs and build a device playtest |
| #2 | 2026-11-12 | YoshKoz | merged | docs: device playtest results 2026-11-12 |
| #3 | 2026-11-12 | jaaperror | merged | Add a software 2D render path and benchmark it on the device |
| #4 | 2026-11-12 | YoshKoz | merged | docs: device benchmark results, software 2D path (PR #3 build) |
| #5 | 2026-11-12 | YoshKoz | merged | feat(tools): render map trees and props to billboards (ro_decor.py) |
| #6 | 2026-11-12 | YoshKoz | merged | feat(core): natural regen, Bash skill, per-level stat growth |
| #7 | 2026-11-12 | YoshKoz | merged | feat(core): A* chase and rAthena pre-renewal stats, damage and exp |
| #8 | 2026-11-12 | YoshKoz | merged | feat(render): draw with soft_gfx instead of GLES2 |
| #9 | 2026-11-12 | jaaperror | closed | docs: playtest steps for the software-rendered game |
| #10 | 2026-11-12 | YoshKoz | merged | docs: device playtest logs, soft_gfx game build (PR #8) |
| #11 | 2026-11-12 | jaaperror | merged | perf: log a per-frame cost split (draw sections, copy, present) |
| #12 | 2026-11-12 | YoshKoz | merged | test(ui): offline button + HUD test of the real game |
| #13 | 2026-11-12 | YoshKoz | merged | fix(hud): show SP next to HP |
| #14 | 2026-11-12 | YoshKoz | merged | docs: 10-minute soak + device input check (PR #8) |
| #15 | 2026-11-12 | YoshKoz | merged | perf: ground chunk cache; feat: map decor (trees, props) |
| #16 | 2026-11-12 | YoshKoz | closed | feat: data-driven content slice (prontera + prt_fild08, warps, rAthena mobs/items) |
| #17 | 2026-11-12 | YoshKoz | merged | feat(ui): START menu (items, status points), NPC shops, prt_in, town buildings |
| #18 | 2026-11-12 | YoshKoz | merged | feat(audio): map BGM and the client's sound effects |
| #19 | 2026-11-12 | YoshKoz | merged | feat: data-driven content slice (prontera + prt_fild08, warps, rAthena mobs/items) |
| #20 | 2026-11-12 | jaaperror | merged | test: AI hand-off for the integrated main playtest |
| #21 | 2026-11-13 | YoshKoz | merged | Record integration playtest results and clarify project documentation |
| #22 | 2026-11-13 | jaaperror | closed | test: close physical playtest gaps with required evidence |
| #23 | 2026-11-13 | YoshKoz | closed | fix(art): soft ground shadows, plug floor gaps, no walk frames for static monsters |
| #24 | 2026-11-13 | jaaperror | merged | test: execute shop transactions, then audit missing map objects |
| #25 | 2026-11-13 | YoshKoz | merged | test(playtest): physical evidence gate and honest open status |
| #26 | 2026-11-13 | YoshKoz | merged | feat(render): turn the camera in 45-degree steps with L and R |
| #27 | 2026-11-13 | YoshKoz | merged | fix(art): soft ground shadows, floor gaps, static-monster frames, lighter tree see-through |
| #28 | 2026-11-13 | jaaperror | merged | docs: execution brief for shop and camera measurements |
| #29 | 2026-11-13 | YoshKoz | merged | perf(render): keep the turned camera at 59 fps on the device |
| #30 | 2026-11-13 | jaaperror | merged | test: strengthen PR29 upscale coverage and portable UI harness |
| #32 | 2026-11-13 | YoshKoz | merged | test(playtest): partial shop/camera/map dossier for 91dbe9f (refs #31) |
| #33 | 2026-11-13 | jaaperror | closed | test: grotere fase-B integratieronde voor volledige startregio |
| #34 | 2026-11-13 | jaaperror | merged | test(playtest): host-CSV- en savecontroles voor het PR32-dossier |
| #35 | 2026-11-13 | YoshKoz | merged | fix(soft_gfx): no out-of-range float-to-int conversions in sg_affine_quad (refs #31) |
| #36 | 2026-11-13 | YoshKoz | merged | ci: host tests op elke PR |
| #37 | 2026-11-13 | YoshKoz | merged | tools: deterministic device test script (devtest.sh) |
| #38 | 2026-11-13 | YoshKoz | merged | ci: lint, Copilot setup steps, AGENTS.md, PR template |
| #39 | 2026-11-13 | jaaperror | merged | fix(devtest): geen vals winkel-PASS bij ongeschreven save; MainUI hervatten bij afbreken |
| #40 | 2026-11-13 | dependabot[bot] | merged | chore(deps): bump actions/checkout from 4 to 7 |
| #41 | 2026-11-13 | jaaperror | closed | test: gezamenlijke hostbasis, meetbewijs en S05-parserfix |
| #42 | 2026-11-13 | YoshKoz | merged | Engine: RSW yaw for decor, warp portal sprite, client menu chrome and font |
| #43 | 2026-11-13 | YoshKoz | merged | Board: one card per task with a generated kanban view |
| #44 | 2026-11-13 | jaaperror | merged | fix/test: gezamenlijke kandidaat, veilige runner en grotere integratieronde |
| #45 | 2026-11-13 | jaaperror | merged | docs: afgebakend SDK-herstel en verplichte startup-gate vóór gameplay |
| #46 | 2026-11-13 | jaaperror | closed | toolchain: SDL2-familie-invoer vastpinnen en hergebruik weigeren (PKG-007, host) |
| #47 | 2026-11-13 | jaaperror | merged | test(harness): regressie voor lege rod-stdin in route_run.sh |
| #48 | 2026-11-14 | YoshKoz | merged | host: PKG-007 — backends, tweede buildmap, hostgates en pakket voor c1e5423 |
| #49 | 2026-11-14 | YoshKoz | merged | docs: make the README, architecture and build pages easier to scan |
| #50 | 2026-11-14 | YoshKoz | merged | ui: client chrome for the menu and crisp 1-bit HUD text |
| #51 | 2026-11-14 | YoshKoz | merged | pkg: drop the EGL/GLES stubs and gate the library closure |
| #52 | 2026-11-14 | YoshKoz | merged | game: fade a new map in, and check the placement that broke twice |
| #53 | 2026-11-14 | YoshKoz | merged | gate: IDENTITY_OK, RUNTIME_COMPATIBLE en STARTUP_OK als losse bewijzen (QA-017, host) |
| #54 | 2026-11-14 | YoshKoz | merged | review: PKG-007 dossier — eerlijke pre-fix-telling, ruw log, positieve pintest |
| #55 | 2026-11-14 | YoshKoz | merged | decor: lay flat models on the ground instead of billboarding them |
| #56 | 2026-11-14 | YoshKoz | merged | evidence: echte Miyoo-backend opent en presenteert een frame (QA-017 target start) |
| #57 | 2026-11-14 | YoshKoz | merged | gate: QA-017 startup gate with real driver telemetry (rebased onto main) |
| #58 | 2026-11-14 | YoshKoz | merged | test(input): reproduce the lost-release sticky movement (ENG-008) |
| #59 | 2026-11-14 | YoshKoz | merged | docs(process): state the hybrid process, mirror stages as milestones, add issue forms |

## Notes on the current state

- **Issue #31 is not a pull request and stays open.** The shop/camera/map dossier
  is still partial; closing a plan or recording a partial dossier does not
  complete the acceptance criteria. See
  [the reconciliation document](shared-host-reconciliation.md).
- **#9, #16, #22, #23 and #33 were closed without merging.** #33 planned the
  larger phase-B integration round; the three-map/eight-yaw matrix, the full
  purchase/return/reload route and the 30-minute soak are still open, and a closed
  plan does not cancel them.
- **#40 is merged** and moved `actions/checkout` from 4 to 7 in the workflows. The
  open candidate was branched before that merge, so merging it must not revert the
  bump.
- **#41 is closed** in favour of **#44**. It delivered the independent host suite,
  the `standalone-host` workflow, the S05 parser fix and the both-compiler
  measurement; that work is carried inside #44, and #41 is kept for its review
  trail.
- **#44 is the open combined candidate**. Its branch was reviewed on
  `integration/expanded-candidate-final` at `9f50a1c`: `main` (`2f055f7`), PR42
  head `5eb6d6b` and two host fixes are merged in, so merging it no longer
  reverts the `actions/checkout` bump and no longer drops the later PR42 decor
  fix. Its host re-run and the first device attempt are recorded under
  [`playtest-results/2026-11-13-expanded-harness/9f50a1c/`](../../playtest-results/2026-11-13-expanded-harness/9f50a1c/RESULTS.md);
  the earlier measurement on `2537e74` stays as history. Those results are host
  evidence plus one labelled device attempt: the appointed LAN executor reached
  `preflight` PASS, then all S01-S07 stopped at `SDL_Init: No available video
  device` because no ARM build with the Miyoo SDL video backend exists on that
  host. Real converted content, shops, camera, audio and visuals remain NOT RUN.
- **#42, #43 and #44 are merged.** #44 landed on `main` as `5694ee0` after the
  branch was brought up to date (`main` plus PR42 head `5eb6d6b`); GitHub then
  marked #42 and #43 merged on their own commits, so nothing landed twice.
- **Pull requests from a fork report no checks in this repository.** It is private,
  so GitHub queues no workflow run for a fork pull request and offers no approval
  prompt either; #34, #39, #41 and #44 were opened that way. Branches in this
  repository do get `lint` and `standalone-host` on every push. The rule is in
  [AGENTS.md](../../AGENTS.md).
