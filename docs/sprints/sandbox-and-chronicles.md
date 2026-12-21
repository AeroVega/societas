# Sandbox and Chronicles

Branch `t3/sandbox-chronicles-gameplay`, from `main` at f48d829 (Dec 21, 2026).

Part Two now has two ways to play the same simulated world. Part One and the eons are unchanged. When the first tool users appear, the naming dialog asks **How will you go on?** and offers two cards. The **Begin** button stays disabled until the player picks one.

- **Sandbox.** Every tool is free: no Mana, no Acumen and nothing to earn. Tools work anywhere on the planet, the land brush reaches the scale of a mountain range, and the resource editor can also change what villages hold, sow and keep. Time runs at any Part 2 speed, up to 30 years a second, and a generation's jump is always available. The people still answer through the simulation.
- **Chronicles.** The player follows peoples across the planet without picking a nation, hears their voices and traces their trade. Mana pays for small, precise changes to the land; Acumen pays for what people do together. Time is paused or runs at up to a year a second. An intervention that holds earns a jump of a generation.

## How the rules are enforced

The mode is part of the simulation's state (`Society::mode`, `sim/core/include/societas/sim/modes.h`). `ModeRules` decides who pays, the top speed, the broad land brush, earned jumps and stock edits. The rules are checked where commands execute, in `Simulation::canonical` and `Simulation::apply`. The UI only shows what the core will accept, so a hidden button never stands in for a rule.

- **Paying.** Every Mana and Acumen payment goes through `Society::can_pay`, `pay`, `can_pay_acumen` and `pay_acumen`. In Sandbox the price is zero, and no command is refused for lack of Mana or Acumen. This covers rain, clear skies, climate, river moves, land shaping, salt, powers, Acumen projects, the peace council and the resource editor. The wind turn is free too.
- **Speed.** `Simulation::max_speed_index` caps Chronicles at index 6 (a year a second) except while a jump runs. The cap also applies after loading and after the mode is chosen, so neither path can carry a faster speed into Chronicles.
- **Choosing.** `ChooseMode` (command 42) is accepted once, from Unchosen or Classic, and only after the commit. It is replayed with the command log, so the choice survives a reload. A Classic game may also choose to keep the old rules (see Save compatibility).
- **Land.** In Sandbox the land brush's reach is set apart from its height: one district and its ring up to 31 rings (about 2,800 districts, roughly 1,700 km across at the usual grid), up to 2,000 m a stroke and 6,000 m from the land Part 1 left. Gravity's height limit (`relief_limits`) still holds. Sandbox's strokes cross the shore: the sea floor can be raised into land, and land can be lowered under the sea, down to the planet's deepest sea floor. Shift-scroll, or **Narrower** and **Wider** in the tool's panel, set the reach. Sandbox tools also work outside the land the people know; a region far from the camera still has to be brought into view first, because it is simulated as an aggregate there. Chronicles keeps the one-district brush (200 m a stroke, 500 m in all) and the shore: land stays at least 5 m above the sea, and a stroke aimed at the sea is refused.
- **Water over a village.** When a stroke puts a village's district under the sea, or a new lake fills over it, its people move in this order:
  - to the best free dry ground within the reach a village's own move has (six rings);
  - into their own people's nearest village within 300 km;
  - to the nearest free dry ground within 30 rings;
  - into their own people's nearest village anywhere.

  The emptied village goes at once. A town's districts under the water are lost to it. Each move is a Record entry ("The sea came over Taditin; its 5,288 people went to live at Taivaim, 54 km away.") traced to the stroke. A village with nowhere to go and no kin is lost, and the Record says so. This runs after every stroke in every mode, because a stroke can dam a river into a lake anywhere.
- **Jumps.** `GenerationJump` (command 44) starts only when `can_jump` agrees. While a jump runs, pause, speed changes, run-to-event, next season and Flame steps are refused, and so is a new mode choice.

## Resource editor

Open **Resources** in Part 2 and click any place. The editor keeps natural sources and goods people own as separate kinds (`ResourceKind`):

