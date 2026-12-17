# A Genesis Worth Playing

First slice, Dec 17, 2026. Started from `4755bf4bdd64cf21c911377e38c961e680d82964`, matching local main and origin/main. Windows 11 Home build 26300, Ryzen 7 7800X3D, Radeon RX 9070 XT, Godot 4.8, MinGW template debug.

Connie chose to let the player act during the eons. The question for this slice is whether a player can recognize two consequences of shaping a world when they reach the first camps. One comes from moving rock, the other from deciding what survives nearby. Try the same planet twice with different choices, then follow the people through the first settlements.

## What to try

- In Sculpt, choose **Draw a range**. Drag through one plate. The stroke gives the direction of a great-circle cut through the whole starting plate. The split must leave each side at least 5% of the plate and at least eight cells. The two halves push toward the cut at the selected speed **each**. Their other edges change too. Run geological time and look for mountains where continental crust meets continental crust, or trenches and volcanoes where oceanic crust dives. Inspect the Plates layer and the survey. Undo reverses the plate motion and cut in one step. As with Push, it does not rewind accumulated uplift.
- Commit and watch **Life ashore**. A ring marks a possible refuge near the future first camps. Pick a lineage to shelter or leave it alone. Skip and jumping beyond this chapter pass up the opportunity. Replay is read-only. Inspect **Crops and herds** in Part 2. Load **Before the age of life** to start again.

## Rules and costs

The stamp uses the existing split and two pushes on a working copy. Each push starts at the cell on its side nearest the stroke midpoint. The new work is two linear searches over the plate grid per stamp. The usual boundary, uplift, seismic, soil and survey calculations run once. The stamp does not paint elevation or add a separate volcano rule. It is a shortcut for setting up convergence, not a claim that splitting a continent causes convergence.

The daylight capture revealed regularly spaced holes in a straight collision. A short sliding segment could mask the collision next to it, and a queued distance could round down on storage and fail its own stale-entry check. Continental uplift now has a separate same-plate distance pass from collisions, bounded to three existing 260 km widths. It queues the stored value, averages compression across one ring of neighbours and tapers height and speed with distance. The seeded rock texture also varies the speed of positive uplift without a downward pull by a factor of 0.35 to 1.65. This is an artistic approximation of uneven uplift that makes passes appear while the range is growing. These rules apply to ordinary plate edits too. The original distance calculation for the hazard map stays in place because changing its candidate order can move saved volcano IDs. No frame-time comparison was made.

The core already computes the entire opening at commit. It samples the first camps for a site with the most eligible categories (food plant, herd, fibre plant). It offers the best local fit in each, excluding kinds already wild there. The existing native threshold is 0.85. If nothing qualifies the film continues. The selected lineage gains one native range of 380 km, with the existing local fit threshold of 0.4 including floodplain effects. These are Living Resources game values. A refuge compresses survival and recolonization into one choice. No glaciation or extinction event is simulated. The homeland plant guarantee, band locations, knowledge, mana, start assessment and commit survey stay intact.

The lookup visits at most nine wild kinds per starting band. Choosing a lineage rebuilds the wild map once, like the spread power. No new per-season simulation runs. Save version 40 admits the range and refuge commands. The ordinary plate state, native ranges and milestone text carry the result. A pending offer is only available on the fresh film. Loading a committed save enters Part 2 as before.

## Verification

The Windows extension and native tests built. The final selection passed 77 tests (195,348 assertions) across tectonics, upheaval, eons, film, living resources, simulation, starts and hardships. It includes equivalence with manual pushes for boundaries, uplift targets, volcanic exposure, volcano cells and all nine survey scores, undo/redo and save/load, and a synthetic seam with no gaps within two cells of collision. Seeds 1 and 22 test taking and declining a refuge, actual wild availability at an opening camp, unchanged band locations and domestication, repeat protection, command replay and save round-trip. Tests used generated worlds and private tool saves.

Godot import and smoke passed. The walkthrough first failed to parse a multiline condition in the new test. After fixing it, the range input, cancellation, chapter choice, acknowledgement and read-only replay checks passed. The run was stopped after more than three minutes without progress at the later river preview search following the chronicles check. The complete walkthrough is inconclusive. The final uplift changes were verified with native tests and another rendered capture.

### Blank slate, seed 1

