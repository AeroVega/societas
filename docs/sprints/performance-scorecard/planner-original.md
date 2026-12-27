# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 8.22 → 7.70 | -0.52 | -6.4 | 1.11 → 0.01 | 121.7 → 129.9 | 11.8 → 10.2 | 21.5 → 18.1 | 1413.3 → 1360.1 | 0.36 → 0.36 | 3 / 1527 → 2 / 1437 | 2 / 1492 → 2 / 1437 | 1 / 1413 → 1 / 1360 | PASS |
| Part 2, 1 year/s, homeland | 6.13 → 6.16 | +0.02 | +0.4 | 0.77 → 0.02 | 163.0 → 162.4 | 9.7 → 10.0 | 16.6 → 16.1 | 48.7 → 40.9 | 0.93 → 0.93 | 2 / 91 → 1 / 41 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 3 years/s, homeland | 7.35 → 8.13 | +0.78 | +10.7 | 2.35 → 0.22 | 136.1 → 123.0 | 14.0 → 15.9 | 22.6 → 22.0 | 37.0 → 37.6 | 2.43 → 2.43 | 2 / 71 → 1 / 38 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 10 years/s, homeland | 12.02 → 12.33 | +0.31 | +2.6 | 1.10 → 0.31 | 83.2 → 81.1 | 22.3 → 22.1 | 32.9 → 48.0 | 85.8 → 64.9 | 5.27 → 4.93 | 6 / 363 → 8 / 434 | 5 / 327 → 6 / 359 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, homeland | 6.91 → 7.31 | +0.40 | +5.8 | 1.11 → 0.48 | 144.8 → 136.9 | 12.1 → 14.2 | 21.0 → 23.8 | 62.6 → 59.8 | 6.25 → 5.17 | 2 / 104 → 3 / 188 | 1 / 63 → 2 / 112 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, planet view | 2.88 → 2.88 | -0.01 | -0.2 | 0.13 → 0.01 | 346.9 → 347.7 | 3.9 → 3.8 | 13.6 → 12.9 | 18.6 → 21.1 | 7.50 → 5.00 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, rain armed | 8.67 → 8.50 | -0.17 | -1.9 | 1.29 → 0.84 | 115.4 → 117.7 | 16.0 → 16.1 | 23.0 → 22.6 | 43.0 → 37.2 | 1.01 → 1.12 | 1 / 43 → 1 / 37 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 6.83 → 7.67 | +0.84 | +12.3 | 0.20 → 0.81 | 146.4 → 130.4 | 11.7 → 14.0 | 19.0 → 23.0 | 37.0 → 49.8 | 0.93 → 0.89 | 1 / 37 → 4 / 169 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.20 → 7.76 | +0.56 | +7.8 | 0.20 → 0.19 | 138.9 → 128.8 | 11.2 → 14.4 | 19.9 → 19.7 | 52.5 → 39.5 | 0.94 → 0.91 | 2 / 88 → 2 / 76 | 1 / 53 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, regional | 6.96 → 8.49 | +1.53 | +21.9 | 0.42 → 0.60 | 143.7 → 117.9 | 11.5 → 15.2 | 19.8 → 23.1 | 74.7 → 73.1 | 0.94 → 0.89 | 3 / 173 → 5 / 243 | 2 / 133 → 1 / 73 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.03 → 8.49 | +1.46 | +20.7 | 0.27 → 0.26 | 142.2 → 117.7 | 13.3 → 17.8 | 21.0 → 27.2 | 134.8 → 62.8 | 0.92 → 0.89 | 4 / 220 → 4 / 193 | 1 / 135 → 1 / 63 | 1 / 135 → 0 / 0 | FAIL |
| Part 2, 1 year/s, planetwide flight | 6.84 → 8.87 | +2.03 | +29.7 | 0.13 → 0.21 | 146.1 → 112.7 | 13.7 → 15.5 | 24.6 → 26.3 | 202.6 → 83.1 | 0.87 → 0.90 | 5 / 569 → 6 / 358 | 5 / 568 → 3 / 242 | 2 / 330 → 0 / 0 | FAIL |
| Part 2, 1 year/s, village streets | 14.70 → 13.80 | -0.90 | -6.1 | 0.51 → 0.46 | 68.0 → 72.5 | 23.6 → 21.6 | 30.4 → 27.5 | 61.2 → 42.0 | 0.92 → 0.91 | 4 / 172 → 3 / 116 | 1 / 61 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |

## Checks needing attention

- Part 2, 3 years/s, homeland — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 10 years/s, homeland — REVIEW (ms_over_33, p99_frame_ms)
- Part 2, 30 years/s, homeland — FAIL (ms_over_33, p95_frame_ms, years_per_second)
- Part 2, 30 years/s, planet view — FAIL (years_per_second)
- Part 2, 1 year/s, rain armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, river tool armed — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, close-up — FAIL (p95_frame_ms)
- Part 2, 1 year/s, regional — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, zoom from orbit to the land and back — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, planetwide flight — FAIL (avg_frame_ms, ms_over_100)
