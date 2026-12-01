<h1 align="center">RO Miyoo</h1>

<p align="center"><strong>Offline Ragnarok Online for the Miyoo Mini Plus</strong><br>Pre-renewal · Single player · Onion OS</p>

**Private development environment. A public release is not currently planned.**
Keep the GitHub repository private; any public distribution requires a separate
explicit owner decision. See [AGENTS.md](AGENTS.md) and the
[asset workflow](docs/asset-workflow.md).

<p align="center"><a href="docs/media/hero.png"><img src="docs/media/hero.png" width="800" alt="The Items and Shop windows over Prontera, captured in the PC build"></a></p>

An offline port of pre-renewal **Ragnarok Online** for the Miyoo Mini Plus running Onion. It is a C99 engine with a
software renderer (640×480 RGB565, no server, no network, no OpenGL). The goal is the whole single-player pre-renewal
game, with all 39 job classes included. Its catalogue lists 526 maps, but real-map coverage is **BLOCKED**: three
local candidate sets contain 14, 14 and 25 maps and disagree on overlapping outputs. This is an alpha.

[Install](#install--no-compiling-required) · [Build from source](BUILD.md) · [Roadmap](ROADMAP.md) · [Changelog](CHANGELOG.md)

## Progress

<p align="center"><img src="docs/media/progress.svg" width="800" alt="Progress card: roadmap steps, world maps versus the catalogue, jobs and skills"></p>

## What it looks like

Captured in the PC build with the client-style HUD. Click a thumbnail to open the original 640×480 frame.

| Prontera | Prontera Field 08 |
|:---:|:---:|
| <a href="docs/media/prontera-host.png"><img src="docs/media/prontera-host.png" width="210" alt="Prontera gameplay screenshot"></a> | <a href="docs/media/prt_fild08-host.png"><img src="docs/media/prt_fild08-host.png" width="210" alt="Prontera Field 08 gameplay screenshot"></a> |
| **Izlude** | **Prontera Castle** |
| <a href="docs/media/izlude-host.png"><img src="docs/media/izlude-host.png" width="210" alt="Izlude gameplay screenshot"></a> | <a href="docs/media/prt_castle-host.png"><img src="docs/media/prt_castle-host.png" width="210" alt="Prontera Castle interior screenshot"></a> |
| **Items window** | **Shop window** |
| <a href="docs/media/menu-items-host.png"><img src="docs/media/menu-items-host.png" width="210" alt="Items window over Prontera"></a> | <a href="docs/media/shop-buy-host.png"><img src="docs/media/shop-buy-host.png" width="210" alt="Shop buy window over Prontera"></a> |

## Start a private development build

Build and test from a clean checkout:

```sh
bash build.sh test
```

Real client assets are local inputs and must match the accepted asset set before
map-dependent work. Start with
[the environment guide](docs/development-environment.md) and
[asset lock](config/assets.lock.json). The current lock is **BLOCKED** because
the local converted-map copies differ; do not convert, replace or stage them
until the conflict is resolved. See [BUILD.md](BUILD.md) for the guarded
workflow and [asset recovery](docs/asset-recovery.md) for non-destructive
handling.

## Saves and updates

Slot files are `save.dat`, `save.dat.s1` and `save.dat.s2` in the app folder (`App/ROMiyoo/`). Back up all three before
updating or removing the app. Saves use format v8 and load v2–v7; earlier game versions cannot read a v8 save. The
release ZIP contains no saves.

## Physical Miyoo controls

| Button | Action |
|---|---|
| D-pad | Move |
| A | Attack (hold to repeat) |
| B | Talk to a shopkeeper / use a potion |
| X | Bash (8 SP at Lv 1–5, 15 SP at Lv 6–10) |
| L / R | Rotate the camera by 45° |
| START / MENU | Open or close the menu and pause |
| SELECT | Save and quit |
| Menus: left/right, A, B | Change tab, select, back |

On a PC: arrows/WASD move, Space/J attacks, left Ctrl/K interacts, left Shift/L Bash, Enter/Escape menu, Tab/Backspace
camera, right Ctrl/Q save and quit. Interactive launches open character selection with three slots.

## What works today

- **Content:** 25 maps are documented as a candidate slice (`prontera`, `prt_fild00`..`09`, `prt_in`, `izlude`, `izlude_in`, `prt_church`, `prt_castle`, `prt_monk`,
  `prt_gld`, `prt_maze01`, `gef_fild01`..`02`, `mjolnir_09`..`11`, `moc_fild01`). This is not an accepted or verified
  installed set: local copies currently disagree; see `config/assets.lock.json`. The game also has 57 monster species,
  shopkeepers, portals with warp-ring visuals, NPC script VM (`engine/npcvm.c` + `tools/ro_npc.py`) for the first slice,
  decor, item icons and sound, eight camera angles.
- **Play:** monster AI, drops, potions, pre-renewal Bash (+5% HIT per level), floating damage numbers, buying and selling,
  base/job experience, stat points, Items/Status/Look menus, all seven equipment slots, Kafra storage and job-change prompts
  (21 of 39 classes defined).
- **Validation & tooling:** host/ASan/UI/shop regression tests (`build.sh test`), unified local validation harness
  (`tools/dev_validate.py`, [docs/development-harness.md](docs/development-harness.md)), and W2/W3/W4 content & roadmap audit
  tooling (`tools/roadmap_map_matrix.py`, `tools/w234_30min_content_audit.py`).
- **Not done:** player UI and artwork for most classes (#137), verified coverage for the world's maps, monsters, NPC scripts and quests
  (#160–#167), and two-player WiFi co-op (#153). Trading, guilds, PvP, Renewal and third/fourth jobs are out of scope.

## Scope and known limits

- No complete physical playtest of current `main` is claimed. Host tests do not prove device performance, visuals, sound quality
  or how the controls feel.
- Past device runs reached roughly 57–60 fps in the field with about 19 MiB peak memory; recheck before relying on that.
- A full `/config` storage once stopped the app from presenting a first frame; keep free space and RAM in mind.

## Source and rights

Engine code is **GNU GPL v3.0** because game rules and formulas derive in part from rAthena; see [LICENSE](LICENSE) and
[docs/sources.md](docs/sources.md). Ragnarok artwork, maps, audio and client fonts keep their rights holders' terms; the code
licence does not cover them. Internal asset use is governed by the project owner's permissions; neither this assumption nor
the private workflow grants public distribution rights.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for building, checks, playtesting and submitting fixes. Open work is tracked as GitHub issues.