Run Godot with `--path game -- --film-shots=<absolute-output-directory> --world=genesis`. The first attempt showed the far side in darkness. The revised fixture holds the sun and camera still over a continent raised by eight brush dabs on a blank sea. The first daylight run exposed the gaps. A second showed a continuous belt, and the final run included the compression averaging and rock variation. The long straight range still has visibly angular flanks. These are live runs with slightly different stop times. The figures include all changes over geological time, including the other plate boundaries.

| Hardship score out of 100 | Just before the cut | After 4.03 million years |
|---|---:|---:|
| Scarce fertile land | 39.0 | 47.0 |
| Harsh or swinging climate | 16.0 | 12.3 |
| Isolation | 17.4 | 36.1 |
| Poor soil | 27.3 | 20.3 |
| Scarce salt | 61.6 | 56.1 |
| Floods | 13.5 | 22.0 |
| Droughts | 14.2 | 20.4 |
| Volcanic and seismic risk | 0.0 | 2.0 |
| Few good first homes | 29.9 | 35.9 |

The last run offered hot-country grain and hot-country fibre near 19 degrees north, 22 degrees west. The choice sheltered grain. The film recorded it at the handoff. Nothing forces the people to domesticate it. Local screenshots in `build/genesis/` are named `blank`, `before`, `range`, `after`, `refuge`, `sheltered` and `inheritance` (PNG).

## Second slice, Dec 17, 2026

### Try the same land twice

Draw a range on the blank-slate continent, run until the crest is snowy, then pause. Use **Erode land** and **Drift plates** in Sculpt. Undo both, then try drift first. The order matters because the water follows the slopes and coastline it finds. Look for which valleys still lead to the sea. Try **Open a rift** in place of the original range on a fresh continent. It cuts the same way and reverses both pushes. A running clock builds a rift or spreading ridge.

Under Planet, **Weather rock** takes up to half the carbon dioxide out of the air, down to 0.0001 bar. Its strength scales from zero to full as the liquid ocean share reaches 15%. **Release gas** doubles existing carbon dioxide up to 0.01 bar. Neither act can be undone. These are game limits. There is no separate mantle or rock carbon inventory. Run time for the air and ice to respond.

After Life ashore, **The last migration** pauses over the original wild herd whose range centre is closest to the homeland, if one exists. Open passage increases its radius by half. Close passage halves it. Leave it alone or skip to preserve the original reach. This approximates a passage by distance. It cannot trace a route around a mountain or across a land bridge. Habitat still filters the wild map. The chapter can change what people encounter before anyone domesticates an animal. Save version 41 records the new commands. The changed range and milestone persist. Replay gives no second choice.

### Terrain rules and limits

- Continental collision now spreads compression through four neighbour passes and varies the uplift with broad folds. The first daylight image below shows smoother flanks. A straight drag still tends to produce one long crest.
- Erosion builds fresh drainage from the current climate. Workers cut slopes with the square roots of discharge and drop. Cold, wet ground gets extra abrasion as a proxy for glacier action. The 35 m water and 100 m ice coefficients and 38% local drop cap set the strength of one pulse, with no assigned duration. A fixed upstream order routes sediment by cell area. Lakes and flat reaches retain more. Workers deposit at mouths up to 10 m above sea level and excess sediment leaves the model.
- Drift traces destinations back through five million years of each plate's rotation. Continental crust wins ownership ties against oceanic crust, then plate order settles ties. Higher terrain overrides at overlaps. Gaps get ocean floor 2,400 m below sea level within relief limits. Hotspots stay fixed. Repeated sampling can erase small islands or passes and does not conserve crust volume. Neither terrain act advances the clock. Undo stores changed heights and, for drift, both plate maps.
- The first two drift captures showed sawteeth along overlaps. Sampling neighbouring claims at terrain resolution and smoothing overlapping land for six passes reduced the steps. The final snowy flank still shows a regular scallop, especially in the migration close-up.

### Same-world check

The updated Genesis capture uses the same blank-slate recipe. All three right-hand columns are at 4.03 million years on the same paused world. Higher scores mean greater hardship.

| Hardship out of 100 | Before cut | Uplift | Then erosion | Then drift |
|---|---:|---:|---:|---:|
| Scarce fertile land | 39.0 | 48.0 | 48.1 | 48.7 |
| Harsh or swinging climate | 16.0 | 13.3 | 12.8 | 12.6 |
| Isolation | 17.4 | 41.6 | 40.0 | 39.2 |
| Poor soil | 27.3 | 25.2 | 22.4 | 20.9 |
| Scarce salt | 61.6 | 59.3 | 57.1 | 54.2 |
| Floods | 13.5 | 19.9 | 21.4 | 23.7 |
| Droughts | 14.2 | 19.4 | 20.8 | 21.3 |
| Volcanic and seismic risk | 0.0 | 1.8 | 1.3 | 2.5 |
| Few good first homes | 29.9 | 36.0 | 36.6 | 37.5 |

