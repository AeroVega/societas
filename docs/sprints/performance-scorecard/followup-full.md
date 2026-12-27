# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 day/s | 2.88 → 2.15 | -0.74 | -25.6 | 0.49 → 0.14 | 346.8 → 466.0 | 4.3 → 2.6 | 6.0 → 3.9 | 522.6 → 328.1 | n/a | 1 / 523 → 1 / 328 | 1 / 523 → 1 / 328 | 1 / 523 → 1 / 328 | PASS |
| 1 month/s | 2.79 → 2.13 | -0.66 | -23.6 | 0.29 → 0.17 | 358.3 → 468.7 | 4.5 → 3.2 | 6.6 → 5.1 | 14.5 → 13.5 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 year/s | 2.71 → 2.01 | -0.70 | -26.0 | 0.48 → 0.21 | 369.1 → 498.6 | 4.5 → 2.7 | 6.8 → 4.6 | 15.0 → 13.3 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 10 years/s | 2.54 → 2.16 | -0.39 | -15.2 | 0.27 → 0.20 | 393.0 → 463.3 | 4.1 → 3.2 | 6.2 → 4.8 | 13.2 → 12.2 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1,000 years/s | 2.41 → 1.88 | -0.53 | -22.0 | 0.19 → 0.19 | 414.7 → 531.7 | 3.8 → 2.6 | 5.3 → 4.0 | 13.3 → 12.8 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 million years/s | 3.04 → 2.59 | -0.45 | -14.7 | 0.29 → 0.35 | 328.6 → 385.4 | 5.8 → 4.5 | 8.6 → 7.5 | 14.8 → 14.1 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 month/s, sculpting | 2.99 → 2.40 | -0.59 | -19.9 | 0.35 → 0.35 | 334.0 → 416.8 | 5.2 → 4.3 | 7.9 → 6.6 | 20.8 → 18.3 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| 1 month/s, sculpting with undo | 2.95 → 2.25 | -0.70 | -23.7 | 0.11 → 0.38 | 339.2 → 444.8 | 5.3 → 3.7 | 8.0 → 6.5 | 15.5 → 16.2 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 100,000 years/s, a volcanic age | 2.69 → 2.07 | -0.62 | -23.0 | 0.17 → 0.19 | 371.7 → 482.6 | 4.0 → 2.8 | 6.3 → 5.0 | 294.7 → 31.6 | n/a | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | PASS |
| 1 million years/s, volcanic ages | 2.63 → 2.10 | -0.53 | -20.2 | 0.46 → 0.19 | 379.6 → 475.9 | 3.5 → 2.6 | 8.0 → 6.1 | 313.7 → 14.7 | n/a | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | PASS |
| 1 month/s, comets | 2.91 → 2.12 | -0.79 | -27.2 | 0.61 → 0.29 | 343.2 → 471.5 | 4.8 → 3.1 | 8.2 → 5.4 | 315.2 → 30.1 | n/a | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | REVIEW |
| Part 2, 1 season/s, homeland | 6.22 → 7.40 | +1.18 | +18.9 | 1.97 → 1.42 | 160.7 → 135.1 | 9.9 → 9.3 | 21.9 → 16.7 | 1828.2 → 1414.9 | 0.35 → 0.36 | 3 / 1913 → 2 / 1456 | 2 / 1880 → 1 / 1415 | 1 / 1828 → 1 / 1415 | REVIEW |
| Part 2, 1 year/s, homeland | 4.50 → 6.12 | +1.62 | +36.0 | 1.33 → 1.11 | 222.1 → 163.3 | 10.1 → 9.5 | 17.7 → 16.2 | 46.5 → 38.3 | 0.89 → 0.93 | 2 / 85 → 2 / 73 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 3 years/s, homeland | 4.98 → 7.68 | +2.70 | +54.3 | 1.67 → 2.75 | 200.9 → 130.2 | 12.4 → 15.3 | 22.8 → 21.3 | 47.1 → 45.3 | 2.23 → 2.46 | 3 / 130 → 3 / 116 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 10 years/s, homeland | 6.11 → 11.95 | +5.84 | +95.6 | 1.83 → 1.19 | 163.7 → 83.7 | 17.4 → 22.4 | 32.1 → 39.6 | 86.1 → 81.7 | 3.86 → 4.77 | 12 / 683 → 9 / 481 | 5 / 438 → 6 / 352 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, homeland | 4.17 → 7.04 | +2.87 | +68.7 | 1.66 → 1.40 | 239.6 → 142.0 | 8.8 → 12.3 | 21.2 → 22.9 | 54.5 → 46.0 | 4.33 → 5.08 | 4 / 162 → 2 / 74 | 1 / 54 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, planet view | 3.14 → 2.81 | -0.33 | -10.6 | 0.78 → 0.06 | 318.4 → 356.2 | 4.2 → 3.9 | 16.9 → 11.3 | 23.7 → 20.9 | 5.50 → 5.00 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 12.72 → 8.11 | -4.61 | -36.2 | 1.93 → 2.05 | 78.6 → 123.4 | 24.2 → 16.1 | 33.3 → 21.9 | 40.4 → 32.3 | 0.93 → 1.01 | 7 / 252 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 10.71 → 9.03 | -1.68 | -15.7 | 2.22 → 1.37 | 93.4 → 110.8 | 19.7 → 17.8 | 29.7 → 29.9 | 43.0 → 76.5 | 0.86 → 0.90 | 3 / 115 → 5 / 274 | 0 / 0 → 2 / 160 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.84 → 7.58 | -0.27 | -3.4 | 2.46 → 2.19 | 127.5 → 132.0 | 12.6 → 13.6 | 21.7 → 22.1 | 38.5 → 54.5 | 0.94 → 0.89 | 1 / 38 → 2 / 99 | 0 / 0 → 1 / 55 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 9.76 → 8.63 | -1.13 | -11.6 | 1.95 → 0.75 | 102.4 → 115.8 | 18.4 → 15.6 | 26.1 → 27.1 | 86.7 → 55.6 | 0.90 → 0.89 | 3 / 185 → 6 / 308 | 1 / 88 → 1 / 56 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.96 → 9.10 | +1.14 | +14.4 | 6.19 → 1.30 | 125.6 → 109.9 | 14.8 → 17.5 | 29.0 → 25.5 | 225.4 → 112.3 | 0.92 → 0.87 | 4 / 319 → 5 / 616 | 2 / 283 → 3 / 335 | 1 / 225 → 1 / 112 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 7.01 → 9.64 | +2.62 | +37.4 | 3.41 → 1.82 | 142.6 → 103.8 | 13.7 → 16.5 | 27.2 → 26.3 | 200.9 → 104.3 | 0.85 → 0.87 | 8 / 703 → 6 / 450 | 5 / 600 → 5 / 417 | 2 / 354 → 1 / 104 | REVIEW |
| Part 2, 1 year/s, village streets | 15.49 → 14.33 | -1.16 | -7.5 | 3.25 → 2.08 | 64.6 → 69.8 | 28.1 → 24.3 | 38.6 → 35.2 | 68.0 → 48.9 | 0.92 → 0.89 | 13 / 533 → 7 / 272 | 2 / 121 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |

| Simulation | ms/year | Δ ms | Δ % | SD ms | Years/s | Snapshot ms | Result |
|---|---:|---:|---:|---:|---:|---:|---|
| seed1_y550 full | 118.79 → 74.02 | -44.77 | -37.7 | 19.04 → 5.08 | 8.42 → 13.51 | 1.23 → 1.02 | REVIEW |
| seed1_y950 full | 290.26 → 164.74 | -125.52 | -43.2 | 59.67 → 14.19 | 3.45 → 6.07 | 8.09 → 8.13 | REVIEW |
| seed1_y1300 full | 347.52 → 207.19 | -140.33 | -40.4 | 80.74 → 44.28 | 2.88 → 4.83 | 7.66 → 5.59 | REVIEW |

## Checks needing attention

- 1 month/s, sculpting — REVIEW (variable drags)
- 1 month/s, comets — REVIEW (avg_frame_ms, p95_frame_ms)
- Part 2, 1 season/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, homeland — FAIL (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 3 years/s, homeland — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 10 years/s, homeland — FAIL (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms, years_per_second)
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
