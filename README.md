<h1 align="center">RO Miyoo</h1>

<p align="center"><strong>Offline Ragnarok Online for the Miyoo Mini Plus</strong><br>Pre-renewal · Single player, co-op in progress · Onion OS</p>

**Software and tooling only. Users independently provide their own legally obtained game assets.**
Copyrighted game data is never included in this repository or public releases.
This remains a private development environment; a public release is not
currently planned. See [AGENTS.md](AGENTS.md) and the
[local asset workflow](docs/asset-workflow.md).

An offline port of pre-renewal **Ragnarok Online** for the Miyoo Mini Plus running Onion. It is a C99 engine with a
software renderer (640×480 RGB565, no game server, no OpenGL). The goal is the whole pre-renewal game across all 39
job classes; the last measured snapshot (2026-12-04) listed 25 of 526 playable maps. This is an alpha; see the [canonical roadmap](ROADMAP.md) for what has actually been integrated versus what remains to be verified.

[Build and test](#start-a-private-development-build) · [Build from source](BUILD.md) · [Roadmap](ROADMAP.md) · [Changelog](CHANGELOG.md)

## Progress

**Single project status entry point:** [ROADMAP.md](ROADMAP.md#one-canonical-status-and-task-registry). Active GitHub issues define remaining acceptance work; closed PRs and archived handoffs are evidence, not independent task queues. Coverage graphics show the dated measurements they were generated from.

<p align="center"><img src="docs/media/progress.svg" width="800" alt="Progress card: content coverage, engine mechanics, roadmap steps and delivery gates"></p>

<p align="center"><sub>Every gate, map and pull request: <a href="docs/media/progress-detail.svg">detailed progress card</a>. Who built what: <a href="ROADMAP.md#who-did-what">roadmap</a>.</sub></p>

## What it looks like

Captured in the PC build with the client-style HUD. Click a thumbnail to open the original 640×480 frame.

| Prontera | Prontera market |
|:---:|:---:|
| <a href="docs/media/prontera-host.png"><img src="docs/media/prontera-host.png" width="210" alt="Prontera square gameplay screenshot"></a> | <a href="docs/media/prontera-shop-stall.png"><img src="docs/media/prontera-shop-stall.png" width="210" alt="Prontera market stall gameplay screenshot"></a> |
| **Prontera Field 08** | **Izlude** |
| <a href="docs/media/prt_fild08-host.png"><img src="docs/media/prt_fild08-host.png" width="210" alt="Prontera Field 08 gameplay screenshot"></a> | <a href="docs/media/izlude-host.png"><img src="docs/media/izlude-host.png" width="210" alt="Izlude gameplay screenshot"></a> |
| **Prontera Castle** | **Shop window** |
| <a href="docs/media/prt_castle-host.png"><img src="docs/media/prt_castle-host.png" width="210" alt="Prontera Castle interior screenshot"></a> | <a href="docs/media/shop-buy-host.png"><img src="docs/media/shop-buy-host.png" width="210" alt="Shop buy window over Prontera"></a> |

## Start a private development build

Build and test from a clean checkout:

```sh
bash build.sh test
```

Users independently provide their own legally obtained client assets.
Original and derived game data stay local and outside Git; the asset lock stores
provenance metadata and hashes only. Start with
[the environment guide](docs/development-environment.md) and
[asset lock](config/assets.lock.json). The current lock is **BLOCKED** because
the local converted-map copies differ; do not convert, replace or stage them
until the conflict is resolved. See [BUILD.md](BUILD.md) for the guarded
workflow and [asset recovery](docs/asset-recovery.md) for non-destructive
handling.

## Saves and updates

Slot files are `save.dat`, `save.dat.s1` and `save.dat.s2` in the app folder (`App/ROMiyoo/`). Back up all three before
updating or removing the app. Saves use format v10. The game loads v2 to v11; earlier game versions cannot read a v10 or v11
save. The release ZIP contains no saves.

## Physical Miyoo controls

| Button | Action |
|---|---|
| D-pad | Move |
| A | Attack (hold to repeat) |
| B | Talk to a shopkeeper / use a potion |
| X | Bash (8 SP at Lv 1–5, 15 SP at Lv 6–10) |
| L / R | Rotate the camera by 45° |
| START / tap MENU | Open or close the menu and pause |
| Hold MENU for 1 second | Save and return to Onion |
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
  (39 of 39 job classes defined); 64 of 369 active class skills are implemented and functionally tested. A Culvert Guard quest in Prontera runs
  start, hunt and turn-in.
- **Validation & tooling:** host/ASan/UI/shop regression tests (`build.sh test`), unified local validation harness
  (`tools/dev_validate.py`, [docs/development-harness.md](docs/development-harness.md)), the map asset gate
  (`tools/asset_gate.py`, which separates installed, partial and missing maps), and W2/W3/W4 content & roadmap audit
  tooling (`tools/roadmap_map_matrix.py`, `tools/w234_30min_content_audit.py`).
- **Not done:** player UI and artwork for most classes (#137), verified coverage for the world's maps, monsters, NPC scripts and quests
  (#160–#167), and the co-op entry point, partner rendering and a two-device run (#153). Trading, guilds, PvP,
  Renewal and third/fourth jobs are out of scope.

## Two-player co-op

Local co-op shares one simulation instead of streaming a world: both devices run the whole game and exchange only
each player's input plus a checksum every 25 ms tick, so a lost datagram costs at most one tick and a diverging
world ends the session instead of drifting silently. The transport is built and tested on one machine
(`engine/net.c`, `engine/test_net.c`, [docs/co-op.md](docs/co-op.md)).

Open START, tab to **Co-op**, and host on UDP 7777 or join a host address; `--host [port]` and
`--join ip[:port]` do the same from the command line. The partner is drawn with a `P2` label. A session between two
Miyoo units over WiFi is **NOT RUN**. Only two devices running the same build and the same converted map set are
supported, and a join starts a fresh world at the host's map spawn (characters carry over, world state does not).

## Scope and known limits

- No complete physical playtest of current `main` is claimed. Host tests do not prove device performance, visuals, sound quality
  or how the controls feel.
- Past device runs reached roughly 57–60 fps in the field with about 19 MiB peak memory; recheck before relying on that.
- A full `/config` storage once stopped the app from presenting a first frame; keep free space and RAM in mind.

## Source and rights

Engine code is **GNU GPL v3.0** because game rules and formulas derive in part from rAthena; see [LICENSE](LICENSE) and
[docs/sources.md](docs/sources.md). The repository distributes software and tooling only; users independently provide their own
legally obtained client assets. Copyrighted game data is not included in the repository or public releases, and the code licence
does not grant rights to game artwork, maps, audio or fonts. The gameplay captures in `docs/media/` are documentation
illustrations only and are not included in the game release ZIP.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for building, checks, playtesting and submitting fixes. Open work is
tracked in [ROADMAP.md](ROADMAP.md); a GitHub issue is opened only when a step becomes the next thing to build.
