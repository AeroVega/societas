# Sprint 11: The Trade Overhaul

## Kickoff

Implement the trade overhaul described below, and make a best effort on the playtest feedback in [2026-12-06-playtest-feedback-sprint-10.md](../reviews/2026-12-06-playtest-feedback-sprint-10.md). Sprint 11 is about trade and the economy, not discovering new lands. The player shapes conditions; peoples produce, trade and develop seafaring on their own.

Treat the sections below as the sprint scope. The "Candidate checkpoints" are the intended shape, and the "Scope we agreed on" section is binding; resolve the remaining details within that scope. Do not stop at a proposal: implement, verify, and leave a reviewable plan, report and PR. Do not merge.

**Start from the merged baseline.** Create `t3/sprint-11-trade-overhaul` from `main` (currently `d9f5621`, Sprint 10 merged; Sprint 9 is also merged in `9d5ad9d`). Never implement on `main` or on the design branches. Write the phased plan to `docs/sprints/11-the-trade-overhaul-plan.md` and the handoff to `docs/sprints/11-the-trade-overhaul/REPORT.md`. Follow the repository's sprint workflow.

**Verify the baseline before building on it.** This draft was written before the preceding sprints landed. Record the commit, the build status and the native test results, then check each assumption and record the result:

- Land trade already exists (`sim/core/include/societas/sim/peoples.h`: trade along routes, `kMarketKm`, `kTradeShare`). Check what it moves and whether it sets production, stockpiles or transport costs. Seafaring does not appear anywhere in the baseline; treat it as new work.
- Sprint 9's trade and route visuals (peoples' lands and traffic on the map) and Sprint 10's salt reveal (`sim/core/include/societas/sim/land_tools.h`) should behave as their reports say. Where one does not, record the gap and the smallest fix in scope.
- The biome-to-good mapping and the six starting goods are proposals. Confirm them against `sim/core/include/societas/climate/climate.h` before relying on them.
- Read the Sprint 9 and 10 reports and the testing, save/reopen and performance policies in `docs/technical-design.md`, and use the same seeds and benchmarks the earlier sprints used.

Keep simulation rules in the native core, presentation in the view, and use snapshots and bindings consistent with the existing architecture. Keep discovery separate from the economic payoff: this sprint does not add exploration voyages, colonization or a tech tree.

**Feedback items: best effort, in this order.** The playtest of Sprint 10 raised items that are not part of the trade scope. Work the items in order, after the trade checkpoints are on track, and stop when the sprint's time budget is spent. Record each item as done, partly done or deferred, with the reason, in the report. Keep each feedback change in its own commit so it can be reviewed or reverted apart from the trade work.

1. **Floating villages and rivers.** Villages and rivers are sometimes drawn high above the ground. Reproduce it from a seed or save, find the cause in the terrain-to-view contract, and fix it.
2. **Timeline bar width.** Fix the bar's width so the buttons do not move when the date text changes length.
3. **Salt eligibility hint.** Show which hexes can receive salt before the player lays it bare. Reuse the eligibility rule from Sprint 10; the hint must not claim eligibility the rule does not grant.
4. **Camera controls.** Left-click shaping also rotates the camera. Separate shaping from camera movement, and choose azimuth and elevation controls that do not share input with shaping. Keep the controls a player already knows where they do not conflict.
5. **Time speeds.** The top speed is 1 season per second, which is too fast. Add 1 second per second as a slow speed and a few speeds between it and 1 season per second. Keep the existing controls working. Check that human-scale animations read correctly at the slow speeds.
6. **Region names and a compass.** Stop describing regions as "X km from the homeland" (the bearing text in `sim/core/src/sim/people.cpp` is the likely source). Give regions names, and show north, south, east and west on screen. Names must be deterministic from the seed and must survive save/reopen.
7. **Minimap at continent scale.** The corner minimap shows the whole planet. Make it show the continent around the player's current area, and let a click on it move the view. Decide what it shows at that scale (land only, or peoples and borders too) and record the decision.
8. **Settlement variety.** Not every hex in a people's border should have a village. Settlement level should depend on resources, trade, population, the land's capacity to support people, and how attached a people is to that piece of land. This fits the trade checkpoints, since trade and the stockpiles of checkpoint 1 are natural inputs. Attempt it only after items 1 to 7 are settled.

Notifications were also raised as too frequent. Do not change notification rules in this sprint unless the time-speed work shows a clear fix; note the observation in the report.