| Kind | What it is | Chronicles (Mana) | Sandbox |
| --- | --- | --- | --- |
| Forest | Tree cover on the land; adding plants half cover, removing clears it | 6 | free |
| Deposit | A vein of a mineral in the rock, for people to find | 10 | free |
| Salt | A salt source (spring or pan) | 12 | free |
| Fish | Fishing waters | 8 | free |
| Wild | A wild crop or herd ancestor | 10 | free |
| Soil | The soil's richness: fields, floodplain and pasture give half again as much, or half as much | 10 | free |
| Game | Game and wild plants: what gathering on the land gives (not the water's catch) | 6 | free |
| Stock | Goods a village holds in its stores | refused | free |
| Kept | A crop or herd a village sows or keeps | refused | free |

A forest is not a timber stockpile, and a deposit is not a shipment. A natural source changes what people can *work*; they still have to find, work and trade it through the normal economy, prospecting and living-resources code. Every good the economy has now has a natural source in the editor: grain (soil, wild crops), livestock and wool (wild herds), fibre (wild fibre plants), wild food (game), fish, salt, timber and each mineral. What people own (Stock and Kept) changes only in Sandbox: in Chronicles the command is refused and is not added to the log. Removing a wild kind leaves what villages already keep of it; in Sandbox, **Kept** takes it from them too, and a herding village that loses its herd may starve or change its way of life. Prices are the base price for each district changed. In Sandbox the editor reaches up to three rings.

Before the player commits, the plan shows the before and after state, the price, the places affected and why they are affected (for example: makes timber here, buys from here, or could sell to them). Every edit is followed by a watch (see below), and the Record reports what came of it: a deposit found, a new route or a shortage.

Natural-source edits are kept as a list (`ModesState::sources`). `SocietyWorld::set_sources` applies them to the world each time the world is rebuilt, so they survive a save and reload.

## Following trade

Hovering over a trade route on the map pins it. Clicking it opens the **route page** (`game/scripts/ui/route_page.gd`, fed by `Simulation::route_story`):

- **The way.** The route by land, river or sea and its days of travel.
- **The cargo.** The last cargo: its good, amount, how much arrived and the year it was sent.
- **A trader at each end.** Each end has a named trader who speaks of this route from its own numbers. The taker's trader says how much of what they use comes this way, whether anyone else sells it to them and what share is lost on the way. The giver's trader says what share of what they make goes there and whether this is their best buyer. A route under six years old is called new. Example: "Mimimis brings us 47% of the grain we use. The rest we make ourselves. It only began 2 years ago. Of every load, 17% is lost on the way."
- **Both ends.** At each end, the settlement's level, what it takes from or gives to the route, its other sellers, the share of goods lost on the way, and recent voices from that community. Each end has a Visit button. An end where no one has spoken lately shows up to two of the nearest recent voices of its own people within 400 km, marked as said nearby and where; the two ends never show the same voice.
- **The choices.** The Acumen projects that fit a route (Market truce, Keeper of weights, Mutual aid, Trade fair) at each end, and the resource editor for each end.

**Follow the cargo** moves the camera along the route's path, and shows the destination's lines when it arrives. Every line comes from the economy's records and the chronicles; nothing on the page is invented for it.

## Earned generation jumps

Each intervention (weather, climate, river, land, salt, ground, powers, Acumen projects, peace councils and resource edits) is followed by a watch. A watch knows what its intervention was for and records the community as it was when the player acted. It **holds** only if the intervention made that difference and the community kept at least half its people:

| Aim | Interventions | Holds when | Judged after |
| --- | --- | --- | --- |
| Weather | rain, clear skies, climate | Against the same seasons without it, the weather gave the community at least 2% of a year's food. The reckoning is the weather trace's own (`WeatherTrace`, `credit_events`): each season is worked out with the player's weather and without it, for the place and downwind. If the weather cost food or made little difference, it does not hold, and the outcome says how much. | 2 years |
| Relief | a river moved, land shaped, ground eased, a great spring | A community that was in want (a warning or crisis, hunger, eating under 97% of its need, or a bad-year outlook) ate at least 95% of its need and kept 90% of its people. One that was not in want harvested 15% more or grew 6%. | 2 years |
| Goods | forest, salt, fish, soil, game, a deposit taken, stores | Added: the places on and beside it make 10% more of the good. Taken: they make at least 25% less and the community lives on. If no one made it, nothing changed and it does not hold. | 2 years |
| Find | a deposit laid | Someone finds it. | up to 15 years |
| Taken | a wild kind let in (the spread power or the editor) | A place nearby comes to keep it. | up to 15 years |
| Trade | a pass opened or closed | The community's trade rises (or falls) 10%. | 2 years |
| Harm | plague, blight | It took hold: the community lost 5% of its people or harvest. It never earns Acumen. | 2 years |
| People | Acumen rites, envoys, works and charters, a village's kept kinds | The community stays fed, at peace and 90% strong, and gains in trade, people, food or a practice. | 2 years |
| Teach | a Great Person born | They live to teach, at 16. | up to 18 years |
| Peace | a peace council | The two peoples stay at peace. | 2 years |

In Chronicles, the first intervention that holds earns a jump, and each one that holds gives +1 Acumen (except Harm). **Generations** shows the question each watch is waiting to answer, the seasons left and the outcome. The player chooses when to jump; the game never forces it.

On the seed 1 and seed 22 busy saves, 99 of 1,701 and 300 of 2,833 places count as in want. In the diagnostic `interventions judged by what they were for, on a saved world (diagnostic)`:
- Seed 1: rain cast on the worst drought outlook (Keidam, outlook 0.18) made little difference against the same seasons without it: 1 person-year, so it did not hold. Rain over the river villages Vaikin and Deipeitin cost them 8% and 2% of a year's food and did not hold. Clearing Kilaka's forest held (timber 102,323 → 56,334, Kilaka at 44,000). Planting forest where no one cut timber did not hold. Copper laid at Teikeiva was found after 12 years.
- Seed 22: rain on the Didi drought (outlook 0.47) gave Ridi 14 person-years of food (5% of a year's need) and held. Rain over Hibirish and Bidahish cost them 10% and 6%. Neither save had a flood outlook to try clear skies on.

A jump runs the real simulation for exactly 30 years at one year per tick. It ends paused, at a year a second, with a **What changed** report. The report gives people before and after and up to seven concrete changes, each with a Visit button and a voice where one exists: routes opened or lost, places that grew, shrank, were founded or emptied, practices that spread, and records from that time. Some outcomes are losses. In Sandbox a jump is always available and can be stopped early with **Stop here** or Space.

## Save compatibility

The save version is now 50. The play section (mode, watches, source edits and jump state) is written last.

- **Saves from versions 20 to 49 still load.** A save whose species is named loads as **Classic**: it keeps its Mana, Acumen, speed and Record, and plays by the old rules (paid tools, all speeds). A small badge in the corner reads Classic. Loading the save offers the choice of Sandbox or Chronicles. **Keep the old rules** records that choice in the game (`ModesState::classic_kept`), so loading it again doesn't ask; the badge still offers the choice later. Nothing is reinterpreted until the player chooses.
- **A save from before the naming** loads as Unchosen and opens the naming dialog with the mode choice.
- Saves older than version 20 were already refused, and still are.
- The emergence moment is saved to the slot **The first tool users** when the player confirms the name, so either mode can be tried from the same world.

## The Record

The Record holds 240 entries. While it is full, it now keeps the resource edits of the last 40 years, the interventions being followed, and what came of them (a bed found, a new route, a shortage, held or not), so a busy world no longer pushes that news out before the player can read it.

## Readability

The labels and symbols on main already rank places by level (`settlement_labels.gd`, `map_symbols.gd`): towns and cities are named from orbit, villages only up close, and hamlets and farmsteads fade in on descent. This work changed none of that, and it did not move any settlements. Major crossings are not emphasized beyond the existing bridge and ford symbols.

## Evidence

### Checks run

- **Native suite.** 492 test cases and 3,123,598 assertions passed; 68 diagnostics are skipped. `sim/tests/sim/modes_test.cpp` covers:
  - one emergence save taken both ways: the choice is accepted once; Sandbox speeds and free Mana and Acumen; Chronicles refusals and the speed cap; both sides survive a reopen;
  - a version-49 save loading as Classic with its Mana, Acumen, speed and record intact, then choosing Chronicles; an unnamed old save loading as Unchosen;
  - resources: stock edits allowed in Sandbox and refused, unlogged, in Chronicles; a forest planted paid and free, surviving a save; a deposit that never enters the stores; removal;
  - a town losing its forest: timber made falls, and an Intervention record is written;
  - jumps: a Chronicles jump earned by a forest edit, held, +1 Acumen, exactly 30 years, paused at speed 6, a report, not re-earnable, saved; a free Sandbox jump stopped after 3 years.
  - weather judged against the same seasons without it: the watch reads the weather trace's own credit, and holds only when it gave at least 2% of a year's food;
  - a trader at each end of a route, speaking from its numbers: the share used, the share lost on the way, and that it is new;
  - Sandbox crossing the shore (see below).
- **Smoke test.** Passed.
- **Flow test** (`--flow --settle=10`):
  - Naming waits for a mode. Sandbox is chosen and the emergence save is written.
  - Rain and river moves are free and never refused for want of Mana.
  - The resource editor reads the homeland, and a free forest edit is made and followed.
  - A Sandbox jump runs exactly 30.00 years, stops paused at ordinary speed and shows its report.
  - The emergence save is reloaded and continued as **Chronicles**: the speed is capped at a year a second, the HUD shows Mana, a jump requested before one is earned changes nothing, a stock edit is refused with a reason, and a forest edit has a Mana price.

### Resource edits on busy worlds (Chronicles, simulation only)

These come from the skip-tagged diagnostic `resource edits on a saved world, followed (diagnostic)`. In each run the player paid Mana, then the world ran for 30 years.

- **Seed 1, year 1100 (1,701 villages).** Clearing the forest at Kilaka cost 6 Mana. The plan named Tipei, Kilaka and Tailim, plus partners that could sell timber. Kilaka's timber output fell from 54,149 to 8,168 within two years, then to 0. Its need stayed 99 to 100% met because it now buys 34,774 a year from one seller. Tipei's timber sales rose from 5,246 to 44,111, and Laivadai's from 0 to 11,217. Gold laid at Deipeitin was found within 30 years, and 31 was held. Both watches still stood two years on.
- **Seed 22, year 1300 (2,833 villages).** Clearing the forest at Bidahish took its timber output from 267,851 to 0. Its need met fell from 100% to 76%, and it buys 87,034 from one seller. Lidarim's sales went from 0 to 116,752, Rirali's from 0 to 40,434, and Lahihim's from 17,395 to 33,660. Gold laid at Didash was found, and 7,545 was held.

### Sandbox crosses the shore (simulation and game)

`Sandbox crosses the shore: the sea floor rises into land, and a coast sunk moves its people` (seed 3) sinks the biggest coastal village's district and raises a shallow sea into land. It checks that no village is left on water, that the move is in the Record and traced to the stroke, that Chronicles still refuses, and that the world survives five years and a save and reload unchanged. The diagnostic `the shore crossed on a saved world (diagnostic)` does the same on the busy saves, with no people lost on either:

| Save | Sunk | Places moved | Raised | Afterwards |
| --- | --- | --- | --- | --- |
| Seed 1, year 1100 | Daitaipaish (8,782 people), 42 districts under the sea, one stroke in 0.11 s | 38 places, all into kin within 28 to 117 km | 55 districts rise from the sea off the homeland, 0.11 s | five years in 0.7 s; 14 places on the risen land |
| Seed 22, year 1300 | Daridash (21,225 people), 38 districts, 0.12 s | 25 places, into kin within 29 to 74 km | 55 districts, 0.12 s | five years in 1.5 s; 12 places on the risen land |

`game/scripts/land_shots.gd --stage=shore:<sunk>:<raised>` captures the same strokes in the game. On the seed 1 save, the coast sinks into a new bay with no villages left in it, and the raised shelf joins the coast with a new shoreline and beaches. Five years on, the risen land has places on it.

### What a jump costs

The diagnostic `a generation's jump on a saved world, timed (diagnostic)` measured the simulation only, without rendering:

| World | 30 years took | Pace | Worst tick |
| --- | --- | --- | --- |
| Seed 3 test world (level 7) | 0.03 s | — | — |
| Owner autosave, year 407, 49 villages | 0.3 s | — | — |
| Seed 1, year 1100, 1,701 villages | 3.9 s | 7.6 years/s | ~150 ms |
| Seed 22, year 1300, 2,833 villages, with the view | 6.5 s | 4.6 years/s | 269 ms |
| Seed 22, same, no view (everything in full) | 8.6 s | 3.5 years/s | 314 ms |

A jump on a busy world is **not instant**: it takes 4 to 9 seconds of simulation. The Generations page shows a progress bar during the jump, and the game ignores speed and pause requests until it ends. Rendering adds its own cost on top of these figures; it was not measured separately in the game.

Typical report entries:

- "Salt from Keivei to Kipai: new route"
- "Kiteim became a village"
- "Pika is a farmstead now"
- "Terraced fields spread… Tipei took them up"
- "Didadeim was founded"

## Limits

- Weather is judged against the same seasons without it. Every other aim compares the community with itself when the player acted, not with a world where the player did nothing: a community that grows for other reasons can make a People watch hold. Judging those the same way would need a second world run off the tick, as the Flame's futures are; that is on the roadmap. The weather reckoning covers the places the trace follows (at most six traces at once); a community outside it reads as "little difference". The Relief, People and Trade measures read places simulated in full; a far region simulated as an aggregate may not move them.
- The chronicles keep only 120 voices planetwide, so on the busy saves only 143 of 22,418 route ends (seed 1) and 523 of 39,210 (seed 22) have a recent voice of their own. With the nearby fallback, 61% and 72% of ends have one. Many borrowed voices are the same few lines (crowding, a dry year) from different speakers. Every end has its trader, but the trader speaks only of the route's numbers, not of the life of the place.
- **Follow the cargo** moves the camera along the route's path; it does not track a single caravan or boat model.
- A stroke that would lift ground past 6 km above Part 1's land, or past gravity's limit, is cut there. Sandbox keeps up to 2,000 strokes. Lowering stops at the shore of the new sea: a stroke aimed at the sea floor only raises it.
- Raising a sea floor next to a coast can dam rivers into new lakes inland. On the seed 1 save, an island raised off the homeland filled lakes over Deipeitin (50,797 people) and eight smaller places, which moved. This is the drainage working as it does after any stroke, but it can surprise.
- Villages that take in people from drowned places are crowded, and many show hunger in the years after.
- Major crossings get no extra emphasis, and settlement readability was not changed.

## Playtest steps

1. Start a **New game**, commit the world and let the eons run. When the naming dialog appears, type a name. **Begin** stays disabled until you pick **Sandbox** or **Chronicles**.
2. Pick **Sandbox**. The corner badge reads Sandbox and the Mana box reads Free. Press `R` and click near the homeland: the rain falls and costs nothing. Open the land tool, press **Wider** (or Shift-scroll) until the reach reads 31 rings, raise the height to 2,000 m and click: a range rises across a large part of the continent.
   Lower a coastal village with a 2,000 m stroke over a few rings: the sea comes in, and the Record says where its people went. Point the tool at a shallow sea near the coast and raise it: new land rises.
3. Open **Resources** and click a village. Plant or clear a forest, lay a deposit, enrich or wear out the soil, add or take game, add or remove stores, and take a crop or herd from the village under **Kept**. Read the plan before you commit: before and after, and who is affected.
4. Open **Generations** and choose **Let 30 years pass**. Watch the progress bar. The game stops paused at a year a second with **What changed**; use the Visit buttons.
5. **Load game** and open **The first tool users**. Name the species again, choose **Chronicles** this time and press **Begin**.
6. Try the speed keys: nothing goes faster than a year a second, and the message points you to Generations. Open **Resources**: forest and deposit edits have a Mana price, and stores say why they cannot be edited.
7. Hover over a trade route and click it. Read the trader at each end, both ends and their voices, then press **Follow the cargo**. Use a choice at the far end: an Acumen project or Resources.
8. Make one paid intervention, such as rain over a village with a drought warning, clearing a forest at a timber town or laying gold in a mountain near a village. Open **Generations**: each watch shows the question it is waiting to answer and the seasons left. Also try one that should make no difference, such as rain over a well-fed village: it should not hold. When one holds, you get +1 Acumen and the button reads **Generations · ready**. Jump when you choose, then read what changed and visit it.
9. Save, quit and load both games. Each keeps its mode, Mana or freedom, and its watches. Load an older save: it plays as Classic until you choose. Choose **Keep the old rules** and load it again: it doesn't ask.
