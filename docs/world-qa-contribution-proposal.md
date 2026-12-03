# Proposal for incremental world QA contributions

This proposal accompanies G14’s source audit against upstream `main` at
`8a7fa4f4658e3885206a35e8560d6be1a21b132f`. It follows the existing [roadmap](../ROADMAP.md),
[asset workflow](asset-workflow.md) and [map QA](map-qa.md). Maintainers can review each
work package independently under the existing tracker entries.

## Evidence available for review

- Synthetic coverage is ready to review for inventory stack limits, map identifiers used by warps
  and saves, region reachability, job progression boundaries and the 16-position capture schedule.
- An independent host audit of a private 25-map candidate completed 400 of 400 render captures.
  This covers startup, frame capture and per-yaw counters. Pixel review, device timing and the
  shared asset approval remain open.
- The 25-map candidate passed static map and region checks. A separate real-bytecode test completed
  56 of 56 checks for six service and quest chains on the G14 integration snapshot. The broader
  content suite still found NPC placement and reachability problems on the candidate. Upstream
  already has a Culvert Guard quest and its own save v10. Any extra quest coverage must retain
  that path and save layout.

## Proposed work packages

| Roadmap | Proposed work | Acceptance evidence |
| --- | --- | --- |
| W3 and #215 | Extend the existing asset gate with a reproducible host render matrix and inspect representative camera captures. | Identify the source SHA and asset manifest, account for every selected map and yaw, report missing companions and review representative frames. |
| W4 | Consolidate monster audit tooling for the first 25 maps before expanding the scope. | Record distinct species IDs, validate spawn cells and drop references, check sprite metadata and PNGs, then exercise actual combat, drops and respawns with deterministic fixtures. |
| W5 and W6 | Land small NPC compiler/runtime fixes, then extend the current quest fixtures and address NPC placement against the matching map. | Keep old bytecode valid, exercise inputs and dialog branches, validate matching-map fingerprints, and verify quest progress after cold reload. |
| W7 and W8 | Consider skill-point progression and equipment data changes after their persistence and data formats are agreed. | Keep upstream v2–v10 saves loadable, exercise equipped item and skill cases, and check deterministic state and target memory. |
| W2 | Evaluate device telemetry and alternate decor storage as independent changes. | Reproduce packed and unpacked rendering, compare pixel output and corruption handling, and record resident memory, frame times and warp soak on an authorized device. |

The 213-map connected catalogue, the 526-map single-player scope and the 25-map audit candidate
each answer a different coverage question. Report the denominator next to every result. Acceptance
for W3 requires the asset set selected under `config/assets.lock.json`. G14’s agent queue,
local model choices and staging layout are implementation details of the G14 development lane.
