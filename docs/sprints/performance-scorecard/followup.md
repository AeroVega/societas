# Seven-scenario follow-up

The clearest gains are lower peak road upload cost and shorter zoom handoffs. Flight still stalls and the full simulation still limits top speed. Keep the original budgets.

## Equal-work comparison

P is the previous full-rules build, saved before these edits. C is the new candidate. Three High runs per build in C, P, P, C, C, P order used the same year-950 save, route, speed requests, HUD, Vulkan viewport and eight-second segments as the [original protocol](../performance-scorecard.md). Medians below compare the preceding implementation with this one. The [paired scorecard](followup-play.md) has all 13 paths including deviations, percentiles and individual hitch durations. Two passed and eleven require review. No paired gate failed. These are small samples with changing system load.

| Scenario | Mean ms | FPS | Worst ms | Interpretation |
|---|---:|---:|---:|---|
| Homeland 30 | 7.31 → 7.28 | 137 → 137 | 67 → 53 | 5.08 → 5.41 years/s, noisy |
| Orbit 30 | 2.87 → 2.88 | 348 → 347 | 22 → 20 | Unchanged 5 years/s |
| River preview | 9.14 → 8.99 | 109 → 111 | 61 → 65 | Time in >33 ms frames increased from 199 to 296 ms |
| Regional | 9.51 → 8.05 | 105 → 124 | 89 → 71 | Passed, p99 still 28 ms |
| Zoom | 9.78 → 9.57 | 102 → 104 | 157 → 78 | Median cumulative >33 ms duration fell 336 → 210 ms |
| Flight | 11.46 → 9.71 | 87 → 103 | 137 → 165 | Fewer long frames but a worse median maximum |
| Streets | 15.93 → 15.00 | 63 → 67 | 57 → 46 | Median >33 ms count 9 → 8 and total 353 → 310 ms |

## What changed

- A separate instrumented copy ran the 1 year/s paths. Far-road upload alone took 23.6–29.1 ms on several views. Each road quad now shares the two diagonal vertices via [Godot mesh indices](https://docs.godotengine.org/en/4.8/classes/class_arraymesh.html). The same triangles use corners 0,1,2 and 1,3,2 in the original order, with the same UVs, normals and pavement values. No sharing across segments. Median peak place uploads fell 28.8 → 20.1 ms for rivers, 31.4 → 21.3 for regional, 35.3 → 20.7 for zoom and 29.6 → 21.7 for streets.
- Zoom teardown spent 14.4 ms dropping slots and 10.7 ms in the group of operations including clearance and layout release. After joining the producer, the main thread now detaches these CPU containers, resets the live state and releases the last references on a worker. Only one retired layout can be outstanding. This trades temporary memory overlap for less blocking. Nodes, meshes and uploads stay on the main thread. Peak zoom sync went from 70–184 to 39–52 ms. The two presentation changes were tested together.
- Seasonal speech now constructs options once per role during the search for an unused line. Option text and order, keys, attempts, roles and fallback are unchanged. The 265 string literals matched in order. Three alternate-order, 15-year native pairs at year 1300 were all faster, 218.68 → 213.66 ms/year by medians (−2.3%). All output hashes matched. This completes the third native round. A request for 30 years/s still exceeds the machine's capacity.

## Remaining failures and checks

Against the [original shortcut build](followup-original.md), top-speed homeland and streets moved from FAIL to REVIEW. Orbit throughput, river, regional, zoom and flight still fail. Close-up also failed this comparison. Its mean went from 7.20 to 8.90 ms while GPU estimates rose from about 6.0 to 7.2 ms at similar primitive counts. The concurrent P control ranged from 7.8 to 11.2 ms. Attribution is inconclusive. Histories diverge as top speeds differ. Flight still draws about 1.26 million primitives versus 0.93–0.98 million on the original trajectory.

The [complete rerun](followup-full.md) returned a failing gate with 9 passes, 14 reviews and 4 failures at 1, 3, 10 and 30 years/s homeland. The original sequential baseline hid the ground on this stretch. Keep those misses visible. Compare unobstructed play for the more representative cost. No thresholds or quality settings changed.

All 650 native tests, Godot script checks, smoke and flow passed. The previously observed shutdown warnings remain. Full saves at years 550, 950 and 1300 plus 15 years matched the original full simulation. All four observation replays matched. [Settled views and first zoom](followup-views.jpg) show comparable terrain, river, houses and 17 greatox. At frame 179 the first candidate zoom was sparse while P had filled in. The [repeat](followup-zoom.jpg) ended sparse on both. Visible pop-in remains unresolved. The previous cinematic captures were not repeated in this pass.

Prioritize interruptible layout batches with generation checks next. In the diagnostic flight the worker join alone reached 61 ms. All six paired worst flight frames were dominated by region sync, with overlapping ranges and a 192 ms candidate outlier. The remaining river peaks include 26–31 ms society sync. Split this phase further before changing preview behavior. Preserve visible geometry until replacements are ready. This pass stops at the sprint's round limit.

Reproduce from the [performance instructions](../performance-scorecard.md) using separate output folders with `-Part2Play` for the paired comparison, then the default full suite. For the focused diagnostic use `-Only "1 year/s,"` with `-DismissNaming`. The first scratch instrumentation attempt stopped on two matching road upload sites before running. The corrected probe measured the live upload site. The temporary extra counters are recorded in the phase JSON.
