# Living Resources

Part of [the next level](the-next-level.md), Agency track, assignment 11. Playtest findings 4 ("the player needs more meaningful ways to direct a society") and 13.

The brief this sprint started from is in the history of this file (`living-resources-kickoff.md` at `48bb18d`). Source commit: `48bb18d` (main), branch `t3/living-resources-mechanic`. Built Dec 16, 2026 on Windows (MinGW), Godot 4.7.2. Not committed.

Connie's decision, asked in the brief: the mechanic belongs in the game, and the player may spread species. Both yes.

## The player experience

Each world now has its own wild ancestors of crops and herd animals, in places decided by its seed and climate. A people can sow only a crop it holds or finds wild where it lives, and herd only an animal it holds or finds wild. What a people holds sets what its fields and herds yield, and whether it can pull a plough.

Worlds now differ in what their land offers. On seed 22 the first people find a cool-country grain, a great grazer and a hill flock within reach. They sow from the first years and herd from year 476. On seed 1 they find only a hot-country grain. They never herd before year 1500, because every animal lives at least 5,000 km away.

Kinds spread from people to people: between neighbours and along trade, wherever the land takes them. A kind goes only where its climate fits, so it spreads more easily along a band of latitude than across one.

A new power, **Let wild life spread** (`Ctrl+9`, in the **Life** tab), lets a wild plant or herd animal cross a barrier, such as a strait, a desert or a range, into new land nearby. `X` switches between plant and herd. The preview names the kind, where it comes from, how it crosses (on the wind and by birds, on a current, over a land bridge or over winter ice), and who could take it up. Thirty years later the record says how many places live by it.

A tenth society view, **Crops and herds** (`Alt+0`), shows where each kind grows wild across the planet, hatched in its colour, and the crop and herd each place lives by. Fields show their crop: wet paddies for the marsh grain, tuber beds for the root crop, and reddish straw for the hot-country grain.

## The kinds

Seven wild ancestors and one stand-in for the land's own plants (`living.h`, `kKindTable` in `living.cpp`). They are drawn from roles on Earth, but none is an Earth species:

| Kind | Role | Earth's nearest | Fields | Floodplain | Herd | Thrives (°C, mm a year) | Lives (°C, mm a year) |
| --- | --- | --- | --- | --- | --- | --- | --- |
| cool-country grain | cereal of cool, dry-summer lands | wheat, barley | 1.0 | 1.0 | – | 5–16, 300–900 | −1–22, 200–1,500 |
| hot-country grain | drought-hardy cereal of hot lands | sorghum, millets | 0.9 | 0.9 | – | 16–28, 350–1,000 | 10–33, 200–1,700 |
| marsh grain | cereal of wet, warm land and floodplains | rice | 1.0 | 1.0 | – | 18–30, 1,300–4,000 or any floodplain | 12–34, 800–6,000 |
| root crop | starchy root of the wet tropics | yam, taro, manioc | 1.0 | 0.7 | – | 12–27, 1,100–4,000 | 4–31, 700–6,000 |
| hill flock | milk and wool on dry hills | sheep, goats | – | – | 0.9 | 0–22, 200–800 | −6–30, 120–1,400 |
| great grazer | milk, meat and a plough's draught | cattle | – | – | 1.0 | 4–26, 400–1,300 | −2–32, 250–2,000 |
| cold-country herd | milk, meat and hides in the cold | reindeer, llamas | – | – | 0.8 | −10–4, 180–900 | −16–10, 100–1,500 |
| garden plants | lesser local crops any settled people may tend | sunflower and goosefoot of eastern North America, taro and banana of New Guinea's highlands | 0.65 | 0.65 | – | 6–30, 450–4,000 | −2–36, 250–7,000 |

