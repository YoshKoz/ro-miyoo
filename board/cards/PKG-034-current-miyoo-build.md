---
id: PKG-034
title: Build current accepted main with the existing pinned Miyoo SDK
milestone: M0
lane: packaging
priority: high
status: blocked
owner: unclaimed
gate: automated
depends-on: [PIPE-032]
evidence: [playtest-results/2026-11-20-pipe032/target-build-preflight.json, playtest-results/2026-11-20-pipe032/existing-wsl-build-hosts.json]
blocked-by: effective WSL crosscompiler, sysroot and SDL archive absent; requires an existing pinned-SDK build host
updated: 2026-11-20
---

## Goal

Build the current accepted source, not an old installed binary, on the designated host with its already pinned Miyoo SDK/SDL. This does not redo the historical PKG-007 recovery and does not authorize automatic SDK downloads/installation or device deployment.

## Acceptance criteria

- [ ] Named source commit/tree and effective MIYOO_CROSS/MIYOO_SYSROOT/SDLC verified against existing pins.
- [ ] Current ARM build succeeds; ELF ARMv7 hard-float, interpreter/library requirements and binary SHA-256 recorded.
- [ ] Package and asset/font manifest recorded; private owned assets remain local, no Gravity files/public release added.
- [ ] Handoff to device preflight/shops/camera/physical cards with exact package/binary and no claimed device PASS.

## Touch points

- Existing build.sh/toolchain/pins.sh/BUILD.md as read-only build procedure; implementation fixes require a separate scoped reservation.
- Own evidence dossier and this card/generated board through the integrator.

## Next executor

An AI on the existing SDK host first records its own preflight. If prerequisites exist, coordinator moves this card Ready and executor claims it; do not force a claim or reinstall to hide this WSL-local blocker. Device work remains subject to the agreed phase; no SSH/deployment/release from this card alone.

## Lokale preflight en startpunt opvolger

De huidige main is hostgeaccepteerd. In deze Ubuntu-WSL ontbreken de effectieve MIYOO_CROSS-compiler, MIYOO_SYSROOT en SDLC/install/lib/libSDL2.a; Windows wsl --list vond alleen Ubuntu. Dit is geen afwezigheidsclaim over andere hosts. Gebruik de al werkende SDK-host en de bestaande BUILD.md-procedure; deze sessie installeert geen SDK en start geen apparaatwerk. PIPE-032 is daadwerkelijk gemerged, dus die afhankelijkheid is voldaan. Claim na succesvolle eigen preflight en zichtbare coördinatorbevestiging.
