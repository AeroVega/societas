# Sprint documents

## Reports

- [Whole-game UI](whole-game-ui.md) (one shell for the whole game; stage 1, a playable Chronicles slice, awaits approval)
- [Sandbox and Chronicles](sandbox-and-chronicles.md) (two ways to play Part 2, the resource editor, following trade and earned generation jumps)

- [World presentation](world-presentation.md) (draft migration, matched flights, ground checks and timing)

- [Simulation Pace](simulation-pace.md) (why time falls behind on large worlds, and the choices for keeping up)
- [Lakes and Inland Seas](lakes-and-inland-seas.md) (connected water bodies, lake and salt-pan rendering, and boats and river routes across large lakes)
- [Settlements and Waterfronts](settlements-and-waterfronts.md)

- [A Genesis Worth Playing](a-genesis-worth-playing.md) (terrain, climate and two eon choices)

- [Performance Optimization Pass (Rounds 1–2 & Remaining Opportunities)](performance-optimization-pass.md)
- [Living Resources](living-resources.md)
- [News That Scales](news-that-scales.md)
- [A Ledger for a Growing World](a-ledger-for-a-growing-world.md)
- [Powers That Grow](powers-that-grow.md)
- [Capabilities You Can See](capabilities-you-can-see.md)
- [The World at True Scale: Play-Test Fixes](true-scale-play-test.md), with [River Crossings](river-crossings.md), [Rivers at True Scale](rivers-at-true-scale.md) and [Map symbols](map-symbols.md)
- [River Crossings](river-crossings.md)
- [Map symbols](map-symbols.md)
- [No Visible Hexes](no-visible-hexes.md)
- [Fields That Fit the Land](fields-that-fit-the-land.md)
- [Rivers at True Scale](rivers-at-true-scale.md)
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
- [Peoples You Can Tell Apart](peoples-you-can-tell-apart.md)
- [Ruins That Remain](ruins-that-remain.md)
- [Reading the Rock](reading-the-rock.md)
- [The Whole Planet](the-whole-planet.md) and its follow-up, [Planetwide rendering performance](planetwide-performance.md)
- [Standard Controls](standard-controls.md)
- [Towns and Cities](towns-and-cities.md)
- [One Continuous Zoom](one-continuous-zoom.md)
- [The Whole World Up Close](the-whole-world-up-close.md)

Four sprints extended Part 2 together and were merged into `main` on Dec 8, 2026, in this order. Each report records its own source commit, checks and captures; a note at the end of each says what changed when the four were merged.

- [A Living Town](reports/a-living-town-report.md)
- [Rivers That Matter](reports/rivers-that-matter-report.md)
- [Before the First Village](reports/before-the-first-village.md)
- [Knowledge Travels](reports/knowledge-travels.md)

Two recent changes have no sprint report: the promises, Carry the Flame, the Third Path, the Spare Bowl and Acumen with its Great People (#54) are recorded in the [creative review](../creative-direction.md), and the wider asset set with local variants (#57) in the [graphics pipeline](../graphics-pipeline.md).

Current behavior is defined by the code; product direction is in the [design notes](../design-notes.md). Sprint reports preserve implementation history and measured results.

## Kickoffs

Each kickoff is a future agent's assignment, not a claim that the sprint has started. A kickoff defines the intended player experience, the code to read first, what to build, how to prove it and what to hand off. The agent should confirm against the then-current `main` where the project has moved and sharpen the details before changing behavior. Rename a kickoff to the sprint's brief or report (`sprints/sprint-name.md`) when work starts.

### Launch order

[The next level](the-next-level.md) turns the [December 13 playtest](../reviews/playtest-2026-12-13.md) into thirteen assignments on five tracks that can run side by side. Within a track, start each sprint after the one above it has landed on `main`. The plan lists where tracks meet, the rules every assignment follows, the assumptions made until Connie answers the playtest's questions, and where the plan is deliberately open.

- **View:** 1. [Standard Controls](standard-controls.md) → 2. [One Continuous Zoom](one-continuous-zoom.md) → 3. [The Whole World Up Close](the-whole-world-up-close.md) → 4. [No Visible Hexes](no-visible-hexes.md)
- **Settlements:** 5. [Towns and Cities](towns-and-cities.md) → 6. [Fields That Fit the Land](fields-that-fit-the-land.md) (also after 4) → 7. [Capabilities You Can See](capabilities-you-can-see.md)
- **Information:** 8. [A Ledger for a Growing World](a-ledger-for-a-growing-world.md) (after 5) → 9. [News That Scales](news-that-scales.md)
- **Agency:** 10. [Powers That Grow](powers-that-grow.md) → 11. [Living Resources](living-resources.md) and 12. [Challenges and Callings](challenges-and-callings.md)
- **Genesis:** 13. [A Genesis Worth Playing](a-genesis-worth-playing.md)

A suggested first wave: Standard Controls, Towns and Cities, Powers That Grow and A Genesis Worth Playing.

Earlier directions, from many faiths to sky and light, are in [The road ahead](the-road-ahead.md).

## Next ideas

- [Engagement and retention](engagement-and-retention-ideas.md): builds on the river gauge and recurring voices, plus player-led aspirations and parked ideas for world cards and a history scrubber.

## Shared direction for future sprints

**Design pillar: if it matters to the player, the world should show it.** Give each player-facing mechanic a visible consequence. Never animate an event the simulation says did not happen. Ambient motion such as drying nets, a moored boat rocking or a lantern coming on can make a place feel lived in; movement that signals cargo, crossings, work or migration must follow real state. Text can give exact quantities, history or an accessible alternative, but should not be required to follow the action.

Build substantial, reusable game systems while preserving Societas's defining rules: geography and history shape societies; people learn from their own experiences and contact; the player changes physical conditions rather than directly controlling or teaching inhabitants; and the world can develop in more than one valid direction.

Start each sprint from the then-current `main` and record its source commit, Windows build and saves in the report. Choose performance checks in proportion to the change and its likely impact on play; a full benchmark is not automatic sign-off for every sprint. Investigate a plausible, meaningful player-facing slowdown or regression, not a small difference around a number. There is no 60 fps or 1% low pass/fail threshold: for example, 59 versus 60 fps alone is not a reason to optimize or rerun. Consider visible stutter, responsiveness and measurement noise alongside frame rates, and report uncertainty and inherited problems. A fixed-step clip is evidence of visual readability, not smooth live play.

When a comparison is useful, use a focused check first and match the save, camera, speed, preset and hardware. A fresh benchmark world grows differently under different simulation code, so to compare view code alone, give both builds the same DLL and load one save. Report the conditions and any new cost separately from inherited stutter; do not claim an inconclusive comparison as a pass or failure.

**Bound the work.** At most three optimisation rounds per goal, including all agents and handoffs; this is a ceiling, not a quota. A round is one change-and-measure cycle; optimise the same look and behaviour, without cutting features or quality to meet a number. Stop sooner when further work is unlikely to make a meaningful difference to play or lacks a distinct hypothesis. Do not run a long benchmark for every edit. Before repeating a failed or noisy check, identify what the repeat can establish and change the relevant conditions or hypothesis. Do not keep rerunning until a result passes. Record all material results, including failures and overlaps, and distinguish inherited issues from regressions. If conditions cannot support a comparison, report it as inconclusive. If the issue remains after three rounds, stop and report the measurements, conditions and attempts; a fresh agent does not reset the limit. Connie decides whether to accept the cost or explicitly authorize a revised goal or further work.

Name a sprint's documents by the sprint, not a number: `sprints/sprint-name.md` for the brief or report, `sprints/sprint-name-plan.md` for a plan.
