# Sprint 12 plan: hardening

The brief is [12-hardening.md](12-hardening.md). This plan orders the work, names the check for each item, and tracks status. The report is [12-hardening/REPORT.md](12-hardening/REPORT.md).

Besides the brief, the owner asked at the kickoff for three engine items that fit the sprint's aim (input delay, frame rate, Vulkan): Vulkan made explicit as the rendering driver, the foundations for graphics quality presets, and no main-thread waits on the simulation's locks. They are phase 8.

## Baseline

- Commit `5aef20a` (Sprint 11 merged as PR #25), branch `t3/sprint-12-hardening`.
- The baseline binaries (`sim_tests.exe`, `sim_tests_checked.exe`, the extension DLL) are kept outside the tree so that budget runs and benchmarks can alternate with the new build on the same day.
- Year-510 saves of the default world come from `-tc="peoples in motion: write*" --no-skip`, one per build (the save version changes, so the baseline save doesn't load in the new build).

## Phases

Each fix lands in its own commit with a check that fails without it. Order follows the brief: items 1 and 2 first, since later measurements depend on them.

| Phase | Work | Check |
| --- | --- | --- |
| 0 | Baseline: native suite, strict and widened budgets (tick and snapshot apart), windowed 1% lows in Part 1 and Part 2 | Recorded in the report |
| 1 | **Freeze the planet at the commit** (decision 1, F7): no atmosphere, fate, life, aerosols or climate stepping in Part 2; the seasons turn from a cycle recorded at the commit over the frozen climate; one sea level; frozen annual winds for `wind_at`; annual rain and biome from annual winds; no clock rewind after anything stepped | Native: 40 ticks after the commit leave the ocean level, the air and the climate's annual fields unchanged, the season still turns; weather echoes don't depend on the speed |
| 2 | **The budget** (workstream C): tick and snapshot timed apart, strict results printed; the snapshot skips the downscale when the climate shown hasn't changed; copy-on-write-free uploads and A to D uploaded only when changed; land and ocean shading branched; Texture H keyed on what it shows; the hidden minimap and paused traffic idle; one thread pool; `reveal_salt` keeps the drainage; `build_drainage` timed at level 8 | Strict budget tests and windowed 1% lows before and after, alternating |
| 3 | **Threads and saves** (workstream D): one FIFO queue in `SimRunner`; previews outside the preview lock; the wait wakes on new work; a planet serial the interface checks; finiteness and bounds checks on load, commands logged after sanitising, no-op Undo and Redo dropped, `Climate::annual_` and the seed saved and hashed, `plan_eons` ignores undone strokes | Native tests per item |
| 4 | **One biome rule, food by biome** (decision 5, F3): one `classify_biome` from the frozen normals used by the globe, `yield_with_flow`, ways of life and trade goods; a per-biome food table (grain, livestock, fish, wild) in the decision log | Native: each biome's yields follow the table; Sprint 11's trade tests pass; default-world diagnostics compared |
| 5 | **Land changes rain** (decision 2): `shape_land` updates `normal_rain_` from the frozen annual winds | Native: a ridge across the wind dries its lee |
| 6 | **Part 2's time** (decision 4, F1): an era clock in planet years from the emergence; every Part 2 timing in planet years; an Earth-years display setting; the close-up sun moves at slow speeds | Native: 1 s/s advances exactly; a 0.24 and a 2.8 Earth-year planet keep four seasons a planet year |
| 7 | **Tool reach per tool** (decision 3): each tool declares its reach (the known land for all current tools); refusals name the reason | Native: each tool refuses a target beyond the known land |
| 8 | **Engine**: Vulkan set explicitly and reported by the benchmark and the smoke test; graphics quality presets (shadows, MSAA, SSAO and SSIL, cloud detail) as a setting applied at start and on change, default unchanged | Smoke test reads the driver; a preset switch changes the viewport's settings |
| 9 | Best effort, in the brief's order: B (ground), E (simulation correctness), G (tests), F (interface), A5 (reaches in km) | Per item |

## Risks

- **Seasons after the freeze.** The view's seasonal snow and temperature came from the climate stepping. A recorded cycle must look the same; captures and the Part 2 benchmark show whether it does.
- **History changes.** Planet years, the biome table and the frozen sea level all change the default world's history. The report compares peoples, wars and trade before and after and says why each changed.
- **Save version 13.** One bump for all format changes; the near-life fixture and the walkthrough saves are rewritten.
- **Timing noise.** Budget tests drift with the machine's day; base and new run alternately, more than once.

## Status

Tracked in the report's workstream table.
