# VIS-033 work package / initial baseline

Scope: **planning + read-only source inventory + first host captures**, not a renderer implementation or device acceptance. Full task is docs/VIS-033-WERKPAKKET.md (nine parts A–I); VIS-033 remains Claimed with its original acceptance still open.

Base source: `4d9a5a1da3f732d01ca74cbbbff5c4befd469603`. Branch feat/vis033-camera-decor, owner codex-vis033-20261120. Reservation: issue92/comment7036523838. No open PRs or overlapping claims found at start. Only the named documents/card/generated board and own text evidence change in this integration.

## Actually performed

- All 14 source manifests and their model/texture/map-file references checked: **274 distinct model files**, zero missing manifest references. Current RSM parser can read the inventoried models/extents. This is availability/parse evidence, not complete texture/material or visual correctness.
- Native GCC host build with **-Werror**, frozen version label, real owned assets and dummy SDL.
- **24 successful original captures**, three maps (Prontera, field08, prt_in) × yaw0..7, tick0/new disposable character. Full argv/environment/timestamps/exit and frame hashes in baseline-executions.json. All raw stdout/stderr retained. No device input, audio observation, FPS or Miyoo memory measurement.
- Private input hash inventory was rechecked after capture: no inspected source input changed. Frozen Yoshi binary/ZIP hashes still match their existing HANDOFF.json. No engine/tools/build source modified for this plan/baseline.

## Honest limits and first observations

Default Prontera spawn samples the central plaza, not every large building. Default prt_in spawn is at a room edge; intended out-of-floor void is visible. These screenshots cannot justify “all big buildings reproduced” or “black means missing wall”. Private contact sheets inspected; next work adds explicit building/door/interior checkpoints, then the representation/budget decision.

The single current pre-rendered view is not an all-angle solution. Current decor cache can exceed its nominal six-MiB budget when all textures are visible; do not call that a hard RAM bound. Nine plan parts cover the bounded converter/format/renderer/cache change, failure/legacy tests, target build and separate physical acceptance. Eight views are a candidate, not a premature architectural decision; flat/round cases and existing RDE3 remain explicit.

## Data and next owner

Original frames/contact sheets, full source geometry/inventory and any saves are private in /home/g14-user1/vis033-private/20261120/baseline-4d9a5a1d (full source inventory is retained in the Codex workspace outputs/vis033). This dossier contains only metadata, original text logs and original support code; no client models/textures/frames committed.

Codex owns the exact converter/loader/renderer/test/doc file set in the plan and #92. Yoshi/device-AI may independently test the frozen 4d9a5a1d package on a distinct evidence branch; no shared source/docs edits or simultaneous app executor. New rendering code/assets will get a new candidate; never overwrite/mix the old test observations.

Next concrete work: targeted landmarks + asymmetric synthetic case, then budgeted representation decision and implementation. Original card criteria remain open. No visual fix, ARM-regression execution for a changed renderer, device result or full VIS-033 completion is claimed here.
