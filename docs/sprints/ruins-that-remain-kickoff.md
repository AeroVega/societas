# Kickoff: Ruins That Remain

## Vision

When a people leaves a place, the place should keep the evidence. Sprint 8 built the first remembered place: an old village site on its bare ground, drawn as a ring of ruins and clickable for what it knows. Make that the start of a system. Ruins weather, fill with growth and sink into the land over decades and centuries; the paths, terraces and canal beds a people made outlast their houses; and a later people who settles nearby may reuse, avoid or build over what is there. A player pulling back over a region should be able to read, from the land alone, that someone lived here and roughly how long ago.

The [design notes](../design-notes.md#a-world-with-memory) set the rule: memory is causal, not decorative. Every ruin traces to a real abandonment or event in the simulation. Do not scatter old stones to make a map look old.

## When to start

Start after [Peoples You Can Tell Apart](peoples-you-can-tell-apart-kickoff.md) has landed on `main`, since a ruin should keep the look of the people who built it. The sprint also builds on [Far-View Scenery](far-view-scenery.md) so ruins read at regional distance.

## Start from the current game

Record the source commit, Windows build, seeds, saves and hardware. Read:

- `places_view.gd` (the old-village-site ring and the ruin items `overgrown_foundation`, `collapsed_wall` and `fallen_hearth`) and the comment at the start of the file; `society_view.gd` (the fallback footings).
- `game/assets/art/ruins/ruins.blend` and its export, and `scenery.gdshader` (`CLEARABLE`, how growth is cleared).
- `history.h`, `myths.h`, `fate.h` and `chronicles.h`: how a place's record, remembered events and abandonment are stored, what survives a people, and how the click-through gets its text.
- "A world with memory", "The first remembered place" and "Visual variation and historical layers" in the [design notes](../design-notes.md), and the technical design's entries for Sprint 8.
- [Peoples You Can Tell Apart](peoples-you-can-tell-apart-kickoff.md) for the look a ruin keeps.

**Begin by listing** every way the simulation currently ends a place (flood, raid, hunger, silting, moving a river, a trade route shifting, resettlement), what the record keeps of each, and how long it lasts. Then decide which become visible ruins, and which leave a different trace.

## Build

- **Age.** A ruin has stages by years since abandonment: raw and recent, weathered, overgrown, then a low shape under the ground. Stages come from elapsed years and biome. A wet forest reclaims quickly; a dry basin keeps its walls for centuries.
- **Material.** Timber rots, mud brick slumps, stone stays. Which stages a ruin passes through depends on what it was built from, tied to the materials the people used.
- **Cause.** The kind of ending leaves its own mark: scorch and breach after a raid; silt and a watermark after a flood; empty granaries after hunger; a dry landing after a river moves. Use only causes the simulation records.
- **What outlasts the town.** Roads and paths, terraces and canal or field-bank beds, harbours and landings persist and fade more slowly than houses. Where the simulation has them, they remain readable after the people leave.
- **Layers.** Where a later people settles on or near an older site, both show: new building beside old footings, or a new town on the old one. A site can carry several layers of use.
- **Click-through.** Extend the existing readout (the year, the dead and displaced, the people, the story) with age and what is left, and open the record as before.
- **Far readable.** At the regional zoom a ruin is a quiet mark, not a town. It must not be confused with a living place or with a trouble badge.
- **Storage.** Assess how much history each ruin needs and how many can be kept. Set a bound, and decide what the oldest, least important ones turn into (a faint trace, then nothing).

## Scope and boundaries

No random or decorative ruins. No per-person memory. Ruins do not give resources, score or a gameplay reward; they carry evidence and story. The player cannot place or remove them. Keep the existing save promises or bump the version explicitly and record it. Keep High at or above 60 fps at the 1% low with the simulation running (see the [shared direction](README.md#shared-direction-for-future-sprints)).

## Prove it

- Scripted histories for each ending cause that produce a ruin; confirm each looks like its cause, ages by the stages, and matches its record.
- A century-by-century ageing sequence for the same site in two biomes (wet and dry) and in two materials.
- A resettlement case: a later people near an older site, with both visible and the click-through correct.
- A check that every drawn ruin has a record entry and no ruin exists without one.
- Native tests for the ageing rule, determinism and save/reopen; storage and frame-time costs with many ruins in a large old world.
- A labels-off review: can a new player tell old from living, and say roughly when and why a place was left?

## Handoff

Report the source commit, Windows build, seeds, saves and hardware; the ways a place ends and which become ruins; the stages, materials and causes; what outlasts a town; the storage bound; captures and checks; costs; and what the faith, myth and disaster sprints can add to the same sites (a sacred ruin, a place remembered for a disaster).