- **Fit** (`living::fit`) is 1 where a kind thrives, 0 outside where it lives, and smooth between, for annual mean temperature times annual rain. A floodplain waters any plant to at least 0.85 and the marsh grain fully.
- **Below a fit of 0.3** (`kUseFit`), no one sows or herds it there.
- **A kind's yield** is measured against the land's own fields, floodplain or herds (`people.h`). Each kind's best use yields 1, as the one universal crop did before this sprint. The others yield less.
- **Fit trims the yield** by `0.6 + 0.4 × fit` (`fit_share`). The land's own yields already follow its climate, so fit only trims them. A first version multiplied by fit itself and counted climate twice.
- **A plough** needs a great grazer that fits the land at 0.5 or better.
- **Fibre crops and disease** are not modelled (see Left for later).

## Native areas

`place_ranges` runs once, when Part 2 begins. It places up to three ranges for each wild kind:

1. **The homeland's plant**, placed first:
   - **Which plant:** the one that would feed most on the fields and floodplains within 200 km of the opening's bands, among plants that grow wild where every band lives. If none does, the best near them.
   - **Its hearth:** centred on the bands' middle where the plant thrives there; otherwise where it fits best within 190 km. Its range always covers the start.
   - **Why:** without this, 21 of 30 seeds had no plant within 1,500 km of the homeland. A first version weighed the single best cell within 450 km, often a river delta, and on the test grid it picked a marsh grain that did not grow where the bands lived.
2. **Each kind's hearths.** The seed decides how many: none 15% of the time, one 40%, two 30%, three 15%. Each is drawn, weighted by fit, among land cells where the kind fits at 0.85 or better and at least 2,500 km from its other hearths.
3. **Each range's radius.** Drawn from 380 to 820 km for plants and twice that for animals, which roam.

A cell is **wild** for a kind if it lies within a range's radius and the kind fits there at 0.4 or better. The per-cell bits are rebuilt from the ranges, never saved.

Garden plants have no range. They fit nearly anywhere with fields.

Over seeds 1 to 30 (`"wild ancestors near the homeland, by seed (diagnostic)"`):

- **Plants:** every homeland has one within 1,500 km, and six have two. On the 24 seeds with one, it is the cool-country grain on 17, the root crop on 4, the marsh grain on 2 and the hot-country grain on 1.
- **Animals:** eleven seeds have one within 1,500 km, and seed 22 has two.
- **The rest:** most seeds' other ranges lie 5,000 to 15,000 km away.

## Domestication and spread

All of it runs yearly, at the harvest (`yearly_living` in `living.cpp`), and every draw is deterministic from the seed, year, group and kind.

- **Taming in a wild range:**
  - A settled village living where a wild plant grows tames it at 5% a year, if the plant fits its land.
  - Anyone living where a wild animal runs tames it at 5% a year, if the animal fits.
  - The first to tame a kind anywhere is recorded as a world first. The first in each people is also recorded.
- **Sowing:** at the end of the lean season, a wintered village that does not farm may sow the best crop it holds or finds wild. Its grain is `fields × field factor + floodplain × flood factor` for that crop. A village with no crop keeps gathering, however good its land.
- **Herding:** a band may turn to herds only with an animal it holds or finds running wild. Its herd yield scales by the animal.
- **Garden plants:** a wintered village with field land, where no crop it holds or finds wild will grow, comes to tend garden plants at 1% a year. They yield about two-thirds of a real grain.
- **From neighbours:** a group learns a kind held by anyone within 200 km at 6% a year times the kind's fit where the group lives.
- **Along trade:** a kind passes in both directions along an open trade link at 12% a year times its fit at the end it reaches.
- **With migrants:** a new group founded by another carries everything its parent held.
- **Crop and herd:** each group's crop and herd are the kinds it holds that would feed most on its land (`crop_of`, `herd_of`). They are recomputed yearly and when a group moves.

A kind goes only where it fits, so it runs fast along a climate band and stops at its edge. The model has no separate east–west rule: climate on these planets changes mostly with latitude, so the axis effect comes from the climate bands.

