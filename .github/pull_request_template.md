## What changed and why

## Evidence (label each: host / device / not run)
- [ ] `./build.sh test` (CI runs it)
- [ ] `bash tools/hostcheck.sh` (synthetic real-UI integration; no client assets)
- [ ] `content` / `ui` (host, needs local converted assets)
- [ ] Device run, if any: binary sha256, save used, log path

## Rules
- [ ] `data.grf` remains local, unchanged and outside Git
- [ ] Asset changes use an approved storage location and pass size/hash/version checks
- [ ] No personal saves, credentials or secrets included
- [ ] No unintended public distribution; repository visibility checked if assets are included
- [ ] Asset set ID before / after: `...` / `...` (or `NOT RUN` / `BLOCKED`)
- [ ] Changed map/asset files preserve existing unique corrections; conflicts listed
- [ ] Evidence provided or explicitly marked NOT RUN / BLOCKED with reason
