# How the engine works

RO Miyoo is one C99 program. Game rules, drawing, sound and input run in the same process. No server or database is needed while playing.

The PC tools do the expensive asset conversion first. The device then reads the converted maps, sprites and game data from its SD card.

```text
User-supplied RO files + rAthena data
                 |
           tools/ converters
                 |
             data/conv/
                 |
        build.sh assets/package
                 |
        Onion app + assets on SD
                 |
       input -> game state -> picture and sound
```

## Where to look

| File | Responsibility |
|---|---|
| `engine/core.c`, `core.h` | Movement, collision, pathfinding, combat, monsters, drops, levels, items, shops, stats and saves |
| `engine/assets.c`, `assets.h` | Read converted maps, game databases, NPCs and map exits |
| `engine/atlas.c`, `atlas.h` | Read sprite sheets and animation descriptions |
| `engine/soft_gfx.c`, `soft_gfx.h` | Draw pixels and images into a software framebuffer |
| `engine/render.c`, `render.h` | Draw the map, scenery, characters, effects and text |
| `engine/ui.c`, `ui.h` | Inventory, stat and shop menus |
| `engine/audio.c`, `audio.h` | Map music and sound effects through SDL_mixer |
| `engine/main.c` | Startup, SDL input, the game loop, map changes, logging and shutdown |

## A frame of gameplay

`main.c` reads input and advances the game in fixed 25 ms steps. `core.c` updates the character, monsters and other game state. The renderer draws the latest state and SDL presents the picture. The game can draw more often than it updates its rules.

The game uses a 640 × 480 screen. Drawing happens in an RGB565 buffer: each pixel uses two bytes. The Miyoo SDL renderer presents that buffer using the device's graphics blitter. The game no longer draws its scene with OpenGL ES. The older GL benchmark remains for comparison, and the Miyoo SDL build still needs EGL/GLES libraries in the package.

Map backgrounds and scenery are prepared by the converters. Characters and scenery are drawn in an order that lets them pass in front of or behind each other. Only the current map's rendering resources are kept loaded; the travel tests check repeated changes for leaks and incorrect exits.

## Rules and data

`core.c` can run without SDL, which lets tests exercise game rules without opening a window. Fixed limits bound memory use: up to 160 active monsters, 64 drops and 24 inventory entries. Converted data supplies monster and item definitions, spawns, map exits and shops.

Movement uses the map's walkable grid and bounded A* pathfinding. A route must also account for exits: crossing an exit changes maps. Grid routes alone do not prove that a held direction will clear every corner during device play.

Combat and progression use pre-renewal rAthena references where implemented. This is a limited game, not a complete rAthena client: jobs, equipment rules and much of the content remain unfinished. [Source references](docs/sources.md) identify the upstream data and formulas.

## Saves and launching

Saves contain the character's map, position, stats, progress and inventory. Writes use a temporary file before replacing the save. An unreadable save is preserved as `save.dat.bad`; if preserving it fails, the game refuses to overwrite it. The format is local to this engine and uses native binary values, so portability and future migrations need care.

`packaging/launch.sh` starts the app in Onion and restores Onion's UI and audio service on exit. `main.c` rotates recent logs and records startup information, errors, frame timing and memory samples.

## Tests and their limits

| Command | What it checks |
|---|---|
| `./build.sh test` | Game rules, save and asset parsing regressions, software drawing and longer gameplay sequences; no SDL or game assets required |
| `./build.sh content` | Converted content, map travel, shops, saves and repeated loading; requires staged game data and SDL2/SDL2_mixer |
| `./build.sh ui` | Menu and main-loop behavior with simulated SDL input; requires SDL2/SDL2_ttf/SDL2_mixer |
| Device checklist | Physical controls, appearance, audible sound, playability and returning to Onion |

The first three do not replace the last. See [the candidate report](playtest-results/2026-11-12-integration/3caeda0/RESULTS.md) for measured results and the remaining physical checks.
