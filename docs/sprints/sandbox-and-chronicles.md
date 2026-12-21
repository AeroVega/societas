# Sandbox and Chronicles

Branch `t3/sandbox-chronicles-gameplay`, from `main` at f48d829 (Dec 21, 2026).

Part Two now has two ways to play the same simulated world. Part One and the eons are unchanged. When the first tool users appear, the naming dialog asks **How will you go on?** and offers two cards. The **Begin** button stays disabled until the player picks one.

- **Sandbox.** Every tool is free: no Mana, no Acumen and nothing to earn. The land brush reaches whole regions, and the resource editor can also change what villages hold. Time runs at any Part 2 speed, up to 30 years a second, and a generation's jump is always available. The people still answer through the simulation.
- **Chronicles.** The player follows peoples across the planet without picking a nation, hears their voices and traces their trade. Mana pays for small, precise changes to the land; Acumen pays for what people do together. Time is paused or runs at up to a year a second. An intervention that holds earns a jump of a generation.

## How the rules are enforced

The mode is part of the simulation's state (`Society::mode`, `sim/core/include/societas/sim/modes.h`). `ModeRules` decides who pays, the top speed, the broad land brush, earned jumps and stock edits. The rules are checked where commands execute, in `Simulation::canonical` and `Simulation::apply`. The UI only shows what the core will accept, so a hidden button never stands in for a rule.

- **Paying.** Every Mana and Acumen payment goes through `Society::can_pay`, `pay`, `can_pay_acumen` and `pay_acumen`. In Sandbox the price is zero, and no command is refused for lack of Mana or Acumen. This covers rain, clear skies, climate, river moves, land shaping, salt, powers, Acumen projects, the peace council and the resource editor. The wind turn is free too.
- **Speed.** `Simulation::max_speed_index` caps Chronicles at index 6 (a year a second) except while a jump runs. The cap also applies after loading and after the mode is chosen, so neither path can carry a faster speed into Chronicles.
- **Choosing.** `ChooseMode` (command 42) is accepted once, from Unchosen or Classic, and only after the commit. It is replayed with the command log, so the choice survives a reload.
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
| Stock | Goods a village holds in its stores | refused | free |

A forest is not a timber stockpile, and a deposit is not a shipment. A natural source changes what people can *work*; they still have to find, work and trade it through the normal economy, prospecting and living-resources code. Only Stock edits change what a village holds, and they are Sandbox only: in Chronicles the command is refused and is not added to the log. Prices are the base price scaled by the people affected, like the other civilization powers. In Sandbox the broad brush covers up to three rings.

Before the player commits, the plan shows the before and after state, the price, the places affected and why they are affected (for example: makes timber here, buys from here, or could sell to them). Every edit is followed by a watch (see below), and the Record reports what came of it: a deposit found, a new route or a shortage.

Natural-source edits are kept as a list (`ModesState::sources`). `SocietyWorld::set_sources` applies them to the world each time the world is rebuilt, so they survive a save and reload.

## Following trade

Hovering over a trade route on the map pins it. Clicking it opens the **route page** (`game/scripts/ui/route_page.gd`, fed by `Simulation::route_story`):

- **The way.** The route by land, river or sea and its days of travel.
- **The cargo.** The last cargo: its good, amount, how much arrived and the year it was sent.
- **Both ends.** At each end, the settlement's level, what it takes from or gives to the route, its other sellers, the share of goods lost on the way, and recent voices from that community. Each end has a Visit button.
- **The choices.** The Acumen projects that fit a route (Market truce, Keeper of weights, Mutual aid, Trade fair) at each end, and the resource editor for each end.

**Follow the cargo** moves the camera along the route's path, and shows the destination's lines when it arrives. Every line comes from the economy's records and the chronicles; nothing on the page is invented for it.

## Earned generation jumps

In Chronicles, each intervention (weather, climate, river, land, salt, ground, powers, Acumen projects, peace councils and resource edits) is followed by a watch for 8 seasons (two years). It **holds** if the community it touched still has at least half of its people at the end. The first hold earns a jump and gives +1 Acumen. **Generations** shows the qualification, the watches and their outcomes. The player chooses when to jump; the game never forces it.

A jump runs the real simulation for exactly 30 years at one year per tick. It ends paused, at a year a second, with a **What changed** report. The report gives people before and after and up to seven concrete changes, each with a Visit button and a voice where one exists: routes opened or lost, places that grew, shrank, were founded or emptied, practices that spread, and records from that time. Some outcomes are losses. In Sandbox a jump is always available and can be stopped early with **Stop here** or Space.

