# Where the docs live

| What | Where | What goes in it |
| --- | --- | --- |
| Design notes | [design-notes.md](design-notes.md) | The game's design: pitch, pillars, decided design and open design questions. No sprint work plans. |
| Roadmap | [../ROADMAP.md](../ROADMAP.md) | What is still to build, by milestone, with sprint work in progress and parked ideas. Finished work is removed. |
| Technical design | [technical-design.md](technical-design.md) | The binding technical specification and the decision log. |
| Architecture | [architecture.md](architecture.md) | Repository layout and conventions. |
| Sprint prompts | `sprints/NN-name.md` | The brief handed to the agent that builds the sprint, one file per sprint, ready to paste or point at. |
| Sprint plans | `sprints/NN-name-plan.md` | The building agent's working plan and phase table. |
| Sprint reports | `sprints/NN-name/REPORT.md` | What the sprint built, how to run it, measurements, known issues and a review list for Connie. |
| Direction reviews | `reviews/YYYY-MM-DD-topic.md` | Cross-cutting design reviews and proposals. These inform the design notes and roadmap; they do not silently become binding technical decisions. |

## Development principles

- **Backwards compatibility is not a priority** (Connie, Dec 4, 2026). The game is being built at an ambitious pace, and breaking changes are fine while it iterates: save formats, settings files, the simulation's interfaces and anything else may change without keeping old versions working. Don't spend effort on migrations, version fallbacks or compatibility shims for old builds, and remove them when they get in the way. Choose the best design for the game over staying compatible.

## Direction reviews

- [Game direction review, Dec 4, 2026](reviews/game-direction-review-2026-12-04.md): early retention risks and the first post-life loop.
- [World history and long-term direction, Dec 5, 2026](reviews/game-direction-review-2026-12-05.md): emergent storytelling, world memory, visual history, presentation lenses, sandbox aspirations and legacy scoring.
- [Follow-up on world memory and peoples](reviews/game-direction-follow-up.md): what persists, how peoples split and reconnect, live conflict, population and visual detail.
- [Playtest feedback after Sprint 10, Dec 6, 2026](reviews/2026-12-06-playtest-feedback-sprint-10.md): the first playtest of build `d9f5621`: timeline bar, camera vs. shaping, time speeds, names and compass, minimap, settlement variety, floating objects and the salt hint.
- [Adversarial review of `4fe25b4`, Dec 6, 2026](reviews/2026-12-06-adversarial-review-4fe25b4.md): defects and risks in the build before Sprint 11; [Sprint 11's response](sprints/11-the-trade-overhaul/review-response.md) fixed some, and [Sprint 12](sprints/12-hardening.md) takes the rest.

## Sprints

1. **A vertical slice:** [prompt](sprints/01-vertical-slice.md), [plan](sprints/01-vertical-slice-plan.md), [report](sprints/01-vertical-slice/REPORT.md). A planet you can sculpt and retune, with a rules-based climate.
2. **A planet you can shape:** [prompt](sprints/02-planet-you-can-shape.md), [plan](sprints/02-planet-you-can-shape-plan.md), [report](sprints/02-planet-you-can-shape/REPORT.md), [first life](sprints/02-planet-you-can-shape/FIRST-LIFE.md), [review kit](sprints/02-planet-you-can-shape/REVIEW.md). Title screen, presets, geological time, undo, saves, True colour, and the live odds of first life.
3. **A living planet:** [prompt](sprints/03-living-planet.md), [plan](sprints/03-living-planet-plan.md), [report](sprints/03-living-planet/REPORT.md). A visible sun and day-night line, clouds, currents and seasons, the mini-map column, runaway Venus and Mars with a last safe point, a bigger hand, comets and volcanic ages, and the moon-forming impact.
4. **A planet you can see working:** [prompt](sprints/04-visible-planet.md), [plan](sprints/04-visible-planet-plan.md), [report](sprints/04-visible-planet/REPORT.md). Volcanic ages, comets and steam you can see on the planet, a sky that follows the simulation, an ocean currents layer, toggles to hide the moon, sun and clouds, clouds beyond the equator, and a new brush mode.
5. **From worldbuilding to intelligent life:** [prompt](sprints/05-worldbuilding-to-intelligent-life.md), [plan](sprints/05-worldbuilding-to-intelligent-life-plan.md), [report](sprints/05-worldbuilding-to-intelligent-life/REPORT.md). The commit that locks the planet, the eon film from first life to the first tool users, naming the species, its homeland close up, and mana-funded rain that can bring its first harvest.
6. **The first society loop** (merged): [prompt](sprints/06-first-society-loop.md), [report](sprints/06-first-society-loop/REPORT.md). A repeating loop of settlement, weather, indirect intervention and consequences.
7. **Peoples that geography sets apart** (merged): [prompt](sprints/07-peoples-apart.md), [report](sprints/07-peoples-apart/REPORT.md). Distinct peoples, trade, raids, chronicles, river moves and myths.
8. **A world that remembers** (merged): [prompt](sprints/08-world-remembers.md), [report](sprints/08-world-remembers/REPORT.md). One event, one adaptation and one visible historical trace.
9. **Peoples in motion** (merged): [prompt](sprints/09-peoples-in-motion.md), [plan](sprints/09-peoples-in-motion-plan.md), [report](sprints/09-peoples-in-motion/REPORT.md). Part 2's own interface with no side panel, peoples' lands and routes' traffic on the map, a split for a legible reason, and one live war.
10. **A bigger hand** (merged, PR #23): [prompt](sprints/10-a-bigger-hand.md), [plan](sprints/10-a-bigger-hand-plan.md), [report](sprints/10-a-bigger-hand/REPORT.md). Readable landscapes, local elevation edits and salt laid bare where the planet holds it.

### Recent and upcoming briefs

These are not evidence of shipped behavior. Recheck each against the preceding sprint before starting implementation.

11. **The Trade Overhaul** (done, merged in PR #25): [kickoff and draft](sprints/11-the-trade-overhaul.md). Biome advantages, a deeper economy, seafaring trade between known settlements, and a best-effort pass on the Sprint 10 playtest feedback.
12. **Hardening** (done; PR open, not merged): [kickoff](sprints/12-hardening.md), [report](sprints/12-hardening/REPORT.md). No new features: the planet frozen at the commit, rain from reshaped land, planet years, food by biome, the frame and tick budget, threads and saves, and the rest of the Dec 6 adversarial review.
14. **Graphics believability** (PR open): [note](sprints/14-graphics-believability.md). Assets kept off rivers and the sea, one size at every zoom, rings and routes that rest quietly and light under the pointer, and faster CI and benchmark runs.
13. **The Visual Overhaul** (kickoff ready): [kickoff](sprints/13-the-visual-overhaul.md). A graphics-only sprint that adds detail and distinguishes scenery from gameplay signals, after Sprint 12 frees the frame budget.
