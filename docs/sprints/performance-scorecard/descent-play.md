# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 8.06 → 6.28 | -1.78 | -22.1 | 0.18 → 0.07 | 124.1 → 159.2 | 11.9 → 10.2 | 20.1 → 16.8 | 1338.7 → 27.7 | 0.36 → 0.36 | 2 / 1426 → 0 / 0 | 2 / 1426 → 0 / 0 | 1 / 1339 → 0 / 0 | PASS |
| Part 2, 1 year/s, homeland | 6.15 → 6.24 | +0.09 | +1.4 | 0.07 → 0.06 | 162.6 → 160.3 | 10.0 → 10.1 | 16.3 → 18.0 | 41.7 → 40.7 | 0.93 → 0.93 | 2 / 76 → 1 / 41 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 3 years/s, homeland | 8.54 → 8.65 | +0.10 | +1.2 | 0.40 → 0.29 | 117.0 → 115.7 | 16.7 → 16.2 | 22.8 → 22.7 | 37.8 → 50.6 | 2.45 → 2.41 | 2 / 71 → 2 / 84 | 0 / 0 → 1 / 51 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 10 years/s, homeland | 12.60 → 12.55 | -0.04 | -0.3 | 0.19 → 0.72 | 79.4 → 79.7 | 23.6 → 23.4 | 34.4 → 40.0 | 74.8 → 75.1 | 4.80 → 4.85 | 8 / 425 → 10 / 498 | 5 / 353 → 3 / 202 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 30 years/s, homeland | 7.12 → 6.98 | -0.14 | -2.0 | 0.04 → 0.04 | 140.5 → 143.3 | 12.9 → 12.5 | 23.0 → 21.1 | 52.7 → 66.6 | 5.33 → 5.33 | 2 / 97 → 3 / 136 | 1 / 53 → 1 / 67 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 30 years/s, planet view | 2.88 → 2.93 | +0.05 | +1.6 | 0.49 → 0.32 | 346.9 → 341.5 | 3.9 → 4.2 | 13.3 → 13.1 | 24.6 → 21.0 | 5.25 → 5.25 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 8.69 → 9.22 | +0.53 | +6.1 | 0.26 → 0.23 | 115.1 → 108.5 | 16.5 → 17.5 | 25.6 → 27.1 | 61.8 → 69.2 | 1.00 → 1.00 | 5 / 231 → 3 / 156 | 2 / 114 → 2 / 121 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 7.36 → 7.18 | -0.18 | -2.4 | 1.24 → 0.66 | 135.9 → 139.3 | 13.5 → 12.3 | 21.7 → 20.8 | 34.5 → 39.7 | 0.91 → 0.92 | 2 / 69 → 2 / 74 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.84 → 7.93 | +0.09 | +1.2 | 0.04 → 0.47 | 127.6 → 126.1 | 14.7 → 14.0 | 23.7 → 22.6 | 35.3 → 45.3 | 0.91 → 0.92 | 1 / 35 → 4 / 171 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | FAIL |
| Part 2, 1 year/s, regional | 7.49 → 7.88 | +0.39 | +5.3 | 0.91 → 0.18 | 133.5 → 126.8 | 13.8 → 14.0 | 22.1 → 21.8 | 72.8 → 73.3 | 0.90 → 0.91 | 3 / 139 → 4 / 197 | 1 / 73 → 1 / 74 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 8.71 → 8.13 | -0.57 | -6.6 | 0.48 → 0.41 | 114.9 → 122.9 | 17.6 → 16.8 | 28.0 → 25.0 | 45.3 → 36.5 | 0.89 → 0.90 | 3 / 133 → 3 / 100 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 1 year/s, planetwide flight | 8.21 → 8.51 | +0.30 | +3.7 | 0.02 → 0.15 | 121.8 → 117.5 | 15.7 → 16.2 | 23.2 → 24.2 | 37.9 → 37.0 | 0.89 → 0.90 | 1 / 38 → 1 / 37 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 1 year/s, village streets | 13.74 → 13.48 | -0.26 | -1.9 | 0.37 → 0.46 | 72.8 → 74.2 | 21.7 → 21.8 | 29.2 → 27.1 | 40.2 → 45.2 | 0.90 → 0.91 | 3 / 116 → 2 / 79 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |

## Checks needing attention

- Part 2, 30 years/s, planet view — REVIEW (ms_over_100, ms_over_33)
- Part 2, 1 year/s, rain armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, river tool armed — REVIEW (avg_frame_ms, ms_over_33)
- Part 2, 1 year/s, close-up — FAIL (ms_over_33)
- Part 2, 1 year/s, regional — REVIEW (ms_over_33)
- Part 2, 1 year/s, village streets — REVIEW (ms_over_33)
