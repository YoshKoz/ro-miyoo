# Device round: shops blocked, what is proven and what is not

Binary `023a19dc39daf428cf866be6de9a3805fde2a09e68230a0bc1bcbfe1d0e01540`
(same package as [the startup gate](../2ec179f/STARTUP-GATE.md)). Scene:
**device**, Miyoo Mini Plus, injected software input.

The owner stopped the device work at this point and asked for an honest
close-out instead of more attempts. Everything below is labelled accordingly.

## Result table

| Gate | Status | Evidence |
|---|---|---|
| Preflight (package identity, fixtures) | **PASS** | `run-f9ee51225d-or7bxc8j` |
| Startup gate, `prt_fild08`, 8 yaw cases | **PASS** | `run-6a4c58708e-pvo8_yj6`, [STARTUP-GATE.md](../2ec179f/STARTUP-GATE.md) |
| Shops S01–S07 | **NOT RUN** | root cause found and fixed, but the fix was never exercised on the device |
| Purchase/return/reload route | **NOT RUN** | same |
| 24-case map/yaw matrix (`prontera`, `prt_fild08`, `prt_in`) | **NOT RUN** | only `prt_fild08` × 8 is measured |
| 30-minute static load soak | **NOT RUN** | — |
| Map-object visual audit (QA-003) | **NOT RUN** | counters do not prove objects |
| Audio | **NOT VERIFIED** | `Mix_OpenAudio` fails while the Onion audioserver holds the device |

Every shops case failed with `driver reply count differs from commands` and an
empty `driver.jsonl` (`run-0aa833d02b-9uoneubx`, `run-445eba4726-q85637jy`).
That failure is now explained.

## Root cause: rod never saw its commands

`tools/device/route_run.sh` started the driver like this:

```sh
session_spawn ./rod < "$commands" > .../driver.jsonl 2> .../driver.stderr
```

`session_spawn` runs `"$@" &`. On the device `/bin/sh` is BusyBox, and BusyBox
ash does **not** hand a function-call stdin redirection to the background child.
`rod` therefore read EOF immediately, answered nothing and exited 0 — no stderr,
no error line, and `driver exit: 0`, which is why the case failed only on the
reply-count check.

Reproduced on the device, with no game involved:

```sh
f() { cat & wait; }
f < /tmp/args.txt     # prints nothing, rc=0
```

## Fix

Commit `9e16bf8`: the redirection happens inside the child, and `exec` keeps the
PID the session records.

```sh
session_spawn sh -c 'exec ./rod < "$1"' sh "$commands" > .../driver.jsonl 2> ...
```

Commit `59dec39` adds a regression test that asserts this shape
(`tools/test_device_harness.py`, 51 tests, also under `-O`). The functional
driver test could not catch it: host bash and dash both pass the function-level
redirection to the background child, so the bug only exists on BusyBox.

## Why there is no shops evidence

After the fix was committed, `devtest.py shops` refused to run on a dirty tree
(first retry), then the device dropped off the network:

```
preflight  BLOCKED  transport/remote exit 255: ssh: connect to host
                    192.168.178.41 port 22: No route to host
S01..S07   NOT RUN  preflight incomplete
```

(run `run-b8e074310a-x0ur3adl`). A ping sweep of `192.168.178.0/24` found
`.98`, `.141` and `.250` only, and ARP for `.41` stayed `INCOMPLETE`. Nothing
was retried blindly: the owner ended the device work.

## State left on the device

`/mnt/SDCARD/App/ROMiyoo-cand` still holds the candidate package with the
converted portal sprite, `ro_font.ttf`, the rebuilt binary and the helper
binaries. The existing installation `/mnt/SDCARD/App/ROMiyoo` and its `save.dat`
were never touched, and no round ended without `cleanup: OK`. Removing the
staging directory needs the device online and is the first step of the next
session.

## What the next device session should do

1. Fix the address or wake the device, then run
   `tools/devtest.sh shops --package <pkg> --app /mnt/SDCARD/App/ROMiyoo-cand`
   twice: the fix is unverified until `driver.jsonl` has one reply per command.
2. If shops pass, run the route and reload cases, then the 24-case map/yaw
   matrix and the 30-minute soak from `docs/device-harness-hardening.md`.
3. Audit map objects visually (QA-003) with private frames, publishing only
   counters and hashes.
4. Remove `/mnt/SDCARD/App/ROMiyoo-cand` when the round is done.
