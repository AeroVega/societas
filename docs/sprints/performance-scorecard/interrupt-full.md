# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 day/s | 2.88 → 2.57 | -0.31 | -10.9 | 0.49 → 0.30 | 346.8 → 389.1 | 4.3 → 3.7 | 6.0 → 5.3 | 522.6 → 366.3 | n/a | 1 / 523 → 1 / 366 | 1 / 523 → 1 / 366 | 1 / 523 → 1 / 366 | PASS |
| 1 month/s | 2.79 → 2.83 | +0.04 | +1.5 | 0.29 → 0.56 | 358.3 → 353.2 | 4.5 → 4.6 | 6.6 → 6.0 | 14.5 → 13.0 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| 1 year/s | 2.71 → 2.69 | -0.02 | -0.8 | 0.48 → 0.42 | 369.1 → 372.2 | 4.5 → 4.6 | 6.8 → 6.2 | 15.0 → 13.9 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 10 years/s | 2.54 → 2.36 | -0.19 | -7.3 | 0.27 → 0.22 | 393.0 → 423.9 | 4.1 → 4.0 | 6.2 → 5.6 | 13.2 → 12.8 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1,000 years/s | 2.41 → 2.42 | +0.01 | +0.3 | 0.19 → 0.47 | 414.7 → 413.4 | 3.8 → 3.9 | 5.3 → 5.4 | 13.3 → 20.6 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 million years/s | 3.04 → 3.36 | +0.32 | +10.4 | 0.29 → 0.65 | 328.6 → 297.8 | 5.8 → 5.8 | 8.6 → 9.3 | 14.8 → 15.4 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| 1 month/s, sculpting | 2.99 → 3.46 | +0.47 | +15.7 | 0.35 → 0.75 | 334.0 → 288.7 | 5.2 → 6.3 | 7.9 → 9.9 | 20.8 → 16.5 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| 1 month/s, sculpting with undo | 2.95 → 2.87 | -0.08 | -2.7 | 0.11 → 0.43 | 339.2 → 348.6 | 5.3 → 5.2 | 8.0 → 8.5 | 15.5 → 14.9 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 100,000 years/s, a volcanic age | 2.69 → 3.22 | +0.53 | +19.7 | 0.17 → 0.37 | 371.7 → 310.4 | 4.0 → 5.3 | 6.3 → 7.5 | 294.7 → 28.7 | n/a | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | FAIL |
| 1 million years/s, volcanic ages | 2.63 → 3.35 | +0.72 | +27.3 | 0.46 → 0.55 | 379.6 → 298.1 | 3.5 → 5.5 | 8.0 → 9.4 | 313.7 → 25.3 | n/a | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | REVIEW |
| 1 month/s, comets | 2.91 → 3.02 | +0.11 | +3.8 | 0.61 → 0.26 | 343.2 → 330.8 | 4.8 → 5.4 | 8.2 → 7.8 | 315.2 → 34.3 | n/a | 1 / 315 → 1 / 34 | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | REVIEW |
| Part 2, 1 season/s, homeland | 6.22 → 14.33 | +8.10 | +130.2 | 1.97 → 1.07 | 160.7 → 69.8 | 9.9 → 18.4 | 21.9 → 33.9 | 1828.2 → 1899.1 | 0.35 → 0.35 | 3 / 1913 → 6 / 2142 | 2 / 1880 → 2 / 2003 | 1 / 1828 → 1 / 1899 | FAIL |
| Part 2, 1 year/s, homeland | 4.50 → 12.54 | +8.03 | +178.4 | 1.33 → 2.18 | 222.1 → 79.8 | 10.1 → 20.7 | 17.7 → 32.9 | 46.5 → 41.8 | 0.89 → 0.81 | 2 / 85 → 6 / 212 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 3 years/s, homeland | 4.98 → 12.91 | +7.93 | +159.4 | 1.67 → 1.01 | 200.9 → 77.4 | 12.4 → 25.6 | 22.8 → 32.5 | 47.1 → 49.5 | 2.23 → 2.08 | 3 / 130 → 6 / 245 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 10 years/s, homeland | 6.11 → 13.36 | +7.25 | +118.7 | 1.83 → 0.32 | 163.7 → 74.8 | 17.4 → 26.1 | 32.1 → 43.6 | 86.1 → 83.5 | 3.86 → 3.88 | 12 / 683 → 13 / 676 | 5 / 438 → 5 / 357 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, homeland | 4.17 → 10.94 | +6.77 | +162.1 | 1.66 → 2.32 | 239.6 → 91.4 | 8.8 → 19.9 | 21.2 → 28.9 | 54.5 → 52.3 | 4.33 → 3.66 | 4 / 162 → 4 / 176 | 1 / 54 → 1 / 52 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, planet view | 3.14 → 3.12 | -0.02 | -0.7 | 0.78 → 0.95 | 318.4 → 320.6 | 4.2 → 5.0 | 16.9 → 16.3 | 23.7 → 23.4 | 5.50 → 4.00 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 12.72 → 12.40 | -0.32 | -2.5 | 1.93 → 2.68 | 78.6 → 80.7 | 24.2 → 24.6 | 33.3 → 34.0 | 40.4 → 45.1 | 0.93 → 0.97 | 7 / 252 → 9 / 339 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 10.71 → 11.53 | +0.83 | +7.7 | 2.22 → 2.29 | 93.4 → 86.7 | 19.7 → 21.2 | 29.7 → 28.6 | 43.0 → 51.1 | 0.86 → 0.82 | 3 / 115 → 3 / 128 | 0 / 0 → 1 / 51 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.84 → 11.96 | +4.12 | +52.6 | 2.46 → 2.39 | 127.5 → 83.6 | 12.6 → 21.6 | 21.7 → 33.5 | 38.5 → 52.5 | 0.94 → 0.82 | 1 / 38 → 7 / 270 | 0 / 0 → 1 / 52 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 9.76 → 10.61 | +0.85 | +8.7 | 1.95 → 3.09 | 102.4 → 94.2 | 18.4 → 19.2 | 26.1 → 29.8 | 86.7 → 63.8 | 0.90 → 0.80 | 3 / 185 → 3 / 177 | 1 / 88 → 1 / 65 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.96 → 12.48 | +4.52 | +56.8 | 6.19 → 2.42 | 125.6 → 80.1 | 14.8 → 23.7 | 29.0 → 31.9 | 225.4 → 66.8 | 0.92 → 0.82 | 4 / 319 → 6 / 449 | 2 / 283 → 3 / 178 | 1 / 225 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 7.01 → 12.67 | +5.65 | +80.6 | 3.41 → 1.83 | 142.6 → 78.9 | 13.7 → 24.1 | 27.2 → 39.6 | 200.9 → 165.5 | 0.85 → 0.87 | 8 / 703 → 11 / 923 | 5 / 600 → 6 / 699 | 2 / 354 → 5 / 636 | REVIEW |
| Part 2, 1 year/s, village streets | 15.49 → 19.15 | +3.66 | +23.6 | 3.25 → 3.87 | 64.6 → 52.2 | 28.1 → 32.4 | 38.6 → 40.6 | 68.0 → 65.2 | 0.92 → 0.81 | 13 / 533 → 18 / 687 | 2 / 121 → 1 / 65 | 0 / 0 → 0 / 0 | REVIEW |

