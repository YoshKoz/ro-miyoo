# Progress

## Actuele stand — 20 november 2026

De veertien-kaartenslice is hostgetest en PR #94 is na de volledige aanvullende eindronde gemerged. GCC/Clang standaard/hostcheck/content/shops/echte UI en de afzonderlijke acht synthetische goldenbeelden per compiler slagen. De baanbonussen, offline-fontterugval en schermafdrukreparatie zijn daarmee hostgeaccepteerd. Zie [het definitieve dossier](../playtest-results/2026-11-20-pr94-final/RESULTS.md) voor bronhashes, ruwe exits en precieze scopes.

PIPE-032 en PKG-034 zijn afgerond: de lokale WSL-SDK werkt en de eerdere ARM-kandidaat staat met kit op de geautoriseerde private release. VIS-033 is nu hostgeïmplementeerd en getest via PR107: cameravarianten, ankers, RDE4/legacyloader en harde 6MiB-decorcache; 540 ARMchecks, 14 kaarten/9202 views, eigen nieuwe package/kit. [Bewijs](../playtest-results/2026-11-20-vis033/implementation/RESULTS.md). De VIS-kaart blijft BLOCKED op daadwerkelijke apparaat-/fysieke acceptatie. Nieuwe uitgebreide downloadupload wacht op aparte toestemming; oude Yoshi-kandidaat blijft intact. PR105/106 zijn afzonderlijk en nog niet in deze testclaim opgenomen. Volg actuele [SAMENWERKING](SAMENWERKING.md) en [OPENSTAAND](archive/OPENSTAAND.md); onderstaande standen zijn historische context.

## Geplande volgende vijf pakketten

Zie [het concrete plan](archive/VIJF-WERKPAKKETTEN.md) en de vijf kaarten QA-036/ART-037/ART-038/ART-039/QA-040. Volgorde: gezamenlijke integratie, jobbodies, gronddrops, headgear, brede veertien-kaarten-/stress-/kitronde. Nog geen implementatie of nieuwe test-PASS geclaimd. Nieuwe downloadpublicatie uitgesteld op eigenaarverzoek; huidige fysieke kandidaat ongewijzigd.

## Historische stand — 2026-11-13

The game has a working Prontera and field slice with combat, drops, shops, stats, saving, menus and audio support. Full job progression and broader content are unfinished.

The latest recorded device candidate is `3caeda0`. Its [integration report](../playtest-results/2026-11-12-integration/3caeda0/RESULTS.md) includes automated gameplay checks and a 10-minute device run near 59 fps after startup, using about 19.5 MiB of resident memory.

A later interactive session on the same build reached the Tool Dealer and returned to Onion. M01, M02 and M05 have partial observations; M03, M04 and M06 remain open. YoshKoz must record the remaining physical observations separately. YoshKoz subsequently confirmed physical sound testing in PR #22 (issuecomment-6849107692). This is an owner's statement, not an AI measurement; do not request the same listening test again.

