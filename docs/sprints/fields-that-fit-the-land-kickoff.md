# Kickoff: Fields That Fit the Land

Part of [the next level](the-next-level.md), Settlements track, assignment 6. Playtest finding 9.

## Vision

From the air, a farming people's land looks farmed: long strips running back from a river, terraces stepping up a hillside, flooded paddies on a wet plain, hedged plots, orchards, pasture behind fences, fallow in rotation. The pattern follows slope, water, paths and the people's ways, so a river people's land and a hill people's land look different at a glance. Close up, crops grow, ripen and are cut with the seasons.

## When to start

After [No Visible Hexes](no-visible-hexes-kickoff.md) (where things sit inside a cell) and [Towns and Cities](towns-and-cities-kickoff.md) (a settlement's footprint) have landed.

## Start from the current game

- `planet_surface.gdshaderinc`, `with_society` (about lines 120 to 200): fields painted as parcels of about 2.4 by 1.5 km on a hashed square grid round each village, with crop tone by season, furrows and a far tone; `pstyle`, the people's field style.
- Texture G (`fetch_g`, `fetch_herds`): each cell's fields, crops, soil water, floods and herds from the core.
- `places_view.gd`: `_field_grid` (about line 1290) lays out field models in a square grid round a village; field walls and terrace steps.
- `game/assets/art/farm/`, `walls/`, and the Blender workflow in [the graphics pipeline](../graphics-pipeline.md).
- `people_look.gd` and `look.h`: a people's field style.
- `culture.h`: canals and the plough, which should change the fields.
- The playtest's finding: the look is wrong both painted and in 3D.

## Build

- **References first.** Collect aerial photographs of traditional farmland in several climates and cultures (European strips and bocage, Asian terraces and paddies, Andean terraces, the Nile valley, African and Mesoamerican fields). Ask Connie what looks most wrong today and agree a direction with captures before rebuilding.
- **Fields laid out by the land.** Replace the square grids with a layout that subdivides the land along contours, rivers, paths and the settlement's footprint. Strips run perpendicular to a river or road; terraces follow contours on slopes; paddies sit on wet flats. Deterministic for a place, so it is the same on every visit.
- **Crops by climate and people.** Choose a small set of crop looks by climate and way of life: cereals, wet rice, tubers, orchards, pasture. If [Living Resources](living-resources-kickoff.md) has landed, read its crops.
- **One look at every distance.** The painted fields far out and the 3D fields close in must agree, so the transition shows no change of pattern.
- **Practices show.** Canals add channels between fields; the plough lengthens strips; terraces appear where a people farms slopes.
- **Seasons.** Ploughed earth, green growth, ripening, harvest and stubble follow the simulation's season.

## Left to you

- The art direction, from the references and Connie's answer.
- The layout technique (a plot-subdivision pass, a Voronoi split, shapes grown along paths) and where it runs: in the core, on a worker thread in the view, or in the shader.
- How many crop and field kinds, and which models to build in Blender.
- How pasture, herds and fences fit in, and how fallow rotation shows.
- Whether fields should take up the share of land the simulation says is farmed, and how to show that share honestly.

## Decisions for Connie

- What looks most wrong about the fields today: the grid, the colours, the scale or the models. Ask with captures; do not guess.

## Scope and boundaries

How farmland looks. Do not change food yields unless a visible change requires a simulation input (a terrace that the simulation does not know about should not be drawn). Visible fields must follow real state: no fields where the simulation farms none.

## Prove it

- Before and after captures in four climates and two peoples' styles, at regional and close zoom, and through one year's seasons.
- A side-by-side of the references and the result, reviewed with Connie.
- Frame time on the reference save and the planetwide save.
- The layout is the same after a reload.

## Handoff

The references and the direction agreed, the layout technique, the crop and field kinds, the assets built, how practices and seasons show, costs, captures, and open art questions.
