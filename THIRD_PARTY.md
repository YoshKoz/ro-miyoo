# Dependencies and game data

The project uses GPL-3.0; see [LICENSE](LICENSE). Combat formulas and game data are based on rAthena's pre-renewal implementation. [sources.md](docs/sources.md) records the source commit, files and formulas, including what has not been ported.

## Included source

| Component | Location | License |
|---|---|---|
| stb_image v2.31 | `engine/third_party/stb_image.h` | MIT or public domain, as stated in its header |
| Engine and tools | `engine/`, `tools/` | Project GPL-3.0 license; rAthena attribution and source references are in `docs/sources.md` |

## Build and runtime dependencies

These are supplied outside the repository. Some are linked into the program; others are copied into the app package by `build.sh`.

| Component | Recorded version or source | License information recorded here |
|---|---|---|
| SDL2 Miyoo port | steward-fu/sdl2 at `0631abc8` | SDL2 uses zlib; separate changes in the port have not been checked |
| SDL2_image / SDL2_mixer / SDL2_ttf | 2.8.1 / 2.6.3 / 2.20.2 | zlib; the mixer build also uses dr_mp3 and stb_vorbis |
| json-c | 0.15 | MIT |
| FreeType, libpng and zlib | Toolchain sysroot | FreeType License/GPLv2, libpng license and zlib license respectively |
| SwiftShader EGL/GLES libraries | steward-fu prebuilt files | Upstream SwiftShader uses Apache-2.0; the exact prebuilt binaries have not been traced |
| SigmaStar MI libraries | Miyoo SDK and device firmware | Vendor terms have not been recorded; runtime copies come from the device |
| ARM toolchain | See `BUILD.md` and `docs/sources.md` | The original GCC 8.3 archive's origin and full license inventory are not recorded |
| Liberation Sans | System font copied during asset staging | SIL Open Font License 1.1; `FONT` can select another font |
| `extract-grf.mjs` | User-supplied external tool | Authorship and license are not recorded here |

The game draws in software. EGL/GLES libraries remain SDL link dependencies and may still be packaged. Their presence does not mean the game uses the old OpenGL renderer.

## Ragnarok assets

Ragnarok Online artwork, maps, music and sounds belong to their respective rights holders. Supply your own client data for conversion. The repository's ignore rules exclude the GRF, extracted files, converted assets and build output; those files are not part of the source package.

Do not add client data or converted assets to source commits. The conversion tools and package scripts are included; the required `extract-grf.mjs` is not. Music is copied from a separate client BGM directory.

The converter references roBrowser's format descriptions. Detailed format citations are still incomplete; those gaps are listed in [sources.md](docs/sources.md). This inventory also leaves the external binaries and tools with unknown origins marked above, rather than assigning them an assumed license.
