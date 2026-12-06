# Sprint 11 draft: The Trade Overhaul

**Planning draft. Do not start implementation from this draft.** Revisit after the preceding sprints land. Sprint 11 is about trade and the economy, not discovering new lands. The player shapes conditions; peoples produce, trade and develop seafaring on their own.

## Biomes and goods: wording from the design conversation

I’d give every biome a **comparative advantage**, not an exclusive resource. A forest should make timber easier to produce, not make it impossible to find timber anywhere else. And a salt deposit should still depend on the local terrain, not appear in every desert.

I checked the [game’s biome list](https://github.com/AeroVega/societas/blob/7b6d1c69f2bdb10789cd63fdccfa3edf95f6d43d/sim/core/include/societas/climate/climate.h). Here’s how I’d map it:

- **Grassland:** grain. **Savanna:** livestock. **Shrubland:** hardy grazing and hides.
- **Boreal forest, temperate forest, and temperate rainforest:** timber, with differences in how much is available and how hard it is to move. **Seasonal forest:** fruit. **Tropical rainforest:** fiber for rope and sails.
- **Cold desert:** stone. **Temperate desert:** clay where water deposits it. **Hot desert:** salt where the game finds suitable basins.
- **Ocean:** fish. **Tundra:** hides. **Sea ice:** seasonal access to fishing at the ice edge. **Ice sheet:** I’d treat it as a barrier first, not force a trade good onto it just to fill a row.

For Sprint 11, I’d start with **grain, salt, timber, fish, livestock, and fiber**. They give settlements different reasons to trade, and there’s a story in how they fit together: one coast has timber, another has fiber for sails, and the boats they can build open a route to a grain surplus. That’s more interesting than giving every biome a different item that all behaves the same.

The biome mapping is a direction for the wider game. Fruit, stone, clay and hides do not have to enter the trading economy this sprint. A local advantage is not a guarantee of production; an unsuitable site can still fail to supply a good. Keep the connection to Sprint 10’s resource tool: it reveals what the world supports, rather than placing a deposit anywhere.

## Scope we agreed on

The Trade Overhaul is about **how trade changes what a society can afford to do**. Boats connect **known settlements** once those societies develop seafaring, and a sea route matters because it can carry different goods, reach a more reliable supplier, or make specialization worthwhile.

A timber-rich coast might import grain instead of trying to grow all its own. That makes it prosperous while trade is reliable and vulnerable when a route closes. You should be able to see both outcomes on the map. The test: **opening one sea route changes what two settlements produce and depend on**, not just which line lights up.

Start with production, consumption, stockpiles and transport costs before adding currency. **Grain** feeds people; **salt** helps preserve food; **timber** supports building and boats; **fiber** can support rope and sails. Give **fish** and **livestock** distinct uses or supply patterns that justify carrying them alongside grain. Decide the exact rules during the work, with the smallest set that gives the goods different economic consequences.

## Candidate checkpoints

1. **Give settlements distinct economies.** Use the six starting goods to show differences in what settlements can produce, use and stockpile. Show that one settlement can specialize when trade is reliable without assuming it must specialize. Establish transparent accounting for production, consumption, preservation, transport losses and trade; avoid a separate parallel inventory for sea routes.
2. **Let routes emerge and change.** Connect surplus to need when transport, access and conditions make it worthwhile. Show a route form, strengthen, weaken or reroute as the economy changes. Test a case where transport costs or lack of an eligible route prevent an otherwise plausible exchange. Use the same model for the land route and the later sea route where practical.
3. **Let seafaring open a trade option.** Before seafaring, the water crossing is unavailable. Once a society has developed it, show one meaningful water crossing between known settlements and its effect on the economy. Boats on the map represent aggregate trade activity, not tracked crews or individual shipments. No discovery, exploration voyages, colonization, global navigation or general tech tree.
4. **Close the route and watch what happens.** Use the same seeded scenario to compare before sailing, an open sea route, and a disruption. Show what changed in supplies, production, dependencies and any alternative route. The player should see what the boats are doing on the map and inspect the goods and reasons on demand, without bringing back a screen full of text.

Before handing this to a coding agent, verify the actual trade and seafaring baseline, whether Sprint 9’s trade visuals and Sprint 10’s resource behavior landed as expected, and the policies for testing, save/reopen and performance. Finalize the plan, report and implementation branch paths then. Keep discovery separate from the economic payoff.