## The power: Let wild life spread

Tool 17 (`powers::kSpreadTool`), `PlayerTool::Spread`, `Ctrl+9`. It follows the Powers That Grow rules (`plan_spread` in `living.cpp`, `use_power` in `powers.cpp`).

- **Target:** known land.
- **Plant or herd:** `X` switches. The plan picks a kind of that class that:
  - fits the target at 0.4 or better;
  - does not already grow wild there;
  - has a range whose edge lies at least 120 km away, so there is a barrier to cross;
  - lies within 1,600 km for seed (wind, birds, currents) or 900 km for herds (land bridges, ice).
- **Which kind:** the candidate that would reach the most people within 320 km who lack it and whose land it fits, weighed with how well it fits the target and how short the crossing is. People whose land it would feed better count ten times those who would merely take it up.
- **Price:** `scaled_cost(40, everyone who could take it up)`. It is 40 over empty land, 74 over 18,000 people, 133 over 95,000 and 241 over 440,000 (from the runs below).
- **Limits:** at most 12 spreads a game. A place where every fitting kind already grows wild is refused ("already grow here"), and so is land no range can reach or where no kind of that class fits.
- **Preview:**
  - the kind and its wild form;
  - how far it comes and how it crosses;
  - the places and people who could take it up, and how many of them would eat better than now;
  - for up to six places, what their land feeds before and after;
  - the new range drawn on the map.
- **Effect:** a new range of 320 km radius around the target, with its source kept. Nobody is taught anything: people near it tame it, or learn it from neighbours, at the usual rates.
- **Record:** an Intervention entry ("You let the wild X into …"). After 30 years it reports how many places within four radii live by the kind, how many people that is, and how many more places than when it came.

## Changes to food and ways of life

- `cell_land` (culture.cpp):
  - A farming cell feeds `fields × field_factor + floodplain × flood_factor + gathering`.
  - A herding cell feeds `herd × herd_factor + gathering`.
  - The factors come from the group's best kind for that use. They are 0 with nothing tamed, so such a group gathers.
- `survival_gather` takes the group's herd factor, and `mobile_way` needs one above 0.
- The plough's fit is 0 without a draught animal.
- Relocation and travellers use the factors of what the group carries.
- **Existing games stay playable.** A save from before version 36 has no living section. On load, ranges are placed around the old homeland. Every farming group gets each kind that fits its land, plus the best-fitting plant if none does, and herders get the animals that fit theirs. Nothing in such a game stops farming.

## The runs

Each run goes from the commit to year 1500 on the default start (`"living resources over a long game (diagnostic)"`, `SOCIETAS_SEED`, `SOCIETAS_YEARS`, `SOCIETAS_SPREAD`). "Before" is `48bb18d` with the same diagnostic loop (a scratch copy, not committed).

### A rich world and a poor one

| | Seed 22 before | Seed 22 now | Seed 1 before | Seed 1 now |
| --- | --- | --- | --- | --- |
| Ancestors within 1,500 km of the homeland | – | cool-country grain, great grazer, hill flock | – | hot-country grain |
| People in year 500 | 441,000 | 363,000 | 56,000 | 69,000 |
| People in year 1000 | 9.73 million | 6.60 million | 2.82 million | 3.04 million |
| People in year 1500 | 21.8 million | 13.9 million | 11.6 million | 10.0 million |
| Groups farming / herding / foraging in 1500 | 3,860 / 376 / 122 | 2,959 / 261 / 254 | 2,391 / 405 / 209 | 2,982 / 0 / 426 |
| First farming | year 2 | year 2 | year 2 | year 2 |
| First herders | year 339 | year 476 | year 752 | never |

- **Seed 22:**
  - The cool-country grain is sown from year 2.
  - The great grazer is tamed in year 202, 109 km from the homeland, and the hill flock in year 287, 265 km away.
  - By 1500 every group holds the grain, 2,051 hold the hill flock and 2,786 the great grazer.
  - The grain does not fit the warm, wet lowlands. Their villages farm garden plants, which they took up from year 241.