Content work continues behind the automated checks. The physical checklist gates a
release candidate; it does not gate ordinary merges or new maps and NPCs. See
[the integration playtest gates](integration-playtest.md#gates).

Host verification now includes an asset-independent integration suite that drives
the real `main`/SDL/UI/core/render/save path with generated fixtures:
`bash tools/hostcheck.sh`. It is described in [the host basis](archive/standalone-host.md)
and its measurement is recorded under
[the expanded-harness dossier](../playtest-results/2026-11-13-expanded-harness/2537e74/RESULTS.md),
with the handoff and the remaining device defects in
[the reconciliation document](archive/shared-host-reconciliation.md). Both are carried by
the open candidate, not by `main`. This is synthetic host evidence: real converted
content, the device, ARM performance, audio and visuals are still NOT RUN.

CI reports only on branches in this repository. A pull request opened from
`jaaperror/ro-miyoo` shows no checks at all, because this private repository
queues no workflow run for a fork pull request and offers no approval prompt
either. Contributors have write access here, so work in a branch here. Every pull
request is indexed in [the pull-request list](archive/pull-requests.md).

| Milestone | Current state |
|---|---|
| M0: Build tools | ARM builds work with an external compiler and Miyoo SDL libraries. See [BUILD.md](../BUILD.md). |
| M1: Device performance | Software rendering has been tested on the Miyoo. The earlier GLES renderer was too slow. |
| M2: Asset conversion | Maps, sprites, database data, scenery and audio are supported for the current three-map slice. Assets and some build inputs remain external. |
| M3: Engine | Movement, sitting (`2x` regen), map travel (`Fly Wing`, `Butterfly Wing`, Kafra teleport), collision, Kafra 32-slot storage & respawn saves, and save v6 migration (preserving v2–v5 saves) are implemented. Full physical movement and travel checks remain incomplete. |
| M4: Combat and stats | Pre-renewal physical & magic combat (`MATK`/`MDEF`), 10×10 elemental matrix, 15 weapon class size modifiers, ASPD scaling & potions, 25+ class skills across 1st/2-1/2-2 jobs, status ailments (`Poison`, `Stun`, `Blind`, `Curse`), Looter & MVP Boss AI, Base/Job EXP, levels, job stat bonuses and 50%/90% weight thresholds are implemented. |
| M5: Game content | Shops (with Merchant `Discount`/`Overcharge`), saves, 7 equipment slots, 88+ weapons/armors/accessories, Hollgrehenn equipment refinement (`+1..+10`), monster card compounding, Job Changer/Healer/Refiner/Culvert Guard NPCs and all 21 pre-renewal jobs (`Novice`, 6 first jobs, 6 `2-1` jobs, 7 `2-2` jobs, `Super Novice`) are implemented in the engine core. |
| M6: Presentation and packaging | Menus, music, effects and Onion packaging are implemented. Listening checks and repeated launch/quit tests remain open. |

## 2026-11-13 — placement, warp portals, menu chrome, font

See [TODO.md](archive/TODO-2026-11-13-audit.md) for the audit of what `data.grf` still holds that this slice does not convert, and
for what is still owed on the device.

- **Decor rotation**: `tools/ro_decor.py` now reads the RSW instance yaw (offset 228) and the node transforms it
  used to drop, so rotated props are no longer drawn unrotated. Prontera goes from 61 to 165 billboard types;
  `engine/render.c` loads decor textures lazily under a 6 MiB budget (`DECOR_BUDGET`) to stay in memory.
- **Warp portals**: the client's `data\sprite\npc\portal.spr` is converted (`--scale 0.5 --actions 0`, a
  0.5 MiB atlas) and drawn on every warp cell, with the old glow kept as the fallback.
- **Menu chrome**: `tools/ro_ui.py` converts `data\texture\유저인터페이스` BMPs to RGBA PNGs; the menu and shop
  tabs use the client's `tab_*` slices with `menu_icon` icons, and the footer button uses `btn_out_*`.
- **Font**: `tools/ro_font.py` subsets Malgun Gothic (the face that replaced the Gulim the client draws text
  with) to 15 KiB; `data.grf` carries no font file at all.

## Earlier development notes

The entries below preserve the measurements and decisions made during development. Their status labels describe that stage of the work. Use the table above for current status. Older references to a Dockerfile or a particular workstation setup are historical; use [BUILD.md](../BUILD.md) for the current build instructions.

## M0 — Toolchain  [DONE]

Goal: GCC 8.3 armv7 hard-float + sysroot; build the SDL2 Miyoo port +
SDL2_image / SDL2_mixer / SDL2_ttf + zlib + an ogg/mp3 decoder. Gate = an ARM
hello-world SDL2 binary whose `file` shows `ELF 32-bit LSB, ARM, EABI5,
hard-float`.

### Environment
- Host: Windows (PowerShell). **Docker is not installed** on the host, so the
  canonical `toolchain/Dockerfile` could not be executed. The identical build
  was instead run under **WSL (Arch)** against the prebuilt Miyoo toolchain at
  `/opt/miyoomini-toolchain/`.
