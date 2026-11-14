# Startup gate on the Miyoo: the real video backend opens (`2d5c3e14`)

Task: the single, owner-authorized LAN target start of `docs/toolchain-startup-recovery.md` (card QA-017), executed by
the appointed local session after the host regressions in `tools/test_startgate.py` were green.

**Result: `DEVICE_READY` — IDENTITY_OK, RUNTIME_COMPATIBLE and STARTUP_OK all pass on the device.**

| | |
|---|---|
| Executor (appointed by YoshKoz in this session) | `01a1d92a-08c5-7163-ad73-1eb454bdd623` (`pi-local-01a1d92a`) |
| Candidate binary | `2d5c3e140328cff0eb86677e75936461c740fe7f77dea2c594f5f3615c1f11e7` (ARM EABI5 hard-float) |
| Source | `a5acd9c` content, but the binary is stamped `1cdb634-dirty` — see §5 |
| Install | new directory `/mnt/SDCARD/App/ROMiyoo-qa017`; the existing `App/ROMiyoo` and its save were not touched |
| Data | own save created with `--new` inside the case directory; no personal save was read |
| Run | `sh startup_run.sh assets/maps/prontera.rmap 5000`, case deadline 50 s, game self-bounded to 5 s |
| Raw log | [game.log](game.log) · process state [ps-before](ps-before.txt)/[ps-after](ps-after.txt) · [status](status) |
| Verdict | [startup-verdict.json](startup-verdict.json) · [first judgement](results-first-judgement.json) (§3) |

## 1. What the device did

```
startup sdl=2.0.20
startup video_drivers=Mini
startup audio_drivers=Miyoo Mini
render driver: Miyoo Mini
startup video window=1 renderer=Miyoo Mini texture=1
[MI ERR ]: MI_AO_SetPubAttr[3364]: Dev0 failed to set pub attr!!! error number:0xa0052009!!!
audio: Mix_OpenAudio:  (sound off)
startup backend video=Mini audio=-
init done: VmRSS=14420 kB
startup frame upload=1 copy=1 present=1 driver=Mini
exit: 5 s, avg fps=58.2, peak VmHWM=19244 kB
saved …/startup/save.dat
startup cleanup ok
exit code: 0
```

- The compiled runtime has exactly one video driver (`Mini`) and one audio driver (`Miyoo Mini`); **the selected video
  driver was `Mini`** and the SDL render path was `Miyoo Mini`. This is the first time the recovery round has a log
  where the Miyoo backend is not just present but opened and used.
- First frame: `upload=1 copy=1 present=1` through that driver.
- 5 s active loop, 58.2 fps average, peak `VmHWM` 19.2 MiB — well under the 48 MB target. This is one run, not a
  performance claim; the 24-angle/soak round remains closed.
- Clean teardown: the game wrote its own save, printed `startup cleanup ok`, exited 0, and `session.sh` recorded
  `cleanup: OK`. `ps-after` shows `MainUI` resumed (pid 1323) and **no** `ro_miyoo` left running.
- Audio failed exactly as `AGENTS.md` predicts for an SSH run (MainUI holds `/dev/mi_ao`): the MI SDK refused
  `MI_AO_SetPubAttr`, Mixer reported `sound off`, and the log shows `audio=-`. The gate reports that in its reason and
  does not block the video proof; `require_audio=True` is used where audio is the subject (`STARTUP_AUDIO`), which was
  **NOT RUN** here.

## 2. The three gates

| Gate | Verdict | Evidence |
|---|---|---|
| IDENTITY_OK | PASS | installed binary, `rod`, `keytap` and the asset manifest matched the build ([candidate.json](candidate.json)); the wrapper re-hashes the binary before and after the run |
| RUNTIME_COMPATIBLE | PASS | `SDL 2.0.20` exposes video `['Mini']` and audio `['Miyoo Mini']`, no substitute driver compiled in |
| STARTUP_OK | PASS | `Mini` opened, first frame uploaded/presented, 5 s loop, exit 0, cleanup proof, fresh case log |
| **DEVICE_READY** | **PASS** | the combination above |