- **Seed 1:**
  - The hot-country grain is sown from year 2. Garden plants first appear in year 593, where the grain will not grow.
  - No animal is within reach, so no one herds. Before this sprint, herding began in year 752, and 405 groups herded by 1500.
  - At year 1500, 426 groups still forage, against 209 before.

The previous model let every village sow a universal crop that fit everywhere. Both worlds are smaller now in year 1500, by 36% (seed 22) and 13% (seed 1). Seed 22 has the richer start, but its grain suits only cool, dry country, and its warm lowlands make do with garden plants.

The first seed 1 run, before the homeland fix above, had only a marsh grain that grew on floodplains. It reached 8.6 million.

The runs went four at a time, so their speeds are not comparable; the planetwide timing below is.

### Letting a crop across a barrier

Most worlds give the power little to do. The diagnostic plays as a player would. Every ten years from the given year, it plans a plant spread at every place and picks the one whose preview shows the most people eating better. On seeds 1 and 22 nothing qualifies: the only plants within reach are ones people already hold.

Seeds 9, 17 and 24 have a hot-country grain range within reach. The clearest case is **seed 9** in year 800. The diagnostic chose the hot-country grain, from 1,590 km away, onto the lake shore of Tateit. The price was 240.8 mana; 72 places (439,700 people) could take it up, and 9 of them would eat better than before.

| Seed 9 | Without the spread | With it |
| --- | --- | --- |
| Hot-country grain first tamed | never | year 801, 490 km from the homeland |
| Places holding it in 1500 | 0 | 795 |
| Cold-country herd first tamed | year 1466 | year 1453 |
| Places holding the cold-country herd in 1500 | 438 | 247 |
| People in year 900 | 3.55 million | 3.55 million |
| People in year 1200 | 7.61 million | 7.62 million |
| People in year 1500 | 10.27 million | 10.33 million (+0.6%) |

After 30 years, the record said: "14 places live by the hot-country grain near where it came (39,900 people), 14 more than when it came."

Other spreads:

| Seed and year | Into | Price | Could take it up | Would eat better | 30 years on | People in 1500, with / without |
| --- | --- | --- | --- | --- | --- | --- |
| 9, year 400 | the river valley of Tateit | 73.9 | 24 places (18,200 people) | 2 places | 7 places (6,100 people) | 10.19 / 10.27 million |
| 17, year 400 | the forest of the homeland | 132.5 | 54 places (94,800 people) | 1 place | 4 places (150 people) | 8.20 / 8.02 million |
| 17, year 800 | the river valley of Seiseidik | 144.2 | 75 places (118,500 people) | 11 places | 21 places (2,320 people) | 8.02 / 8.02 million |

In every run, the spread changes what people grow and when they first herd. On seed 17 at year 400, 2,631 places hold the hot-country grain by 1500 against 932 without the spread, and no one herds at all.

It changes how many people there are by 2% at most. Most places the grain reaches already have the homeland grain or garden plants, which feed nearly as well, so few eat better. This is a finding for Connie (below).

### On the planetwide save

20 years from `planetwide_seed1_y1300.societas` (saved before version 32, so it also exercises the old-save grant), `"years from a save"`, each build run twice in turn:

| Build | Milliseconds a year | Simulated years a second | Villages at the end |
| --- | --- | --- | --- |
| `48bb18d` | 193.3, 193.5 | 5.2 | 2,078 |
| This branch | 197.1, 196.1 | 5.1 | 2,095 |

The yearly pass costs about 3 ms a year, 2%. Most of it is the neighbour scan, which looks at the cells within 200 km of each group that lacks a kind that fits its land.

## Facts, and where the game bends them

From *Guns, Germs, and Steel* (Diamond, 1997):

