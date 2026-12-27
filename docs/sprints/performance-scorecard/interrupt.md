# Interruptible settlements

Two more rounds were authorized after the [seven-scenario review](followup.md). Only round 4 remains in the worktree. Round 3 is the preceding full-rules implementation, and A is the original game at 9f320cfb. The changes here are confined to presentation and its tests. Play comparisons keep High, the same year-950 save and the existing camera paths.

## Isolated flight

Three launches per build on the Ryzen 7 7800X3D and Radeon RX 9070 XT, Godot 4.8 Forward+, 2560 × 1417. Each flight left the close view twice. Columns give medians across runs, with each run's peak used for the last three columns.

| Round | Mean ms | FPS | p99 ms | Join ms | Clear ms | Region sync ms |
|---|---:|---:|---:|---:|---:|---:|
| 3 | 14.07 | 71.1 | 41.80 | 160.40 | 162.66 | 178.52 |
| 4 retained | 13.19 | 75.8 | 37.63 | 37.11 | 40.09 | 79.46 |
| 5 reverted | 10.88 | 91.9 | 35.49 | 195.98 | 198.71 | 220.75 |

**Round 4.** The camera previously waited for an entire discarded batch. A semaphore now signals cancellation at clear or teardown. The worker checks it between jobs, through harbour, road and chunk loops and before expensive publication. Clear still joins before invalidating the snapshot and native clearance, discards staging data and drains any late signal. This prevents an old result or cancellation from crossing into the next layout. The existing single retirement task also releases queued group data. Preparation no longer constructs an unused array of road edges. The roads job still fetches the live edges and creates its meshes. No quality, density, simulation, camera or time budget changed.

Peak waits fell by 123.29 ms (77%). The ranges were 68–181 and 23–55 ms. Whole-frame results overlap. Median frames over 33, 50 and 100 ms stayed at 9, 6 and 3, with cumulative durations falling from 2378, 2268 and 2006 ms to 2276, 2159 and 1905 ms. A 1357–1868 ms first sample with empty phase counters dominates each isolated launch. Attribution is unknown. Use the continuous play suite for traversal and the isolated run for join diagnosis.

**Round 5.** Sorting first and resolving only the next 48 jobs from the same pinned snapshot gave waits of 11, 305 and 196 ms. Reject this version. Two flights had reached 533 remaining jobs at the final stop versus 560–562 in round 4. Faster preparation may move an exit into an expensive job. The counters do not identify which job. Before another attempt, tag the in-progress worker phase at cancellation, including native planning and mesh construction. A cancellation point between jobs cannot interrupt a single long call.

Run order was 3, 4, 4, 3, 3, 4, 5, 5, 5. Other worktrees ran headless tests during the comparison, with less contention toward the end. The GPU mutex serialized windowed workloads. Round 5's higher FPS cannot be attributed solely to the code.

Use the [suite instructions](../performance-scorecard.md) with separate output directories for each build. For the isolated route, repeat with a fresh output name each time.

```powershell
./tools/benchmark.ps1 -NoBuild -Windowed -Profile -Part2Save "$pwd/build/seed1_y950.societas" -DismissNaming -Only 'planetwide flight' -SegmentSeconds 8 -Out build/flight-1.json
```

Read `segments[0].main_thread.places_join.max_ms` and `places_clear.max_ms`. Clear includes the join and both sit inside region sync. Never sum them. The round 3 copy had these same timing probes.

## Continuous play

The three [13-scenario runs against round 3](interrupt-play.md) failed homeland at the 30 years/s request and village streets. Eleven paths need review. The same runs [against A](interrupt-original.md) failed nine paths, from 30 years/s homeland through streets. The remaining four need review. A used camera-dependent rules and had a terrain visibility defect. Use the round 3 comparison to evaluate these edits.

