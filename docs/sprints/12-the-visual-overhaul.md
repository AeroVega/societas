# Sprint 12 draft: The Visual Overhaul

**Planning draft, not an implementation kickoff.** Revisit after Sprint 11 lands and inspect the current build before choosing the final scenes, assets and tests. Leave the Sprint 11 trade scope alone.

## The assignment

Spend the whole sprint on graphics. No new mechanics, powers, goods, or simulation systems. Earlier sprints add things worth looking at: inhabited landscapes, historical traces, settlements and borders, trade routes and boats. Sprint 12 gives all of that the visual detail and character to support the world we are building.

Sprint 10's graphics pass makes the terrain tools readable. Sprint 12 has a broader art brief. Make mountains, forests, farms, roads, villages, ports and abandoned places look like they belong in the same world, while looking distinct from one another. Give players a reason to zoom in and stay there even when there is nothing urgent to do.

## Scenery adds life; signals tell the truth

**Don't shy away from decoration.** Not every visible thing has to be an entity the simulation tracks. Ropes, baskets and boats rocking at a dock can make a harbor feel lived in. Stacked stone walls and lightly worn footpaths can make a mountain village feel like somewhere people have lived. Use materials, silhouettes, props, texture and restrained ambient motion to give existing places their own character.

**Anything that looks like gameplay information has to be accurate.** A moored boat can be scenery. Boats moving along a trade route must mean trade is actually happening. An incidental footpath must not have the same treatment as an active trade road. A decorative old wall must not look like a selectable historical artifact. A smoke wisp from a hearth must not read as an active disaster. A closed route, idle harbor or abandoned place must not imply simulated activity through decorative motion.

Give the two kinds of visuals distinct shapes, motion, placement or interaction cues. Don't rely on a tooltip to correct a misleading picture. Where the simulation does not support a distinction, show atmosphere without implying a resource, trade flow, danger or historical cause.

## Candidate phases

1. **Establish the art direction and baseline.** Use one existing world with a varied landscape, a working settlement, a harbor or trade route and a historical trace. Capture matched distant, regional and close-up views. Agree on the visual cues for playable state versus scenery before making assets. Record existing frame times and leave the underlying simulation unchanged.
2. **Make the landscape worth looking at.** At distance, make mountains, forests and coasts distinct. Regionally, make farms, roads, ports and patterns of land use feel like part of the terrain. Up close, use texture and reusable asset variations for a richer, coherent look. Build on the terrain readability established in Sprint 10 rather than redoing its tools.
3. **Give places character and motion.** Show a working village, a busy harbor and an abandoned site in ways that feel different even before labels appear. Add ample scenery where it improves the view, and bind the actual signals for trade, habitation, hazards and history to the state the game already has. Let settled and abandoned versions of the same place tell different stories. Keep persistent text out of the way.
4. **Verify in motion and across zoom levels.** Make matched before-and-after captures: same world, seed, camera, simulation state, settings and time speed. Include a short moving capture, not just stills. Compare a busy route with a closed one and a living settlement with an abandoned one. Check that the richer scene reads correctly in the Windows build and still meets the project's frame-time goals. Reuse meshes and materials, pool or instance repeated detail, and taper detail by zoom where it saves cost without flattening the view.

## How we will know it worked

Without a panel, a player can say what kind of place they are looking at, how it is being used, and what visibly changed over time. They can tell a boat that is part of the scenery from actual trade. They enjoy looking closer even when there is no decision to make. Record what a player actually notices if a playtest is available; do not substitute a scripted capture for a human result.

Measure before and after at representative regional and close-up zooms, including a dense active scene. Report hardware, settings, 1% low fps and simulation tick time. Test that established trade, history, terrain and save/reopen behavior still work. Report the exact baseline and final commits, and separate any pre-existing performance shortfall from a regression.

**Scope boundary:** Art, assets, lighting, animation, rendering and presentation of existing state. No new mechanics or simulated entities to justify artwork, no economy rebalance and no new player controls beyond what the presentation work actually needs. Finalize the exact scenes, project commands and branch after Sprint 11.
