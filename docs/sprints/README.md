# Sprint status

This page is the current status and handoff for sprint work. Sprint reports record what shipped and what was verified; a sprint marked **Done** can still have review questions or balance work open.

## At a glance

| Sprint | Status | What it covers | Current handoff |
| --- | --- | --- | --- |
| [1. A vertical slice](01-vertical-slice.md) | **Done** | Planet shaping, climate, terrain tools and data overlays. | See the [plan](01-vertical-slice-plan.md) and [report](01-vertical-slice/REPORT.md). |
| [2. A planet you can shape](02-planet-you-can-shape.md) | **Done** | Title and new-game flow, presets, geological time, saves, undo, True colour and first-life odds. | See the [plan](02-planet-you-can-shape-plan.md), [report](02-planet-you-can-shape/REPORT.md), [first-life design](02-planet-you-can-shape/FIRST-LIFE.md) and [review kit](02-planet-you-can-shape/REVIEW.md). |
| [3. A living planet](03-living-planet.md) | **Done** | Sun, day and seasons; mini maps; climate runaways and safe point; planet-scale acts and moon impact. | See the [plan](03-living-planet-plan.md) and [report](03-living-planet/REPORT.md). Its player-facing review items remain open where noted in the report. |
| [4. A planet you can see working](04-visible-planet.md) | **Done; merged in PR #9** | Volcanic ages, comets and hot seas visibly affect the planet; adds the currents view, cloud distribution, visibility controls and brush mode. | Play the merged build and review its open decisions. The report says the sprint was checked by tests and screenshots, not by a person at the keyboard. See [PR #9](https://github.com/AeroVega/societas/pull/9). |
| [5. From worldbuilding to intelligent life](05-worldbuilding-to-intelligent-life.md) | **Done; merged in PR #13** | The world commit with its lock list, the eon film, the named species and its homeland close up, and mana-funded rain that can bring the first harvest. | See the [plan](05-worldbuilding-to-intelligent-life-plan.md) and [report](05-worldbuilding-to-intelligent-life/REPORT.md). Checked by tests and screenshots; nobody has played it, and no independent players have tried it. |
| [6. The first society loop](06-first-society-loop.md) | **Draft; ready to start** | One people living off the land, weather that tests them with warning, a second weather tool, event-aware time, a record of cause and consequence, mana from history and the people's scoreboard. | The sprint 5 dependency is met. Start with [the kickoff brief](06-first-society-loop.md) and read the merged [sprint 5 report](05-worldbuilding-to-intelligent-life/REPORT.md) first. |
| [7. Peoples that geography sets apart](07-peoples-apart.md) | **Draft; waits for sprint 6** | Distinct peoples from geographic barriers, trade or conflict at contact, living chronicles with misleading voices, moving a river, and myths. | Send [the kickoff brief](07-peoples-apart.md) after sprint 6 merges and its playtest is read. |

## Work already delivered

Sprints 1–5 established the playable foundation from planet shaping through the first tool-using species:  the simulation and climate layers, planet creation and shaping, long time controls, first-life formation, visual data maps, climate runaways, acts, the moon-forming impact, and visible planetary events. The reports contain implementation details, checks, performance measurements, screenshots and known limitations:

- [Sprint 1 report](01-vertical-slice/REPORT.md)
- [Sprint 2 report](02-planet-you-can-shape/REPORT.md)
- [Sprint 3 report](03-living-planet/REPORT.md)
- Sprint 4 report and build: [PR #9](https://github.com/AeroVega/societas/pull/9)
- [Sprint 5 report](05-worldbuilding-to-intelligent-life/REPORT.md): the two-part handoff, from the committed world through the eon film to the first tool users

“First life” currently means that the game models the conditions and the moment life begins. Sprint 5 adds life's spread and the first tool users as a seeded history worked out at the commit, and a one-harvest society; evolution, extinction and real societies are not delivered yet.

## Major work still open

1. **Play Sprint 4 and review its result.** The report says the build has not been checked by a person at the keyboard. Start with the volcanic-age test with overlays hidden, then review the other changes and decisions listed in the Sprint 4 report.
2. **Play Sprint 5 and review its decisions.** The two-part handoff is built: the commit, the eon film, the named species and its homeland, and paid rain. Its report lists the decisions (the milestone set, the eons' timing, where the species appears, the mana reward, the rain's cost, radius and length, the plain's need) for review.
3. **Test the loop with unfamiliar players.** Code tests can verify simulation behavior; they cannot show whether players understand their next goal, notice consequences or want to continue.
4. **Build the later simulation layers after the loop is legible.** Tectonics, moving continents, climate feedback from clouds, multicellular evolution, intelligence, society and civilization remain major work.
5. **Keep review questions visible.** Sprint 2, 3 and 4 reports contain owner decisions and balance questions. Carry them forward or defer them; only let them block work when they affect the selected loop.

The [roadmap](../../ROADMAP.md) is the source for the full long-term milestone list. This page summarizes the sprint handoff and should stay aligned with it.

## Immediate next steps

1. **Play the Sprint 4 build** merged in [PR #9](https://github.com/AeroVega/societas/pull/9). Check the volcanic-age visibility test and the report's review items.
2. **Play the Sprint 5 build** and walk through "For Connie to try" in [its report](05-worldbuilding-to-intelligent-life/REPORT.md).
3. **Try the opening and post-life loop with unfamiliar players** as the prototype becomes playable. Record when they understand the goal, intervene, accelerate, or lose interest.

## How to use these files

- `NN-name.md`: the sprint brief. A brief may be ready, draft-only or historical; use the status table above.
- `NN-name-plan.md`: the implementation plan and phase tracking for that sprint.
- `NN-name/REPORT.md`: the delivered work, verification, limitations and review handoff.
- Supporting design reviews and screenshots stay beside the sprint report they belong to.

Do not treat an old prompt as a current task brief. Check this page and the linked roadmap first.
