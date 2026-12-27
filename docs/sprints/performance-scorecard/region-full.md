# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 day/s | 2.88 → 2.01 | -0.88 | -30.4 | 0.49 → 0.02 | 346.8 → 498.3 | 4.3 → 2.5 | 6.0 → 3.8 | 522.6 → 290.2 | n/a | 1 / 523 → 1 / 290 | 1 / 523 → 1 / 290 | 1 / 523 → 1 / 290 | PASS |
| 1 month/s | 2.79 → 1.88 | -0.91 | -32.7 | 0.29 → 0.00 | 358.3 → 532.5 | 4.5 → 2.6 | 6.6 → 4.1 | 14.5 → 12.9 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 year/s | 2.71 → 1.88 | -0.83 | -30.6 | 0.48 → 0.01 | 369.1 → 531.8 | 4.5 → 2.6 | 6.8 → 4.1 | 15.0 → 12.9 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 10 years/s | 2.54 → 1.87 | -0.68 | -26.7 | 0.27 → 0.02 | 393.0 → 536.2 | 4.1 → 2.6 | 6.2 → 4.3 | 13.2 → 12.2 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1,000 years/s | 2.41 → 1.87 | -0.54 | -22.3 | 0.19 → 0.04 | 414.7 → 533.7 | 3.8 → 2.6 | 5.3 → 3.8 | 13.3 → 13.1 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 million years/s | 3.04 → 2.15 | -0.89 | -29.3 | 0.29 → 0.06 | 328.6 → 464.9 | 5.8 → 3.3 | 8.6 → 6.4 | 14.8 → 13.5 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 month/s, sculpting | 2.99 → 2.16 | -0.83 | -27.8 | 0.35 → 0.01 | 334.0 → 462.8 | 5.2 → 3.5 | 7.9 → 6.1 | 20.8 → 13.4 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| 1 month/s, sculpting with undo | 2.95 → 2.23 | -0.72 | -24.4 | 0.11 → 0.01 | 339.2 → 448.6 | 5.3 → 3.6 | 8.0 → 6.5 | 15.5 → 13.9 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 100,000 years/s, a volcanic age | 2.69 → 2.04 | -0.65 | -24.2 | 0.17 → 0.01 | 371.7 → 490.4 | 4.0 → 2.8 | 6.3 → 4.8 | 294.7 → 27.2 | n/a | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | PASS |
| 1 million years/s, volcanic ages | 2.63 → 2.10 | -0.53 | -20.2 | 0.46 → 0.02 | 379.6 → 475.8 | 3.5 → 2.6 | 8.0 → 6.2 | 313.7 → 14.2 | n/a | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | PASS |
| 1 month/s, comets | 2.91 → 2.10 | -0.81 | -27.8 | 0.61 → 0.02 | 343.2 → 475.1 | 4.8 → 3.1 | 8.2 → 5.4 | 315.2 → 29.3 | n/a | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | REVIEW |
| Part 2, 1 season/s, homeland | 6.22 → 7.42 | +1.20 | +19.3 | 1.97 → 0.07 | 160.7 → 134.7 | 9.9 → 9.4 | 21.9 → 18.3 | 1828.2 → 1363.3 | 0.35 → 0.36 | 3 / 1913 → 2 / 1404 | 2 / 1880 → 1 / 1363 | 1 / 1828 → 1 / 1363 | REVIEW |
| Part 2, 1 year/s, homeland | 4.50 → 6.07 | +1.57 | +34.9 | 1.33 → 0.04 | 222.1 → 164.7 | 10.1 → 9.4 | 17.7 → 15.7 | 46.5 → 29.0 | 0.89 → 0.93 | 2 / 85 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 3 years/s, homeland | 4.98 → 8.15 | +3.17 | +63.7 | 1.67 → 0.30 | 200.9 → 122.7 | 12.4 → 15.3 | 22.8 → 22.0 | 47.1 → 50.5 | 2.23 → 2.42 | 3 / 130 → 1 / 57 | 0 / 0 → 1 / 51 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 10 years/s, homeland | 6.11 → 11.85 | +5.75 | +94.1 | 1.83 → 0.46 | 163.7 → 84.4 | 17.4 → 21.2 | 32.1 → 39.6 | 86.1 → 75.5 | 3.86 → 4.93 | 12 / 683 → 10 / 515 | 5 / 438 → 6 / 370 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, homeland | 4.17 → 6.77 | +2.59 | +62.1 | 1.66 → 0.26 | 239.6 → 147.8 | 8.8 → 11.4 | 21.2 → 20.5 | 54.5 → 51.6 | 4.33 → 5.17 | 4 / 162 → 3 / 124 | 1 / 54 → 1 / 52 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, planet view | 3.14 → 2.81 | -0.33 | -10.6 | 0.78 → 0.03 | 318.4 → 356.1 | 4.2 → 3.9 | 16.9 → 11.0 | 23.7 → 19.5 | 5.50 → 5.24 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 12.72 → 8.34 | -4.38 | -34.4 | 1.93 → 0.10 | 78.6 → 119.9 | 24.2 → 16.4 | 33.3 → 23.1 | 40.4 → 40.1 | 0.93 → 1.12 | 7 / 252 → 1 / 40 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 10.71 → 8.33 | -2.37 | -22.2 | 2.22 → 0.28 | 93.4 → 120.0 | 19.7 → 16.3 | 29.7 → 26.4 | 43.0 → 47.5 | 0.86 → 0.92 | 3 / 115 → 4 / 160 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.84 → 7.57 | -0.27 | -3.5 | 2.46 → 0.10 | 127.5 → 132.2 | 12.6 → 13.6 | 21.7 → 20.7 | 38.5 → 48.2 | 0.94 → 0.92 | 1 / 38 → 2 / 92 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 9.76 → 7.59 | -2.17 | -22.2 | 1.95 → 0.05 | 102.4 → 131.7 | 18.4 → 13.6 | 26.1 → 22.9 | 86.7 → 57.3 | 0.90 → 0.90 | 3 / 185 → 3 / 149 | 1 / 88 → 1 / 70 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.96 → 8.59 | +0.63 | +7.9 | 6.19 → 0.17 | 125.6 → 116.4 | 14.8 → 17.6 | 29.0 → 26.7 | 225.4 → 41.3 | 0.92 → 0.88 | 4 / 319 → 4 / 146 | 2 / 283 → 0 / 0 | 1 / 225 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 7.01 → 7.89 | +0.88 | +12.5 | 3.41 → 0.20 | 142.6 → 126.7 | 13.7 → 14.1 | 27.2 → 21.4 | 200.9 → 37.2 | 0.85 → 0.91 | 8 / 703 → 1 / 44 | 5 / 600 → 0 / 0 | 2 / 354 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, village streets | 15.49 → 13.42 | -2.07 | -13.4 | 3.25 → 0.13 | 64.6 → 74.5 | 28.1 → 22.2 | 38.6 → 27.1 | 68.0 → 43.2 | 0.92 → 0.92 | 13 / 533 → 3 / 121 | 2 / 121 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |

