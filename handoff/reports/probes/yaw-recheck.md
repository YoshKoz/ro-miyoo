# CDX-04 (`MAP-02`) — Host 16-Yaw Render & Visuele QA-Matrix

- **Omgeving**: Host (`SDL_VIDEODRIVER=dummy`, single-process sequentieel zonder CPU-concurrentie) | **Miyoo fysiek**: `NOT_RUN`
- **Dekking**: `25` maps × `16` camerastappen = **`400/400` runs PASS**
- **Host piek `draw_ms`**: `1.020 ms/frame` | **Host piek `VmHWM`**: `44372 kB` (`43.33 MiB`)

## Top-5 Zwaarste Maps op `draw_ms` (Host)

| # | Map | Max `draw_ms` (yaw) | Gem. `draw_ms` | `ground_ms` | `sprite_ms` | Sprites/f | Cells/f | Host Piek `VmHWM` |
|---:|---|---:|---:|---:|---:|---:|---:|---:|
| 1 | `prt_fild00` | **1.020 ms** (yaw 7) | 0.819 ms | 0.291 | 0.394 | 224.3 | 202 | 28436 kB (27.77 MiB) |
| 2 | `mjolnir_11` | **1.020 ms** (yaw 12) | 0.802 ms | 0.277 | 0.387 | 193.4 | 209 | 44372 kB (43.33 MiB) |
| 3 | `prt_fild02` | **0.980 ms** (yaw 7) | 0.846 ms | 0.279 | 0.430 | 200.0 | 202 | 30632 kB (29.91 MiB) |
| 4 | `gef_fild02` | **0.950 ms** (yaw 7) | 0.688 ms | 0.275 | 0.279 | 126.3 | 209 | 35612 kB (34.78 MiB) |
| 5 | `prt_monk` | **0.920 ms** (yaw 14) | 0.776 ms | 0.296 | 0.351 | 23.5 | 209 | 31032 kB (30.30 MiB) |

## Top-5 Zwaarste Maps op Host Peak RSS (`VmHWM`)

| # | Map | Host Piek `VmHWM` | Gem. `draw_ms` | Max `draw_ms` | Monsters | Unieke yaw-frames |
|---:|---|---:|---:|---:|---:|---:|
| 1 | `mjolnir_11` | **44372 kB** (43.33 MiB) | 0.802 ms | 1.020 ms | 173 | 16/16 |
| 2 | `prt_fild04` | **42400 kB** (41.41 MiB) | 0.325 ms | 0.350 ms | 156 | 16/16 |
| 3 | `prt_fild07` | **41028 kB** (40.07 MiB) | 0.413 ms | 0.460 ms | 114 | 16/16 |
| 4 | `mjolnir_10` | **36788 kB** (35.93 MiB) | 0.477 ms | 0.540 ms | 151 | 16/16 |
| 5 | `gef_fild02` | **35612 kB** (34.78 MiB) | 0.688 ms | 0.950 ms | 110 | 16/16 |

## Volledig 25-Map Overzicht (16 Yaws per Map)

| Map | Runs | Status | Gem. `draw_ms` | Max `draw_ms` (yaw) | Host `VmHWM` (MiB) | `mapload` med (ms) | Sprites/f | Unieke frames |
|---|---:|---|---:|---:|---:|---:|---:|---:|
| `gef_fild01` | 16 | PASS | 0.477 | 0.600 (14) | 32.27 | 8.2 | 82.1 | 16/16 |
| `gef_fild02` | 16 | PASS | 0.688 | 0.950 (7) | 34.78 | 15.0 | 126.3 | 16/16 |
| `izlude` | 16 | PASS | 0.430 | 0.470 (14) | 32.48 | 8.1 | 14.2 | 16/16 |
| `izlude_in` | 16 | PASS | 0.408 | 0.510 (2) | 25.76 | 4.6 | 28.1 | 16/16 |
| `mjolnir_09` | 16 | PASS | 0.545 | 0.630 (7) | 32.18 | 4.0 | 175.2 | 16/16 |
| `mjolnir_10` | 16 | PASS | 0.477 | 0.540 (12) | 35.93 | 12.9 | 160.2 | 16/16 |
| `mjolnir_11` | 16 | PASS | 0.802 | 1.020 (12) | 43.33 | 7.4 | 193.4 | 16/16 |
| `moc_fild01` | 16 | PASS | 0.674 | 0.820 (3) | 27.74 | 5.3 | 188.4 | 16/16 |
| `prontera` | 16 | PASS | 0.473 | 0.550 (10) | 29.00 | 13.0 | 19.3 | 16/16 |
| `prt_castle` | 16 | PASS | 0.321 | 0.380 (10) | 28.77 | 7.7 | 8.8 | 16/16 |
| `prt_church` | 16 | PASS | 0.473 | 0.530 (7) | 25.98 | 4.0 | 18.8 | 16/16 |
| `prt_fild00` | 16 | PASS | 0.819 | 1.020 (7) | 27.77 | 7.5 | 224.3 | 16/16 |
| `prt_fild01` | 16 | PASS | 0.696 | 0.880 (15) | 27.39 | 6.4 | 187.5 | 16/16 |
| `prt_fild02` | 16 | PASS | 0.846 | 0.980 (7) | 29.91 | 10.9 | 200.0 | 16/16 |
| `prt_fild03` | 16 | PASS | 0.667 | 0.770 (15) | 28.01 | 6.1 | 168.3 | 16/16 |
| `prt_fild04` | 16 | PASS | 0.325 | 0.350 (3) | 41.41 | 1.8 | 157.0 | 16/16 |
| `prt_fild05` | 16 | PASS | 0.487 | 0.580 (1) | 27.80 | 4.6 | 174.4 | 16/16 |
| `prt_fild06` | 16 | PASS | 0.622 | 0.700 (15) | 27.48 | 5.2 | 182.9 | 16/16 |
| `prt_fild07` | 16 | PASS | 0.413 | 0.460 (3) | 40.07 | 2.7 | 119.6 | 16/16 |
| `prt_fild08` | 16 | PASS | 0.379 | 0.420 (13) | 27.67 | 3.0 | 143.8 | 16/16 |
| `prt_fild09` | 16 | PASS | 0.405 | 0.460 (15) | 27.69 | 2.2 | 144.0 | 16/16 |
| `prt_gld` | 16 | PASS | 0.479 | 0.540 (2) | 27.28 | 3.1 | 9.2 | 16/16 |
| `prt_in` | 16 | PASS | 0.261 | 0.290 (1) | 27.16 | 4.7 | 5.1 | 16/16 |
| `prt_maze01` | 16 | PASS | 0.688 | 0.780 (2) | 27.48 | 4.7 | 162.8 | 16/16 |
| `prt_monk` | 16 | PASS | 0.776 | 0.920 (14) | 30.30 | 5.0 | 23.5 | 16/16 |
