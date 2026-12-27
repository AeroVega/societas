# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 8.22 → 6.28 | -1.94 | -23.6 | 1.11 → 0.07 | 121.7 → 159.2 | 11.8 → 10.2 | 21.5 → 16.8 | 1413.3 → 27.7 | 0.36 → 0.36 | 3 / 1527 → 0 / 0 | 2 / 1492 → 0 / 0 | 1 / 1413 → 0 / 0 | PASS |
| Part 2, 1 year/s, homeland | 6.13 → 6.24 | +0.10 | +1.7 | 0.77 → 0.06 | 163.0 → 160.3 | 9.7 → 10.1 | 16.6 → 18.0 | 48.7 → 40.7 | 0.93 → 0.93 | 2 / 91 → 1 / 41 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 3 years/s, homeland | 7.35 → 8.65 | +1.30 | +17.7 | 2.35 → 0.29 | 136.1 → 115.7 | 14.0 → 16.2 | 22.6 → 22.7 | 37.0 → 50.6 | 2.43 → 2.41 | 2 / 71 → 2 / 84 | 0 / 0 → 1 / 51 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 10 years/s, homeland | 12.02 → 12.55 | +0.53 | +4.4 | 1.10 → 0.72 | 83.2 → 79.7 | 22.3 → 23.4 | 32.9 → 40.0 | 85.8 → 75.1 | 5.27 → 4.85 | 6 / 363 → 10 / 498 | 5 / 327 → 3 / 202 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, homeland | 6.91 → 6.98 | +0.07 | +1.0 | 1.11 → 0.04 | 144.8 → 143.3 | 12.1 → 12.5 | 21.0 → 21.1 | 62.6 → 66.6 | 6.25 → 5.33 | 2 / 104 → 3 / 136 | 1 / 63 → 1 / 67 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, planet view | 2.88 → 2.93 | +0.05 | +1.6 | 0.13 → 0.32 | 346.9 → 341.5 | 3.9 → 4.2 | 13.6 → 13.1 | 18.6 → 21.0 | 7.50 → 5.25 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, rain armed | 8.67 → 9.22 | +0.55 | +6.4 | 1.29 → 0.23 | 115.4 → 108.5 | 16.0 → 17.5 | 23.0 → 27.1 | 43.0 → 69.2 | 1.01 → 1.00 | 1 / 43 → 3 / 156 | 0 / 0 → 2 / 121 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 6.83 → 7.18 | +0.35 | +5.1 | 0.20 → 0.66 | 146.4 → 139.3 | 11.7 → 12.3 | 19.0 → 20.8 | 37.0 → 39.7 | 0.93 → 0.92 | 1 / 37 → 2 / 74 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.20 → 7.93 | +0.73 | +10.2 | 0.20 → 0.47 | 138.9 → 126.1 | 11.2 → 14.0 | 19.9 → 22.6 | 52.5 → 45.3 | 0.94 → 0.92 | 2 / 88 → 4 / 171 | 1 / 53 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, regional | 6.96 → 7.88 | +0.92 | +13.3 | 0.42 → 0.18 | 143.7 → 126.8 | 11.5 → 14.0 | 19.8 → 21.8 | 74.7 → 73.3 | 0.94 → 0.91 | 3 / 173 → 4 / 197 | 2 / 133 → 1 / 74 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.03 → 8.13 | +1.10 | +15.6 | 0.27 → 0.41 | 142.2 → 122.9 | 13.3 → 16.8 | 21.0 → 25.0 | 134.8 → 36.5 | 0.92 → 0.90 | 4 / 220 → 3 / 100 | 1 / 135 → 0 / 0 | 1 / 135 → 0 / 0 | FAIL |
| Part 2, 1 year/s, planetwide flight | 6.84 → 8.51 | +1.67 | +24.4 | 0.13 → 0.15 | 146.1 → 117.5 | 13.7 → 16.2 | 24.6 → 24.2 | 202.6 → 37.0 | 0.87 → 0.90 | 5 / 569 → 1 / 37 | 5 / 568 → 0 / 0 | 2 / 330 → 0 / 0 | FAIL |
| Part 2, 1 year/s, village streets | 14.70 → 13.48 | -1.22 | -8.3 | 0.51 → 0.46 | 68.0 → 74.2 | 23.6 → 21.8 | 30.4 → 27.1 | 61.2 → 45.2 | 0.92 → 0.91 | 4 / 172 → 2 / 79 | 1 / 61 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |

## Checks needing attention

- Part 2, 3 years/s, homeland — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 10 years/s, homeland — REVIEW (ms_over_33, p99_frame_ms)
- Part 2, 30 years/s, homeland — REVIEW (p95_frame_ms)
- Part 2, 30 years/s, planet view — FAIL (ms_over_100, ms_over_33, years_per_second)
- Part 2, 1 year/s, rain armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, river tool armed — REVIEW (avg_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, close-up — FAIL (ms_over_33, p95_frame_ms)
- Part 2, 1 year/s, regional — FAIL (p95_frame_ms)
- Part 2, 1 year/s, zoom from orbit to the land and back — FAIL (avg_frame_ms, p95_frame_ms)
- Part 2, 1 year/s, planetwide flight — FAIL (avg_frame_ms, ms_over_100)
