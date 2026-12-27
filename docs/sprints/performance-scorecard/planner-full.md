# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| 1 day/s | 2.88 → 2.01 | -0.88 | -30.4 | 0.49 → 0.02 | 346.8 → 498.2 | 4.3 → 2.5 | 6.0 → 3.8 | 522.6 → 295.9 | n/a | 1 / 523 → 1 / 296 | 1 / 523 → 1 / 296 | 1 / 523 → 1 / 296 | PASS |
| 1 month/s | 2.79 → 1.89 | -0.90 | -32.3 | 0.29 → 0.03 | 358.3 → 529.4 | 4.5 → 2.6 | 6.6 → 4.3 | 14.5 → 12.4 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 year/s | 2.71 → 1.88 | -0.83 | -30.5 | 0.48 → 0.03 | 369.1 → 531.0 | 4.5 → 2.6 | 6.8 → 4.2 | 15.0 → 12.7 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 10 years/s | 2.54 → 1.89 | -0.65 | -25.7 | 0.27 → 0.02 | 393.0 → 528.7 | 4.1 → 2.6 | 6.2 → 4.3 | 13.2 → 11.9 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1,000 years/s | 2.41 → 1.87 | -0.54 | -22.3 | 0.19 → 0.01 | 414.7 → 533.7 | 3.8 → 2.5 | 5.3 → 3.8 | 13.3 → 12.6 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 million years/s | 3.04 → 2.14 | -0.90 | -29.6 | 0.29 → 0.01 | 328.6 → 467.0 | 5.8 → 3.4 | 8.6 → 6.2 | 14.8 → 13.6 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 1 month/s, sculpting | 2.99 → 2.21 | -0.78 | -26.1 | 0.35 → 0.02 | 334.0 → 452.3 | 5.2 → 3.6 | 7.9 → 6.2 | 20.8 → 19.0 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| 1 month/s, sculpting with undo | 2.95 → 2.24 | -0.71 | -24.0 | 0.11 → 0.02 | 339.2 → 446.2 | 5.3 → 3.6 | 8.0 → 6.4 | 15.5 → 14.7 | n/a | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| 100,000 years/s, a volcanic age | 2.69 → 2.05 | -0.64 | -23.8 | 0.17 → 0.01 | 371.7 → 488.1 | 4.0 → 2.7 | 6.3 → 4.9 | 294.7 → 25.8 | n/a | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | 1 / 295 → 0 / 0 | PASS |
| 1 million years/s, volcanic ages | 2.63 → 2.11 | -0.53 | -20.0 | 0.46 → 0.03 | 379.6 → 474.7 | 3.5 → 2.6 | 8.0 → 6.1 | 313.7 → 13.8 | n/a | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | 1 / 314 → 0 / 0 | PASS |
| 1 month/s, comets | 2.91 → 2.13 | -0.78 | -26.9 | 0.61 → 0.01 | 343.2 → 469.3 | 4.8 → 3.0 | 8.2 → 5.4 | 315.2 → 29.1 | n/a | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | 1 / 315 → 0 / 0 | REVIEW |
| Part 2, 1 season/s, homeland | 6.22 → 7.51 | +1.29 | +20.7 | 1.97 → 0.12 | 160.7 → 133.1 | 9.9 → 9.7 | 21.9 → 17.6 | 1828.2 → 1383.3 | 0.35 → 0.36 | 3 / 1913 → 2 / 1426 | 2 / 1880 → 1 / 1383 | 1 / 1828 → 1 / 1383 | REVIEW |
| Part 2, 1 year/s, homeland | 4.50 → 6.10 | +1.60 | +35.5 | 1.33 → 0.12 | 222.1 → 163.9 | 10.1 → 9.5 | 17.7 → 16.9 | 46.5 → 32.6 | 0.89 → 0.93 | 2 / 85 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 3 years/s, homeland | 4.98 → 8.12 | +3.15 | +63.2 | 1.67 → 0.32 | 200.9 → 123.1 | 12.4 → 15.6 | 22.8 → 23.3 | 47.1 → 52.7 | 2.23 → 2.43 | 3 / 130 → 2 / 88 | 0 / 0 → 1 / 53 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 10 years/s, homeland | 6.11 → 12.93 | +6.82 | +111.6 | 1.83 → 0.78 | 163.7 → 77.4 | 17.4 → 22.6 | 32.1 → 47.2 | 86.1 → 63.3 | 3.86 → 4.94 | 12 / 683 → 11 / 537 | 5 / 438 → 4 / 234 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, homeland | 4.17 → 6.73 | +2.56 | +61.3 | 1.66 → 0.13 | 239.6 → 148.5 | 8.8 → 11.4 | 21.2 → 21.2 | 54.5 → 50.6 | 4.33 → 5.08 | 4 / 162 → 3 / 139 | 1 / 54 → 1 / 51 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, planet view | 3.14 → 2.81 | -0.33 | -10.7 | 0.78 → 0.01 | 318.4 → 356.4 | 4.2 → 3.3 | 16.9 → 12.0 | 23.7 → 20.7 | 5.50 → 5.00 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 12.72 → 8.63 | -4.09 | -32.2 | 1.93 → 0.55 | 78.6 → 115.9 | 24.2 → 16.0 | 33.3 → 23.1 | 40.4 → 35.5 | 0.93 → 1.12 | 7 / 252 → 1 / 36 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 10.71 → 8.25 | -2.46 | -23.0 | 2.22 → 0.37 | 93.4 → 121.2 | 19.7 → 16.1 | 29.7 → 25.4 | 43.0 → 59.0 | 0.86 → 0.92 | 3 / 115 → 5 / 189 | 0 / 0 → 1 / 59 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.84 → 7.54 | -0.31 | -3.9 | 2.46 → 0.03 | 127.5 → 132.7 | 12.6 → 13.2 | 21.7 → 20.1 | 38.5 → 43.1 | 0.94 → 0.92 | 1 / 38 → 2 / 84 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 9.76 → 8.32 | -1.44 | -14.7 | 1.95 → 0.09 | 102.4 → 120.1 | 18.4 → 15.3 | 26.1 → 24.7 | 86.7 → 58.1 | 0.90 → 0.91 | 3 / 185 → 5 / 216 | 1 / 88 → 1 / 58 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.96 → 8.19 | +0.23 | +2.9 | 6.19 → 0.32 | 125.6 → 122.2 | 14.8 → 16.6 | 29.0 → 25.9 | 225.4 → 61.3 | 0.92 → 0.88 | 4 / 319 → 4 / 181 | 2 / 283 → 2 / 112 | 1 / 225 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 7.01 → 8.71 | +1.70 | +24.2 | 3.41 → 0.45 | 142.6 → 114.8 | 13.7 → 15.4 | 27.2 → 26.2 | 200.9 → 80.7 | 0.85 → 0.92 | 8 / 703 → 5 / 312 | 5 / 600 → 3 / 229 | 2 / 354 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, village streets | 15.49 → 13.80 | -1.68 | -10.9 | 3.25 → 0.15 | 64.6 → 72.4 | 28.1 → 21.9 | 38.6 → 28.8 | 68.0 → 56.8 | 0.92 → 0.92 | 13 / 533 → 4 / 176 | 2 / 121 → 1 / 57 | 0 / 0 → 0 / 0 | REVIEW |

| Simulation | ms/year | Δ ms | Δ % | SD ms | Years/s | Snapshot ms | Result |
|---|---:|---:|---:|---:|---:|---:|---|
| seed1_y550 full | 118.79 → 75.23 | -43.56 | -36.7 | 19.04 → 1.23 | 8.42 → 13.29 | 1.23 → 1.04 | REVIEW |
| seed1_y950 full | 290.26 → 165.16 | -125.11 | -43.1 | 59.67 → 0.58 | 3.45 → 6.05 | 8.09 → 5.41 | REVIEW |
| seed1_y1300 full | 347.52 → 207.31 | -140.21 | -40.3 | 80.74 → 0.98 | 2.88 → 4.82 | 7.66 → 5.50 | REVIEW |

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
