# Kickoff: No Visible Hexes

Part of [the next level](the-next-level.md), View track, assignment 4. Playtest finding 10.

## Vision

The player sees a landscape, not a board. Villages sit where people would build them: on a river bend, above a ford, in a sheltered bay. Borders flow with rivers and ridges. The player selects a place, not a tile. Nothing on the map betrays the hex grid the simulation runs on, as the design notes have required since the start ("No visible hexes").

## When to start

After [The Whole World Up Close](the-whole-world-up-close-kickoff.md) has landed, because both change how things are placed on the ground. Fields That Fit the Land depends on this sprint.

## Start from the current game

- `places_view.gd`: each village laid out round its cell's centre.
- `society_view.gd`: borders follow cell edges with one Chaikin smoothing pass (about line 1523), the territory wash (`SimCore.territory_wash`), the rings and badges, and what the pointer is over.
- `cartographic_territory.gdshader` and `cartographic_border.gdshader`.
- `globe.gdshader` (`selected_cell`, the highlighted hex) and `globe_cells.gdshader` (developer mode's raw cells, which should stay).
- The field parcels in `planet_surface.gdshaderinc` (`with_society`), set per cell.
- The core's grid: `hex_grid.h` (cells of about 28 km at the society's level), and the people's `Group::cell`.
- The data overlays (temperature, rainfall and the rest), which are sampled smoothly but can show cell steps close up.

## Build

- **Sites, not centres.** Give each settlement a site inside its cell, chosen deterministically from the land: water, slope, shelter, a crossing, the coast. The core owns the choice if the simulation needs it (travel, floods); otherwise the view does, from data the core gives. A place's site stays the same unless its history moves it (as the flood memory already moves villages uphill).
- **Smooth borders and washes.** Draw territory as a smooth field (a distance or influence field blended between cells) that follows rivers and ridges where they lie, with no 120-degree corners at any zoom.
- **Select places.** Clicking selects the nearest meaningful thing (a settlement, a river, a route, a people's land), never a cell. Remove the hex highlight outside developer mode.
- **Sub-cell variety.** Anything still set per cell (fields, ground cover, washes, overlays) blends across cell edges so no hexagon shows close up.
- **Developer mode keeps the cells**, for debugging.

## Left to you

- How sites are chosen and scored, and whether the simulation should read them (for example, whether a village on a river bend floods differently).
- How a smooth border should look: an inked line, a painted wash, a soft edge, and how it changes with zoom.
- What a click on empty land selects, if anything.
- Whether some hex traces are acceptable at orbit, where cells are smaller than a pixel.
- How far to go beyond the items above. Look at the map as a player would and remove whatever still reads as a grid.

## Scope and boundaries

Presentation and placement. Do not change the simulation grid or its rules; moving the simulation to a finer grid is out of scope. If site choice changes simulation results, it needs a save bump and determinism tests.

## Prove it

- Captures at regional and close zoom, before and after, of a crowded homeland, a border between two peoples and a coast, labelled so a reviewer can look for hexagons.
- A reviewer who does not know about the grid is shown the after captures and asked what the map is built on.
- Frame time of the new borders and washes on the planetwide save.
- Determinism tests for sites, if the core chooses them.

## Handoff

How sites are chosen, how borders and washes are drawn, what selection now picks, what still shows the grid and where, captures, and costs.
