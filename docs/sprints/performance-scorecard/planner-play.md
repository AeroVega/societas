# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 8.09 → 7.70 | -0.39 | -4.8 | 0.41 → 0.01 | 123.7 → 129.9 | 11.3 → 10.2 | 20.0 → 18.1 | 1364.8 → 1360.1 | 0.36 → 0.36 | 2 / 1442 → 2 / 1437 | 2 / 1442 → 2 / 1437 | 1 / 1365 → 1 / 1360 | PASS |
| Part 2, 1 year/s, homeland | 6.14 → 6.16 | +0.01 | +0.2 | 0.09 → 0.02 | 162.8 → 162.4 | 10.2 → 10.0 | 16.1 → 16.1 | 36.8 → 40.9 | 0.95 → 0.93 | 1 / 37 → 1 / 41 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 3 years/s, homeland | 8.74 → 8.13 | -0.61 | -7.0 | 0.50 → 0.22 | 114.4 → 123.0 | 16.3 → 15.9 | 22.1 → 22.0 | 52.5 → 37.6 | 2.43 → 2.43 | 1 / 55 → 1 / 38 | 1 / 52 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 10 years/s, homeland | 12.31 → 12.33 | +0.02 | +0.1 | 0.37 → 0.31 | 81.2 → 81.1 | 21.7 → 22.1 | 44.3 → 48.0 | 70.4 → 64.9 | 4.82 → 4.93 | 7 / 445 → 8 / 434 | 4 / 240 → 6 / 359 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 30 years/s, homeland | 6.90 → 7.31 | +0.40 | +5.8 | 0.15 → 0.48 | 144.9 → 136.9 | 11.7 → 14.2 | 21.0 → 23.8 | 69.9 → 59.8 | 5.33 → 5.17 | 4 / 188 → 3 / 188 | 1 / 86 → 2 / 112 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, planet view | 2.86 → 2.88 | +0.02 | +0.7 | 0.06 → 0.01 | 350.1 → 347.7 | 3.8 → 3.8 | 11.7 → 12.9 | 17.5 → 21.1 | 5.25 → 5.00 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 1 year/s, rain armed | 8.26 → 8.50 | +0.24 | +2.9 | 1.05 → 0.84 | 121.1 → 117.7 | 16.4 → 16.1 | 22.2 → 22.6 | 46.6 → 37.2 | 1.02 → 1.12 | 4 / 156 → 1 / 37 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 7.72 → 7.67 | -0.05 | -0.6 | 0.96 → 0.81 | 129.6 → 130.4 | 13.4 → 14.0 | 20.8 → 23.0 | 44.9 → 49.8 | 0.92 → 0.89 | 2 / 85 → 4 / 169 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.99 → 7.76 | -0.22 | -2.8 | 0.07 → 0.19 | 125.2 → 128.8 | 14.7 → 14.4 | 22.0 → 19.7 | 45.2 → 39.5 | 0.92 → 0.91 | 2 / 74 → 2 / 76 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 1 year/s, regional | 7.63 → 8.49 | +0.85 | +11.1 | 0.47 → 0.60 | 131.0 → 117.9 | 14.3 → 15.2 | 21.6 → 23.1 | 76.4 → 73.1 | 0.92 → 0.89 | 3 / 161 → 5 / 243 | 2 / 127 → 1 / 73 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 8.24 → 8.49 | +0.25 | +3.1 | 0.41 → 0.26 | 121.4 → 117.7 | 16.3 → 17.8 | 24.9 → 27.2 | 64.6 → 62.8 | 0.90 → 0.89 | 2 / 143 → 4 / 193 | 2 / 119 → 1 / 63 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 9.12 → 8.87 | -0.25 | -2.8 | 0.42 → 0.21 | 109.6 → 112.7 | 16.4 → 15.5 | 26.6 → 26.3 | 90.0 → 83.1 | 0.91 → 0.90 | 6 / 406 → 6 / 358 | 4 / 322 → 3 / 242 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 1 year/s, village streets | 13.18 → 13.80 | +0.63 | +4.8 | 0.59 → 0.46 | 75.9 → 72.5 | 21.8 → 21.6 | 29.0 → 27.5 | 59.1 → 42.0 | 0.93 → 0.91 | 2 / 101 → 3 / 116 | 1 / 59 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |

## Checks needing attention

- Part 2, 30 years/s, homeland — REVIEW (p95_frame_ms)
- Part 2, 1 year/s, rain armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, river tool armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, regional — REVIEW (ms_over_33)
- Part 2, 1 year/s, zoom from orbit to the land and back — REVIEW (ms_over_33)
