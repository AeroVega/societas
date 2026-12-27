# First descent and river images

The two rounds after [region synchronization](region.md) used the same seed 1 year-950 save, High, 2560 × 1417, Godot 4.8 Vulkan Forward+, Ryzen 7 7800X3D and RX 9070 XT. Use the [suite commands](../performance-scorecard.md) including the unobstructed play variant. For an isolated repeat, use a fresh output path on each launch.

```powershell
./tools/benchmark.ps1 -NoBuild -Windowed -Profile -Part2Save "$pwd/build/seed1_y950.societas" -DismissNaming -Only 'planetwide flight' -SegmentSeconds 8 -Out build/descent-1.json
```

## Diagnosis and decisions

The first interval starts before the instant descent and ends on the next process frame. The first diagnostic recorded 1351 ms, including 1325 ms in `come_down`. Site selection took 719 ms, river course projection 206 ms and synchronous terrain streaming 337 ms. The phase counters were empty because the benchmark resets them when warmup ends. A separate initial river build during load also remains expensive.

**Round 10.** Run one unpublished survey on a worker while a loaded world is paused in orbit. No settlement is moved and no farm texture is committed ahead of the ordinary sync. Requiring an identical snapshot gave no reliable improvement (1351 to 1330 ms across the first two sets of three). The worker was done, but the paused game published versions 11, 12 and 13 before entry, losing the reuse opportunity.

**Round 11.** Validate against the planet, grid generation, river mirror, group identity and the same land, river and group inputs as the existing site cache. Recompute misses normally. The worker joins before consumption, reset or exit. Immediate descent can still wait if the survey is unfinished. The survey consumes CPU even when a player stays in orbit. This trades idle work for a shorter transition and leaves authoritative state alone.

The river worker also held its last pair of CPU images after upload. Clear the result box at join, keeping a local reference through upload. Stale results are released too. GPU textures remain in use. The benchmark records `river_staging_bytes` at segment end for joined workers only. A missing value means unavailable. This measures image data in the box, not total RAM or VRAM.

## Isolated flight

[Runs, probes, variance and comparisons](descent-flight.json) include the traced control (base10), rejected snapshot check (mid10), clean round 9 control (base11) and final candidate (end11). The final six launches ran candidate, control, control, candidate, candidate, control. Save, street and flight stops matched.

| Median | Control | Final |
|---|---:|---:|
| First interval | 1317.94 ms | 644.59 ms |
| Retained image bytes | 24,778,240 | 0 |
| Peak memory | 792.89 MiB | 779.46 MiB |
| Static memory at end | 776.60 MiB | 769.98 MiB |
| Benchmark wall time | 13.55 s | 13.58 s |
| Standard mean | 8.10 ms / 123.4 FPS | 6.92 ms / 144.6 FPS |

The initial interval fell 51% (1312–1332 to 637–652 ms). Every launch still had a first interval over 100 ms. The unchanged one-second warmup includes that interval in the standard sample only when the interval ends after one second. **Do not interpret the standard FPS difference as a steady-state gain.** Read `segments[0].first_interval_ms` separately, without counting it twice. The interval measures a transition, not the entire load. Older baselines lack this field.

## Verification

All 651 native tests passed. Script checks, smoke and flow passed, including checks that the prefetched survey publishes nothing early and reproduces the freshly calculated sites. Shutdown diagnostics persisted (15 and 54 leaked ObjectDB instances and one resource still in use). All three native ages plus 15 years matched original full-rules saves across repeats. Home, away, orbit and unobserved replays agreed byte for byte.

[Matched descent and ground views](descent-views.jpg) show comparable river edges, fields, dense housing, roads and vegetation at village 83, and 17 feeding greatox. Both descents filled in by frame 179 in this sample. Arrival timing varies. The preceding [cinematic comparison](region-cinema.jpg) was not repeated in these rounds.


## Continuous play and regression checks

The [paired play scorecard](descent-play.md) ([JSON](descent-play.json), [phase and memory samples](descent-phases.json)) compares three fresh launches per build in the same order as isolated flight. Both used the same profiler and all 13 segments. The control used round 9 with the measurement fields added. Seven scenarios passed, five need review and one failed.

| Median | Control | Final |
|---|---:|---:|
| First interval | 1338.69 ms | 659.67 ms |
| Whole run | 109.66 s | 109.74 s |
| CPU image bytes after first homeland | 28,088,864 | 0 |
| CPU image bytes at streets | 35,803,168 | 0 |
| Static memory at streets | 1129.47 MiB | 1090.70 MiB |
| Peak by streets | 1160.26 MiB | 1124.31 MiB |
| Flight mean | 8.21 ms / 121.8 FPS | 8.51 ms / 117.5 FPS |
| Streets mean | 13.74 ms / 72.8 FPS | 13.48 ms / 74.2 FPS |

The transition shortened by 50.7% with essentially unchanged total time. Median worst frames varied by scene, from 37.9 to 37.0 ms in flight, 40.2 to 45.2 ms at streets and 45.3 to 36.5 ms during zoom.

**Close-up at 1 year/s failed.** Frames over 33 ms rose from 0, 1, 2 to 3, 4, 5 per run. Median time in those frames rose from 35 to 171 ms. None exceeded 50 ms. Mean frame time went from 7.84 to 7.93 ms (127.6 to 126.1 FPS), p95 from 14.7 to 14.0 ms and median maximum from 35.3 to 45.3 ms. Settlement uploads took 20–24 ms in or immediately before several slow frames. Layout, regional streaming and trade also contributed. The continuous runs entered this segment in different simulated years (1116.27–1119.96). These traces establish a pacing miss but cannot isolate its cause. Next compare the same saved tick and settlement queue, then profile synchronous terrain streaming and river projection on descent.

The [full suite](descent-full.md) ([JSON](descent-full.json)) against the original baseline has nine passes, fifteen reviews and the same three homeland failures at 3, 10 and 30 years/s as the preceding build. The [unobstructed play comparison with the original](descent-original.md) ([JSON](descent-original.json)) has three passes, five reviews and five failures across the 30 years/s planet view, close-up, regional view, zoom and flight. The original camera-dependent simulation and missing terrain limit those historical comparisons. Use the paired results above to assess these two rounds.
