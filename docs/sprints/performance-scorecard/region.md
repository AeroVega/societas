# Region synchronization

Two rounds after [town planning](planner.md). Same full rules, seed 1 year 950, High, Godot 4.8 Forward+, 2560 × 1417 on the Ryzen 7 7800X3D and RX 9070 XT. The [protocol](../performance-scorecard.md) and gates are unchanged.

## What changed

1. Ordinary flights had no cinematic lookahead. Subsequent descents spent 25–36 ms synchronously preparing local river textures. While high and approaching a low destination within the existing 75% coverage margin, the game now requests the destination window on the existing worker. The same river geometry, texture resolution, serial check, main-thread upload and fallback for uncovered ground remain. Cinematic lookahead takes precedence.
2. A separate diagnostic of the intermediate build measured 10–13 ms resetting settlement ranges and 2–3 ms resetting scenery on each crossing. The existing quality refresh now reuses unchanged ranges. Settlement radius, preset or new models invalidate the cache. Scenery uses its existing band key. Visibility scans, chunk assignment and altitude-dependent shadow switches still run.

## Isolated flight

Three eight-second runs per version. Use the [isolated command](planner.md) with fresh output names. Medians below include the first frame. The control had temporary phase timers in a scratch copy. The first attempt to create that copy failed on text encoding before launch. The corrected probe used UTF-8.

| Version | Peak sync ms | Mean ms | FPS | p95 ms | p99 ms | Over 33 ms, count / ms | Over 50 ms | Over 100 ms |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Round 7 | 52.25 | 8.98 | 111.4 | 13.44 | 22.51 | 7 / 1758 | 5 / 1681 | 1 / 1402 |
| Round 8 | 26.89 | 10.54 | 94.9 | 14.95 | 31.27 | 8 / 1771 | 4 / 1625 | 1 / 1374 |
| Round 9 | 8.79 | 8.91 | 112.2 | 12.95 | 21.47 | 4 / 1502 | 2 / 1426 | 1 / 1350 |

The river-only version failed the isolated gate. GPU time rose from 6.28 to 8.11 ms across its three runs and render CPU time from 1.30 to 1.58 ms. Attribution is uncertain. The combined version passed, with peak sync 8.76–9.85 ms versus 51.54–54.50 ms initially. Some work moves into the society frame, whose median peak rose from 5.70 to 7.49 ms. Peak memory rose from 765 to 791 MB. The existing worker retains its last result box until the next request. Check image lifetimes before assuming all extra memory is transient. The long first sample with empty counters remains.

## Continuous play

Three uninstrumented control and candidate launches each used the standard profiler and `-Part2Play`, in control, candidate, candidate, control, control, candidate order. The [paired scorecard](region-play.md) returned 6 passes, 7 reviews and no failures.

- Flight peak region sync fell from 52.95 to 10.75 ms (−80%). Worst frame ranges separated, 76.77–89.67 versus 34.62–38.86 ms. Median worst frame fell from 88.12 to 37.42 ms, mean from 9.10 to 8.28 ms (109.9 to 120.8 FPS). Median frames over 33 ms went from 7 / 411 ms to 1 / 37 ms, over 50 ms from 3 / 248 ms to zero, and over 100 ms remained zero. Peak society frame rose from 4.74 to 6.01 ms. Median peak memory rose from 1115 to 1154 MB. Keep both changes for the repeatable flight improvement.
- Zoom peak sync fell from 35.94 to 26.54 ms. Worst frame fell from 64.56 to 40.34 ms, but one candidate reached 63.89 ms. Mean increased from 7.92 to 8.36 ms and p95 from 16.46 to 18.22 ms, crossing the 16.7 ms reference for 60 FPS. GPU medians rose from 6.34 to 6.66 ms with overlapping ranges. This is inconclusive for general zoom smoothness. Streets also need review (13.44 to 13.79 ms).
- The [full comparison to the original](region-full.md) returned 9 passes, 15 reviews and 3 failures. The same 3, 10 and 30 years/s homeland cases failed in round 7. The original sequential run hid the ground there. All three passed against the immediate full-rules control in unobstructed play.
- [Unobstructed play against the original](region-original.md) returned 2 passes, 6 reviews and 5 failures. Top-speed orbit still misses achieved speed, river preview and close-up miss frame budgets, and zoom and flight means remain higher even with shorter worst frames. The original used camera-dependent simulation. See [equal-work results](native.md).

Prioritize the unexplained first sample, then measure the lifetime of river images and separate zoom GPU work from the remaining entry cost. Do not infer that the additional memory is a leak from a peak alone.

## Safeguards

[Matched descent and ground views](region-views.jpg) compare round 7 and round 9. River bends, banks, roads, field patterns, settled housing and 17 greatox look comparable. The village was dense at frame 179 on the candidate and sparse on the control. Arrival timing has varied between earlier captures. [First Light, formation and the forest flyover](region-cinema.jpg) compare the prior unobstructed cinematic captures to this build. The cloud layers, canopy growth and lighting remain visible throughout sampled frames.

Script checks, smoke and flow passed including preset switches, shadows, camera controls, editing and saves. The existing shutdown diagnostics remain, including 15 and 55 leaked ObjectDB instances and one resource still in use. No native code changed. The three full runs produced identical saves to the original full-rules replay after 15 years from each of years 550, 950 and 1300. The four camera replays also produced a single identical hash.
