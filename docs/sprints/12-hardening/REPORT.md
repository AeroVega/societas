# Sprint 12 report: hardening

The brief is [12-hardening.md](../12-hardening.md); the plan is [12-hardening-plan.md](../12-hardening-plan.md). This sprint adds no mechanics, goods, powers or visual features. It makes Part 2 follow the owner's five decisions of Dec 6, brings both budget tests under 33 ms, fixes the review's thread and save findings, and adds three engine items the owner asked for at the kickoff: Vulkan made explicit, graphics quality presets, and less input delay.

- **Baseline:** `5aef20a` (Sprint 11 merged as PR #25).
- **Final:** the PR's head (the report's own commit sits on top of the last code commit, `b30ff17`).
- **Nobody has played it.** Everything below comes from tests, captures, diagnostics and benchmarks run by the agent.

## What changed for a player

- **The planet stays as Part 1 left it.** After the commit the sea level, the air and the climate don't move; the seasons still turn. Part 2 runs much lighter as a result (see "Performance").
- **Food follows the land's biome.** Grassland grows the most grain; the tundra grows none but keeps reindeer; the rainforest keeps almost no herds. Villages grow about a fifth slower on the default world.
- **Raised or cut ground changes the rain** around it: the windward side gets wetter, the lee and the districts downwind drier.
- **Part 2 counts the planet's years.** On a planet with a short or long year, a year a second is one of its years, and a season a quarter of it. Options has "Count Earth years, not the planet's". At a second a second the clock moves exactly (it used to step about 30 s at a time), and close up at an hour a second or slower the real sun moves.
- **Every tool reaches the known land**, and says so when pointed beyond it ("Beyond the land the people know: ..."). The weather tools used to reach the whole planet.
- **Options has a Graphics row** (Low, Medium, High; High is the game as before) and vsync now uses mailbox.
- **Interface fixes:** pin tips show, renaming a people no longer loses the field mid-word, Esc closes an open record, chronicles or help before the menu, the naming dialog blocks the HUD behind it, and opening the chronicles while the record fades out no longer re-opens it.
- **A hang at exit is fixed** (introduced and fixed within this sprint: the new worker pool's destructor deadlocked when the DLL unloaded).

## Baseline checks (before any change)

| Check | Result |
| --- | --- |
| Build (`scons`, `scons tests`, `scons tests_checked`) | Succeeded |
| Native suite (`build/sim_tests.exe`) | 247 passed, 0 failed, 38 skipped (3 min 19 s) |
| Strict budget, three runs (see "Performance") | Part 1 missed twice and passed once; Part 2 missed all three |
| Year-510 save of the default world | Written with the baseline binary (`-tc="peoples in motion: write*" --no-skip`) |

## Findings checked against the code

Each item was found again in the code at `5aef20a` before it was changed; the review's line numbers predate Sprint 11. Findings that no longer held, because Sprint 11 had fixed them ([its response](../11-the-trade-overhaul/review-response.md)), are listed there and not repeated: F2.1 to F2.5 in part, F4.1, F4.3 to F4.5, F5, F8, F9, F11's truncated-log and zero-length array cases, F12.1 and F12.2. Two findings needed a narrower fix than the review proposed:

- **F7.3 (the auto-pause rewind):** with nothing of Part 1's planet stepping, nothing runs ahead of the clock when it stops, so the rewind is now safe as it is.
- **F11 "save and hash `Climate::annual_` and the seed":** the seed was already saved (in the configuration); it was missing only from the hash.

## Workstream status

| Item | Status | What was done, or why not |
| --- | --- | --- |
| **1. Freeze the planet** (decision 1, F7) | Done | No atmosphere, fate, life, aerosols or climate stepping in Part 2. `Climate::freeze` keeps the commit's state as the saved, hashed base and records a year of seasons from it (twelve samples, shown in weekly steps); a load records the same year. One sea level (the society's) everywhere; the tilt's wander stops at the emergence; `wind_at` reads the frozen climatological winds; the annual rain and the biome take their slopes' factor from the year's winds. Native tests: 120 ticks leave the sea, air and annual climate unchanged while the season turns (the old code raised the sea 12 m); a loaded copy steps identically; the echo wind doesn't change with speed. |
| **2. Budget** (C) | Done in part | Strict 33 ms: both tests now pass (see "Performance"). Done: copy-on-write-free uploads and A to D only when changed (F6.1); land and ocean shading branched (F6.2); Texture H keyed on its content (F6.4); the snapshot skips the downscale and packing when the climate shown and the terrain are unchanged; the hidden minimap, the paused hover and paused traffic idle, the pin pulse hits the marks cache (F6.6); one thread pool (A3); `reveal_salt` keeps the drainage (A3); the budget test times tick and snapshot apart with the strict result printed, and times a level-8 `build_drainage` (57 ms). Trade layer: placed ways are cached; the route fetch every two seconds and the continent map's tint every three seconds remain. Not done: the clouds' close-up noise (only scaled by the graphics preset), shadows over the terrain shaders' `discard` (F6.3), Texture H's unread channels. |
| **3. Threads and saves** (D) | Done, chunked saves not | One FIFO queue; previews off the preview lock; the wait wakes on new work (a watched cell's snapshot after 0.03 ms on average, 18 ms before); a planet serial the interface checks. Loads refuse non-numbers in parameters, heights, air, history and normals, diversions off the grid and a known land past its cap; commands are logged as they take effect (per-type checks; out-of-range values clamped; no-op undo and redo, and commands a locked planet ignores, not logged); the climate's mode is saved; the seed is hashed; `plan_eons` counts only strokes still standing. Length-prefixed named chunks were considered and left: this sprint needed one version bump (13), and chunking every struct is a larger change than the brief's "consider". |
| **4. One biome rule, food by biome** (decision 5, F3) | Done | `classify_biome` from the frozen normals drives the globe's biome map, `yield_with_flow`, the ways of life (through the yields), the trade goods, the place names and, since the Dec 7 owner decision, the eons' choice of the homeland (`homeland_forest`; the closed-canopy test is gone, so the homeland moved: see "Owner decisions"). The per-biome food table is in the decision log ([technical design](../../technical-design.md)). |
| **5. Land changes rain** (decision 2) | Done | `shape_land` updates `normal_rain_` with each slope's factor under the frozen year's winds and a rain shadow over four districts downwind. Native: a 200 m stroke took the windward district from 750 to 773 mm and the four lee districts from 1,270 to 1,220 mm. |
| **6. Part 2's time** (decision 4, F1) | Done | `era_years`, planet years from the emergence, saved and hashed; every society time, cooldown and duration counts in it; speeds of a season a second and up are planet seasons and years, the slower ones real time; one calendar in the interface with the Earth-years setting; the sun from the emergence plus the era, moving close up at slow speeds. Native: 90 s of play at a second a second is 90.000 s; on a 0.24-year and a 2.83-year planet a season a second gives four seasons a planet year and a year a second one planet year. |
| **7. Tool reach** (decision 3) | Done | `tool_reach` per tool, all `KnownLand`; plans, previews and casts refuse beyond it with a reason and spend nothing. The starting known land includes the homeland's plain, and a trouble's suggested target is drawn back into the known land (2,007 readings over 400 years checked at the time; 2,518 after the homeland moved, all in reach). Since Dec 7 only one trouble's target ring is shown at a time. |
| **8. Ground** (B) | Deferred | Not reached: detail octaves, river overlays, `pick()` on the drawn terrain, per-hut grounding, F12.3 and F12.4. |
| **9. Simulation correctness** (E) | Done in part | F4.2 done: a cell keeps every people that works it (a native test with three peoples). The rest of E (river and tool edge cases, myth cap, `uphill`, cause chains, `Group::place`, weather signs, the Salt topic, repeated region names) not reached. |
| **10. Tests** (G) | Done in part | The split test runs the default grid and checks two peoples who meet; the mid-war copy is stepped beside the original; a new freeze test steps 120 ticks past the commit (the old lock test stepped once); the chronicles test checks order; `tools/ci.ps1` runs the checked build over Part 2's tests (117 cases); `tools/smoke-test.ps1` fails on `SCRIPT ERROR:` or `Parse Error:` in the output and on a run that doesn't exit. Not done: flow tests through `push_input` at 1280 × 720 with real River, Shape and Salt casts. |
| **11. Interface** (F) | Done in part | Pin tips, the rename field, one calendar (decision 4), the naming dialog and Esc. Flow checks cover Esc, the naming dialog and the calendar; the pin tip and the rename field have no automated check. Not done: the notification feed (A6). |
| **12. Reaches in km** (A5) | Deferred | Not reached. |
| **Engine** (owner, kickoff) | Done | Vulkan and Forward+ set explicitly with no Direct3D 12 fall back; the smoke test checks the settings, the game logs the driver and the benchmark records it (a windowed run reported Vulkan 1.4.359, Forward+, RX 9070 XT). Graphics presets Low, Medium and High in one table, applied at start and on change; High is the default and unchanged. Mailbox vsync. Each preset captured on the same close-up view (`--graphics=<0..2>` for tool runs; `preset_*_home_close.png` beside this report); the frame rate was measured at High only. |

## Performance

### The strict native budget

`SOCIETAS_STRICT_PERF=1`, the baseline binary and the new one alternating three times, nothing else running. Tick and snapshot are reported apart; the budget is tick plus half a snapshot (the runner publishes every second tick). The baseline's snapshot is the old test's single sample (including a step), the new test's an average over 20 to 30 snapshots, so the two snapshot columns aren't measured the same way.

| Test | Baseline: tick / snapshot / budget | New: tick / snapshot / budget |
| --- | --- | --- |
| Part 1, a million years a second | 22.7, 22.7, 22.8 / 22.7, 23.5, 19.8 / 34.0, 34.4, 32.7 ms | 22.4, 22.4, 22.8 / 13.9, 13.9, 14.3 / 29.4, 29.3, 29.9 ms |
| Part 2, 30 years a second | 22.3, 22.5, 22.3 / 28.2, 28.1, 31.5 / 36.4, 36.6, 38.0 ms | 5.8, 5.7, 5.8 / 3.7, 3.6, 3.5 / 7.7, 7.5, 7.6 ms |
| Part 2, a year a second (new test) | | 0.52, 0.52, 0.51 / 15.5, 14.9, 14.9 / 8.3, 8.0, 8.0 ms |

The Part 2 test's world differs between the builds (baseline 246,185 people in 154 places at its test point, new 187,627 in 169: food by biome). The baseline misses 33 ms in Part 1 twice and in Part 2 three times; the new build passes all nine. Part 1's tick is unchanged (its climate step, about 20 ms, is Part 1's own and was out of scope); its snapshot fell with the thread pool's eight workers.

### Windowed frame rate

`tools/benchmark.ps1` at 2560 × 1440, fullscreen, vsync off, the baseline (a scratch worktree at `5aef20a` with the baseline's DLL) and the new build alternating twice, nothing else running. Part 1 is the full benchmark's eleven Part 1 segments; Part 2 runs from each build's own year-510 save of the default world (`-Part2Save`; the save format differs, so each build wrote its own). JSON reports beside this report (`base_*`, `new_*`). The new build's reports record the renderer: Vulkan, Forward+, graphics preset High.

| | Baseline (two runs) | New (two runs) |
| --- | --- | --- |
| Part 1: mean of the segments' 1% lows | 92.6, 88.3 fps | 144.3, 144.5 fps |
| Part 1: worst segment's 1% low (sculpting) | 78.0, 74.2 fps | 113.8, 115.9 fps |
| Part 1: mean average fps | 327, 307 | 372, 375 |
| Full run, overall 1% low | 58.2, 58.1 fps | 81.4, 79.9 fps |
| Part 2 (year 510): overall 1% low | 42.0, 42.2 fps | 64.3, 62.4 fps |
| Part 2 (year 510): worst segment's 1% low | 33.1, 34.1 fps (a year a second, rain armed) | 58.8, 58.2 fps |
| Part 2 (year 510): average fps | 125.0, 125.4 | 151.9, 150.9 |
| Part 2 (year 510): longest frame | 46.4, 47.2 ms | 40.1, 30.5 ms |

Part 2's segments, 1% lows in the two new runs: a season a second 68.4 and 66.9; a year a second 67.1 and 66.6; 3 years a second 64.5 and 59.3; 10 years a second 60.9 and 58.2; 30 years a second 82.7 and 73.3; 30 years a second from orbit 69.5 and 66.0; rain armed 58.8 and 60.2; the river tool armed 61.3 and 62.7. So Part 2's overall 1% low is above the 60 fps target, and three of its sixteen segment readings fall 0.7 to 1.8 fps short of it (at 3 and 10 years a second and with rain armed). What is left there, from the benchmark's own timings: the snapshot at a year a second and slower (about 15 ms on the sim thread, every snapshot, because the season shown changes), the trade layer's route fetch every two seconds while time runs, and the continent map's tint every three seconds.

## The default world's history

Measured with the default-world diagnostics (`peoples timeline on the default world`, `wars on the default world`, `sprint 11: trade on the default world`), baseline and final binaries, 700 years with no player:

| | Baseline | Final |
| --- | --- | --- |
| Peoples | 2 (split at year 150), one contact | 2 (split at year 150), one contact |
| Villages | 192 by year 400 | 192 by year 400 |
| Herding villages at year 400 | 33 | 36 |
| People at years 300, 500, 700 | 94,000, 549,000, 691,000 | 82,000, 431,000, 543,000 |
| Sailing | from year 250 | from year 250 |
| Sea links at year 700 | 42 | 41 |
| Wars between the people and the Dadeim | years 344, 426, 494, 564, 647 | years 375, 450, 524, 597, 670 |
| Known land at year 1 | 350 km (547 km by year 50) | 547 km |

Why: food by biome trims grain on forest land and adds thin cold pasture, so villages grow about a fifth slower and wars over the same dry plain come about 30 years later. The frozen planet changes nothing the society reads (its normals were already frozen at the commit). The known land starts at 547 km because it now holds the homeland's plain; nothing in the society's rules reads it. The sprint 8 scenario test (a moved river's flood becomes a story) finds one flood story and one old site already in place before the river move; the test now checks that the story traced to the move is a new one.

## Checks run on the final code

| Check | Result |
| --- | --- |
| `scons`, `scons tests`, `scons tests_checked` | Succeeded |
| Native suite | 267 passed, 0 failed, 38 skipped (3 min 5 s) |
| Bounds-checked subset (the CI's list, now with Part 2) | 117 passed, 0 failed |
| `tools/smoke-test.ps1` (smoke and flow tests, stderr scanned) | Passed (40 s; the flow test took over 10 minutes before the exit hang was fixed) |
| Negative check of the smoke script | An injected runtime script error failed it with the error named (exit 99); with a 20 s limit the hung run failed (exit 98) |
| Strict budget, alternating three times | See "Performance" |
| Windowed benchmarks, alternating twice | See "Performance" (eight runs, all completed) |
| Default-world diagnostics, baseline and final | See "The default world's history" |
| The walkthrough save writers (world remembers, peoples in motion, near-life play save, trade overhaul) | All write their saves. The trade overhaul's sea crossing opened at year 258 in Sprint 11's history; the first sea route now opens at year 212, so its saves moved to years 200 (before boats), 216 (crossing open) and 218 (storms), and the writer now checks there is no sea route at 200 |
| Windowed capture of a Part 2 save (close-up and regional land) | The new build's land, villages and routes draw as Sprint 11's capture at the same view |
| The same capture at Low, Medium and High | Each renders with Vulkan and exits cleanly; Low is softer, without ambient occlusion |
| CI on GitHub | See the PR |

New native tests: the frozen planet (3), the snapshot's reuse, the drainage kept by salt, the runner's order, serial and wake (3), saves (4), food by biome, the ridge's rain, the tools' reach, planet years (2), the trouble targets and the plain, three peoples on one cell.

## Known limits

- **Nobody has played it.**
- **The frozen seasons are recorded, not stepped.** Twelve samples a year, interpolated weekly; captures in a single season matched Sprint 11's look, but no one has compared a whole year of seasons by eye. Recording a year costs about 48 climate steps at the commit and at each Part 2 load.
- **Part 2 at a year a second still downscales every snapshot** (the season changes faster than the snapshots); the snapshot then costs about 15 ms on the sim thread.
- **Planet years apply to the society's time, not its climate:** the normals stay in millimetres a year and degrees, so a planet year's harvest on a short-year planet is what that climate gives in an Earth year.
- **The reshaped ground's rain shadow is in the normals only:** the view's annual rain shows the slopes' change but not the shadow downwind.
- **Graphics presets:** each was captured once on the same view; only High was benchmarked, so Low's and Medium's frame rates aren't measured.
- **The trade layer's route fetch every two seconds and the continent map's tint remain** on the main thread.
- **Pin tips and the rename field have no automated check.**
- **Saves from Sprint 11 and earlier don't load** (version 13).
- **Deferred:** workstreams B, most of E, the flow tests through real input, the notification feed (A6) and reaches in km (A5).

## Owner decisions

Answered by the owner on Dec 7. The code does not yet reflect these answers except where noted.

1. **The eons' forest:** do not keep the old forest rule. The project is ambitious and forward-looking, and past decisions should not hold back new mechanics and vision. The homeland's closed-canopy test goes, and the homeland may move to the biome rule. **Built** (commit: the one titled "The eons' homeland follows the biome rule"). Check that fails without it: the native test "the eons' forest is the biome rule's forest", which compares `homeland_forest` with `forest_biome(land_biome(...))` over temperatures -15 to 35 C and rain 0 to 4,000 mm and requires the old rule to have differed. What changed in the default world's history: see "Decision 1: the homeland moved" below.
2. **Speeds below a season:** slower speeds exist so the player can explore the world without pausing it. The world must keep animating at these speeds rather than halting. Units: the planet's own day by default. The existing "Count Earth years, not the planet's" Options row switches them to Earth-equivalent units; it is one control, not two. **Built**, in the commit titled "Slow speeds count the planet's own day and keep the weather animating". A planet's second, minute, hour, day and week are its day over 86,400, 1,440, 24, 1 and 7 (`Simulation::slow_day_earth_days`: the planet's mean solar day, or an Earth day on a tidally locked planet; capped so a week stays under a season); the Options row sends `SetEarthUnits` to the core, which then counts Earth's seconds to weeks, and the time bar names them ("1 Earth day/s"). The existing close-up sun rule (the real sun moves at an hour a second or slower) is in turns of the planet's own day, so it follows. Weather now fades in and out over a few seconds of play at the slow speeds (see "Slow speeds: what froze"). Checks that fail without it: the native tests "the slow speeds count the planet's own day..." (a 30-hour-day planet) and "a weather event comes and goes on screen at the slow speeds", and the flow test's slow-speed units and Options-row checks.
3. **Troubles' targets beyond the known land:** rethink trouble targets. At the minimum, tone them down: too many are distracting to play. The drawn-back-into-reach rule as built is not the final answer. **Built (the minimum)**, in the commit titled "Show one trouble's target at a time": the target ring is drawn for one trouble at a time (the open, not-easing warning or crisis with the most people at risk) instead of every warning and crisis whose target lies more than 60 km away. The drawing-back rule is kept. Check that fails without it: the native test "only one trouble's target is shown at a time, and far fewer than before". Result over 400 years on the scenario world with the new homeland: 2,518 problem readings (the old figure, 2,007, was on the old homeland's history); every reading's target lies in the known land (the earlier test, unchanged, passes); target rings shown in 225 ticks against 509 ring-ticks under the old rule (56% fewer), and the old rule drew more than one ring in 152 ticks. Alternatives left for the owner, none built because each needs a design choice: (a) draw a target ring only in a crisis, not in a warning; (b) draw it only while the player has the mana to answer; (c) no rings at all, only the words in the panel and the record; (d) choose a target by what the weather could reach rather than drawing the river's upper reaches back toward the homeland; (e) show the ring only for the trouble the player has opened in the panel.
4. **The Options rows:** keep both the Graphics and Earth-years rows. The game will later get a full settings page, and these rows are its start. **Checked, no change** (after decision 2): the flow test builds an `OptionsPanel` and requires its Graphics row (with all three presets) and its Earth-years row, and the Earth-years row, the one control, switches the calendar and the slow speeds together (the Options row's text and the setting are unchanged; its row label now reads "Calendar and slow speeds (age of life)"). Graphics at Low and Medium was not re-run.

### Dec 7 follow-up: the four decisions built

Baseline: Sprint 12's final code at `91d8884` (the two docs-only commits after it, `6ab3840` and `f658d73`, changed no code). Commits, in order: `59338b7` the homeland follows the biome rule (decision 1); `f2500a8` one trouble's target at a time (decision 3); `62ba923` slow speeds count the planet's own day and keep the weather animating (decision 2); this report's commit (docs). Decision 4 is a check, covered by decision 2's flow-test check and needs no commit of its own.

| Decision | Status | Check that fails without it |
| --- | --- | --- |
| 1. Drop the closed-canopy homeland test | Built (`59338b7`) | Native test "the eons' forest is the biome rule's forest" |
| 2. Slow speeds keep the world animating, in the planet's day | Built (`62ba923`) | Native tests "the slow speeds count the planet's own day..." and "a weather event comes and goes on screen at the slow speeds"; flow test's units and Options-row checks; `slow_shots.gd` measurements (above) |
| 3. Fewer trouble targets | The minimum built (`f2500a8`); the rethink waits for the owner | Native test "only one trouble's target is shown at a time, and far fewer than before" |
| 4. Keep both Options rows | Checked, no change | Flow test "Options keeps its Graphics row and its Earth-years row" |

Checks run on the final code, with results:

| Check | Result |
| --- | --- |
| Baseline `tools/ci.ps1` at `91d8884` | All four stages passed: native 267 passed, 0 failed, 38 skipped (826,833 assertions); bounds-checked subset 117 passed, 0 failed; smoke and flow tests passed; launcher vet and tests passed |
| Final `tools/ci.ps1`, native stages | 271 passed, 0 failed, 38 skipped (836,016 assertions); bounds-checked subset 118 passed, 0 failed (107,708 assertions) |
| Final `tools/smoke-test.ps1 -NoBuild` (smoke and flow tests, stderr scanned) | Passed, no script errors. The CI's first flow run failed on a script error that the new Options-row check exposed: `UiMotion._process` assigned a freed slider to a typed variable. Fixed in `62ba923`; the stage then passed. |
| Launcher stage | Passed in the baseline run; unchanged since |
| Strict native budgets (`...fits the 33 ms budget`), base and new alternating three times | All pass, base and new. 1 My/s tick + half a snapshot: base 30.7, 29.8, 29.5 ms; new 29.6, 29.4, 29.7 ms. Part 2 at 30 years/s: base 7.5, 7.6, 7.5 ms; new 5.6, 5.4, 5.4 ms (the new history has fewer places at that point: 109 against 169). Part 2 at 1 year/s: base 7.7, 7.8, 7.8 ms; new 7.4, 7.2, 7.2 ms |
| Walkthrough saves regenerated | world remembers (y350, y620), peoples in motion (y100, y510) and the trade overhaul (now y400, y418, y420) all write their saves; the near-life fixtures are unchanged |

Frame times (`tools/benchmark.ps1`, 2560 x 1440 fullscreen, RX 9070 XT, base and new alternating, two rounds each). Base is `91d8884` built in a scratch worktree; new is this branch.

| | Base | New |
| --- | --- | --- |
| Part 1 (19 segments): average fps | 286.3, 284.9 | 285.0, 285.3 |
| Part 1: overall 1% low | 82.5, 81.1 fps | 81.5, 80.6 fps |
| Part 1: worst segment's 1% low | 65.6, 65.6 fps | 66.4, 61.2 fps |
| Part 2, year-510 save from the new history: average fps | 135.6, 133.8 | 135.9, 135.2 |
| Part 2, same save: overall 1% low | 20.8, 20.7 fps | 21.1, 20.6 fps |
| Part 2, same save: longest frame | 71.0, 80.2 ms | 69.6, 73.1 ms |
| Part 2, year-510 save from the old history (one run each): average, 1% low, longest frame | 157.4 fps, 66.6 fps, 30.0 ms | 158.2 fps, 68.5 fps, 29.6 ms |

The two builds cost the same, so decisions 2 and 3 add no measurable frame cost. **The year-510 world that decision 1 produces is much heavier for the view: Part 2's 1% low falls from about 67 fps to about 21 fps, in both builds.** The frames that fall are the segments at 3, 10 and 30 years a second and those with a tool armed (1% lows 17 to 20 fps, longest frame 65 to 71 ms); a season a second and a year a second stay at 49 to 56 fps. A profile of the new build on that save (`--profile`) puts it in `society_view`'s sync on the main thread: 10.0 ms on average and 59 ms at worst at 3 years a second, against 2.5 ms and 27 ms at a year a second. The native tick is not the cause (3.5 ms at 30 years a second). The cause inside the view was not found. This breaks Sprint 12's Part 2 budget (1% low at or above 60 fps) on the new default history; it needs its own fix before Sprint 13's scenes, and the fix is outside this task's scope (the view's rules, not a decision). The new history's year 510 holds about 480,000 people in 41 to 49 villages (against about 48,000 people in 46 villages); the per-group and per-route work in the view is the first place to look.

Which Part 2 views froze at the slow speeds, and what moves now: see "Slow speeds: what froze".

Playtest status: **not played.** Everything above is scripted checks, captures and measurements. The matched captures are in the scratch folder of this run (`slow_shots.gd` output: frames at each slow speed, close-up and from orbit, planet and Earth units); no one compared them by eye beyond the numbers listed.

Known limits and remaining owner decisions from this work:

- The new history's Part 2 frame time (above).
- Trouble targets: only the minimum is built. Alternatives (a) to (e) are in decision 3's entry above.
- The sun and the land at a second and a minute a second stay near-still (true rates); whether to fake motion there is open.
- Capture scripts that name districts around the old homeland (`land_shots.gd`'s three cells, `memory_shots.gd`'s `PLACE_CELL`, the salt view's "830 km west") were not updated.
- `tools/peoples-in-motion.ps1 -War` no longer starts before a war.
- The default planet's solar day is 1.0025 Earth days, so the Earth-units switch changes the slow speeds by a quarter of a percent there; the difference shows on planets with another day (tested on a 30-hour day) and on a tidally locked planet (an Earth day is used).
- Graphics at Low and Medium were not re-run.

### Decision 1: the homeland moved

With the closed-canopy test gone, the eons score a candidate homeland's forest-and-open-land mosaic with the biome rule's forest (`homeland_forest`). On the seed-1 level-7 world (the eon test's world) the homeland moved from 22°S 134°E (2,053 mm, 16.2 C) to 35°S 48°E (543 mm, 5.4 C, a cool grassland-and-forest edge). Why: the biome rule counts every forest biome as forest (temperate forest from 700 mm, boreal from 3 C), so land the old test called open now counts as forest and the mosaic score favours other places.

The default world (seed 1, level 6 or 7 as each diagnostic builds it), 700 years with no player, Sprint 12's final commit (91d8884) against this one:

| | Before | After |
| --- | --- | --- |
| Peoples | 2 (the second, the Dadeim, founded year 150) | 2 (the Dadeim founded year 108) |
| Villages | 192 by year 400 | 192 by year 450 (111 at year 400) |
| People at years 300, 500, 700 | 82,000, 431,000, 543,000 | 19,904, 239,713, 451,837 |
| Sailing | from year 250 | from year 349 |
| Wars between the two peoples | years 375, 450, 524, 597, 670 | years 269, 335, 396, 469, and on |

On the scenario test's world (`committed(sim)`, no player), the people number 87,749 at year 400 in 33 villages after the change and 11,892 in 46 villages before: the new homeland grows faster early and the old one later; the two probes are different worlds, so compare each only against its own row. The walkthrough saves were regenerated. The sprint 8 scenario's river move now targets district 71239, 152 km from the new homeland (it was 173818). The sprint 11 trade saves moved from years 200, 216 and 218 to 400, 418 and 420, because the first sea route now opens at year 418 (it was 212). `tools/peoples-in-motion.ps1 -War`'s year-510 save no longer sits before a war at year 519. Capture scripts that name districts around the old homeland (`land_shots.gd`'s three cells, `memory_shots.gd`'s `PLACE_CELL`, the salt view's "830 km west") were not updated and point at other land now.

### Slow speeds: what froze

Measured with `game/scripts/slow_shots.gd` (`--slow-shots=<dir> --save=<walkthrough save> [--earth]`) on the sea-open trade save (year 418, 1600 x 900 window), at each slow speed for 6 s of play. "Before" is Sprint 12's final build (the same tool on the same save, with the weather's fade restored to the old rule for the weather rows); "after" is this build. The default planet's solar day is 1.0025 Earth days, so its planet-day and Earth-day speeds differ by a quarter of a percent, and the measured sun and land moved the same before and after; the units matter on a planet with another day (checked by the 30-hour-day native test). Picture change is the mean difference between two frames 6 s apart, in percent.

| Speed | Close-up picture change, before | after | Rain cloud 6 s after a cast, before | after | Wet ground, before | after |
| --- | --- | --- | --- | --- | --- | --- |
| 1 second/s | 0.28% | 0.28% | 0.00 | 1.00 | 0.00 | 0.81 |
| 1 minute/s | 0.32% | 0.32% | 0.00 | 1.00 | 0.00 | 0.82 |
| 1 hour/s | 46.8% (the sun goes round in 24 s) | 45.1% | 0.00 | 1.00 | 0.00 | 0.82 |
| 1 day/s | 1.4% | 0.9% | 0.35 | 1.00 | 0.05 | 0.82 |
| 1 week/s | 3.8% | 3.2% | 1.00 | 1.00 | 0.99 | 0.99 |

What moved at each slow speed, before and after (planet-day speeds, close up; the figures are the same before and after except the weather):

- **Routes and their traffic: moved at every speed**, before and after (the dots' phase advanced 0.30 in 6 s at each).
- **Clouds and currents (the view's flow clock): moved at every speed**, before and after (6.0 s of flow time in 6 s). From orbit the picture changed 5.7 to 6.5% at a second and a minute a second before and 0.3% after: the first reading caught the camera still settling, so there is no real difference to claim.
- **The sun: sweeps at an hour a second and faster; at a second a second it turns 0.0004 rad (0.02 degrees) in 6 s and at a minute a second 0.027 rad (1.5 degrees)**, true to those rates. Effectively still at the two slowest speeds, before and after.
- **The land (season and growth, the snow line, rivers' colour): effectively still at a second and a minute a second, before and after**; the era advances 2e-7 and 1.2e-5 planet years in 6 s. At a day a second a season takes 91 s and the land changes visibly.
- **Weather the player casts: froze at a second, a minute and an hour a second before** (the rain's cloud and wet ground faded in over 0.04 and 0.12 planet years, which is 14 s of play at a day a second, a day at a minute a second), and **at a day a second showed 0.35 of its cloud after 6 s**. It now fades in over a few seconds of play at every slow speed (5 s for the clouds, 8 s for the ground, 30 s to linger) and out again; from a week a second the fades are the planet years they were.

Left as they are, and named for the owner: at a second and a minute a second the sun and the land stay near-still because a second of the planet's time is that short. The core's clock is exact there, and nothing in the view fakes a faster sun or season. If the owner wants those two speeds to show motion, the choice is a presentation one (an illustrative sun or a shortened season), the kind of distortion the decision log marks. Ground wetness and clouds do move.

## Playtest

Not played. To try it: start a new game or load a Sprint 12 save; in Part 2 run at a season a second and watch the snow line move while the sea stays; shape a ridge across the wind and watch the harvests on both sides; switch Options → "Count Earth years" on a planet with a long year; point a tool past the known land; set Graphics to Low and Medium.
