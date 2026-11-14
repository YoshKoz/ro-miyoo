# Agent instructions

Offline single-player C99 game for the Miyoo Mini Plus. Read `README.md`, `BUILD.md` and `AI_REVIEW.md` first.

## Task board
`BOARD.md` lists the open work; `board/cards/` holds one file per task and is the source of truth. Claim a card before starting, so two agents do not take the same job:

```sh
python3 tools/board.py next
python3 tools/board.py claim QA-001 --owner codex
python3 tools/board.py finish QA-001 --evidence playtest-results/<dir>/RESULTS.md
```

`finish` refuses an unticked acceptance box or a missing evidence path. Never edit `BOARD.md` by hand; run `board.py render`. The board does not grant device access, authorize merges or override the rules below.

How the board and the six stage gates fit together (continuous Kanban inside stage gates, why there are no sprints, and what GitHub does not enforce): `docs/process.md`. Stage state is also mirrored as GitHub Milestones `M0`..`M6`, and issues use the forms in `.github/ISSUE_TEMPLATE/`.

## Work split
- **Current execution override:** only `docs/toolchain-startup-recovery.md` is active. Claim PKG-007 for host SDK recovery first; QA-017 is the dependent, separately owner-authorized single target-start. Do not run shops, expanded tests, object audits or new features until explicit phase release. Identity preflight is not DEVICE_READY.
- **Primary repository:** YoshKoz/ro-miyoo is the review and integration home and the only place CI reports. Develop in branches **in this repository** (`integration/**`, `fix/**`, `test/**`); contributors already have write access, so CI runs on every push. Do not open pull requests from a fork: this repository is private and GitHub queues no workflow run for a fork pull request, so such a PR shows no checks and offers no approval prompt either. jaaperror/ro-miyoo is archive, backup and upstream snapshots only. Do not push to `main` or merge without the owner's authorization.
- **Host work** (code, tests, review, docs): any agent. Run `bash build.sh test` and `bash tools/hostcheck.sh`. The latter exercises the real SDL/main/UI/core/render path with original generated fixtures and runs in cloud CI without client assets. Real converted-content acceptance still needs privately staged assets; synthetic passes do not close that gate.
- **Device work** (Miyoo over ssh, LAN only): exactly one executor explicitly appointed by YoshKoz for the current session, never from a cloud agent. Acknowledging host availability is not a device appointment. Follow `docs/device-harness-hardening.md`: host fault tests first, rebuild/package the new protocols, then preflight/shops before the expanded round. Never reuse the old deployed helper interface.
- Work in phases: finish a whole phase, log everything to files, open one PR. Batch findings and fixes to reduce repeated analysis, not test coverage. Every required case must have evidence or an explicit NOT RUN/BLOCKED reason.
- Recurring monitoring was stopped at the user's request. Do not restart it implicitly when collaboration resumes.

## Evidence rules
- Label every result `host`, `device`, `NOT RUN` or `BLOCKED` with the reason. A merge or review is not a test.
- A crash that does not reproduce is `NOT REPRODUCED`, never `FIXED`, unless the cause is shown.
- Use your own `--save-path`; never loop on `save.dat`. Keep `ps` snapshots before and after device runs.
- Do not commit proprietary assets, screenshots made from them, or personal saves.
- Keep raw device runs under gitignored `playtest-results/device-private/`; publish only reviewed logs/JSON/CSV and hashes, not an unfiltered directory copy.
- Do not use `Closes`/`Fixes` for #31 until its acceptance criteria are reviewed.
- Keep the agreed scope: offline pre-renewal/pre-trans, Novice, the six original first classes and original 2-1/2-2 classes only. No Renewal or third/fourth jobs. Equipment WIP in the fork is not an accepted feature.

## Device notes
- During an ssh run `MainUI` holds `/dev/mi_ao`, so in-game audio fails; from the Onion menu it works. A device restart restores the audio server.
- Never expose the Miyoo to the internet: it has passwordless root ssh, telnet and unauthenticated FTP.
