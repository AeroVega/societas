# Sprint documents

## Reports

- [Sprint 14: graphics believability](graphics-believability.md)

Four sprints extended Part 2 together and were merged into `main` on Dec 8, 2026, in this order. Each report records its own source commit, checks and captures; a note at the end of each says what changed when the four were merged.

- [A Living Town](a-living-town-report.md)
- [Rivers That Matter](rivers-that-matter-report.md)
- [Before the First Village](before-the-first-village.md)
- [Knowledge Travels](knowledge-travels.md)

Lasting decisions from these sprints are in the [technical design's decision log](../technical-design.md#decision-log) and the [design notes](../design-notes.md).

## Next ideas

- [A visual pass and seasonal river fairs](visual-pass-and-river-fairs.md): continuous rivers, quiet town badges in place of trouble rings, foliage that stays readable farther out, and a yearly fair at a river landing to explore.
- [Engagement and retention](engagement-and-retention-ideas.md): a return recap, wagers on forecasts, instruments earned by reading well, player-chosen aspirations, Part 1 choices that pay off in Part 2, recurring place voices, shareable world cards and a historical scrubber.

## Shared direction for future sprints

**Design pillar: if it matters to the player, the world should show it.** Give each player-facing mechanic a visible consequence. Never animate an event the simulation says did not happen. Ambient motion such as drying nets, a moored boat rocking or a lantern coming on can make a place feel lived in; movement that signals cargo, crossings, work or migration must follow real state. Text can give exact quantities, history or an accessible alternative, but should not be required to follow the action.

Build substantial, reusable game systems while preserving Societas's defining rules: geography and history shape societies; people learn from their own experiences and contact; the player changes physical conditions rather than directly controlling or teaching inhabitants; and the world can develop in more than one valid direction.

Start each sprint from the then-current `main` and record its source commit, Windows build and saves in the report. Use a quick focused check during iteration, then a matched performance run for sign-off. Keep the same save, camera, speed, preset and hardware for comparisons. A fresh benchmark world grows differently under different simulation code, so to compare view code alone, give both builds the same DLL and load one save. Report inherited stutter and any new cost separately; a fixed-step clip is evidence of visual readability, not smooth live play. Keep the 2 fps 1% low non-regression bar unless Connie explicitly changes it. Do not run a long benchmark for every edit.

Name a sprint's documents by the sprint, not a number: `sprints/sprint-name.md` for the brief or report, `sprints/sprint-name-plan.md` for a plan.
