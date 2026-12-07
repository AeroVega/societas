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
| [6. The first society loop](06-first-society-loop.md) | **Done; merged in PR #15** | One people living off the land and its rivers, weather that varies and tests them with warning, clear skies beside rain, event-aware time, a record of cause and consequence, mana from history and the people's scoreboard. | See the [plan](06-first-society-loop-plan.md) and [report](06-first-society-loop/REPORT.md). Checked by tests, screenshots and scripted half hours of play; nobody has played it, and no independent players have tried it. |
| [7. Peoples that geography sets apart](07-peoples-apart.md) | **Done; merged in PR #16** | Distinct peoples from geographic barriers, ways of life from the land, trade or raids at contact, living chronicles with misleading voices, moving a river, and myths. | See the [plan](07-peoples-apart-plan.md) and [report](07-peoples-apart/REPORT.md). Checked by tests, screenshots and a scripted hour of play; nobody has played it, and no independent players have tried it. See [PR #16](https://github.com/AeroVega/societas/pull/16). |
| [8. A world that remembers](08-world-remembers.md) | **Done; merged in PR #18** | One chain on the default world: a flood the player's moved river made becomes a story; the villages it reached move above the flood line on their own; the old village sites stay, can be clicked and traced back through the record; the next flood finds the granaries dry. | See the [plan](08-world-remembers-plan.md) and [report](08-world-remembers/REPORT.md); `tools/world-remembers.ps1` opens the walkthrough. Checked by tests, captures and a scripted scenario; nobody has played it. |
| [9. Peoples in motion](09-peoples-in-motion.md) | **Done; merged in PR #20** | Part 2 without a side panel (chips, hover, pins where time stops); each people's land tinted and outlined, shared land striped; traffic on routes from real trade; a people parts only after lost contact and a different practice; war over shared land, announced once and shown on the map. | See the [plan](09-peoples-in-motion-plan.md) and [report](09-peoples-in-motion/REPORT.md); `tools/peoples-in-motion.ps1` opens the walkthrough. Checked by tests, captures and default-world diagnostics; nobody has played it. |
| [10. A bigger hand](10-a-bigger-hand.md) | **Done; merged in PR #23** | A Part 2 land that reads (relief shading, contour lines, cover, fields and herds); shape the land (raise or cut a district, charged by the ground moved, local by rule); lay bare salt where a dry closed hollow holds it; what people make of either told and traced back. | See the [plan](10-a-bigger-hand-plan.md) and [report](10-a-bigger-hand/REPORT.md); `tools/a-bigger-hand.ps1` opens the walkthrough. Checked by tests, captures and default-world diagnostics; nobody has played it. |
| [11. The Trade Overhaul](11-the-trade-overhaul.md) | **Done; merged in PR #25** | Six goods made, used, kept and carried; villages that specialise when trade is reliable; seafaring from timber and fiber opens crossings between known settlements; storms close them; the Sprint 10 playtest's eight items. | See the [plan](11-the-trade-overhaul-plan.md) and [report](11-the-trade-overhaul/REPORT.md); `tools/the-trade-overhaul.ps1` opens the walkthrough. Checked by tests, captures and default-world diagnostics; nobody has played it. |
| [12. Hardening](12-hardening.md) | **Done; PR open, not merged** | No new features: the Part 2 world contract (the planet frozen at the commit, rain from reshaped land, planet years with an Earth-years setting, food by biome, each tool's reach), the frame and tick budget, threads and saves, Vulkan made explicit and graphics quality presets, and the review's tests. | See the [plan](12-hardening-plan.md) and [report](12-hardening/REPORT.md). Checked by tests, captures, default-world diagnostics and benchmarks alternating with the baseline; nobody has played it. |
| [13. The Visual Overhaul](13-the-visual-overhaul.md) | **Kickoff ready** | A graphics-only sprint: landscapes, places and motion worth looking at, with scenery kept apart from signals that show the game's state. | Starts once Sprint 12 is merged; it spends the frame budget Sprint 12 frees. Blender is available through the owner's MCP add-on. |

## Work already delivered

Sprints 1–5 established the playable foundation from planet shaping through the first tool-using species:  the simulation and climate layers, planet creation and shaping, long time controls, first-life formation, visual data maps, climate runaways, acts, the moon-forming impact, and visible planetary events. The reports contain implementation details, checks, performance measurements, screenshots and known limitations:

- [Sprint 1 report](01-vertical-slice/REPORT.md)
- [Sprint 2 report](02-planet-you-can-shape/REPORT.md)
- [Sprint 3 report](03-living-planet/REPORT.md)
- Sprint 4 report and build: [PR #9](https://github.com/AeroVega/societas/pull/9)
- [Sprint 5 report](05-worldbuilding-to-intelligent-life/REPORT.md): the two-part handoff, from the committed world through the eon film to the first tool users
- [Sprint 6 report](06-first-society-loop/REPORT.md): the first society loop, with its retention hypothesis and the scripted half hours of play
- [Sprint 7 report](07-peoples-apart/REPORT.md): peoples set apart by geography, contact, the chronicles, moving a river and myths
- [Sprint 8 report](08-world-remembers/REPORT.md): a remembered flood, villages above the flood line, and old village sites that outlast it
- [Sprint 9 report](09-peoples-in-motion/REPORT.md): Part 2's own interface, peoples' lands and routes' traffic, a legible split, and one live war
- [Sprint 10 report](10-a-bigger-hand/REPORT.md): a land that reads, the land brush, and salt laid bare

“First life” currently means that the game models the conditions and the moment life begins. Sprint 5 adds life's spread and the first tool users as a seeded history worked out at the commit; sprint 6 a people that lives off the land, with weather, rivers, crises and answers. Evolution, extinction, culture and civilization are not delivered yet.

## Major work still open

1. **Play Sprint 4 and review its result.** The report says the build has not been checked by a person at the keyboard. Start with the volcanic-age test with overlays hidden, then review the other changes and decisions listed in the Sprint 4 report.
2. **Play Sprints 5 and 6 and review their decisions.** The two-part handoff and the first society loop are built. Their reports list the decisions for review: sprint 5's milestones, eons and species, and sprint 6's people model, rivers, weather, warnings, tools, mana, speeds, attention and scoreboard.
3. **Test the loop with unfamiliar players.** Code tests can verify simulation behavior; they cannot show whether players understand their next goal, notice consequences or want to continue.
4. **Build the later simulation layers after the loop is legible.** Tectonics, moving continents, climate feedback from clouds, multicellular evolution, intelligence, society and civilization remain major work.
5. **Keep review questions visible.** Sprint 2, 3 and 4 reports contain owner decisions and balance questions. Carry them forward or defer them; only let them block work when they affect the selected loop.

The [roadmap](../../ROADMAP.md) is the source for the full long-term milestone list. This page summarizes the sprint handoff and should stay aligned with it.

## Immediate next steps

1. **Play the Sprint 4 build** merged in [PR #9](https://github.com/AeroVega/societas/pull/9). Check the volcanic-age visibility test and the report's review items.
2. **Play the Sprint 10 walkthrough** (`tools/a-bigger-hand.ps1`) with "For Connie to try" in [its report](10-a-bigger-hand/REPORT.md): can you tell high from low ground and fields from forest without a panel, and what did your notch or raised ground do? Then **the Sprint 9 walkthrough** (`tools/peoples-in-motion.ps1`, then `-War`) with "For Connie to try" in [its report](09-peoples-in-motion/REPORT.md). Then the Sprint 8 walkthrough (`tools/world-remembers.ps1`) with "For Connie to try" in [its report](08-world-remembers/REPORT.md), then Sprint 7's list in [its report](07-peoples-apart/REPORT.md): it starts from the committed world, so it covers sprints 5 and 6 too. The title screen's bottom-left corner names the build's commit.
3. **Review and merge Sprint 12 (hardening)**, then start [Sprint 13, the visual overhaul](13-the-visual-overhaul.md). Its kickoff is ready for an agent; register the Blender MCP server for the agent first. Connie answered the four owner decisions Sprint 12's [report](12-hardening/REPORT.md) left open on Dec 7 (recorded in the report, [design notes](../design-notes.md) and [technical design](../technical-design.md)), and they are built on this branch: the closed-canopy homeland test is gone (the default world's homeland moved, and the walkthrough saves were regenerated; the trade walkthrough's saves are now at years 400, 418 and 420), the slow speeds count the planet's own day and keep the weather animating (the "Count Earth years" Options row switches their units), and one trouble target is shown at a time (the rest of the rethink waits for the owner; alternatives are in the report). Sprint 13's scenes should use the regenerated saves.
4. **Try the opening and post-life loop with unfamiliar players** as the prototype becomes playable. Record when they understand the goal, intervene, accelerate, or lose interest.

## How to use these files

- `NN-name.md`: the sprint brief. A brief may be ready, draft-only or historical; use the status table above.
- `NN-name-plan.md`: the implementation plan and phase tracking for that sprint.
- `NN-name/REPORT.md`: the delivered work, verification, limitations and review handoff.
- Supporting design reviews and screenshots stay beside the sprint report they belong to.

Do not treat an old prompt as a current task brief. Check this page and the linked roadmap first.
