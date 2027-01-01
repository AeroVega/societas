# Simulation First, sprint 1: the new direction

January 1, 2027. Base: `simulation-first` at `a6f1d889`, the head of PR 169, which is itself based on `main` at `f77eeb64`. The direction itself is in [the vision](../vision.md).

Connie's playtest found a beautiful planet under an incoherent game: too many villages to care about, powers that became footnotes in the record, and a simulator and a management game pulling against each other. This sprint sets the direction, says what becomes of every part, and makes one reversible change you can play: **Chronicles opens as a world to watch and explore.**

## What changed in play

| | Before | Now |
|---|---|---|
| The bar | Mana, Acumen, Generations, Powers | **Planet**, **Region**, **Place**: three heights to look from. No purses |
| **World** | The next decision and its price, who needs help, Stewardship | What shaped this world and why, places to visit and what makes each so, its peoples, ways to look deeper. Every entry leads to where it happened |
| A settlement | What you can do here, with prices; advice | What happened here, whom it trades with, its needs, town and industry |
| The land | Changes to plan and pay for | What there is |
| The record and the news | "Mana +15: Beyond the homeland" | "Beyond the homeland" |
| The map | Up to 44 names; warnings and hunger badges | Up to 18 names; hunger only |
| Time in Chronicles | At most a week a second; a jump of 30 years to be earned | Up to a year a second; 10, 30 or 100 years at any time |
| News that stops time | Warnings, problems and prizes | Crises and turning points |
| Naming the people | Sandbox first, and a choice to make | Chronicles first and chosen; Sandbox beside it as the experiment |
| The guide | Forecasts, Mana, Acumen, a decision | Visit a place, let years pass, find out what changed |

**How it is built.** One setting, **Options > Management layer (retired)**, off by default. Turned on, the earlier game is back whole, in the same world, at once. `main.managing()`, `observing()` and `can_shape()` are the only questions the interface asks. The simulation has one new flag, `Society::observing`, which says how the years may be let pass. It is not saved and not part of the state hash.

**Removed:** nothing. **Hidden while the setting is off:** Mana, Acumen, promises, challenges, the Flame and the Spare Bowl, watches on your acts, advice, and powers in Chronicles. **Kept in view in Sandbox:** the powers, the land brush and changes to what the land holds, all free. **Left as they are:** every rule of the simulation, saves and their version, the worldbuilder, the age of life, beasts, biomes, wildlife, weather, voices, ledger, charts, and the experimental early peoples, which stay off. A Flame already burning in an old save can still be opened, because no years can be let pass until it ends.

## What stays, what retires, what is rebuilt

Sizes are lines of source today. "Retire" means out of the product now and out of the code in the pull request named in the roadmap, not in this one.

