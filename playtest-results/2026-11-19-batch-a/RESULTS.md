# Batch A — five completed scanner work packages

Reservation: issue #89. Base #88 at 3c4c108202c092008da9d2036d576b01cb43e91b. QA-019 deduplicates overlapping/symlink-resolved spawn paths; QA-020 reports missing/empty spawn input as BLOCKED/77; QA-021 rejects conflicting selectors and empty --maps; QA-022 preserves # and escaped quotes inside quoted DB names; QA-023 reports an explicitly selected missing DB as BLOCKED/77 while keeping omitted optional DB behaviour.

Each defect had a failing original regression before the sequential fix, then a focused PASS. Final scanner tests: 12/12 normal and -O. GCC/Clang standard host suites -Werror PASS. Board check PASS. Those collection suites overlap and are not additive unique game-test counts.

No engine/gameplay/asset content changed. Existing private data/repos and model configs untouched. Mutation/evidence from #88 remains separate. Expected RED before implementation is not a current failure. Actual argv/cwd/env/times/exitcodes/logs retained. Five cards remain review until owner-authorized merge; no premature done claim. User explicitly authorized independent review and merging after this batch.

Independent pre-merge review additionally reproduced special filesystem inputs being treated as an empty successful scan. QA-020 now rejects non-file/non-directory inputs; FIFO regression added and normal/-O/GCC/Clang/board verification repeated PASS. This is within the same five packages, not counted as a sixth.