| Simulation | ms/year | Δ ms | Δ % | SD ms | Years/s | Snapshot ms | Result |
|---|---:|---:|---:|---:|---:|---:|---|
| seed1_y550 full | 118.79 → 130.94 | +12.15 | +10.2 | 19.04 → 36.88 | 8.42 → 7.64 | 1.23 → 1.70 | REVIEW |
| seed1_y950 full | 290.26 → 195.12 | -95.14 | -32.8 | 59.67 → 21.54 | 3.45 → 5.12 | 8.09 → 12.38 | REVIEW |
| seed1_y1300 full | 347.52 → 266.21 | -81.31 | -23.4 | 80.74 → 38.24 | 2.88 → 3.76 | 7.66 → 7.90 | REVIEW |

## Checks needing attention

- 1 month/s — REVIEW (avg_frame_ms)
- 1 million years/s — REVIEW (avg_frame_ms, p95_frame_ms)
- 1 month/s, sculpting — REVIEW (avg_frame_ms, p95_frame_ms, p99_frame_ms, variable drags)
- 100,000 years/s, a volcanic age — FAIL (avg_frame_ms, p95_frame_ms)
- 1 million years/s, volcanic ages — REVIEW (avg_frame_ms, p95_frame_ms)
- 1 month/s, comets — REVIEW (avg_frame_ms, p95_frame_ms)
- Part 2, 1 season/s, homeland — FAIL (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, homeland — FAIL (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 3 years/s, homeland — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 10 years/s, homeland — FAIL (avg_frame_ms, ms_over_100, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 30 years/s, homeland — FAIL (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 30 years/s, planet view — REVIEW (avg_frame_ms, p95_frame_ms, years_per_second)
- Part 2, 1 year/s, rain armed — REVIEW (avg_frame_ms, ms_over_33)
- Part 2, 1 year/s, river tool armed — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 1 year/s, close-up — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, regional — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 1 year/s, zoom from orbit to the land and back — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 1 year/s, planetwide flight — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, village streets — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms, years_per_second)
- seed1_y550 full — REVIEW (ms_per_year)
- seed1_y950 full — REVIEW (ms_per_year, snapshot_ms)
- seed1_y1300 full — REVIEW (ms_per_year, snapshot_ms)
- Distinct late-game saves across four camera replays — 4 → 1. Expected one per build.