- **Wild ancestors were unevenly spread.** Of the 56 largest-seeded wild grasses, 32 grow wild in the Mediterranean zone of West Asia and Europe, 6 in East Asia, 5 in Mesoamerica, 4 in sub-Saharan Africa, 4 in North America, 2 in South America and 2 in northern Australia. Of the 14 large mammals domesticated before 1900, 13 are Eurasian; the llama and alpaca are the only ones from the Americas.
- **Domestication arose independently in a few centres:** the Fertile Crescent, China, Mesoamerica, the Andes and Amazonia, the eastern United States, the Sahel, tropical West Africa, Ethiopia and New Guinea.
- **The axes:** Eurasia runs east–west, so crops spread along the same day lengths and climates. The Americas and Africa run north–south, and crops crossed them slowly. Farming reached Europe from Anatolia at about 1 km a year.

From Diamond's critics, the facts the game keeps:

- **Most lands had something.** Diamond counts the lesser centres too; his critics stress what they show. Eastern North America domesticated sunflower, sumpweed and goosefoot on its own. New Guinea's highlands tended taro and bananas by about 7,000 years ago (Kuk Swamp). The game's garden plants stand for these: weaker, slower, but everywhere.
- **Crops adapt.** Maize spread north over thousands of years as farmers bred it for longer days. The game leaves this out (see below), so its axis effect is sharper than Earth's.
- **Spread is people.** Farming moved with migrants and by neighbours copying them, not only along trade. Migrants carry their kinds, and neighbours learn them.
- **Environment is not destiny.** Institutions, choices and chance matter. The game's peoples still decide where to go, whether to sow and whom to trade with; the ancestors only set what is possible.

The bends, each a choice for play:

- **Seven invented kinds,** not Earth's dozens. Each stands for a role, so players can learn them, and they can look strange on a strange planet.
- **Native areas come from the seed and climate,** not from the eons' life. The genesis sprint can replace `place_ranges`' draw (see below).
- **The homeland always has one plant,** and it grows where the first people live. On Earth, some people's homelands had none. In the game, a first people with nothing to sow would wait centuries for garden plants.
- **Spread is fast.** A kind crosses 200 km in about 17 years between neighbours, against Earth's 1 km a year. A game reaches year 1500 in the time Earth took for ten thousand years.
- **Climate is annual mean temperature and rain.** Day length, frost dates and soil are not modelled. Kinds do not adapt as they spread.
- **No disease rides with the herds,** though in the book it is half the story of Eurasia's advantage.

## For Connie

- **The default worlds are smaller.** By year 1500 they have 13% (seed 1) and 36% (seed 22) fewer people than before. That means smaller towns, fewer great cities, and less mana income, which follows people. The levers, if the worlds should be larger:
  - garden plants' yield (0.65) and how soon villages tend them (1% a year);
  - the fit floor (0.6);
  - more hearths a kind;
  - wider climate bands.

  I kept the mechanic's contrast rather than tune it away.
- **The spread power changes history more than numbers.** It moves which crops people grow and when they first herd, but changes how many people there are by 2% at most. Most ancestors lie far beyond the 1,600 km a seed can cross. Where a kind is in reach, the homeland grain or garden plants already feed most of the land nearly as well. Ways to make it matter more:
  - let a spread carry a kind people lack entirely, such as an animal to a world without herds (seed 1 has none within 5,000 km);
  - make the reach longer;
  - widen the gap between garden plants and a real crop;
  - let disease ride with herds.

## The map view and fields

- **Ledger view 9** ("Crops and herds", `ledger.cpp`), four bytes a cell:
  - **R:** wild bits for the whole planet;
  - **G:** the crop + 1 of farmers within reach 2 of their place;
  - **B:** the herd + 1 of herders and of farmers who keep herds.
