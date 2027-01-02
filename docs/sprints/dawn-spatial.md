# Dawn spatial indexing vs. scout route caching on dense worlds

January 1, 2027. **Keep PR #175 draft; do not adopt route caching.** Full route-tree caching (`C`, the prior PR #175 design) collapses to a **0.0% hit rate** by year 1300 and actively regresses CPU, wall time, worst seasonal stalls, and RSS (+69–75 MiB) relative to spatial indexes alone (`B`). A bounded per-party selective cache (`D`, ~1 KB/route, 1.0–2.9 MiB total) eliminates the memory penalty and FIFO evictions, but hits a structural ceiling: road-active dense worlds invalidate 65–69% of routes and widen harvest dispatches from 26 to 30 days, yielding **0.96–1.00× vs. `B`** with worse harvest stalls on seed 7 (16,715 communities). Spatial indexes alone (`B`) deliver a clean **1.09–1.11× CPU / 1.10–1.14× wall** speedup at years 1300–1500 with **0 MiB** additional RSS, lower worst-season stalls, and byte-identical histories.

Because the 1.4× sprint target cannot be reached by scout route caching without unacceptable memory or complexity, the `ScoutRoutes` cache has been removed from this branch, leaving only the zero-memory Dawn spatial indexes (`B`) and this evidence report for review. PR #173 (architecture research) and PR #174 (imported-stock accounting fix) remain untouched and independent.

## 1. Experimental design and isolation arms

