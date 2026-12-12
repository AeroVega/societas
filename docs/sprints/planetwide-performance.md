# Planetwide rendering performance

On Windows, the full Part 2 benchmark averaged **79.55 FPS**, **3.20×** the 24.87 FPS recorded for the expanded game. The 3× target was 74.62 FPS. The 1% low improved from 3.28 to 17.44 FPS. The worst stall was 131 ms at 10 years/s over the homeland.

## Comparison

The baseline is the [whole-planet sprint's final run](the-whole-planet.md), `build/planetwide_bench_after.json`, for the code at `7358d4d`. The new run is `build/planetwide_opt3.json`. Both used the same seed 1 save at year 1301 with 7,500,366 people in 2,200 groups and seven peoples. Both ran the ten 15-second segments on High, windowed at 2560×1417, with VSync off and profiling on. The machine used a Ryzen 7 7800X3D, Radeon RX 9070 XT and Godot 4.7.2 with Forward+ and Vulkan.

| Segment | Baseline FPS | Final FPS | Speedup | 1% low FPS | Longest frame (ms) |
|---|---:|---:|---:|---:|---:|
| 1 season/s, homeland | 14.9 | 81.2 | 5.46× | 6.0 → 20.4 | 173 → 74 |
| 1 year/s, homeland | 13.5 | 69.2 | 5.11× | 5.0 → 20.5 | 200 → 83 |
| 3 years/s, homeland | 12.4 | 66.5 | 5.35× | 5.3 → 19.5 | 189 → 75 |
| 10 years/s, homeland | 9.9 | 65.7 | 6.67× | 2.2 → 13.1 | 464 → 131 |
| 30 years/s, homeland | 14.6 | 86.1 | 5.89× | 2.9 → 17.7 | 423 → 74 |
| 30 years/s, planet view | 143.5 | 186.3 | 1.30× | 11.0 → 33.3 | 103 → 48 |
| 1 year/s, rain armed | 10.6 | 57.0 | 5.37× | 2.3 → 14.4 | 426 → 84 |
| 1 year/s, river tool armed | 10.5 | 60.2 | 5.76× | 2.3 → 16.3 | 443 → 98 |
| 1 year/s, close-up | 10.5 | 63.3 | 6.02× | 4.3 → 14.9 | 231 → 86 |
| 1 year/s, regional | 8.5 | 60.1 | 7.09× | 1.8 → 14.5 | 543 → 95 |
| Overall | 24.9 | 79.6 | 3.20× | 3.3 → 17.4 | 543 → 131 |

Overall FPS uses all measured frames and elapsed time. Each run advances the world during play, so later segments vary somewhat. The baseline ended with 3,237 groups and this run with 3,202. The simulation code, speed settings, camera paths and quality preset were unchanged. This compares one full run per version. The native library was rebuilt because it also contains the Godot bindings.

## Changes and checks

1. The frame snapshot now carries counts and summaries. Detailed group and land dictionaries are available on demand. Trade, terrain fitting, markers, maps and picking use native batches. A first six-second regional run was invalid because GDScript could not call `any` on a packed array. After correcting that, the short run averaged 92.0 FPS but ended before detailed layout publication. It cannot establish the speedup.
2. A worker now lays out nearby settlements and publishes progressively. Profiling records model counts and queues at segment boundaries. The full run averaged 67.26 FPS with a 14.06 FPS 1% low (`build/planetwide_opt2.json`). It exposed costs in town traffic, layout publication and rendering. This intermediate version also limited culture texture uploads while running. The final version restores the original refresh behavior.
3. Globe and cloud tiles let the renderer cull geometry while preserving every triangle. Town actors share native collision data with trade traffic. The worker resolves group IDs against the snapshot that produced the layout changes and sorts the jobs. At the ends of the nine land segments there were 7,298–16,621 model instances in the place buffers. All nine samples had a far-road mesh. The close-up sample included 167 town actor instances across both detail levels. Up to 1,869 layout jobs and 366 model uploads were still queued at segment boundaries, so detail can take time to appear after moving the camera. These counters do not establish pixel-level visual equivalence.

The native extension and playtest export built successfully. All three native planetwide tests passed (41 assertions), as did the four story playthroughs. Godot smoke and flow tests passed, including triangle and texture ID equivalence, on-demand snapshot data, and view changes while paused. Earlier checks caught an incomplete native Mesh type, removal of the clearance snapshot helper used by flow tests and a missing exaggeration field and a changed view prefix in the settlement cache key. All were fixed. The invalid regional run, the failed flow tests and the corrected runs are preserved in the local build logs. Standalone script checking could not resolve the Game autoload, so the project tests were used.

## Reproduction

With the save in the worktree, run from PowerShell in the project root.

```powershell
.\tools\benchmark.ps1 -Windowed -Profile -Part2Save build/planetwide_seed1_y1300.societas -TimeoutSeconds 310 -Out build/planetwide_repro.json
```

The save and generated reports are local build artifacts. The save's SHA-256 is `202B41128D204702F335BA2DB51C6E6624B279C3637A94DF8917B0F852035610`.