- Compiler: `arm-linux-gnueabihf-gcc (GNU Toolchain for the A-profile
  Architecture 8.3-2019.03 (arm-rel-8.36)) 8.3.0`.
- Sysroot: `/opt/miyoomini-toolchain/usr/arm-linux-gnueabihf/sysroot`
  (device codec shared libs present: libz, libpng16, libjpeg, libtiff, libogg,
  libvorbis, libfreetype, libharfbuzz, libmp3lame).

### What was built (static, in /tmp/sdlc/install/lib)
| lib | bytes | notes |
|-----|-------|-------|
| libSDL2.a | 7,337,482 | mini video + audio drivers, static |
| libSDL2_image.a | 159,054 | PNG via vendored stb_image (no libpng) |
| libSDL2_mixer.a | 254,658 | MP3 via dr_mp3 + OGG via vendored stb_vorbis |
| libSDL2_ttf.a | 61,040 | Freetype (shared, from sysroot) |
| libjson-c.a | 97,846 | static, required by SDL2 |

- zlib: use the device shared `libz.so.1.3.2` (no build needed).
- OGG/MP3: self-contained in libSDL2_mixer.a (stb_vorbis + dr_mp3) — no
  separate libogg/libvorbis runtime dependency.

### SDL2 family sources
- SDL2 (Miyoo mini port): https://github.com/steward-fu/sdl2 @ 0631abc8
- SDL2_image 2.8.1, SDL2_mixer 2.6.3, SDL2_ttf 2.20.2: libsdl-org releases
  (tarballs in `steward/sdl2/dependency/`).

### Gate evidence
`/tmp/hello` (SDL2 only):
```
$ file /tmp/hello
/tmp/hello: ELF 32-bit LSB executable, ARM, EABI5 version 1 (SYSV),
  dynamically linked, interpreter /lib/ld-linux-armhf.so.3
```
`/tmp/fulltest` (full SDL2 family: SDL2 + image + mixer + ttf):
```
$ file /tmp/fulltest
/tmp/fulltest: ELF 32-bit LSB executable, ARM, EABI5 version 1 (SYSV),
  dynamically linked, interpreter /lib/ld-linux-armhf.so.3
```
NEEDED (fulltest) = device-provided shared libs only:
libmi_gfx.so, libmi_sys.so, libmi_common.so, libmi_ao.so, libshmvar.so,
libEGL.so, libGLESv2.so, libfreetype.so.6, libm.so.6, libpthread.so.0,
libdl.so.2, librt.so.1, libc.so.6, ld-linux-armhf.so.3.
No undefined SDL_/IMG_/Mix_/TTF_ symbols (all statically linked).

**M0 gate: PASS.**

### Commits
- `f6b01c0` M0: cross toolchain + static SDL2 family, gate ELF passes
- `fa9a714` Add GPLv3 LICENSE

### Notes / open items
- The mini video driver (`SDL_video_mini.c`) hard-wires GL context setup, so a
  pure 2D app still links `libEGL.so` + `libGLESv2.so` at link time. On device
  the OS provides small hardware-backed EGL/GLES; the prebuilt swiftshader
  copies (21.7 MB) are only for PC link-time. Deferred to M3: whether to patch
  `SDL_video_mini.c` to make GL optional.
- harfbuzz (better Korean text shaping) was left OFF for SDL2_ttf to minimize
  deps; can be enabled later if M5 text needs it.

## 2026-11-12 — stability fixes + playtest build  [DONE, device run pending]

Fixed (each pinned by `engine/test_regress.c`, 41 checks, ASan/UBSan/LSan clean,
also passing as ARM code under `qemu-arm -cpu cortex-a7`):
- `ro_load` freed an uninitialised pointer on the caller's world (crash at start
  when the world held stack garbage); now builds into a scratch world and only
  commits on success. Failed loads leak nothing.