All four arms share the accounting-corrected base (`9807a0dc`, PR #174) and identical `SocietyWorld::search` Dijkstra inner loops (the `sc.dist[k] <= d` micro-optimization from earlier PR #175 was excluded from all arms so indexing and caching are cleanly isolated):

- **A — Accounting-only baseline:** `9807a0dc` with no Dawn spatial indexes and no route cache.
- **B — Spatial indexes only (retained on this branch):** lazy sorted `GroupsByCell` index for scout encounters (`scouts_home`, preserving exact group-order conversations) and kin lookups (`nearest_kin`, preserving distance screen and first-living-kin tiebreak), plus append-only `Lived::members` people-to-group indexing in `weigh_places`. Zero persistent cross-season state.
- **C — Indexes + full 64 MiB FIFO route-tree cache (discarded PR #175 design):** `B` plus `SocietyWorld::ScoutRoutes` storing full 30-day shortest-path trees (up to 64 MiB / 16,384 trees, cell-level dirty stamps), widening `send_scouts` from 26 days to 30 days to share trees with `scouts_home`.
- **D — Indexes + bounded selective per-party route cache (experimental probe, not adopted):** `B` plus per-active-party storage of only the selected return path, destination neighbors, and touched region stamps (capped at 8 MiB / 16,384 parties; observed peak 1.00–2.92 MiB), widening `send_scouts` from 26 days to 30 days.

### Checkpoints and dense-world save-loader ceiling

Starting from the verified accounting-corrected year-1001 Level 8 Laconia roots (`build/dense/{7,9}-1000-1`), both seeds were advanced to year 1497 (`bad = 0` at every century):

| Seed | Year 1001 | Year 1100 | Year 1200 | Year 1300 | Year 1400 | Year 1497 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 7 communities (pop) | 7,009 (9.10M) | 8,621 (13.15M) | 10,307 (18.74M) | 12,315 (24.80M) | 14,710 (32.16M) | 16,694 (38.68M) |
| 9 communities (pop) | 7,024 (10.02M) | 8,027 (13.09M) | 8,804 (16.20M) | 9,663 (18.92M) | 10,571 (21.09M) | 11,641 (23.46M) |

**Shipping save-loader bug discovered:** Seed 7 at year 1200 (`s7-1200`, written cleanly by unmodified `ref.exe`) failed to reload on `main` / `9807a0dc` with `"corrupt history of the eons"`. Diagnostic loading confirmed `Society::load_body` (`sim/core/src/sim/society.cpp:1590`) rejects `links.size() > 65536`; `s7-1200` contains **69,676** trade links (rising to **90,641/season** by year 1497). Seed 9 remained under the cap through year 1497 (46,234 links/season) and reloaded cleanly on unmodified `ref.exe`. In the standalone `build/abc/` benchmark harness only, raising the `links`/`routes` loader guard from `65536` to `1000000` allowed all ten `s7` and `s9` checkpoints (years 1100–1497) to round-trip save/reload byte-identically without altering any simulation rule or saved byte.

### Measurement protocol

MinGW GCC 16.1.0 Windows x86-64 `template_release`, 2 simulation threads, fastest setting, attention off, idle machine (no competing builds or growth runs). Each checkpoint ran a 3-year (12-season) continuation (`1001→1004`, `1300→1303`, `1497→1500`) in mirrored interleaved order (`ABCDDCBA` on seed 7, `DCBAABCD` on seed 9), followed by quiet instrumented runs (`Axp`, `Bxp`, `Cxp`, `Dxp`) for subsystem and cache counters.

**Exact-history verification:** All **72 runs** (48 clean + 24 profiled across 6 seed×year checkpoints) produced **byte-identical final save SHA-256 digests** within each checkpoint, `bad = 0` imported-stock violations, and `n = 12` seasons. Year-1001 outputs also matched the prior `build/dense/trial-{7,9}-0-ref` reference saves byte-for-byte.

## 2. Clean benchmark results (years 1001, 1300, and 1497–1500)

Means of 2 mirrored clean runs per arm (individual run pairs in parentheses). Peak RSS is highest working set (MiB); Steady RSS is median working set over the second half of seasons (MiB); Worst stall is maximum single-season wall time (ms).

| Seed & window (final groups, pop) | Arm | CPU s (pair) | CPU s/yr | CPU vs A | CPU vs B | Wall s (pair) | Wall vs A | Peak MiB | Steady MiB | Worst stall ms |
| --- | --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| **Seed 7, 1001→1004** (7,009; 9.10M) | A | 7.008 (6.78, 7.23) | 2.336 | 1.00× | 0.98× | 6.125 (5.96, 6.29) | 1.00× | 907 | 813.2 | 936.2 |
| | B | 6.852 (6.88, 6.83) | 2.284 | 1.02× | 1.00× | 5.997 (6.01, 5.98) | 1.02× | 910 | 813.6 | 911.2 |
| | C | 6.352 (6.34, 6.36) | 2.117 | 1.10× | 1.08× | 5.513 (5.55, 5.48) | 1.11× | 981 | 893.3 | 988.9 |
| | D | 6.117 (6.02, 6.22) | 2.039 | 1.15× | 1.12× | 5.343 (5.30, 5.39) | 1.15× | 898 | 812.7 | 978.2 |
| **Seed 9, 1001→1004** (7,024; 10.02M) | A | 7.375 (6.97, 7.78) | 2.458 | 1.00× | 0.96× | 6.658 (6.26, 7.06) | 1.00× | 919 | 832.7 | 1,078.8 |
| | B | 7.055 (6.78, 7.33) | 2.352 | 1.05× | 1.00× | 6.296 (6.00, 6.59) | 1.06× | 919 | 831.9 | 1,041.4 |
| | C | 6.219 (6.34, 6.09) | 2.073 | 1.19× | 1.13× | 5.472 (5.53, 5.41) | 1.22× | 991 | 905.1 | 986.1 |
| | D | 6.656 (6.42, 6.89) | 2.219 | 1.11× | 1.06× | 5.934 (5.70, 6.17) | 1.12× | 922 | 835.9 | 1,159.8 |
| **Seed 7, 1300→1303** (12,401; 25.07M) | A | 14.719 (14.56, 14.88) | 4.906 | 1.00× | 0.90× | 13.016 (12.81, 13.22) | 1.00× | 1,124 | 953.9 | 2,097.9 |
| | B | 13.281 (12.84, 13.72) | 4.427 | **1.11×** | 1.00× | 11.531 (11.11, 11.95) | **1.13×** | 1,119 | 950.0 | **1,906.1** |
| | C | 13.969 (13.47, 14.47) | 4.656 | 1.05× | **0.95×** | 12.233 (11.83, 12.64) | 1.06× | 1,190 | 1,021.0 | 2,240.7 |
| | D | 13.883 (14.20, 13.56) | 4.628 | 1.06× | **0.96×** | 12.120 (12.47, 11.77) | 1.07× | 1,124 | 956.4 | 2,436.3 |
| **Seed 9, 1300→1303** (9,668; 18.98M) | A | 8.844 (8.86, 8.83) | 2.948 | 1.00× | 0.92× | 7.902 (7.90, 7.90) | 1.00× | 1,037 | 866.1 | 1,254.2 |
| | B | 8.125 (8.17, 8.08) | 2.708 | **1.09×** | 1.00× | 7.220 (7.21, 7.23) | **1.09×** | 1,039 | 867.5 | **1,232.9** |
| | C | 8.508 (8.64, 8.38) | 2.836 | 1.04× | **0.96×** | 7.621 (7.69, 7.55) | 1.04× | 1,111 | 944.4 | 1,363.1 |
| | D | 8.125 (8.20, 8.05) | 2.708 | 1.09× | 1.00× | 7.248 (7.28, 7.21) | 1.09× | 1,036 | 867.8 | 1,357.9 |
| **Seed 7, 1497→1500** (16,715; 38.60M) | A | 22.422 (22.53, 22.31) | 7.474 | 1.00× | 0.92× | 19.418 (19.43, 19.41) | 1.00× | 1,348 | 995.7 | 2,910.9 |
| | B | 20.656 (20.62, 20.69) | 6.885 | **1.09×** | 1.00× | 17.710 (17.65, 17.77) | **1.10×** | 1,350 | 1,007.0 | **2,728.2** |
| | C | 21.570 (21.56, 21.58) | 7.190 | 1.04× | **0.96×** | 18.582 (18.62, 18.54) | 1.04× | 1,419 | 1,082.3 | 3,011.5 |
| | D | 20.734 (20.80, 20.67) | 6.911 | 1.08× | 1.00× | 17.624 (17.63, 17.61) | 1.10× | 1,354 | 1,000.2 | 3,081.6 |
| **Seed 9, 1497→1500** (11,673; 23.52M) | A | 11.195 (11.33, 11.06) | 3.732 | 1.00× | 0.91× | 10.091 (10.08, 10.10) | 1.00× | 1,064 | 883.2 | 1,366.7 |
| | B | 10.148 (10.20, 10.09) | 3.383 | **1.10×** | 1.00× | 8.878 (8.88, 8.88) | **1.14×** | 1,054 | 887.9 | **1,319.5** |
| | C | 10.289 (10.33, 10.25) | 3.430 | 1.09× | **0.99×** | 9.303 (9.29, 9.31) | 1.08× | 1,128 | 958.8 | 1,452.1 |
| | D | 8.898 (8.88, 8.92) | 2.966 | **1.26×** | **1.14×** | 7.822 (7.81, 7.84) | **1.29×** | 1,066 | 890.8 | 1,460.9 |

## 3. Why route caching fails at planetary density

The instrumented `prof4` runs explain the exact mechanics behind both `C`'s collapse and `D`'s ceiling:

| Checkpoint | Dispatches / Returns | Road changes | C hit rate (evictions; built MiB; bytes/tree) | D hit rate (max routes; max MiB; bytes/route) | Net search cells: B → C → D |
| --- | ---: | ---: | --- | --- | --- |
| Seed 7, 1001 | 3,011 / 2,824 | 26 | 67.2% (1,557; 183 MiB; 46,077 B) | 63.7% (1,059; 1.00 MiB; 989 B) | 26.82M → 23.53M → 23.80M |
| Seed 9, 1001 | 3,550 / 3,315 | 18 | 46.3% (2,365; 287 MiB; 52,590 B) | 45.3% (1,208; 1.21 MiB; 1,049 B) | 31.06M → 28.96M → 29.08M |
| Seed 7, 1300 | 5,597 / 5,292 | 152 | **0.0%** (9,942; 684 MiB; 70,810 B) | 30.7% (1,989; 2.20 MiB; 1,158 B) | 64.81M → **69.24M** → 63.52M |
| Seed 9, 1300 | 4,758 / 4,408 | 18 | **0.0%** (7,823; 439 MiB; 49,955 B) | 39.8% (1,639; 1.50 MiB; 960 B) | 38.20M → **40.92M** → 37.84M |
| Seed 7, 1497 | 7,735 / 7,299 | 108 | **0.0%** (14,009; 1,001 MiB; 65,458 B) | 35.2% (2,624; 2.92 MiB; 1,168 B) | 100.49M → **106.67M** → 97.40M |
| Seed 9, 1497 | 5,999 / 5,526 | 24 | **0.0%** (10,010; 504 MiB; 44,260 B) | 85.1% (2,037; 1.75 MiB; 901 B) | 45.44M → **48.68M** → 34.23M |

1. **Full tree cache (`C`) collapses to 0% hits as concurrency exceeds FIFO capacity.** Dispatch hit rate is **0.0%** everywhere (`0 / 30,650` across all 6 checkpoints). At years 1300 and 1497, 1,639–2,624 scout parties are in flight concurrently, while the 64 MiB FIFO cap fits only 947–1,515 full trees (44–71 KB each). Every single tree is evicted before its scouts return, while widening every dispatch search from 26 to 30 days adds **+22–24% extra searched cells** (+6.18M cells on seed 7 y1497) and allocates **439–1,001 MiB** of churn.
2. **Selective per-party caching (`D`) shrinks retained memory ~50–60× (to 0.90–1.17 KB/route, 1.0–2.9 MiB peak, 0 evictions), yet still hits a hard ceiling:**
   - Widening `send_scouts` from 26 to 30 days adds **+22–24%** work to every harvest dispatch (+838 ms on seed 7 y1497, +444 ms on seed 9 y1497), which directly spikes the worst seasonal stall (+141 to +530 ms vs. `B`).
   - On road-active seed 7 (108–152 travel changes/3 yr), region-level invalidation drops return hits to 30.7–35.2%, erasing the return savings and leaving `D` at **0.96–1.00× vs. `B`**.
   - Even on road-quiet seed 9 y1497 with an **85.1% return hit rate** (cutting `phase_parting` from 1,697 ms to 227 ms), overall speedup reaches only **1.26× CPU / 1.29× wall** vs. `A` — still short of 1.4×.

### Unsuccessful lookups and wasted work

| Metric (3-year window, `Axp`/`Bxp`) | Seed 7 y1001 | Seed 9 y1001 | Seed 7 y1300 | Seed 9 y1300 | Seed 7 y1497 | Seed 9 y1497 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| `weigh_places`: `no_ground` / `declined` / `founded` | 3,934 / 2,558 / 39 | 4,571 / 1,961 / 41 | 8,518 / 2,348 / 104 | 6,731 / 1,649 / 32 | 12,193 / 3,458 / 97 | 9,018 / 2,270 / 64 |
| `nearest_kin`: `kin_found` / `no_kin` | 691 / 41 | 1,506 / 266 | 1,610 / 378 | 1,738 / 704 | 3,399 / 503 | 3,529 / 1,307 |
| `scouts_home`: empty path cells / total path cells | 23,703 / 98,926 | 15,194 / 122,683 | 45,224 / 218,884 | 18,550 / 151,053 | 59,314 / 310,581 | 26,426 / 176,042 |
| `survival_moves`: early exits / mobile checks | 20,200 / 23,387 (86.4%) | 18,108 / 22,222 (81.5%) | 33,804 / 38,262 (88.3%) | 29,040 / 35,020 (82.9%) | **47,532 / 53,052 (89.6%)** | **33,733 / 41,292 (81.7%)** |
| `survival_moves`: discarded cells / searched cells | 7.53M / 8.68M (86.8%) | 5.00M / 6.31M (79.3%) | 16.23M / 17.87M (90.9%) | 6.47M / 8.01M (80.8%) | **26.78M / 29.30M (91.4%)** | **6.98M / 8.78M (79.5%)** |
| `survival_moves`: actual relocations | 39 | 32 | 74 | 47 | 173 | 113 |

## 4. Quiet-machine subsystem breakdown at year 1497–1500 (`Bxp`, spatial indexes applied)

| Subsystem | Seed 7 y1497 (16,715 groups; 17,976 ms wall) | Share | Seed 9 y1497 (11,673 groups; 9,003 ms wall) | Share | Scaling y1001→y1497 (Seed 7, 2.38× groups) |
| --- | ---: | ---: | ---: | ---: | ---: |
| `parting` (scouts return 30d search + contacts) | 3,499 ms (3,326 ms search) | 19.5% | 1,697 ms (1,600 ms search) | 18.9% | 2.88× |
| `dispatch` (scouts out 26d search + scoring) | 3,013 ms (2,782 ms search) | 16.8% | 1,488 ms (1,370 ms search) | 16.5% | 3.28× |
| `walk` (`survival_moves`: 12d parallel search + camp choice) | 2,093 ms wall (3,241 ms search CPU) | 11.6% | 685 ms wall (918 ms search CPU) | 7.6% | 3.18× |
| `trade` (transfers 1,037 ms; trade 353; annual 329; supply/net 260) | 1,979 ms (90,641 links/season) | 11.0% | 865 ms (46,234 links/season) | 9.6% | 2.26× (transfers 3.28×) |
| `choices` (`places_in_mind` 9d search + `weigh_places`) | 1,472 ms (928 ms search) | 8.2% | 819 ms (469 ms search) | 9.1% | 2.78× |
| `relations` + `peoples` | 1,238 ms (909 + 330 ms) | 6.9% | 498 ms (416 + 81 ms) | 5.5% | **5.40×** (`relations` 6.24×) |
| `voices` (`seasonal_voices` → `food_exposure` / `normal_food`) | 1,229 ms | 6.8% | 805 ms | 8.9% | 2.08× |
| `ground` + `ecology` + `land` | 793 ms | 4.4% | 502 ms | 5.6% | 1.97× |
| `subsistence` | 645 ms | 3.6% | 438 ms | 4.9% | 1.94× |
| `knowledge` | 554 ms | 3.1% | 318 ms | 3.5% | 2.56× |
| `weather` + `outlooks` + `hazards` | 380 ms | 2.1% | 286 ms | 3.2% | 1.49× |
| `kin` (already indexed by `B`) | 198 ms | 1.1% | 162 ms | 1.8% | — (down from 704 / 842 ms in `A`) |
| `reserve`, `towns`, `credit`, `other` | 883 ms (`credit` 134 ms) | 4.9% | 440 ms | 4.9% | — (`credit` 18.9×) |

## 5. Recommendation

1. **Discard route caching (`C` and `D`).** Both fail to reach 1.4× across dense worlds, widen harvest stalls, and fail to scale as road edits accumulate.
2. **Keep PR #175 draft (containing only clean spatial indexes `B`).** `B` is 52 lines in `dawn.cpp`, adds 0 MiB RSS, cuts worst-season stalls, and gives a verified 1.09–1.11× speedup at 10,000–17,000 communities with byte-identical histories. Preserve PR #174 independently and file a small follow-up fix for the `Society::load_body` `n > 65536` trade-link loader limit so year-1200+ Level 8 worlds reload safely on `main`.
3. **Shift effort to higher-leverage exact-history and architectural work:**
   - **Immediate exact-history wins (~1.5–1.9× combined, zero cache memory):**
     - **Skip discarded `survival_moves` searches** (~10% wall / ~15% CPU on seed 7 y1497): 82–90% of mobile groups (80–91% of searched cells) immediately hit the stay-home predicate after the parallel 12-day Dijkstra. Screen stay-home candidates before running searches (re-running only if an earlier relocation dirties local `dawn.camps`, which happens in 0.3% of checks).
     - **Guard `seasonal_voices` `food_exposure` loop by `weather_traces`** (~7–9% wall on both seeds): `chronicles.cpp:759` evaluates `normal_food(world, g)` for every group every season even when `s.weather_traces` is empty and no exposure voice can fire.
     - **Parallelize independent Dawn searches + goal-directed `scouts_home` pathing** (~20–25% wall): `send_scouts` and `scouts_home` read a fixed seasonal travel graph; parallelizing independent searches across workers and terminating `scouts_home` once `p.to` and its 6 neighbors settle (or using admissible A*) avoids 64 MiB caches and invalidation churn altogether.
   - **Next structural sprints for planetary scale (toward >3×–10×):**
     - **Compact economic state & sparse trade network:** `trade` reaches 11% wall with 90,641 links/season (transfers growing 3.28× from y1001→y1497), `relations` grows **6.24×**, and `credit` grows **18.9×**. Separating hot/cold economic state, bounding/pruning inactive links, and indexing relations/credit avoids superlinear growth beyond 17,000 communities.
     - **Event-driven / multirate society updates:** Stable communities should not re-run full seasonal discovery, relation scans, and subsistence evaluations when neither local ecology nor neighbor state changed.

## 6. Raw evidence

Archived on Geminus under `D:\Societas Research Archive\2027-01-01-dawn-spatial-isolation-9807a0dc` with SHA-256 manifest, scripts (`make.py`, `extra.py`, `selective.py`, `trip.h`, `measure.h`, `main.cpp`, `grow.py`, `grow_cont.py`, `grow7_cont.py`, `panel_abcd.py`, `analyze_abcd.py`), growth logs, all 72 `clean4`/`prof4` JSONL records and run logs, and the accounting-corrected Level 8 checkpoints (`s7` and `s9`, years 1100–1497).
