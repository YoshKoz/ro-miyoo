# Task board

A shared queue for several agents and one owner working on the same repository
without stepping on each other. The board is plain files, so an agent needs
only a clone: no GitHub project, no issue API and no token.

- [`BOARD.md`](../BOARD.md) - the rendered board. Read it, never edit it.
- `board/cards/*.md` - one card per task. This is the source of truth.
- `tools/board.py` - validate, render, query and claim.
- `board/TEMPLATE.md` - copy this to start a new card.

## Why one file per card

A claim edits exactly one small file, so two agents claiming two tasks never
touch the same lines. `BOARD.md` is generated from the cards. If two branches
both change it, regenerate it instead of merging:

```sh
python3 tools/board.py render
```

## Working a card

```sh
python3 tools/board.py next                       # what can start now
python3 tools/board.py claim ENG-008 --owner codex # take it
# ... do the work, tick the acceptance boxes in the card ...
python3 tools/board.py finish ENG-008 --evidence playtest-results/2026-11-20/RESULTS.md
```

Rules that keep this honest:

1. Claim before you start. A claimed card carries your name and the claim date.
2. Work only inside the card's touch points. New work outside them becomes a new card.
3. Tick an acceptance box only with something you can point at. Where the box
   is about physical play, only the owner can tick it.
4. `finish` refuses an unchecked box and refuses a card whose gate needs
   evidence. On success it moves the card to `review`, never directly to `done`.
   After the approved PR is merged, the integrator records the merge link in the
   card, marks it `done`, and regenerates BOARD.md. An already-done card is not reopened.
5. Do not renumber, rename or delete cards to make a board look tidy. A card
   that no longer matters moves to `done` with a note, or stays in `backlog`.
6. Releases and cards marked `physical` move only when the owner reports them.

## Columns

| Column | Meaning |
|---|---|
| Ready | Unclaimed and startable: every dependency is done. Any agent may claim. |
| Claimed | Someone is working on it. Do not start a second pass on the same card. |
| In review | Work exists in a PR. Reviewers work here; the author stays reachable. |
| Blocked | Waits on something outside the board, usually the owner or the device. |
| Backlog | Agreed work that is not startable yet, or not chosen yet. |
| Done | Acceptance boxes ticked and evidence recorded. |

A card in `Ready` or `Claimed` whose dependencies are unfinished fails
`board.py check`. Move it to `Backlog` instead of pretending it can start.

## Card fields

| Field | Values | Notes |
|---|---|---|
| `id` | `ENG-004`, `QA-001` | Also the file name prefix. Never reused. |
| `title` | one short line | Shown on the board. |
| `milestone` | `M0`-`M6`, `none` | Same milestones as `docs/progress.md`. |
| `lane` | `engine`, `world`, `evidence`, `content`, `device`, `packaging`, `ci`, `docs`, ... | Lowercase, dashes. |
| `priority` | `high`, `normal`, `low` | Ordering hint for `next`. |
| `status` | `backlog`, `ready`, `claimed`, `review`, `blocked`, `done` | |
| `owner` | agent name or `YoshKoz`, `unclaimed` | `PR-42` style is fine for review cards. |
| `gate` | `automated`, `physical`, `none` | What evidence `finish` expects. |
| `claimed-at` | `YYYY-MM-DD` | Required once claimed. |
| `depends-on` | `[QA-001, ENG-002]` | Must exist and be done before the card starts. |
| `pr` | `42` | Links an open pull request. |
| `evidence` | list of repository paths | Required for `done` unless the gate is `none`. |
| `blocked-by` | free text | Required when the card is blocked. |
| `updated` | `YYYY-MM-DD` | |

The body needs three sections: `## Goal`, `## Acceptance criteria` with
checkbox items, and `## Touch points`. A `## Notes` section is where dated
findings and decisions go.

## Checking

```sh
python3 tools/board.py check     # CI runs this: schema, dependencies, BOARD.md sync
python3 tools/board.py list --status ready --json
```

`check` is structural. It proves the board is consistent, not that the work is
correct or that a device test happened. Evidence labels stay the reader's
business: `host`, `device`, `NOT RUN`, `BLOCKED`.
