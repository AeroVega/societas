# Kickoff: Capabilities You Can See

Part of [the next level](the-next-level.md), Settlements track, assignment 7. Playtest finding 13.

## Vision

A player can tell what a people knows by looking at its land. Stone walls and tiled roofs where there was thatch, a road and a bridge where there was a ford, sails on the river, smoke from kilns and forges, terraces on the hills, and at night, from orbit, the lights of its cities. Two peoples can know different things in a different order, and both can thrive. When something new spreads, the player can watch it travel along the routes.

## When to start

After [Fields That Fit the Land](fields-that-fit-the-land-kickoff.md) has landed. Its cities come from [Towns and Cities](towns-and-cities-kickoff.md).

## Start from the current game

- `culture.h` and `culture.cpp`: five practices (granaries, canals, the plough, palisades, drying racks), worked out from need or heard along routes, adopted only where they fit; three forms of rule; beliefs and speech. [Knowledge Travels](reports/knowledge-travels.md) explains them.
- Reading the Rock's nine mineral uses in `economy.h` and `geology.cpp` ([report](reading-the-rock.md)).
- `places_view.gd`: how works and halls are drawn; `look.h` and `people_look.gd`: materials and roof shapes; `game/assets/art/culture/`, `buildings/`, `boats/`, `ways/`.
- `trade_view.gd`: boats and carts on routes.
- The design notes' "Capabilities, not a universal ladder" and the [road ahead](the-road-ahead.md)'s city lights.
- Great People callings in `acumen.cpp`, which teach practices.

## Build

- **Many capabilities.** Widen the five practices into a larger set, each with a real use the simulation consumes, discovered from need, heard through contact and adopted where it fits. Candidates: pottery, weaving, copper, bronze and iron working, the wheel and carts, sail, roads, bridges, masonry, writing and records, mills, terraces, aqueducts, harbour works. Some need others or a material (bronze needs copper and tin, or an equivalent the geology has); none needs a fixed era.
- **A visible signal for each**, readable at the zoom where it matters: materials and roof shapes on buildings, walls, roads and bridges as lines on the land at regional zoom, boats that change shape, smoke and glow from workshops, changes to fields, and lights at night from orbit for large settlements.
- **A knowledge view.** A map view that shows where each capability is used and how it spread, as fronts with dates.
- **First of its kind.** When a people works out something new, the record and a voice say so, and the player can go and see it.
- **Great People.** Each new capability that a person could teach gets a calling, or leaves a clear hook for [Challenges and Callings](challenges-and-callings-kickoff.md) to add one.
- **Saves**: a version bump for the new state.

## Left to you

- The capability list. Start from what the economy, the land and contact can make matter; drop anything nothing uses. The design notes forbid a single ladder; show at least two societies that thrive with different sets.
- How capabilities depend on each other and on materials.
- The visual language: which signal for which capability, how strong at each zoom, and how it combines with a people's style so peoples stay distinct.
- How the night lights scale with population and capabilities, and what they look like.
- What the knowledge view looks like.

## Scope and boundaries

Capabilities that come from the people's experience and contact, and their signals. The player does not choose or unlock capabilities. Keep each effect small and explainable. Coordinate with Living Resources if it adds domestication.

## Prove it

- Two contrasting peoples on seed 22 at year 1500: the capabilities each has, in what order they came, and captures of each people's land at regional and close zoom where a reviewer can tell them apart.
- The knowledge view showing one capability spreading.
- City lights from orbit on the planetwide save.
- Native tests for discovery, spread, effects and save. Frame-time cost of the new signals.

## Handoff

The capability list and each one's use, the dependency rules, the signals and assets, the knowledge view, the new callings or hooks, costs, captures, and capabilities considered and dropped.
