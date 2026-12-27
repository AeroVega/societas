# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 day/s | 2.88 → 2.02 | -0.86 | -29.9 | 0.49 → 0.06 | 346.8 → 494.6 | 4.3 → 2.5 | 6.0 → 3.9 | 522.6 → 302.2 | n/a | 1 / 523 → 1 / 302 | 1 / 523 → 1 / 302 | 1 / 523 → 1 / 302 | PASS |
| 1 month/s | 2.79 → 1.86 | -0.93 | -33.2 | 0.29 → 0.03 | 358.3 → 536.5 | 4.5 → 2.6 | 6.6 → 4.2 | 14.5 → 12.4 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 year/s | 2.71 → 1.85 | -0.86 | -31.9 | 0.48 → 0.03 | 369.1 → 541.8 | 4.5 → 2.5 | 6.8 → 4.1 | 15.0 → 12.1 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 10 years/s | 2.54 → 1.87 | -0.67 | -26.3 | 0.27 → 0.02 | 393.0 → 533.4 | 4.1 → 2.6 | 6.2 → 4.4 | 13.2 → 11.9 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1,000 years/s | 2.41 → 1.85 | -0.56 | -23.2 | 0.19 → 0.02 | 414.7 → 540.2 | 3.8 → 2.5 | 5.3 → 3.8 | 13.3 → 12.1 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 million years/s | 3.04 → 2.12 | -0.93 | -30.4 | 0.29 → 0.03 | 328.6 → 472.2 | 5.8 → 3.3 | 8.6 → 6.3 | 14.8 → 13.8 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 month/s, sculpting | 2.99 → 2.23 | -0.76 | -25.4 | 0.35 → 0.03 | 334.0 → 447.6 | 5.2 → 3.5 | 7.9 → 6.6 | 20.8 → 15.1 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| 1 month/s, sculpting with undo | 2.95 → 2.23 | -0.72 | -24.3 | 0.11 → 0.02 | 339.2 → 448.4 | 5.3 → 3.6 | 8.0 → 6.5 | 15.5 → 14.0 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 100,000 years/s, a volcanic age | 2.69 → 2.02 | -0.67 | -25.0 | 0.17 → 0.02 | 371.7 → 495.4 | 4.0 → 2.7 | 6.3 → 4.7 | 294.7 → 26.0 | n/a | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | PASS |
| 1 million years/s, volcanic ages | 2.63 → 2.10 | -0.54 | -20.4 | 0.46 → 0.01 | 379.6 → 476.8 | 3.5 → 2.6 | 8.0 → 5.9 | 313.7 → 13.8 | n/a | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | PASS |
| 1 month/s, comets | 2.91 → 2.11 | -0.81 | -27.7 | 0.61 → 0.02 | 343.2 → 474.8 | 4.8 → 3.0 | 8.2 → 5.5 | 315.2 → 27.2 | n/a | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | REVIEW |
| Part 2, 1 season/s, homeland | 6.22 → 6.04 | -0.19 | -3.0 | 1.97 → 0.04 | 160.7 → 165.7 | 9.9 → 8.9 | 21.9 → 16.4 | 1828.2 → 25.7 | 0.35 → 0.36 | 3 / 1913 → 0 / 0 | 2 / 1880 → 0 / 0 | 1 / 1828 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, homeland | 4.50 → 6.10 | +1.59 | +35.4 | 1.33 → 0.06 | 222.1 → 164.0 | 10.1 → 9.6 | 17.7 → 16.8 | 46.5 → 40.4 | 0.89 → 0.95 | 2 / 85 → 1 / 40 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 3 years/s, homeland | 4.98 → 8.03 | +3.05 | +61.2 | 1.67 → 0.35 | 200.9 → 124.6 | 12.4 → 15.3 | 22.8 → 21.5 | 47.1 → 61.1 | 2.23 → 2.55 | 3 / 130 → 2 / 83 | 0 / 0 → 1 / 61 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 10 years/s, homeland | 6.11 → 11.58 | +5.47 | +89.5 | 1.83 → 0.51 | 163.7 → 86.4 | 17.4 → 20.7 | 32.1 → 35.1 | 86.1 → 67.9 | 3.86 → 4.88 | 12 / 683 → 9 / 451 | 5 / 438 → 4 / 253 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, homeland | 4.17 → 6.99 | +2.81 | +67.4 | 1.66 → 0.35 | 239.6 → 143.1 | 8.8 → 12.0 | 21.2 → 21.6 | 54.5 → 53.5 | 4.33 → 5.33 | 4 / 162 → 3 / 113 | 1 / 54 → 1 / 53 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, planet view | 3.14 → 2.81 | -0.33 | -10.4 | 0.78 → 0.01 | 318.4 → 355.5 | 4.2 → 3.8 | 16.9 → 11.7 | 23.7 → 20.2 | 5.50 → 5.00 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 12.72 → 8.54 | -4.17 | -32.8 | 1.93 → 0.37 | 78.6 → 117.1 | 24.2 → 16.8 | 33.3 → 24.8 | 40.4 → 38.9 | 0.93 → 1.13 | 7 / 252 → 2 / 75 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 10.71 → 8.00 | -2.70 | -25.3 | 2.22 → 0.63 | 93.4 → 124.9 | 19.7 → 15.5 | 29.7 → 22.8 | 43.0 → 51.8 | 0.86 → 0.91 | 3 / 115 → 4 / 177 | 0 / 0 → 1 / 52 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.84 → 7.56 | -0.28 | -3.6 | 2.46 → 0.06 | 127.5 → 132.3 | 12.6 → 13.4 | 21.7 → 21.6 | 38.5 → 30.2 | 0.94 → 0.91 | 1 / 38 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 9.76 → 7.24 | -2.53 | -25.9 | 1.95 → 0.75 | 102.4 → 138.2 | 18.4 → 13.1 | 26.1 → 22.7 | 86.7 → 62.0 | 0.90 → 0.90 | 3 / 185 → 3 / 132 | 1 / 88 → 1 / 64 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.96 → 8.08 | +0.12 | +1.6 | 6.19 → 0.06 | 125.6 → 123.7 | 14.8 → 17.0 | 29.0 → 25.7 | 225.4 → 37.4 | 0.92 → 0.87 | 4 / 319 → 2 / 79 | 2 / 283 → 0 / 0 | 1 / 225 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 7.01 → 7.60 | +0.58 | +8.3 | 3.41 → 0.62 | 142.6 → 131.7 | 13.7 → 13.4 | 27.2 → 21.4 | 200.9 → 35.1 | 0.85 → 0.90 | 8 / 703 → 1 / 35 | 5 / 600 → 0 / 0 | 2 / 354 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, village streets | 15.49 → 13.67 | -1.82 | -11.8 | 3.25 → 0.26 | 64.6 → 73.2 | 28.1 → 21.8 | 38.6 → 28.7 | 68.0 → 44.4 | 0.92 → 0.90 | 13 / 533 → 4 / 141 | 2 / 121 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |

| Simulation | ms/year | Δ ms | Δ % | SD ms | Years/s | Snapshot ms | Result |
|---|---:|---:|---:|---:|---:|---:|---|
| seed1_y550 full | 118.79 → 73.87 | -44.92 | -37.8 | 19.04 → 0.95 | 8.42 → 13.54 | 1.23 → 0.95 | REVIEW |
| seed1_y950 full | 290.26 → 160.56 | -129.70 | -44.7 | 59.67 → 0.46 | 3.45 → 6.23 | 8.09 → 5.41 | REVIEW |
| seed1_y1300 full | 347.52 → 203.82 | -143.71 | -41.4 | 80.74 → 1.34 | 2.88 → 4.91 | 7.66 → 5.06 | REVIEW |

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
