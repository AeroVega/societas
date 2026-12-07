# Response to the adversarial review of `4fe25b4`

[The review](../../reviews/2026-12-06-adversarial-review-4fe25b4.md) read `main` at `4fe25b4`, Sprint 11's baseline. PR #25 (then at `98aa9c8`) already changed much of the code it reads. Each finding below was checked against `98aa9c8`, not taken from the review's line numbers. Section B is done; section C is the [Sprint 13 draft](../13-hardening.md).

## A. Already addressed by PR #25

| Finding | What PR #25 does | What is left |
| --- | --- | --- |
| F1 clock freeze, speed-index checks | `time_carry_` keeps sub-ULP time, so 1 s/s advances (in about 30-second steps at 4.5 billion years; native test). Voices, traffic dots and river throttling key on `speed_years_per_second`. `_sync_era` and the brush multiplier only apply when not locked. Flow test and benchmark use `part2_speed`. The clock shows day and hour at 1 day/s or slower. | Exact sub-30 s time needs a separate era clock (deferred, C). Close-up `sun_hold` still fixes the sun in the regional view. |
| F2.2, F2.3 floating villages and rivers | Villages, footings and river edges are placed on the exact patch triangle (`region_surface_m`); river lift 120 m to 20 m; rivers draw over the land tint. | F2.1, F2.4, F2.5 (B1 to B3). |
| F4.1 salt during war | Salt and food move only on open links; `link_closed` refuses war and recent raids, and `salt_traded` is recomputed yearly from salt that arrived. | `yearly_peoples` sets a warring contact's state from raids only, until the next season overwrites it (B5). |
| F4.5 trade model | Village-to-village routes, stockpiles, transport losses by land, river and sea; `carry_food` removed. | None for this PR. |
| F5.1 left-click camera, F5.4 timeline jitter | Camera drags only with no tool armed; fixed-width clock and speed slots. | F5.2, F5.3 (B9). |
| F13 lone misleading voices | A misleading voice needs at least as many true voices already spoken, plus one. | The Salt-topic bypass (C). |
| A2 settlement tiers, A4 state size (partly) | Settlement levels drive the hut shader; routes and goods are fetched on demand, not in every state. | The rest is C. |
| Section 5, questions 5 and 6 | Seasons stay discrete at 1 s/s; only the clock, sun and animation run finer. The continent map shows terrain, rivers and villages. | Recorded in the decision log. |

## B. Fixed in PR #25

Small, contained fixes, mostly in code this PR already touches, in five commits by area (`a2e9903` war and land; `ed4ec63` planets and saves; `b462c2e` heights; `48ee7f2` stripes and pulse; `7de9602` view and input). The checks named ran and pass, except where the table says there is no direct test.

| # | Finding | Change | Check |
| --- | --- | --- | --- |
| B1 | F2.1 paused view toggle leaves villages at the old exaggeration | `toggle_region_view` and a patch install re-sync `society_view` | Flow test: toggle the region view while paused and compare a village's height with the surface |
| B2 | F2.4 second paused shape stroke lost | A pending rebuild in `RegionView`, built from `main.state` when the task finishes | No direct test: the flow test has no paused stroke while a grown patch builds |
| B3 | F2.5 camera height | `_surface_point` reads the height at `target`, not the homeland cell | Flow test on a plateau target |
| B4 | F6.5 noise built per point | Build `GradientNoise` once per `surface_points` call; skip detail when it fades to zero | Native: same heights as before; 400 points 2.2 ms one at a time, 1.6 ms at once |
| B5 | F4.1 residual | `hostile = c.war or recent raid` in `yearly_peoples` | Native: a warring contact is never Trading |
| B6 | F4.2 herders across a strait | Only land cells in ring 1 seed ring 2 | Native: herders on one shore do not claim the other |
| B7 | F4.3 emptied village raids | `market()` skips villages with no people | No direct test (the suite passes) |
| B8 | F4.4 shared war pressure | `pressed_a` and `pressed_b`. Changes the Contact layout inside save version 12, which no release has written yet, so no version bump | Native: one side pressed 3 seasons, then the other 1 season: no war |
| B9 | F5.2 stuck drag, F5.3 tool leaks across saves | Release drags on focus loss and in `_input`; a new planet or load resets tools, brush, act, stroke and buttons; the film and the commit's film put the tool down | Flow test: a release over a panel, a focus loss, the film, and a load |
| B10 | F8 `grid_generation` restarts at 1 | Process-wide atomic counter | Native: two simulations get different generations |
| B11 | F9 stale view after a paused shape, pool across loads | Key the society view on `next_land_edit`, `next_deposit` and a planet serial; clear the snapshot pool on new planet and load; reset the view in `create` and `load` | Native: shape land paused, rivers change |
| B12 | F11 save robustness | `get_array` skips `memcpy` for zero items; check bytes left before allocating the command log; compute `land["key"]` and `voice_key` as unsigned | Native: a truncated save with a huge log count fails cleanly |
| B13 | F12.1 territory hatching never shows | Stripe from a real surface coordinate | Capture of shared land before and after (in the report) |
| B14 | F12.2 contact route pulse runs one way | Pass flow direction and traffic to `trade_route.gdshader`; no pulse without traffic | Flow test of the encoding; the direction doesn't show in still captures |
| B15 | Section 4 budget claim | The report says the default tests pass at 50 ms and gives strict 33 ms results for both builds | Strict runs alternating with the baseline: both builds miss in Part 2 today |

After B1 to B15: the full native suite (247 cases pass), the smoke and flow tests (pass), the walkthrough's saves rewritten, captures for B13 and B14. No windowed benchmark: nothing changed runs per frame except the hatching (contested pixels only) and a cached camera pivot.

## C. Deferred: the [Sprint 13 draft](../13-hardening.md), or the roadmap

- **F1 era clock**: a separate `era_years_` changes the save format and the state hash. 30-second steps at 1 s/s are acceptable for now.
- **F2 deeper**: clamp detail octaves to the patch's resolution, carve river beds, draw rivers and borders as terrain overlays, heightfield picking for `pick()`.
- **F3 biomes**: needs an owner decision on how food yields follow biomes. Sprint 11 adds a fourth forest rule (`forest_index` in `economy.cpp`), so one shared classification is worth doing first.
- **F4.2 third people per cell** in `land_use`.
- **F6 GPU pipeline**: copy-on-write uploads, land and ocean shader branches, shadows over `discard`, Texture H, hidden panels' `_process`.
- **F7 Part 1 loop in Part 2**: needs the owner's answer to section 5, question 1. It is also the largest win for the 33 ms budget.
- **F10 SimRunner queue, preview locking, planet serial.**
- **F11 rest**: NaN checks, command canonicalisation, replay.
- **F12.3, F12.4, F13 hydrology, myths, records, UI.**
- **A1 to A6**, and section 4's test changes (`sim_tests_checked` coverage, smoke test stderr, `push_input` flow tests at 1280×720).

## Owner decisions

Answered on Dec 6 and recorded in the [Sprint 13 draft](../13-hardening.md): the planet stays as Part 1 left it; reshaping land changes rain; tools reach the known land, each by its own reach; planet years, with an Earth-years setting; food by real biomes.