- **The globe** (`globe_common.gdshaderinc`, view 9) hatches wild ranges in their kind's colour, two kinds alternating where they overlap. A place's crop is solid and its herd striped over it.
- **The legend** lists each kind's colour from `society_rules().living_kinds`.
- **Fields** (`sim_places_view.cpp`, `farmland.gdshaderinc`) get the crop in bits 3 to 5 of the farm layout flags:
  - marsh grain: wet, glinting paddies;
  - root crop: mounded tuber beds;
  - hot-country grain: reddish millet straw.

  The cool-country grain and garden plants keep the climate guess from Fields That Fit the Land.

No screenshot of the view was taken. The flow test checks that `Alt+0` selects it and that its picture has wild pixels.

## The save

Version 36 (`kSaveVersion`). It adds an appendix section (`living::State::save`), written after the powers:

- whether ranges were placed;
- each range (kind, cell, radius, years, source, record, places before, told);
- each first taming;
- each group's tamed bits, one byte per group.

The load refuses:

- a range of an unknown kind;
- a cell off the grid;
- a source not earlier in the list;
- a non-finite number;
- more ranges than the limits allow;
- tamed bits for a group count that does not match.

Older saves load without the section, and the old-save grant above applies. `simulation_test.cpp`'s legacy test peels off the section first. The near-life fixture (`sim/tests/data/near_life_level4.societas`) was rewritten at version 36.

## For the genesis and fields sprints

**A Genesis Worth Playing:**

- `living::place_ranges(state, world, now, home_cell)` is the one place native areas are decided. It reads only the seed, the climate and the homeland.
- To let the eons decide, or the player shape them, replace the hearth draw with one from the eons' life spread (`eon.h`). Keep the homeland's plant guarantee, or show its absence as a hard start.
- `Range` keeps the year it was placed and whether it is native, so a genesis power could place ranges before Part 2 with the same save.

**Fields That Fit the Land** and later field work:

- Each group's `crop` and `herd` (−1 for none) are in the group dictionary from `SimCore`. The places view passes the crop to the farm layout.
- Pastures don't yet show the herd: the hill flock, great grazer and cold-country herd could each have their own animals and fences.
- The cool-country grain and garden plants could get their own look.

## Checks

- **Native suite** (`build/sim_tests.exe`, run alone):
  - **First run:** stopped in "the opening remembers a moved river's flood". With the homeland's only plant a marsh grain, no flood on the moved course became a story by year 580. The homeland fix (above) restored it with no change to the test.
  - **Second run:** stopped in `society_test.cpp`, with two causes:
    - "Acumen: a birth survives a save" corrupts the byte just before the sections that follow the finds. Its list of those sections stopped at capabilities, and the new living section moved the byte it hit. It now lists every later section, the new one included.
    - The scripted seed-1 opening scenarios (steered weather, the Flame, the shared fire) failed on exact outcomes. A season-by-season trace against `48bb18d` showed the second village could not sow: the homeland's plant (a marsh grain) did not grow where it lived. After the homeland fix, the opening matches `48bb18d` season for season (318.8 people after 20 seasons), and all 23 cases in the file pass unchanged.
  - **Final run:** 436 of 437 test cases pass, 62 skipped (diagnostics). The failure was "opening survival can support a herding village on dry grass": no wild flock lived on its made-up steppe. The test now places a hill flock range on the pasture, and its checks are unchanged; `survival_test.cpp` passes 5 of 5. The whole suite was not run again after that one change.
- **New tests** in `living_test.cpp`, 10 of 10 passing (and two skipped diagnostics, the long run and the seed survey):
  - climate fit;
  - native areas on seeds 1 and 22: bounds, fit, spacing, wild bits, the homeland's plant covering most of the opening's people, the same twice and different by seed;
  - a village sows only a crop it holds or finds wild, and carries it to a new group;
  - garden plants come slowly where no crop fits, never where one grows wild, and yield less;
  - a band herds only an animal it holds or finds wild;
  - the crop sets the yield, and the plough needs the great grazer;
  - spread along trade, never to land the kind doesn't fit, with its record;
  - the power: refusals, the price, the plan, the new wild range, the refusal to repeat, and the follow-up after 30 years;
  - the save round trip, and a range with a bad source refused;
  - a save from before this sprint gets ranges, and its farmers and herders their kinds.
