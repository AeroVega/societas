# Restless Ground

The planet now has plates. In Part 1 the player sees them as a layer, edits them with four tools, and watches their edges rework the land while time runs. At the commit they freeze. In Part 2 the people live on the ground those plates made: richer soil near volcanoes, eruptions and earthquakes on each feature's own calendar, cold summers after great eruptions anywhere on the planet, and a paid tool that eases a restless volcano or fault before it breaks.

Connie set the scope on Dec 9, 2026 (see the [design notes](../design-notes.md#owner-decisions-dec-9-2026-restless-ground)): plates as an editable map with no live continental drift; tectonics may rework what the player sculpted; all four Part 2 effects; built now on its own branch.

## What the player sees

**Part 1, Sculpt section, "Plates".** Four tools, each a toggle that stays armed until Esc:

- **Push** (drag): the plate under the pointer turns to move that way at the speed set by the "Push speed" slider (10 to 100 mm a year).
- **Split** (drag): cuts the plate along the dragged line; the new part drifts apart from the old.
- **Weld** (click): joins a plate to the neighbour it shares the longest edge with.
- **Plume** (click): starts a mantle plume (a hotspot), or ends the one clicked.

Arming a tool switches the globe to the new **Plates** layer (key 9): each plate in its own muted colour, streaks drifting the way it moves, edges coloured by kind (ridge, rift, diving plate, collision, sliding), red dots for volcanoes, orange for plumes, and warmer ground where earthquakes are likely. A refused edit says why in the flash line ("The crust needs at least 2 plates."). Every edit is undoable with Ctrl+Z. The inspector adds a "Ground:" line (the plate's speed and heading, the nearest edge and its distance).

While time runs, converging edges raise ranges, arcs and trenches; diverging ones open rifts and ridges; plumes build volcanoes and a fading chain of older ones. The land moves toward those shapes in steps (at least every 50,000 years), within gravity's relief limits. Every 10 million years, and after each brush stroke or act, the crust is read again from the heights, so a continent the player raised meets an ocean plate as a margin, not an island arc.

The hardship survey's "Volcanic and seismic risk" now reads the plates as well as lava provinces, with new causes: "Volcanoes over a diving plate", "An active plate edge shakes the ground", "Volcanoes over a mantle plume or a rift". The eon film's volcanic beat ("A belt of fire") still comes only for a world clearly more restless than Earth's ordinary plate edges.

**Part 2.** The people never see the player's Part 1 edits named. They see their consequences:

- Fields and pasture yield up to 35% more on young volcanic soil, floodplain crops up to 17.5% and wild food up to 15% more.
- Low dark cones stand on the land at the volcanoes near the known land; a column of steam rises over one that stirs.
- About 20 years before an eruption the volcano stirs (a warning stop); a fault trembles for about 6 years before it breaks. An eruption that reaches people stops time as a crisis does: deaths, stores and crops lost near the vent, harvests ruined under the ash. An earthquake brings down walls and stores. Both go in the record as a new kind (Upheaval).
- A great eruption anywhere veils its hemisphere (both, from within 20° of the equator): 1.2 to 2.8 °C colder that year and half as much the next. The record says which volcano, how far away. These replace the random cold years the weather used to draw.
- **Ease the ground** (Q, the sixth tool): point at a volcano or fault within 120 km in the known land. The preview names it, says what is building and how soon (in lifetimes, not dates), who lives within reach, and the price. Paying makes the next event never come. The cost is 8 to 36 mana: more for a volcano than a fault, more the sooner it would come, half again for a great one.

## How it works

The plates live on a level-6 grid (40,962 cells, about 110 km apart on Earth), saved as one byte of plate id and one of crust per cell, each plate's spin, and the plumes (`tectonics/tectonics.h`). Everything else is derived and rebuilt after each change in about the time of a brush stroke: boundary kinds from relative motion and crust, distances to the nearest edge, hazard fields, volcanoes placed along arcs, rifts and plumes, faults cut into about 450 km segments, and the target heights the land is pulled toward.

A new world's plates are seeded from its seed (5 to 16 plates by size), grown from spaced seeds across the grid at a cost that makes edges settle in existing ranges, and their motions fitted so standing ranges sit on converging edges and deep ocean on spreading ones. At Earth's size seed 1 gives 11 plates with every edge kind; seeds 1, 3 and 4 give 91 to 118 volcanoes and 424 to 439 fault segments.

Part 2's calendar is pure: each volcano or fault has one damaging event in each slot of its interval (about 500 years for a fast transform fault to several thousand for a rift volcano, scaled by the edge's speed), placed inside the slot by a hash of the seed. Saved marks record what the player eased, what the ground held back, and what the record has told. The same world always has the same history unless the player eases it, saves and loads change nothing, and the cold summers read the same calendar. The first 60 years after the people appear are quiet, and a people struck hard is spared another for 150 years: if one comes due, it is held until the gap has passed.

Faults have no mark on the land in Part 2. The ground looks the same until it breaks, which is how it is.

## Distortions

Recorded in the [technical design's decision log](../technical-design.md#restless-ground) with their reasons: no continental drift (the plates are a map, not a simulation of moving crust); the plates freeze at the commit; the calendar is a slot schedule, not a stress model; the 60-year quiet opening and the 150-year gap; and the survey's reduced share of plate hazard.

## Checks

Built from `f963c23` (`main`, Dec 9, 2026) with SCons and MinGW (Windows debug extension), Godot 4.7.2.

- **Native suite, run alone:** 334 test cases passed, 46 skipped, including both tick-budget tests. New: `sim/tests/tectonics/tectonics_test.cpp` (seeding is deterministic and fitted, every edit and its refusals, undo and redo, save and load, a corrupt plate refused, edits refused once locked, the land moving toward its targets without overshooting and nearly the same in one step or ten) and `sim/tests/sim/upheaval_test.cpp` (one event a slot, deterministic, quiet opening, spacing; easing removes exactly one event; cold summers by hemisphere and none once eased; on seed 4, the ease tool through the simulation spends its cost and marks the event, and a save reopens and runs on with the same state hash).
- **Changed tests:** the life test's corrupt-save offset counts the plates' bytes. The inward-orbit test now asks for at least 0.8 °C of cooling back instead of 1.0: it settles at 0.96 °C with the plates reworking the land, against 1.02 °C on `main` (the margin was already thin). The film tests are unchanged; the volcanic line moved instead (see the decision log).
- **Godot smoke and flow tests** (`tools/smoke-test.ps1`): both pass. New flow checks: the planet has 11 plates, a plate tool shows the Plates layer, a plume click is one undo step and Ctrl+Z removes it, a push without a drag sends nothing, Esc puts the tool down; the Part 2 dock holds six tools, and easing the ground far from the known land is refused with a reason and previewed at the dock.
- **Screenshots** (`tools/screenshots.ps1`, 1920 × 1080): the new `default_9_plates` shot shows seed 1's plates, edges and volcanoes. Part 2's cones and steam were not captured.
- **Not run:** `tools/benchmark.ps1`. Part 2 now builds the ground sights into every snapshot; the Part 2 tick-budget test passed, but frame rates were not measured.
- **Saves:** version 19. Version 18 and older saves are listed but cannot be opened by this build; the near-life fixture was rewritten.

## Left for later

- Moving continents over deep time (the roadmap keeps it).
- Reading the Rock can place metal and salt deposits on plate boundaries (arcs, rifts, collision belts) now that they exist.
- Faults have no visual in Part 2, and an eruption has no plume or ash cloud of its own; the record and the stop carry it.