## Save compatibility

The save version is now 50. The play section (mode, watches, source edits and jump state) is written last.

- **Saves from versions 20 to 49 still load.** A save whose species is named loads as **Classic**: it keeps its Mana, Acumen, speed and Record, and plays by the old rules (paid tools, all speeds). A small badge in the corner reads Classic; clicking it, or loading the save, offers the choice of Sandbox or Chronicles, which the player can decline. Nothing is reinterpreted until the player chooses.
- **A save from before the naming** loads as Unchosen and opens the naming dialog with the mode choice.
- Saves older than version 20 were already refused, and still are.
- The emergence moment is saved to the slot **The first tool users** when the player confirms the name, so either mode can be tried from the same world.

## Readability

The labels and symbols on main already rank places by level (`settlement_labels.gd`, `map_symbols.gd`): towns and cities are named from orbit, villages only up close, and hamlets and farmsteads fade in on descent. This work changed none of that, and it did not move any settlements. Major crossings are not emphasized beyond the existing bridge and ford symbols.

## Evidence

### Checks run

- **Native suite.** 488 test cases and 3,123,521 assertions passed; 63 diagnostics are skipped. `sim/tests/sim/modes_test.cpp` covers:
  - one emergence save taken both ways: the choice is accepted once; Sandbox speeds and free Mana and Acumen; Chronicles refusals and the speed cap; both sides survive a reopen;
  - a version-49 save loading as Classic with its Mana, Acumen, speed and record intact, then choosing Chronicles; an unnamed old save loading as Unchosen;
  - resources: stock edits allowed in Sandbox and refused, unlogged, in Chronicles; a forest planted paid and free, surviving a save; a deposit that never enters the stores; removal;
  - a town losing its forest: timber made falls, and an Intervention record is written;
  - jumps: a Chronicles jump earned by a forest edit, held, +1 Acumen, exactly 30 years, paused at speed 6, a report, not re-earnable, saved; a free Sandbox jump stopped after 3 years.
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

- **Held** means that the community survived with at least half its people. It does not mean the intervention helped. A watch can hold while its community does worse than it would have without it.
- On busy worlds, a "deposit found" Record entry can be pruned by the 240-record cap before the player reads it, although the find itself happens and its watch records survive.
- **Follow the cargo** moves the camera along the route's path; it does not track a single caravan or boat model.
- Removing a Wild kind removes it from the land but does not untame herds or crops that people already keep.
- Clicking the Classic badge, or loading an old save, opens the mode choice. Declining keeps Classic rules for that session.
- Major crossings get no extra emphasis, and settlement readability was not changed.

## Playtest steps

1. Start a **New game**, commit the world and let the eons run. When the naming dialog appears, type a name. **Begin** stays disabled until you pick **Sandbox** or **Chronicles**.
2. Pick **Sandbox**. The corner badge reads Sandbox and the Mana box reads Free. Press `R` and click near the homeland: the rain falls and costs nothing. Open the land tool and raise its step past 300 m: the brush now covers rings, so you can reshape a region.
3. Open **Resources** and click a village. Plant or clear a forest, lay a deposit, add or remove stores. Read the plan before you commit: before and after, and who is affected.
4. Open **Generations** and choose **Let 30 years pass**. Watch the progress bar. The game stops paused at a year a second with **What changed**; use the Visit buttons.
5. **Load game** and open **The first tool users**. Name the species again, choose **Chronicles** this time and press **Begin**.
6. Try the speed keys: nothing goes faster than a year a second, and the message points you to Generations. Open **Resources**: forest and deposit edits have a Mana price, and stores say why they cannot be edited.
7. Hover over a trade route and click it. Read both ends and their voices, then press **Follow the cargo**. Use a choice at the far end: an Acumen project or Resources.
8. Make one paid intervention, such as clearing a forest at a timber town or laying gold in a mountain near a village. Open **Generations**: it is followed, with seasons left. Let two years pass at ordinary speed. If it holds, you get +1 Acumen and the button reads **Generations · ready**. Jump when you choose, then read what changed and visit it.
9. Save, quit and load both games. Each keeps its mode, Mana or freedom, and its watches. Load an older save: it plays as Classic until you accept the offered choice.
