# Sprint 10: A bigger hand

## Kickoff

Implement two local Part 2 powers and a focused landscape readability pass. The player may reshape a small area of ground or reveal a resource already supported by the world; neither power commands people or guarantees a response. The landscape itself must make terrain, land use and the player's physical changes readable at regional and close-up zoom.

Treat this brief as the sprint scope. Start by checking the current branch and commit, build status, and the final Sprint 8 and Sprint 9 reports. Sprint 8 is merged; Sprint 9 has a completed report and an open PR. Use the checked-out tree as the source of truth: do not assume a PR has merged or move branches. Record the baseline commit and any relevant difference from those reports in the sprint plan/report. If the current baseline lacks a behavior this sprint depends on, identify the smallest in-scope adjustment or an alternate demonstration before building on the assumption.

Read [Sprint 8's report](08-world-remembers/REPORT.md), [Sprint 9's report](09-peoples-in-motion/REPORT.md) and [Sprint 9's plan](09-peoples-in-motion-plan.md), then trace the current terrain, drainage, route, resource, history, Part 2 input and rendering contracts in code. Compare the Part 1 terrain brush with the current Part 2 tools. Keep simulation rules in the native simulation core, presentation in the view, and use snapshots/bindings consistent with the existing architecture. Follow the repository's sprint workflow and current branch instructions. Do not stop at a proposal: resolve implementation details within this scope, implement, verify, and leave a reviewable report and PR. Do not merge.

## What we want to prove

Part 1 makes the world and determines the opportunities it holds. Part 2 lets the player make smaller changes and watch what people do about them. Keep the existing rain, clear skies and river tools. Sprint 8 shows a place retaining evidence of a past event; Sprint 9 makes borders, trade and conflicts readable on the map. Sprint 10 should use the same map and history signals to show a player intervention and its consequences. Do not add a second tracker or bring persistent explanatory text back to Part 2.

## Tool 1: Raise or lower terrain

**Agreed:** A mountain pass and a flood refuge are two uses of one elevation brush, not two powers. It changes local ground height; the simulation determines effects on travel, drainage, settlement or land use through systems already present. People choose whether to respond.

- Raise and lower with the same tool. Charge for the magnitude of the actual change; more ground moved costs more mana. Area matters as well as depth or height. Use cell area times absolute elevation change as the starting cost measure. Equivalent edits split across several strokes must not cost less; raising and cutting cannot cancel each other to make either action free.
- Enforce a local-scale limit independent of mana. Choose footprint, elevation bounds and safeguards against repeated edits accumulating into continent-scale changes using the actual grid and brush behavior. Demonstrate both a useful pass and a refuge within those limits.
- Preview affected area, proposed shape and mana cost before commitment. Cancelled, unaffordable or invalid edits change neither terrain nor mana. Show a direct physical effect only when the game can predict it reliably; do not promise a cultural response.
- Demonstrate a notch through a ridge that makes crossing possible and higher ground near a floodplain that offers a safer building site if people choose it. The pass may reconnect trade or expose a route to competition; higher ground may offer refuge or shift water elsewhere. Preserve existing constraints; do not force settlement or guarantee a route.

## Tool 2: Reveal a resource

**Agreed:** Reveal what the planet already contains; do not create or place a resource wherever the player clicks. Part 1 terrain and geological conditions determine what can exist in Part 2. Revealing makes a deposit available to be discovered or used; it does not award it to a people, guarantee access, or create a trade route.

- Start with an existing trade good if the current model supports it. Salt is the first candidate; a dry basin is a candidate source only where existing world data supports that inference. Do not add a geology model for this sprint. Use existing data and, only if needed, a small deterministic eligibility rule. Make the reason for eligibility inspectable.
- Demonstrate a supported and an unsupported reveal attempt. An unsupported attempt cannot fabricate a deposit or spend mana. A supported reveal becomes legible on the map. Show subsequent discovery, use or trade only if it actually happens.
- An exposed deposit may remain unused because it is remote or disconnected. Do not add mining, metallurgy, inventory or an economy rewrite to guarantee a payoff. Decide and document whether revealing costs mana based on the existing tool economy and the player's ability to understand the cost.

## Landscape readability: a core deliverable

Connie's playtest feedback: the land looks flat, surface texture is sparse, and elevation changes are hard to identify. In Part 2 the player must be able to read the landscape itself, not rely on labels to tell hills from valleys or wild land from working land. This is part of Sprint 10, not optional polish.

- **Relief:** Make slopes, ridges, basins, cuts and raised ground visually distinct. Test restrained lighting, shading or texture against actual simulation relief. Make before/after elevation edits obvious from the same camera. Do not draw a hill where the simulation has a plain.
- **Biomes and vegetation:** Use recognizable surface patterns, textures and silhouettes as well as color. Make neighboring biomes and vegetation density discernible without a legend at the scales where the player uses the tools. Add close-up detail without cluttering the regional view.
- **Farming and animals:** Make cultivated land and animal presence visible where simulation state supports them. Prefer readable field patterns and simple pooled or instanced animal groups over bespoke assets or individually tracked animals. If the model exposes only a coarse signal such as herding activity, show only that; do not imply a species, head count or individual life the simulation does not track. Do not add ecology or livestock simulation to fill an art gap.
- **Performance:** Reuse assets and materials, vary detail by zoom, and cap dense scenes. Compare the same seed, camera, speed and settings before and after. Keep the established frame-time and simulation tick targets; report pre-existing shortfalls separately from regressions.

At a glance in the regional view, an uncoached player should be able to point to high and low ground and distinct land types. Up close, they should distinguish vegetation from cultivation and recognize supported animal activity. They should then point to the notch or higher ground they made and explain what physically changed without reading a panel. Capture like-for-like before and after views at both zoom levels.

## What the player should see

The landscape shows the act first: a notch in a ridge, higher ground by a floodplain or an exposed deposit. Later, the same map can show a real route opening, an eligible place used for settlement, or a site becoming busy. If Sprint 9's route motion is available in the baseline, use it to represent aggregate activity, not individual people. Use hover, click or keyboard focus for concise details, measured cost and reasons. Keep absence of a response distinct from missing evidence. Reuse the existing history record for meaningful consequences.

## Work sequence and acceptance checks

1. **Establish the baseline.** Record branch, commit, build and relevant existing performance results. Read the Sprint 8 and 9 reports. Identify the current terrain, drainage, route, resource, history and presentation contracts, plus the Part 1 brush behavior. Choose a reproducible seed or prepared save and confirm both proposed terrain uses are meaningful at the actual map scale.
2. **Make the land readable.** Capture a comparable baseline scene. Implement relief, land-type and supported land-use cues. Verify regional and close-up readability before layering the tools onto the view. Record assets or signals intentionally omitted because the simulation does not support them.
3. **Implement and prove the terrain brush.** Prove elevation, preview, mana and local bounds in native simulation tests. Verify accepted edits apply and charge once; cancelled or invalid edits do nothing; subdivision of equivalent edits does not reduce cost; repeated edits remain local. Test representative edges, derived-state updates, deterministic replay, and independent save/reopen. Demonstrate both uses, including a case where people decline the opportunity. Capture the cause and later response in the Windows build.
4. **Implement and prove resource reveal.** Use one resource and both eligibility cases. Verify availability comes from inherited world conditions, no unsupported site is created or charged, and supported deposits persist through save/reopen. Test discovery/access and downstream use when warranted, as well as valid no-use. Neither tool may bypass the other's rules or regress shipped weather, river, artifact, history or map behavior.
5. **Play, measure and report.** Reproduce each case from a known seed or prepared save. Run the current Windows build, native tests, smoke tests and established benchmarks. Compare regional and close-up frame times and simulation ticks against the recorded baseline. Capture before/after scenes at both zooms; provide a short walkthrough. Ask a player: “What did you change? What did people do, if anything? How could you tell?” Report who played and what they observed. Scripted evidence is not a human playtest.

## Scope and boundaries

Two physical tools plus a focused Part 2 landscape graphics pass. No continent-scale sculpting, resource creation from nothing, general terraforming, new ecology or economic system, UI overhaul or third power. The test is whether the world inherited from Part 1 still matters and whether the player can see a decision by its inhabitants rather than a scripted reward.

Use the repository's sprint convention for the implementation plan, phase log, technical/design records where required, report, captures and PR. The final report must state the baseline and final commits, exact checks and results, before/after performance, known limits, unresolved owner decisions, and playtest status. Do not describe scripted evidence as a playtest. Keep the edit scope of this kickoff prompt separate from the sprint implementation scope: the sprint agent may make the project changes needed to deliver this brief.
