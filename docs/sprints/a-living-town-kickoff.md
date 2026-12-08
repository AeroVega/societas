# Kickoff: A Living Town

## Vision

Make a town worth visiting and watching. The player should be able to follow goods from a working dock through the town and into storage, then see the town respond when a storm closes the crossing. Trade should stop at the shore; everyday life should continue, with activity shifting toward stores, workshops, homes and local work as the settlement draws on its reserves.

The town is a living part of the world's history, not a decorative harbor. Its visible activity must follow real simulation state. The central test is whether an unfamiliar viewer can understand what is moving, where it is going, and what changed after the storm without labels or tooltips.

## Start from evidence

Start from the then-current `main`. Record its source commit, Windows build and exact save files in the report. Do not duplicate Sprint 14's graphics cleanup, placement, scale, overlay or CI work from PR 28.

Before designing cues, inspect the current trade, storage and settlement snapshots and run the open-crossing walkthrough at year 418 and the storm-closed walkthrough at year 420 on the current build. Trace every proposed visual signal to state the simulation actually exposes. A stockpile decrease alone does not prove that imported grain was unloaded or that residents are drawing reserves because of the storm. Add narrow presentation-facing facts where the simulation already knows the cause; if it does not, extend the simulation only as far as needed to represent the real event. Never infer or animate cargo movement that did not happen.

## Build the town as a connected place

Create a coherent, reusable town kit at real scale: docks and landings, working and moored boats, cargo, workers, carriers and carts, roads, storehouses, workshops, homes and lived-in details. Use Blender MCP for authoring where it works, and keep editable sources, Godot exports and any repeatable fallback. Arrange assets to read at walking height while keeping the regional view clear. Reuse materials, instance repeated pieces and reduce detail with distance.

Connect the kit to the full supply story:

- Goods move only when the trade simulation sends them, and the visible cargo and carriers follow the route and destination actually recorded.
- Unloading, storage and local distribution read as distinct stages. If the current model has no supported fact for a stage, add a small, truthful state transition or omit that cue; do not fill the gap with a staged animation.
- When the sea route closes, the crossing goes quiet and incoming cargo stops. Boats may be moored or beached, but must not imply active trade.
- The town remains inhabited. Work can move toward verified local activity and reserve use, with houses and workshops providing a readable life beyond the dock.
- Recovery is visible when the route reopens and real trade resumes.

Use representative workers and vehicles rather than simulating individual biographies. Give each repeated motion a real trigger and a clear start and end. Keep ambient motion, such as a lantern or a drying net, separate from signals that imply economic activity.

## Scope and boundaries

Make the town materially richer and more legible as one connected settlement. Build enough asset variety and motion to make the dock, route into town, storehouse and ongoing neighborhood life feel like parts of one place.

Do not add a new economy, individual agents, or a global settlement-art rewrite. Do not turn ambient decoration into evidence of trade, storage drawdown or work. Any new simulation state must be narrow, necessary to show a genuine event, and traceable to the authoritative trade and settlement logic.

## Prove the experience

Capture a short silent sequence and matched views of the open crossing, the storm closure and the town during the closure. In Windows, let an uncoached viewer inspect them with labels and tooltips hidden. Ask the viewer to follow several goods from arrival through storage and local distribution, distinguish imported cargo from local supplies, and explain what changed after the storm. Record the viewer's observations separately from automated checks.

Check that:

- cargo, workers and vehicles follow real origins, destinations, quantities and route availability;
- no traffic crosses a closed route, and no scenery implies that an idle harbor is busy;
- town activity continues during closure and any reserve drawdown shown is supported by the simulation;
- placements meet the rendered shoreline and terrain, apparent scale stays stable across zoom, and repeated assets do not clutter the regional view;
- save/reopen preserves the state shown by the walkthrough;
- the matched performance run meets the existing 2 fps 1% low non-regression bar.

Use a quick focused check during iteration and a matched performance run for sign-off. Keep the save, camera, speed, preset and hardware the same as the baseline. Report inherited stutter separately from new cost. A fixed-step clip proves readability, not smooth live play.

## Handoff

Report the source commit, Windows build, saves and hardware; the facts each cue represents; any presentation-facing or simulation state added; the viewer's unprompted interpretation; checks and benchmark comparison; inherited issues, new costs and remaining limits. Include editable Blender sources and repeatable asset exports. State what should be carried into the next sprint without making later sprint work a dependency of this one.
