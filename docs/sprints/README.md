# Sprint documents

## Reports

- [Graphics Believability](reports/graphics-believability.md)
- [A Believable Landscape](a-believable-landscape.md)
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

Lasting decisions from these sprints are in the [technical design's decision log](../technical-design.md#decision-log) and the [design notes](../design-notes.md).

## Kickoffs

Each kickoff is a future agent's assignment, not a claim that the sprint has started. A kickoff defines the intended player experience, the code to read first, what to build, how to prove it and what to hand off. The agent should confirm against the then-current `main` where the project has moved and sharpen the details before changing behavior. Rename a kickoff to the sprint's brief or report (`sprints/sprint-name.md`) when work starts.

### Launch order

Start each sprint after the one above it has landed on `main`. Each later sprint builds on what the earlier one decided.

1. [Far-View Scenery](far-view-scenery-kickoff.md): every landscape asset stays legible at distance and toward the horizon.
2. [A Richer Landscape](a-richer-landscape-kickoff.md): more rock, ground and plant variety, driven by the land's real fields.
3. [Peoples You Can Tell Apart](peoples-you-can-tell-apart-kickoff.md): each people's look comes from its own history and is readable at the regional zoom.
4. [Ruins That Remain](ruins-that-remain-kickoff.md): abandoned places weather, overgrow and sink into the land, each traceable to a real event.
5. [Reading the Rock](reading-the-rock-kickoff.md): a small geology whose signs the player can learn to read.

Later sprints, from many faiths to sky and light, are in [The road ahead](the-road-ahead.md). Write each one's kickoff when the sprint before it lands.

## Next ideas

- [A visual pass and seasonal river fairs](visual-pass-and-river-fairs.md) ([A Believable Landscape](a-believable-landscape.md) covers its first three proposals): continuous rivers, quiet town badges in place of trouble rings, foliage that stays readable farther out, and a yearly fair at a river landing to explore.
- [Engagement and retention](engagement-and-retention-ideas.md): builds on the river gauge and recurring voices, plus player-led aspirations and parked ideas for world cards and a history scrubber.

## Shared direction for future sprints

**Design pillar: if it matters to the player, the world should show it.** Give each player-facing mechanic a visible consequence. Never animate an event the simulation says did not happen. Ambient motion such as drying nets, a moored boat rocking or a lantern coming on can make a place feel lived in; movement that signals cargo, crossings, work or migration must follow real state. Text can give exact quantities, history or an accessible alternative, but should not be required to follow the action.

Build substantial, reusable game systems while preserving Societas's defining rules: geography and history shape societies; people learn from their own experiences and contact; the player changes physical conditions rather than directly controlling or teaching inhabitants; and the world can develop in more than one valid direction.

Start each sprint from the then-current `main` and record its source commit, Windows build and saves in the report. Use a quick focused check during iteration, then a matched performance run for sign-off. Keep the same save, camera, speed, preset and hardware for comparisons. A fresh benchmark world grows differently under different simulation code, so to compare view code alone, give both builds the same DLL and load one save. Report inherited stutter and any new cost separately; a fixed-step clip is evidence of visual readability, not smooth live play. Keep the 2 fps 1% low non-regression bar unless Connie explicitly changes it. Do not run a long benchmark for every edit.

Name a sprint's documents by the sprint, not a number: `sprints/sprint-name.md` for the brief or report, `sprints/sprint-name-plan.md` for a plan.
