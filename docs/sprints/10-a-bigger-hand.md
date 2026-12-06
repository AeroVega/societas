# Sprint 10 draft: A bigger hand

**Planning draft, not approved for implementation.** Revisit after Sprint 8 and Sprint 9 land and Connie has seen the results. Update the scope and verification against those builds before sending this to a coding agent. This document does not start work or change either earlier sprint.

## What we want to prove

Give the Part 2 player two more ways to change the conditions under which societies live, without commanding anyone. Part 1 makes the world and determines the opportunities it holds. Part 2 lets the player make smaller changes and watch what people do about them. Keep the existing rain, clear skies and river tools.

Sprint 8 aims to show a place retaining evidence of a past event. Sprint 9 aims to make borders, trade and conflicts readable on the map. If those results support it, Sprint 10 should use the same map and history signals to show a player intervention and its consequences. It should not introduce a second tracker or bring persistent explanatory text back to Part 2.

## Tool 1: Raise or lower terrain

**Agreed:** A mountain pass and a flood refuge are two uses of one elevation brush, not two powers. It changes local ground height; the simulation decides what that does to travel, drainage, settlement or land use through the systems already present. People choose whether to respond.

- Raise and lower with the same tool. Price both by the magnitude of the actual change; more ground moved costs more mana. Area matters as well as depth or height. A candidate measure is the sum of cell area times absolute elevation change. Test that doing an equivalent edit in several strokes does not cost less simply because it was subdivided. Do not let netting raises against cuts make either action free.
- Keep an independently enforced local-scale limit. Even a large mana reserve must not make Part 2 equivalent to continent sculpting. The exact footprint, elevation bounds and safeguards against repeated edits adding up to continental changes should be chosen after seeing the existing grid and tested against meaningful local uses.
- Preview the affected area, proposed shape and mana cost before commitment. If the player cancels, cannot afford the edit, or exceeds the limit, do not change terrain or spend mana. Show any direct physical effect the game can honestly predict without promising a cultural response.
- Test two uses of the same brush: a notch through a ridge that makes crossing possible, and higher ground near a floodplain that gives people a safer place to build if they choose. The first can reconnect trade or expose a route to competition. The second can offer a refuge or shift water elsewhere. Preserve existing choices and physical constraints; do not force settlers to use the land or guarantee a route.

## Tool 2: Reveal a resource

**Agreed:** Reveal what the planet already contains; do not create or place a resource wherever the player clicks. The terrain and geological conditions made in Part 1 should determine what can exist in Part 2. Revealing makes a deposit available to be discovered or used; it does not award it to a people, guarantee access, or create a trade route.

- Start with an existing trade good if the earlier sprints still support it. Salt is the first candidate; a dry basin is a candidate source where the game's geology supports it, not a mandate to add a new geology model. Use existing world data and a small deterministic eligibility rule if the current model needs one. Record why the site is eligible.
- Test the same reveal attempt in two worlds or locations: one supported by the inherited world conditions and one unsupported. An unsupported attempt must not fabricate a deposit or spend mana. A supported reveal should become legible on the map; show subsequent use and trade only if they actually happen.
- An exposed deposit can stay unused if it is too far away or there is no useful connection to people. That is a valid outcome. Do not add a mining industry, metallurgy, an inventory system or an economy rewrite to guarantee an apparent payoff.

## Landscape readability: a core deliverable

Connie's playtest feedback: the land looks flat, surface texture is sparse, and elevation changes are hard to identify. In Part 2 the player needs to read the landscape itself, not rely on labels to tell hills from valleys or wild land from working land. This is part of Sprint 10, not optional polish after the tools.

