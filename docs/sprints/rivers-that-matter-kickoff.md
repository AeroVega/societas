# Kickoff: Rivers That Matter

## Vision

Make rivers shape the lived geography of the world. The player should be able to trace a navigable route from high ground toward the sea, anticipate where boats can travel or must stop, and see settlements exchange goods by water when river transport is viable. When a river route fails, cargo may transfer to a real land route; it must never teleport past an impassable reach.

This sprint should establish reusable river navigation and routing rules for a network of rivers and settlements, not a one-off showcase corridor. Geography must decide which waterways support travel and how river transport combines with existing land and sea trade.

## Start from the current systems

Start from the then-current `main`. Record its source commit, Windows build and saves in the report. Do not duplicate Sprint 14's graphics cleanup, placement, scale, overlay or CI work from PR 28.

Read the hydrology and trade implementations, their snapshots and current tests before changing behavior. Map the hydrology's river and catchment data to what navigation and trade can reliably know. Rivers are currently computed from drainage and runoff, while trade routes already use land and sea costs. Reuse those authoritative systems and preserve the boundary between the simulation core, bindings and Godot presentation.

Define what makes a reach navigable from supported geography: slope, flow, depth or the smallest additional channel facts the model can defend. Width alone must not grant passage. If the present hydrology cannot distinguish a navigable reach from a shallow crossing, add the minimum reusable data and rule needed to do so, and explain its limits.

## Build a reusable river network

Develop a route model that can handle multiple rivers, branches, junctions, lakes and settlement connections without hand-authored route exceptions. River data should support both the rendered watercourse and the travel network, so what the player sees agrees with what boats and goods can use.

Integrate river travel with existing trade:

- Known settlements can connect by water when a continuous navigable route and suitable boats exist.
- Route choice accounts for river travel costs and the existing overland and sea network. Test that geography can make a river route preferable, inferior or unavailable.
- A landing or portage is a transfer opportunity only when the simulation establishes a viable connection to an existing land route. It is not automatically a new trade hub.
- Cargo and boats follow valid river segments and real route traffic. Blocked or dry reaches cannot carry boats.
- Narrow reaches, rapids or shallow crossings can stop navigation even when river water is visible. Wider, slower reaches must not be assumed navigable without the supporting rule.
- Changes to terrain or the river course update water rendering, passage, crossings and trade routing together. Save and reopen must preserve the same result.

Author a coherent asset set for boats, landings and transfers, and show current, banks and changing shallows through the world itself. Use Blender MCP where it works; keep editable sources and repeatable exports. Keep visuals subordinate to the route facts: no bridge or ferry should appear where the world has none.

## Scope and boundaries

Make the routing and navigation model reusable across the planet's river network, while keeping the visual treatment focused enough to stay readable at regional and close-up scales. This is a substantial expansion of existing geography and trade, not a new shipping economy.

Leave global hydrology, exploration, discovery systems and new settlement economies out. Do not let a route be navigable because it was selected by a test or authored for a screenshot. Avoid adding player controls for managing shipping unless the existing indirect world-shaping model requires a small inspection affordance; the player acts through geography, not orders to crews.

## Prove the network

Build repeatable scenarios for an open navigable route, a blocked reach with a viable land connection, and a blocked reach without one. Include more than one river and more than one settlement so the tests exercise general routing rather than a corridor exception. Also test a terrain or river edit and a save/reopen cycle.

With labels and tooltips off, ask a player to follow a boat upriver, predict where it stops, identify a transfer, and tell when changed geography alters the route. Record what the player inferred separately from automated checks.

Check that:

- every active water route corresponds to a continuous supported navigable path;
- dry, shallow or otherwise impassable reaches stop boats and trade by water;
- land transfers use an existing viable route, and blocked routes do not imply bridges, ferries or hubs;
- river rendering, terrain edits, crossings, trade and saves agree;
- repeated network calculation stays within the simulation budget and matched frame-time comparison meets the existing 2 fps 1% low non-regression bar.

Use a quick focused check during iteration and a matched performance run for sign-off, holding save, camera, speed, preset and hardware constant. Report inherited stutter separately from new cost. A fixed-step clip is evidence of readability, not smooth live play.

## Handoff

Report the source commit, Windows build, saves and hardware; the navigation rule and its supporting data; how river paths combine with land and sea trade; scenario and save/reopen results; the labels-off playtest; checks, benchmark comparison, inherited issues and remaining limits. Call out any cases where the world lacks enough information to determine passage rather than silently guessing.
