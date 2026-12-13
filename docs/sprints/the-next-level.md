# The next level: a plan for thirteen assignments

This plan turns the [December 13 playtest](../reviews/playtest-2026-12-13.md) into thirteen sprint assignments, each with its own kickoff. Each kickoff is written for one future agent: what the player should experience, the code to read first, what to build, what is left to that agent's judgment, how to prove it and what to hand off. Kickoffs follow the [sprint index](README.md#kickoffs) rules: confirm against the then-current `main`, sharpen the details, then build, and rename the kickoff to the sprint's report when work starts.

## The aim

After these sprints a player should be able to:

- shape a young planet with the power of the best worldbuilding sandboxes, and watch the eons with chances to step in;
- scroll from orbit to the ground in one motion, anywhere the people have reached, with controls they already know and no sign of a hex grid;
- watch a village grow into a town and a city that spreads over the land under one name, with fields that fit the ground and capabilities visible from every zoom;
- follow a global society through its own views, a ledger and news that stays meaningful as the world grows;
- always have something worth earning and something worth spending on, from the first band to a world of cities.

## The assignments

| # | Assignment | Track | Starts after | Playtest findings |
| --- | --- | --- | --- | --- |
| 1 | [Standard Controls](standard-controls.md) | View | — | 8 |
| 2 | [One Continuous Zoom](one-continuous-zoom-kickoff.md) | View | 1 | 7 |
| 3 | [The Whole World Up Close](the-whole-world-up-close-kickoff.md) | View | 2 | 2 |
| 4 | [No Visible Hexes](no-visible-hexes-kickoff.md) | View | 3 | 10 |
| 5 | [Towns and Cities](towns-and-cities-kickoff.md) | Settlements | — | 3 |
| 6 | [Fields That Fit the Land](fields-that-fit-the-land-kickoff.md) | Settlements | 4 and 5 | 9 |
| 7 | [Capabilities You Can See](capabilities-you-can-see-kickoff.md) | Settlements | 6 | 13 |
| 8 | [A Ledger for a Growing World](a-ledger-for-a-growing-world-kickoff.md) | Information | 5 | 5 |
| 9 | [News That Scales](news-that-scales-kickoff.md) | Information | 8 | 6 |
| 10 | [Powers That Grow](powers-that-grow-kickoff.md) | Agency | — | 4 |
| 11 | [Living Resources](living-resources-kickoff.md) | Agency | 10 | 4, 13 |
| 12 | [Challenges and Callings](challenges-and-callings-kickoff.md) | Agency | 10 | 11, 12 |
| 13 | [A Genesis Worth Playing](a-genesis-worth-playing-kickoff.md) | Genesis | — | 1 |

### Five tracks that can run side by side

Each track mostly touches its own code, so up to five agents can work at once. Within a track, start an assignment after the one before it has landed on `main`.

- **View** (1 → 2 → 3 → 4): input, the camera, the close-up terrain and how the map is drawn. Mostly `game/scripts/main.gd`, `camera_rig.gd`, `region_view.gd`, `society_view.gd`, the shaders, and `sim/core/src/sim/region.cpp`.
- **Settlements** (5 → 6 → 7): the settlement model in the core, then how places, fields and capabilities look. `people.h`, `society.cpp`, `economy.h`, `culture.h`, `places_view.gd`, `planet_surface.gdshaderinc`, the art.
- **Information** (8 → 9): Part 2's views, ledger and news. `part2_hud.gd`, new interface scripts, the interrupt and record code in `society.h`.
- **Agency** (10 → 11, 10 → 12): what the player earns and spends. The tools in `society.h`, `land_tools.h`, `river_tool.h`, `acumen.cpp`, the promise and flame code, and the people's food in `people.h`.
- **Genesis** (13): Part 1 and the eons. `terrain/`, `tectonics/`, `fate.h`, `eon.h`, `eon_film.gd`, the Part 1 interface in `hud.gd`.

Where tracks meet:

- Fields That Fit the Land waits for both No Visible Hexes (where things sit inside a cell) and Towns and Cities (a settlement's footprint).
- A Ledger for a Growing World waits for Towns and Cities so it can list settlements; it can start earlier on groups if the settlements track is slow, and adopt settlements later.
- Living Resources changes the food model that Towns and Cities reads. Whichever lands second adapts to the first.
- Challenges and Callings and Capabilities You Can See both add Great People callings. The capabilities sprint owns the capability list; the callings sprint adds a calling for each capability that exists when it runs and leaves a pattern for later ones.
- Every track touches `main.gd` and the help overlay. Keep changes there small and rebase often.

### A suggested first wave

Start Standard Controls, Towns and Cities, Powers That Grow and A Genesis Worth Playing together. They share the least code and each answers a different finding. Assignments 2, 8, 11 and 12 follow as their predecessors land.

## Rules for every assignment

These apply on top of the [shared direction for future sprints](README.md#shared-direction-for-future-sprints), which already covers the design pillar, the performance workflow and the three-round optimisation limit.

- **Record the start.** Source commit, Windows build, Godot version, hardware, seeds and saves, as earlier reports do. Use seed 1 for a world that spreads by sea late in its history and seed 22 for a world whose peoples part early over land.
- **Keep the pillars.** The player changes physical conditions; people are never placed or commanded after the commit. Acumen is the one rare channel of direct influence. What looks like a gameplay signal must follow simulation state. Geography decides; no fixed technology ladder.
- **Saves.** New saved state bumps `Simulation::kSaveVersion` in `sim/core/include/societas/sim/simulation.h`. Parallel sprints will collide on the number: take the next free number when you merge, and update the fixtures and the corruption-offset tests that depend on it. Backwards compatibility is not a priority; refuse an unreadable save clearly rather than loading it wrongly.
- **Scale.** Design for the planetwide save at year 1301 (about 2,200 groups and 7.5 million people) as well as the opening. The [whole-planet report](the-whole-planet.md) and [planetwide performance](planetwide-performance.md) record where the costs are today: `get_state` builds a dictionary per group every snapshot, and the society view's sync is expensive. Do not make either worse without measuring it.
- **Documentation.** Update the README's controls and play description when they change, `docs/architecture.md` when files are added, the [design notes](../design-notes.md) when a design decision is made, and the [roadmap](../../ROADMAP.md) when a goal is reached. Write the sprint's report as `sprints/sprint-name.md`, and retire the kickoff.
- **Ask, or assume and say so.** Each kickoff lists decisions that belong to Connie. If Connie is available, ask before building on them. If not, take the stated assumption, build it so it is easy to change, and list it in the handoff.
- **Fill the gaps.** Each kickoff has a "Left to you" section. Those parts are deliberately unplanned. Use judgment, prototype more than one answer where it is cheap, show the options in captures, and explain the choice.

## Assumptions this plan makes

The playtest review asked Connie eight questions. Until Connie answers, the kickoffs assume:

- **Order:** the tracks above, run side by side.
- **Exploring ahead:** the camera can go anywhere on the planet, but close detail, places and information appear only on land a people has known; unknown land stays at globe detail under haze. This matches "explore the whole world alongside the people".
- **Challenges pay rewards.** The playtest asked for "always new ways to earn more mana and acumen", which replaces the earlier rule that aspirations carry no rewards. A player-written challenge built from the same parts is still welcome.
- **Wild crops and herd animals become a resource** the player can let spread. This is the largest design addition in the plan; Living Resources starts after Powers That Grow so Connie can stop or reshape it first.
- **City size:** decided by the Towns and Cities agent from play, within the limits in its kickoff.
- **Fields:** the Fields That Fit the Land agent gathers references and asks Connie what looks wrong before rebuilding.
- **Controls:** decided Dec 13 by Connie: the 4X layout (mouse-led camera, panels on the F keys) is the default; an RTS layout is offered in Options. Built in [Standard Controls](standard-controls.md).
- **Speed cap:** keep the current speeds up to 30 years a second; a world of cities needs them.
- **Omens and the Historian** (accepted Dec 9 and not yet built) fit inside News That Scales and A Ledger for a Growing World as options for those agents.

## Where the plan is open

The plan sets direction, not answers. These gaps run across assignments and are left for the agents and Connie to fill:

- **How mana and Acumen balance over a whole game.** Powers That Grow and Challenges and Callings each set prices and rewards; nobody has yet measured a full game from first band to a world of cities. The second of those to land should run a long game and report the earning and spending curve.
- **What the game looks like as a whole at each zoom** once cities, fields, capabilities and smooth borders all exist. Each visual sprint owns its piece; a later art-direction pass may be needed to make them one picture.
- **How the views divide between the planet and the people.** The ledger and the lenses need a home that also serves Part 1. Whether the parked Observer, Strategist and Historical lenses in the design notes become modes is open.
- **Performance at the scale of cities.** Streaming terrain everywhere, drawing cities and generating challenges across thousands of places will each cost something. No assignment owns the whole budget.
- **The road ahead.** Many faiths, fingerprints that stay, miracles with memory, rare disasters and sky and light ([The road ahead](the-road-ahead.md)) remain directions. Several fit here (monuments and festivals in Challenges and Callings, city lights in Capabilities You Can See); the rest wait for their own kickoffs.
- **Playtesting.** Every assignment should be playable by someone who has not read the design notes. None of them proves the game is more fun; only play does.