- **Relief:** Make slopes, ridges, basins, cuts and raised ground visually distinct. Test restrained lighting, shading or texture against the actual simulation relief, and make before/after elevation edits obvious from the same camera. Do not draw a hill where the simulation has a plain.
- **Biomes and vegetation:** Use recognizable surface patterns, textures and silhouettes as well as color. Make neighboring biomes and vegetation density discernible without a legend at the scales where the player uses the tools. Add close-up detail without filling the regional view with clutter.
- **Farming and animals:** Make cultivated land and animal presence visible where supported by simulation state. Prefer readable field patterns and simple, pooled or instanced animal groups over bespoke assets or individually tracked animals. If the current model exposes only a coarse signal such as herding activity, show only that; do not imply a species, head count or individual life the simulation does not track. Do not add an ecology or livestock simulation to fill an art gap.
- **Performance:** Reuse assets and materials, vary detail by zoom, and cap dense scenes. Compare the same seed, camera, speed and settings before and after. Keep the existing frame-time and simulation tick targets and report any existing or new shortfall.

At a glance in the regional view, an uncoached player should be able to point to high and low ground and distinct land types. Up close, they should be able to distinguish vegetation from cultivation and recognize supported animal activity. They should then be able to point to the notch or higher ground they made and explain what physically changed without reading a panel. Capture like-for-like before and after views at both zoom levels.

## What the player should see

The landscape shows the act first: a notch in the ridge, higher ground by a floodplain or an exposed deposit. Later, the same map can show a real route opening, an eligible place used for settlement, or a site becoming busy. If Sprint 9's motion is available, use it to represent aggregate activity, not individual people. Use hover, click or keyboard focus for concise details, measured cost and reasons. Keep the absence of a response distinct from missing evidence. Reuse the existing history record for meaningful consequences.

## Candidate phases and checks

1. **Baseline after Sprints 8 and 9.** Read their final reports; identify the working terrain, drainage, routing, resource, history and presentation contracts. Compare the existing Part 1 brush with what is safe to reuse in Part 2. Validate that the planned terrain edits are meaningful at the actual map scale before committing to both examples.
2. **Make the land readable.** Establish a comparable before/after scene, then prove elevation and land-use cues at regional and local zoom before building the terrain tool on top of them.
3. **Terrain brush and its two uses.** Prove the elevation change, preview, mana and local bounds in simulation tests first. Verify the same accepted edit cannot spend twice; canceled or invalid edits do nothing. Test subdivision of equivalent edits, representative edge cases, updates to the relevant derived state, deterministic replay and independent save/reopen. Capture the cause and later response in the Windows build, including a case where the people decline the opportunity.
4. **Resource reveal.** Use one resource and both eligibility cases. Verify that availability comes from the inherited world's conditions. Test discovery or access and downstream use when the simulation warrants it, no-use when it does not, and persistence after save/reopen. Test that neither tool bypasses the other's rules or regresses the existing weather, river, artifact or map features that have shipped.
5. **Play and review.** Reproduce each case from a known seed or prepared save. Verify existing Windows build, native tests and smoke tests. Compare close-up and regional frame times and simulation ticks before and after under the established budgets. Use a short capture and a simple player walkthrough. Ask: “What did you change? What did people do, if anything? How could you tell?” Report actual results and who played; scripted evidence is not a human playtest.

## Revisit before handoff

- Confirm what Sprint 8 can actually show about a changed place and what signals Sprint 9 exposes for routes, land use and ongoing conflict. If those sprints leave a gap that blocks the tool's main outcome, revise the demonstration rather than quietly broadening scope.
- Decide exact brush size, maximum elevation change, mana rate and safeguards; verify they leave both a practical pass and a refuge possible. Decide which consequences can be previewed reliably.
- Confirm the first resource and its eligibility evidence, and whether a separate mana price is needed for revealing it.
- Pin the implementation branch, committed baseline, plan and report paths and exact check commands once the prompt is finalized.

**Scope line:** Two physical tools plus a focused Part 2 landscape graphics pass. No continent-scale sculpting, resource creation from nothing, general terraforming, new ecology or economic system, UI overhaul or third power. The test is whether the world inherited from Part 1 still matters and whether the player can see a decision by its inhabitants rather than a scripted reward.
