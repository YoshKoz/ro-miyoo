---
id: PKG-034
title: Build current accepted main with the existing pinned Miyoo SDK
milestone: M0
lane: packaging
priority: high
status: review
owner: codex-pkg034-wsl-20261120
gate: automated
claimed-at: 2026-11-20
depends-on: [PIPE-032]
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

An AI on the existing SDK host first records its own preflight. If prerequisites exist, coordinator moves this card Ready and executor claims it; do not force a claim or reinstall to hide this WSL-local blocker. Device work remains subject to the agreed phase; no SSH/deployment/release from this card alone.

## Lokale preflight en startpunt opvolger

De huidige main is hostgeaccepteerd. In deze Ubuntu-WSL ontbreken de effectieve MIYOO_CROSS-compiler, MIYOO_SYSROOT en SDLC/install/lib/libSDL2.a; Windows wsl --list vond alleen Ubuntu. Dit is geen afwezigheidsclaim over andere hosts. Gebruik de al werkende SDK-host en de bestaande BUILD.md-procedure; deze sessie installeert geen SDK en start geen apparaatwerk. PIPE-032 is daadwerkelijk gemerged, dus die afhankelijkheid is voldaan. Claim na succesvolle eigen preflight en zichtbare coördinatorbevestiging.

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
