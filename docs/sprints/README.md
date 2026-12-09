# Sprint documents

## Reports

- [Sprint 14: graphics believability](graphics-believability.md)

Four sprints extended Part 2 together and were merged into `main` on Dec 8, 2026, in this order. Each report records its own source commit, checks and captures; a note at the end of each says what changed when the four were merged.

- [A Living Town](a-living-town-report.md)
- [Rivers That Matter](rivers-that-matter-report.md)
- [Before the First Village](before-the-first-village.md)
- [Knowledge Travels](knowledge-travels.md)

Lasting decisions from these sprints are in the [technical design's decision log](../technical-design.md#decision-log) and the [design notes](../design-notes.md).

## Kickoffs

Each kickoff is a future agent's assignment, not a claim that the sprint has started. A kickoff defines the intended player experience, the code to read first, what to build, how to prove it and what to hand off. The agent should confirm against the then-current `main` where the project has moved and sharpen the details before changing behavior. Rename a kickoff to the sprint's brief or report (`sprints/sprint-name.md`) when work starts.

**Track A: rebuild Part 1 around how hard life will be.** Do these in order; each depends on the one before. The decisions are in the design notes under [Owner decisions](../design-notes.md#owner-decisions-dec-7-2026).

1. [The World's Hardships](the-worlds-hardships-kickoff.md): nine hardships in two families, the Ease, Steadiness and Time dials, the ripple and the detail view, replacing first-life odds and cradles.
2. [Where the Story Begins](where-the-story-begins-kickoff.md): the player's free choice of the first peoples' homeland, the food and water floor, the reach centred on it and higher rewards for harder starts.
3. [The Hard World's Film](the-hard-worlds-film-kickoff.md): an eon film that is Earth-like for a kind world and dwells on the hard features of a hard one.

**Track B: Part 2 and presentation.** These are independent of Track A and of each other; they can run in parallel.

- [A Believable Landscape](a-believable-landscape-kickoff.md): continuous rivers, quiet town badges in place of trouble rings, and foliage that stays readable farther out.
- [Reading the World](reading-the-world-kickoff.md): instruments that improve with use, wagers on forecasts to earn them, and a recap when you return.
- [Voices That Stay](voices-that-stay-kickoff.md): chronicle voices tied to a place and a role that recur while the place lasts.

## Next ideas

- [A visual pass and seasonal river fairs](visual-pass-and-river-fairs.md) (the first three are now the [A Believable Landscape](a-believable-landscape-kickoff.md) kickoff): continuous rivers, quiet town badges in place of trouble rings, foliage that stays readable farther out, and a yearly fair at a river landing to explore.
- [Engagement and retention](engagement-and-retention-ideas.md): a return recap, wagers on forecasts, instruments earned by reading well, player-chosen aspirations, Part 1 choices that pay off in Part 2, recurring place voices, shareable world cards and a historical scrubber.

## Shared direction for future sprints

**Design pillar: if it matters to the player, the world should show it.** Give each player-facing mechanic a visible consequence. Never animate an event the simulation says did not happen. Ambient motion such as drying nets, a moored boat rocking or a lantern coming on can make a place feel lived in; movement that signals cargo, crossings, work or migration must follow real state. Text can give exact quantities, history or an accessible alternative, but should not be required to follow the action.

Build substantial, reusable game systems while preserving Societas's defining rules: geography and history shape societies; people learn from their own experiences and contact; the player changes physical conditions rather than directly controlling or teaching inhabitants; and the world can develop in more than one valid direction.

Start each sprint from the then-current `main` and record its source commit, Windows build and saves in the report. Use a quick focused check during iteration, then a matched performance run for sign-off. Keep the same save, camera, speed, preset and hardware for comparisons. A fresh benchmark world grows differently under different simulation code, so to compare view code alone, give both builds the same DLL and load one save. Report inherited stutter and any new cost separately; a fixed-step clip is evidence of visual readability, not smooth live play. Keep the 2 fps 1% low non-regression bar unless Connie explicitly changes it. Do not run a long benchmark for every edit.

Name a sprint's documents by the sprint, not a number: `sprints/sprint-name.md` for the brief or report, `sprints/sprint-name-plan.md` for a plan.
