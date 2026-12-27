# Societas performance scorecard

1 baseline and 1 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 10.98 → 16.22 | +5.24 | +47.8 | n/a → n/a | 91.1 → 61.6 | 15.4 → 22.1 | 27.4 → 41.5 | 1584.2 → 1999.8 | 0.35 → 0.35 | 3 / 1715 → 8 / 2406 | 2 / 1681 → 3 / 2198 | 1 / 1584 → 2 / 2113 | REVIEW |
| Part 2, 1 year/s, homeland | 11.95 → 9.63 | -2.32 | -19.4 | n/a → n/a | 83.7 → 103.9 | 21.6 → 16.0 | 28.2 → 23.0 | 42.4 → 38.9 | 0.89 → 0.93 | 4 / 150 → 2 / 76 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 3 years/s, homeland | 13.45 → 13.07 | -0.39 | -2.9 | n/a → n/a | 74.3 → 76.5 | 27.5 → 25.7 | 37.4 → 34.6 | 70.8 → 57.9 | 2.04 → 1.96 | 12 / 517 → 7 / 289 | 2 / 137 → 1 / 58 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 10 years/s, homeland | 13.00 → 13.27 | +0.27 | +2.1 | n/a → n/a | 76.9 → 75.3 | 27.1 → 26.9 | 37.6 → 41.6 | 72.6 → 73.9 | 3.66 → 2.72 | 11 / 497 → 11 / 535 | 3 / 182 → 5 / 299 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 30 years/s, homeland | 10.69 → 13.04 | +2.35 | +21.9 | n/a → n/a | 93.5 → 76.7 | 19.5 → 26.6 | 29.9 → 50.6 | 59.6 → 117.0 | 3.83 → 3.41 | 6 / 283 → 13 / 746 | 3 / 165 → 7 / 519 | 0 / 0 → 1 / 117 | REVIEW |
| Part 2, 30 years/s, planet view | 3.79 → 3.31 | -0.48 | -12.7 | n/a → n/a | 263.5 → 301.8 | 6.5 → 5.2 | 16.7 → 15.5 | 25.6 → 30.6 | 3.50 → 4.50 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 12.94 → 12.93 | -0.02 | -0.1 | n/a → n/a | 77.3 → 77.4 | 26.1 → 26.8 | 32.6 → 37.3 | 40.3 → 54.0 | 0.97 → 1.01 | 6 / 221 → 11 / 428 | 0 / 0 → 1 / 54 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 11.17 → 12.98 | +1.81 | +16.2 | n/a → n/a | 89.6 → 77.1 | 21.4 → 27.4 | 32.0 → 39.6 | 80.2 → 73.6 | 0.81 → 0.77 | 6 / 281 → 13 / 599 | 1 / 80 → 3 / 209 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 13.51 → 13.85 | +0.34 | +2.5 | n/a → n/a | 74.0 → 72.2 | 26.1 → 25.9 | 31.9 → 35.3 | 40.8 → 43.7 | 0.79 → 0.78 | 4 / 149 → 11 / 404 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 12.40 → 10.33 | -2.07 | -16.7 | n/a → n/a | 80.6 → 96.8 | 23.0 → 18.7 | 31.7 → 30.4 | 56.6 → 74.8 | 0.76 → 0.83 | 5 / 220 → 6 / 303 | 1 / 57 → 3 / 186 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 14.57 → 13.44 | -1.13 | -7.8 | n/a → n/a | 68.6 → 74.4 | 25.5 → 27.0 | 35.6 → 39.4 | 915.1 → 67.2 | 0.81 → 0.59 | 7 / 1198 → 12 / 500 | 2 / 1000 → 2 / 127 | 1 / 915 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 12.72 → 14.58 | +1.85 | +14.6 | n/a → n/a | 78.6 → 68.6 | 25.1 → 31.4 | 41.0 → 50.1 | 136.9 → 281.3 | 0.80 → 0.85 | 16 / 979 → 21 / 1431 | 5 / 575 → 6 / 818 | 5 / 575 → 5 / 768 | REVIEW |
| Part 2, 1 year/s, village streets | 22.28 → 20.81 | -1.47 | -6.6 | n/a → n/a | 44.9 → 48.1 | 38.1 → 35.4 | 60.0 → 44.9 | 94.1 → 52.8 | 0.74 → 0.83 | 34 / 1462 → 24 / 978 | 7 / 457 → 1 / 53 | 0 / 0 → 0 / 0 | REVIEW |

## Checks needing attention

- Part 2, 1 season/s, homeland — REVIEW (fewer than three runs)
- Part 2, 1 year/s, homeland — REVIEW (fewer than three runs)
- Part 2, 3 years/s, homeland — REVIEW (fewer than three runs)
- Part 2, 10 years/s, homeland — REVIEW (fewer than three runs)
- Part 2, 30 years/s, homeland — REVIEW (fewer than three runs)
- Part 2, 30 years/s, planet view — REVIEW (fewer than three runs)
- Part 2, 1 year/s, rain armed — REVIEW (fewer than three runs)
- Part 2, 1 year/s, river tool armed — REVIEW (fewer than three runs)
- Part 2, 1 year/s, close-up — REVIEW (fewer than three runs)
- Part 2, 1 year/s, regional — REVIEW (fewer than three runs)
- Part 2, 1 year/s, zoom from orbit to the land and back — REVIEW (fewer than three runs)
- Part 2, 1 year/s, planetwide flight — REVIEW (fewer than three runs)
- Part 2, 1 year/s, village streets — REVIEW (fewer than three runs)
