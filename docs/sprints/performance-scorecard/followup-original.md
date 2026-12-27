# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 8.22 → 8.57 | +0.35 | +4.3 | 1.11 → 1.39 | 121.7 → 116.7 | 11.8 → 11.1 | 21.5 → 19.8 | 1413.3 → 1579.9 | 0.36 → 0.36 | 3 / 1527 → 3 / 1689 | 2 / 1492 → 2 / 1655 | 1 / 1413 → 1 / 1580 | REVIEW |
| Part 2, 1 year/s, homeland | 6.13 → 6.28 | +0.15 | +2.4 | 0.77 → 1.64 | 163.0 → 159.2 | 9.7 → 10.8 | 16.6 → 16.5 | 48.7 → 37.6 | 0.93 → 0.93 | 2 / 91 → 1 / 38 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 3 years/s, homeland | 7.35 → 10.59 | +3.24 | +44.1 | 2.35 → 2.45 | 136.1 → 94.5 | 14.0 → 19.3 | 22.6 → 27.7 | 37.0 → 41.0 | 2.43 → 2.35 | 2 / 71 → 3 / 119 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 10 years/s, homeland | 12.02 → 12.92 | +0.90 | +7.5 | 1.10 → 0.50 | 83.2 → 77.4 | 22.3 → 24.8 | 32.9 → 46.6 | 85.8 → 70.6 | 5.27 → 4.49 | 6 / 363 → 12 / 605 | 5 / 327 → 5 / 309 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, homeland | 6.91 → 7.28 | +0.37 | +5.4 | 1.11 → 0.40 | 144.8 → 137.4 | 12.1 → 12.7 | 21.0 → 23.2 | 62.6 → 52.6 | 6.25 → 5.41 | 2 / 104 → 3 / 123 | 1 / 63 → 1 / 53 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, planet view | 2.88 → 2.88 | -0.00 | -0.0 | 0.13 → 0.01 | 346.9 → 347.0 | 3.9 → 3.8 | 13.6 → 12.7 | 18.6 → 20.3 | 7.50 → 5.00 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, rain armed | 8.67 → 9.18 | +0.52 | +6.0 | 1.29 → 0.68 | 115.4 → 108.9 | 16.0 → 17.3 | 23.0 → 25.3 | 43.0 → 41.3 | 1.01 → 1.09 | 1 / 43 → 1 / 47 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 6.83 → 8.99 | +2.16 | +31.7 | 0.20 → 1.04 | 146.4 → 111.2 | 11.7 → 16.8 | 19.0 → 25.6 | 37.0 → 64.7 | 0.93 → 0.89 | 1 / 37 → 6 / 296 | 0 / 0 → 3 / 175 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, close-up | 7.20 → 8.90 | +1.70 | +23.6 | 0.20 → 0.77 | 138.9 → 112.4 | 11.2 → 16.4 | 19.9 → 24.4 | 52.5 → 40.8 | 0.94 → 0.89 | 2 / 88 → 3 / 118 | 1 / 53 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, regional | 6.96 → 8.05 | +1.09 | +15.7 | 0.42 → 1.41 | 143.7 → 124.2 | 11.5 → 14.5 | 19.8 → 28.1 | 74.7 → 70.8 | 0.94 → 0.89 | 3 / 173 → 5 / 246 | 2 / 133 → 2 / 125 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.03 → 9.57 | +2.54 | +36.1 | 0.27 → 2.40 | 142.2 → 104.5 | 13.3 → 18.9 | 21.0 → 28.5 | 134.8 → 78.2 | 0.92 → 0.87 | 4 / 220 → 4 / 210 | 1 / 135 → 2 / 130 | 1 / 135 → 0 / 0 | FAIL |
| Part 2, 1 year/s, planetwide flight | 6.84 → 9.71 | +2.87 | +42.0 | 0.13 → 1.28 | 146.1 → 103.0 | 13.7 → 16.5 | 24.6 → 29.4 | 202.6 → 164.8 | 0.87 → 0.87 | 5 / 569 → 7 / 572 | 5 / 568 → 5 / 478 | 2 / 330 → 1 / 165 | FAIL |
| Part 2, 1 year/s, village streets | 14.70 → 15.00 | +0.30 | +2.0 | 0.51 → 1.39 | 68.0 → 66.7 | 23.6 → 25.3 | 30.4 → 35.0 | 61.2 → 46.3 | 0.92 → 0.90 | 4 / 172 → 8 / 310 | 1 / 61 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |

## Checks needing attention

- Part 2, 1 season/s, homeland — REVIEW (avg_frame_ms)
- Part 2, 1 year/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms)
- Part 2, 3 years/s, homeland — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 10 years/s, homeland — REVIEW (ms_over_33, p99_frame_ms)
- Part 2, 30 years/s, homeland — REVIEW (p95_frame_ms)
- Part 2, 30 years/s, planet view — FAIL (years_per_second)
- Part 2, 1 year/s, rain armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, river tool armed — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, close-up — FAIL (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, regional — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, zoom from orbit to the land and back — FAIL (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, planetwide flight — FAIL (avg_frame_ms, ms_over_100, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, village streets — REVIEW (avg_frame_ms, ms_over_33)
