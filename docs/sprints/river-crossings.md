# River Crossings

Land trade used to ignore rivers: a route ran across the largest river as if it were a meadow. Now a step across a large river costs a crossing, villages and peoples provide better crossings, and the view draws the crossing the simulation has and no other.

## Source and build

- Base commit `8245ebe`, branch `t3/river-trade-crossings`. Windows debug extension, Godot 4.7.2.
- Save format is version 31. Saves from versions 20 to 30 still load (they have no bridges yet).

## The rule (`sim/core/include/societas/sim/crossings.h`)

A river's course is displaced onto its far bank. A land step from a river cell to a neighbour on that far bank crosses the river and costs a crossing's days. A step along the course, or from a spring (a river with no donor), costs nothing extra, so a path cannot cross for free by walking alongside.

| Crossing | When | Days |
| --- | --- | --- |
| Ford | depth under 0.8 m and flow under 12 km³/yr | 0.1 |
| Bridge | a people built one at the cell | 0.05 |
| Ferry | a village on or beside the river keeps boats (population 150 or more, timber and fibre met) | 0.6 |
| Raft | none of the above | 3 + 2·log10(flow / 5.5), plus 2 at rapids |

The days enter `trade_step`, so the route search, `kLinkReach` and the carry losses all see them: routes prefer fords, bridges and ferry towns, and a way over a great river may fall out of reach. A small stream (all its cells fords) costs 0.1 days and does not block. River width for reporting is `6·sqrt(Q m³/s)`.

## Bridges

Each year, before the links are rebuilt, `build_bridges` totals the goods sent last year over each raft or ferry crossing. At 400 over a raft or 1,200 over a ferry, the most populous settled group within three cells (population 300 or more, timber met, coordination 0.2 or more) builds a bridge. A great river (40 km³/yr or more) needs coordination 0.55 and a polity beyond Bands. At most two bridges a year. A bridge is saved (`Society::bridges`), is a Trade record titled "<people> bridge the river near <place>", interrupts the player's time with a culture notice, and gives a village beside it the crossing role. Ferries are not saved: they follow from the villages.

## View (`game/scripts/crossing_view.gd`)

`SimCore.get_river_crossings()` lists each crossing of the routes in use: kind, busy, traffic, days, flow. The view reads the river's width, middle and across direction from the river mask (`river_nearest`), never from a number kept here, so it follows any change to the ribbon's width.

- Region and valley range: a coloured disc where a route crosses (white ford, blue ferry, brown bridge, red raft).
- Close range (within 0.012 of the planet's radius): stepping stones across a ford, a jetty at each bank of a ferry with a skiff that crosses only in a year when goods crossed, and the `ways/bridge` model across a bridge.

## Checks

- `sim/tests/sim/crossings_test.cpp`: seven tests (a step crosses only between the far bank and the course; a big river costs days and a ferry or bridge costs less; a small stream does not block; a land link carries the crossing's cost; a boat-keeping village runs a ferry; a people with the labour bridges a river where goods cross in numbers, with a save round trip; the links are the same when worked out twice).
- The new costs change the opening's history on seed 1, so six exact-history tests were updated where their numbers or places changed (`memory_test.cpp`, `simulation_test.cpp`, and four in `society_test.cpp`). Each keeps its claim; the notes say which village or handoff now shows it.
- Playtest captures on `planetwide_seed1_y1300.societas`: raft crossing at -16.413, 39.946 (cell 71244, 333.7 km³/yr); ferry at -16.824, 39.955; after 60 years, 46 bridges including cell 71038 at -15.593, 39.328.

## Known limits

- A village on a river cell stands on its near bank by convention.
- Crossing days are not scaled to the grid's cell size.
- A ferry's keeper is not named (a bridge's builder is).
- Route dots and wagons still roll over the water at a crossing.
- A raft crossing has no model, only its disc.
- Bridges cluster on a great river, because every river cell a route crosses is its own crossing. The two a year cap spreads them over time.
- The mask's ribbon is still many times the real width, so at close range the real-scale models look small beside it until the ribbon is narrowed.
