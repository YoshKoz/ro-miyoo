## What changed and why

## Evidence (label each: host / device / not run)
- [ ] `./build.sh test` (CI runs it)
- [ ] `bash tools/hostcheck.sh` (synthetic real-UI integration; no client assets)
- [ ] `content` / `ui` (host, needs local converted assets)
- [ ] Device run, if any: binary sha256, save used, log path

## Rules
- [ ] User-provided `data.grf` and all extracted, converted or corrected game
      data remain local and outside Git
- [ ] No copyrighted game data, asset patches, personal saves, credentials or
      secrets included
- [ ] `tools/check_asset_storage.py` and `tools/check_doc_policy.py` pass
- [ ] Any changed release package passes `tools/release_guard.py`; public release
      still needs separate owner approval
- [ ] Local asset-set ID before / after: `...` / `...` (or `NOT RUN` / `BLOCKED`)
- [ ] Conflicts involving local map corrections are listed; do not attach or
      commit their payloads
- [ ] Evidence provided or explicitly marked NOT RUN / BLOCKED with reason
