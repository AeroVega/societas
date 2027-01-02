# Society architecture and planetary scale

*Investigation, January 1, 2027. Laconia, Windows x86-64, Level 8. Two familiar seeds. No adoption decision.*

**Keep a real community wherever people live. Make the work follow their interactions.** People already live in aggregates. The expensive unit is the community searching, exchanging and updating its neighbours. Reducing the number of communities would also remove the small camps, new contacts and separate histories the explorer needs. Start with exact local queries and shared seasonal accounts. Test a different way of finding new homes separately.

A useful test for the explorer is to pick a settlement established across water centuries ago. The world should be able to say who went, what made the crossing possible, what they expected to eat, what actually sustained them, and which practices survived separation. It must give the same answers if nobody ever visited either shore.

## What grew

[Phase 7](dawn-of-peoples.md) found a median 15.5 regions lived in by grain majority under refined rules versus one in the game, across 12 confirmation worlds. Those seeds are spent. Its long panel used the older `all` rules. The [matched PR 171 audit](https://github.com/AeroVega/societas/pull/171) subsequently ran **refined** to 1500. Use its reference arm. Changing moisture iteration altered generated rain on all three checked seeds, moved seed 7's first farming from 113 to 70, and left matched seed 9 Chronicles CPU about 1.5% higher. A smaller shallow group also failed to reduce whole-process peaks. No part of that branch is required here.

On the audit's control runs, seeds 7 and 9 reached grain majority in year 4 and had 181,286 / 246,200 people in 102 / 127 communities and 15 / 16 regions by year 500. In refined, the first plots appeared in 61 / 68, farming as a way of life in 113 / 119 and half of production was grain in 223 / 281. Five / eleven regions had been inhabited by then. A wider early distribution can accompany **less** population, as on seed 7.

| Seed | Year | People | Communities | Inhabited now / ever | Settled footholds | Regions in reach | CPU s/year | Peak MiB |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 500 | 128,587 | 162 | 41 / 41 | 3 | 1,065 | 0.043 | 883 |
| 7 | 750 | 1,482,508 | 2,115 | 143 / 143 | 10 | 1,068 | 0.419 | 1,022 |
| 7 | 1000 | 8,933,276 | 6,959 | 266 / 267 | 15 | 1,072 | 1.799 | 1,591 |
| 7 | 1250 | 21,799,840 | 11,266 | 419 / 424 | 19 | 1,510 | 3.553 | 2,435 |
| 7 | 1500 | 38,600,224 | 16,715 | 564 / 569 | 21 | 1,510 | 6.396 | 3,792 |
| 9 | 500 | 284,791 | 434 | 60 / 60 | 3 | 1,048 | 0.066 | 885 |
| 9 | 750 | 3,153,134 | 2,890 | 155 / 155 | 3 | 1,048 | 0.632 | 1,101 |
| 9 | 1000 | 9,908,738 | 6,975 | 229 / 231 | 3 | 1,048 | 1.898 | 1,659 |
| 9 | 1250 | 17,623,342 | 9,222 | 279 / 281 | 3 | 1,048 | 2.635 | 2,423 |
| 9 | 1500 | 23,523,736 | 11,673 | 372 / 377 | 3 | 1,048 | 3.238 | 3,363 |

These are **audited** trailing 50-year CPU slopes and cumulative peak working sets at the sample, including generation. Final output lifted peaks to 4,058 / 3,688 MiB and total CPU to 2,400.64 / 1,805.97 s. From 1000 to 1500 seed 7 gained 2.40× as many communities and its slope rose 3.56×. Seed 9's factors were 1.67× and 1.71×. Two histories cannot establish a scaling law. [Every 50 years](society-scale/history.csv) includes both timing series, production in rations, practice counts, hunger and the shared state hash.

- **Reach.** The [survey](../../sim/research/instruments.cpp) counts habitable regions and connects landmasses through chains of water gaps up to 100 km. A settled foothold needs a village. The presence measure also allows a visiting camp. Neither promises that the route is known, navigable or affordable. Seed 7 began with just 5 reachable regions of 1,958, gained access to a continent and eventually occupied 37% of its open regions. Seed 9 began with 1,048 of 2,116 theoretically open, only 13 on the home landmass, and finished with 35% of the open set inhabited. World coverage was 29% and 18%. Record both denominators when a crossing suddenly expands the frontier.
- **Livelihood.** At 200, fish / wild food / grain / herds supplied 39 / 22 / 39 / 0% and 56 / 29 / 16 / 0% respectively, rounded independently. At 1500 those shares were 1.5 / 1.3 / 97.2 / 0% and 1.8 / 0.8 / 92.8 / 4.6%. On seed 9, 4,130 communities classified as fishing held only 327,834 people. Count production, residents and communities separately.
- **Survival.** No 50-year sample lost population and both exceeded twice the founding population by 500. Worst annual falls were 0.57% / 1.66%. Yet cumulative exceptional losses reached 24.10M / 18.34M including 2.48M / 6.15M hunger deaths. The Dawn balance adds missing scouts and the last inhabitants of ended places to recorded deaths. Ordinary deaths are netted into births. It closes within one person at all 62 samples. Two / 32 communities ended and 1,387 / 2,854 rejoined others. Hunger at 1500 affected 0.26% / 6.35% of residents. Seed 9's deterioration matters even though neither world collapsed.
- **Differentiation.** At 1000 the worlds had 23 / 42 peoples and 38 practices in use. By 1500 both had 41 practices, and the mean fraction of practices unique to one side of a pair of settled peoples was 0.686 / 0.666. Both hit the 48-people ceiling, first observed at 1400 / 1050. Seed 7 also filled its 32,768 annals by 1400. Equality of final counts is censored evidence. Neither cap is a design target.

## Why viable land stays empty

The [Dawn decision](../../sim/core/src/sim/dawn.cpp) already allows successful groups to part. The minimum on each side is 22, but the usual 40% split requires **55**, even before stores and cooldowns. A prosperous large group normally tries at most 160 people, while a group below 1.1 expected food can send at least 30% of its population. That one size is tested everywhere. An ordinary look needs stores, a free site, space for fields if applicable, projected food of 1.15 per head after the report's quality factor and then a score of 0.55 after travel, doubt and attachment. Travel also costs food. The model's “content” total includes deferred searches.

Here are actual looks from years 1000–1500 of the audit. Each row counts decisions, including repeated attempts. The first three outcomes partition looks. Later columns are subsets.

| Seed | No site evaluated | All failed food | Some viable | Went | Went at zero reported pressure | Best over 9 days / went | Viable water option / went by that option |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 1,246,904 | 52,441 | 497,531 | 11,556 | 2,457 | 95,565 / 2,600 | 935 / 0 |
| 9 | 838,007 | 241,297 | 310,341 | 7,844 | 1,545 | 56,593 / 1,629 | 0 / 0 |

“No site” conflates no leads, occupied land, travel provisions and field spacing. Count these separately next. Pressure is rounded to three decimals. Travel days are rounded to tenths, and the audit gives the best site, not every distant candidate. The sea flag describes the reported route. Actual landmass changes include other mechanisms. By 500, 73 of 150 / 277 of 386 departures had zero reported pressure. Preserve that path.

Scouts search out to 26 days, but retain up to four separated reports ranked by **forage × report × confidence**, even for people with gardens or animals. Known places decay. An ordinary neighbourhood search is within nine days and about two rings. Raft discovery searches water cells corresponding to 30 or 90 km depending on livelihood and knowledge. Scouts check at most three coasts along their journey. On seed 9 all 215 looks considering a sea site through 1000 had a viable one and none chose it. Later there were no such looks. The first observed strait crossing was in 241. On seed 7 there was no such look to 500, yet an ocean crossing was recorded in 412. In refined worlds the harvest still calls [voyagers](../../sim/core/src/sim/peoples.cpp), with crowding, port, sailing and stay-and-grow checks, and bypasses the normal land pioneer pass. A survey gap, a known destination, a winning bid, a landing and a lasting settlement are five different outcomes.

### Would a smaller daughter work?

In a read-only second calculation, take actual non-hungry looks with **exactly zero** pressure and a proposed party larger than 22. Where no site cleared the food test, try the existing minimum of 22 at those same known places. Use the engine's `weigh_places` again, including travel, settlement spacing, confidence, local species, competition, depletion, labour, seasons and the group's knowledge. Require the remaining parent also to clear 1.15 at home. Keep the original motives and score threshold. Never send the alternative party.

| Seed | Six years from | Eligible looks | Failed to find food or site | Both sides viable at 22 | Also willing | Of these over 9 days / by sea |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 7 | 500 / 750 / 1000 | 224 / 3,985 / 7,018 | 29 / 610 / 2,884 | 0 / 21 / 15 | 0 / 0 / 0 | 0 / 0 throughout |
| 9 | 500 / 750 / 1000 | 823 / 4,834 / 6,329 | 194 / 1,363 / 3,103 | 7 / 26 / 219 | 0 / 0 / 65 | 2 / 0 in last window |

This is evidence for testing a range of parties, especially on 9. **65 decisions are not 65 surviving daughters.** A repeated look may involve the same parent or destination. The trial does not model simultaneous claims, the change in camp pressure, inherited versus newly built shelter or actual lean seasons after arrival. The forecast for full farmers caps food at 1.6 and assumes sufficient labour. Reports can overstate yields. A smaller party alone does little for the empty candidate set or the water barrier.

## Where the time and space go

We grew the same refined histories again on post-172 main to 1000 with research switches off apart from the model itself. All 42 hashes at 50-year intervals including year zero, populations and group counts agree with the archived reference. Fresh **core step** CPU to 500 / 750 / 1000 was 20.4 / 83.0 / 450.5 s on 7 and 21.5 / 122.1 / 555.8 s on 9. The last 50 years cost 2.32 / 2.15 CPU s per year. Process peaks at 1000 were 1,180 / 1,200 MiB, including creation and earlier saves. CPU excludes creation, hashing and checkpoint I/O. Different runs had different background load. Subtracting one campaign's timings from another would give a meaningless audit cost.

The following profiles start from saved worlds of those ages. Mean elapsed ms/year over two six-year baseline replays per seed. Columns show **7 / 9**. These are disjoint wall-clock intervals on the driver, including waits for workers. The process CPU clock includes both threads. [All arms and intervals](society-scale/profiles.csv) give six-year totals.

| Work | 500 | 750 | 1000 |
| --- | ---: | ---: | ---: |
| Starting communities | 162 / 434 | 2,115 / 2,890 | 6,959 / 6,975 |
| All elapsed | 74 / 116 | 587 / 863 | 2,093 / 2,396 |
| Migration, scouts, aid, moves | 16 / 33 | 272 / 476 | 1,147 / 1,380 |
| Annual and seasonal trade | 7 / 12 | 121 / 117 | 264 / 271 |
| Problems through voices and population marks | 1 / 4 | 31 / 40 | 194 / 200 |
| Ground, seasonal production, consumption, demography, outlooks | 3 / 10 | 50 / 77 | 176 / 181 |
| Learning and keepers | 1 / 3 | 19 / 27 | 72 / 87 |
| Peoples and contact excluding trade | 2 / 4 | 12 / 25 | 60 / 68 |
| Weather and local outcrops | 17 / 20 | 22 / 26 | 32 / 31 |
| Group reserve | 0.4 / 0.8 | 5 / 10 | 25 / 25 |
| Seasonal memory including wildlife season, charts and ledger | 1 / 2 | 3 / 4 | 6 / 7 |
| Scalar allocations on driver, thousands/year | 12 / 39 | 451 / 524 | 1,124 / 1,000 |
| Requested MiB/year | 57 / 81 | 206 / 276 | 579 / 569 |

Selected rows omit ecology, hazards, towns and other work. History writes inside trade, migration and knowledge stay charged to their callers. The problems interval includes event settlement and stories, so it is an upper bound on problem handling. Allocation traffic is neither retained size nor all allocations. The MinGW wrapper counts scalar throwing `new` on the driver only. A second build with sampling inside these intervals would be needed before attributing the whole cost to one function.

- **Movement.** At 1000, choosing destinations and dispatching scouts alone costs 485 / 595 ms per year. Returning parties, drawdown and hunger bookkeeping cost 420 / 513 ms. The balance includes kin, relocation, voyages and survival moves. [Dawn](../../sim/core/src/sim/dawn.cpp) repeatedly searches paths, scans groups for kin and route encounters, and reconstructs lived regions when successive decision makers change people. [Gardens](../../sim/core/src/sim/dawn.cpp) can scan all groups for a nearby teacher. A wave of scouts or hungry groups can therefore cause quadratic work.
- **Exchange.** [Peoples](../../sim/core/src/sim/peoples.cpp) already uses a multi-source search. At 1500 only 91 / 126 current inter-people contacts coexist with 91,812 / 46,214 group links and 25,724 / 16,427 open routes. [Trade](../../sim/core/src/sim/economy.cpp) updates river edges, supplier searches and movement along paths. Even a sparse graph can be expensive. At 1000 annual plus seasonal trade accounts for 731k / 562k driver allocations per year, 150 / 129 MiB.
- **Storage.** A [Group](../../sim/core/include/societas/sim/people.h) is 8,160 bytes shallow. Of that, 4,992 are economy, including two 1,176-byte goods ledgers and 2,216 bytes of town flow. Culture is 1,608 and Dawn life 272. At 16,715 live groups that is 130 MiB shallow, 80 MiB of it economy. The season reserves roughly twice the count for safe append. Capacity is address space, not necessarily resident memory. At 100,000 groups the same live layout alone would take 778 MiB, before paths, strings, history, terrain or scratch. This is arithmetic, not a run.
- **Historical fidelity.** The recent record is bounded at 240, score samples at 400, and both Dawn logs reach 40,000 before 1000. By 1500, 2.54M / 2.49M events were counted without individual rows, including many scout trips deliberately omitted early. The low cost of recent history says little about the cost of a complete causal record.
- **Audit.** In matching six-year replays at 1000, enabling trace, mobility and food receipts grew peaks to 909 / 927 MiB from baseline means of 899 / 911. CPU was 2.466 / 2.714 s/year against 2.362 / 2.635. One trace each gives no precise overhead estimate. This excludes external observation, hashing and CSV generation. The long runner reports only 7.6 / 6.9 seconds of direct measurement time, which excludes tracing inside steps and final export. It keeps every 60-byte community-season even though [the CSV](../../sim/research/audit.cpp) stops at 300. Trapezoidal interpolation of 50-year community counts × four seasons suggests **1,631 / 1,455 MiB** of season payload by 1500, plus **371 / 322 MiB** for the actual 2,262,802 / 1,964,082 looks at 172 bytes apiece. This estimates payload, excluding vector slack and export buffers. It cannot recover production RSS at 1500.

### Comparable work

Six years per process, same executable and input, baseline → indexed → indexed → baseline. Each returning scout ordinarily scans all groups against a sorted path. The prototype builds the existing `GroupsByCell` lazily for the return phase, looks up every route cell and visits the deduplicated hits in original group order. Neither side skips search, knowledge transfer or any other community. Both reach 7,046 groups and 9,179,335 people on 7, and 7,063 and 10,091,176 on 9, from year 1000.

| Start | Seed | Baseline CPU s/year | Indexed CPU s/year | Return interval ms/year, mean before → after |
| --- | ---: | ---: | ---: | ---: |
| 750 | 7 | 0.669, 0.677 | 0.630, 0.685 | 88 → 82 |
| 750 | 9 | 0.956, 0.966 | 0.964, 0.974 | 163 → 152 |
| 1000 | 7 | 2.404, 2.320 | 2.279, 2.310 | 420 → 348 |
| 1000 | 9 | 2.664, 2.607 | 2.490, 2.508 | 513 → 441 |

Observed mean CPU savings at 1000 were 2.9% / 5.2%. At 750 the total effect was inconsistent. This is a local result, far short of solving planetary cost. An independent capacity experiment gave 25% extra room only when the append floor grew past capacity. At 1000 that cut 15 group reallocations to one in each replay, reducing reserve traffic from about 273 to 23 MiB/year. Peaks fell to 853 / 873 MiB, CPU was 2.427 / 2.672 s/year. No whole-run CPU win established. A longer growth run could retain more slack.

All seven stepped runs at each of six checkpoints had identical end hashes and byte-identical saves within the checkpoint. **Reopening is a separate issue.** Without stepping, seed 9 at 750 and 1000 changed 21 and 154 bytes. The 3 and 22 changed doubles agree with the imported-stock clamp on load. The other four round trips were exact. The replays compare the same reopened histories, not uninterrupted continuations. Investigate that invariant before migrating stock storage.

## Proposed architecture

Keep an authoritative seasonal simulation everywhere. Partition its data by what changes together. A region can answer a query about thousands of residents without deciding on their behalf who starves or leaves. The [old view-based aggregates](../../sim/core/src/sim/aggregates.cpp) freeze routes and merge groups. They are unsuitable even as a fallback.

Let **N** be live communities, **C** cells touched, **E** active links, **P** traversed paths measured in edges, **K** active goods or practices per community, **D** due decisions and **H** retained historical facts. These are proposed costs. A dense market, a regional shock or an ocean expedition can still touch much of the world.

| Alternative and owner | Keep explicit | Economise and test | Main loss or risk |
| --- | --- | --- | --- |
| Population cohorts within a community, owned by its stable ID | Home, parent, people, mobile camps, headcount, stores, seasonal labour, vulnerability, obligations and rare consequential individuals | Dense seasonal columns plus optional blocks for mines, fleets, institutions and projects. Aggregate residents with identical relevant exposures. O(N + active cohorts). Derive region totals from member deltas. | Merging neighbours erases lineage, minority skills and competition. Split a cohort when its exposure, obligations or destination diverge. Never split because someone zooms in. |
| Land and resource accounts, owned by cells and communities respectively | Regrowth, depletion, changing water and yields, shared claims, stocks by origin, crop in ground, hunger, imports, debt and losses | Read prior camps, compute claims, settle shared use once, then publish withdrawals. O(C + claims + NK). Dense common foods, sorted lists or masks for rare goods. Derive presentation totals from committed flows. | A field read by learning, specialisation or next season's demand remains authoritative. Replaying an average harvest misses lean seasons. |
| Geographic access, owned by the world | Travel cost, hazards, river crossings, landfalls, scout rumours with source, confidence and age | Rebuild a sorted cell-to-ID index at safe phase boundaries. O(N log N + P log N + hits plus ordering). Maintain counts by people and region, updating at foundation, removal, relocation and identity change. | Geometric distance alone crosses mountains. Use it only for a proven conservative filter. Preserve ordered ties and repeated visits. Long links need their own index. |
| Sparse social and exchange networks, owned by endpoint IDs | Kin across distance, contact and hostility, direction, trust, recent shipments, agreements, carrier, route and capacity | Keep O(N + E + stored path length) adjacency with deterministic edge order. Reuse topology and buffers. Evaluate changing river service and actual shortages each season. Batch supplier searches by good and travel constraints. | Nearest-only or fixed-degree limits erase brokerage, war and sea routes. Rebuilding a connected market can still cost a full graph search per good. |
| Several update rates, owned by the clock | Every seasonal food and mortality settlement, interrupted journeys, exact hazard times, annual teaching, refusal, drift and loss | Schedule expensive searches at existing due times. Wake on new reports, depleted stores, lost access, changed competition or a contact transition. Stable queue keyed by season, phase, ID and sequence. O(D log N + searches) beyond the seasonal pass. | Skipping a quiet interval is exact only with a proof that no input or threshold changes. Storms may wake everyone. Keep a full reference path. |
| Technology and culture, owned by community and people | Known versus practised, mastery, local material access, source teacher, rejection, lapse, distinct institutions and isolation | Share immutable practice definitions. Index active learning and exposure by actual encounters, with exact elapsed decay for dormant entries when possible. O(NK + transmissions). | A regional unlock or treating contact as adoption destroys differences. Preserve prerequisites, negative outcomes and isolated re-invention. |
| History, owned by an append-only journal | Stable entities, place, time, before/after quantities, observed motives, causal parents, uncertainty, extinction and successor IDs | Store typed facts once. Index entities and geography by event ID. Chunk by era, checkpoint summaries, keep recent details hot. O(H) durable, bounded resident pages plus indexes. | Compression loses exact daily variation. Retain full exceptional transactions, turning points, firsts and links referenced by later events. Mark gaps explicitly. |

A cache of adjacency, immutable terrain costs or practice definitions can be rebuilt. A scout's false report, an outstanding promise of repayment, a field's exhausted soil or a practice somebody rejected cannot. Key dynamic route caches by movement mode, endpoints and revisions of affected roads, barriers, water, hazards and permissions. Invalidate also on **new cheaper paths outside the old path**. Initially drop a whole affected component. Narrow invalidation only after comparison to fresh searches. Cache no final food or migration score across changed claims, weather, stocks or skills.

Even perfectly linear growth from the 7,000-community **baseline** would cost roughly 34–38 CPU seconds per simulated year at 100,000 communities if work per community stayed constant. This illustrative extrapolation ignores fixed costs and changes in connectivity. Removing quadratic scans alone is unlikely to be enough. Measure work avoided per decision and per route alongside bytes saved per resident community.

### Seasonal contract

1. Freeze the phase inputs. Advance dated hazards and settle resource claims with the same ordering as [the seasonal step](../../sim/core/src/sim/society.cpp). Use worker-local scratch to calculate proposals. Commit in the reference order, including sequential choices where later groups see earlier arrivals. Preserve random keys and floating-point reduction order.
2. A transfer debits one owner once. Stock change equals production plus arrivals minus consumption, spoilage, shipments and explicit losses. Imported stock must fit stock by good. A split transfers people, goods, practices, stories and obligations, charges the fare and leaves a viable parent. Exhaustion, scouts lost, flight, merger and death are distinct. Every group has one live ID and membership, every retired ID a dated outcome. No dangling route, cargo or causal reference.
3. Append facts atomically with the transition. For a departure record the report, alternatives actually weighed, relevant forecasts and cost terms. Link arrival, failure, aid and later descendants to it. Coalesce routine repeated flows into dated totals with extremes and exceptions. Keep current mechanics' required lookback independently of the recent display list. Never infer a missing cause from proximity.
4. Save authoritative state, pending dated decisions, sequence positions and journal references at a consistent boundary. Rebuild indexes on load. Use versioned, checksummed chunks and publish a new manifest only after all chunks are durable. Retry by stable event ID. Keep the previous save readable until migration passes. No view, selection, speed, wall time or research switch enters any decision.

### Opportunity experiment after exact work

Give a well-provisioned community a reason to explore through knowledge, autonomy and risk diversification even while home is productive. Compare staying with feasible splits at observed sites. Include locally meaningful breakpoints such as labour to tend fields, catch within a day's walk and the food a travelling party can carry. Test both households through the first lean season, realistic founding work, subsequent ordinary and bad years, loss of home access and nearby competitors. Use the same gathering, fishing, grain, herding and storage calculations for deciding and eating. Check the forecast against realised food at one, five and twenty years. Avoid prescribing an ideal population, share of farmers or rate of crossing.

Keep different leads from scouts, kin and traders when they offer different resources, routes or correlated risks. Rank with the group's feasible livelihoods instead of raw forage. Pay for reconnaissance and allow inaccurate reports. Try journeys in legs with known return costs and seasonal landing windows. Distinguish a physically narrow channel from a culturally known route with usable craft. Track same-landmass shortcuts, islands, straits, ports and open ocean separately. Retain hazardous failure, stranded groups and voluntary return. No omniscient survey, forced expansion, free boats or requirement that home be desperate.

## Migration order and stopping rules

These are proposed evaluation gates, not adopted performance requirements.

1. **Establish the reference.** Resolve the imported-stock discrepancy independently. Stream research rows as they occur with checksums and a completion marker. Compare old and streamed counts and sample hashes. Capture full late saves on both seeds with tracing off. Reject any unexplained mismatch, partial archive or timing contaminated by a different workload.
2. **Remove repeated searches without changing choices.** Start with the cell index, local kin and teachers, region membership and reusable search scratch. Compare candidate IDs, paths, travel cost and winners with exhaustive queries, including multiple occupants, same-season moves and newly opened routes. Then isolate problem matching and trade buffer reuse. Require equal hashes at each sample, equal end saves, replay after reload and invariance to thread count and camera. An optimisation must improve the targeted interval outside repeat variation on both dense saves without losing overall time or memory materially. Stop after three change-and-measure rounds at most.
3. **Change storage behind existing readers.** Measure occupancy and field consumers before moving a ledger. Shadow the new accounts from the same transactions, compare per-good balances and practice histories each season, then switch one owner at a time. Keep old readers and rollback fixtures. Stop if memory only moves to heap blocks, allocations rise enough to erase savings, or any historical explanation changes.
4. **Test due work and durable history.** Compare a reference full scan and scheduled proposals side by side through shocks, raids and failed harvests. Require identical wakeups and outcomes. Trace a founding, rejected technology, interrupted route, famine and later reunion through save/load and journal compaction. If assumptions prove approximate, split that change into a separate model experiment.
5. **Only then change opportunity.** Test party size, information retention and crossings separately before combinations. Pair unchanged and candidate histories on familiar seeds 1, 3, 7, 9, 13 and 22. Before wider confirmation, declare outcomes, compute limits and fresh seeds. Compare inhabited and 20-year-held regions both globally and within each frontier, daughter survival, distribution by ecology, pre-grain spread, founder losses, hunger, mortality, diversity, adoption and loss. Reject apparent speed from curtailed migration, hunger or disappearing communities. Stop for broken accounts, Phase 7 collapse, unexplained extra deaths or systematic loss of viable local ways. Investigate each divergent world before averaging.
6. **Qualify the scale.** Compare matched release builds on the same 7k and 11–17k checkpoints, then natural histories through 1500. Include the cost of maintaining caches, rebuilds after shocks, loaded and uninterrupted worlds, peak RSS, save growth and worst seasonal stalls. Report CPU/year and CPU per community-year alongside edges, path lengths and decision counts. A useful initial engineering test is whether doubling communities at similar connectivity and activity keeps cost near twice as high. Require a separately agreed time and memory budget before claiming playability. Neither this investigation nor a synthetic extrapolation establishes that budget or approves adoption.

## Evidence and reproduction

- Fresh base `acaa28f2ebbb17d292e114d12e097250a4ea95a4`, Laconia, MinGW GCC 16.1.0, template_release -O3, two simulation threads per process, Earth-like presets, Level 8, experimental refined Dawn, fastest simulation setting, no attention stops. Two local lanes, one per seed. The growth executable uses unmodified core objects. Replays instrument only generated copies under `build/scale_src` via [checked anchors](../../tools/research/scale/stage.py). Use no prototype in an extension or a campaign.
- The archived reference was `a6f1d889` with the same compiler, settings and named seeds, all metrics and full audit for refined. The historical comparison with controls concerns distribution only. Fresh and archived CPU are separate series. New growth ended at 1000 because the existing paired runs cover 1500 and expose all intermediate hashes. No fresh 1500 production peak or full-horizon prototype speedup was measured. The 500 and 750 replays overlapped growth, and compilation and analysis overlapped parts of growth. The 1000 pair followed growth. Compare within each paired window. No confidence interval from two repeats.
- On Geminus under `D:\Societas Research Archive`, see `Societas-research-queue-2026-12-31-pr171-tradeoff\runs` (reference results, audits and metadata), the two [Dawn archives](dawn-of-peoples.md#evidence) and `2027-01-01-society-scale-acaa28f2` (fresh checkpoint inputs, raw growth, eight-year pilot profiles, replays, saves, digests, binaries, source and summaries). The pilot established where to instrument. Its clocks are excluded from the six-year comparison. An initial staging check rejected an ambiguous anchor and the first nested build missed the include root. Both were corrected before measurement.

The adjacent SHA-256 manifest covers 139 files. The measured binaries and sources are preserved. After timing, the tools gained exclusive output creation, reopen warnings and stricter result validation. A Python verification launched with a relative executable path failed before starting the process. With the absolute path, both baseline and indexed six-year outputs from seed 7 at 500 matched the earlier bytes. The driver resolves its executable path.

From a fresh worktree on Laconia, from the repository root, use a **new** output directory. Keep the two growth processes together and let both finish before starting the dense replay. The Python driver refuses existing replay directories. The archived result join is specific to these hashes and seeds.

```powershell
tools/setup-worktree.ps1
scons society_scale platform=windows use_mingw=yes target=template_release -j4
$dir = "build/check-scale"
New-Item -ItemType Directory -Path $dir -ErrorAction Stop
$jobs = foreach ($seed in 7,9) {
    Start-Process build/society_scale.exe -WindowStyle Hidden -PassThru `
        -ArgumentList "$seed $dir/s$seed" -RedirectStandardOutput "$dir/s$seed.csv"
}
foreach ($job in $jobs) {
    $job.WaitForExit()
    if ($job.ExitCode) { throw "growth failed" }
}
py -3.12 tools/research/scale/replay.py $dir 500 750 1000
$prior = "D:\Societas Research Archive\Societas-research-queue-2026-12-31-pr171-tradeoff\runs"
py -3.12 tools/research/scale/evidence.py $prior $dir
```