- **Other changed tests:**
  - the hand-made farmers and herders of `made_up_land.h` and the society, settlements, trade, river trade, memory and loop tests hold every kind;
  - the legacy save test in `simulation_test.cpp` peels off the living section;
  - the near-life fixture was rewritten at version 36.
- **Smoke and flow test** (`tools/smoke-test.ps1 -NoBuild`, on the final DLL):
  - **First run:** the flow test failed to parse, because the new spread check reused the name `sp`.
  - **Second run:** passed, with 527 checks. They include `Alt+0` showing the crops and herds view with wild pixels in its picture, the dock's 18 tools, and a herd's spread previewed at the homeland.
- **Diagnostics:** the runs and the planetwide timing above. The scratch copy of `48bb18d` used for "before" is not part of this change.
- **Not done:** no screenshot of the map view or the fields, and no playtest with a person. The question for a playtest: do players notice what their world lacks, and want to bring it?

## Changed files

- **Core:**
  - `living.h` and `.cpp` (new);
  - `people.h` (`Group::tamed`, `crop`, `herd`);
  - `society.h` and `.cpp` (the living state, the yearly hook, founding, the save section, the start, `PlayerTool::Spread` and its reach);
  - `society_internal.h`, `survival.cpp` (sowing, herding, relocation and travellers by kind), `culture.cpp` (land by kind, the plough's draught);
  - `powers.h` and `.cpp` (tool 17, `PowerPlan::kind`, `source`);
  - `simulation.h` and `.cpp` (version 36, syncing after a spread);
  - `ledger.h` and `.cpp` (view 9).
- **Bindings:** `sim_core.cpp` (group crop, herd and tamed; the spread's rules and kinds; the preview's kind), `sim_internal.h`, `sim_places_view.cpp` (the crop in the farm flags).
- **Game:**
  - `main.gd` (tool 17, `Ctrl+9`, `X` for plant or herd);
  - `controls.gd` (`Alt+0`);
  - `globe.gd`, `palette.gd`;
  - `ui/part2_hud.gd`, `ui/icons.gd` (sprout), `ui/society_legend.gd`;
  - `globe_common.gdshaderinc`, `farmland.gdshaderinc`;
  - `tests/flow_test.gd`.
- **Tests:**
  - `living_test.cpp` (new);
  - `made_up_land.h` and the society, settlements, trade, river trade, memory and loop tests (their hand-made farmers and herders now hold every kind);
  - `society_test.cpp` (the Acumen save's corrupted byte), `survival_test.cpp` (wild flocks on the steppe), `simulation_test.cpp`;
  - the near-life fixture.
- **Docs:** this report, README, architecture, design notes, roadmap, the sprint index and the next-level plan.

## Left for later

- **Pastures don't show the herd.** Only fields show the crop.
- **Fibre crops** (flax, cotton) are not modelled. The economy's `kFiber` still comes from the land alone.
- **Disease with herds,** the book's other half, could ride with the great grazer and the hill flock. The plague of Powers That Grow is the machinery to start from.
- **Kinds don't adapt** to new day lengths or climates as they spread.
- **`X` switches only between plant and herd.** The plan chooses the kind. Letting the player choose a kind would need a picker in the dock.
- **Where people go doesn't read crops.** Moving and founding (`way_for`, `best_land`, and the ways of life in `peoples.cpp`) still score land as if any crop grew there. The group then lives by what it actually holds. The goods in `economy.h` (`kGrain`, `kLivestock`) don't tell kinds apart either: grain is grain.
- **A playtest** with a person has not been done. The question for it: do players notice what their world lacks, and want to bring it?
