# PKG-034 — actual local WSL SDK and ARM package

Evidence: host setup, native tests, real cross compilation/linking and **ARM ISA execution under QEMU**. No Miyoo deployment/start, graphics/audio/FPS/RAM or physical acceptance. Source identities for each stage are in its candidate.json/results.json; the final code candidate is recorded in CANDIDATE.json.

## Final acceptance

**23 final command groups PASS** on the clean code candidate:
- GCC/Clang strict native standard tests and direct original hostcheck.
- Real converted-content199/199, shops, real UI32/32 and separately eight synthetic goldens. Golden-only retains original raw UI exit2/34of36, with only missing real shop/travel checks; not a full UI PASS. Real UI is separate. No baselines modified.
- **16 SDK bootstrap/configuration test methods normally/-O**, **five package writer methods normally/-O**, and existing input pin/refusal suite. No new Python packages needed.
- The **five actual static ARM engine suites under qemu-arm -cpu cortex-a7: 522 checks** (65+138+50+160+109). Explicit ARM_CORE_ONLY skips the legacy SDL shim; no graphics/backend/physical proof claimed.
- Current game cross-compiles with **-Werror**, is ELF32 ARM/EABI5 hard-float/ARMv7, requests `/lib/ld-linux-armhf.so.3`; actual readelf attributes and NEEDED retained. Every bundled runtime ELF was also checked to be ARM32; closure passes. CANDIDATE.json identifies binary, ZIP and libraries.
- The actual ARM ZIP binds successfully to a newly generated native playtest kit; all **3429 asset names and bytes** match, runtime app identity matches, and preparing a new-character session leaves the app unchanged. Physical observations remain NOT RUN/BLOCKED, not auto-filled.

Full argv/cwd/selected environment/start/end/exit/stdout/stderr in accepted-tests/results.json and relative INDEX.json. Earlier final-tests has 19 PASS before the ARM-runner/ZIP follow-up; arm-and-binding preserves the actual ZIP failure and an unrelated ShellCheck invocation omission, not relabelled as success. Final input set is rechecked by the complete 23-group run. Existing production C engine bytes are unchanged.

## Installed environment / provenance

User prefix `/home/g14-user1/toolchains/ro-miyoo/20261120`, activate `env.sh` in the same terminal command/session used for cross builds. Active SDL is `sdlc-final`. Native CC/PATH/startup files remain unchanged. No Docker installed. BUILD.md has fresh-host install, plan, verify and daily commands; AGENTS.md requires relevant ARM/SDK checks for reviews.

Official steward-fu mini_toolchain-v1.0 asset213339579, 750803758 bytes,
SHA256 `8addff71be4b015a4e1aef51e43635e50978d558a1675f5b1664124e8437d071`.
Actual GCC8.2.1 arm-rel-8.23 backend SHA256 is pinned in miyoo-sdk-lock.json. The old asset has **no publisher digest/signature**; this lock records bytes fetched from the official HTTPS URL, not independent publisher authentication. This differs from the historical GCC8.3/278MB archive; do not conflate them.

SDL commit0631abc8 and json-c commit9021cdcd match existing pins; all three SDL archive SHA-256 checks match. Bootstrap refuses existing roots, bad download bytes, archive traversal/special files/unknown escaping links and stale locks. The SDK's 41 known absolute /opt/target-sysroot links are rebased only within the private SDK. The vendor Buildroot compiler wrapper hardcodes /opt/prebuilt; our audited wrappers call the real official GCC with explicit sysroot/BFD and ARM defaults. Explicit CPU flags are respected. Bundled CMake3.16.9 is used only in cross-build subprocesses.

Host package changes: five necessary autotools packages plus three qemu-user/base dependencies; **zero upgrades/removals**. qemu-user-binfmt recommendation excluded. Apt plans/outputs retained. No Cline/Ollama/Qwen/GPT-OSS configuration or original Windows/primary WSL repository changed. New outputs are in own worktrees/user SDK prefix only.

## Retained failures / actual fixes

- The first archive inspection correctly stopped at absolute links. A partial extraction stopped at an additional target-sysroot iptables link; retained privately. No broad permissive extractor was used. The final whitelist/data-filter relocation handles only known internal targets, with full relocation record. No system /opt paths changed.
- The first apt-plan guard mistook architecture `[amd64]` for an upgrade; it stopped before installation. Corrected plan parsing then installed exactly five new build packages. Original stdout preserved; no removal/upgrade occurred.
- Initial SDL build linked successfully but had redundant -march/-mcpu warnings from the first wrappers. A fresh second source/prefix build after respecting explicit CPU flags succeeds without those conflicts. Original source/build retained. Final upstream warnings about obsolete autoconf macros, `_THIS` redefinition, optional doxygen and unused CMake options remain in raw stderr; not hidden or claimed warning-free. Project ARM compilation itself passes -Werror.
- The real ZIP/kit integration found **37 Korean filenames** misdecoded because Linux Info-ZIP emitted UTF-8 bytes without bit11; even -UN=UTF8 reproduces this. Asset bytes were identical. New tools/package_zip.py uses Python's ZIP writer to set correct UTF-8 flags while preserving modes/directories; no asset renaming/checker weakening. Unicode/byte/mode roundtrip and refusal tests pass, then the actual 3429-asset package binding passes.
- One follow-up ShellCheck invocation omitted pins.sh and correctly returned SC1091; final invocation supplies it (no suppression/bypass).

## Artifact/privacy and next owner

The ~142MiB ZIP, complete assets/font inventory, accelerated saves and route geometry remain **private**, not in Git. CANDIDATE.json exposes only source/package/binary/runtime identities and code/build logs. Original staged assets are preserved. The SDK bootstrap is repeatable; `.a` mtimes mean archive hashes identify an installation, not bitwise reproducibility of independent builds.

After accepted merge, regenerate the current-main package/kit and record that exact receipt in the final handoff; no old binary silently becomes current. Yoshi's AI reads current main SAMENWERKING -> PLAYTEST-AI and reserves its own evidence. Use the named binary/ZIP and private kit, run designated device preflight/shops/24 camera cases, then Yoshi's six physical phases, corrupt-save case and five Onion cycles. SDK readiness does not close QA-001/002/003, ENG-012 or DEV-004/005/006. No device operation in this task.

## Accepted integration

PR #102 is actually merged: `51449bfb6a57ff56a03128a76c9b15a425d9c3c6`.
All 203 changed remote blobs match reviewed local files. ACCEPTED.json links the
exact review and records scope. PKG-034 is Done for SDK/host/ARM-ISA preparation;
no physical/device card or milestone closed. The source claim is released.
After status integration, a private current-main package/kit with its exact new
source identity is generated and linked in issue #92; do not silently mix it
with this earlier named candidate. Installed SDK inputs remain the same.
