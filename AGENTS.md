# Agent instructions

Offline single-player C99 game for the Miyoo Mini Plus. Read `README.md`, `BUILD.md` and `AI_REVIEW.md` first.

## Task board
`BOARD.md` lists the open work; `board/cards/` holds one file per task and is the source of truth. Claim a card before starting, so two agents do not take the same job:

```sh
python3 tools/board.py next                        # startable work
python3 tools/board.py claim QA-001 --owner codex  # take one card
python3 tools/board.py finish QA-001 --evidence playtest-results/<dir>/RESULTS.md
```

`finish` refuses an unticked acceptance box or a missing evidence path. Never edit `BOARD.md` by hand; run `board.py render`, and regenerate instead of merging it. Protocol: `board/README.md`.

## Work split (keep token use low)
- **Host work** (code, tests, review, docs): any agent. Run `./build.sh test`; CI runs it on every PR. `content` and `ui` need locally converted assets and are not available in CI or the cloud agent.
- **Device work** (Miyoo over ssh, LAN only): exactly one executor at a time, never from a cloud agent. Use `tools/devtest.sh`; it refuses to run while another agent harness or a game is running and holds `/tmp/ro-device.lock`.
- Work in phases: finish a whole phase, log everything to files, open one PR. Review once, fix real bugs in one batch. No comment-by-comment correction rounds.

## Evidence rules
- Label every result `host`, `device`, `NOT RUN` or `BLOCKED` with the reason. A merge or review is not a test.
- A crash that does not reproduce is `NOT REPRODUCED`, never `FIXED`, unless the cause is shown.
- Use your own `--save-path`; never loop on `save.dat`. Keep `ps` snapshots before and after device runs.
- Do not commit proprietary assets, screenshots made from them, or personal saves.
- Do not use `Closes`/`Fixes` for #31 until its acceptance criteria are reviewed.

## Device notes
- During an ssh run `MainUI` holds `/dev/mi_ao`, so in-game audio fails; from the Onion menu it works. A device restart restores the audio server.
- Never expose the Miyoo to the internet: it has passwordless root ssh, telnet and unauthenticated FTP.
