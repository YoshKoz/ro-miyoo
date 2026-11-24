---
id: QA-035
title: Prepare reproducible physical playtest kit and AI evidence handoff
milestone: M6
lane: evidence
priority: high
status: done
owner: codex-playtest-20261120
gate: automated
claimed-at: 2026-11-20
depends-on: []
pr: 100
evidence: [playtest-results/2026-11-20-qa035/RESULTS.md]
updated: 2026-11-20
---

## Goal

Owner explicitly requested maximum safe preparation for Yoshi's physical test and his AI's verifiable GitHub handoff. This card closes host preparation only; no physical/device/ARM-build acceptance is implied.

Base main a74446a87f67b81d822926e55db1bced78d5d25d; branch feat/qa035-physical-playtest-kit; worktree /home/g14-user1/qa035-playtest-kit. Reservation/coordinator confirmation: https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7028552094.

## Acceptance criteria

- [x] Native game-API fixtures roundtrip, reject corrupt input and derive reachable actual-content routes/prices.
- [x] Session/build/runtime identities, immutable raw capture and failure-preserving public export have positive and negative tests, normally and under Python -O.
- [x] GCC/Clang strict standard/hostcheck and relevant content/shops/real UI + isolated goldens pass; raw failures/limits retained.
- [x] Yoshi/AI instructions explain safe separate app, six physical phases, extended cases, exact GitHub review procedure and remaining device/build dependencies.

## Touch points

- tools/playtest_kit.py, tools/test_playtest_kit.py, engine/tool_playtest_fixture.c, build.sh.
- packaging/PLAYTEST.md, docs/PLAYTEST-AI.md, docs/physical-closeout.md, docs/integration-playtest.md, docs/archive/integration-results-template.md.
- Extra expliciet gereserveerd: DEV-004-m03-field-combat.md, DEV-005-m04-save-reload.md, DEV-006-m06-relaunch-cycle.md; alleen nummering/checker/handoff, status blocked. Bevestiging: https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7029001440.
- Integrator only: AGENTS.md, docs/SAMENWERKING.md, docs/archive/OPENSTAAND.md, docs/progress.md, CHANGELOG.md, generated BOARD.md, this card and playtest-results/2026-11-20-qa035/.

## Boundaries and next executor

No engine runtime/game logic, existing saves/primary repositories, model configuration or SDK installation changes. Private assets/saves/ZIP/routes remain outside Git. PKG-034 requires the existing SDK host, then the appointed device AI and Yoshi execute their distinct gates. Host proof cannot mark those cards Done. Results/fixes use separate visible claims; shared docs have one integrator.

## Accepted merge

Host preparation accepted and merged via PR #100, merge 2468b0de1ad6228ed6156dc91438db8153a7cae4.
35 broad + 11 final host groups PASS; 7 additional exact-publication checks PASS;
all 133 published changed blobs match local evidence/source. See own ACCEPTED.json.
Done applies only to this host-preparation card. No SDK/device/physical gate closed.
Source claim released after status integration; next executor follows docs/PLAYTEST-AI.md.