Use the repository's sprint convention for the plan, phase log, technical and design records, report, captures and PR. The final report must state the baseline and final commits, the checks actually run and their results, before/after performance, each feedback item's status, known limits, unresolved owner decisions and playtest status. Do not describe scripted evidence as a playtest.

## Original draft

## Biomes and goods: wording from the design conversation

I’d give every biome a **comparative advantage**, not an exclusive resource. A forest should make timber easier to produce, not make it impossible to find timber anywhere else. And a salt deposit should still depend on the local terrain, not appear in every desert.

I checked the [game’s biome list](https://github.com/AeroVega/societas/blob/7b6d1c69f2bdb10789cd63fdccfa3edf95f6d43d/sim/core/include/societas/climate/climate.h). Here’s how I’d map it:

- **Grassland:** grain. **Savanna:** livestock. **Shrubland:** hardy grazing and hides.
- **Boreal forest, temperate forest, and temperate rainforest:** timber, with differences in how much is available and how hard it is to move. **Seasonal forest:** fruit. **Tropical rainforest:** fiber for rope and sails.
- **Cold desert:** stone. **Temperate desert:** clay where water deposits it. **Hot desert:** salt where the game finds suitable basins.
- **Ocean:** fish. **Tundra:** hides. **Sea ice:** seasonal access to fishing at the ice edge. **Ice sheet:** I’d treat it as a barrier first, not force a trade good onto it just to fill a row.

For Sprint 11, I’d start with **grain, salt, timber, fish, livestock, and fiber**. They give settlements different reasons to trade, and there’s a story in how they fit together: one coast has timber, another has fiber for sails, and the boats they can build open a route to a grain surplus. That’s more interesting than giving every biome a different item that all behaves the same.

The biome mapping is a direction for the wider game. Fruit, stone, clay and hides do not have to enter the trading economy this sprint. A local advantage is not a guarantee of production; an unsuitable site can still fail to supply a good. Keep the connection to Sprint 10’s resource tool: it reveals what the world supports, rather than placing a deposit anywhere.

## Scope we agreed on

The Trade Overhaul is about **how trade changes what a society can afford to do**. Boats connect **known settlements** once those societies develop seafaring, and a sea route matters because it can carry different goods, reach a more reliable supplier, or make specialization worthwhile.

A timber-rich coast might import grain instead of trying to grow all its own. That makes it prosperous while trade is reliable and vulnerable when a route closes. You should be able to see both outcomes on the map. The test: **opening one sea route changes what two settlements produce and depend on**, not just which line lights up.

Start with production, consumption, stockpiles and transport costs before adding currency. **Grain** feeds people; **salt** helps preserve food; **timber** supports building and boats; **fiber** can support rope and sails. Give **fish** and **livestock** distinct uses or supply patterns that justify carrying them alongside grain. Decide the exact rules during the work, with the smallest set that gives the goods different economic consequences.

## Candidate checkpoints

1. **Give settlements distinct economies.** Use the six starting goods to show differences in what settlements can produce, use and stockpile. Show that one settlement can specialize when trade is reliable without assuming it must specialize. Establish transparent accounting for production, consumption, preservation, transport losses and trade; avoid a separate parallel inventory for sea routes.
2. **Let routes emerge and change.** Connect surplus to need when transport, access and conditions make it worthwhile. Show a route form, strengthen, weaken or reroute as the economy changes. Test a case where transport costs or lack of an eligible route prevent an otherwise plausible exchange. Use the same model for the land route and the later sea route where practical.
3. **Let seafaring open a trade option.** Before seafaring, the water crossing is unavailable. Once a society has developed it, show one meaningful water crossing between known settlements and its effect on the economy. Boats on the map represent aggregate trade activity, not tracked crews or individual shipments. No discovery, exploration voyages, colonization, global navigation or general tech tree.
4. **Close the route and watch what happens.** Use the same seeded scenario to compare before sailing, an open sea route, and a disruption. Show what changed in supplies, production, dependencies and any alternative route. The player should see what the boats are doing on the map and inspect the goods and reasons on demand, without bringing back a screen full of text.

Before handing this to a coding agent, verify the actual trade and seafaring baseline, whether Sprint 9’s trade visuals and Sprint 10’s resource behavior landed as expected, and the policies for testing, save/reopen and performance. Finalize the plan, report and implementation branch paths then. Keep discovery separate from the economic payoff.
