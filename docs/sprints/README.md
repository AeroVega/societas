# Sprint documents

## Reports

- [Graphics Believability](reports/graphics-believability.md)

Four sprints extended Part 2 together and were merged into `main` on Dec 8, 2026, in this order. Each report records its own source commit, checks and captures; a note at the end of each says what changed when the four were merged.

- [A Living Town](reports/a-living-town-report.md)
- [Rivers That Matter](reports/rivers-that-matter-report.md)
- [Before the First Village](reports/before-the-first-village.md)
- [Knowledge Travels](reports/knowledge-travels.md)

Lasting decisions from these sprints are in the [technical design's decision log](../technical-design.md#decision-log) and the [design notes](../design-notes.md).

## Kickoffs

Each kickoff is a future agent's assignment, not a claim that the sprint has started. A kickoff defines the intended player experience, the code to read first, what to build, how to prove it and what to hand off. The agent should confirm against the then-current `main` where the project has moved and sharpen the details before changing behavior. Rename a kickoff to the sprint's brief or report (`sprints/sprint-name.md`) when work starts.

### Launch order

**Start here: two sprints are already in progress.** Leave both kickoff files unchanged while their agents work.

- [The World's Hardships](the-worlds-hardships-kickoff.md) establishes the planet and area hardship readings.
- [A Believable Landscape](a-believable-landscape-kickoff.md) owns river continuity, distant terrain and foliage, and quiet trouble badges.

**Resume before adding another sprint.** The two active assignments are paused at usage limits. Resume each on its existing branch when capacity returns and reach one playable checkpoint from each before deciding whether to start Voices That Stay.

**Next available agent: [Voices That Stay](voices-that-stay-kickoff.md).** No required predecessor for the first slice. Start with an existing place and role in the chronicle. Leave warning behavior, the shared HUD, and the save format alone while the active work is landing. If the slice needs those changes, stop and coordinate instead of expanding scope.

**Then start whichever is unblocked.** These are two separate chains, not a requirement that all of Part 1 finish before any of Part 2.

| After this lands on main | Start this | Why it waits |
| --- | --- | --- |
| The World's Hardships | [Where the Story Begins](where-the-story-begins-kickoff.md) | The start-site preview needs the area hardship calculation. |
| Where the Story Begins | [The Hard World's Film](the-hard-worlds-film-kickoff.md) | The film needs the chosen start as well as the hardship readings and Time from The World's Hardships. |
| A Believable Landscape | [Reading the World](reading-the-world-kickoff.md) | The river gauge should build on the settled warning and HUD behavior. It does not need the start-site picker. |

Start each handoff from current `main` after its prerequisites land. If Voices That Stay and Reading the World overlap, agree who owns any shared chronicle or saved-state changes before touching those files.

## Next ideas

- [A visual pass and seasonal river fairs](visual-pass-and-river-fairs.md) (the first three are now the [A Believable Landscape](a-believable-landscape-kickoff.md) kickoff): continuous rivers, quiet town badges in place of trouble rings, foliage that stays readable farther out, and a yearly fair at a river landing to explore.
- [Engagement and retention](engagement-and-retention-ideas.md): links to the local instrument and recurring voice kickoffs, player-led aspirations, and parked ideas for world cards and a history scrubber.

## Shared direction for future sprints

**Design pillar: if it matters to the player, the world should show it.** Give each player-facing mechanic a visible consequence. Never animate an event the simulation says did not happen. Ambient motion such as drying nets, a moored boat rocking or a lantern coming on can make a place feel lived in; movement that signals cargo, crossings, work or migration must follow real state. Text can give exact quantities, history or an accessible alternative, but should not be required to follow the action.

Build substantial, reusable game systems while preserving Societas's defining rules: geography and history shape societies; people learn from their own experiences and contact; the player changes physical conditions rather than directly controlling or teaching inhabitants; and the world can develop in more than one valid direction.

Start each sprint from the then-current `main` and record its source commit, Windows build and saves in the report. Use a quick focused check during iteration, then a matched performance run for sign-off. Keep the same save, camera, speed, preset and hardware for comparisons. A fresh benchmark world grows differently under different simulation code, so to compare view code alone, give both builds the same DLL and load one save. Report inherited stutter and any new cost separately; a fixed-step clip is evidence of visual readability, not smooth live play. Keep the 2 fps 1% low non-regression bar unless Connie explicitly changes it. Do not run a long benchmark for every edit.

Name a sprint's documents by the sprint, not a number: `sprints/sprint-name.md` for the brief or report, `sprints/sprint-name-plan.md` for a plan.
