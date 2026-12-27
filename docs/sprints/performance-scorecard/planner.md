# Interrupting individual town plans

The two rounds following [interruptible settlements](interrupt.md) use the retained round 4 build as their immediate control. Round 5 was reverted. All three versions use full simulation, High, Godot 4.8 Forward+, 2560 × 1417, the same seed 1 year-950 save and the same camera route. The machine has a Ryzen 7 7800X3D and Radeon RX 9070 XT.

## What held up the camera

In a diagnostic copy, the worker recorded timestamps at operation boundaries. The main thread read them **after** joining. In all three isolated control flights the slowest exit was already inside parallel village prefetch when the camera left. Finishing that call alone could take longer than the nominal 90 ms batch limit. Checking only between villages missed it.

**Round 6.** One atomic cancellation flag now reaches the script and native planners. Each parallel task can skip an obsolete plan, and a running planner checks before expanding the next street or filling a stretch of plots. The request stays cancelled until every worker has returned. Incomplete plans never replace cached footprints. Uncancelled calls use the same geometry, terrain samples and ordering. The three prefetch waits dropped to 0.23–0.37 ms. The longest remaining exits were inside ruin placement in all three runs.

**Round 7.** A ruin sometimes needs the complete footprint of an adjacent town. That lookup now participates in cancellation, as does the search for a clear site around the town. The script abandons the discarded result before reading its position or fitting models. Ordinary work still checks all nearby plots and keeps ruins clear of occupied ground. These changes only affect discarded presentation work. The direct town-plan queries for surveys and other callers still run to completion.

## Isolated flight

Three launches per version, each with two close-view exits. The table gives medians of per-run metrics. Each timing column is in milliseconds. Join is part of clear, which is part of region sync. The diagnostic timestamps on the control and round 6 add some overhead. Use the clean continuous comparisons below for whole-game performance.

| Version | Peak join | Peak clear | Peak region sync | Mean | FPS | p95 | p99 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Control | 201.14 | 203.17 | 219.83 | 8.98 | 111.4 | 12.37 | 25.99 |
| Round 6 | 13.11 | 15.68 | 53.82 | 8.90 | 112.3 | 12.30 | 24.02 |
| Round 7 | 0.17 | 2.81 | 50.28 | 8.94 | 111.8 | 13.26 | 22.30 |

Peak joins ranged from 196–266 ms, then 10–24 ms, then 0.09–0.27 ms. Median count and total duration over 33 ms changed from 7 / 1958 ms to 6 / 1694 ms, over 50 ms from 6 / 1922 ms to 5 / 1646 ms and over 100 ms from 2 / 1647 ms to 1 / 1386 ms. The long first sample with empty phase counters stayed in every run. The p95 increase of 0.90 ms and comparable average FPS limit the claim to avoiding long waits. A 16.7 ms frame is a 60 FPS reference, not a deadline the engine always meets.

Use the [suite instructions](../performance-scorecard.md) for the builds and saves. After building each version, run the following from its root with a fresh output name for each repeat.

```powershell
./tools/benchmark.ps1 -NoBuild -Windowed -Profile -Part2Save "$pwd/build/seed1_y950.societas" -DismissNaming -Only 'planetwide flight' -SegmentSeconds 8 -Out build/flight-1.json
```

Inspect `segments[0].main_thread.places_join.max_ms`, `places_clear.max_ms` and `region_sync_view.max_ms`. The temporary phase probes are unnecessary for those measurements.

## Continuous play

Three clean launches on each version used the [standard play suite](../performance-scorecard.md) in control, final, control, final, final, control order. No temporary probes were active. The [paired comparison](planner-play.md) returned 8 passes, 5 reviews and no failures.

- Flight peak joins fell from 74.47, 4.45 and 16.26 ms to 2.00, 0.30 and 0.005 ms. The median dropped 98% and the ranges did not overlap. Median peak clear fell from 19.08 to 2.98 ms. Median peak region sync was still 51.50 ms. Worst flight frame moved from 90 to 83 ms, mean from 9.12 to 8.87 ms (109.6 to 112.7 FPS). Median frames over 50 ms went from 4 / 322 ms to 3 / 242 ms. Whole-frame ranges overlap.
- Zoom peak region sync fell from 42.46 to 25.83 ms, but mean rose from 8.24 to 8.49 ms and cumulative time in frames over 33 ms increased from 143 to 193 ms. The prior median zoom join was already below 1 ms. Street mean rose from 13.18 to 13.80 ms while p99 fell from 29.0 to 27.5 ms. These paths show no clear overall gain.
- Keep both changes for the targeted wait reduction. Further investigation should measure the remaining region sync work, particularly on close-view entry, then identify the source of the first unprofiled sample. Track village arrival separately from exit latency.

## Original baseline

The [full suite](planner-full.md) returned a failing gate with 9 passes, 15 reviews and 3 failures. At 3, 10 and 30 years/s homeland the original sequential run hid ground that the candidate draws. At those speeds the paired full-rules play means were 8.74 to 8.13, 12.31 to 12.33 and 6.90 to 7.31 ms. The first two passed and the last needs review. These rounds do not resolve high-speed throughput.

The [unobstructed comparison to the original](planner-original.md) had 3 passes, 4 reviews and 6 failures. Both top-speed requests still miss achieved speed with full rules everywhere. Close-up and regional tails still cost more. Zoom and flight mean frames still cost more despite shorter worst frames (135 to 63 and 203 to 83 ms). Keep the original reference and budgets. The [native analysis](native.md) separates the approved change in simulation work from optimization.

## Safeguards

Each native trial produced a byte-identical save to the original full-rules replay after 15 years from years 550, 950 and 1300. Home, away, orbit and unobserved replays produced one identical late-game hash. These rounds changed no authoritative rules.

A native test signals cancellation after 200 terrain samples, verifies that no partial homes or streets escape, then checks every resumed home against an uninterrupted plan. All 651 native tests passed. Script checks, smoke and flow passed, including departure while paused, empty publication and ruin buffers, cleared cancellation state and return to land. Shutdown still reported 15 and 55 leaked ObjectDB instances, leaked RIDs and one resource in use.

[Matched captures](planner-views.jpg) use the same six-second descent to village 83, followed by region, valley, streets and wildlife. The river, road network, houses, trees and 17 feeding greatox look comparable. Both runs still show sparse buildings on frame 179 and a dense village once settled. This does not establish faster arrival or solve pop-in. First Light and the forest flyover were [compared in the preceding pass](interrupt-cinema.jpg). Neither cinematic changed in these two rounds.
