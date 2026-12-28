# Volumetric clouds

December 27, 2026. Branch `tachi/volumetric-storm-clouds` from `c26213c2` (#126, including #125 and #123). This is a presentation change. The DLL, simulation, shared storm shapes, damage rules, save version and ViewClock are unchanged.

## Look at Kudau

**Left is main, right is this branch** in every comparison. The camera is centred on cyclone 107526, seed 7, year 26.489, near 16.84° S, 137.09° W. The simulation reports 57 m/s wind, 1,213 km radius and age 0.65. These are game captures with panels and the unexplored map hidden. High is the game's default.

![Kudau from orbit, overhead, oblique and near the eye](clouds/kudau.jpg)

[Overhead](clouds/core.jpg) · [Across the bands](clouds/slant.jpg) · [Into the eye](clouds/eye.jpg)

- [Into the eye](clouds/dive.mp4) comes down from 3,459 km to 1.59 km range at 50° tilt. The centre is relatively calm. Look off-centre for the wall. The tour forces a new tilt at frame 40 on both builds as the camera leaves orbit. The clip starts one frame later.
- [Landfall](clouds/land.mp4) follows the same storm at year 26.4931 down to Yosas Haven. The path starts below that tilt threshold at 3,186 km and ends about 480 m from the village. Both descent clips play at 16 fps.
- [Sunset](clouds/sunset.mp4) sweeps the game's sun past the horizon over a paused storm. Both sides use the same 108 sun angles.
- [Kudau in motion](clouds/life.mp4) starts at year 26.477 with the camera fixed at the earlier position. This one runs at one simulated day per second. The snapshots match at the start. Wall-clock scheduling can differ later.
- [Three approaches](clouds/worlds.mp4) shows six seconds each of partly cloudy water on High, Kudau on Low, then a polar cyclone on the small water world on High.

The films show appearance. Screen readback and encoding are excluded from frame benchmarks.

At Yosas Haven both builds read 18.8 mm/h at the start and 16.1 at the end, all from storm 107526. The orbital layer gives way to local weather as the camera descends. The land can be hard to read inside the rain cloud. Both sides of the landfall clip also show trees arriving in blocks near the ground.

### Light, weather and planets

Full disc, terminator, dusk and the night sky with Reduce Flashes on.

![Lighting comparisons](clouds/light.jpg)

Partly cloudy water, a southern front, northern thunderstorms, a monsoon low and dust.

![Cloud families and dust](clouds/weather.jpg)

Earlier Kudau and three views of seed 22 with the Small, Short, Extreme tilt and Water world presets. Cyclone 1044 at 69° S has 71 m/s wind and a 409 km radius.

![Different ages, scales and worlds](clouds/worlds.jpg)

Two developing cyclones at 21° S and 11° N (21 and 11 m/s), a front at 57° N and the two ends of the landfall flight. The northern cyclone is barely distinguishable from fair weather at this stage. Neither has an eye.

![Developing systems and Yosas Haven](clouds/development.jpg)

High, Medium and Low at the same pose. Low also uses the game's existing 75% 3D scale and FSR.

![Graphics presets](clouds/presets.jpg)

## Rendering decisions

See [Weather](../weather.md) for the handoff. Reusing the GPU storm index, shell draw and existing 96³ RG8 texture keeps the CPU upload contract intact. Each fragment evaluates the weather once. Only cloud interiors need short rays. Low uses two storm samples and the cheaper existing fair-weather shading. Medium uses 2.5–4.5 intervals, High 3–7. A fraction means a shorter final interval. A single additional sunward texture sample on Medium and High gives the relief of the visible mass. No temporal history, new viewport, extra shadow pass or per-storm draw is needed. More samples cannot recover a missing footprint or improve the resolution of the weather data.

The main approximation is that horizontal coverage changes more slowly than fine density across a ray. The eyewall is an exception. Its radius changes with height, so the near lip can hide the sea. The view uses the actual sun and fades to night. Shadowing darkens the surface through the same transparent draw with a short offset towards the sun. Its displacement is approximate at grazing angles. It cannot shadow individual structures. Ground rain and lightning still belong to the local air pass. Overhead thinning replaces the pointer, target and selection cutouts.

## Measuring the cost

Windows 11 26H2 build 26300.10253, Ryzen 7 7800X3D, RX 9070 XT, Godot 4.8 stable 6b1d9928d Forward+ Vulkan 1.4.367, local MinGW template_debug. Requested 2560 × 1440 window, actual 2560 × 1417. Same extension throughout. On main, median viewport GPU time in the fixed disc and regional views was 1.99 and 3.30 ms with clouds, 1.58 and 2.44 ms without. Before implementation the target was **at most 0.5 ms incremental median GPU time over main** on this machine. This matches the scorecard's absolute mean-time allowance and leaves most of a 16.7 ms reference frame for streaming and play. It is a working budget, not a universal hardware threshold.

The first pass added 0.07 ms on the disc, 0.09 regional, 0.13 at the wall and 0.17 over fair water. It was too white and the lowered mesh let triangles of water through the storm at a range of 0.36 planet radii. The revised pass keeps the original clearance, projects to the weather radius and increases contrast along the shared spiral. The first pass is excluded from final comparisons.

### Fixed weather

Each entry averages two median viewport GPU times in ms, in run order Main, Volume, Volume, Main. Off uses the two main runs. The [individual timings](clouds/fixed.md) retain both builds with clouds hidden and include wall time, tails, render CPU and video memory.

| View | Off | Main | Volume | Added |
|---|---:|---:|---:|---:|
| Multi-storm disc | 1.590 | 1.995 | 2.110 | 0.115 |
| Regional | 2.440 | 3.310 | 3.455 | 0.145 |
| Eyewall | 1.670 | 2.310 | 2.530 | 0.220 |
| Fair weather | 2.255 | 2.825 | 2.995 | 0.170 |
| Quiet polar orbit | 1.725 | 2.195 | 2.330 | 0.135 |
| Descent | 1.515 | 1.885 | 2.015 | 0.130 |

The largest increase was 0.22 ms against the 0.50 ms budget. The long intervals still matter. The regional samples include a 186–193 ms hitch at the camera cut on both builds. The two descents peaked at 180 and 148 ms on main, 162 and 142 with volume. The worst descent with clouds hidden took 174 ms.

At landfall, year 26.4931, the same regional pose at 1280 × 720 took 1.04, 1.37 and 1.45 ms median GPU on Low, Medium and High. These are whole presets with a two-second settle and a four-second sample. Low also reduces the internal resolution. Switching presets can be expensive. The Low and Medium captures contained 41 and 56 ms frames respectively.

### Live play

The [24 segments](clouds/live.md) include accelerated play, world edits, dense settlements and continuous camera motion. Times below are wall milliseconds per frame, 1% low in fps and peak Godot static and video allocations in MiB.

| Sky | Mean | Median | p95 | p99 | 1% low | Max | Static | Video |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Off | 4.14 | 2.76 | 10.39 | 17.50 | 41.36 | 302.80 | 1137.94 | 978.94 |
| Main | 4.83 | 3.19 | 11.62 | 19.53 | 35.54 | 234.22 | 1127.97 | 978.56 |
| Volume | 4.42 | 2.97 | 10.85 | 18.06 | 39.82 | 309.93 | 1121.69 | 979.14 |

**The overall difference is inconclusive.** Main recorded only 1.50 s of the expected 7 s at one day/s. The benchmark stops before recording the interval crossing the end of the segment. Its length is unknown. An isolated repeat on main captured 7.00 s, mean 2.49, median 2.14, p95 3.47, p99 4.93, 1% low 56.70 fps, mean GPU 1.81 and max 313.43 ms. The table retains the original run. Off and Volume both had roughly 300 ms stalls here with four specialization pipeline compilations each. This does not establish the cause. Entering the first homeland view took 680, 685 and 678 ms respectively, inside warmup.

Mean GPU time on the planetwide flight went from 7.61 to 8.02 ms. Mean wall time rose from 9.46 to 10.01, p99 from 24.72 to 26.55 and 1% low fell from 33.71 to 30.18 fps. Close-up also cost more, 7.21 to 7.56 ms GPU and 8.69 to 9.30 ms wall. Both wall changes exceed half a millisecond. Continuous zoom went from 7.06 to 7.17 ms GPU, planet view at 30 years/s from 3.14 to 3.36 and village streets from 11.83 to 11.32. The spread across paths and single runs make the fixed weather a better estimate of marginal rendering cost.

### Conditions and limits

- [Fixed weather measurements](clouds/fixed.md) use seed 7, a paused save at year 26.4890, no panels, a 42° sun offset and a one-second settle before each three-second sample. In order, the poses are disc (−12, −130, 3.2), regional (−16.8, −137.1, 0.38, 40, 20), wall (−16.8, −137.1, 0.095, 25, 15), fair (23, 118, 0.52, 65) and polar (70, 60, 2.8). The numbers are latitude, longitude, range in radii, optional tilt and heading in degrees. The last path is a five-second flight from disc to the eye at range 0.00028 with 0.6 s at the bottom. The [timing tour](../../tools/kudau-times.json) repeats each pose with `show_clouds` false. The polar view is a quieter side of the same weather snapshot. It still contains clouds.
- [Live measurements](clouds/live.md) use `./tools/benchmark.ps1 -NoBuild -Windowed -Profile -Part2Save build/worlds/seed1_y950.societas -IncludePart1 -DismissNaming -SegmentSeconds 8`. One full run each on main, main with clouds hidden and this branch. For Off a local copy of the benchmark set `Game.settings.show_clouds` and `main.globe.set_show_clouds` to false on entry. This hides the overhead water clouds. It leaves steam, ash, haze and the local air pass. Part 2 loads the same scorecard world with 1,751 groups (SHA-256 `b35598a2645212603469fb703dd490dcaf7c6db75a38739bc028fb193c7ed515`). The runs request identical speeds. Simulation work and camera cuts can differ as wall time advances.
- Godot's GPU time covers the main viewport. It is not an isolated cloud pass or a sum of all subviewports. No driver cache was cleared. The warm tour is useful for comparing the cloud work. It cannot establish a first-ever shader compilation cost. The GPU lock serialized windowed jobs. Other CPU jobs could run and the first candidate tour overlapped the end of the headless flow test. These are local measurements on one GPU, not a three-set scorecard or a test on low-end hardware.

## Verification

- 21 native `storms:*` tests passed (151,382 assertions), including hemisphere, storm evolution, planet settings, clock changes, clearing and save continuity. The separate observation replay produced identical saves after 15 years with no observer, at home, at the antipode and in orbit (year 950 input, result SHA-256 `0b1b2263af261c79d85ee154a29a5fd8430a0ea676e20d3447945a111de00fdc`).
- Script compilation, smoke and flow passed, including edits, undo, casts, save/load, flights and the new check of storm textures and detail on each preset. Shutdown diagnostics remain. Smoke reported 15 ObjectDB instances and flow reported 54, 12 CanvasItems, three dummy textures, 12 shaped text allocations, a font and a resource in use.
- Clear Skies at 19.77° S, 141.55° W opened land below Kudau. After advancing to 26.4945 the displayed rain was 10.9 mm/h. Reloading 26.4931 restored storm 107526, 18.8 mm/h and the original cloud pattern. The two paused images differed by up to 15 levels in an 8-bit channel.
- The three-second flash checks over Kudau at 2,100 km passed at one day/s and 30 years/s. Normal measured 0.5 and 0.5 flashes/s, Reduce Flashes 1.0 and 0.5, with zero red flashes at 145–148 fps. Short samples vary and cannot certify the game or the films. A paused seed-22 shot one second later differed by at most two levels in an 8-bit channel and returning from a map differed by at most one.
- The setup run that found Kudau initially reported an empty PowerShell exit code despite a normal Godot exit line. The local tour wrapper now retains the process handle. Only subsequent successful processes furnished comparison images and timing samples.

## Owner playtest

1. Use the seed-7 save below. At one day per second, watch the bands form and turn clockwise. Pause near year 26.489. Compare the eye from directly above and at 30° tilt.
2. Descend along the wall, then into the eye. Try Shift+C and the weather map (T). Check that land stays legible without a hole following the pointer.
3. Switch between Low, Medium and High while paused. Move the sun past the limb. Check lightning with Reduce Flashes, then save and reload. At high speed expect the seasonal sample to crossfade. Stop time to return to the live moment.
4. On seed 22, try a small water world with a 12-hour day and 60° tilt. Look for compact high-latitude storms. Compare them with dry, dusty land on seed 7.

To regenerate the example after building the extension and tests, run in Windows PowerShell from the repository root. Use a fresh output directory. For exact comparisons keep the first paused save and use it for the timing tour on each build. The [capture tour](../../tools/kudau-views.json) reproduced the same position, wind and radius here. The stopping tick can differ between machines.

```powershell
. ./tools/common.ps1
New-Item -ItemType Directory -Force build/worlds
$env:STORM_SEEDS = '7'
$env:STORM_ID = '107526'
./build/sim_tests.exe '-tc=storms: find one to follow*' --no-skip
Invoke-WithGpuLock -Label Kudau -Body {
    & (Get-GodotPath) --path game --resolution 1600x900 --disable-vsync -- --tour="$pwd/tools/kudau-views.json" --out="$pwd/build/worlds"
    & (Get-GodotPath) --path game --resolution 2560x1440 --disable-vsync --max-fps 0 -- --tour="$pwd/tools/kudau-times.json" --out="$pwd/build/worlds"
}
```