| Part | Where | Verdict | Why, and what depends on it |
|---|---|---|---|
| Planet, geology, climate, water, life before people | `sim/core/src/{terrain,tectonics,climate,hydrology}`, `sim/shaping`, `landforms`, `eon` | **Keep** | The foundation |
| Worldbuilder, opening film, age of life | `toolbox.gd`, `new_game.gd`, `game/scripts/life`, `sim/ages` | **Keep** | How a world is made. The core still pays opening Mana for a hard start; nobody is shown it, and it goes with the purses |
| Peoples, economy, trade, knowledge, institutions, industry, survival, health | `sim/{society,peoples,economy,culture,knowledge,civic,industry,survival}` | **Keep** | The histories themselves |
| Dawn of Peoples | `sim/dawn` | **Keep, off** | Passed its confirmation on twelve unseen seeds. Adopting it is Connie's decision |
| Wildlife, beasts, biomes | `sim/{wildlife,legends,wonders}` | **Keep** | |
| Weather, storms, volcanoes | `sim/{weather,storms,upheaval}` | **Keep** | |
| Record and annals, voices, ledger, charts | `sim/{chronicles,myths,ledger}`, `history_panel`, `ledger_panel` | **Keep, then rebuild how they are reached** | The record already holds causes and effects. It is a list of at most 240 entries, mixes accounts of Mana with history, and forgets |
| Zoom, terrain, towns, street life | `region_view`, `places_view`, `society_view`, `street_life` | **Keep, then improve** | See the playtest's pictures below |
| Research station and runner | `tools/research`, `sim/research` | **Keep** | Runs the core without the game, and never spends Mana |
| The shell: bar, workspace, Back | `ui/shell/game_shell.gd`, `travel` | **Keep** | Selection, trail and flights serve exploring as they are |
| World, place, land, people and route pages | `ui/shell/*_page.gd` | **Rebuild** | Begun here. They were written around a decision |
| Historical Atlas | PR 168 | **Keep: merge next** | Read-only, and the start of a planet-scale history |
| News and what stops time | `sim/news` (629), `news_feed.gd` | **Rebuild** | It ranks by urgency for a manager. It should rank by how much changed |
| Problem detection | `sim/society` (problems) | **Keep, rename** | Hunger, war and flood are history. Only the advice and the "stage" words are management |
| Environmental powers: rain, climate, rivers, land, ore, passes | `sim/{powers,river_tool,passes,resources}` (2,580) | **Keep as capabilities; retire the prices** | Useful for experiments whatever is decided. Each asks `Society::rules()` what it costs, so the price can go without the act |
| Play modes and rules | `sim/modes` (822) | **Rebuild** | The one place that says what may be done. It should say "watched" or "experiment", with no purse |
| Mana | `powers.cpp` income, `society.mana`, 8 files that call `pay` | **Retire** | Income is paid at milestones by the code that writes the record entry, so the entry has to be kept and the payment taken out. Saved and hashed: removing it changes saves |
| Acumen, Great People, rites, missions | `sim/acumen*` (1,190), `acumen.gd` (852) | **Retire the purse; decide on the people** | A Great Person's teaching is real in the simulation (`lives`). If particular people are to matter, they should arise by themselves |
| Promises and challenges | `sim/challenges` (716), `society.cpp`, `promises.gd` | **Retire** | Offers are drawn from the world and change nothing in it unless taken |
| Carry the Flame, Third Path, Spare Bowl | `sim/flame` (287), `flame_*.gd`, `two_futures.gd`, `spare_bowl.gd` | **Retire; keep the two futures** | It already runs a second world aside and compares. That is the start of branching a history |
| Goals and watches | `sim/goals` (900), `generations_page.gd` | **Retire; keep the comparison** | It measures what came of an act against what was expected |
| Plan and receipt pages | `plan_page.gd`, `chronicle_decision.gd` | **Keep for experiments** | Before and after, without a price |
| First Steps, second half | `first_steps.gd` | **Rebuilt here** | The old half runs with the setting on |

**Which are safe to take out.** None of the nine retired modules draws on the world's random numbers, apart from `powers.cpp`, where the acts themselves do. So taking away promises, challenges, the Flame, goals and the purses cannot shift anyone's history, provided the record entries and milestones they are mixed with are kept. That is a reading of the code, to be proved by comparing seeds when each is removed.

## Architecture

```text
sim/core      the world. Knows nothing of cameras or pages. Same seed, same history
  Society::rules()  <- PlayMode + observing: how time may run, what may be changed, what it costs
sim/bindings  snapshots for the game; commands back
game/main.gd  managing()  observing()  can_shape()      <- one setting
  ui/shell    bar, workspace, trail, flights
    pages     read snapshots; world_watch_page for a watched world, world_page for a managed one
  ui/watching how a record entry reads to someone who watches; which entries shaped the world
sim/research  the same core without the game
```

The direction this should go: the core says what happened and why, and nothing about what is worth telling; a layer above it ranks and groups for a viewer at a given height and year; pages and map marks are drawn from that. `watching.gd` is the first small piece of that layer. When it needs to run over thousands of entries it belongs in `sim/bindings`, beside the atlas.

**The camera.** The core is not told where the camera stands. An older shortcut that simulated far regions more coarsely by distance from the view is still in `sim/aggregates.*`, and only tests call it. It must not come back in that form: coarser simulation has to be chosen by the world, not by who is looking. Detail that follows the view belongs in drawing alone.

## Open pull requests

| PR | State | What to do |
|---|---|---|
| 169, Dawn of Peoples | Already in this branch by ancestry; its model is off | Nothing. Do not merge it to `main` from here |
| 168, Historical Atlas | Based on `main`; a trial merge into this branch conflicts in one file, `game_shell.gd` | Retarget and merge next (step 3) |
| 171, memory layout and climate solver | Left out | Its climate solver dries worlds systematically and brings grain earlier, and no faster late Chronicles was shown at a comparable workload. Keep its audit. Anything taken from it later comes one change at a time, with identical histories |
| 136, full technology web (draft, documents) | Left alone | Ideas for step 12. Its stages must not become a ladder |

