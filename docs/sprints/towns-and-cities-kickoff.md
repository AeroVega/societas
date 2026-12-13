# Kickoff: Towns and Cities

Part of [the next level](the-next-level.md), Settlements track, assignment 5. Playtest finding 3.

## Vision

A village by a good river crossing grows. Over generations it becomes a town, then a city whose streets, quarters, fields and harbour spread over the land round it, all under the one name the player has known since it was a camp. Another city never comes: the land was poor or the routes passed it by. A great city can shrink back to a town, or empty and become a ruin. The player can tell which places are the centres of a people's world, and why they grew there.

## When to start

Now. It is mostly simulation work and shares little code with the other first-wave sprints. Fields That Fit the Land, Capabilities You Can See and A Ledger for a Growing World build on it.

## Start from the current game

- `people.h`: a `Group` is the people of one cell (about 28 km); `Home` is band, camp or village; the split rules (`kSplitCrowding`, `kSplitShare`, `kSplitReach`) send a crowded group's people to new cells as new groups.
- `society.cpp`: the season loop, growth, splitting and moving; the places' names (`Group::place`) and the peoples' names in `peoples.cpp`.
- `economy.h`: each group's goods, stocks and `TownFlow`, the trade links and routes, ports and landings.
- `culture.h`: practices, and the polity (bands, elders, a chief with a seat).
- `ruins.h`: how an ended place is kept and wears.
- `places_view.gd`: how a village is laid out (houses, granaries, the town and harbour kit), `look.h` and `people_look.gd` (a people's style).
- [A Living Town](reports/a-living-town-report.md), [Knowledge Travels](reports/knowledge-travels.md), [The Whole Planet](the-whole-planet.md) for the scale problem: about 2,200 groups at year 1301 on seed 1.

## Build

- **A settlement above groups.** A named place with a core cell and a footprint that can take in neighbouring cells as it grows. The settlement keeps its name, history and identity as its footprint changes. Groups (or their successor) remain the unit the food, culture and trade rules work on, unless a better split is found.
- **Ranks from function.** Hamlet, village, town, city and great city follow population, the food the land and trade can bring in, and roles: market, port, seat of a chief or council, crossing, shrine. Use real history for thresholds (record them with their sources and any bend, as the design notes ask). No rank needs a fixed era.
- **Geography decides.** Cities should appear where real ones did: river confluences, natural harbours, passes, fertile plains with trade access, the meeting points of peoples. A city needs a surplus brought in from its land and routes; when that fails, it shrinks.
- **Growth and decline.** A footprint grows into neighbouring cells along its rivers, roads and coast, and shrinks when people leave. A settlement abandoned or destroyed becomes a ruin through the existing rules.
- **Names that last.** A town keeps the village's name; a merged place takes the larger one's; a people's speech names new places as now.
- **First visuals.** A town and a city must read as such close up and at regional zoom, even if roughly: more buildings, a denser core, its footprint visible. Fields and fuller city art come in later sprints.
- **Saves.** A save-version bump and tests that a settlement survives save and reload.

## Left to you

- The model: a new `Settlement` that owns groups, groups that grow past one cell, or something else. Pick by what keeps the food, trade and culture rules simple and the planetwide cost flat or lower (fewer, larger places may be cheaper than many villages).
- The rank thresholds and roles, and what each role needs.
- How large a city can grow. Start from one cell for a village, a few for a town and up to a ring or two of neighbours (7 to 19 cells, about 80 to 140 km across) for the largest cities, and change it if play says otherwise.
- How neighbouring villages join a growing city (suburbs, satellites) versus stay separate.
- How towns change the existing systems: does a city trade, learn, fight and suffer differently? Choose the few effects that make cities matter and leave the rest for later.
- What the player learns when a place changes rank, and how (the record, a voice, the map).

## Decisions for Connie

- The largest city footprint. Assume up to 19 cells and tune from play.

## Scope and boundaries

The settlement model, its rules, its save and a first, plain look. Do not build the city art, fields or capabilities; those are later sprints. Keep the player's indirect role: no founding, naming (beyond renaming, as for peoples) or upgrading cities.

## Prove it

- A long run on seeds 1 and 22 to year 1500: how many settlements of each rank, where they are, and a map showing that cities sit on rivers, coasts and crossings more than chance.
- A city that shrinks or is abandoned in at least one run, and its ruin.
- Simulated years per second and snapshot cost on the planetwide save, before and after.
- Native tests for growth, decline, naming, save and reload.
- Captures of one place as a village, a town and a city.

## Handoff

The model and why, the ranks and their thresholds with sources, the growth and decline rules, what changed in food, trade and culture, the save change, costs, captures, and what the city art sprint should know.
