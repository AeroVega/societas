# Settlements and Waterfronts

The sprint starts from `770e68c` and incorporates the structure models and materials in PR #74 through `c5299af`. The player should be able to follow a village into a larger town, see which land it works, and reach its docks from its streets. The main regression risks are changes to seeded migrations and flood histories, missing waterfront models, and losing track of a place through save and load.

## Settlement decisions

A named home, the land it works, and the town it joins are distinct. A short land or river link can bring a smaller settled village into a town of the same people. The village stays in place and keeps its own name, households, goods, trade and works. Being a district appears on its map tooltip. If the centre loses town rank or the village grows into its own town, the affiliation ends. Save version 49 records affiliations. Earlier saves start with independent places and can form districts as time advances.

A crowded place can work an adjoining cell when its population can support more working land. Route costs, terrain, river crossing services and productivity govern which land makes sense. Towns and their districts can respond to moderate crowding by working more fields. Severe crowding can still send pioneers out, and independent villages keep looking to found offshoots. Towns planning a new settlement compare travel costs to candidate districts. People fleeing hunger retain the emergency relocation rules. A declining group releases its least productive fields. Where the population actually abandons a home, the existing ruin rules still apply.

## Waterfronts and structures

Land sites sample the exposed riverbanks and the shoreline toward wet neighbours in addition to inland candidates. A flood-adapted group keeps its uphill preference. Rows orient along the water and keep their terrain clearance checks. The regional built-up view shows real satellite districts, and outlying worked cells get field layout records. A larger field area no longer produces rows of homes around the centre.

Sea-route harbours use the terrain tile's unclamped heights, which the renderer uses to colour the shoreline. Placement searches from the settlement toward open water and checks alternate approaches where a river mouth blocks the quay. Coastal places with a continuing port role can have an idle harbour during a lull. The quay and pier share a deck height. A short boardwalk links the quay to dry ground, and the road follows a dry approach to the town with bridges at river crossings. River landing models use the actual channel geometry and remain at idle trade landings, with boats in motion and cargo transfer tied to activity.

The library has 191 structures after merging PR #74 from main. The live renderer uses suitable shelters, houses, market stalls, halls, smokehouses, shrines, watchtowers and cranes when their terrain, role or practices support them. Later buildings such as rail stations and hospitals require institutions or technologies the current simulation does not model.


## Verification

- The Windows extension built and the Godot 4.8 smoke test passed, including both mesh detail levels for the newly selected structures.
- Nine focused native settlement, migration and flood cases passed. Earlier runs exposed regressions in flood memory, crowd-driven migration and a seeded river-diversion history. The updated rules preserve emergency evacuation, independent village offshoots and the opening's siting behavior.
- The later portion of the native suite reported 468 passes and two failed corruption checks. Those checks were writing past their intended savestate sections because they measured offsets from the end of the file. Both passed after locating the same fields from the start of the appendix. A single uninterrupted full pass on the final revision was not recorded.
- Seed 1 reached year 650 and seed 22 reached year 1500. Both produced named districts. The river trade capture preserved route 556 and its land and river legs on save and reopen.
- The headless flow test reached Part 2 and passed the chronicle-opening check. It timed out after four minutes in the subsequent flow checks.
- The first coastal test save was below the supported save version. Later captures used seed 22 at year 1000. The first captures exposed offshore quays and bridges crossing coastal shallows. The shoreline work switched the probe from clamped model-fitting geometry to the elevation used by the terrain shader and added a river-mouth clearance check.
- In the matched coastal scene, the quay moved from an offshore site 5.05 km from the homes to a site 2.01 km from them, on the land beside the river mouth. The boathouse and warehouse rendered at the new site. That capture still exposed a gap between the quay and its approach.


## Quay connection follow-up

The quay faces down the local shoreline slope. The pier overlaps its edge and extends over water. The harbour layout checks both ends against the unclamped terrain. It starts the approach boardwalk at quay deck height, then tests alternate dry paths back to town before placing the road.

On the same seed 22 save, the follow-up capture showed the road and quay meeting and the pier extending over water. The capture driver verified that the approach starts at the quay and reaches the town, and that the pier tip lies over submerged terrain. Godot used Forward+ on Vulkan.

The full native suite passed with 470 cases and 62 diagnostic skips. The Godot smoke and flow suites both passed. The flow walkthrough had previously stalled on a planetwide river list. It now starts with reaches near the test society, waits for a fresh preview and bounds the search while retaining the original assertions. An intermediate retry exposed a GDScript line-break parse error in the updated check; the final run passed after correcting it.

### Waterfront screenshots

Both captures show the same port on the seed 22 save at year 1001. The camera follows the quay in each build.

| Before the waterfront fixes | After the waterfront fixes |
| --- | --- |
| ![Offshore quay at the end of a causeway](settlements-and-waterfronts/before.png) | ![Shoreline quay connected to the road and pier](settlements-and-waterfronts/after.png) |
