# Native cost evidence

Existing interleaved repeats 1-3 use the same seed-1 saves and advance exactly 15 years. Times are ms per simulated year, excluding load, rendering, hashing and final serialization. Values below are median (range; sample SD). Repeat indices are shown as paired observations, not proof of statistical significance. Baseline is instrumented source `9f320cfb`; quotes changes dialogue only; ore includes both native fixes. Historical home, away and orbit use the baseline binary.

| Comparison | Reference | Comparison | Median change, ms/year (%) | Paired changes, ms/year |
| --- | ---: | ---: | ---: | --- |
| base to ore y550 | 118.79 (89.81-125.69; 19.04) | 99.84 (75.75-102.65; 14.79) | +18.95 (+16.0%) | +14.06, +18.95, +23.04 |
| base to ore y950 | 290.26 (213.24-330.69; 59.67) | 230.32 (170.37-242.44; 38.59) | +59.94 (+20.7%) | +42.87, +100.37, +47.82 |
| base to ore y1300 | 347.52 (270.88-432.28; 80.74) | 289.60 (221.19-306.80; 45.29) | +57.92 (+16.7%) | +49.69, +142.68, +40.73 |
| base to quotes y1300 | 347.52 (270.88-432.28; 80.74) | 310.50 (235.05-327.71; 49.29) | +37.02 (+10.7%) | +35.83, +121.78, +19.81 |
| quotes to ore y1300 | 310.50 (235.05-327.71; 49.29) | 289.60 (221.19-306.80; 45.29) | +20.90 (+6.7%) | +13.86, +20.90, +20.92 |
| home to full y1300 | 180.42 (159.84-243.88; 43.81) | 347.52 (270.88-432.28; 80.74) | -167.10 (-92.6%) | -111.04, -188.40, -167.10 |
| away to full y1300 | 146.74 (125.08-183.35; 29.45) | 347.52 (270.88-432.28; 80.74) | -200.79 (-136.8%) | -145.80, -248.93, -200.79 |
| orbit to full y1300 | 231.59 (215.14-340.39; 68.06) | 347.52 (270.88-432.28; 80.74) | -115.93 (-50.1%) | -55.74, -91.89, -115.93 |

In this earlier table, positive change means the comparison is faster; negative means it costs more. The shortcut rows price full rules relative to each shortcut, so their percentages use the shortcut as denominator. These are separate comparisons, not additive costs. The dialogue-only and incremental ore estimates are available only at year 1300; the total two-fix comparison also covers 550 and 950. Wide variation and overlapping ranges limit attribution, especially for the incremental ore change.

Pilot 0 was substantially slower: baseline 678.69 and quotes 665.32 ms/year, a 13.37 ms/year (1.97%) difference; snapshot publication was 29.19 and 13.48 ms respectively. It is retained in JSON but excluded from the repeat summaries, not treated as a clean confirmation.

At each starting year all full-rule baseline and ore repeats have identical output SHA-256, state hash, population, groups, records and annals; quotes also matches at 1300. Each shortcut is internally repeatable but differs from full in output bytes and state hash. At 1300 full ends with 14,326,206.785 people and 3,210 annals; home has 14,505,693.684 and 3,224, away 14,542,136.151 and 3,224, orbit 14,346,279.376 and 3,223. These checks establish equality or difference in recorded outputs and counts, not a separate field-by-field history audit.

Snapshot publication medians (range; sample SD), ms:
- base y550: 1.23 (1.01-1.44; 0.22)
- ore y550: 1.12 (0.97-1.43; 0.23)
- base y950: 8.09 (5.22-12.29; 3.56)
- ore y950: 6.25 (5.88-8.87; 1.63)
- base y1300: 7.66 (5.93-10.25; 2.17)
- quotes y1300: 8.30 (5.64-8.73; 1.67)
- ore y1300: 7.30 (6.52-7.51; 0.52)
- home y1300: 7.09 (5.42-11.18; 2.96)
- away y1300: 5.42 (5.23-10.17; 2.80)
- orbit y1300: 8.29 (5.72-11.60; 2.95)

## Separate controlled repeats 4-6 (year 1300)

These interleaved runs use the same save and 15-year interval. CPU probes recorded zero competing processes at each load; this does not rule out other machine variation. The old shortcuts use the baseline binary, while ore is the optimized full simulation. Median times are ms/year (range; sample SD); change is comparison minus reference, with percent relative to the reference median. Paired changes follow repeat order 4, 5, 6.

| Comparison | Reference | Comparison | Median change (%) | Paired changes, ms/year |
| --- | ---: | ---: | ---: | --- |
| base -> quotes | 279.09 (278.60-306.15; 15.77) | 252.96 (245.04-284.32; 20.77) | -26.13 (-9.4%) | -53.19, -34.04, +5.72 |
| quotes -> ore | 252.96 (245.04-284.32; 20.77) | 230.10 (222.64-231.57; 4.79) | -22.86 (-9.0%) | -30.32, -14.94, -52.75 |
| base -> ore | 279.09 (278.60-306.15; 15.77) | 230.10 (222.64-231.57; 4.79) | -48.99 (-17.6%) | -83.51, -48.99, -47.03 |
| home -> ore (full) | 182.60 (179.55-189.43; 5.06) | 230.10 (222.64-231.57; 4.79) | +47.50 (+26.0%) | +33.21, +47.50, +52.01 |
| away -> ore (full) | 126.31 (126.12-126.31; 0.11) | 230.10 (222.64-231.57; 4.79) | +103.79 (+82.2%) | +96.52, +103.79, +105.25 |
| orbit -> ore (full) | 231.06 (228.29-242.36; 7.46) | 230.10 (222.64-231.57; 4.79) | -0.96 (-0.4%) | -19.72, +1.81, +0.51 |

Full-rule outputs and state hashes match across base, quotes and ore and the earlier repeats; each shortcut again matches its own earlier output but differs from full. Shortcut comparisons therefore also reflect changed history, and are not additive. Three repeats do not establish significance; the base-to-quotes paired change reverses in repeat 6, and orbit and ore overlap.

The raw files, hashes, all repeated values, paired differences and percentages are preserved in [native.json](native.json). No additional benchmarks were run for this report; these observations on one machine do not establish significance or player-facing performance.
