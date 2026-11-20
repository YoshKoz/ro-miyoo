---
id: PKG-034
title: Build current accepted main with the existing pinned Miyoo SDK
milestone: M0
lane: packaging
priority: high
status: done
owner: codex-pkg034-wsl-20261120
gate: automated
claimed-at: 2026-11-20
depends-on: [PIPE-032]
pr: 102
evidence: [playtest-results/2026-11-20-pipe032/target-build-preflight.json, playtest-results/2026-11-20-pipe032/existing-wsl-build-hosts.json, playtest-results/2026-11-20-pkg034/RESULTS.md]
updated: 2026-11-20
---

## Goal

Build current accepted source with the pinned Miyoo SDK/SDL. New explicit owner authorization on 20 November 2026 extends this card to install the required build environment on this WSL Ubuntu; the previous existing-host-only restriction is superseded for this scoped task. No device deployment/start is authorized.

## Acceptance criteria

- [x] Named source commit/tree and effective MIYOO_CROSS/MIYOO_SYSROOT/SDLC verified against existing pins.
- [x] Current ARM build succeeds; ELF ARMv7 hard-float, interpreter/library requirements and binary SHA-256 recorded.
- [x] Package and asset/font manifest recorded; private owned assets remain local, no Gravity files/public release added.
- [x] Handoff to device preflight/shops/camera/physical cards with exact package/binary and no claimed device PASS.

## Touch points

- Existing build.sh/toolchain/pins.sh/BUILD.md as read-only build procedure; implementation fixes require a separate scoped reservation.
- Own evidence dossier and this card/generated board through the integrator.

## Next executor

SDK setup/current candidate host acceptance is Done via PR #102. Use the existing
local env.sh and verify; do not reinstall working tools. The designated device AI
reserves its own preflight/shops/camera evidence, then Yoshi performs physical
checks according to docs/PLAYTEST-AI.md. No device card was closed here.

## Historical preflight before the newly authorized installation

The original effective compiler/sysroot/SDL paths were absent. The owner then
explicitly authorized local setup on this WSL Ubuntu; the previous existing-host
restriction was superseded for this task. Full raw failure/success logs remain
in the evidence dossier. Current paths and usage are in BUILD.md/env.sh.

## Nieuwe expliciete opdracht en reservering

Eigenaar machtigt nu SDK/dependency-installatie op deze PC (WSL Ubuntu).
Integrator codex-pkg034-wsl-20261120; basis main 9951140e532387350f3b1ad7bd9716ca7f2a64ab;
branch feat/pkg034-wsl-sdk; werkmap /home/g14-user1/pkg034-wsl-build.
Reservering: https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7034780444.
Aanvulling module: https://github.com/YoshKoz/ro-miyoo/issues/92#issuecomment-7035004447.
Private SDK: /home/g14-user1/toolchains/ro-miyoo/20261120. Originele bronnen/
repositories/saves/modelconfig blijven ongemoeid; geen targetstart/deployment.

Extra scope: toolchain/setup-wsl.sh, setup_wsl.py, miyoo-sdk-lock.json,
test_setup_wsl.py; bestaande bouwscripts uitsluitend bij bewezen probleem;
BUILD.md, docs/sources.md, SAMENWERKING/OPENSTAAND/progress, CHANGELOG, eigen
bewijsdossier en integrator-bord/cardstatus. De bestaande compilerproef, M0
SDL-gates en initiële strikte game-ARM-build zijn daadwerkelijk geslaagd.
Een schone finale bibliotheekbuild en volledige eindcontrole volgen.

ARM-testconfiguratie aanvullend gereserveerd in #92: tools/arm_qemu_test.sh
herkent MIYOO_CROSS en biedt expliciet ARM_CORE_ONLY, met negatieve tests in de
nieuwe SDK-testmodule. QEMU-user gebruikt drie extra Ubuntu-pakketten zonder
upgrades/removals of binfmt-aanbeveling; geen systeem-VM of device-start.

## Uitgevoerde acceptatie

Finale 23 groepen PASS; 16 SDK- en 5 ZIP-tests normaal/-O; 522 echte ARM-checks
onder Cortex-A7 QEMU; strikte game-ARM-build/package/closure en echte kitbinding.
Bewijs: playtest-results/2026-11-20-pkg034/RESULTS.md. SDK/scriptbeperkingen en
oude mislukkingen blijven expliciet zichtbaar. Alleen host-/ARM-ISA-acceptatie,
geen apparaat- of fysieke PASS; kaart nu review, Done pas na echte merge.

## Accepted merge

Actually merged PR #102: 51449bfb6a57ff56a03128a76c9b15a425d9c3c6.
23 final groups PASS, 16 SDK/five ZIP tests normally/-O, 522 actual ARM core
checks, strict ARM game/package/closure and real playtest binding. All 203
published changed blobs verified against local files. Only host/ARM-ISA scope;
physical/device NOT RUN. Completed source claim released after status integration.