## What the research says

- **Farming comes at once.** Under the game's rules, farming begins in year 2 in the typical world and the median world has lived in 2.8% of the land it can reach by year 500 ([the baseline](research-baseline.md)). Worlds start alike. That is the largest obstacle to histories worth comparing.
- **The refined early peoples fix most of it.** On twelve unseen seeds, half of all food is grain in year 248 instead of year 4, and 34.5 regions are held at year 500 instead of 12. Two of the twelve missed the signal and a third ended with far fewer people ([Dawn of Peoples](dawn-of-peoples.md)).
- **Late worlds are still alike in another way:** every baseline world has workshops by year 1,000, and none has steam.
- **Nobody had tested what people see.** All of this measures histories, not whether anyone can find or follow them.

## The next pull requests

Subsequent work goes to `main`, stands alone, and can be undone. The earlier game is frozen on `archive/game-era`; the original sprint branch is historical. Steps 1 to 6 make a world readable, 7 to 10 settle what may be changed and take the old game out, 11 to 16 deepen the histories and the land. The order within a group can change after play.

1. **This one.** The direction, and Chronicles as a world to watch.
2. **The ready-made world begins the same every time.** Its planet's clock runs while the game waits for it, so a busy machine can start its people a little earlier or later and give another history (see [Evidence](#evidence)). Hold the clock until the age of life begins. Small, but it changes the recommended world once, so it is Connie's to approve. *Independent.*
3. **The Historical Atlas** (PR 168), integrated during branch consolidation: its page and time slider join Planet, Region and Place in PR 172.
4. **Names and marks by height.** From orbit: peoples and wonders. From a region: its few great places, roads and rivers. Close up: everything. Ranked by importance, not by room on the screen. *Needs 3, which changes the same marks.* Judge it by the number of names at three fixed views.
5. **Regions as places.** A region has a name already; give it a page: its land, who lived there and when, what it makes, what happened. A region's history is what people can hold in mind when villages are too many. *Needs 3 and 4.*
6. **A memory that lasts, and events that explain themselves.** The record keeps 240 entries and drops the rest, so a town of 20,000 can have nothing to tell of 400 years. Keep what shaped a world for good, group it into stories (a war, a migration, a drought and what it caused), rank by what changed, and walk from cause to effect on the map. Replaces urgency in the news. Needs a save version. *Needs 3.*
7. **Intervention experiments.** The alternatives below as switches in Sandbox, on the same saved worlds, for Connie to play. *Needs 1. Decides 9 and 10.*
8. **Take out promises, challenges, the Flame and the Spare Bowl.** Keep the comparison of two futures. Same seed, same history, checked on at least six seeds. Needs a save version. *Needs Connie's word that the setting is no longer wanted.*
9. **Take out the purses.** Mana and Acumen leave the core; milestones stay as events; powers lose their prices. *Needs 7 and 8.*
10. **Modes become Watch and Experiment.** One set of rules, no purse, old saves refused clearly or read once. *Needs 7 and 9.*
11. **Early peoples.** Connie plays the demonstration worlds; if the model is adopted, it becomes the default once the three worlds that did badly are understood, and today's rules stay selectable for comparison. *Needs 6, so that the slow age can be read, and Connie's decision.*
12. **Cultures, institutions, people and chance.** Measure how much of a world's course each explains today by rerunning one planet with different seeds for people alone. Then deepen the weakest. Notable people arise by themselves. *Needs 9 and 11.*
13. **Cliffs, coasts and volcanoes.** The playtest's sheer walls, cone and steep docks, at the source: the carved relief and the sites that towns choose. Ordinary coasts first. *Independent.*
14. **Towns that take the ground.** No ruler-straight rows along an edge, roads that climb as roads do, harbours only where a boat can land. *After 13.*
15. **Branch a world.** Save a moment, change one condition, run both, and compare them in the atlas. *Needs 3, 7 and 10.*
16. **People who did not build it.** Six people explore for half an hour each, unaided. What did they find, and can they say why it happened? *Any time after 6; again after 15.*

## What may be changed after the age of life

Not decided. Each is an experiment on the same three saved worlds, and the question is the same: *did it make you more curious about the world, or busier?*