| Simulation | ms/year | Δ ms | Δ % | SD ms | Years/s | Snapshot ms | Result |
|---|---:|---:|---:|---:|---:|---:|---|
| seed1_y550 full | 118.79 → 74.96 | -43.84 | -36.9 | 19.04 → 0.86 | 8.42 → 13.34 | 1.23 → 0.96 | REVIEW |
| seed1_y950 full | 290.26 → 161.78 | -128.48 | -44.3 | 59.67 → 1.11 | 3.45 → 6.18 | 8.09 → 5.10 | REVIEW |
| seed1_y1300 full | 347.52 → 205.10 | -142.43 | -41.0 | 80.74 → 1.27 | 2.88 → 4.88 | 7.66 → 5.16 | REVIEW |

## Checks needing attention

- 1 month/s, sculpting — REVIEW (variable drags)
- 1 month/s, comets — REVIEW (avg_frame_ms, p95_frame_ms)
- Part 2, 1 season/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 3 years/s, homeland — FAIL (avg_frame_ms, p95_frame_ms)
- Part 2, 10 years/s, homeland — FAIL (avg_frame_ms, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 30 years/s, homeland — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 30 years/s, planet view — REVIEW (avg_frame_ms, years_per_second)
- Part 2, 1 year/s, rain armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, river tool armed — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 1 year/s, close-up — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, regional — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, zoom from orbit to the land and back — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, planetwide flight — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms)
- Part 2, 1 year/s, village streets — REVIEW (avg_frame_ms, ms_over_33, p99_frame_ms)
- seed1_y550 full — REVIEW (ms_per_year)
- seed1_y950 full — REVIEW (ms_per_year, snapshot_ms)
- seed1_y1300 full — REVIEW (ms_per_year, snapshot_ms)
- Distinct late-game saves across four camera replays — 4 → 1. Expected one per build.
