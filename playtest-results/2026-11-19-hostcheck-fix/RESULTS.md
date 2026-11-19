# Hostcheck fix — direct GCC/Clang verification

Owner explicitly approved changing the hostcheck script. Only compile configuration changed: one `_DEFAULT_SOURCE` flag plus an explanatory comment. No engine/game/save code changed.

Patch tested as a read-only overlay over the combined functional candidate a6534743b013651868047fbac09f9dd679499120. Engine/data/other tools are unchanged; the exact hostcheck SHA-256 is in scope.json. The identical tested bytes are now published in PR81 and carried forward into stacked PR82.

- Bash syntax: PASS, exit 0.
- ShellCheck 0.11.0: PASS, exit 0.
- Full direct GCC hostcheck (no wrapper): PASS, exit 0.
- Full direct Clang hostcheck (no wrapper): PASS, exit 0.

Original pre-fix putenv error remains preserved in the earlier combined-candidate dossier. That historical failure is not relabelled PASS. Latest direct success supersedes it for the patched script only. Existing Linux/WSL suites, 199 content checks, shops/UI/goldens and performance results remain separate evidence for unchanged game code/assets.

Native Windows/MSYS2 compiler/runtime was unavailable; all 26 original failures are not proven explained. Windows/ARM/device acceptance and GitHub-budget statuses are not marked PASS by this fix. No main merge performed.
