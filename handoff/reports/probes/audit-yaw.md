# CDX-04 (`MAP-02`) — Host 16-Yaw Render & Visuele QA-Matrix

- **Omgeving**: Host (`SDL_VIDEODRIVER=dummy`, single-process sequentieel zonder CPU-concurrentie) | **Miyoo fysiek**: `NOT_RUN`
- **Dekking**: `25` maps × `16` camerastappen = **`400/400` runs PASS**
- **Host piek `draw_ms`**: `1.320 ms/frame` | **Host piek `VmHWM`**: `43956 kB` (`42.93 MiB`)

## Top-5 Zwaarste Maps op `draw_ms` (Host)

| # | Map | Max `draw_ms` (yaw) | Gem. `draw_ms` | `ground_ms` | `sprite_ms` | Sprites/f | Cells/f | Host Piek `VmHWM` |
|---:|---|---:|---:|---:|---:|---:|---:|---:|
| 1 | `mjolnir_11` | **1.320 ms** (yaw 10) | 0.946 ms | 0.332 | 0.469 | 193.4 | 209 | 43956 kB (42.93 MiB) |
| 2 | `gef_fild02` | **1.190 ms** (yaw 5) | 0.830 ms | 0.336 | 0.352 | 126.3 | 209 | 34888 kB (34.07 MiB) |
| 3 | `prt_fild00` | **1.140 ms** (yaw 9) | 0.870 ms | 0.312 | 0.428 | 224.3 | 202 | 27928 kB (27.27 MiB) |
| 4 | `prt_fild02` | **0.990 ms** (yaw 8) | 0.865 ms | 0.292 | 0.449 | 200.0 | 202 | 30444 kB (29.73 MiB) |
| 5 | `moc_fild01` | **0.940 ms** (yaw 10) | 0.787 ms | 0.325 | 0.315 | 188.4 | 209 | 27896 kB (27.24 MiB) |

## Top-5 Zwaarste Maps op Host Peak RSS (`VmHWM`)

| # | Map | Host Piek `VmHWM` | Gem. `draw_ms` | Max `draw_ms` | Monsters | Unieke yaw-frames |
|---:|---|---:|---:|---:|---:|---:|
| 1 | `mjolnir_11` | **43956 kB** (42.93 MiB) | 0.946 ms | 1.320 ms | 173 | 16/16 |
| 2 | `prt_fild04` | **41772 kB** (40.79 MiB) | 0.331 ms | 0.410 ms | 156 | 16/16 |
| 3 | `prt_fild07` | **40416 kB** (39.47 MiB) | 0.412 ms | 0.470 ms | 114 | 16/16 |
| 4 | `mjolnir_10` | **36008 kB** (35.16 MiB) | 0.537 ms | 0.710 ms | 151 | 16/16 |
| 5 | `gef_fild02` | **34888 kB** (34.07 MiB) | 0.830 ms | 1.190 ms | 110 | 16/16 |

## Volledig 25-Map Overzicht (16 Yaws per Map)

| Map | Runs | Status | Gem. `draw_ms` | Max `draw_ms` (yaw) | Host `VmHWM` (MiB) | `mapload` med (ms) | Sprites/f | Unieke frames |
|---|---:|---|---:|---:|---:|---:|---:|---:|
| `gef_fild01` | 16 | PASS | 0.550 | 0.720 (7) | 31.73 | 10.1 | 82.1 | 16/16 |
| `gef_fild02` | 16 | PASS | 0.830 | 1.190 (5) | 34.07 | 17.5 | 126.3 | 16/16 |
| `izlude` | 16 | PASS | 0.517 | 0.630 (7) | 32.04 | 8.6 | 14.2 | 16/16 |
| `izlude_in` | 16 | PASS | 0.474 | 0.660 (3) | 25.51 | 5.6 | 28.1 | 16/16 |
| `mjolnir_09` | 16 | PASS | 0.600 | 0.800 (9) | 31.83 | 4.8 | 175.2 | 16/16 |
| `mjolnir_10` | 16 | PASS | 0.537 | 0.710 (15) | 35.16 | 13.9 | 160.2 | 16/16 |
| `mjolnir_11` | 16 | PASS | 0.946 | 1.320 (10) | 42.93 | 9.7 | 193.4 | 16/16 |
| `moc_fild01` | 16 | PASS | 0.787 | 0.940 (10) | 27.24 | 5.6 | 188.4 | 16/16 |
| `prontera` | 16 | PASS | 0.557 | 0.690 (2) | 28.72 | 14.6 | 19.3 | 16/16 |
| `prt_castle` | 16 | PASS | 0.375 | 0.490 (10) | 28.29 | 8.7 | 8.8 | 16/16 |
| `prt_church` | 16 | PASS | 0.496 | 0.590 (10) | 25.66 | 4.3 | 18.8 | 16/16 |
| `prt_fild00` | 16 | PASS | 0.870 | 1.140 (9) | 27.27 | 8.1 | 224.3 | 16/16 |
| `prt_fild01` | 16 | PASS | 0.723 | 0.860 (14) | 26.74 | 6.5 | 187.5 | 16/16 |
| `prt_fild02` | 16 | PASS | 0.865 | 0.990 (8) | 29.73 | 11.2 | 200.0 | 16/16 |
| `prt_fild03` | 16 | PASS | 0.694 | 0.790 (6) | 27.35 | 6.0 | 168.3 | 16/16 |
| `prt_fild04` | 16 | PASS | 0.331 | 0.410 (6) | 40.79 | 1.8 | 157.0 | 16/16 |
| `prt_fild05` | 16 | PASS | 0.492 | 0.580 (1) | 27.36 | 4.7 | 174.4 | 16/16 |
| `prt_fild06` | 16 | PASS | 0.646 | 0.730 (2) | 27.08 | 5.2 | 182.9 | 16/16 |
| `prt_fild07` | 16 | PASS | 0.412 | 0.470 (3) | 39.47 | 2.7 | 119.6 | 16/16 |
| `prt_fild08` | 16 | PASS | 0.386 | 0.460 (14) | 27.47 | 3.0 | 143.8 | 16/16 |
| `prt_fild09` | 16 | PASS | 0.401 | 0.440 (9) | 27.17 | 2.3 | 144.0 | 16/16 |
| `prt_gld` | 16 | PASS | 0.480 | 0.540 (9) | 26.36 | 3.0 | 9.2 | 16/16 |
| `prt_in` | 16 | PASS | 0.262 | 0.280 (6) | 26.59 | 4.7 | 5.1 | 16/16 |
| `prt_maze01` | 16 | PASS | 0.680 | 0.790 (5) | 27.25 | 4.3 | 162.8 | 16/16 |
| `prt_monk` | 16 | PASS | 0.765 | 0.890 (14) | 29.73 | 4.4 | 23.5 | 16/16 |
