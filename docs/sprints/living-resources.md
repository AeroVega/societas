# Living Resources

Part of [the next level](the-next-level.md), Agency track, assignment 11. Playtest findings 4 ("the player needs more meaningful ways to direct a society") and 13.

The brief this sprint started from is in the history of this file (`living-resources-kickoff.md` at `48bb18d`). Source commit: `48bb18d` (main), branch `t3/living-resources-mechanic`. Built Dec 16, 2026 on Windows (MinGW), Godot 4.7.2. The first part is commit `dfaf64d`. The second part (pastures, settling, herd sickness and fibre plants; see [Second part](#second-part-pastures-settling-herd-sickness-and-fibre)) is built on `dfaf64d` and not committed.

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
- **Fibre plants and herd sickness** came in the second part (below).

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
- **Disease rides with the herds** since the second part, with its own bends (below).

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
  - let disease ride with herds (done in the second part; it changes which peoples suffer, not the spread power's reach).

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
- Pastures show the herd since the second part (`places_view.gd`, `KIND_HERDS`).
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

- **Wool is not counted.** A herd gives no fibre (see the second part, and the options in the third). Done in the fourth part: wool is its own good.
- **Sickness rises only from herds.** Crowd sickness from wild animals, and sickness that arises from other causes, are not modelled. Being seasoned never fades, even in a small place cut off for generations. (The fourth part lets it fade where a sickness dies out.)
- **Only temperature adapts.** Rain tolerance, day length and soil don't.
- **`X` switches only between plant and herd.** The plan chooses the kind. Letting the player choose a kind would need a picker in the dock.
- **Carrying losses don't tell kinds apart.** A load of root crop loses as much on the road as a load of grain.
- **A playtest** with a person has not been done. The questions for it: do players notice what their world lacks, and want to bring it? Are herd sickness's toll and frequency right?

## Second part: pastures, settling, herd sickness and fibre

Asked for after the first part was committed (`dfaf64d`): "Pastures show their herd. Where people move and settle considers crops. Chance of diseases riding with herds. Add fibre crops."

### The player experience

- **Pastures show their herd.** A herding village's pens hold the animals of its own herd kind. The hill flock is sheep and goats, the great grazer is cattle, zebu or buffalo by climate, and the cold-country herd is reindeer, camels, yaks or llamas by biome and height. A farming village that keeps no herd keeps only fowl. A village that keeps two kinds may show the second in its lesser pens.
- **People settle where what they hold will feed them.** Pioneers, voyagers, people fleeing raids, hungry groups and new villages weigh land by what their own crops and herds, or the kinds wild there, would feed. Before, they weighed it as if any crop grew anywhere.
- **Herd sickness.** Where a crowded place keeps a herd, a sickness from that animal may arise. It passes along trade and to neighbours, killing a twentieth of a place whose people keep that herd, and a quarter of a place whose people never kept it. Each place it reaches is seasoned and not struck again. The record names the first rise ("A sickness from the great grazer") and each people it reaches, and the news warns of it.
- **Fibre plants.** Two new wild kinds: a cool-country fibre (flax, hemp) and a hot-country fibre (cotton). A farming village that holds one makes far more fibre. They spread like any kind, the spread power can carry them, and the crops and herds view hatches their wild ranges.

### Rules

- **Pens** (`places_view.gd`): `local_pen(way, biome, h, r, herd)` takes the group's herd (`g["herd"]`). `KIND_HERDS` maps each herd kind and biome to its animals; the old mix by land is kept for a herd that isn't known (−2).
- **Settling** (`living::settle_value`): with no crop or herd held or wild, the land's forage. Otherwise farming value is `fields × best crop factor + floodplain × best floodplain factor + gathering` and herding value `herd × best herd factor + gathering`, for the kinds held or wild in that cell. It chooses the way of life by `way_for`'s thresholds. `best_land` (society.cpp), the hungry move, and the pioneers, voyagers, raid flight and frontier departures in `peoples.cpp` use it. A cheap bound on the land's raw yields skips cells that could never feed the group.
- **Fibre** (`economy::make_rate`): for `kFiber`, a farming group adds `kFibreCrop (6) × fibre yield × fit_share` of its best fitting fibre kind. Wild fibre gives 1.5 to 11.5 a hand; a fibre crop adds up to 6. `makes_well` and `specialty_of` pass the group, so a fibre village can become a fibre maker.
- **Herd sickness** (`living.cpp`, `yearly_sickness`, at the end of the yearly living pass):
  - **Rise:** 0.2% a year in a settled place of at least 2,000 people that keeps an animal fitting its land at 0.3 or better and isn't seasoned to it.
  - **Spread:** 20% a year along an open trade link from a seasoned place, 8% a year from a seasoned place within 200 km. Draws use the start-of-year state, so the order of places doesn't matter.
  - **Toll:** 5% where the place's people keep that herd anywhere, 25% where they never did, times Powers That Grow's plague crowding (0.6 for bands to 1.8 for a great city), at most half, never below the smallest group.
  - **Seasoned:** each group's `ills` bits; a founded group inherits its parent's.
  - **Told:** the world's first rise per kind, and each people's first arrival, as record entries (a problem, with the people before and after) and a warning in the news.

### Facts and bends

- **Facts:** crowd diseases came to people from the animals they kept close (measles from cattle's rinderpest, influenza from pigs and fowl). They need many people living close, came in waves, and left survivors seasoned. Peoples who never kept such herds lost far more; the Americas lost most of their people after 1492 (McNeill 1976, *Plagues and Peoples*; Crosby 1972, *The Columbian Exchange*; Diamond 1997). Flax was sown in the Near East by 9,000 years ago; cotton was domesticated four times (the Indus, Africa, Mesoamerica and Peru).
- **Critics:** the American collapse owed much to the war, slavery and famine that came with conquest (Jones 2003), and some crowd diseases came from wild animals, not herds.
- **Bends:**
  - one sickness per herd animal, rising only from herds;
  - "keeping" is per people: a village of a herding people that keeps no herd itself still counts as a keeper. A first version counted per village, and seed 9 lost 2.67 million people, mostly its own farming villages; per people it lost 536,358;
  - two fibre kinds stand for all fibre plants;
  - **wool is not counted.** A first version gave the hill flock fibre. Herding peoples then became fibre traders, and knowledge spread along that trade: `culture_test` lines 258 and 304 failed (a people learned the plough and canals). An earlier version limited wool to herders and changed seed 1's opening (its second group holds the hill flock), breaking the scripted seed-1 scenarios. Wool is left for later.

### The save

Version 37. The living section adds:

- the sicknesses told (kind, cell, group, people, years, dead);
- each group's tamed bits as two bytes (ten kinds), and its `ills` as two bytes.

A version 36 save loads: tamed bit 7 (garden plants) moves to bit 9, a first taming of kind 7 becomes 9, and the fibre plants' native areas are placed on load (`fibres_missing`). Older saves take the first part's path and get every food and herd kind that fits. The near-life fixture was rewritten at version 37.

### The map view

Ledger view 9's **G** byte now holds the crop + 1 in its low four bits and the two wild fibres (cool, hot) in bits 4 and 5; **R** holds the other seven wild kinds. The globe shader rebuilds nine wild bits from both. The palette has blue for the cool-country fibre and pink for the hot-country fibre.

### The runs

To year 1500 (`"living resources over a long game (diagnostic)"`), on the final rules except the optimisations, which don't change results:

| Seed | People | Herd sickness | Fibre |
| --- | --- | --- | --- |
| 22 (one people) | 13,873,766 | great grazer from year 418, 11,057 dead; hill flock from 455, 16,979 dead; all 3,500 places seasoned | 605 of 2,868 farming places sow the cool fibre; fibre needs met 0.99 with one, 0.83 without |
| 1 | 9,369,493 | none: no herds | none within reach (cool fibre 3,688 km away) |
| 9 (three peoples) | 10,182,093 | cold-country herd from year 1218, 3,009 km from the homeland, 536,358 dead; all 2,307 places seasoned | 1,653 of 1,757 farming places |
| 24 | 10,667,702 | none: no herds | 1,028 of 1,078 farming places |

Seeds 17 and 5 (no herds) reached 7,516,161 and 7,416,094.

### Timing

Twenty years from the planetwide save at year 1300 (`"years from a save*"`, `SOCIETAS_LOAD`), run alternately with a build of `dfaf64d`:

- before the optimisations: `dfaf64d` 198.9 and 197.9 ms a year, this part 215.1 and 214.5;
- **final:** `dfaf64d` 197.3 and 198.0 ms a year, this part 213.8 and 209.8, then 197.7 against 211.8. That is about 14 ms a year, 7% slower.

Timing each piece showed settling and fibre cost about nothing and the sickness pass about 12 ms, nearly all of it the neighbour scan. Three optimisation rounds, the limit:

1. skip cells by the land's raw yields: no gain;
2. skip the scan when no sickness is abroad, and look only at places not yet seasoned against one that is: some gain, noisy;
3. scan from the smaller side (seasoned or not) with symmetric rings: the final figures.

The cost is reported as a miss to decide on, not cut further.

### Checks

- **Native suite** (`build/sim_tests.exe`, run alone):
  - **First run:** 435 of 441. Failures: "bronze needs a second ore", "rain called early" (mana 89.9 against 89.8), "watching alone" (a sickness record entry without `has_before`), and the scripted seed-1 scenarios (steered weather, the Flame's third path, the Flame's handoff). A season-by-season trace against `dfaf64d` showed the split at season 19: seed 1's second group holds the hill flock, and wool raised its fibre. Fixes: the entry got its people before and after; wool was limited to herders. The tests were not changed.
  - **Second run:** 439 of 441. `culture_test` lines 258 and 304 failed: wool made herders fibre traders. Fix: wool dropped. The tests were not changed.
  - **Third run:** 441 of 441, 62 skipped (diagnostics), before the per-people keeping and the optimisations.
  - **Final run** (final code): 441 of 441, 62 skipped, 3,094,289 assertions.
- **New tests** in `living_test.cpp`, 14 of 14 passing on the final code:
  - a fibre plant adds to a farming village's fibre, not to foragers' or herders', and a hot fibre fails at 15 °C;
  - people settle where the crops and herds they hold, or find wild, will feed them (a land of two climates; a wild range raises the value);
  - a herd's sickness rises among crowded keepers, passes on along trade and to neighbours, kills strangers five times as many, spares places out of touch, and is inherited by a founded group;
  - a version 36 save keeps its kinds and gains the fibres' native areas;
  - the save round trip carries sicknesses, `ills` and the new kinds' bits.
- **Smoke and flow test** (`tools/smoke-test.ps1 -NoBuild`, final DLL):
  - **First try:** failed to parse: a second `COLD_BIOMES` constant in `places_view.gd`. Renamed `YAK_BIOMES`.
  - **Final:** passed, 528 checks, with "pens keep the village's own herd" and every herd kind's model in the model check.
- **Not done:** no screenshot of the pens or the view, and no playtest.

### Changed files

- **Core:** `living.h` and `.cpp` (fibre kinds, `settle_value`, `fibre_factor`, herd sickness, the save), `people.h` (`tamed` and `ills` as 16 bits), `society.cpp` and `society_internal.h` (settling, founding, load), `peoples.cpp` (settling), `economy.cpp` (fibre), `ledger.cpp` (view 9), `simulation.h` (version 37).
- **Bindings:** `sim_core.cpp`, `sim_internal.h` (`ills`; each kind's `fibre`).
- **Game:** `places_view.gd` (pens), `palette.gd`, `globe_common.gdshaderinc`, `tests/smoke_test.gd`.
- **Tests:** `living_test.cpp`; `made_up_land.h` and the memory, river trade, settlements, society and trade tests (their hand-made groups hold the food and herd kinds); the near-life fixture.
- **Docs:** this report, architecture, roadmap, design notes.

## Third part: the place panel, kinds that adapt, and goods by kind

Asked for after the second part: "Sickness and fibre should appear in a place's panel. Kinds should adapt as they spread, and grain and livestock goods should tell kinds apart." The owner accepted the second part's 7% cost; a later session is to win it back. Built on `dfaf64d` with the second part, not committed.

### The player experience

- **The place panel** (the pointer over a place, `TradeView.living_lines` and `village_lines`) now says what the place grows, sows for cloth and keeps ("Grows the marsh grain; sows the hot-country fibre for cloth; keeps the great grazer"), how far a kind it lives by is bred ("Their cool-country grain is bred for land 2° colder than its wild kind"), and which herd sicknesses it came through ("Came through the great grazer's sickness: seasoned against it"). Its goods name their kind: "Makes marsh grain, livestock (great grazer)", "Gets grain (root crop)".
- **Kinds adapt as they spread.** A kind a place lives by, grown colder or hotter than it thrives, is bred a little each year for that land. The bred kind travels with migrants, neighbours and trade, so a crop can creep across climate belts its wild ancestor never crossed. The record and news tell the first time each kind grows where its wild ancestor could not ("The cool-country grain, bred for colder land").
- **Grain and livestock carry their kind.** A grain route carries the sender's crop, and with it seed; a livestock route carries its herd, breeding stock and the herd's sickness. A root crop keeps worse in store than grain.

### Rules

- **Breeding** (`yearly_breeding`, after the yearly crops and herds are worked out): for a farming place's crop, a herding or farming place's herd, and a farming place's fibre plant, `Group::adapt` (hundredths of a degree) moves 0.02 °C a year toward the band that would hold the place's mean temperature, never past it, at most 5 °C. The band moves in steps of 0.5 °C (`strain_shift`), so the first step takes 25 years. `fit_for` gives a kind's fit as the group holds it; every use of a group's own kinds goes through it (yields, the crop and herd it lives by, fibre, the plough, settling, sickness).
- **Strains travel:** a founded group copies its parent's; a kind passed along trade or with goods takes the sender's; a kind learned from neighbours takes, of the coldest and hottest strains within 200 km, the one that fits best. A kind tamed from the wild starts unbred. The neighbour pass now considers kinds whose wild fit is too low but that a strain within 5 °C could grow (`fit_reach`).
- **Goods** (`living::goods_kind`): an open grain or livestock route that carried this year or last passes the sender's crop or herd to the taker at 30% a year times its fit there (`kGoodsSpread`), and a livestock route from a place seasoned against its herd's sickness passes it at 40% a year (`kSickLivestock`). A village living by the root crop loses twice as much stored grain a year (`kRootSpoil`).

### Facts and bends

- **Facts:** maize was bred over thousands of years from a tropical grass into a crop of long northern summers; wheat and barley reached Scandinavia and Tibet from the Fertile Crescent. Cereals store for years; yams keep for months and manioc for days unless processed. Scott (*Against the Grain*, 2017) argues that grain, easy to store, count and tax, made early states possible.
- **Bends:** only temperature adapts, standing for day length and season length too; a strain moves its whole band, losing the climate it left; carrying losses on the road are the same for every kind; a village's stored grain counts as its own crop, whatever it buys.

### The save

Version 38. The living section adds the first breds (kind, cell, group, people, year, colder) and, per group, a mask of bred kinds followed by each one's strain. Versions 36 and 37 load with unbred kinds. The near-life fixture was rewritten at version 38.

### The runs

To year 1500, the same diagnostic as before:

| Seed | People (second part) | Bred | Herd sickness |
| --- | --- | --- | --- |
| 22 | 14,402,965 (13,873,766) | 746 crops and herds lived by are bred, 173 beyond the wild climate; the cool-country fibre bred for hotter land from year 277, the grain from 291 | great grazer from year 420, 11,784 dead; hill flock from 449, 16,614 dead |
| 9 | 10,648,332 (10,182,093) | 1,800 bred, 279 beyond the wild climate; the cool-country grain for colder land from year 746; the cold-country herd for hotter land from 1294 | cold-country herd from year 1298, 596,141 dead |
| 1 | 9,605,589 (9,369,493) | 390 bred, 18 beyond the wild climate; the hot-country grain for colder land from year 779, 992 km from the homeland | none: no herds |

Bred kinds let more land be farmed: each world is 3 to 5% larger by year 1500.

### Timing

Twenty years from the planetwide save at year 1300, alternately with the second part's build: 209.2 and 210.1 ms a year before, 212.3 and 213.0 after, about 3 ms (1.4%) more. No optimisation was needed.

### Checks

- **Native suite** (`build/sim_tests.exe`, run alone): 443 of 443, 62 skipped. Before it, "Promises: fast play and a mid-promise save judge the same seasons" (`society_test.cpp`) failed: it corrupts the byte before a list of the save's later sections, and that list had lacked the living section since the first part. The corrupted byte had landed in the living section by chance, which refused it; the larger section moved it. The list now includes the living section, as the Acumen test's does. Its checks are unchanged.
- **New tests** in `living_test.cpp`, 16 of 16 with the others:
  - a kind grown at the edge of its climate is bred for it (half a degree in 25 years, toward the land's own climate and no further), the bred kind reaches a place beyond the wild climate, is told once, and goes with migrants;
  - grain and livestock routes carry seed, stock and strain, the herd's sickness rides only with livestock, and a root crop spoils twice as fast;
  - the save round trip carries strains and the first breds.
- **Smoke and flow test** (`tools/smoke-test.ps1 -NoBuild`, rebuilt DLL): passed, 529 checks, with a new one for the place panel's lines.
- **Not done:** no screenshot and no playtest.

### Changed files

- **Core:** `living.h` and `.cpp` (strains, `fit_for`, `fit_reach`, `goods_kind`, breeding, goods spread, sickness with livestock, the save), `people.h` (`adapt`, `fibre`), `economy.cpp` (root spoilage), `survival.cpp` and `society_internal.h` (`kind_factor` by strain, `tame` with a strain), `society.cpp` (founding copies strains), `simulation.h` (version 38).
- **Bindings:** `sim_core.cpp`, `sim_internal.h` (`fibre_crop`, `bred`, each economy's `grain_in` and `livestock_in`).
- **Game:** `trade_view.gd` (the panel's living lines, goods by kind), `society_view.gd`, `tests/flow_test.gd`.
- **Tests:** `living_test.cpp`, `society_test.cpp`, the near-life fixture.
- **Docs:** this report, architecture, roadmap, design notes.

## Fourth part: wool, and sickness by contact

Asked for after the third part was committed (`15ab380`): "Treat wool as its own good, traded separately from plant fibre, which would allow a wool trade, like medieval England", and "base the toll on contact: a village counts as exposed if it has traded or neighboured with keepers for generations; let immunity fade in small, cut-off places, where a crowd disease can't keep circulating." Built on `15ab380`, not committed.

### The player experience

- **Wool is a good of its own.** A herding or farming village whose herd is the hill flock shears wool (the cold-country herd gives half as much; the great grazer none). People of cold lands want it to keep warm, and a town of weavers wants it at any climate. Flock country can live by selling wool: a village whose flocks thrive can turn its hands to wool, and the record tells of it ("Their flocks thrive and give good wool"). Wool goes along its own routes, coloured with timber and fibre in the trade view. A village's panel says "Makes wool (hill flock)". Wool clothes keep out more of the cold, so a cold village with wool needs a little less food in winter.
- **Exposure comes from contact.** A village has lived with a herd's lesser ills, and loses a twentieth rather than a quarter to its sickness, if it keeps that herd or has traded or neighboured with keepers of it for 50 years. Before, every village of a people that kept the herd anywhere counted as exposed.
- **Immunity fades where a sickness dies out.** A herd's sickness keeps going round only among 300,000 or more people joined by trade and neighbourhood. In a smaller or cut-off place it dies out after the outbreak. After 20 years it can strike again, and it kills the share of the place born since it last came (everyone after 60 years). The record tells of a return ("The great grazer's sickness returns to the Isle: after 65 years without it…").
- **The place panel** says whether a sickness goes round among them, how many years ago they came through it, whether those born since have no defence, and which herds they have long lived among without keeping.

### Rules

- **Wool** (`economy::kWool`, between the minerals and wild food; `is_mineral` now names the minerals):
  - **Made:** `make_rate` gives `kWoolMake (8) × living::wool_factor`: the herd the village lives by (`herd_of`, from the kinds it holds), `wool_yield` (hill flock 1, cold-country herd 0.5) times `fit_share` of its fit. Foragers make none. The off-season's hands and the specialty work it like salt, timber and fibre.
  - **Wanted:** `wool_need` = `kNeedWool (0.25) × cold` + `kWoolCloth (0.15) × weavers` in a town or larger, where `cold` runs from 0 at 18 °C mean to 1 at 4 °C. A village keeps and sells wool by this want, not by a flat need.
  - **Specialty:** `kWoolRef = 5`; a village whose wool rate is 1.25 times that can specialise, as with fibre.
  - **Spoils** 5% a year; carried like fibre.
  - **Warmth:** `survival_need`'s protection rises by `kWoolWarmth (0.12) × wool_met` where they have wool in use.
  - **Met:** `GroupEconomy::wool_met`, 1 where none is wanted.
- **Exposure** (`living::exposed`): a village keeps the herd, or `Group::among` for it is at least `kExposedYears (50)`. Every `kSickStep (5)` years `among` rises by 5 while the village keeps the herd, or an open trade link or a place within 200 km does, and falls by 5 otherwise (0 to 255).
- **Persistence** (`reckon_sickness`, every 5 years at the start of the sickness pass): places joined by trade links, or (for bands and herders' camps, which keep no links) by lying within 200 km, form one body. Where a body holds `kEndemicPeople (300,000)` and the sickness goes round in any of its places, its places that came through it within `kSickReturn (20)` years stay seasoned (`Group::ill_ago` = 0). Elsewhere `ill_ago` grows by 5.
- **Spread and rise** now start only from places where the sickness goes round (`ill_ago` 0) and reach only places open to it: never struck, or struck at least 20 years ago (`living::open_to`).
- **Toll:** keeper's or stranger's share × plague crowding × `living::unguarded` (`min(1, ill_ago / 60)` for a place that came through it, 1 otherwise), at most half.
- **Told:** a people's first meeting with a sickness as before; a return when it strikes a people among none of whose places it goes round.

### Facts and bends

- **Facts:** wool was England's chief export from the 13th to the 15th century, shipped through the Calais staple to the looms of Flanders and Italy (Power 1941). Measles needs roughly 250,000 to 500,000 connected people to persist (Bartlett 1957; Black 1966). The Faroe Islands went 65 years without measles; in 1846 it struck about 6,100 of their 7,800 people, sparing the old who had had it in 1781 (Panum 1847).
- **Bends:**
  - every flock gives wool, and cloth is folded into what wool meets;
  - a village shears only the herd it lives by: a farming village whose best herd is the great grazer shears none, even if it holds the flock;
  - a place's immunity is one cohort that fades evenly;
  - contact and persistence are reckoned every five years, and a sickness goes round a place it strikes until the next reckoning;
  - settled places join a body only by trade links (a link joins villages whose reaches meet, so neighbours at peace are joined).

### The save

Version 39. Each ledger and town flow holds wool; each village's economy holds `wool_met`; the living section holds each group's `among` and `ill_ago` (three bytes each). Older saves load with no wool (`economy::GoodsLayout`, which replaces the old `legacy` flag), each sickness they came through going round, and exposure as the old rule judged it (255 years among a herd its people keeps). The near-life fixture was rewritten at version 39.

### The runs

To year 1500 (`"living resources over a long game (diagnostic)"`, which now also prints wool and where each sickness goes round):

| Seed | People (third part) | Herd sickness dead (third part) | Where it goes round | Wool |
| --- | --- | --- | --- | --- |
| 22 | 14,531,553 (14,402,965) | great grazer 38,954 (11,784); hill flock 39,119 (16,614) | every one of 3,455 places; 3,414 exposed to the flock, 2,060 keep it | 125 places shear it, 14 live by selling it; 810 open routes (3 by sea, the longest 1,795 km) carried 5,307 last year; wool needs met 0.02 where wanted |
| 9 | 10,499,813 (10,648,332) | cold-country herd 2,962,254 (596,141) | 2,418 of 2,420 places; 2 where it died out long enough to strike again; 1,631 exposed, 1,394 keep it | 795 places shear it for themselves; no routes; needs met 0.22 |
| 1 | 9,605,589 (9,605,589) | none: no herds | – | none: no flock |

On seed 9 the cold-country herd was first tamed far from most villages and its sickness rose in year 1298, a few years later, so most places had not lived near keepers for 50 years: they met it as strangers. Under the old rule every village of the keeping people counted as exposed. The default worlds are one connected body by the time any sickness rises, so no return happened in these runs; returns come to small, cut-off places (the new test shows one).

### Timing

Twenty years from a seed-22 save at year 1300 (written by the third part's build), alternately: the third part 315.4, 314.0, 315.0 and 319.6 ms a year; this part 330.2, 331.1, 341.0 and 329.6. That is about 15 ms (5%) more. With temporary switches, wool's want and trade made about 12 ms of it and the five-yearly reckoning about 2 to 3. One optimisation round (computing the wool rate only where wool is wanted) gave no measurable gain and was reverted; a cheap early-out for villages that hold no woolly herd was kept. On the planetwide seed-1 save (no herds): 217.3 and 240.9 against 225.6 and 224.3, within noise. The cost is reported for the owner to decide.

### Checks

- **Native suite** (`build/sim_tests.exe`, run alone):
  - **First run:** 442 of 446. Failures:
    - `culture_test` "farmers beside herders work out the plough" (line 258): the herders' wool route to the far farming people runs over a link, and trade over a link speeds hearing, so they hear of the plough;
    - "the memory … replay the same" and "a short mountain crossing" (saves continue differently): wool read `Group::herd`, which is derived and not saved. Fix: wool comes from `herd_of` on the kinds held;
    - "Steered weather" (seed 1's scripted opening): seed 1's second village, a farming village at 14.4 °C that holds the hill flock, shears wool for warmth from season 15, and the history moves.
  - **Fixes to tests:** the culture check now asserts what its title says, that the far farmers never work out the plough themselves (if they know it, they heard it from the first people). The steered-weather scenario was re-pinned to the villages that now play the same roles, as Capabilities You Can See did before: the river Lilada's rain spares is Paidavai's (group 2), the dry plain is still Davaikish (8), and the turned storm falls on Deilaita (7). Its checks are unchanged. The sickness tests' sources were made places where it keeps going round (it now dies out in a small, isolated town).
  - **Second run:** stopped at `trade_test` (two failures, then a `REQUIRE` in "the timber shore learns to sail"): a version that sheared any woolly kind held made the test villages (which hold every herd) spend their off-season hands on wool, and the cold timber shore met only 0.30 of its fibre need. Fix: a village shears only the herd it lives by.
  - **Third run** (final rules): 446 of 446, 62 skipped, 3,093,693 assertions. Since then only the early-out for villages with no woolly herd was added, which cannot change a result; `living_test`, `culture_test`, `trade_test` and `memory_test` pass on the final code (58 of 58).
- **New and changed tests** in `living_test.cpp`:
  - wool: the hill flock's wool, the cold-country herd's half, none from the great grazer or foragers, wool not fibre; the want of the cold and of a weaving town; a wool route from herders to farmers who keep none;
  - exposure: neighbours and trade partners of keepers are exposed after 50 years, not after 45, a place out of touch never, and exposure fades once the keepers stop keeping;
  - persistence: among 350,000 joined keepers the sickness never dies out; in a small pair of villages and on an isle it does; it returns after 30 years to the pair, killing the share born since, and after 65 years to the isle, killing as among strangers, and the record tells of the return;
  - the herd sickness test now crowds the keepers after 60 years beside the farmers and opens the trade link to the strangers after the rise;
  - the save round trip carries `among`, `ill_ago`, wool stock and `wool_met`.
- **Old saves:** the planetwide seed-1 save from Dec 12 loads and runs on this build.
- **Smoke and flow test** (`tools/smoke-test.ps1 -NoBuild`, final DLL):
  - **First try:** 2 failures: two flow checks counted fifteen goods. They now count sixteen.
  - **Final:** passed, 529 checks, including the panel's new sickness lines.
- **Not done:** no screenshot and no playtest.

### Changed files

- **Core:** `economy.h` and `.cpp` (wool, `GoodsLayout`, `wool_need`), `living.h` and `.cpp` (`wool_factor`, exposure, persistence, the sickness pass and its telling, the save), `people.h` (`among`, `ill_ago`), `people.cpp`, `society.h` and `.cpp` (the layout; founding copies `among` and `ill_ago`), `simulation.h` and `.cpp` (version 39), `culture.cpp` (`weavers`), `survival.cpp` (warmth), `geology.cpp` (`is_mineral`), `society_internal.h`.
- **Bindings:** `sim_core.cpp`, `sim_internal.h` (`wool_met`, `ill_ago`, `exposed`).
- **Game:** `trade_view.gd` (wool's colour and word, the panel's sickness lines), `palette.gd` and `globe_common.gdshaderinc` (sixteen goods), `tests/flow_test.gd`.
- **Tests:** `living_test.cpp`, `culture_test.cpp`, `society_test.cpp`, the near-life fixture.
- **Docs:** this report, architecture, roadmap, design notes.
