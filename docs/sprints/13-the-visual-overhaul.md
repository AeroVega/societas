# Sprint 13: The Visual Overhaul

## Kickoff

Spend the whole sprint on graphics, as "The assignment" below describes. No new mechanics, powers, goods or simulation systems.

Treat the sections below as the sprint scope. "Scenery adds life; signals tell the truth" is binding. "Phases" is the intended shape; choose the exact scenes, assets and techniques within it. Do not stop at a proposal: implement, verify, and leave a reviewable plan, report and PR. Do not merge.

**Start from the merged baseline.** Create `t3/sprint-13-visual-overhaul` from `main` once Sprint 12 (hardening) is merged. Before you start, check both gates and stop if either fails:

1. `git log main --oneline | grep "Sprint 12"` shows Sprint 12's merge commit.
2. `docs/sprints/README.md` marks Sprint 12 as merged, not "PR open", and Sprint 12's report records the four owner decisions of Dec 7 as built, or names each one that was deferred and why.

If either gate fails, stop and say so. Sprint 12 sets the frame budget this sprint spends, and its walkthrough saves are the scenes this sprint uses, so don't build on an unmerged branch or on saves from before the Dec 7 decisions. Never implement on `main`. Write the phased plan to `docs/sprints/13-the-visual-overhaul-plan.md` and the handoff to `docs/sprints/13-the-visual-overhaul/REPORT.md`. Follow the sprint workflow in `docs/sprints/README.md`: the plan, the report and the row for this sprint's status.

**Verify the baseline before building on it.** Record the commit, the build status and the native test results. Then:

- **Frame time.** Read Sprint 12's report for the frame-time position it reached: windowed 1% lows in Part 1 and Part 2, the strict native budget, and what it left. Measure the baseline yourself with `tools/benchmark.ps1` (Part 2: `-Part2Only -Part2Save` on a year-510 save of the default world) before adding anything. The target is 60 fps 1% lows at 2560×1440 (`docs/technical-design.md`). The bar for this sprint is non-regression: no segment of the Part 1 or Part 2 benchmark may drop more than 2 fps below Sprint 12's final commit. Report every segment still below 60 fps and its cause, separately from any shortfall Sprint 12 left. Reaching 60 fps at every segment is not required here. Name any simulation-side cause (the snapshot at slow speeds, the trade layer's route fetch, the continent map's tint) as a finding for a later sprint; this sprint fixes only presentation costs.
- **What is drawn today.** Read `docs/graphics-pipeline.md`, Sprint 10's report (relief, contours, cover patterns, fields and herds) and Sprint 11's (routes by good, boats, settlement levels, the continent map). Read the shaders in `game/assets/shaders/` (notably `planet_surface.gdshaderinc`, `region.gdshader`, `settlement_cluster.gdshader`, `trade_route.gdshader`) and the views in `game/scripts/society_view.gd`, `trade_view.gd` and `region_view.gd`. Find which signals already carry game state: the boats, the route lines and their traffic dots, settlement levels, the old village sites, war ground and the hatching on shared land. They must stay true (see the binding section).
- **The scenes.** Use the default world (seed 1) and the walkthrough saves the earlier sprints' tools write: `tools/the-trade-overhaul.ps1` (before boats, the open crossing, storms: a harbour and a closed route), `tools/peoples-in-motion.ps1` (year 510: two peoples, borders, a war), `tools/world-remembers.ps1` (an old village site and a moved river), and `tools/a-bigger-hand.ps1` (reshaped land). Saves from before Sprint 12's save-version bump won't load; the tools rewrite them. The capture drivers in `game/scripts/*_shots.gd` take matched views; extend one, or add one, for this sprint's scenes.

**Assets and Blender.** The owner runs Blender with an MCP add-on listening on `localhost:9876`. Check for Blender tools once at the start (one cheap call, such as `get_objects_summary`) and record the result in the plan. If they are available, use them to model the meshes and materials. Keep each `.blend` source beside its export, export `.glb` into `game/assets/art/`, and import it into Godot. Both file types are in Git LFS (`.gitattributes`); run `git lfs install` once. If the tools are missing, don't stop: build the meshes procedurally in code or shaders, record the fallback and its effect on the asset list in the report, and continue. Registering the server is a follow-up for the owner, not a blocker. Draw repeated props with instancing (`MultiMesh`, as the settlements do). Record each asset's source and licence in the report: made in Blender this sprint, or a named, licence-compatible source.

**Asset floor.** Produce at least 12 asset families, with 3 variants each (about 36 meshes). The count is a floor for this sprint and will grow in later sprints. Families, in the plan's first asset section:

- trees: conifer, broadleaf, scrub or palm;
- crop field patch;
- livestock pen;
- farmstead hut, hall, granary, port warehouse;
- rowing boat, sailing hull, moored boat;
- rope coil, basket, dock post;
- track segment, paved road segment, bridge;
- stone wall segment, drystone terrace step;
- three boulder types;
- abandoned ruins (collapsed wall, overgrown foundation).

Variants carry a purpose the captures can check: settled, worn and abandoned for buildings; young, mature and old for trees; ripe, fallow and harvested for fields.

**Biomes come from materials, not new meshes.** Use one mesh per variant and swap palettes or materials per biome. Name the biomes exactly as Sprint 12's biome rule (`classify_biome`) defines them; don't invent a new classification. Each family's plan entry lists the biomes it appears in, so a palm has no boreal variant. Build a biome-specific mesh only where the silhouette must change.

**Triangle caps.** The plan sets these caps for LOD0 and lower detail, then measures and tunes them; the report records the measured numbers.

