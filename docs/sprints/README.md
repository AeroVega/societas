# Sprint status

This page is the current status and handoff for sprint work. Sprint reports record what shipped and what was verified; a sprint marked **Done** can still have review questions or balance work open.

## At a glance

| Sprint | Status | What it covers | Current handoff |
| --- | --- | --- | --- |
| [1. A vertical slice](01-vertical-slice.md) | **Done** | Planet shaping, climate, terrain tools and data overlays. | See the [plan](01-vertical-slice-plan.md) and [report](01-vertical-slice/REPORT.md). |
| [2. A planet you can shape](02-planet-you-can-shape.md) | **Done** | Title and new-game flow, presets, geological time, saves, undo, True colour and first-life odds. | See the [plan](02-planet-you-can-shape-plan.md), [report](02-planet-you-can-shape/REPORT.md), [first-life design](02-planet-you-can-shape/FIRST-LIFE.md) and [review kit](02-planet-you-can-shape/REVIEW.md). |
| [3. A living planet](03-living-planet.md) | **Done** | Sun, day and seasons; mini maps; climate runaways and safe point; planet-scale acts and moon impact. | See the [plan](03-living-planet-plan.md) and [report](03-living-planet/REPORT.md). Its player-facing review items remain open where noted in the report. |
| [4. A planet you can see working](04-visible-planet.md) | **Done; merged in PR #9** | Volcanic ages, comets and hot seas visibly affect the planet; adds the currents view, cloud distribution, visibility controls and brush mode. | Play the merged build and review its open decisions. The report says the sprint was checked by tests and screenshots, not by a person at the keyboard. See [PR #9](https://github.com/AeroVega/societas/pull/9). |
| [5. From worldbuilding to intelligent life](05-next-sprint-DRAFT.md) | **Draft; proposed direction** | Prototype the handoff from creative planet-building through a camera-guided, milestone-driven eon movie to the first tool-using species. | Confirm the two-part structure, lock-in rules, film milestones and first Part 2 decision; play Sprint 4 and review its open items before promoting this draft to a ready brief. |

## Work already delivered

Sprints 1–4 established the playable planetary foundation: the simulation and climate layers, planet creation and shaping, long time controls, first-life formation, visual data maps, climate runaways, acts, the moon-forming impact, and visible planetary events. The reports contain implementation details, checks, performance measurements, screenshots and known limitations:

- [Sprint 1 report](01-vertical-slice/REPORT.md)
- [Sprint 2 report](02-planet-you-can-shape/REPORT.md)
- [Sprint 3 report](03-living-planet/REPORT.md)
- Sprint 4 report and build: [PR #9](https://github.com/AeroVega/societas/pull/9)

“First life” currently means that the game models the conditions and the moment life begins. Life spreading, evolution, extinction, intelligence and societies are not delivered by these sprints.

## Major work still open

1. **Play Sprint 4 and review its result.** The report says the build has not been checked by a person at the keyboard. Start with the volcanic-age test with overlays hidden, then review the other changes and decisions listed in the Sprint 4 report.
2. **Prove the worldbuilding-to-game handoff.** The Sprint 5 draft proposes a commit point that locks planet-scale choices, plays a guided movie through the intervening eras, and starts the main game at the first tool-using intelligent species with a visible link back to the world the player built.
3. **Test the loop with unfamiliar players.** Code tests can verify simulation behavior; they cannot show whether players understand their next goal, notice consequences or want to continue.
4. **Build the later simulation layers after the loop is legible.** Tectonics, moving continents, climate feedback from clouds, multicellular evolution, intelligence, society and civilization remain major work.
5. **Keep review questions visible.** Sprint 2, 3 and 4 reports contain owner decisions and balance questions. Carry them forward or defer them; only let them block work when they affect the selected loop.

The [roadmap](../../ROADMAP.md) is the source for the full long-term milestone list. This page summarizes the sprint handoff and should stay aligned with it.

## Immediate next steps

1. **Play the Sprint 4 build** merged in [PR #9](https://github.com/AeroVega/societas/pull/9). Check the volcanic-age visibility test and the report's review items.
2. **Approve or change the Sprint 5 defaults** in [the draft](05-next-sprint-DRAFT.md): the two-part game structure, worldbuilding duration and replay path, what locks at the transition, what local actions remain, and how the eon movie presents its milestones.
3. **Promote the draft to a ready Sprint 5 brief.** Move tectonics, scorekeeping and unrelated review work back to the roadmap or their relevant design notes.
4. **Try the opening and post-life loop with unfamiliar players** as the prototype becomes playable. Record when they understand the goal, intervene, accelerate, or lose interest.

## How to use these files

- `NN-name.md`: the sprint brief. A brief may be ready, draft-only or historical; use the status table above.
- `NN-name-plan.md`: the implementation plan and phase tracking for that sprint.
- `NN-name/REPORT.md`: the delivered work, verification, limitations and review handoff.
- Supporting design reviews and screenshots stay beside the sprint report they belong to.

Do not treat an old prompt as a current task brief. Check this page and the linked roadmap first.
