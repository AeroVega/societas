# Sprint 12: Hardening

## Kickoff

Make what exists correct, fast and dependable before Sprint 13's visual overhaul spends the frame budget. Add no new mechanics, goods, powers or visual features. The only new control is the Earth-years setting (decision 4 below).

Treat the sections below as the sprint scope. "The owner's decisions" are binding. "Required" work must land; "Best effort" work goes in the order given until the sprint's time budget is spent. Do not stop at a proposal: implement, verify, and leave a reviewable plan, report and PR. Do not merge.

**Start from the merged baseline.** Create `t3/sprint-12-hardening` from `main` once Sprint 11 (PR #25) is merged. If `main` doesn't contain Sprint 11's trade overhaul (`git log main --oneline | grep "Sprint 11"`), stop and say so; don't build on the unmerged branch. Never implement on `main`. Write the phased plan to `docs/sprints/12-hardening-plan.md` and the handoff to `docs/sprints/12-hardening/REPORT.md`. Follow the repository's sprint workflow.

**Verify the baseline before building on it.** Record the commit, the build status and the native test results. Then:

- **Measure the budget both ways, alternating builds.** The two budget tests in `sim/tests/sim/performance_test.cpp` pass at a widened budget (50 ms locally, 120 ms on CI). Run them with `SOCIETAS_STRICT_PERF=1` as well, and report tick and snapshot apart. At Sprint 11's end both the Sprint 10 baseline and Sprint 11 missed 33 ms in Part 2 (Sprint 11 report, "Performance"). Measure windowed frame rate with `tools/benchmark.ps1` in Part 1, and in Part 2 with `-Part2Only -Part2Save` on a year-510 save of the default world (`-tc="peoples in motion: write*" --no-skip` writes it). The 1% low target is 60 fps at 2560×1440 (`docs/technical-design.md`); Sprint 11 left Part 2 near 42.
- **Check every finding in the code before changing it.** The findings come from the [adversarial review of `4fe25b4`](../reviews/2026-12-06-adversarial-review-4fe25b4.md) (F1 to F13, A1 to A6, and its test-suite table). [Sprint 11's response](11-the-trade-overhaul/review-response.md) says which ones Sprint 11 fixed. The review's line numbers predate Sprint 11; find each place again, and record any finding that no longer holds.
- Read the Sprint 11 report's "Known issues and limits", and the testing, save/reopen and performance policies in `docs/technical-design.md`. Use the seeds, saves and benchmarks the earlier sprints used.

**Each fix in its own commit, with a check that fails without it** (a native test, a flow-test check, a capture or a measurement). Keep simulation rules in the native core and presentation in the view. Expect one save-version bump: make the format changes together, rewrite the near-life fixture (`sim/tests/data/near_life_level4.societas`), and rewrite the walkthrough saves with their tools.

**The report** must state the baseline and final commits; the checks actually run and their results; strict and widened budget results and windowed 1% lows before and after; each workstream item's status (done, partly done, deferred or no longer applies) with the reason; how the default world's history changed and why; known limits; unresolved owner decisions; and playtest status. Do not describe scripted evidence as a playtest.

## The owner's decisions (2026-12-06)

These answer the review's open design questions (its section 5). They are settled; build to them.

1. **The planet stays as Part 1 left it.** At the commit, spin, tilt, orbit and moon are locked, and so is the climate those set. In Part 2 the climate and the sea level do not drift. Only two things could change the climate, slightly: a player tool with that power (none exists yet) or a society far enough up the tech tree to change it (the game is not that far along). So Part 1's physical layers stop at the commit. Seasons still turn, from the locked tilt and orbit, over the frozen climate. Leave a clear place for a future climate-changing tool or society to make a small, explicit change.
2. **Reshaping land changes rainfall.** Raising or cutting ground changes the local rain the way a ridge would: rain shadows and wetter windward slopes, worked out deterministically from the frozen winds.
3. **Tool reach: the known land, for now, without locking it in.** Every current Part 2 tool works only within the known region. Don't hard-wire that as one global gate: give each tool its own declared reach, so a later tool can reach further without unpicking a project-wide rule.
4. **Part 2 counts planet years.** Speeds, spoilage, growth, cooldowns and the calendar measure the planet's own year. A setting lets the player see Earth years instead.
5. **Food follows real biomes.** Some biomes can yield every kind of food, some only certain kinds; some yield a lot, some a little, and some none at all.

## Required

In this order. Items 1 and 2 come first because later measurements depend on them.

1. **Freeze the planet at the commit** (decision 1; review F7). Stop the atmosphere, the fate checks, life's spread, aerosols and climate drift in Part 2. Use the society's sea level everywhere in Part 2, including the shaders, `surface_points`, the region mesh and `land_use` after a load. Freeze the climatological winds at the commit for `wind_at`, so weather echoes don't depend on the playback speed. Compute annual rain and biome from annual-mean winds, not the season's. An auto-pause must not rewind time after the climate has stepped. The review estimates this loop at 15 to 20 ms of Part 2's tick; measure it.
2. **Meet the budget, or show exactly what is left** (workstream C below). Fix the large costs first: copy-on-write GPU uploads (F6.1), land and ocean shading on every pixel (F6.2), the Texture H rebuild (F6.4). Then report strict tick and snapshot, and windowed 1% lows, against the baseline.
3. **Threads and saves** (workstream D): one FIFO queue in `SimRunner`, previews off the preview lock, a wake on new work, a planet serial the interface checks; then the save checks.
4. **One biome rule, with food by biome** (decision 5; F3). One classification from the frozen temperature and rain, used by the globe's colours, `yield_with_flow`, ways of life and the trade goods. The code has four definitions of "forest" today, including Sprint 11's `forest_index` for timber (`sim/core/src/sim/economy.cpp`). Per biome: which foods it can yield (grain, livestock, fish, wild) and how much, with some biomes yielding none. Base the table on real-world agriculture and pastoralism, and record it in the decision log. Then check the default world against the diagnostics and keep Sprint 11's trade tests passing (adjust a test only where the history it relied on changed, and say so).
5. **Land changes rain** (decision 2). `shape_land` updates local `normal_rain_` (temperature already follows the lapse rate), and the yields, drainage and trade follow. A native test: a ridge raised across the wind dries the lee side.
6. **Part 2's time** (decision 4; F1). Every Part 2 timing in planet years; an Earth-years display setting. Track Part 2 time from the commit (`era_years_`, or whole sub-ticks), so 1 second a second advances exactly, not in about 30-second steps at 4.5 billion years. Let the close-up sun move at slow speeds. Check a short-year planet (0.24 Earth years) and a long one (2.8).
7. **Tool reach per tool** (decision 3). `plan_shape` refuses targets beyond the known land; `plan_reveal`, `plan_river` and `cast_weather` don't. Give each tool its own declared reach, set to the known land for all current tools, refused with a reason the player can read.

## Best effort, in this order

8. **Things stand on the ground they're drawn on** (workstream B).
9. **Simulation correctness** (workstream E).
10. **Tests that prove what they claim** (workstream G). Add tests alongside every fix above, too; this item covers the old tests the review found hollow.
11. **The interface** (workstream F).
12. **Reaches in kilometres** (A5). Split, move and land-use reaches, the 28 km divisor and the weather grid level are counted in cells; express them in km so other planet sizes and grid levels play the same.

## Workstreams

### B. Things stand on the ground they're drawn on

Sprint 11 placed villages, footings and rivers on the patch's mesh, and fixed the view-toggle and rebuild cases. Left:

- Clamp the patch's detail octaves to what its vertex spacing can show, and keep detail out of river beds.
- Draw rivers, borders and territory as overlays on the terrain instead of lifted ribbons, or conform both ribbon edges with a depth bias.
- `RegionView.pick()` intersects a unit sphere: on a 2,000 m highland a click lands 33 to 113 km off. Intersect the drawn terrain.
- Hut clusters and old-site footings use one centre height on slopes; ground each hut.
- The rest of F12: Texture F's "no life" sentinel interpolated across living coasts; hillshade baked over the sun's shadows; contours from smoothed height while the land uses detail; fields painted on cliffs; `border_keys` shared across peoples.

### C. The performance budget

Targets: 60 fps 1% lows at 2560×1440, and the 33 ms tick plus snapshot in the strict native test.

- **GPU uploads** (F6.1, F6.4): copy-on-write reallocation and a double copy of 21 to 31 MB a snapshot; textures A to D uploaded unchanged while paused; Texture H rebuilt every season though most of its channels are unread.
- **Shaders** (F6.2, F6.3): land and ocean shading both run on every pixel; the clouds' noise close up; 4-split 4096² shadows over meshes that use `discard`.
- **Main-thread waste** (F6.6): the hidden minimap's `_process`, hover throttling off while paused, traffic transforms written every frame while paused, `_sync_marks` defeating its cache.
- **Sprint 11's trade layer**: its periodic rebuild (routes fetched and laid out every two seconds while time runs) and the continent map's tint every three seconds cost Part 2 about 10 fps at the 1% low (Sprint 11 report).
- **Threads and drainage** (A3): `parallel_for` starts and stops raw threads (about 345 a second at geological speed), and `climate.cpp` and `life.cpp` hard-code 8 threads; use one pool sized from `worker_threads_`. `reveal_salt` rebuilds the whole planet's drainage though nothing moved.
- **The budget test** (review section 4): report tick and snapshot separately (the snapshot is one noisy sample today), show strict results, and time a level-8 `build_drainage`.

### D. Threads and saves

- **`SimRunner`** (F10): one FIFO queue for requests and commands, so an edit made before a save is in the save and no command from the last planet reaches the next. Compute previews outside `preview_mutex_` so the cursor never waits. Make the wait wake on new work. Gate the interface on a planet serial, so a snapshot from the planet before can't run its sync on the new one.
- **Saves** (F11, A4): finiteness checks on loaded parameters, terrain, climate and history arrays, and NaN-safe clamps; bounds checks on diversions and `known_km`; validate `read_command` per command type; log commands after they are sanitised and drop no-op Undo and Redo; save and hash `Climate::annual_` and the seed; `plan_eons` must not count undone strokes. Consider length-prefixed named chunks, so a format change stops breaking every earlier save.

### E. Simulation correctness

- `land_use` keeps at most two peoples per cell and silently drops a third (F4.2).
- Rivers and tools (F13): diverted rivers climbing walls; diversions that outlive cycle pruning; `plan_river`'s cycle check bypassed for 40 mana and its sea-join misreport; dams that defeat `plan_reveal`'s check; flat plains reading as salt hollows; closed basins leaking rain over their rim.
- Memory and the record (F13): the six-story cap that stops flood adaptation; myths deduplicated by blessing, not kind; a stale `uphill` after a flood move; cause chains evicted past 240 entries; `Group::place` not refreshed after a river move or reshaped land; overlapping weather events credited with the wrong sign; the Salt voice topic bypassing the misleading-voice rule.
- Sprint 11's region names repeat for villages in one region in the record ("the river valley of Taivim turns to timber" twice).

### F. The interface

- Pin tooltips never show (their buttons stop the mouse); the people-rename field is destroyed mid-typing by card rebuilds; one calendar (the HUD divides by the year length, 13 other places don't; decision 4 settles which); `NameDialog` leaves the HUD clickable; Esc skips open panels.
- **Notifications** (A6): a feed with its own ids instead of a single interrupt slot; toasts apart from auto-pause; camera jumps on click, not forced; the war notice respecting Attention. Keep the existing Attention settings' meaning.

### G. Tests that prove what they claim

From the review's section 4: `peoples_test` asserts a split it never sees (`peoples >= 1`); the mid-war save test never steps the loaded copy; the eon lock test steps once, before the fate update that would break it; the chronicles test doesn't check order. Run Part 2 tests in the bounds-checked build (`sim_tests_checked` in `tools/ci.ps1`). The smoke test should fail on `SCRIPT ERROR:` from captured stderr. Flow tests should send real input through `push_input` at 1280×720 and cast River, Shape and Salt for real.

## Not this sprint

- **Visual work**: Sprint 13. Fix what draws wrongly (workstream B); don't add new looks.
- **The architecture items**: one homeland disc and its 192-village and 12-people caps (A1), Texture G's single land-use byte (A2), the monolithic `get_state` and the UI god-scripts (A4). They are in the [roadmap](../../ROADMAP.md); take them up when a feature needs them.

## How we will know it worked

Each finding fixed has a check that fails without the fix. Before and after on the same saves: the strict native budget, windowed 1% lows at 2560×1440 in Part 1 and Part 2, and the default world's histories still recognisable (peoples, wars, trade) or their changes explained. Nothing a player can see changes except where a finding or an owner decision was the cause.