Negative controls that ran on the host before this attempt (`tools/test_startgate.py`, 32 cases, also under
`python3 -O`): missing backend, substitute driver, `SDL_AudioDriver=mini` mismatch, SDL init/window/texture/upload
failure, no first frame, wrong backend, frame presented through another driver, timeout, stale log, missing cleanup,
too-short loop, non-zero exit, changed candidate — plus a run of the real host binary on SDL's `dummy` driver, where
identity passes and the gate still refuses `DEVICE_READY`.

## 3. The gate's first judgement was wrong — fixed, and re-judged offline

The first verdict for this very run was `STARTUP_OK FAIL: selected video driver missing from the log`, although the
log contains `startup backend video=Mini`. Two defects in `tools/startgate.py`, both found through this attempt:

1. The MI SDK writes a colour reset that lands at the **start** of the next game line (`\x1b[0mstartup backend …`), so
   the `^startup backend` match failed.
2. The SDL renderer name on the device is `Miyoo Mini` — with a space — so the window/texture regex (`\S+`) failed.

Both are fixed in the host code (ANSI stripping, `.+?` for the renderer) with regressions that reproduce the device
shapes. The verdict in [startup-verdict.json](startup-verdict.json) was then produced **offline from the same log**;
the original result is kept verbatim in [results-first-judgement.json](results-first-judgement.json). No second target
start was performed for the fix, and none is needed: the run itself was sound, the parser was not.

## 4. Attempts that did not consume the single target start

| # | Outcome | Why it is not a target start |
|---|---|---|
| 1 | `BLOCKED` at preflight (`startup-attempt.json` absent) | The installed binary did not carry the gate telemetry literal (`printf("startup %s=", …)` never produced `startup video_drivers=`), so devtest refused before scheduling anything. Fixed in `a5acd9c`; no game process was started. |
| 2 | `BLOCKED: device lock held` (remote exit 125, no case status) | Another process held `/tmp/ro-device.lock` at that moment; `session.sh` refused and no game ran. The lock was gone afterwards and nothing from that attempt exists beyond an empty `pids/` directory. |
| 3 | **this record** | the one actual start |

Attempt 2 is a coordination signal worth keeping: the repository worktree and the device were shared with another
writer during this session. The owner should run exactly one executor at a time (`AGENTS.md`); the guarded runner is
what made the collision harmless.

## 5. Candidate provenance (known wart)

The binary was built from the tree that became `a5acd9c` (the label-literal fix), but it was compiled *before* that
commit, so its embedded `RO_VERSION` reads `1cdb634-dirty`. The installed hash `2d5c3e14…` is what all evidence here
refers to; a clean rebuild of `a5acd9c` produces the same code with `a5acd9c` in that string and therefore a different
hash. This is a reporting wart, not an unidentified binary: the installed files were hashed before, during and after
the run and never changed. A future round should build only from a clean tree so the stamped version is the commit.

## 6. Scope honoured

- One target start, as instructed. **Stopped after success**: no shops, no camera matrix, no route, no soak, no
  object audit, no second attempt, no feature work.
- The existing installation `/mnt/SDCARD/App/ROMiyoo`, its libraries and its `save.dat` were not modified; the attempt
  lives in `/mnt/SDCARD/App/ROMiyoo-qa017` with its own save.
- No reboot, no broad kills, no system libraries replaced; `MainUI` was stopped and resumed by the existing guard.
- Raw device evidence stays under the gitignored `playtest-results/device-private/`; only this reviewed text, the raw
  game log, the process snapshots and hashes are published. No saves, binaries, assets or frames are in Git.
- Audio remains a separate gate: the SSH run proves the video path only, and physical audio quality is untouched.