- Flight waits reached 113, 103 and 88 ms. Median worst frame moved from 165 to 163 ms. Zoom waits were negligible in the first two runs, yet median time in frames over 33 ms increased from 210 to 646 ms. The isolated improvement does not establish smoother traversal.
- River preview improved on cumulative time over 33 ms (296 to 147 ms) but mean rose from 8.99 to 9.32 ms. Regional worst frame decreased from 71 to 65 ms while mean increased from 8.05 to 10.99 ms. Close-up mean rose from 8.90 to 10.99 ms. No reliable gain on these paths.
- The 30 years/s homeland request delivered 4.41 versus 5.41 years/s. Planet view delivered 4.50 versus 5.00. One planet sample took 1463 ms. Streets cost 16.01, 18.47 and 19.89 ms. The two slower runs had fewer primitives than any prior run, yet GPU time rose to 14.5 and 15.8 ms. Their render CPU times also increased. There were concurrent headless tests from other worktrees. None of these observations isolates the cause.

The [single follow-up pair](interrupt-pair.md) tested whether streets and homeland still regressed when launched back to back. Four other headless Godot processes were active at both launches, so this did not isolate idle performance. Streets reversed direction (22.28 to 20.81 ms). Homeland still slowed (10.69 to 13.04 ms), and flight peak wait increased from 68 to 223 ms. The worst zoom frame fell from 915 to 67 ms. These large swings leave live traversal inconclusive. Keep round 4 for the repeatable reduction in isolated exit cost only. Do not treat the single pair as a replacement for the repeated runs.

## Full suite

The [three full runs against A](interrupt-full.md) yielded 5 passes, 16 reviews and 6 failures. All five homeland speeds missed budgets. The original sequential run hid terrain here, as documented in the [preceding comparison](followup.md). The other failure was the 100,000 years/s volcanic age. Mean rose from 2.69 to 3.22 ms and p95 from 3.97 to 5.29 ms, despite a lower maximum (295 to 29 ms). No settlement join ran there. Median GPU time rose from 2.00 to 2.37 ms and tick time from 23.43 to 25.97 ms. The prior build averaged 2.07 ms per frame. This is a real gate miss with uncertain attribution under changing system load.

The full simulation's output saves matched A's full-rules runs byte for byte at years 550, 950 and 1300 plus 15 years, across every repetition. All four late-game observation replays produced the same save hash, versus four distinct hashes on A. No native code changed in these rounds. The full-simulation year-1300 median of 266 versus 348 ms/year is noisy. See the [separate native experiments](native.md) for equal-work throughput and the approved rules change.

## Presentation and gameplay

The [zoom](interrupt-zoom.jpg) and [settled views](interrupt-views.jpg) compare round 3 and the retained build, filming village 83 first for 180 frames and then visiting region, valley, streets and wildlife. Both still show sparse houses at frame 179. The dense village, riverbank trees, roads, fields and feeding herd of 17 greatox are present in both settled sets. [First Light, formation and forest growth](interrupt-cinema.jpg) compare the original unobstructed captures to the retained build. The lit debris, cooling planet, cloud layers and progression to flowering canopy look comparable. These sampled views cannot establish live frame pacing.

Godot loaded 160 scripts, and smoke and flow passed, including the new paused flight check for discarded work and a clean cancellation signal. The standalone script check without project autoloads could not resolve Game. The project script suite passed. Existing shutdown diagnostics persisted (15 and 54 ObjectDB instances, leaked RIDs and one retained resource). Six scorecard tests passed.

## Priorities after the two-round limit

1. Measure which single job holds the worker at exit. Long waits remain the largest verified flight stall. Require smaller worst frames on the continuous route and unchanged settled geometry before claiming a traversal win.
2. Recheck homeland and streets with quiet, interleaved controls. Separate GPU time and snapshot work from layout publication. Track the frame where houses fill in as well as the wait on departure.
3. Profile high-speed full simulation at fixed elapsed years and the river tool's society sync separately. Camera-dependent shortcuts and changes to preview quality remain excluded.
