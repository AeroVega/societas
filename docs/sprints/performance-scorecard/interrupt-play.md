# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 8.57 → 8.55 | -0.02 | -0.2 | 1.39 → 3.18 | 116.7 → 116.9 | 11.1 → 11.9 | 19.8 → 22.8 | 1579.9 → 1595.7 | 0.36 → 0.35 | 3 / 1689 → 3 / 1719 | 2 / 1655 → 2 / 1685 | 1 / 1580 → 1 / 1596 | REVIEW |
| Part 2, 1 year/s, homeland | 6.28 → 7.19 | +0.91 | +14.4 | 1.64 → 0.80 | 159.2 → 139.1 | 10.8 → 12.6 | 16.5 → 19.1 | 37.6 → 49.1 | 0.93 → 0.92 | 1 / 38 → 2 / 81 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 3 years/s, homeland | 10.59 → 11.23 | +0.64 | +6.1 | 2.45 → 1.38 | 94.5 → 89.1 | 19.3 → 20.0 | 27.7 → 28.9 | 41.0 → 46.7 | 2.35 → 2.33 | 3 / 119 → 3 / 114 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 10 years/s, homeland | 12.92 → 13.81 | +0.88 | +6.8 | 0.50 → 0.77 | 77.4 → 72.4 | 24.8 → 27.3 | 46.6 → 51.8 | 70.6 → 80.2 | 4.49 → 4.05 | 12 / 605 → 10 / 556 | 5 / 309 → 8 / 490 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, homeland | 7.28 → 10.00 | +2.72 | +37.4 | 0.40 → 1.65 | 137.4 → 100.0 | 12.7 → 19.7 | 23.2 → 29.7 | 52.6 → 50.3 | 5.41 → 4.41 | 3 / 123 → 4 / 174 | 1 / 53 → 1 / 50 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, planet view | 2.88 → 2.97 | +0.09 | +3.2 | 0.01 → 0.73 | 347.0 → 336.3 | 3.8 → 4.0 | 12.7 → 14.8 | 20.3 → 23.8 | 5.00 → 4.50 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 9.18 → 12.23 | +3.04 | +33.1 | 0.68 → 1.62 | 108.9 → 81.8 | 17.3 → 23.9 | 25.3 → 33.4 | 41.3 → 43.4 | 1.09 → 0.97 | 1 / 47 → 8 / 282 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 8.99 → 9.32 | +0.33 | +3.7 | 1.04 → 0.45 | 111.2 → 107.3 | 16.8 → 17.1 | 25.6 → 26.6 | 64.7 → 54.0 | 0.89 → 0.84 | 6 / 296 → 3 / 147 | 3 / 175 → 2 / 107 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 8.90 → 10.99 | +2.09 | +23.5 | 0.77 → 2.54 | 112.4 → 91.0 | 16.4 → 19.6 | 24.4 → 28.2 | 40.8 → 47.0 | 0.89 → 0.86 | 3 / 118 → 3 / 147 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 8.05 → 10.99 | +2.93 | +36.4 | 1.41 → 1.86 | 124.2 → 91.0 | 14.5 → 20.7 | 28.1 → 31.1 | 70.8 → 65.3 | 0.89 → 0.86 | 5 / 246 → 6 / 237 | 2 / 125 → 2 / 126 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 9.57 → 10.79 | +1.21 | +12.7 | 2.40 → 1.06 | 104.5 → 92.7 | 18.9 → 23.9 | 28.5 → 48.0 | 78.2 → 79.1 | 0.87 → 0.87 | 4 / 210 → 13 / 646 | 2 / 130 → 5 / 310 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 9.71 → 11.89 | +2.17 | +22.4 | 1.28 → 1.41 | 103.0 → 84.1 | 16.5 → 20.9 | 29.4 → 44.2 | 164.8 → 163.1 | 0.87 → 0.84 | 7 / 572 → 10 / 748 | 5 / 478 → 5 / 549 | 1 / 165 → 3 / 354 | REVIEW |
| Part 2, 1 year/s, village streets | 15.00 → 18.47 | +3.47 | +23.1 | 1.39 → 1.96 | 66.7 → 54.1 | 25.3 → 34.0 | 35.0 → 43.0 | 46.3 → 54.4 | 0.90 → 0.83 | 8 / 310 → 20 / 819 | 0 / 0 → 1 / 54 | 0 / 0 → 0 / 0 | FAIL |

## Checks needing attention

- Part 2, 1 season/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms)
- Part 2, 3 years/s, homeland — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 10 years/s, homeland — REVIEW (ms_over_33, p99_frame_ms)
- Part 2, 30 years/s, homeland — FAIL (avg_frame_ms, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 30 years/s, planet view — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 1 year/s, rain armed — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, river tool armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, close-up — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, regional — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, zoom from orbit to the land and back — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, planetwide flight — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, village streets — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
