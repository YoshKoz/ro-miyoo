# How the engine works

RO Miyoo is one C99 program. Game rules, drawing, sound and input run in the same process. No server or database is needed while playing.

Users independently provide their own legally obtained game assets. Local PC
software performs any required extraction and conversion; the device then reads
the resulting local files from its SD card. RO-Miyoo distributes software and
tooling only, never copyrighted game data.

```text
User-provided original GRF (local, read-only) + pinned tools
                 |
       local extraction and conversion
                 |
  local versioned generated asset set
       + local reproducible corrections
                 |
   non-payload hash manifest + verification
                 |
 user-managed local transfer / runtime package
                 |
       input -> state -> picture
```

The four asset classes remain distinct:

1. **Original source:** the user's `data.grf`; local, unchanged and outside Git.
2. **Generated assets:** extracted and converted files. Users may transfer
   their own accepted sets between their own authorized machines outside Git.
3. **Corrections:** preserve reproducible patches locally; never track them in
   Git, including under `asset-patches/`.
4. **Runtime assets:** a verified local copy staged for the app/device. It is
   derived from one accepted asset-set ID, never an unlabelled mixture.

The current inventory has conflicting converted copies and no selected local
set. See [the lock](config/assets.lock.json); it remains `BLOCKED` until a
version is selected and verified locally.

## Where to look

| File | Responsibility |
|---|---|
| `engine/core.c`, `core.h` | Movement, collision, pathfinding, combat, monsters, drops, levels, items, shops, stats and saves |
| `engine/assets.c`, `assets.h` | Read converted maps, game databases, NPCs and map exits |
| `engine/atlas.c`, `atlas.h` | Read sprite sheets and animation descriptions |
| `engine/soft_gfx.c`, `soft_gfx.h` | Draw pixels and images into a software framebuffer: blits, textured ground cells, the affine cell rasteriser and its 2x upscale |
| `engine/render.c`, `render.h` | Draw the map, scenery, characters, effects and text; own the camera yaw |
| `engine/view.h` | Camera step arithmetic: rotate/unrotate, sprite facing and RO action direction |
| `engine/ui.c`, `ui.h` | Inventory, stat and shop menus |
| `engine/audio.c`, `audio.h` | Map music and sound effects through SDL_mixer |
| `engine/main.c` | Startup, SDL input, the game loop, map changes, logging and shutdown |

## A frame of gameplay

`main.c` reads input and advances the game in fixed 25 ms steps. `core.c` updates the character, monsters and other game state. The renderer draws the latest state and SDL presents the picture. The game can draw more often than it updates its rules.

The game uses a 640 × 480 screen. Drawing happens in an RGB565 buffer: each pixel uses two bytes. The Miyoo SDL renderer presents that buffer using the device's graphics blitter. The game no longer draws its scene with OpenGL ES. The older GL benchmark remains for comparison, and the Miyoo SDL build still needs EGL/GLES libraries in the package.

Map backgrounds and scenery are prepared by the converters. Characters and scenery are drawn in an order that lets them pass in front of or behind each other. Only the current map's rendering resources are kept loaded; the travel tests check repeated changes for leaks and incorrect exits.

## Camera

The view is top-down, 26 px per game cell. L and R turn it in eight 45-degree steps (`view.h`); the step is presentation state only, with no save field and no effect on the simulation.

With the camera unturned, ground cells are blitted from a screen-space chunk cache. Turned, each `.rgnd` cell becomes a textured parallelogram: `sg_affine_quad` rasterises it into a half-resolution 320x240 buffer, and `sg_scale2x` upscales that over the frame. Entities, decor, shadows and the HUD stay at full resolution above it. Depth order, sprite facing and NPC action directions rotate with the view; billboards stay upright and the view centre stays clamped inside the turned map.

Cost on the device (MI_GFX driver): unturned ground about 1.4 ms per frame at roughly 58 fps; turned ground about 7.6 ms at roughly 59 fps, including the upscale (PR #29).

## Rules and data

`core.c` can run without SDL, which lets tests exercise game rules without opening a window. Fixed limits bound memory use: up to 160 active monsters, 64 drops and 24 inventory entries. One verified asset-set ID supplies monster and item definitions, spawns, map
exits, shops and graphics. The required formats and file checksums are recorded
in [the machine-readable lock](config/assets.lock.json).

Movement uses the map's walkable grid and bounded A* pathfinding. A route must also account for exits: crossing an exit changes maps. Grid routes alone do not prove that a held direction will clear every corner during device play.

Combat and progression use pre-renewal rAthena references where implemented. This is a limited game, not a complete rAthena client: jobs, equipment rules and much of the content remain unfinished. [Source references](docs/sources.md) identify the upstream data and formulas.

## Saves and launching

Saves contain the character's map, position, stats, progress and inventory. Writes use a temporary file before replacing the save. An unreadable save is preserved as `save.dat.bad`; if preserving it fails, the game refuses to overwrite it. The format is local to this engine and uses native binary values, so portability and future migrations need care.

`packaging/launch.sh` starts the app in Onion and restores Onion's UI and audio service on exit. `main.c` rotates recent logs and records startup information, errors, frame timing and memory samples.

## Tests and their limits

| Command | What it checks |
|---|---|
| `bash build.sh test` | Game rules, save and asset parsing regressions, software drawing and longer gameplay sequences; no SDL or game assets required |
| `bash tools/hostcheck.sh` | Real SDL/main/UI loop with original fixtures; needs SDL2, SDL2_ttf and SDL2_mixer |
| `bash build.sh content` | Converted content, map travel, shops, saves and repeated loading; requires staged game data and SDL2/SDL2_mixer |
| `bash build.sh ui` | Menu and main-loop behavior with simulated SDL input; requires SDL2/SDL2_ttf/SDL2_mixer |
| Device checklist | Physical controls, appearance, audible sound, playability and returning to Onion |

These checks do not replace the last. See the latest verified report for measured results and the remaining physical checks.
