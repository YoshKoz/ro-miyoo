# Startup gate and camera measurement, build `2ec179f` on the Miyoo

Environment: **device**, Miyoo Mini Plus over LAN, injected software input (not
physical controls). Executor session: `YoshKoz-appointed-local-pi` (the single
executor appointed by the owner for this work). Package identity is the binary
in [ARM-BUILD.md](ARM-BUILD.md).

This is the startup gate for the combined candidate: does the ARM build with
the staged assets start on the device, load its map, keep rendering, and exit
cleanly inside the memory budget. Shops, route and the 30-minute soak are
**separate** gates and are not implied by this run.

## What was staged

- Binary `023a19dc…e01540`, `rod` `41c2b1e7…a9c3`, `keytap` `c0953a3f…5c54`.
- Converted assets that were missing from the old installation:
  - `assets/sprites/npc_portal.rspr/.png` — `portal.spr/.act` extracted from the
    owner's `data.grf` and converted with `ro_convert.py sprite … --scale 0.5
    --actions 0` (1 action, 20 frames, atlas 256×1024).
  - `assets/fonts/ro_font.ttf` — Liberation Sans, the documented fallback when
    `data/raw/fonts/malgun.ttf` is not staged (`build.sh assets` does the same).
- Everything else is the previously installed converted content; no client
  assets, frames or saves are committed here.

## Gate result: PASS

`preflight` (identity + fixtures, no game started): **PASS**
(`run-f9ee51225d-or7bxc8j`).

`yaw` phase, 8 cases × 75 s on `prt_fild08`, `run-6a4c58708e-pvo8_yj6`:

| Case | Verdict |
|---|---|
| yaw-prt_fild08-0 … -7 | 8 × PASS |

Measured (steady-state windows only, warm-up excluded; full data in
[`yaw.csv`](yaw.csv)):

| Yaw | Min fps | Max HWM | max `cells/frame` | min `ground_submits/frame` |
|---|---|---|---|---|
| 0 | 59.6 | 18.9 MiB | 0 | 300 |
| 1 | 57.7 | 19.0 MiB | 272 | 272 |
| 2 | 59.2 | 18.8 MiB | 130 | 130 |
| 3 | 58.3 | 18.8 MiB | 272 | 272 |
| 4 | 59.4 | 19.0 MiB | 143 | 143 |
| 5 | 57.7 | 18.9 MiB | 272 | 272 |
| 6 | 59.0 | 19.0 MiB | 130 | 130 |
| 7 | 57.5 | 18.9 MiB | 272 | 272 |

This is the intended semantics from `docs/device-harness-hardening.md`: at yaw 0
the ground comes from the copied cache chunk, so `cells/frame=0` with a positive
`ground_submits/frame` is legitimate; every turned view submits ground directly
(`272`, `130`, `143` cells) and never degrades to zero.

Startup lines, identical shape in all 8 cases:

```
render driver: Miyoo Mini
init done: VmRSS=... kB
perf t=10s fps=59.x worst_frame=... VmRSS=... VmHWM=...
exit: 75 s, avg fps=58.x-59.6, peak VmHWM=19344-19464 kB
```

Zero occurrences of `missing or corrupt` and zero `Couldn't open
assets/fonts/ro_font.ttf` across the eight case logs; before the portal and font
were staged the same binary logged both. Peak HWM stayed under the 48 MiB target
(19.5 MiB worst case).

## Operational findings from this round

Two environment restarts were needed and are recorded rather than hidden:

1. A stale `/tmp/ro-device.lock` from an interrupted round was removed only
   after proving it stale: the recorded owner PID `2918` no longer existed, its
   start time could not match, and `ps` showed no game/wrapper processes. No
   blind lock deletion.
2. `MainUI` was left in state `T` by that same interrupted round. The harness
   correctly refused to start (`BLOCKED: MainUI was already stopped`) instead of
   resuming something it had not paused. After checking the PID and that the
   pause came from the interrupted run, it was sent `SIGCONT` and the gate ran.
   Nothing was killed, no reboot, no audioserver change, no personal save read.

## Not covered here

- Shops S01–S07 and the purchase/return/reload route: still blocked on the rod
  driver (see the shops dossier; every case's `driver.jsonl` is empty).
- The 30-minute static load soak.
- Prontera and `prt_in` camera angles: this gate only covers `prt_fild08`.
- Map-object visual audit (benches, trees, buildings): counters do not prove it.
- Audio: `Mix_OpenAudio` still fails while the Onion audioserver holds the
  device; that is the known MainUI/audio-holder behaviour, not a build defect.