Local PNGs in `build/ages3/` include `before`, `after`, `eroded`, `drifted`, `refuge`, `sheltered`, `migration`, `passage` and `inheritance`. The sheltered plant was a starchy vine. The great grazer's reach grew from 1,092 to 1,637 km. The Vulkan run measured 86 ms for erosion and 89 ms for drift from command to snapshot. These are single observations including update overhead with native tests running concurrently. They cannot establish typical latency or a performance comparison.

Windows extension and tests built. The focused checks passed, then 97 native cases passed (404,769 assertions) across the previous selection plus drainage and fate. They cover deterministic terrain changes, erosion and deposition, undo/redo, save/load, opening a seam, changing carbon, the commit lock, and both directions of migration including wild availability and repeat protection. Godot headless smoke passed and the rendered sequence reached inheritance. The earlier walkthrough stall remains unresolved.

## Further work

Test with someone new. Can they anticipate what the cut will do at sea and on land? Do they find the sheltered lineage again without prompting? Track whether the same people domesticate it, trade for alternatives or leave it wild. Try an ice-age chapter where exposed shelves connect grazing grounds until the thaw, or a first landfall chapter where competing wet coasts seed different inland routes. A later extinction could test whether separated refuges protect a lineage. Continuous drift, smoother overlaps, plateau and inland-sea stamps, and comparing two saved surveys remain open.

### The Great Glaciation

The chapter searches the world's elevation for separate present-day land areas connected by seabed exposed by a 120 m fall in sea level. It offers the nearest suitable destination to the first camps where a herd already lives on the source shore, fits the destination climate, and is not already wild there. The player can help it cross or leave it alone. Crossing adds a native range on the far shore, recorded in the history and save. The range survives the return to the present shoreline and can affect what people encounter. The choice is skipped when no suitable crossing exists. Save version 42 records the new command. Skip, replay and loading an already committed save follow the existing eon choices.

The ice age and sea-level change are a historical approximation. The film marks the destination, but does not render a temporary lower shoreline or simulate ice sheets. Connectivity uses the terrain grid, so a narrow or shallow connection may disappear at that resolution. A wide area of exposed shelf is treated as passable without modelling travel time or ice cover. The herd's current-climate suitability stands in for its ability to survive after the thaw. The destination is selected before the refuge choice, so the refuge can occasionally introduce the same kind nearby first.

Native checks exercise a shallow strait, a deeper strait, already connected shores, both choices on seed 40, repeat protection, save and load, and replay. The selected eon, tectonics, living, save and film suite passed 56 cases and 181,143 assertions. The Windows extension built and Godot headless smoke passed. A rendered chapter capture is being checked separately.

#### Original design direction

The player should see an ice age expose a real shallow connection between land areas, then choose whether to help a wild lineage cross before the seas rise. After the thaw, its new range can affect what the first people encounter. The chapter should be offered only where an actual connection and suitable destination exist. A world without one should continue naturally.

The current migration choice changes a circular range's radius. It does not follow land or test crossings, so it cannot establish whether a herd crossed a particular land bridge. Detect connected components above the present sea level and compare them with connectivity at a lower ice-age sea level. Use the elevation grid and its neighbour links, with deterministic selection and a bounded search. Choose a wild lineage that can reach one end and has suitable habitat on the other. Add a native range at the destination when the player helps it cross. Restore the current shoreline for the first spring, retain the new range, and record the outcome in the history and save.

The choice needs a visible temporary shoreline and clear start and end markers. Verify a synthetic shallow strait, an always-connected shore, a strait too deep to expose, unsuitable habitat, decline and skip, save and load, and actual wild availability after the thaw. Confirm that the current homeland and existing ranges do not change when the chapter is declined. The magnitude of sea-level fall and cold-season habitat rules remain implementation choices to calibrate against the game's existing scales.

## Original sprint brief

Part of [the next level](the-next-level.md), Genesis track, assignment 13. Playtest finding 1.

## Vision

Part 1 should feel like holding a planet in your hands. The player draws a mountain range and watches the plates make it, floods a basin into an inland sea, runs a million years of rain over the land and sees valleys and deltas form, drifts a continent across the pole, sets an ice age going, and then, through the eons, still has chances to act: soften an ice age, cause or stop an extinction, decide which shores the first land life reaches. Everything the player does is real to the simulation and shapes how hard and how varied the people's world will be.

