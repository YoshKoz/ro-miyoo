# Third-party code, assets and IP notes

This is a best-effort inventory from the repo contents and `docs/sources.md`. **It is not legal advice and nothing here is confirmed by a lawyer.** AI-assisted code is not assumed free of third-party restrictions.

## In the repository
| Item | Where | License | Note |
|---|---|---|---|
| stb_image v2.31 | `engine/third_party/stb_image.h` | MIT or public domain (dual, per file header) | Copyright Sean Barrett; header intact. |
| GPLv3 text | `LICENSE` | GPLv3 | Added by the author in commit `fa9a714`. Not added during review prep. Owner should confirm GPLv3 is really intended for a private, unreleased project. |

## Referenced, not in repo (needed to build/run)
| Item | License (as known) | Note |
|---|---|---|
| steward-fu/sdl2 (SDL2 Miyoo port) @ `0631abc8` | SDL2 is zlib; the port's own terms not checked | Statically linked into the shipped binary. |
| SDL2_image 2.8.1, SDL2_mixer 2.6.3, SDL2_ttf 2.20.2 | zlib | Mixer bundles dr_mp3 and stb_vorbis. |
| json-c 0.15 | MIT | Required by the SDL2 port. |
| FreeType, libpng, zlib (device sysroot) | FreeType License/GPLv2, libpng, zlib | Copied from the toolchain sysroot into the app package. |
| SwiftShader `libEGL.so`/`libGLESv2.so` (from steward-fu prebuilt) | Apache-2.0 (upstream SwiftShader; this build not verified) | **Shipped inside `ROMiyoo.zip`** per `build.sh`; redistribution terms must be checked. |
| MI GFX SDK libs `libmi_*.so` (SigmaStar vendor) | Proprietary, unknown | Link-time only; device provides runtime copies. |
| Miyoo cross toolchain tarball | Unknown origin | Not recorded in repo. |
| Liberation Sans font | SIL OFL 1.1 | Copied into the package by `build.sh assets`. |
| `extract-grf.mjs` | Unknown | Authorship and licence unknown; decrypts Gravity's custom GRF encryption. Not committed. |

## Restricted content
- **Gravity / Ragnarok Online** is a trademark and copyrighted work of Gravity Co., Ltd. `data.grf` (4.8 GB), extracted sprites/maps, converted atlases (`data/`, `assets/`, `build/`, `*.png`, `*.spr`, etc.) are **excluded** via `.gitignore` and are not in git history (checked: largest blob in history is `stb_image.h`).
- Monster names and stats in `core.c` (Poring, Lunatic, Fabre; HP/ATK/EXP values) mirror RO game data. Game mechanics/numbers are generally not copyrightable, but names are Gravity trademarks and the project title/README use the RO name. Owner should decide on naming before any public release.
- README says formulas are ported from **rAthena (GPL-3)**. Per `core.h`, the current formulas are placeholders, so no rAthena code appears to be present yet. When ported, keep attribution and GPL-3 compliance; `docs/sources.md` is the place to cite file+function.
- Format knowledge cites roBrowser (`ro_convert.py` header). Its licence was not checked; confirm no code was copied.
