# Sprint documents

## Reports

- [Graphics Believability](reports/graphics-believability.md)
- [A Believable Landscape](a-believable-landscape.md)
- [Far-View Scenery](far-view-scenery.md)
- [A Richer Landscape](a-richer-landscape.md)
- [The World's Hardships](the-worlds-hardships.md)
- [Where the Story Begins](where-the-story-begins.md)
- [The Hard World's Film](the-hard-worlds-film.md)
- [Voices That Stay](reports/voices-that-stay.md)
- [Reading the World](reading-the-world.md)
- [Restless Ground](restless-ground.md)

Four sprints extended Part 2 together and were merged into `main` on Dec 8, 2026, in this order. Each report records its own source commit, checks and captures; a note at the end of each says what changed when the four were merged.

- [A Living Town](reports/a-living-town-report.md)
- [Rivers That Matter](reports/rivers-that-matter-report.md)
- [Before the First Village](reports/before-the-first-village.md)
- [Knowledge Travels](reports/knowledge-travels.md)

Current behavior is defined by the code; product direction is in the [design notes](../design-notes.md). Sprint reports preserve implementation history and measured results.

## Kickoffs

Each kickoff is a future agent's assignment, not a claim that the sprint has started. A kickoff defines the intended player experience, the code to read first, what to build, how to prove it and what to hand off. The agent should confirm against the then-current `main` where the project has moved and sharpen the details before changing behavior. Rename a kickoff to the sprint's brief or report (`sprints/sprint-name.md`) when work starts.

### Launch order

Start each sprint after the one above it has landed on `main`. Each later sprint builds on what the earlier one decided.

1. [Peoples You Can Tell Apart](peoples-you-can-tell-apart-kickoff.md): each people's look comes from its own history and is readable at the regional zoom.
2. [Ruins That Remain](ruins-that-remain-kickoff.md): abandoned places weather, overgrow and sink into the land, each traceable to a real event.
3. [Reading the Rock](reading-the-rock-kickoff.md): a small geology whose signs the player can learn to read.

Later sprints, from many faiths to sky and light, are in [The road ahead](the-road-ahead.md). Write each one's kickoff when the sprint before it lands.

## Next ideas

- [Engagement and retention](engagement-and-retention-ideas.md): builds on the river gauge and recurring voices, plus player-led aspirations and parked ideas for world cards and a history scrubber.

## Shared direction for future sprints

**Design pillar: if it matters to the player, the world should show it.** Give each player-facing mechanic a visible consequence. Never animate an event the simulation says did not happen. Ambient motion such as drying nets, a moored boat rocking or a lantern coming on can make a place feel lived in; movement that signals cargo, crossings, work or migration must follow real state. Text can give exact quantities, history or an accessible alternative, but should not be required to follow the action.

Build substantial, reusable game systems while preserving Societas's defining rules: geography and history shape societies; people learn from their own experiences and contact; the player changes physical conditions rather than directly controlling or teaching inhabitants; and the world can develop in more than one valid direction.

Start each sprint from the then-current `main` and record its source commit, Windows build and saves in the report. Choose performance checks in proportion to the change and its likely impact on play; a full benchmark is not automatic sign-off for every sprint. Investigate a plausible, meaningful player-facing slowdown or regression, not a small difference around a number. There is no 60 fps or 1% low pass/fail threshold: for example, 59 versus 60 fps alone is not a reason to optimize or rerun. Consider visible stutter, responsiveness and measurement noise alongside frame rates, and report uncertainty and inherited problems. A fixed-step clip is evidence of visual readability, not smooth live play.

When a comparison is useful, use a focused check first and match the save, camera, speed, preset and hardware. A fresh benchmark world grows differently under different simulation code, so to compare view code alone, give both builds the same DLL and load one save. Report the conditions and any new cost separately from inherited stutter; do not claim an inconclusive comparison as a pass or failure.

**Bound the work.** At most three optimisation rounds per goal, including all agents and handoffs; this is a ceiling, not a quota. A round is one change-and-measure cycle; optimise the same look and behaviour, without cutting features or quality to meet a number. Stop sooner when further work is unlikely to make a meaningful difference to play or lacks a distinct hypothesis. Do not run a long benchmark for every edit. Before repeating a failed or noisy check, identify what the repeat can establish and change the relevant conditions or hypothesis. Do not keep rerunning until a result passes. Record all material results, including failures and overlaps, and distinguish inherited issues from regressions. If conditions cannot support a comparison, report it as inconclusive. If the issue remains after three rounds, stop and report the measurements, conditions and attempts; a fresh agent does not reset the limit. Connie decides whether to accept the cost or explicitly authorize a revised goal or further work.

Name a sprint's documents by the sprint, not a number: `sprints/sprint-name.md` for the brief or report, `sprints/sprint-name-plan.md` for a plan.