## When to start

Now. It touches Part 1 and the eons, which no other assignment changes. This is the largest assignment; split it into two sprints if the first slice shows it should be.

## Start from the current game

- `terrain/`: blank, seeded and template starts, the brushes (raise, lower, smooth, roughen, drag) and their relief limits.
- `tectonics/`: the plates as an editable map, the four edits (push, split, weld, plume), what plates derive, and the land's targets while Part 1's time runs. [Restless Ground](restless-ground.md).
- `fate.h`: the acts (icy comets, volcanic ages, the moon-forming impact), the runaways and their warnings.
- `hardships.h`, `start.h`: the survey and the start the player's edits move. [The World's Hardships](the-worlds-hardships.md), [Where the Story Begins](where-the-story-begins.md).
- `eon.h` and `eon_film.gd`: the eons from the commit to the tool users, as a film (`MilestoneKind`: first life, oxygen, life ashore, tool users). [The Hard World's Film](the-hard-worlds-film.md).
- `hud.gd` (Part 1's left panel and its five tabs), `commit_panel.gd`, `minimap_panel.gd`, `hardship_panel.gd`, `ripple.gd`.
- The design notes' "Shaping the young planet", "Acts instead of sliders", "Powers scale with the timescale", "Steering: nudge toward a living planet" and "Science: facts first, then distort".
- References: SimEarth (atmosphere, biomes and life the player steers), WorldBox (a palette of powers with immediate feedback), Universe Sandbox (physical acts with real consequences), World Machine and Gaea (erosion and stamps), Azgaar's Fantasy Map Generator (templates and regenerating part of a map). Study how they feel; do not copy their look or content.

## Build

Choose and build a coherent first slice from these, in this rough order:

- **Feature stamps.** Draw a mountain range, an island arc, a rift valley, an inland sea, a volcanic chain or a plateau. Each becomes the plate edit or act that would make it, so a stamp stays honest to the geology and the hardships respond.
- **Erosion over ages.** Run water and ice over the land while Part 1's time runs (or on demand), carving valleys, building deltas and plains, and wearing mountains, from the hydrology the game already has.
- **Drifting continents.** The roadmap's long-standing goal: plates that move while geological time runs, with the land following.
- **Climate acts.** Seed or melt ice caps, change the air's makeup by act (a volcanic age exists; add others), steer a warm current by shaping a strait.
- **An eon history the player can shape.** Turn the film into chapters with pauses where the player can still act at that era's scale: an ice age to soften, an extinction to cause or prevent, where life first comes ashore. [Living Resources](living-resources.md) decides where the wild ancestors of crops and herds live in one place, `living::place_ranges`, from the seed and climate; let these choices decide it instead (its report says how).
- **Compare worlds.** Keep two snapshots and compare their hardships side by side.
- **Feedback.** Every edit shows its effect on the hardships at once, as the ripple does today.

## Left to you

- Which slice to build first and how much; the order above is a suggestion.
- How stamps map to plate edits, and how much freedom a stamp has before it stops being honest.
- The erosion model and its cost; it must run on the worker pool and stay deterministic.
- Whether plate drift is real motion or an interpolation between edited states, and how saves and undo handle it.
- How an interactive eon chapter is presented without losing the film's sense of time.
- How Part 1's interface grows to hold the new tools without crowding: tool palettes, tabs, the hotbar from [Standard Controls](standard-controls.md).
- What the player can no longer change after each chapter, keeping the design notes' rule that powers shrink as time slows.

## Decision

- Connie confirmed limited acts during the eons on Dec 17, 2026.

## Scope and boundaries

Part 1 and the eons. Keep the commit's lock list honest: anything that changes after the commit must be listed. Part 2 must not name the player's Part 1 edits. Keep the habitability floor and the hardship survey working.

## Prove it

- A capture of a planet shaped with the new tools from a blank slate, and the same world's hardships before and after.
- A stamped range compared with a plate-made one: the same kind of ground, volcanoes and hardships.
- Erosion and drift: before and after captures, timing, determinism and save tests.
- An eon chapter played with one act, and its effect on the start.
- A playtest with someone new: does Part 1 feel powerful, and do they understand what they changed?

## Handoff

The slice built, each tool and its rule, the costs, the interface changes, captures, the playtest, and what remains for a second genesis sprint.
