# Kickoff: Peoples You Can Tell Apart

## Vision

Several peoples can share the map today, but at the regional zoom their towns look much alike. A player who pulls back should be able to see where one people ends and another begins from the land itself: the shape of the roofs, the colour of the walls and banners, the pattern of the fields, the style of the roads and defences. Two peoples who split from the same parent should look like cousins. Two that never met should look like strangers.

Identity must come from what a people has actually lived: its practices, beliefs, speech, way of deciding and materials, and the place it lives in. A player never picks a look. This is a roadmap item ("give peoples visual identities readable at the regional zoom") and one of the owner's accepted ideas.

## When to start

Start after [A Richer Landscape](a-richer-landscape.md) has landed on `main`. The sprint needs the far-view system for readability at distance and the richer ground for settlements to sit on. It is independent of the faith, omen and myth sprints that follow; leave a place for faith to show later without building one.

## Start from the current game

Record the source commit, Windows build, seeds, saves and hardware. Read:

- `culture.h`: the practices (granaries, canals, the plough, palisades, drying racks), the beliefs, the speech that parts with time and borrows through trade, how a people decides (bands, elders, chiefs), and the `stone` adaptation (made of stone, short of timber).
- `peoples.h` and `society.h`: how peoples split, share a parent and meet. Parent-and-daughter relationships are the source of family resemblance.
- `places_view.gd` and `society_view.gd`: how towns, harbours, fields, roads, walls and halls are chosen and drawn now; `settlement_cluster.gdshader` for the far form.
- `game/assets/art/buildings`, `walls`, `farm`, `harbour`, `ways` and `culture` (defences, seats, shrines, works), with their `.blend` sources, and the building references in `game/assets/inspiration`.
- The [Knowledge Travels report](reports/knowledge-travels.md) and `peoples_shots.gd`, which captures peoples apart and meeting.
- [Far-View Scenery](far-view-scenery.md): identity has to survive the far forms.

**Begin by auditing.** Capture the existing peoples in a long scripted history at close, middle and regional range and list what already differs between them and what does not.

## Build

- **A look derived from state.** Define a small, deterministic set of visual traits (roof and wall form, wall colour and material, banner and trim palette, field and road pattern, defence style) and derive each from simulation state: biome and climate, what timber, stone and fibre the land offers, the practices a people uses, and its ancestry. Trait names and inputs are written down so a future change can be traced.
- **Family resemblance.** A daughter people keeps most of its parent's look at first and drifts with time apart and its own changes. A people that adopts a practice from a neighbour takes on the matching visual detail, not the whole look.
- **Contact changes the look.** Borrowed words and practices along a trade route may bring visible borrowings (a roof style, a palette accent). A people can look like a blend, but a stranger people never looks the same as a neighbour by accident.
- **Readable at distance.** At the regional zoom, with labels off, a player can see which towns belong together. Use colour and silhouette as the main carriers; they must survive the far-view forms and the territory overlays. Respect colour-vision accessibility: identity cannot depend on hue alone.
- **A slot for faith.** Leave a clear way to add faith markers later (a shrine form, a trim motif), but add none now.
- **Reuse assets.** Build from the existing families with swaps of material, trim and parts; avoid a unique model for every combination, per the [design notes](../design-notes.md#visual-variation-and-historical-layers).

## Scope and boundaries

The player never chooses or edits a look. Do not add new gameplay, resources or religion. Do not add flags or colour pickers. Do not make two peoples differ for no simulated reason, and do not make a visual trait that implies a state the simulation does not hold (for example, defences on a people that has no palisades). Keep traits deterministic from state so a revisited place looks the same unless its history changed. Keep High at or above 60 fps at the 1% low with the simulation running (see the [shared direction](README.md#shared-direction-for-future-sprints)).

## Prove it

- A scripted multi-century history with at least four peoples, two sharing a parent, one isolated and one in heavy contact, captured at three zooms with labels off.
- A recognition test: shown unlabeled regional stills, can a new player group the towns by people, and does the grouping match the simulation's? Record observations separately.
- Check that two peoples with identical conditions look alike and that changing one input (a practice, a material) changes the matching trait and nothing unrelated.
- Check save/reopen determinism, far-view readability, colour-vision legibility (greyscale and a common colour-blindness filter), and the frame-time cost.

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the audit; each trait, its inputs and its assets; how inheritance and contact work; the captures and the recognition test; costs; and what faith, ruins and later peoples work should hook onto.
