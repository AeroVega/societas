# Societas performance scorecard

3 baseline and 3 latest runs, 2560x1417, High, AMD Ryzen 7 7800X3D 8-Core Processor, AMD Radeon RX 9070 XT.

Medians across runs. Each pair reads baseline → latest. SD is the sample standard deviation. Hitches show count and total frame time in ms above each strict threshold. Thresholds overlap. REVIEW indicates noise or an isolated miss. PASS checks regression budgets only.

| Scenario | Mean ms | Δ ms | Δ % | SD ms | FPS | p95 ms | p99 ms | Worst ms | Years/s | >33 count / ms | >50 count / ms | >100 count / ms | Result |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Part 2, 1 season/s, homeland | 8.14 → 7.48 | -0.66 | -8.1 | 0.52 → 0.05 | 122.9 → 133.8 | 11.1 → 9.9 | 19.2 → 18.1 | 1397.1 → 1315.4 | 0.36 → 0.36 | 2 / 1467 → 2 / 1394 | 2 / 1467 → 2 / 1394 | 1 / 1397 → 1 / 1315 | PASS |
| Part 2, 1 year/s, homeland | 6.13 → 6.11 | -0.02 | -0.3 | 0.03 → 0.04 | 163.0 → 163.6 | 9.8 → 10.3 | 15.6 → 16.8 | 37.8 → 33.6 | 0.94 → 0.93 | 1 / 39 → 1 / 34 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 3 years/s, homeland | 8.05 → 8.14 | +0.09 | +1.1 | 0.48 → 0.43 | 124.2 → 122.8 | 15.3 → 15.9 | 22.6 → 24.0 | 40.9 → 63.4 | 2.41 → 2.45 | 1 / 41 → 2 / 100 | 0 / 0 → 1 / 63 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 10 years/s, homeland | 12.38 → 12.23 | -0.15 | -1.2 | 0.88 → 0.30 | 80.8 → 81.8 | 22.4 → 22.7 | 40.9 → 33.8 | 70.0 → 66.5 | 4.97 → 4.82 | 8 / 462 → 7 / 359 | 6 / 362 → 4 / 219 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 30 years/s, homeland | 7.12 → 6.83 | -0.29 | -4.1 | 0.22 → 0.06 | 140.5 → 146.5 | 12.8 → 11.6 | 20.4 → 21.1 | 47.8 → 70.4 | 5.41 → 5.33 | 3 / 124 → 3 / 146 | 0 / 0 → 1 / 87 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 30 years/s, planet view | 2.86 → 2.86 | +0.00 | +0.1 | 0.02 → 0.32 | 349.7 → 349.4 | 3.8 → 3.8 | 12.3 → 11.5 | 21.7 → 22.2 | 5.00 → 5.25 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, rain armed | 9.53 → 8.46 | -1.07 | -11.3 | 0.88 → 0.20 | 104.9 → 118.3 | 18.6 → 17.2 | 27.8 → 24.6 | 53.6 → 70.4 | 1.12 → 1.00 | 3 / 142 → 2 / 109 | 1 / 54 → 1 / 70 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, river tool armed | 7.06 → 7.63 | +0.57 | +8.1 | 0.48 → 0.36 | 141.7 → 131.1 | 12.9 → 14.1 | 21.2 → 23.5 | 36.5 → 41.5 | 0.92 → 0.92 | 1 / 36 → 1 / 42 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, close-up | 7.83 → 8.09 | +0.26 | +3.3 | 0.11 → 0.30 | 127.7 → 123.7 | 14.9 → 15.0 | 22.6 → 22.1 | 32.0 → 48.6 | 0.91 → 0.92 | 0 / 0 → 2 / 84 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, regional | 7.22 → 7.58 | +0.36 | +5.0 | 0.77 → 0.50 | 138.6 → 132.0 | 13.0 → 13.7 | 21.9 → 23.4 | 60.9 → 63.8 | 0.88 → 0.92 | 4 / 195 → 4 / 214 | 2 / 116 → 2 / 135 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, zoom from orbit to the land and back | 7.92 → 8.36 | +0.44 | +5.6 | 0.68 → 0.73 | 126.3 → 119.6 | 16.5 → 18.2 | 23.8 → 26.8 | 64.6 → 40.3 | 0.89 → 0.89 | 3 / 175 → 3 / 107 | 2 / 116 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |
| Part 2, 1 year/s, planetwide flight | 9.10 → 8.28 | -0.82 | -9.0 | 0.10 → 0.35 | 109.8 → 120.8 | 17.3 → 15.1 | 27.7 → 25.4 | 88.1 → 37.4 | 0.89 → 0.91 | 7 / 411 → 1 / 37 | 3 / 248 → 0 / 0 | 0 / 0 → 0 / 0 | PASS |
| Part 2, 1 year/s, village streets | 13.44 → 13.79 | +0.35 | +2.6 | 0.30 → 0.55 | 74.4 → 72.5 | 21.8 → 22.0 | 29.2 → 29.4 | 43.3 → 42.9 | 0.91 → 0.92 | 2 / 77 → 3 / 113 | 0 / 0 → 0 / 0 | 0 / 0 → 0 / 0 | REVIEW |

## Checks needing attention

- Part 2, 30 years/s, planet view — REVIEW (avg_frame_ms, ms_over_100, ms_over_33)
- Part 2, 1 year/s, rain armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, river tool armed — REVIEW (ms_over_33)
- Part 2, 1 year/s, close-up — REVIEW (ms_over_33)
- Part 2, 1 year/s, regional — REVIEW (ms_over_33)
- Part 2, 1 year/s, zoom from orbit to the land and back — REVIEW (ms_over_33)
- Part 2, 1 year/s, village streets — REVIEW (ms_over_33)