- Map parsers leaked tiles on every failure path; ASCII rows capped near 255 chars.
- Inventory stored stacks by incrementing the item id (two red potions became a
  yellow one); now per-slot type + count, stack cap 999.
- Save stored gold/hp/sp as u16 (70000 zeny -> 4464) in host byte order; save v2
  is little-endian with u32 values, fully range-checked, rejected on any
  truncation, corruption or trailing data, and written atomically (tmp + rename).
- `.rspr`/`.rgnd` loaders read past the buffer on bad lengths; parsing moved to
  GL-free `engine/assets.c` with full bounds checks (frames must lie inside the
  atlas), fuzzed in the regression test.
- Shader compile/link errors, missing font, and render-init failure are handled.
- Monsters zig-zagged diagonally while chasing; facing now uses a 22-degree threshold.

Playtest: without converted assets the engine uses the procedural placeholder
atlas and `assets/maps/playtest.txt` (96x72, 30 monsters, from
`tools/gen_playtest_map.py`). It logs fps, worst frame, VmRSS/VmHWM and
MemAvailable every 10 s and shows fps + RSS on screen.

Evidence on the build host (not the device): ARM ELF `build/ro_miyoo` armv7-a
hard-float VFPv4/NEON, max GLIBC_2.28; runs headless under qemu with the vendor
`libmi_*` and SwiftShader libs. Host build: 40 s run with stable VmRSS.

## M1 — Device measurements  [RUN 2026-11-12: GL path fails the gate]

