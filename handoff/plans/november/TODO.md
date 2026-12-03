# TODO — what is still missing, and what still needs testing

Current entry point (2026-11-16): [README remaining work](https://github.com/YoshKoz/ro-miyoo/blob/b5058555bb6ff748848978e37bcc6a56cd6f0f1b/README.md#remaining-work) and
[Track B](docs/instructions-track-b.md). The counts and device blockers below describe the
2026-11-13 audit, not a new measurement. Later merges added job/skill/equipment core logic,
NPC placement assertions and warp fade; the pipeline/UI and physical checks still need work.

Tooling: `tools/ro_save_dump.py` reads every save version the engine writes (v2..v8) and is
covered by `tools/test_save_dump.py` in `build.sh test` and the `lint` job; the engine/device
helper still uses `ro_load`.

Written 2026-11-13 after auditing `data.grf` (`extract-grf.mjs --list`: 261,382 entries, 3.58 GB).
The audit is reproducible with:

```sh
node extract-grf.mjs --list <data.grf> > grf-list.txt   # one tab-separated path per line
```

Counts below are from that listing; "converted" means present in `data/conv/` / `assets/`.

## 1. Sprites that sit in the wrong place

- [x] **Decor turned by its RSW yaw** (`tools/ro_decor.py`). The instance yaw at RSW offset 228 was never
      read (56 % of Prontera and 63 % of prt_in model instances carry one), and node vertices ignored the
      node's own position. Both fixed; sign settled against the GAT (footprint-on-wall overlap 0.385 -> 0.445
      on Prontera's 45-degree models, 0.33 -> 0.84 in prt_in). Re-render all maps after this change —
      `tools/ro_decor.py` is part of `tools/ro_assets.sh`, so a full run is needed.
- [x] **Rooms had black gaps where walls belong.** prt_in's walls are GND front tiles, which the plan-view ground
      never drew; `tools/ro_decor.py` now renders them as wall billboards (`RO_DEC_WALL`). Evidence shot prt_in
      (126,128) shows the wall. Still open: model families skipped by `--exclude 이즈루드` and the prefix list.
- [x] ~~NPCs are not visible~~ — not a bug: those shots were taken at the map spawn point because the save
      helper wrote the player position as cells instead of world pixels. With a valid save the Tool Dealer
      (prt_in 126,123) and both Weapon Dealers (165,59 / 171,59) draw correctly.
- [x] ~~NPCs invisible~~ and **[x] the anchor bug that hid all of Prontera's decor**: `ro_decor.py` wrote
      `round(-min)` as the foot anchor while the image size is `ceil(max - min)`, so one Prontera type had
      `ay 58` on a 56 px billboard. `ro_rdec_parse` rejects the whole file for that, so Prontera drew 0 of its
      165 types / 1302 placements. Anchors are clamped now; A01 in `test_content.c` asserts it.
- [x] **NPC foot position.** Checked, no offset bug: `draw_frame` already places each frame by the `.act`
      feet origin (`ox, oy`), and NPC, monster and player share the same cell-to-world rule. `test_content.c`
      now asserts for every NPC frame of every converted map that the feet origin lies inside the frame, and
      that each NPC stands on a walkable foot cell (host-verified, device NOT RUN).
- [x] **Decor behind the player is not see-through for NPCs.** A decor billboard that sorts in front of an NPC
      and covers it is now dithered over the pixels that NPC actually drew, the same rule the player already
      had; scaled decor uses `sg_quad_key_dither`, 1:1 decor `sg_blit_key_dither` (WP-01, host-verified, device
      NOT RUN).
- [ ] **Big building billboards still read wrong from the east/west camera.** `--exclude 이즈루드` and the
      prefix list drop whole model families (castle walls, Izlude); a south-facing billboard is only correct
      for the default camera. Fix needs one billboard per camera direction (4x the types and disk: Prontera
      ~1,000 types, ~115 MB) and the renderer picking the variant by `cam.yaw`.

## 2. Assets still missing from data.grf

| Category | In `data.grf` | Converted | Notes |
| --- | --- | --- | --- |
| Maps | ~1,100 `.rsw`+`.gat`+`.gnd` | 14 (Prontera, its 8 fields, `prt_in`, Izlude + `izlude_in`, `prt_church`, `prt_castle`) | Warps out of this slice (22) are pruned by `tools/ro_db.py`. |
| Monster sprites | 3,820 `.spr`/`.act` | 20 | Every monster the 14 maps spawn; idle/walk/attack groups only. |
| NPC sprites | 2,828 | 12 | Only the shop NPCs of the two city maps. |
| Player body | 536 male + 543 female | 1 (`초보자_남`) | No other job, no female. |
| Player head | 90 male + 90 female | 1 (`1_남`) | |
| Headgear | `data\sprite\악세사리` 7,996 | 0 | Not extracted at all. |
| Dye palettes | 3,385 body + 797 hair | up to 7 body + 7 hair | `tools/ro_assets.sh` stages `_p<n>` variants for the Look tab; only the novice body/head are wired. |
| Item ground sprites | `data\sprite\아이템` 20,964 | 0 | Ground items use the 24x24 icon atlas instead. |
| Effects | `data\texture\effect` 32,760 + `data\sprite\이팩트` 465 | 0 | Includes the portal, magic circles, hit sparks. |
| UI textures | `data\texture\유저인터페이스` 28,666 | 0 | Window frames, buttons, tabs, slots (`basic_interface` alone has 604 BMPs). |
| Sound effects | `data\wav\effect` 915 | 13 | Only the combat/heal/levelup/portal set. |
| Music | not in the GRF | 4 tracks | Copied from the client's `BGM/` directory. |
| Fonts | **none** | Liberation Sans | The client renders text through Windows GDI (Gulim); the GRF has only bitmap digit sheets. |

Concrete next steps, in the order that unblocks the most content:

- [x] **Neighbouring maps** so the city exits work: `tools/ro_assets.sh` defaults to 14 maps (`prontera`,
      `prt_fild01`..`08`, `prt_in`, `izlude`, `izlude_in`, `prt_church`, `prt_castle`) (TASK-04).
- [x] **All monsters the current maps spawn**, not a fixed list of four: `tools/ro_db.py` writes
      `db/sprites.txt` from the maps' rAthena spawns and `tools/ro_assets.sh` converts exactly that list. For the
      three converted maps that is all of them: prt_fild08 spawns Lunatic, Pupa, Poring and Drops at the pinned
      `1ca3e77009` (`npc/pre-re/mobs/fields/prontera.txt`); prontera and prt_in spawn none. More monsters come
      with more converted maps.
- [ ] **Item ground sprites** (`data\sprite\아이템`) so drops look like RO drops instead of icons.
- [x] ~~Dye palettes for the player sprite~~ — staged as `_p<n>` by `tools/ro_assets.sh`, selected in the Look tab
      (save v4). Only the Novice male body and head 1 are covered: a job or head change still needs its own sheet.
- [ ] **Headgear** for the player sprite (`.spr` layer above the body, `data\sprite\악세사리`).
- [ ] **Female and non-novice bodies** for character variety.
- [x] **The combat SFX we play**: every `RO_SFX_*` event the engine raises (swing, hit, Bash, monster
      attack/damage/die, heal, level up, warp) has its client wav converted. Skills other than Bash raise no sound
      event yet; adding one is engine work, the wav is then one more `--match` entry.

## 3. Warp effects

Today a warp is the client's own portal sprite (`sprites/npc_portal`, `data\sprite\npc\portal.spr`), drawn
under the entities and animated at its own 100 ms delay, with the old blended-ellipse glow kept as the
fallback when the sprite is missing, plus `ef_portal.wav` on entry.

- [x] Extract `portal.spr`/`.act` in `tools/ro_assets.sh` and convert it (`--scale 0.5 --actions 0`: only the
      first of its 8 near-identical swirls, at 83x105 px, a 0.5 MiB RGB565 atlas instead of 4 MiB).
- [x] Draw it at every warp cell in `engine/render.c`.
- [x] ~~Fade-out/fade-in on entry~~: the renderer cuts to black on a map change and fades the new map in over
      `FADE_MS` (280 ms, `engine/render.c`), which is what the client does; a fade-out would delay the warp itself.
- [x] `prt_in` has 27 warps in a small map; check the portal count on device does not cost frames
      (TASK-01: capped at 8 nearest on-screen portals via `MAX_VIS_WARPS`).
- [x] Portals were drawn with the ground, so a billboard standing behind a warp painted over it: 6 of
      Prontera's 16 door warps (e.g. 120,124 under its house front), prt_fild08's and one in prt_in. They are now
      depth-sorted with the entities (kind 5), so the facade is behind the portal and the player still covers it.

## 4. Menu UI from data.grf, and the RO font

The client's chrome is now in the menu and the shop windows: `tools/ro_ui.py` converts the palettised BMPs
(magenta key -> alpha) to `data/conv/ui`, `build.sh assets` stages them as `assets/ui`, and `engine/render.c`
loads them lazily (`ro_draw_ui3` three-slice row, `ro_draw_ui_icon`).

- [x] **Tabs** use `tab_l/m/r` (idle) and `tab_a_l/m/r` (current) with the menu icons `menu_icon/bt_item`,
      `bt_status`, `bt_shop`.
- [x] **Buttons**: `btn_out_left/mid/right` (blank in the client) with our own label, used for the footer
      Close button.
- [x] **Font**: `tools/ro_font.py` subsets Malgun Gothic (the Windows face that replaced Gulim, which the
      client draws with through the GDI) from `data/raw/fonts/malgun.ttf` to `assets/fonts/ro_font.ttf`
      (13,143 KiB -> 15 KiB, ASCII + Latin-1). `build.sh` falls back to Liberation Sans without that source.
- [x] **Window frame**: drawn in the client's own palette, sampled from `login_interface/win_select.bmp`
      (`#C2C2C2` border, glossy `#CAD4E9 -> #9EB6E4 -> #C5DEF3` title bar, black rule under it). That file is a
      whole character-select screen with its title baked in, so it cannot be nine-sliced as a frame; the
      colours are what carries the look. A true nine-slice needs art this client does not ship.
- [ ] **Item slots**: this client has no 24x24 slot frame — the only slot art is `quickslot.bmp`, the
      shortcut bar, and `comparison_empty_card_slot.bmp`, a card diamond. Rows keep the icon on the row.
- [x] **Scroll affordance**: a track and proportional handle in the client's colours is drawn when a list is
      longer than `RO_UI_ROWS`. The client's `scrollbar.bmp` is a 47x6 horizontal bar, so it is not usable for a
      vertical list.
- [x] **Text**: 12 px (the client's size) with a one-pixel outline in four directions (`text_line`).

## 5. Testing that is still owed

- [ ] Device run of the current build — **still blocked 2026-11-19 (ping and `ssh miyoo` time out); first
      blocked 2026-11-13 19:5x: the Miyoo is not on the network**
      (`ssh miyoo` -> no route to host, 192.168.178.41 absent from the ARP table; `nmap -sn` sweep finds
      nothing). Binary ready: sha256 `de33b2039e4ad17dffc217b745fd2556cf2eb7d71ca1f9f202f78d9575ccffe3`.
      This run matters more than the last one: Prontera now actually draws its 165 decor types, which the
      parser used to reject.
- [ ] Re-check yaw fps and VmRSS after the decor change on device: Prontera now has 165 billboard types and a
      6 MiB lazy texture budget (`DECOR_BUDGET`). Watch the "decor: N types" line and the RSS in the perf log.
- [ ] Re-run `tools/devtest.sh all` after the decor re-render; the S0x scenarios only cover the shop route.
- [ ] Physical checklist M03 (travel), M04 (combat feel), M06 (packaging) are still open; M01/M02/M05 are
      partial. See `docs/integration-playtest.md`.
- [x] No automated check covered decor placement or NPC visibility. NPCs: `placement()` in
      `engine/test_content.c` (sprite frames, feet origin, walkable foot cell). Decor: `tools/test_decor.py` (run by
      `build.sh test`) pins the oblique projection (a footprint keeps its depth, height goes straight up), the
      column-major RSM offset matrix, the instance yaw direction and the GND wall rule.
