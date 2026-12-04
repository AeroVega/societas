# Sprint status

This page is the current status and handoff for sprint work. Sprint reports record what shipped and what was verified; a sprint marked **Done** can still have review questions or balance work open.

## At a glance

| Sprint | Status | What it covers | Current handoff |
| --- | --- | --- | --- |
| [1. A vertical slice](01-vertical-slice.md) | **Done** | Planet shaping, climate, terrain tools and data overlays. | See the [plan](01-vertical-slice-plan.md) and [report](01-vertical-slice/REPORT.md). |
| [2. A planet you can shape](02-planet-you-can-shape.md) | **Done** | Title and new-game flow, presets, geological time, saves, undo, True colour and first-life odds. | See the [plan](02-planet-you-can-shape-plan.md), [report](02-planet-you-can-shape/REPORT.md), [first-life design](02-planet-you-can-shape/FIRST-LIFE.md) and [review kit](02-planet-you-can-shape/REVIEW.md). |
| [3. A living planet](03-living-planet.md) | **Done** | Sun, day and seasons; mini maps; climate runaways and safe point; planet-scale acts and moon impact. | See the [plan](03-living-planet-plan.md) and [report](03-living-planet/REPORT.md). Its player-facing review items remain open where noted in the report. |
| [4. A planet you can see working](04-visible-planet.md) | **Next; brief ready** | Make volcanic ages, comets and hot seas visibly affect the planet; add the remaining visual, current-map, cloud, visibility and brush improvements in the brief. | Implement this brief, then play the build against its visual acceptance test. There is no Sprint 4 plan or report yet. |
| [5. Next sprint](05-next-sprint-DRAFT.md) | **Draft only** | Candidate follow-ups from the first chapter and the next simulation milestone. | Do not send as a build brief yet. Play Sprint 4, close the relevant review items, choose a focused scope, and resolve or explicitly defer its open questions. |

## Work already delivered

Sprints 1–3 established the playable planetary foundation: the simulation and climate layers, planet creation and shaping, long time controls, first-life formation, visual data maps, climate runaways, acts and the moon-forming impact. The reports contain implementation details, checks, performance measurements, screenshots and known limitations:

- [Sprint 1 report](01-vertical-slice/REPORT.md)
- [Sprint 2 report](02-planet-you-can-shape/REPORT.md)
- [Sprint 3 report](03-living-planet/REPORT.md)

“First life” currently means that the game models the conditions and the moment life begins. Life spreading, evolution, extinction, intelligence and societies are not delivered by these sprints.

## Major work still open

1. **Finish Sprint 4 and check the player-visible result.** The immediate gap is that an intervention such as a volcanic age changes simulation data without making its location and effects clear on the planet. The brief's primary check is to start one volcanic age with overlays and mini maps hidden, then confirm a player can see what is happening, where it is, and that the atmosphere has changed.
2. **Build the living-planet simulation layer.** Tectonics, moving continents, a tectonics view, climate feedback from clouds and continent-scale zoom remain on the roadmap.
3. **Build the chapters after first life.** Life spread and evolution, climate pressures on intelligence, regional powers, and the society/civilization model are not implemented. The geography-to-resources, trade, culture and technology loop needs to be designed and proven as a game loop, not only specified as simulation systems.
4. **Prove the long-session rhythm.** Event-aware fast-forward, recurring crises and discoveries, consequences that connect to earlier choices, chronicles and mastery through automation remain future design or implementation work. The roadmap also calls for playtesting with people other than the author.
5. **Close or defer review items deliberately.** Sprint 2 and Sprint 3 reports contain choices and balance questions for Connie. Sprint 4's brief says to carry unanswered Sprint 3 items into its review list; Sprint 5 should only take on decisions its chosen scope needs.

The [roadmap](../../ROADMAP.md) is the source for the full long-term milestone list. This page summarizes the sprint handoff and should stay aligned with it.

## Immediate next steps

1. **Run Sprint 4** from [the ready brief](04-visible-planet.md). Have the implementer create and maintain its plan and report as the brief requests.
2. **Play the resulting build.** Start with the volcanic-age test above, then review the other changes and the carried Sprint 3 questions. Record what is visibly clear, what still feels static, and what is unresolved.
3. **Update the sprint record.** Complete the Sprint 4 report with what was built, what was checked by a person versus script, screenshots, known issues and Connie's remaining review list. Update the roadmap to remove completed work.
4. **Choose Sprint 5 only after that review.** Promote [the candidate draft](05-next-sprint-DRAFT.md) into a focused brief: choose its scope, answer or defer the needed design questions, and move the remaining candidates back to the roadmap.
5. **Before adding broad later-era systems, test the opening with unfamiliar players.** Check whether they understand the goal, make consequential interventions, know when to accelerate, and want to continue after first life.

## How to use these files

- `NN-name.md`: the sprint brief. A brief may be ready, draft-only or historical; use the status table above.
- `NN-name-plan.md`: the implementation plan and phase tracking for that sprint.
- `NN-name/REPORT.md`: the delivered work, verification, limitations and review handoff.
- Supporting design reviews and screenshots stay beside the sprint report they belong to.

Do not treat an old prompt as a current task brief. Check this page and the linked roadmap first.