Device run 2026-11-12 (PR #1 build, via ssh; `playtest-results/2026-11-12/`):
game 9.5 fps avg (worst frame 117-250 ms), peak VmHWM 58 MB, MemAvailable
about 23 MB while running; ROBench GL sprites 3.16 fps, GL map test failed to
create a second GL context. Conclusion: SwiftShader GLES2 is not viable.

M1b (branch `perf/soft-render-bench`): `robench` measures the software 2D path
(`engine/soft_gfx.c` -> SDL renderer "Miyoo Mini" -> MI_GFX blitter), with the
GL tests kept as a baseline in `robench_gl`. Host only so far: scene draw
0.87 ms/frame at -O2 on a 2.9 GHz Xeon; ARM unit tests pass under qemu. Device
numbers pending. Gate for switching the engine: `soft_scene` >= 30 fps.

Device result, PR #3 build (`playtest-results/2026-11-12-soft2d/`): `soft_sprites` 59.7 fps,
`soft_scene` **46.5 fps** (draw 13.1 ms + present 8.4 ms, worst 33.7 ms), RSS 4 MB; GL baseline 3.1 fps.
Gate **PASS** (MemAvailable after the run 64.6 MB, just under the 64 MB line).

## M1c — engine on the software renderer  [host-verified, device run pending]

Branch `feat/soft-render`: `render.c` rewritten on `soft_gfx` (ground cells = `sg_quad_tex` with the
per-cell tint, sprites = `sg_blit_key`, placeholder art = `sg_quad_key`, shadows = `sg_ellipse_blend`,
HUD bars = `sg_blend`, text = `sg_mask` of an SDL_ttf coverage map); `main.c` presents via
SDL_UpdateTexture + SDL_RenderCopy on the "Miyoo Mini" driver. GL, shaders and `glReadPixels` are gone.
Evidence (host, 2026-11-12): `./build.sh test` passes (125 checks incl. the new key/mask primitives),
ASan+UBSan run of the game with `--shot` and a 3 s windowless-driver run is clean, placeholder frame
inspected by eye. **Not done:** ARM build + device fps with the real engine (no ARM SDL toolchain on
the laptop), and the real-sprite / real-ground path has never run (no `data.grf`).


The M1 benchmark was fully built and packaged as the Onion app `E:\App\ROBench`
(`bench/robench`, 5,267,308 B ARM ELF; `file` + `readelf -A` confirm ARMv7
hard-float, NEEDED = device-provided libs only). Per user direction (2026-11-11)
the on-device run is **deferred**: the user chose to keep building rather than
pause for the measurement. The app remains installed and ready; `results.txt`
will be read and the gate (sprites >=30 fps AND free RAM >=64 MB) evaluated when
the user runs it.

- SSH to the device is blocked: dropbear (192.168.178.203) rejected both offered
  keys; it reads `/root/.ssh/authorized_keys` (internal), not the SD-card
  `E:\.ssh\authorized_keys`. The Onion app path is used instead.

## M1d — draw-cost profile  [built, device run pending]

PR #8 on the device: 59 fps with little action, 34 fps per 10 s while
fighting, worst frame 34-35 ms (two 60 Hz refreshes). That pattern suggests
frames that are just over 16.7 ms busy and then wait for the next refresh.
The perf log now prints a `prof` line every 10 s (tick, draw sections, copy,
present, frames over 16.7 ms) so the device run can show which part crosses
it. Host (Xvfb, ASan, placeholder map): draw 2.0 ms of which ground 1.3 ms;
not a device number.

## M2 — PC asset pipeline  [content slice done: prontera + prt_fild08]

`tools/ro_assets.sh <data.grf> <extract-grf.mjs> <rathena dir> [maps]` builds everything into `data/conv/` in one
run: per map the walk grid, ground mesh, decor billboards and `.rinfo` (spawns, warps, BGM name); the monster and
item databases (`tools/ro_db.py`, from rAthena at the pinned commit); and the sprites of every monster the spawns
name, plus the novice. Run against the 2026-11-12 data.grf (0x300, 3.85 GB): prontera 312x392 (51 decor types incl.
buildings, 1264 placements, BGM 08), prt_fild08 400x400 (14 types, 511 placements, BGM 12, 140 monsters), 4 monsters
(Poring, Pupa, Lunatic, Drops), 30 items, 17 MB in total. The 20-mob / first-job part of the original gate is not
done: the slice converts only what these two maps use.

## M3 — Engine core  [STARTED]

Fixed 25 ms tick, map streaming, camera follow, A* on the walk grid, .act-style
animation, and the full input map. Built in C, rendered with GLES2 (the only
on-device presentation path). Core logic is unit-tested on the PC host; the full
engine is cross-compiled to ARM. The device gate (walk prontera >=30 fps, RSS
under budget) is deferred together with M1's on-device measurement.

## Decor billboards (tools/ro_decor.py)  [wired, host-verified]

The converter drops the `.rsm` models, so converted maps had no trees and showed their baked shadows as dark
blocks. `tools/ro_decor.py` renders each model once to an RGBA billboard (`decor/<map>/<i>.png`) and writes `.rdec`
placements; prt_fild08: 14 types, 511 instances. The renderer loads them (`ro_rdec_parse`, bounds- and fuzz-tested),
culls to the screen and Y-sorts them with monsters, items and the player. Decor in front of the player that covers
it is drawn on a checkerboard (`sg_blit_key_dither`) so the player stays visible. Castle walls and Izlude buildings
are still skipped: a south-facing billboard reads wrong for them.

## UI: menu and shops  [host-verified]

`engine/ui.c` (no SDL, driven by per-frame key edges): START/MENU opens a menu that pauses the world, with an
Items tab (A uses a healing item) and a Status tab (A spends status points). B next to a shop NPC opens its shop
(Buy at the item's `Buy` price, Sell at half). Status points follow rAthena pre-renewal (`statpoint.yml`, cost
`1 + (value + 9) / 10`); level-ups no longer raise stats on their own. Shops come from `npc/merchants/shops.txt`:
8 in prontera, 6 in prt_in (incl. the Tool Dealer). Icons are the client's own (`extract-grf.mjs --icons`, ids
resolved through the GRF's `iteminfo.lub`): 103 of the 104 items. `./build.sh ui` drives all of it with Miyoo key
events: 28 checks.

## M4 — Combat / stats  [pending]
## M5 — Content slice  [pending]
## M6 — Polish  [pending]

## 20 november — QA-035 voorbereiding fysieke playtest

Expliciet opgedragen hostvoorbereiding, afzonderlijk van apparaatacceptatie.
Zie kaart QA-035 en docs/PLAYTEST-AI.md. Native fixtures/routes en bewijsworkflow
worden gecontroleerd; nog geen actuele ARM-package op deze WSL en geen fysieke
waarnemingen. PKG-034 en de bestaande device-/fysieke kaarten blijven hun eigen
afhankelijkheden houden. Geen stage gate gesloten door deze voorbereiding.

QA-035-geaccepteerd en gemerged via PR #100: 35 brede + 11 gerichte hostuitvoeringen PASS, waaronder
36 nieuwe bewijstests normaal/-O en vijf native fixture-roundtrips per compiler.
Bewijs: [QA-035](../playtest-results/2026-11-20-qa035/RESULTS.md). Nieuwe fysieke
uitvoerhandleiding: [PLAYTEST-AI.md](PLAYTEST-AI.md). Kitvoorbereiding is hostwerk;
PKG-034 en apparaat-/fysieke kaarten blijven open. Bronclaim is na de bevestigde merge vrijgegeven. Volgende eigenaar reserveert
PKG-034 op de bestaande SDK-host; fysiek werk blijft afzonderlijk.

QA-035 staat Done als **hostvoorbereiding**: 26 Done, 8 Blocked, 1 Backlog
op deze bordstand. De fysieke en SDK-afhankelijkheden blijven zichtbaar; geen
nieuwe milestone gesloten. Start andere AI: SAMENWERKING -> PLAYTEST-AI ->
PKG-034/actuele reservering, dan aparte device- en Yoshi-sessies.

## PKG-034 lokale WSL-opbouw — nieuwe eigenaaropdracht

De eerdere ontbrekende effectieve SDK wordt nu op expliciet verzoek geïnstalleerd.
Vijf nieuwe Ubuntu-bouwpakketten plus drie QEMU-user/basisafhankelijkheden, officiële GCC8.2.1 en gepinde SDL-inputs.
Werkende ARM-compilerproef, beide M0-SDL-linkgates en initiële gamebuild met -Werror.
Finale package/hosttests/evidence geaccepteerd via #102; geen device- of fysieke claim.
Zie BUILD.md, de PKG-034-kaart en de actuele gereserveerde bestandslijst in #92.

PKG-034 geaccepteerd via #102: volledige lokale SDK en actuele ARM-package bewezen;
23 finale groepen PASS incl. 522 ARM-ISA-checks. Zie eigen PKG-034-dossier.
Werkelijke merge bevestigd; kaart Done voor hostbouw, geen device-/fysieke acceptatie. De
SDK is nu hier aanwezig; oude afwezigheidsmetingen zijn uitsluitend historisch.

PKG-034 is na de werkelijke #102-merge Done. Lokale SDK+echte ARM-package werken;
27 Done, 7 Blocked, 1 Backlog. Geen actieve bronclaim; volgende eigenaar is de
afzonderlijk gereserveerde device-/Yoshi-uitvoerder. SDK niet opnieuw opbouwen
als verify slaagt. Host/QEMU bewijzen geen fysieke graphics/audio/prestaties.

## Actief groot VIS-033-pakket

Expliciete eigenaaropdracht: [VIS-033-WERKPAKKET.md](archive/VIS-033-WERKPAKKET.md),
negen delen A–I, eigenaar/integrator codex-vis033-20261120. Eén branch/kaart,
geen gelijktijdige edits met de apparaat-AI. Broninventaris14/274/geen ontbrekende
verwijzingen en eerste 24 defaultspawncaptures uitgevoerd. Gerichte landmarks,
representatiekeuze en implementatie blijven open; geen fictieve renderer-PASS.
Bestaande SDK en Yoshi's oude kandidaat behouden; nieuwe code/assets/pakket
krijgen later een eigen identiteit en bewijs. Actuele claim staat in #92.
