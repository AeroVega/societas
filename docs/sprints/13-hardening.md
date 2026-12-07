# Sprint 13 draft: Hardening

**Planning draft, not an implementation kickoff.** Inspect the build when this sprint starts: every finding below was true at its stated commit, and later work may have moved or fixed it. Check each one in the code before changing anything.

## The assignment

Spend the whole sprint making what exists correct, fast and dependable. Add no new mechanics, goods, powers or visual features. Sprint 12 is the graphics sprint; this one is for what lies underneath.

The source is the [adversarial review of `4fe25b4`](../reviews/2026-12-06-adversarial-review-4fe25b4.md) (findings F1 to F13, A1 to A6, and its test-suite table). [Sprint 11's response](11-the-trade-overhaul/review-response.md) records what PR #25 fixed and what it left. This sprint takes the rest, plus Sprint 11's own known limits.

**Order with Sprint 12.** The rendering costs in workstream C (F6) set the budget Sprint 12 spends. Measure them, and fix the large ones, before Sprint 12 adds detail. Whether this whole sprint runs before Sprint 12 is the owner's choice.

## The owner's decisions (2026-12-06)

These answer the review's open design questions (its section 5). They are settled; build to them.

1. **The planet stays as Part 1 left it.** At the commit, spin, tilt, orbit and moon are locked, and so is the climate those set. In Part 2 the climate and the sea level do not drift. Only two things could change the climate, slightly: a player tool with that power (none exists yet) or a society far enough up the tech tree to change it (the game is not that far along). So Part 1's physical layers stop at the commit. Seasons still turn, from the locked tilt and orbit, over the frozen climate. Leave a clear place for a future climate-changing tool or society to make a small, explicit change.
2. **Reshaping land changes rainfall.** Raising or cutting ground changes the local rain the way a ridge would: rain shadows and wetter windward slopes, worked out deterministically from the frozen winds.
3. **Tool reach: the known land, for now, without locking it in.** Every current Part 2 tool works only within the known region. Don't hard-wire that as one global gate: give each tool its own declared reach, so a later tool can reach further without unpicking a project-wide rule.
4. **Part 2 counts planet years.** Speeds, spoilage, growth, cooldowns and the calendar measure the planet's own year. A setting lets the player see Earth years instead.
5. **Food follows real biomes.** Some biomes can yield every kind of food, some only certain kinds; some yield a lot, some a little, and some none at all.

## Workstreams

### A. The Part 2 world contract

- **Freeze the planet at the commit** (decision 1; review F7). Stop the atmosphere, the fate checks, life's spread, aerosols and climate drift in Part 2. Use the society's sea level everywhere in Part 2, including the shaders, `surface_points`, the region mesh and `land_use` after a load. Freeze the climatological winds at the commit for `wind_at`, so weather echoes don't depend on the playback speed. Compute annual rain and biome from annual-mean winds, not the season's. An auto-pause must not rewind time after the climate has stepped. This is also the largest share of the strict 33 ms budget's shortfall in Part 2.
- **One biome rule** (decision 5; F3). One classification from the frozen temperature and rain, used by the globe's colours, `yield_with_flow`, ways of life and the trade goods. The code has four definitions of "forest" today, including Sprint 11's `forest_index` for timber. Per biome: which foods it can yield (grain, livestock, fish, wild) and how much, with some biomes yielding none. Then rebalance the default world against the diagnostics and keep Sprint 11's trade tests passing.
- **Land changes rain** (decision 2). `shape_land` updates local `normal_rain_` (temperature already follows the lapse rate), and the yields, drainage and trade follow.
- **Planet years** (decision 4). Every Part 2 timing in planet years; an Earth-years display setting. Check a short-year planet (0.24 Earth years) and a long one (2.8).
- **Tool reach per tool** (decision 3). `plan_shape` refuses targets beyond the known land; `plan_reveal`, `plan_river` and `cast_weather` don't. Give each tool its own reach, set to the known land for all current tools.
- **A Part 2 clock of its own** (F1). Track Part 2 time from the commit (`era_years_`, or whole sub-ticks), so 1 second a second advances exactly, not in about 30-second steps at 4.5 billion years. Let the close-up sun move at slow speeds. Changes the save and the state hash.
- **Reaches in kilometres** (A5). Split, move and land-use reaches, the 28 km divisor and the weather grid level are counted in cells; express them in km so other planet sizes and grid levels play the same.

### B. Things stand on the ground they're drawn on

Sprint 11 placed villages, footings and rivers on the patch's mesh and fixed the view-toggle and rebuild cases. Left:

- Clamp the patch's detail octaves to what its vertex spacing can show, and keep detail out of river beds.
- Draw rivers, borders and territory as overlays on the terrain instead of lifted ribbons, or conform both ribbon edges with a depth bias.
- `RegionView.pick()` intersects a unit sphere: on a 2,000 m highland a click lands 33 to 113 km off. Intersect the drawn terrain.
- Hut clusters and old-site footings use one centre height on slopes; ground each hut.
- The rest of F12: Texture F's "no life" sentinel interpolated across living coasts; hillshade baked over the sun's shadows; contours from smoothed height while the land uses detail; fields painted on cliffs; `border_keys` shared across peoples.

### C. The performance budget

Targets: 60 fps 1% lows at 2560×1440 ([technical-design.md](../technical-design.md)), and the 33 ms tick plus snapshot in the strict native test (`SOCIETAS_STRICT_PERF=1`). Both builds missed the strict test in Sprint 11. Sprint 11 also left Part 2's 1% low about 10 fps under its baseline.

- **GPU uploads** (F6.1, F6.4): copy-on-write reallocation and a double copy of 21 to 31 MB a snapshot; textures A to D uploaded unchanged while paused; Texture H rebuilt every season though most of its channels are unread.
- **Shaders** (F6.2, F6.3): land and ocean shading both run on every pixel; clouds' noise close up; 4-split 4096² shadows over meshes that use `discard`.
- **Main-thread waste** (F6.6): the hidden minimap's `_process`, hover throttling off while paused, traffic transforms written every frame while paused, `_sync_marks` defeating its cache.
- **Threads and drainage** (A3): `parallel_for` starts and stops raw threads (about 345 a second at geological speed), and `climate.cpp` and `life.cpp` hard-code 8 threads; use one pool sized from `worker_threads_`. `reveal_salt` rebuilds the whole planet's drainage though nothing moved.
- **The budget test** (review section 4): report tick and snapshot separately, show strict results in every report, and time a level-8 `build_drainage`.

### D. Threads and saves

- **`SimRunner`** (F10): one FIFO queue for requests and commands, so an edit made before a save is in the save and no command from the last planet reaches the next. Compute previews outside `preview_mutex_` so the cursor never waits. Make the wait wake on new work. Gate the interface on a planet serial, so a snapshot from the planet before can't run its sync on the new one.
- **Saves** (F11, A4): finiteness checks on loaded parameters, terrain, climate and history arrays, and NaN-safe clamps; bounds checks on diversions and `known_km`; validate `read_command` per command type; log commands after they are sanitised and drop no-op Undo and Redo; save and hash `Climate::annual_` and the seed; `plan_eons` must not count undone strokes. Consider length-prefixed named chunks, so a format change stops breaking every earlier save.

### E. Simulation correctness

- `land_use` keeps at most two peoples per cell and silently drops a third (F4.2).
- Rivers and tools (F13): diverted rivers climbing walls; diversions that outlive cycle pruning; `plan_river`'s cycle check bypassed for 40 mana and its sea-join misreport; dams that defeat `plan_reveal`'s check; flat plains reading as salt hollows; closed basins leaking rain over their rim.
- Memory and the record (F13): the six-story cap that stops flood adaptation; myths deduplicated by blessing, not kind; a stale `uphill` after a flood move; cause chains evicted past 240 entries; `Group::place` not refreshed after a river move or reshaped land; overlapping weather events credited with the wrong sign; the Salt voice topic bypassing the misleading-voice rule.

### F. The interface

- Pin tooltips never show (their buttons stop the mouse); the people-rename field is destroyed mid-typing by card rebuilds; one calendar (the HUD divides by the year length, 13 other places don't); `NameDialog` leaves the HUD clickable; Esc skips open panels.
- **Notifications** (A6): a feed with its own ids instead of a single interrupt slot; toasts apart from auto-pause; camera jumps on click, not forced; the war notice respecting Attention.

### G. Tests that prove what they claim

From the review's section 4: `peoples_test` asserts a split it never sees (`peoples >= 1`); the mid-war save test never steps the loaded copy; the eon lock test steps once, before the fate update that would break it; the chronicles test doesn't check order. Run Part 2 tests in the bounds-checked build. The smoke test should fail on `SCRIPT ERROR:` from captured stderr. Flow tests should send real input through `push_input` at 1280×720 and cast River, Shape and Salt for real.

## Not this sprint

The architecture items need their own planning: one homeland disc and its 192-village and 12-people caps (A1), Texture G's single land-use byte (A2), the monolithic `get_state` and the UI god-scripts (A4). They are in the [roadmap](../../ROADMAP.md)'s directions; take them up when a feature needs them.

## How we will know it worked

Each finding fixed has a test or capture that fails without the fix. Before and after on the same saves: the strict native budget, windowed 1% lows at 2560×1440 in Part 1 and Part 2, and the default world's histories still recognisable (peoples, wars, trade) or their changes explained. Nothing a player can see changes except where a finding was the cause. Report the baseline and final commits, the checks run, and what was left.
