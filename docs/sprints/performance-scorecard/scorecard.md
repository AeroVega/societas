# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 day/s | 2.88 → 2.33 | -0.55 | -19.2 | 0.49 → 0.16 | 346.8 → 429.2 | 4.3 → 2.9 | 6.0 → 4.2 | 522.6 → 432.2 | n/a | 1 / 523 → 1 / 432 | 1 / 523 → 1 / 432 | 1 / 523 → 1 / 432 | PASS |
| 1 month/s | 2.79 → 1.99 | -0.80 | -28.8 | 0.29 → 0.24 | 358.3 → 503.1 | 4.5 → 2.6 | 6.6 → 4.3 | 14.5 → 11.9 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 year/s | 2.71 → 1.95 | -0.76 | -28.1 | 0.48 → 0.29 | 369.1 → 513.5 | 4.5 → 2.6 | 6.8 → 4.3 | 15.0 → 12.1 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 10 years/s | 2.54 → 1.98 | -0.56 | -22.1 | 0.27 → 0.27 | 393.0 → 504.8 | 4.1 → 2.7 | 6.2 → 4.5 | 13.2 → 12.4 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1,000 years/s | 2.41 → 1.96 | -0.45 | -18.7 | 0.19 → 0.26 | 414.7 → 510.3 | 3.8 → 2.6 | 5.3 → 3.9 | 13.3 → 12.3 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 million years/s | 3.04 → 2.35 | -0.69 | -22.6 | 0.29 → 0.52 | 328.6 → 424.8 | 5.8 → 3.6 | 8.6 → 6.8 | 14.8 → 17.5 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 month/s, sculpting | 2.99 → 2.37 | -0.62 | -20.8 | 0.35 → 0.49 | 334.0 → 421.6 | 5.2 → 3.8 | 7.9 → 6.2 | 20.8 → 15.9 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| 1 month/s, sculpting with undo | 2.95 → 3.00 | +0.05 | +1.8 | 0.11 → 0.37 | 339.2 → 333.3 | 5.3 → 5.1 | 8.0 → 8.7 | 15.5 → 17.1 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| 100,000 years/s, a volcanic age | 2.69 → 2.42 | -0.27 | -10.0 | 0.17 → 0.17 | 371.7 → 413.1 | 4.0 → 3.5 | 6.3 → 5.4 | 294.7 → 25.7 | n/a | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | PASS |
| 1 million years/s, volcanic ages | 2.63 → 2.34 | -0.29 | -11.0 | 0.46 → 0.17 | 379.6 → 426.6 | 3.5 → 2.9 | 8.0 → 7.0 | 313.7 → 15.8 | n/a | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | PASS |
| 1 month/s, comets | 2.91 → 2.35 | -0.56 | -19.3 | 0.61 → 0.30 | 343.2 → 425.1 | 4.8 → 3.4 | 8.2 → 5.8 | 315.2 → 30.5 | n/a | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | REVIEW |
| Part 2, 1 season/s, homeland | 6.22 → 7.89 | +1.66 | +26.7 | 1.97 → 0.96 | 160.7 → 126.8 | 9.9 → 11.7 | 21.9 → 17.9 | 1828.2 → 1504.0 | 0.35 → 0.36 | 3 / 1913 → 2 / 1548 | 2 / 1880 → 1 / 1504 | 1 / 1828 → 1 / 1504 | REVIEW |
| Part 2, 1 year/s, homeland | 4.50 → 6.12 | +1.62 | +36.0 | 1.33 → 0.59 | 222.1 → 163.3 | 10.1 → 9.7 | 17.7 → 16.9 | 46.5 → 50.6 | 0.89 → 0.92 | 2 / 85 → 2 / 94 | 0 / 0 → 1 / 51 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 3 years/s, homeland | 4.98 → 8.87 | +3.89 | +78.1 | 1.67 → 1.62 | 200.9 → 112.8 | 12.4 → 17.4 | 22.8 → 22.2 | 47.1 → 57.6 | 2.23 → 2.41 | 3 / 130 → 2 / 95 | 0 / 0 → 1 / 58 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 10 years/s, homeland | 6.11 → 12.14 | +6.04 | +98.8 | 1.83 → 1.32 | 163.7 → 82.3 | 17.4 → 22.5 | 32.1 → 45.6 | 86.1 → 71.4 | 3.86 → 4.55 | 12 / 683 → 11 / 553 | 5 / 438 → 6 / 343 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, homeland | 4.17 → 6.68 | +2.51 | +60.0 | 1.66 → 0.27 | 239.6 → 149.7 | 8.8 → 11.1 | 21.2 → 21.1 | 54.5 → 51.7 | 4.33 → 4.83 | 4 / 162 → 2 / 96 | 1 / 54 → 1 / 52 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, planet view | 3.14 → 2.86 | -0.28 | -8.9 | 0.78 → 0.10 | 318.4 → 349.4 | 4.2 → 3.3 | 16.9 → 10.6 | 23.7 → 23.4 | 5.50 → 4.50 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 12.72 → 8.87 | -3.85 | -30.2 | 1.93 → 2.59 | 78.6 → 112.7 | 24.2 → 16.6 | 33.3 → 22.7 | 40.4 → 49.2 | 0.93 → 1.09 | 7 / 252 → 3 / 140 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 10.71 → 7.26 | -3.45 | -32.2 | 2.22 → 3.04 | 93.4 → 137.7 | 19.7 → 14.1 | 29.7 → 22.7 | 43.0 → 36.9 | 0.86 → 0.89 | 3 / 115 → 1 / 37 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.84 → 8.26 | +0.42 | +5.3 | 2.46 → 2.85 | 127.5 → 121.1 | 12.6 → 14.8 | 21.7 → 26.0 | 38.5 → 69.6 | 0.94 → 0.87 | 1 / 38 → 5 / 235 | 0 / 0 → 1 / 78 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 9.76 → 7.94 | -1.83 | -18.7 | 1.95 → 3.45 | 102.4 → 126.0 | 18.4 → 14.9 | 26.1 → 24.8 | 86.7 → 84.8 | 0.90 → 0.87 | 3 / 185 → 3 / 167 | 1 / 88 → 2 / 122 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.96 → 10.06 | +2.10 | +26.4 | 6.19 → 2.31 | 125.6 → 99.4 | 14.8 → 20.7 | 29.0 → 32.6 | 225.4 → 261.8 | 0.92 → 0.87 | 4 / 319 → 7 / 632 | 2 / 283 → 2 / 334 | 1 / 225 → 1 / 262 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 7.01 → 10.46 | +3.45 | +49.2 | 3.41 → 1.19 | 142.6 → 95.6 | 13.7 → 19.3 | 27.2 → 32.3 | 200.9 → 150.5 | 0.85 → 0.85 | 8 / 703 → 6 / 565 | 5 / 600 → 5 / 531 | 2 / 354 → 2 / 285 | REVIEW |
| Part 2, 1 year/s, village streets | 15.49 → 14.63 | -0.86 | -5.5 | 3.25 → 0.57 | 64.6 → 68.3 | 28.1 → 25.5 | 38.6 → 33.8 | 68.0 → 60.3 | 0.92 → 0.87 | 13 / 533 → 7 / 260 | 2 / 121 → 1 / 79 | 0 / 0 → 0 / 0 | REVIEW |

