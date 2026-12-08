# The next four Societas sprints

These are four ambitious, ordered kickoff briefs, not assignments to launch in parallel. We discussed them as Sprints 14–17, but [PR 28](https://github.com/AeroVega/societas/pull/28) already uses Sprint 14 for graphics cleanup and faster checks. Keep the order below and assign numbers after that work lands. Each linked document is an individual kickoff prompt for a future coding agent.

## Shared direction

**Design pillar: If it matters to the player, the world should show it.** Give each player-facing mechanic a visible consequence. Never animate an event the simulation says did not happen. Ambient motion such as drying nets, a moored boat rocking or a lantern coming on can make a place feel lived in; movement that signals cargo, crossings, work or migration must follow real state. Text can give exact quantities, history or an accessible alternative, but should not be required to follow the action.

These sprints should build substantial, reusable game systems. Keep the work ambitious while preserving Societas's defining rules: geography and history shape societies; people learn from their own experiences and contact; the player changes physical conditions rather than directly controlling or teaching inhabitants; and the world can develop in more than one valid direction.

For each kickoff, start from the then-current `main` and record its source commit, Windows build and saves in the report. Do not duplicate Sprint 14's placement, scale, overlay or CI changes. Use a quick focused check during iteration, then a matched performance run for sign-off. Keep the same save, camera, speed, preset and hardware for comparisons. Report inherited stutter and any new cost separately; a fixed-step clip is evidence of visual readability, not smooth live play. Keep the existing 2 fps 1% low non-regression bar unless Connie explicitly changes it. Do not run a long benchmark for every edit.

## Ordered kickoff prompts

1. **[A Living Town](a-living-town-kickoff.md)** — Build a place worth exploring and make the true cargo journey from dock through town to storage, including the storm-driven shift in activity, unmistakable.
2. **[Rivers That Matter](rivers-that-matter-kickoff.md)** — Establish reusable navigation and trade-routing rules for a network of rivers, with real transfers where waterways stop being viable.
3. **[Before the First Village](before-the-first-village-kickoff.md)** — Build a substantial early survival loop around mobility versus settlement, with several geographic strategies and a village that becomes viable through lived conditions.
4. **[Knowledge Travels](knowledge-travels-kickoff.md)** — Build an ambitious cultural progression foundation linking practices, language, belief and political organization, shaped by geography, trade, history and conflict.

## How to use these files

Each kickoff is a future agent's assignment, not a claim that the sprint has started. The prompts define the intended player experience, known project constraints, work to investigate, success evidence and the handoff. A future agent should inspect then-current code and reports, confirm where the project has moved, and sharpen implementation details before changing behavior.

The prompts retain shared performance and truthfulness requirements here so that a change to those requirements has one source. The numbered sprint brief convention can be applied to each prompt once its eventual sprint number is known.
