# QA-017 target start: the Miyoo backend opened and presented a frame

One authorised attempt per fix, on the device, with the candidate below. No
shops, matrix, soak or map-object work was started afterwards.

| | |
|---|---|
| Environment | **device** (Miyoo Mini Plus, Onion), injected software input |
| Executor | `YoshKoz-appointed-local-pi`, appointed for this phase by YoshKoz |
| Candidate | `45ecc2da190db43c69a6da567552251a2b7e5fb201bb0641aa90460c9bc5ed93` (`RO_VERSION=9d6cc60`) |
| Probe | `d21d1b405c6b12eaeb825ec6470d784dfda501781bec0416c2d752e99bb361b7` |
| Helpers | `rod` `41c2b1e7…`, `keytap` `c0953a3f…` |
| App dir | `/mnt/SDCARD/App/ROMiyoo-startup` (new; the existing install and its `save.dat` untouched) |
| Run | `run-d3f0eb1e0a-d4q6vbkv` |
| Result | **PASS** — `IDENTITY_OK`, `RUNTIME_COMPATIBLE`, `STARTUP_OK`, therefore `DEVICE_READY` |

## The three gates

**IDENTITY_OK** — the binary hashed before and after the run, and the run's own
status proves it did not change:

```
candidate before: 45ecc2da190db43c69a6da567552251a2b7e5fb201bb0641aa90460c9bc5ed93
candidate after:  45ecc2da190db43c69a6da567552251a2b7e5fb201bb0641aa90460c9bc5ed93
probe exit: 0
game exit: 0
cleanup: OK
```

**RUNTIME_COMPATIBLE** — the probe reports the SDL the candidate actually
carries and the driver it can see ([raw](probe.log)):

```
SDLPROBE_V1
probe version 2.0.20
probe drivers 1
probe driver 0 Mini
probe current Mini
probe renderer Miyoo Mini
probe frame 1
probe ok 1
```

**STARTUP_OK** — the game opened that backend, presented its first frame 97 ms
after start, ran five seconds and exited cleanly ([raw](game.log)):

```
render driver: Miyoo Mini
first frame: present=1 driver=Mini t=97ms
exit: 5 s, avg fps=58.7, peak VmHWM=19160 kB
```

`validated.json` carries the machine-checked verdict; `ps-game-lines.txt` is the
filtered process evidence (the full `ps` pairs stay private: they list every
process on the owner's device).

## The two failed attempts, and why they are in this report

Honesty about the sequence matters more than a clean story: two earlier starts
were spent on my own staging mistakes, not on the SDK.

| Attempt | What happened | Cause | Fix |
|---|---|---|---|
| 1 (`run-e68d31b9f7`) | probe exit 127, game never started | the new candidate dir had no `lib/`; the probe needs `libEGL.so` + `libfreetype.so.6`, which the working install ships in its own `lib/` | platform libs copied into the candidate (hashes below) |
| 2 (`run-a06da0ff49`) | probe **passed**; wrapper died before the game | `startup_run.sh` used `$HERE` without defining it (`line 26: HERE: parameter not set`) | `66dfa2a` defines it; gate also accepts SDL's `Mini` spelling |
| 3 (`run-d3f0eb1e0a`) | **PASS** | — | — |

Neither failed attempt reached the game, so neither produced a save, a frame or
an SDL_Init; both ended with `cleanup: OK` and no leftover process.

## Package inputs that made it work

| Item | SHA-256 |
|---|---|
| `ro_miyoo` | `45ecc2da190db43c69a6da567552251a2b7e5fb201bb0641aa90460c9bc5ed93` |
| `sdlprobe` | `d21d1b405c6b12eaeb825ec6470d784dfda501781bec0416c2d752e99bb361b7` |
| `rod` | `41c2b1e7e57ca9e8bd1c15b9d0b56e7374eeafe4995f8b92a97cfbedc482a9c3` |
| `keytap` | `c0953a3fad2d1c492e730ace3c0407df692c01baa48129b7f4402cbcbbb15c54` |
| `lib/libEGL.so` | `58e07aec9d59058b02c3ab8478038eec7e7c7964bedb8707f369998425692570` |
| `lib/libfreetype.so.6` | `85ff8f506a1930864fd19623149b368fd169093cb14d1141fccabd2fc3875b5e` |
| `lib/libGLESv2.so` | `80374f563291d83042f1fe1970f9c99063bcd48f1578cfec83ea8613d36382fe` |

The platform libraries are the ones the existing installation already uses
(firmware/Onion set); no SDL was borrowed from another application and the
game links the pinned family from `playtest-results/2026-11-14-host-build/`.

## What this does and does not prove

- **Proven:** the pinned SDL2 builds for, loads on and drives the Miyoo video
  backend; the first upload + present succeeds; the process exits 0 and cleanup
  is recorded; identity stayed stable across the run.
- **Not proven:** audio (the log still shows `MI_AO_SetPubAttr … 0xa0052009` and
  `Mix_OpenAudio` failing while the Onion audioserver holds the device), visual
  quality, longer runs, other maps, shops, route, soak, map objects.
- No screenshot was taken: this gate is about the video path, not about pixels.

## Next step

Gameplay belongs to a separate, explicit go-ahead. The next round should reuse
this candidate and the `startup` phase as its preflight, and start from QA-001
(shops S01–S07) only after that go-ahead.