| Simulation | ms/year | Δ ms | Δ % | SD ms | Years/s | Snapshot ms | Result |
|---|---:|---:|---:|---:|---:|---:|---|
| seed1_y550 full | 118.79 → 99.84 | -18.95 | -16.0 | 19.04 → 14.79 | 8.42 → 10.02 | 1.23 → 1.12 | REVIEW |
| seed1_y950 full | 290.26 → 230.32 | -59.94 | -20.7 | 59.67 → 38.59 | 3.45 → 4.34 | 8.09 → 6.25 | REVIEW |
| seed1_y1300 full | 347.52 → 289.60 | -57.92 | -16.7 | 80.74 → 45.29 | 2.88 → 3.45 | 7.66 → 7.30 | REVIEW |

## Checks needing attention

- 1 month/s, sculpting — REVIEW (variable drags)
- 1 month/s, sculpting with undo — REVIEW (variable drags, variable undos)
- 1 month/s, comets — REVIEW (avg_frame_ms, p95_frame_ms)
- Part 2, 1 season/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 3 years/s, homeland — FAIL (avg_frame_ms, p95_frame_ms)
- Part 2, 10 years/s, homeland — FAIL (avg_frame_ms, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 30 years/s, homeland — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 30 years/s, planet view — REVIEW (avg_frame_ms, years_per_second)
- Part 2, 1 year/s, rain armed — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 1 year/s, river tool armed — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 1 year/s, close-up — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, regional — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, zoom from orbit to the land and back — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, planetwide flight — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, village streets — REVIEW (avg_frame_ms, ms_over_33, p99_frame_ms)
- seed1_y550 full — REVIEW (ms_per_year)
- seed1_y950 full — REVIEW (ms_per_year, snapshot_ms)
- seed1_y1300 full — REVIEW (ms_per_year, snapshot_ms)
- Distinct late-game saves across four camera replays — 4 → 1. Expected one per build.