| | What you could do | What it would teach | Risks | What exists |
|---|---|---|---|---|
| **A. Watch only** (today's default) | Nothing. Choose the planet, and look | Whether the histories hold attention by themselves | Nothing to try out | All of it |
| **B. Change conditions** | Rain, rivers, land, ore, wild kinds. Free, with what followed shown | Cause and effect through geography | Becomes tending again if the world asks for help; small acts became footnotes in the playtest | Sandbox |
| **C. Direct inhabitants** | Ask a people to move, settle, trade or make peace | How much institutions and people matter | The closest to the game Connie turned away from; easily decides history for them | Parts of Acumen: envoys, councils, callings |
| **D. Branch a history** | Take a moment, change one thing, and compare two worlds | Contingency, most directly | Costs twice the computing; needs the atlas to compare | The Flame's two futures, saves, the research runner |

B and D fit "an alternate-history simulator" best on paper. That is an opinion to test, not a plan.

## From the playtest, for later

Seen again in this sprint's pictures: houses in ruler-straight rows along cliff edges, sheer walls of terrain that look cut, a volcano like a placeholder cone, a dock and road on a steep coast. They are steps 13 and 14. The riverside village was the promising one: build from what makes it work. Too many labels is partly answered here and properly in step 4.

## Evidence

The same save (seed 7, year 400), the same camera, before and after. The save was made on the untouched base.

| | Before | After |
|---|---|---|
| Orbit | ![](simulation-first/orbit-before.jpg) | ![](simulation-first/orbit-after.jpg) |
| Region | ![](simulation-first/region-before.jpg) | ![](simulation-first/region-after.jpg) |
| Close | ![](simulation-first/close-before.jpg) | ![](simulation-first/close-after.jpg) |

A first session through **New Game**, at 1280 by 720: the ready-made world, arriving, visiting, thirty years later, an event at its place, and naming a people.

![](simulation-first/first-session.jpg)

**What the pictures also show.** The land and its marks are the same in both. Only four towns have names in this region, so the lower limit on names changes nothing here; it acts in crowded views. The news still lists small things. Yosas Haven has nothing to tell of 400 years, which is step 6.

### Checks

| Check | Result |
|---|---|
| Native tests | All 815 pass, two of them new |
| Checked native tests | All 323 pass |
| Script check, brush, smoke, opening, audio | Pass |
| Flow test | Passes, after two failed runs. In the first my new section named a button wrongly; in the second four of its checks looked a frame too early or for the wrong words. The game was not changed to make them pass |
| A first session through the title's **New Game**, in the real window | Every step worked: arrive, visit, 30 years, report, World, 100 years more, three heights, an event, the record, naming, Sandbox |
| Histories against the base build | Identical people, record and Mana 30 years after the first people and 20 years after year 400 |
| Watched against managed; a jump against ordinary running | The same people in the same places. A jump adds its own line to the record, as it did before |
| Camera: nobody looking, home, the far side, orbit, 15 years each | One and the same save, byte for byte. The core is not told where the camera is, so this could only fail if that changed |
| Save and load | A save does not say whether it was watched. The save version is unchanged, and the base's save opens |
| A save with a Flame still burning, opened as a watched world | The World page leads to the Flame, and it opens. Until it ends no years can be let pass |
| How often time stops for a watcher | Once in the first 61 years of the ready-made world, and not at all in 50 years from year 400 |

Most of the flow test plays with the management layer on, so the retired mechanics stay covered until they are removed. A new section plays the same world watched, and then turns the layer back on.

The suites were slower than usual because I ran several at once. The flow test, run alone, took 281 to 293 s against a usual 180 s. PR 171 reports 278 s on this base, so the slowness looks inherited; I did not measure the base myself.

### Found on the way

- **The ready-made world does not always begin the same.** In six headless starts, five arrived with the planet 4,468,262,847 years old and one 143,634 years younger. The odd one was on the untouched base. Two sessions of this build had 538 and 557 people at year 31, which a different start would explain. From a save, a world repeats exactly. Step 2.
- **The record forgets.** It keeps 240 entries. Step 6.

### Not checked

- Nobody but the author has used it. Whether this makes the world more inviting is Connie's to judge.
- No frame rates were measured. Building the World page took 11 to 16 ms in the year-400 world of 54 settlements. It is rebuilt every five years while time runs, so at a year a second that is one long frame every five seconds. Larger worlds were not tried.
- Worlds with several peoples, war, or thousands of villages were not looked at with the new pages.
- Linux, other graphics presets and large text sizes were not looked at.
