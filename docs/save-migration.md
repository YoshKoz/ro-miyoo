# Save migration contract

The G14 handoff archive (PR #234) proposed an opt-in TLV-chunked save under the
name "v10". Upstream already owns v10: a fixed layout whose v10 addition is the
Culvert quest pair (`quest_state` u8 + `quest_kills` u16) written after Kafra
storage and before the inventory. Both names collide on disk, so this contract
fixes the version scheme before any writer changes.

Agreed contract (2026-12-04): **version 11 = upstream v10 fixed layout plus a
TLV trailer**, with the G14 chunk definitions carried over unchanged.

## Version numbering

| Version | Layout | Writer status |
| --- | --- | --- |
| 2–9 | historical upstream fixed layouts | read-only, defaults filled per version |
| 10 | upstream fixed layout + Culvert quest pair | current writer (`RO_SAVE_VERSION`) |
| 11 | v10 fixed layout + TLV trailer after the NPC variables | read by `ro_load()`; no writer yet |

`RO_SAVE_MAGIC` stays `"ROMS"`. There is no second magic. Version 11 is the
next free number, so the on-disk version is unambiguous and the two colliding
"v10" layouts can never be confused.

## Version 11 layout

Everything a v10 reader parses is byte-identical to v10. After the last
persistent NPC variable, the v11 writer appends:

```
u16 chunk_count
chunk_count × ( u16 tag, u32 payload_length, payload )
```

Initial tags, taken verbatim from the G14 `8f81f37`/`aeeb2f1` patches:

| Tag | Name | Payload |
| --- | --- | --- |
| 1 | SKILLS | u16 skill_points, u16 active_skill, u16 skill_count, then skill_count × (u16 id, u8 level) for allocated skills |
| 2 | CARDS | 4 × u16 weapon card slots, then 4 × u16 armor card slots; slot 0 mirrors the legacy v10 `card_weapon`/`card_armor` fields when the multi-slot value is unset |
| 3 | PET | u16 pet_egg, u16 pet_intimacy, u16 pet_hunger |

Rules:

- All lengths and counts are bounded before use; a truncated or oversized
  payload fails the load, it never reads past its declared bounds.
- Unknown tags are skipped using their declared payload length, never rejected.
- Duplicate tags: first occurrence wins; later ones are skipped.
- Upstream v10's loader rejects any trailing byte, so old builds cannot
  misread a v11 file — they reject it as "not a file we wrote". That rejection
  is intended behaviour, not a bug to work around.
- A v11 file with `chunk_count = 0` is valid and equivalent to v10 data.

## Quest representation

Culvert quest progress stays in the v10 fixed fields. Script-level quest state
represented as `__quest` NPC variables stays in the NPC-variable block. Both
coexist; UI, save and regression fixtures must cover both sources explicitly
before either is presented as the other.

## Foreign saves

- Upstream v2–v10 continue to load with the existing per-version defaults.
- G14 local v9 (with skill allocations inside its own fixed tail) and the G14
  TLV "v10" variant are foreign layouts. They are rejected, never silently
  reinterpreted. A one-time explicit import tool may be added later; it must
  record provenance and validate full input before committing state.
- The `tools/ro_save_dump.py` dump ends every line with a `layout=` field, so an
  operator can identify upstream v10, v11 and foreign G14 files without guessing:
  `upstream-v10`, `upstream-v11`, `foreign-trailing-bytes` or `newer-than-tool`.

## Switching writers

`ro_save()` keeps writing v10 until:

1. the v11 reader exists (bounded TLV, unknown-tag skip, duplicate-tag rule) —
   **done on 2026-12-04 (#248)**: `read_save_chunks()` in `engine/core.c`.
2. generated fixtures cover upstream v2–v9, upstream v10 with Culvert state,
   and v11 including roundtrip, truncation, unknown tag, duplicate tag and
   reload-sync cases — **done (#248)**: `engine/test_save_v11.c`,
   `engine/test_headless.c`, `engine/test_regress.c` and `engine/test_route.c`.
3. the SKILLS chunk has a producer: skill allocation state must exist on
   upstream `main` first (G14 `1f8b682`/`9212ae4` lane is the historical input) —
   **open**; this is lane B16.

Co-op determinism: save/export/reload is a lockstep boundary, so the v11
writer lands together with co-op tests that reload mid-session and compare
checksums on both clients. The reader and that co-op test are on `main`
(#248, `reload_test` in `engine/test_net.c`); the writer is still v10.

## What the reader applies on `main` today

`ro_load()` checks every chunk. It applies what this build has state for:

| Chunk | Applied | Not stored until |
| --- | --- | --- |
| CARDS | slot 0 becomes `card_weapon` and `card_armor`, then the stats are recalculated | slots 1 to 3: lane B18 |
| PET | `pet_egg`, `pet_intimacy`, `pet_hunger`, mirrored into the `__pet_*` variables that `ro_save()` writes | nothing left |
| SKILLS | `active_skill`, when the job can use the skill | skill points and allocated levels: lane B16 |

A value that is checked but not stored only occurs in a file written by a newer
build. `tools/ro_save_dump.py` shows every chunk.

## Provenance

- G14 TLV patches: PR #234 archive, `handoff/patches/g14/8f81f37-*.patch` and
  `handoff/patches/g14/aeeb2f1-*.patch` (branch fetchable as
  `refs/pull/234/head`).
- Upstream v10 fixed layout: `engine/core.c` `ro_save()`/`ro_load()` with
  trailing-byte rejection.
- Decision recorded 2026-12-04; supersedes the "two v10 layouts" BLOCKED row
  in the handoff backlog (`handoff/BACKLOG.md`, row 7).
