# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 8.22 → 8.04 | -0.18 | -2.2 | 1.11 → 0.31 | 121.7 → 124.5 | 11.8 → 10.9 | 21.5 → 18.9 | 1413.3 → 1398.4 | 0.36 → 0.36 | 3 / 1527 → 2 / 1473 | 2 / 1492 → 2 / 1473 | 1 / 1413 → 1 / 1398 | PASS |
| Part 2, 1 year/s, homeland | 6.13 → 6.25 | +0.12 | +1.9 | 0.77 → 0.10 | 163.0 → 159.9 | 9.7 → 10.3 | 16.6 → 17.1 | 48.7 → 45.3 | 0.93 → 0.93 | 2 / 91 → 2 / 84 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 3 years/s, homeland | 7.35 → 8.21 | +0.86 | +11.8 | 2.35 → 0.97 | 136.1 → 121.8 | 14.0 → 15.8 | 22.6 → 21.0 | 37.0 → 41.1 | 2.43 → 2.43 | 2 / 71 → 2 / 74 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 10 years/s, homeland | 12.02 → 12.23 | +0.21 | +1.7 | 1.10 → 0.86 | 83.2 → 81.8 | 22.3 → 22.6 | 32.9 → 42.9 | 85.8 → 79.8 | 5.27 → 4.61 | 6 / 363 → 9 / 484 | 5 / 327 → 5 / 344 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, homeland | 6.91 → 7.17 | +0.26 | +3.8 | 1.11 → 0.21 | 144.8 → 139.5 | 12.1 → 12.2 | 21.0 → 22.0 | 62.6 → 64.7 | 6.25 → 5.08 | 2 / 104 → 3 / 136 | 1 / 63 → 1 / 67 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, planet view | 2.88 → 2.79 | -0.09 | -3.3 | 0.13 → 0.00 | 346.9 → 358.6 | 3.9 → 3.4 | 13.6 → 10.7 | 18.6 → 19.4 | 7.50 → 5.00 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, rain armed | 8.67 → 7.93 | -0.74 | -8.5 | 1.29 → 0.11 | 115.4 → 126.1 | 16.0 → 15.4 | 23.0 → 22.0 | 43.0 → 40.9 | 1.01 → 1.07 | 1 / 43 → 2 / 74 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 6.83 → 9.36 | +2.53 | +37.1 | 0.20 → 1.10 | 146.4 → 106.8 | 11.7 → 17.9 | 19.0 → 30.4 | 37.0 → 63.0 | 0.93 → 0.91 | 1 / 37 → 6 / 279 | 0 / 0 → 1 / 63 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, close-up | 7.20 → 7.90 | +0.70 | +9.7 | 0.20 → 0.40 | 138.9 → 126.6 | 11.2 → 14.7 | 19.9 → 21.9 | 52.5 → 42.0 | 0.94 → 0.89 | 2 / 88 → 3 / 122 | 1 / 53 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 6.96 → 7.50 | +0.54 | +7.8 | 0.42 → 0.22 | 143.7 → 133.3 | 11.5 → 13.9 | 19.8 → 24.7 | 74.7 → 70.9 | 0.94 → 0.90 | 3 / 173 → 5 / 242 | 2 / 133 → 1 / 76 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.03 → 8.46 | +1.43 | +20.3 | 0.27 → 0.52 | 142.2 → 118.2 | 13.3 → 17.1 | 21.0 → 25.4 | 134.8 → 109.9 | 0.92 → 0.87 | 4 / 220 → 4 / 227 | 1 / 135 → 1 / 110 | 1 / 135 → 1 / 110 | FAIL |
| Part 2, 1 year/s, planetwide flight | 6.84 → 9.84 | +3.00 | +43.8 | 0.13 → 0.58 | 146.1 → 101.6 | 13.7 → 16.1 | 24.6 → 27.9 | 202.6 → 90.1 | 0.87 → 0.87 | 5 / 569 → 7 / 512 | 5 / 568 → 5 / 407 | 2 / 330 → 0 / 0 | FAIL |
| Part 2, 1 year/s, village streets | 14.70 → 14.38 | -0.32 | -2.2 | 0.51 → 0.51 | 68.0 → 69.6 | 23.6 → 23.6 | 30.4 → 35.2 | 61.2 → 49.4 | 0.92 → 0.88 | 4 / 172 → 7 / 286 | 1 / 61 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |

## Checks needing attention

- Part 2, 3 years/s, homeland — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 10 years/s, homeland — REVIEW (ms_over_33, p99_frame_ms)
- Part 2, 30 years/s, homeland — FAIL (p95_frame_ms, years_per_second)
- Part 2, 30 years/s, planet view — FAIL (years_per_second)
- Part 2, 1 year/s, rain armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, river tool armed — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, close-up — REVIEW (p95_frame_ms)
- Part 2, 1 year/s, regional — FAIL (ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, zoom from orbit to the land and back — FAIL (avg_frame_ms, p95_frame_ms)
- Part 2, 1 year/s, planetwide flight — FAIL (avg_frame_ms, ms_over_100, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, village streets — FAIL (ms_over_33)
