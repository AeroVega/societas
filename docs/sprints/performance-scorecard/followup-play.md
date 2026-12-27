# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 7.60 → 8.57 | +0.97 | +12.7 | 0.20 → 1.39 | 131.5 → 116.7 | 10.0 → 11.1 | 17.9 → 19.8 | 1351.8 → 1579.9 | 0.36 → 0.36 | 2 / 1420 → 3 / 1689 | 2 / 1420 → 2 / 1655 | 1 / 1352 → 1 / 1580 | REVIEW |
| Part 2, 1 year/s, homeland | 6.35 → 6.28 | -0.07 | -1.1 | 0.88 → 1.64 | 157.4 → 159.2 | 10.5 → 10.8 | 17.4 → 16.5 | 56.4 → 37.6 | 0.95 → 0.93 | 2 / 93 → 1 / 38 | 1 / 56 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 3 years/s, homeland | 8.91 → 10.59 | +1.68 | +18.9 | 0.96 → 2.45 | 112.3 → 94.5 | 16.3 → 19.3 | 22.8 → 27.7 | 40.6 → 41.0 | 2.41 → 2.35 | 2 / 75 → 3 / 119 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 10 years/s, homeland | 12.24 → 12.92 | +0.68 | +5.6 | 0.45 → 0.50 | 81.7 → 77.4 | 22.7 → 24.8 | 46.2 → 46.6 | 112.1 → 70.6 | 4.66 → 4.49 | 9 / 520 → 12 / 605 | 5 / 323 → 5 / 309 | 1 / 112 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, homeland | 7.31 → 7.28 | -0.03 | -0.4 | 1.70 → 0.40 | 136.8 → 137.4 | 14.2 → 12.7 | 24.5 → 23.2 | 66.8 → 52.6 | 5.08 → 5.41 | 3 / 130 → 3 / 123 | 1 / 67 → 1 / 53 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, planet view | 2.87 → 2.88 | +0.01 | +0.4 | 0.63 → 0.01 | 348.3 → 347.0 | 3.7 → 3.8 | 12.6 → 12.7 | 21.9 → 20.3 | 5.00 → 5.00 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 8.74 → 9.18 | +0.44 | +5.1 | 1.21 → 0.68 | 114.4 → 108.9 | 16.6 → 17.3 | 23.4 → 25.3 | 40.2 → 41.3 | 1.00 → 1.09 | 1 / 40 → 1 / 47 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 1 year/s, river tool armed | 9.14 → 8.99 | -0.14 | -1.6 | 0.90 → 1.04 | 109.5 → 111.2 | 16.4 → 16.8 | 26.1 → 25.6 | 60.6 → 64.7 | 0.90 → 0.89 | 3 / 199 → 6 / 296 | 2 / 112 → 3 / 175 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.81 → 8.90 | +1.09 | +13.9 | 1.98 → 0.77 | 128.0 → 112.4 | 14.4 → 16.4 | 22.9 → 24.4 | 49.4 → 40.8 | 0.90 → 0.89 | 3 / 151 → 3 / 118 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 9.51 → 8.05 | -1.45 | -15.3 | 1.10 → 1.41 | 105.2 → 124.2 | 18.4 → 14.5 | 27.0 → 28.1 | 88.6 → 70.8 | 0.89 → 0.89 | 5 / 280 → 5 / 246 | 2 / 163 → 2 / 125 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 1 year/s, zoom from orbit to the land and back | 9.78 → 9.57 | -0.21 | -2.1 | 1.09 → 2.40 | 102.3 → 104.5 | 19.3 → 18.9 | 27.7 → 28.5 | 156.7 → 78.2 | 0.87 → 0.87 | 5 / 336 → 4 / 210 | 3 / 230 → 2 / 130 | 1 / 214 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 11.46 → 9.71 | -1.75 | -15.3 | 1.28 → 1.28 | 87.2 → 103.0 | 22.0 → 16.5 | 37.9 → 29.4 | 136.9 → 164.8 | 0.83 → 0.87 | 11 / 708 → 7 / 572 | 5 / 504 → 5 / 478 | 2 / 270 → 1 / 165 | REVIEW |
| Part 2, 1 year/s, village streets | 15.93 → 15.00 | -0.93 | -5.8 | 3.07 → 1.39 | 62.8 → 66.7 | 26.1 → 25.3 | 35.7 → 35.0 | 56.6 → 46.3 | 0.88 → 0.90 | 9 / 353 → 8 / 310 | 1 / 57 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |

## Checks needing attention

- Part 2, 1 season/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms)
- Part 2, 1 year/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms, p99_frame_ms)
- Part 2, 3 years/s, homeland — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
- Part 2, 10 years/s, homeland — REVIEW (ms_over_33)
- Part 2, 30 years/s, homeland — REVIEW (avg_frame_ms, p95_frame_ms)
- Part 2, 30 years/s, planet view — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms)
- Part 2, 1 year/s, river tool armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, close-up — REVIEW (avg_frame_ms, p95_frame_ms)
- Part 2, 1 year/s, zoom from orbit to the land and back — REVIEW (avg_frame_ms, ms_over_100, ms_over_33, p95_frame_ms, p99_frame_ms)
- Part 2, 1 year/s, planetwide flight — REVIEW (ms_over_100)
- Part 2, 1 year/s, village streets — REVIEW (avg_frame_ms, ms_over_33, p95_frame_ms)
