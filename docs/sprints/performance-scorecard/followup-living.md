# Follow-up after Living weather: first descent, far-road buckets and native simulation

Paired measurements against `c26213c2` (PR #126 merged onto Living weather #125), using the same seed 1 saves (`seed1_y550.societas`, `seed1_y950.societas`, `seed1_y1300.societas`, SHA-256 `b35598a2645212603469fb703dd490dcaf7c6db75a38739bc028fb193c7ed515` for year 950), High, Forward+, 2560 × 1417, Godot 4.8 Vulkan on Ryzen 7 7800X3D and Radeon RX 9070 XT. All paired sets ran in strict A, B, B, A, A, B order.

## What changed

1. **First descent (`first_interval_ms`).**
   - `RegionView._update_streaming(true)` previously built every missing terrain tile sequentially on the main thread during `come_down(true)` (~337 ms). Both the `select_terrain_tiles` pass and the `surface_cut` pass now dispatch missing synchronous tile builds across `WorkerThreadPool.add_group_task` via `_build_tiles_sync` and commit on the main thread after join.
   - `SocietyView` previously deferred river course projection (`project_river_courses`, ~206 ms) until entering the close band, then blocked synchronously on a paused descent. Paused orbit now queues close-view river course projection (`RegionView.EXAGGERATION`) on a worker after `_site_prefetch` finishes, joined on consumption, clear, or exit without early publication.
2. **Far-road upload spikes and layout publish teardown (`places_upload`, `places_work`).**
   - `SimCore.build_far_road_buckets(planet_km, 32)` partitions far-road ribbons into 32 spatial buckets with per-bucket FNV-1a content signatures and tight AABBs, replacing the single monolithic `ArrayMesh` upload (17–22 ms across 10 of 13 segments). `PlacesView` uploads only changed buckets, sliced within `UPLOAD_US` during live play and flushed synchronously while paused or in `_flush_uploads()`.
   - `PlacesView._build_batch()` computes `solid_sig` on the worker instead of hashing `solid_boxes` on the main thread, and `_work()` retires replaced CPU containers (`_chunks`, `_published`, `harbours`, `_harbour_layouts`, `town_layouts`) via `_retire_on_worker`, cutting `places_work` peaks from 15–30 ms to 0.6–1.8 ms.
3. **Native full-simulation hotspots (bit-exact save output).**
   - `SocietyWorld::ore_map()` (`geology.cpp`) pre-filters positive-fit candidates once per mineral, compacts excluded cells after each root pick, and uses exact-epsilon cosine pre-filtering (`1e-9` rad fallback to `distance_km`), removing ~640 ms of single-threaded `acos` work on first load.
   - `seasonal_trade` and `build_net` (`economy.cpp`) reuse one flat `group_index`, `contact_by_pair`, and `people_by_id` across `both_use`, `link_is_open_fast` (no `std::string` allocation for open links), and pre-checked `s.projects` flags, and build the sorted `pair_links` lookup lazily over closed links only.
   - `yearly_wildlife` / `spread_lines` (`wildlife_people.cpp`) and `yearly_living` / `reckon_sickness` (`living.cpp`) replace repeated `s.group()`, `st.of()`, `std::lower_bound`, and `std::unordered_map` cell probes inside ring and `TradeLink` loops with flat O(1) cell and group indices, carrier-reach pruning, and exact-epsilon cosine distance pre-filters.

## Native equal-work control (3 runs A, B, B, A, A, B)

All three starting years produced byte-identical output saves and state hashes across every control and candidate run (`sha_all_equal = true`). All four camera replays on year 1300 (`away`, `home`, `orbit`, `unobserved`) produced the single SHA-256 `882a380e503f58254987863a78e2f7ab737dc2a6c47bbecc18cfc1ad99a6407a`.

| World (+15 years) | Control median (range) | Candidate median (range) | Δ % | Save bytes |
|---|---:|---:|---:|---|
| `seed1_y550` full | 74.58 ms/yr (74.3–76.7) | 36.89 ms/yr (36.5–38.0) | −50.5% | Identical |
| `seed1_y950` full | 168.74 ms/yr (168.2–169.8) | 128.28 ms/yr (122.4–233.4) | −24.0% | Identical |
| `seed1_y1300` full | 215.48 ms/yr (210.9–341.2) | 159.89 ms/yr (159.3–167.1) | −25.8% | Identical |

One candidate y950 run (233.4 ms/yr) and one control y1300 run (341.2 ms/yr) overlapped background CPU load on the machine; both are retained in the ranges above. On a quiet 25-year stack-sampled run at year 1300, simulation cost fell from 198.7 to 168.5 ms/yr.

## Isolated first descent (3 runs A, B, B, A, A, B)

| Median (range) | Control (`c26213c2`) | Candidate | Δ % |
|---|---:|---:|---:|
| `first_interval_ms` | 657.54 ms (647.0–658.1) | 146.29 ms (145.0–149.8) | −77.8% |
| `avg_frame_ms` | 7.60 ms (7.5–7.7) | 7.61 ms (7.4–8.0) | +0.1% |
| `p99_frame_ms` | 20.19 ms (19.5–20.5) | 19.60 ms (17.9–21.8) | −2.9% |
| `river_staging_bytes` | 0 | 0 | 0% |

## Continuous unobstructed play (`-Part2Play`, 3 runs A, B, B, A, A, B)

`tools/scorecard.py compare ... --play` returned **0 failures** (1 pass, 12 reviews). Candidate run 1 experienced a ~24 s background CPU spike during close-up, regional, and zoom (`15.0 / 23.8 / 22.8 ms` vs `8.4 / 7.3 / 8.3 ms` on run 2 and `9.8 / 7.9 / 8.7 ms` on run 3); all three runs are retained in the medians below.

- **First descent (`first_interval_ms`):** 657.29 ms (638.9–660.9) → **148.96 ms (143.8–149.1)** (−77.3%, disjoint ranges).
- **Peak `places_upload` medians:** 17.1–21.7 ms → **1.3–2.9 ms** across homeland, rain, river preview, and regional; 20.0 → 7.7 ms in close-up, 20.6 → 5.6 ms in zoom, 21.7 → 11.6 ms in village streets.
- **Peak `places_work` medians:** 15.0–30.2 ms → **0.6–1.8 ms** across homeland, river preview, close-up, and regional.
- **Notable frame-time and hitch medians:**
  - 1 year/s homeland: worst 50.6 → **22.6 ms**, >33 ms 2 / 80 ms → **0 / 0 ms**.
  - 3 years/s homeland: mean 11.07 → **8.61 ms** (−22.2%), worst 37.7 → **29.2 ms**, >33 ms 2 / 72 ms → **0 / 0 ms**.
  - 10 years/s homeland: mean 15.69 → **13.26 ms** (−15.5%), >33 ms 17 / 796 ms → **10 / 510 ms**, years/s 4.36 → **4.77**.
  - 30 years/s homeland: worst 58.1 → **45.1 ms**, >50 ms 1 / 58 ms → **0 / 0 ms**, years/s 5.08 → **5.33**.
  - 30 years/s planet view: years/s 4.75 → **5.25** (+10.5%).
  - Regional: worst 65.5 → **42.8 ms**, >33 ms 3 / 175 ms → **1 / 43 ms**, >50 ms 2 / 118 ms → **0 / 0 ms**.
  - Village streets: worst 49.5 → **42.1 ms**, >33 ms 8 / 290 ms → **2 / 77 ms**.

## Sandbox live speed cap and fast Time Jump

Full planetwide simulation at 10–30 years/s is CPU-bound on late-game worlds (~5–7 years/s at year 950–1300). Instead of compromising simulation fidelity, Sandbox live continuous speed is now capped at `1 year/s` (`modes::kSandboxTopSpeed = 6`, matching `society::kDefaultSpeed`), and **Time Jump** (`GenerationJump`) is the explicit way to fast-forward decades:

- **Core & rules:** `modes::kSandboxTopSpeed = 6` (`1 year/s`), `modes::kMinJumpYears = 1.0`, `modes::kMaxJumpYears = 100.0`. `Command::generation_jump(bool start, double years = 0.0)` accepts custom durations in Sandbox (default `30` years; Chronicles stays strictly locked to its earned `30`-year generation jump). `PlayMode::Unchosen` and developer `PlaytestAid::Uncapped` keep the full speed table for pre-mode saves, tests, and diagnostics.
- **Fast-jump execution (`SimRunner`):** While `sim_->jumping()` is active (after publishing the initial jump-start snapshot so the UI enters jumping state cleanly), `SimRunner::loop()` skips intermediate heavy `build_snapshot()` calls and the 30 Hz wall-clock sleep, stepping year-by-year back-to-back while updating a lightweight `JumpProgress` struct after every year. `SimCore::jump_progress()` lets the UI animate the clock, progress bar, population, and live throughput at full frame rate with zero GPU texture or 3D scene churn mid-jump, then publishes one full snapshot when the jump finishes or is stopped early.
- **Explicit time-bar UX:** Added a `Jump` dropdown (`10 / 30 / 100 years` in Sandbox; earned `30 years` in Chronicles) and `Stop jump` control directly in the top time bar alongside the live speed controls, plus multi-duration jump buttons and live throughput readout on the Generations page.

### In-game 30-year and 100-year Time Jump measurements (`--jump-bench`, 2560 × 1440, close view)

A second bit-exact late-game native optimization pass targeted the top sampled hotspots across `seed1_y1300`:
- **`seasonal_trade`, `append_river_links`, `build_links`, `econ_crafts` (`economy.cpp`, `society.cpp`):** flat CSR `Net` adjacency and `partners`, zero-allocation POD `Cand` candidates (materializing `hops`/`links` in parallel only for cargo-carrying asks), open-addressed `RouteIndex`, `thread_local` Dijkstra heaps, fixed-capacity river adjacency, parallel land + sea `append_surface_links`, cached `edge_cross_mask_` (used by `trade_step`, `trade_search*`, and `crossings_along`), and cached `local_need` / sort keys in `econ_crafts`.
- **Geology & prospecting (`geology.cpp`, `society.cpp`, `society_internal.h`):** skip `ore_cache_.clear()` in `set_overburden` when `overburden_` is unchanged, lock-free `OreCache::fast` atomic pointer (`ore_map_ptr()`), `ore_rule == 1` fast path in `read_outcrop`, O(1) `near_rock_idx` cell lookup, and incremental per-`Ctx` hash indices for `s.finds` and `s.ore_drawn`.
- **Peoples, settlements, wildlife, living, culture, storms, and voices (`peoples.cpp`, `settlements.cpp`, `wildlife_people.cpp`, `living.cpp`, `culture.cpp`, `storm_lore.cpp`, `chronicles.cpp`):** parallel `near_home` searches via `ThreadSearch`, direct same-people pre-union + boundary-vertex-only cross-people Dijkstras in `yearly_peoples`, O(1) `TakenLand` occupancy/market bitmasks, parallel neighbour spread in `yearly_living` and `spread_lines` with deterministic sequential apply, `SignalCache` + `unordered_set<uint64_t>` + pre-scored `std::sort` in `yearly_culture`, parallel `strikes_between` + `ApplyCache` in `storm_lore.cpp`, and bounded probe loops + fast `string_view` hashing in `pick_fresh_text`.

All three worlds kept **100% byte-identical saves and state hashes** (`seed1_y550`, `seed1_y950`, `seed1_y1300`) against `c26213c2` and `5de501f5`.

#### Native equal-work full simulation (+15 years, single-process `scorecard.py native`)

| World (+15 years) | `c26213c2` (`main`) | `5de501f5` (before late-game pass) | Final | Δ vs `5de501f5` | Δ vs `main` | Save bytes |
|---|---:|---:|---:|---:|---:|---|
| `seed1_y550` full (347 → 373 groups) | 74.58 ms/yr | 37.74 ms/yr | **32.07 ms/yr** (`31.2 yrs/s`) | −15.0% | −57.0% | Identical |
| `seed1_y950` full (1,751 → 1,770 groups) | 168.74 ms/yr | 130.07 ms/yr | **78.79 ms/yr** (`12.7 yrs/s`) | −39.4% | −53.3% | Identical |
| `seed1_y1300` full (2,323 → 2,337 groups) | 215.48 ms/yr | 167.75 ms/yr | **101.56 ms/yr** (`9.85 yrs/s`) | −39.5% | −52.9% | Identical |

#### In-game 30-year Time Jump (`--jump-bench=30`, 2560 × 1440, close view)

| World (30-year jump) | `5de501f5` | Final | Δ | Effective pace | Snaps | Avg / p95 / p99 frame ms | Save SHA-256 |
|---|---:|---:|---:|---:|---:|---:|---|
| `seed1_y550` (397 groups) | 1.25 s | **1.06 s** | −15.2% | 28.20 yrs/s | 2 | 6.78 / 7.19 / 19.80 ms | Identical |
| `seed1_y950` (1,794 groups) | 4.51 s | **3.14 s** | −30.2% | 9.54 yrs/s | 2 | 6.36 / 7.91 / 15.12 ms | Identical |
| `seed1_y1300` (2,361 groups) | 5.88 s | **4.11 s** | −30.1% | 7.30 yrs/s | 2 | 6.52 / 6.57 / 9.26 ms | Identical |

#### In-game 100-year Time Jump (`--jump-bench=100`, 2560 × 1440, close view)

| World (100-year jump) | Wall time | Effective pace | End settlements / pop | Snaps | Avg / p95 / p99 frame ms | >33 ms hitches (start + final settle) |
|---|---:|---:|---:|---:|---:|---:|
| `seed1_y550` | **3.53 s** | 28.33 yrs/s | 649 / 1.05M | 2 | 5.96 / 6.14 / 11.51 ms | 1 / 246 ms |
| `seed1_y950` | **8.96 s** | 11.15 yrs/s | 1,926 / 8.63M | 2 | 6.03 / 6.53 / 7.56 ms | 2 / 191 ms |
| `seed1_y1300` | **12.05 s** | 8.30 yrs/s | 2,520 / 14.80M | 2 | 6.16 / 6.58 / 7.70 ms | 2 / 273 ms |

## Visual check and limits

Matched captures (`region`, `valley`, `streets`, `wildlife` at village 83 on `seed1_y950.societas`) confirmed identical far-road coverage, river meanders, fields, riverbank vegetation, and village density between control and candidate.

Remaining bottlenecks for any future pass:
- `places_layout` (`places_diff`) and `trade_frame` / `scenery_fine_rebuild` still account for occasional 33–45 ms frames in late-game close-up and streets; village streets LOD0 `places_upload` still peaks around 11.6 ms on a single dense MultiMesh rebuild.
- Late-game full simulation is now near ~100 ms/yr at year 1300 (~9.85 yrs/s native, ~7.3–8.3 yrs/s in-game Time Jump including start/settle rebuilds); remaining cost is widely distributed across `seasonal_trade`, `yearly_wildlife`, `survival_moves`, `yearly_trade`, and `seasonal_voices` with no single dominant hotspot left.
- Existing inherited shutdown leak diagnostics remain unchanged.
