# PR81/82 cleanup

New raw/audio payload is kept local and untracked; exact metadata is in local-client-inputs.json. No new raw/audio is intended in the merge diff. Fourteen maps, conversion/engine code and hostcheck fix remain unchanged. Private inputs are an explicit test precondition; no standalone complete-audio claim.

The prior dossier's RESULTS.md changed when a hostcheck-fix pointer was added. Its SHA256SUMS is now recalculated; original stdout/stderr logs are unchanged. See the new cleanup dossier for exact candidate and test evidence.
