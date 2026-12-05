# Progress card

**Snapshot caveat (2026-12-05):** The displayed values are generated from the source catalog and their own generation date, not from GitHub PR merge status. They may predate the direct G14 code ports recorded in [the canonical roadmap](../ROADMAP.md#one-canonical-status-and-task-registry). Do not use this illustration as a separate task or delivery ledger. Recompute the card against the current source and permitted local inputs before claiming fresh coverage.

`tools/progress_card.py` draws two cards from the same measured numbers:

- `docs/media/progress.svg` is the short card shown on the README: the score, the roadmap steps as tiles and the measured rows.
- `docs/media/progress-detail.svg` adds the reason behind every open gate, the former W ladder, the G14 integration lanes,
  the tracker close-out, a table for each playable map and the list of every closed pull request.

## How the numbers are measured

`tools/progress_card.py` reads `catalog/world.json`, `catalog/progress-model.json`, the staged map list in
`tools/ro_assets.sh`, rAthena `db/pre-re/skill_tree.yml` + `skill_db.yml`, `config/assets.lock.json` and the engine/test
sources. It needs no client data and embeds none:

```sh
python tools/progress_card.py . assets/ro-miyoo-assets/rathena/db/pre-re/skill_tree.yml \
    docs/media/progress.svg <sha> <date> docs/media/progress-detail.svg
```

- **Content**: one row per catalogue measure (maps, warps, shops, species, spawn lines, NPCs, quests); each row is slice ÷ catalogue.
- **Engine**: classes defined in `engine/ro_jobs.c` ÷ the 39 playable classes; active skills in `engine/core.h` ÷ the active
  (not passive) entries in the rAthena skill trees; NPC commands ÷ the 112 names used by the slice census; service and
  item/system markers that must exist in the host tests; the co-op ladder (C1-C3).
- **Overall**: `(content + engine) / 2`. Each area is the average of its rows. Milestone and delivery-gate tiles show status
  and are not counted.
- **Delivery gates**: accepted asset set, real-asset service suite, save v11 migration, device world budget, two-device co-op
  and release. They are binary and shown separately, with the reason each is open or blocked.
- **Detail card only** (`docs/media/progress-detail.svg`): asset-migration stages, the former W ladder with its done-when
  condition, G14 integration lanes, the 2026-12-02 tracker close-out (former issue to tracked step), per-map counts for the
  playable slice, and the pull-request ledger. The short card on the README leaves these out.
- **Pull request ledger**: `catalog/pr-ledger.json` is a committed snapshot of every closed pull request (number, state,
  dates, diffstat, labels and a 220-character body summary). Regenerate it with the command recorded inside the file:

  ```sh
  gh pr list --repo YoshKoz/ro-miyoo --state closed --limit 400 \
      --json number,state,title,createdAt,closedAt,mergedAt,additions,deletions,labels,url,body
  ```

  The card renders the ledger, a phase rollup and the closed-without-merge list from that snapshot, so the history is
  reproducible offline and no network call is needed to draw the card.

`RO_JOB_COUNT == 39` and the 64 skills are asserted by `engine/test_jobs.c` and `engine/test_skills.c`, so the two job rows are
backed by tests as well as by counts. Device figures are a past measurement (2026-11-13) and are labelled as such; nothing on the
card claims a current device run.