| Family | LOD0 cap | Lower LOD |
|---|---|---|
| Tree | 3,000 | 800, then billboard beyond regional zoom |
| Building | 4,000 | 1,000 |
| Boat | 5,000 | 1,500 |
| Prop (rope, basket, crate, post) | 800 | 200 |
| Rock or boulder | 800 | 200 |
| Wall or road segment | 400 | 100 |

LOD bands match the three zooms the sprint measures: distant, regional and close-up.

**Each asset family in its own commit,** containing its `.blend` source, its `.glb` exports, its variants and its material palettes, so a look can be reviewed or reverted on its own. Keep an asset family's commit separate from the scene commit that first uses it. Keep simulation state and rules unchanged. A visual change that needs new state isn't in scope; record it for a later sprint.

**The report** must state the baseline and final commits; the checks actually run and their results; matched before-and-after captures (stills and at least one short moving capture); frame times before and after at the regional and close-up zooms, including a dense active scene, with hardware and settings; each phase's status; the cues chosen to tell signals from scenery; known limits; unresolved owner decisions; and playtest status. Do not describe scripted evidence as a playtest. Record what a player actually noticed only if a playtest happened.

## The assignment

Spend the whole sprint on graphics. No new mechanics, powers, goods, or simulation systems. Earlier sprints add things worth looking at: inhabited landscapes, historical traces, settlements and borders, trade routes and boats. Sprint 13 gives all of that the visual detail and character to support the world we are building.

Sprint 10's graphics pass makes the terrain tools readable. Sprint 13 has a broader art brief. Make mountains, forests, farms, roads, villages, ports and abandoned places look like they belong in the same world, while looking distinct from one another. Give players a reason to zoom in and stay there even when there is nothing urgent to do.

## Scenery adds life; signals tell the truth

**Don't shy away from decoration.** Not every visible thing has to be an entity the simulation tracks. Ropes, baskets and boats rocking at a dock can make a harbor feel lived in. Stacked stone walls and lightly worn footpaths can make a mountain village feel like somewhere people have lived. Use materials, silhouettes, props, texture and restrained ambient motion to give existing places their own character.

**Anything that looks like gameplay information has to be accurate.** A moored boat can be scenery. Boats moving along a trade route must mean trade is actually happening. An incidental footpath must not have the same treatment as an active trade road. A decorative old wall must not look like a selectable historical artifact. A smoke wisp from a hearth must not read as an active disaster. A closed route, idle harbor or abandoned place must not imply simulated activity through decorative motion.

Give the two kinds of visuals distinct shapes, motion, placement or interaction cues. Don't rely on a tooltip to correct a misleading picture. Where the simulation does not support a distinction, show atmosphere without implying a resource, trade flow, danger or historical cause.

## Phases

1. **Establish the art direction and baseline.** Use one existing world with a varied landscape, a working settlement, a harbor or trade route and a historical trace. Capture matched distant, regional and close-up views. Decide the visual cues for playable state versus scenery before making assets, and record them in the plan as a table with these columns: signal, scenery counterpart, shape, motion, placement, and what the cue must not imply. The agent chooses the cues; the owner reviews the table after the sprint, and the report lists any cue the owner rejects. Record existing frame times and leave the underlying simulation unchanged.
2. **Make the landscape worth looking at.** At distance, make mountains, forests and coasts distinct. Regionally, make farms, roads, ports and patterns of land use feel like part of the terrain. Up close, use texture and reusable asset variations for a richer, coherent look. Build on the terrain readability established in Sprint 10 rather than redoing its tools.
3. **Give places character and motion.** Show a working village, a busy harbor and an abandoned site in ways that feel different even before labels appear. Sprint 11's settlement levels (farmstead to town) and boats are the state to build on. Add ample scenery where it improves the view, and bind the actual signals for trade, habitation, hazards and history to the state the game already has. Let settled and abandoned versions of the same place tell different stories. Keep persistent text out of the way.
4. **Verify in motion and across zoom levels.** Make matched before-and-after captures: same world, seed, camera, simulation state, settings and time speed. Include a short moving capture, not just stills: 10 to 15 seconds for each pair (a busy route and a closed one, a living settlement and an abandoned one), recorded at a fixed simulation step so runs produce identical frames regardless of frame rate. Encode an MP4 if `ffmpeg` is available, and add `*.mp4` to Git LFS in `.gitattributes` in the sprint's first commit. Otherwise store a PNG sequence, which is already tracked by LFS. Store captures under `docs/sprints/13-the-visual-overhaul/captures/`, with the scene and settings in each filename. Compare a busy route with a closed one and a living settlement with an abandoned one. Check that the richer scene reads correctly in the Windows build and meets the non-regression bar above. Reuse meshes and materials, pool or instance repeated detail, and taper detail by zoom where it saves cost without flattening the view.

## How we will know it worked

Without a panel, a player can say what kind of place they are looking at, how it is being used, and what visibly changed over time. They can tell a boat that is part of the scenery from actual trade. They enjoy looking closer even when there is no decision to make. Playtest status defaults to "not played". Record what a player actually notices only if a person played the build; do not substitute a scripted capture for a human result. Track the owner's playtest as a follow-up in `docs/sprints/README.md`.

Measure before and after at representative regional and close-up zooms, including a dense active scene. Report hardware, settings, 1% low fps and simulation tick time. Test that established trade, history, terrain and save/reopen behavior still work. Report the exact baseline and final commits, and separate any pre-existing performance shortfall from a regression.

**Scope boundary:** Art, assets, lighting, animation, rendering and presentation of existing state. No new mechanics or simulated entities to justify artwork, no economy rebalance and no new player controls beyond what the presentation work actually needs. Rendering bugs Sprint 12 deferred are Sprint 12's report's to name; fix one here only where this sprint's work touches it, and say so.
