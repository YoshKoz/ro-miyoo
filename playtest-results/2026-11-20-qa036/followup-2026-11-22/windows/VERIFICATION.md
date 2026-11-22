# QA-036 — bestaand Windows-savebewijs koppelen aan main

[PR #105](https://github.com/YoshKoz/ro-miyoo/pull/105) rapporteert
een native Windows 11-run op `041195e07b710f0ccd9bd3bb1c145ba57c854827`,
met MSYS2 UCRT64 GCC 16.2.0 (Rev7) en `-std=c99 -O2 -Wall -Wextra -Werror`.
De gebruikte headless suite rapporteerde ALL TESTS PASSED. De oude
vergelijkingsbuild `d14090a` rapporteerde 28 fouten.

Op 22 november heb ik GitHub-main `0634a05413d79e7f2c83c50fc5e7be3aad8df490`
opgehaald en gecontroleerd dat de geteste fix daarin zit. De vijf betrokken
bronbestanden en projectheaders hebben op beide commits identieke Git-blobs.
De [vergelijkingslog](source-comparison.log) bevat beide commits, de hashes
en de exitcodes.

| Controle | Build | Uitkomst |
| --- | --- | --- |
| Historische Windows-headless suite | `041195e` | PASS, gerapporteerd in PR #105 |
| Identiteit van alle projectspecifieke inputs voor die headless suite | `041195e` en `0634a05` | PASS, vijf identieke blobs |
| Nieuwe native Windows-run | `0634a05` | NOT RUN, geen bestaande bruikbare Windows C-toolchain gevonden in deze omgeving |
| Windows-game/HUD als geheel | `0634a05` | NOT RUN, buiten het bereik van de headless suite |
| Fysieke Miyoo-test | `0634a05` | NOT RUN |

Het historische resultaat is toepasbaar als bewijs voor de ongewijzigde
Windows-savecode en regressietest. Er is geen nieuwe Windows-binary gebouwd.
