# Clean integrated candidate — verified before publication

The source/document candidate tree is `ed2ad7e417df1653b390644faad5b6d1cf892327`. This new PR has a single parent on current main rather than the old asset-bearing PR histories. No history rewrite or local asset deletion was used. Old branches/objects are retained; this is not an erasure from GitHub storage.

- 158 newly added raw client inputs plus all 19 newly added audio payloads (4 MP3, 15 WAV) excluded from the Git tip. No new raw/audio relative to main allowed.
- All 177 files preserved locally in a separate private input pack and ignored in the new checkout. Manifest contains metadata only.
- Positive checks: GCC/Clang strict suites (including 6 decor tests), ShellCheck, fresh assets staging, 14-map content 199/199, shops, UI, goldens and direct GCC/Clang hostchecks PASS. Exactly 10 collection/control commands in executions.json; do not sum overlapping suite assertion counts.
- The tests used explicitly supplied private runtime audio. A bare Git checkout does not contain complete 14-map audio. The new checker reports missing runtime inputs as BLOCKED/77, corruption as FAIL, verified inputs as PASS. Three fixture tests passed, including negative cases. No assertions were weakened to hide missing assets.
- Old dossier SHA256SUMS corrected; original test log bytes unchanged. Historical host-performance evidence applies only to the prior setup; it is not silently reclassified as new device/audio evidence.
- No game logic, save format or rendering algorithm changed by cleanup. Local original repositories retained.

Native Windows/MSYS2 remains unavailable; ARM/device acceptance deferred/not proved. Actions budget statuses are not local PASS. Owner review required. This PR is not automatically merged.
