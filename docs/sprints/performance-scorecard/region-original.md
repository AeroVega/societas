# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 8.22 → 7.48 | -0.74 | -9.0 | 1.11 → 0.05 | 121.7 → 133.8 | 11.8 → 9.9 | 21.5 → 18.1 | 1413.3 → 1315.4 | 0.36 → 0.36 | 3 / 1527 → 2 / 1394 | 2 / 1492 → 2 / 1394 | 1 / 1413 → 1 / 1315 | PASS |
| Part 2, 1 year/s, homeland | 6.13 → 6.11 | -0.02 | -0.3 | 0.77 → 0.04 | 163.0 → 163.6 | 9.7 → 10.3 | 16.6 → 16.8 | 48.7 → 33.6 | 0.93 → 0.93 | 2 / 91 → 1 / 34 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 3 years/s, homeland | 7.35 → 8.14 | +0.79 | +10.8 | 2.35 → 0.43 | 136.1 → 122.8 | 14.0 → 15.9 | 22.6 → 24.0 | 37.0 → 63.4 | 2.43 → 2.45 | 2 / 71 → 2 / 100 | 0 / 0 → 1 / 63 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 10 years/s, homeland | 12.02 → 12.23 | +0.21 | +1.8 | 1.10 → 0.30 | 83.2 → 81.8 | 22.3 → 22.7 | 32.9 → 33.8 | 85.8 → 66.5 | 5.27 → 4.82 | 6 / 363 → 7 / 359 | 5 / 327 → 4 / 219 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, homeland | 6.91 → 6.83 | -0.08 | -1.2 | 1.11 → 0.06 | 144.8 → 146.5 | 12.1 → 11.6 | 21.0 → 21.1 | 62.6 → 70.4 | 6.25 → 5.33 | 2 / 104 → 3 / 146 | 1 / 63 → 1 / 87 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, planet view | 2.88 → 2.86 | -0.02 | -0.7 | 0.13 → 0.32 | 346.9 → 349.4 | 3.9 → 3.8 | 13.6 → 11.5 | 18.6 → 22.2 | 7.50 → 5.25 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, rain armed | 8.67 → 8.46 | -0.21 | -2.4 | 1.29 → 0.20 | 115.4 → 118.3 | 16.0 → 17.2 | 23.0 → 24.6 | 43.0 → 70.4 | 1.01 → 1.00 | 1 / 43 → 2 / 109 | 0 / 0 → 1 / 70 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 6.83 → 7.63 | +0.80 | +11.7 | 0.20 → 0.36 | 146.4 → 131.1 | 11.7 → 14.1 | 19.0 → 23.5 | 37.0 → 41.5 | 0.93 → 0.92 | 1 / 37 → 1 / 42 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, close-up | 7.20 → 8.09 | +0.89 | +12.3 | 0.20 → 0.30 | 138.9 → 123.7 | 11.2 → 15.0 | 19.9 → 22.1 | 52.5 → 48.6 | 0.94 → 0.92 | 2 / 88 → 2 / 84 | 1 / 53 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, regional | 6.96 → 7.58 | +0.62 | +8.9 | 0.42 → 0.50 | 143.7 → 132.0 | 11.5 → 13.7 | 19.8 → 23.4 | 74.7 → 63.8 | 0.94 → 0.92 | 3 / 173 → 4 / 214 | 2 / 133 → 2 / 135 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.03 → 8.36 | +1.33 | +18.9 | 0.27 → 0.73 | 142.2 → 119.6 | 13.3 → 18.2 | 21.0 → 26.8 | 134.8 → 40.3 | 0.92 → 0.89 | 4 / 220 → 3 / 107 | 1 / 135 → 0 / 0 | 1 / 135 → 0 / 0 | FAIL |
| Part 2, 1 year/s, planetwide flight | 6.84 → 8.28 | +1.44 | +21.0 | 0.13 → 0.35 | 146.1 → 120.8 | 13.7 → 15.1 | 24.6 → 25.4 | 202.6 → 37.4 | 0.87 → 0.91 | 5 / 569 → 1 / 37 | 5 / 568 → 0 / 0 | 2 / 330 → 0 / 0 | FAIL |
| Part 2, 1 year/s, village streets | 14.70 → 13.79 | -0.90 | -6.1 | 0.51 → 0.55 | 68.0 → 72.5 | 23.6 → 22.0 | 30.4 → 29.4 | 61.2 → 42.9 | 0.92 → 0.92 | 4 / 172 → 3 / 113 | 1 / 61 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |

## Checks needing attention

- Part 2, 3 years/s, homeland — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 10 years/s, homeland — REVIEW (ms_over_33, p99_frame_ms)
- Part 2, 30 years/s, homeland — REVIEW (p95_frame_ms)
- Part 2, 30 years/s, planet view — FAIL (ms_over_100, ms_over_33, years_per_second)
- Part 2, 1 year/s, rain armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, river tool armed — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, close-up — FAIL (p95_frame_ms)
- Part 2, 1 year/s, regional — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, zoom from orbit to the land and back — FAIL (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, planetwide flight — FAIL (avg_frame_ms, ms_over_100)
- Part 2, 1 year/s, village streets — REVIEW (ms_over_33)
