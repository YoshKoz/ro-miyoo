# Device content check: the QA-017 install draws no decor (`2d5c3e14`)

Task: use the handheld (up on the LAN, 2026-11-14) to produce the content evidence the open cards ask for, without
touching the owner's install or save. The shot harness renders one frame to a PPM file with no SDL window, so no
MainUI pause, no audio device and no save write are involved: `--shot <file> --shot-ticks <n> [--yaw <step>]`.

| | |
|---|---|
| Executor | local session appointed by YoshKoz in this session (`pi` on the LAN host) |
| Binary | `2d5c3e140328cff0eb86677e75936461c740fe7f77dea2c594f5f3615c1f11e7` (`App/ROMiyoo-qa017`, stamped `1cdb634-dirty`) |
| Assets compared | QA-017 pair (`App/ROMiyoo-qa017/assets`, converted 2026-11-14 11:46) and the owner's install (`App/ROMiyoo/assets`, converted 2026-11-13 16:02) |
| Position control | crafted v3 saves (`211` bytes, same size as `tools/device/fixtures/fx-*.dat`) placing the player on chosen walkable cells |
| Method | same binary, same save, same map, same tick count; only `--assets` differs |
| Raw logs | [ab-a.log](ab-a.log) (QA-017 assets) · [ab-b.log](ab-b.log) (owner's assets) |
| Media | [media/ab-a-full.png](media/ab-a-full.png) · [media/ab-b-full.png](media/ab-b-full.png) · left edge crops: [a](media/ab-a-left-edge.png) / [b](media/ab-b-left-edge.png) |

## 1. Finding: the QA-017 asset set is not readable by the QA-017 binary

`prt_fild08`, player at cell (26,324), 90 ticks, identical save and binary:

| Assets | Log line | Trees on screen |
|---|---|---|
| QA-017 (`App/ROMiyoo-qa017/assets`) | *(no `decor:` line at all)* | **none** — [ab-a](media/ab-a-full.png) |
| Owner's install (`App/ROMiyoo/assets`) | `decor: 19 types, 565 placements` | **several** — [ab-b](media/ab-b-full.png) |

The same held for `prontera` at (130,218) — a 560x529 billboard 6 cells away should fill the upper half of the
frame — and for `prt_in`. The engine draws the ground and the warps correctly, so this is decor only.

## 2. Cause: the `.rdec` record size changed, and the pair is mixed

`ro_rdec_parse` requires `len == 8 + 14*types + 12*instances`. The two asset sets disagree with each other:

| Asset set | map | types | instances | file size | `8+14t+12i` | delta |
|---|---|---|---|---|---|---|
| QA-017 | prontera | 161 | 1302 | 17886 | 17886 | 0 |
| QA-017 | prt_in | 140 | 507 | 8052 | 8052 | 0 |
| QA-017 | prt_fild08 | 23 | 565 | 7110 | 7110 | 0 |
| owner | prontera | 61 | 1302 | 16120 | 16486 | −366 = −6 x 61 |
| owner | prt_in | 68 | 507 | 6636 | 7044 | −408 = −6 x 68 |
| owner | prt_fild08 | 19 | 565 | 6940 | 7054 | −114 = −6 x 19 |

The owner's files carry **8 bytes per type** (no flags/footprint), the QA-017 files **14 bytes per type**. The
binary in `App/ROMiyoo-qa017` reads the 8-byte layout and rejects every QA-017 `.rdec`, so all three maps lose
every billboard and no error is printed. HEAD's `engine/assets.h` accepts both counts (`RO_MAX_DECOR_TYPES 256`)
and HEAD's parser reads the 14-byte layout, so a current build is not affected — this is a **mixed pair**, not a
renderer regression. `test_content.c` A01 would have caught it on the host, but the device gate only checks
startup, so the install looked finished while every tree, stall and building was missing.

Fix proposed in this branch: `load_map_assets` now prints `decor: none for <map> (...)` when the `.rdec` is
rejected, so a device `log.txt` can tell "no decor" from "decor that failed to load".

## 3. What else the frames show

| Check | Result |
|---|---|
| 8 camera steps, 3 maps (24 frames) | **24/24 distinct** frames; the player sprite turns with the view (yaw 180 shows its back). `shot-<map>-<yaw>.ppm` were compared by SHA-256. |
| NPCs and shops | Drawn, with the `B: talk to <name>` prompt inside range (Gift Merchant, three Weapon Dealers, Tool Dealer). See [docs/media](../../../docs/media/). |
| Warp portal sprite | Drawn at the warp cell on `prt_fild08` (170,24). |
| `prt_in` interior | Confirms the open TODO: black wedges where wall geometry should be, at every camera step. |
| Memory | `init done: VmRSS=14152 kB`, peak `VmHWM=18968 kB`; a 90-tick shot run takes ~2.9 s wall. |
| Save loading | Crafted v3 saves load (`loaded save .../save-*.dat`) and place the player where asked. |

## 4. Not run, and why

- **Shops S01–S07, the camera-timing loop, hand-play (DEV-004..006)**: the loop harness (`run_camera.sh`,
  `shoprun.sh`) needs a package whose binary hash matches the install, and building one needs the pinned Miyoo
  toolchain, which is not on this host (the tarball lives on the owner's Windows machine, per
  [docs/sources.md](../../../docs/sources.md)). Everything above uses the installed binary as-is.
- **A matching QA-017 re-install**: recommended before the content cards are measured. Either re-convert the assets
  with the converter that matches that binary, or install a package built from the current tree.

## 5. Reproduction

```sh
# the position fixtures are generated on the host (48 px cells, v3 save layout in engine/core.c)
ssh miyoo 'cat > /tmp/save-field2.dat' < save-field2.dat
ssh miyoo 'cd /mnt/SDCARD/App/ROMiyoo-qa017 && LD_LIBRARY_PATH=$PWD/lib:/config/lib:/customer/lib \
  ./ro_miyoo --assets assets --map assets/maps/prt_fild08.rmap \
             --save-path /tmp/save-field2.dat --shot /tmp/ab-a.ppm --shot-ticks 90 --no-perf'
```
