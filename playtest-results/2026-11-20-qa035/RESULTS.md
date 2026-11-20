# QA-035 — host preparation acceptance evidence

Evidence type: **host only**. No ARM build, device measurement, physical gameplay, deployment or release performed. The new helper is a separate host executable; production engine source and ARM build flags are unchanged.

## Actual execution

- Broad source `c1c5863` (full identity/tree in broad/candidate.json): **35 command groups PASS**. GCC and Clang strict standard tests, direct original hostcheck, real content **199/199**, shops, real UI **32/32**, plus **eight isolated golden frames per compiler**, tooling normally/-O, converter on existing PyYAML interpreter, ShellCheck and board checks.
- Final reviewed code `c05ddce` (full identity/tree in final/candidate.json): **11 command groups PASS**. GCC/Clang standard tests and real native fixture/transport acceptance rerun, new **36 test methods normally and with -O**, legacy physical tests normally/-O, ShellCheck, board and diff checks.
- `final/unchanged-runtime.json` and both full source hash inventories demonstrate that only the new host helper and two kit Python files changed after the broad round. Existing production engine/tools bytes and build.sh are unchanged between those rounds. The new test hooks run in standard tests too.
- Original argv/cwd/environment/timestamps/exit/stdout/stderr are in each results.json; INDEX.json supplies repository-relative log links. Read the raw logs, not just this summary. Existing dependencies only. Linux dummy SDL/ASan with ASAN_OPTIONS=detect_leaks=0: **no leak-detection or Miyoo RAM claim**.

## Important distinctions

The isolated golden runs deliberately use only synthetic original content. Their underlying UI exits **2 / 34 of 36**, with exactly the missing real shop/map-travel checks; the bounded golden-only assertion requires all eight golden PASS and no other failure. Their raw output is retained. This is **golden-only PASS**, not full UI PASS; real UI32/32 is separate. No baseline was changed.

New native acceptance creates five saves using the real core/job/equip/save API, compares pre-save/readback state, independently inspects each, derives collision-valid routes from staged real maps, rejects truncated input without changing it, and refuses to overwrite a fixture directory. Draft export/revalidation remains **77 BLOCKED**. A real host ELF is refused as the ARM candidate. These intended refusal exits are preserved in aggregate native logs; they are successful negative tests, not physical PASS.

Synthetic unit tests cover artifact/runtime mismatch, stale/changed captures, invalid JSON/NaN/paths/symlinks, no-overwrite, failure preservation, wrong prices/deltas/state loss, trace/exit/version checks, invalid performance/windows/RAM, missing observations, all restart cycles, private-data exclusion, approved PNG CRC/format, public hash tampering, wrong-candidate state evidence and unreferenced failures. The complete synthetic dossier is labelled synthetic and is **not** actual device evidence. Checksums/Boolean confirmations are unsigned and cannot prove honest observations or trusted build provenance; independent human review remains mandatory.

During review, the new all-session scan exposed a no-session-export regression (two FileNotFound errors). `review-history/regression.*` retains it, `corrected.*` its correction; the final 36-method runs verify the fix. Original failures were not rewritten as PASS.

## Prepared route and test material

Using current staged content, the collision-based basic route reaches: Prontera trigger cell **156,367** -> field; field **170,23** -> Prontera; town **135,171** -> prt_in landing **131,128** -> Tool Dealer NPC **126,123** -> interior exit **134,126** -> town. Nominal warp centres can be blocked; routes aim at reachable trigger cells. Exact path/corners and schematic maps are generated privately per kit, not published as client geometry.

Fixtures: fresh, shop-ready (injured, funds/points), Novice job10, Swordman job40, Knight with Katana/Bash10, plus an explicitly truncated fresh copy. Current fixture metadata confirms potion prices from the DB and Bash10 cost **15 SP**, rather than hard-coded 8. Fixtures are accelerated controlled state, not normal progression/balance proof. Raw saves, client assets, full asset inventory and packages stay private.

## Next executor and unresolved gates

1. Yoshi's AI always starts with current-main docs/SAMENWERKING.md, then docs/PLAYTEST-AI.md and the current card/claim in #92. It reserves its own exact evidence files; shared docs/cards are integrator-only.
2. **PKG-034 BLOCKED on this Ubuntu WSL**: effective compiler, sysroot and SDL archive absent (target-preflight.json). Use the already pinned SDK host, build the frozen clean source with full RO_VERSION, record ARMv7/interpreter/NEEDED/library closure, then bind binary/ZIP/assets/runtime identities. No new SDK installed here. The ELF format gate is not instruction-set/runtime/provenance proof.
3. Appointed device AI: preflight, shops, all **3×8 camera** cases and required image/RAM gates, in its own execution window. No old binary results reused as current acceptance.
4. Yoshi: six physical phases, per-action snapshots/trace observations, corrupt-save device case, five Onion cycles and the separate extended cases/soak. Current DEV cards remain blocked. Existing visual/art/region backlog, Windows #84 and unavailable CI are not solved by this preparation.
5. Export/review/verify a results PR even if FAIL/BLOCKED; never commit raw saves/assets or silently omit failing sessions. Human reviews raw data/build receipt and actually confirms observations before acceptance.

See docs/PLAYTEST-AI.md for every command and the reusable AI prompt. The legacy checker is for historical dossiers only. All reference counts above are actual host execution; no new current CI PASS is claimed.

## Accepted integration

PR #100 is actually merged: `2468b0de1ad6228ed6156dc91438db8153a7cae4`.
The final publication head received seven extra checks; all 133 changed remote
blobs matched the reviewed local bytes. ACCEPTED.json records the review link
and scope. QA-035 is Done for host preparation; SDK/device/physical cards and
milestones are not closed. The implementation claim is released; the next AI
uses current-main SAMENWERKING -> PLAYTEST-AI and reserves PKG-034/evidence.
