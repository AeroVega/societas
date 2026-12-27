# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 8.22 → 8.55 | +0.33 | +4.1 | 1.11 → 3.18 | 121.7 → 116.9 | 11.8 → 11.9 | 21.5 → 22.8 | 1413.3 → 1595.7 | 0.36 → 0.35 | 3 / 1527 → 3 / 1719 | 2 / 1492 → 2 / 1685 | 1 / 1413 → 1 / 1596 | REVIEW |
| Part 2, 1 year/s, homeland | 6.13 → 7.19 | +1.06 | +17.2 | 0.77 → 0.80 | 163.0 → 139.1 | 9.7 → 12.6 | 16.6 → 19.1 | 48.7 → 49.1 | 0.93 → 0.92 | 2 / 91 → 2 / 81 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 3 years/s, homeland | 7.35 → 11.23 | +3.88 | +52.8 | 2.35 → 1.38 | 136.1 → 89.1 | 14.0 → 20.0 | 22.6 → 28.9 | 37.0 → 46.7 | 2.43 → 2.33 | 2 / 71 → 3 / 114 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 10 years/s, homeland | 12.02 → 13.81 | +1.79 | +14.9 | 1.10 → 0.77 | 83.2 → 72.4 | 22.3 → 27.3 | 32.9 → 51.8 | 85.8 → 80.2 | 5.27 → 4.05 | 6 / 363 → 10 / 556 | 5 / 327 → 8 / 490 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, homeland | 6.91 → 10.00 | +3.09 | +44.8 | 1.11 → 1.65 | 144.8 → 100.0 | 12.1 → 19.7 | 21.0 → 29.7 | 62.6 → 50.3 | 6.25 → 4.41 | 2 / 104 → 4 / 174 | 1 / 63 → 1 / 50 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 30 years/s, planet view | 2.88 → 2.97 | +0.09 | +3.1 | 0.13 → 0.73 | 346.9 → 336.3 | 3.9 → 4.0 | 13.6 → 14.8 | 18.6 → 23.8 | 7.50 → 4.50 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, rain armed | 8.67 → 12.23 | +3.56 | +41.1 | 1.29 → 1.62 | 115.4 → 81.8 | 16.0 → 23.9 | 23.0 → 33.4 | 43.0 → 43.4 | 1.01 → 0.97 | 1 / 43 → 8 / 282 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, river tool armed | 6.83 → 9.32 | +2.49 | +36.5 | 0.20 → 0.45 | 146.4 → 107.3 | 11.7 → 17.1 | 19.0 → 26.6 | 37.0 → 54.0 | 0.93 → 0.84 | 1 / 37 → 3 / 147 | 0 / 0 → 2 / 107 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, close-up | 7.20 → 10.99 | +3.79 | +52.6 | 0.20 → 2.54 | 138.9 → 91.0 | 11.2 → 19.6 | 19.9 → 28.2 | 52.5 → 47.0 | 0.94 → 0.86 | 2 / 88 → 3 / 147 | 1 / 53 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, regional | 6.96 → 10.99 | +4.03 | +57.9 | 0.42 → 1.86 | 143.7 → 91.0 | 11.5 → 20.7 | 19.8 → 31.1 | 74.7 → 65.3 | 0.94 → 0.86 | 3 / 173 → 6 / 237 | 2 / 133 → 2 / 126 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.03 → 10.79 | +3.75 | +53.3 | 0.27 → 1.06 | 142.2 → 92.7 | 13.3 → 23.9 | 21.0 → 48.0 | 134.8 → 79.1 | 0.92 → 0.87 | 4 / 220 → 13 / 646 | 1 / 135 → 5 / 310 | 1 / 135 → 0 / 0 | FAIL |
| Part 2, 1 year/s, planetwide flight | 6.84 → 11.89 | +5.04 | +73.7 | 0.13 → 1.41 | 146.1 → 84.1 | 13.7 → 20.9 | 24.6 → 44.2 | 202.6 → 163.1 | 0.87 → 0.84 | 5 / 569 → 10 / 748 | 5 / 568 → 5 / 549 | 2 / 330 → 3 / 354 | FAIL |
| Part 2, 1 year/s, village streets | 14.70 → 18.47 | +3.77 | +25.7 | 0.51 → 1.96 | 68.0 → 54.1 | 23.6 → 34.0 | 30.4 → 43.0 | 61.2 → 54.4 | 0.92 → 0.83 | 4 / 172 → 20 / 819 | 1 / 61 → 1 / 54 | 0 / 0 → 0 / 0 | FAIL |

## Checks needing attention

- Part 2, 1 season/s, homeland — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms)
- Part 2, 3 years/s, homeland — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 10 years/s, homeland — REVIEW (ms_over_33, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 30 years/s, homeland — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms, years_per_second)
- Part 2, 30 years/s, planet view — FAIL (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, years_per_second)
- Part 2, 1 year/s, rain armed — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, river tool armed — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, close-up — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, regional — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, zoom from orbit to the land and back — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, planetwide flight — FAIL (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, village streets — FAIL (avg_frame_ms, ms_over_33, p95_frame_ms, p99_frame_ms)
