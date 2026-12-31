# The Dawn of Peoples, Phase 7

A redesign of the first centuries of Chronicles, behind a switch the game never sets. It asks whether people who live from the ground they can walk to, and who may part for more reasons than hunger, spread, settle and diversify by themselves.

## Findings

**The model passed the test declared before the runs.** On 24 seeds it had never seen, 22 showed the signal (16 were needed), 23 were healthy (20 were needed) and none collapsed. The game's own rules are unchanged, and nothing here proposes to adopt the model yet.

| 24 unseen seeds, median (range) | The game now | Experimental model |
| --- | ---: | ---: |
| Regions lived in before half of all food is grain | 2 (0 to 2) | 15 (4 to 58) |
| Regions held for 20 years, at year 200 | 2 (0 to 5) | 11 (4 to 22) |
| Regions held for 20 years, at year 500 | 11 (7 to 39) | 37 (7 to 108) |
| Communities at year 100 | 3 (3 to 19) | 23 (7 to 46) |
| People in the median community, year 100 | 714 | 62 |
| Year half of all food is grain | 4 (4 to 21) | 244 (134 to 478) |
| People at year 200 | 12,300 | 11,000 |
| People at year 500 | 320,000 | 443,000 |
| People in hungry communities, mean from year 100 | 2.4% | 0.4% |
| Practices in use, year 500 | 22 | 28 |
| Processor time to year 500 | 40 s | 51 s |

- **People spread while they still live from the wild.** At year 100, 76% of people live mainly from the water, 17% keep some gardens and 6% farm. In the game now, 99% farm by year 50.
- **They leave because things go well.** In the first century 548 communities were founded on the 24 worlds. Better ground was the strongest reason for 270, a place of their own for 199, seeing what lies beyond for 69 and hunger for 10. Shortage at home is the strongest reason for 40% of foundings only after year 300, when most of them farm.
- **Worlds differ.** At year 100 nobody moves with the seasons on 8 seeds, and nearly everyone does on 4. At year 200, fishing is the main living on half of the seeds and farming on the other half.
- **Neither half does it alone.** On the six seeds it was made on, parting without gradual settling spread farmers, and showed the signal on no seed. Gradual settling without parting showed it on one. Together they showed it on four.
- **Most people still end up farming.** By year 500, 91% do. The model changes the road and its length more than where it goes.

**In the long run** the wider game goes on, at a price. Three seeds were followed towards year 1800.

| Year 1500 | Seed 1, now / model | Seed 7, now / model | Seed 9, now / model |
| --- | ---: | ---: | ---: |
| People, millions | 16.1 / 25.5 | 20.8 / 39.3 | 18.2 / 13.8 |
| Communities | 5,984 / 16,171 | 5,737 / 15,381 | 3,501 / 11,256 |
| Regions ever lived in | 322 / 548 | 299 / 542 | 260 / 356 |
| Practices in use | 40 / 41 | 39 / 41 | 41 / 40 |
| Trade routes | 12,378 / 24,302 | 12,188 / 24,430 | 6,408 / 11,383 |
| People in hungry communities | 1.5% / 1.1% | 0.1% / 0.2% | 2.3% / 3.5% |
| Processor seconds so far | 479 / 2,628 | 650 / 2,313 | 430 / 2,351 |

Seed 9 reached year 1800. Seeds 1 and 7 were stopped by their hour in years 1671 and 1720, as the declaration allows, and are read to 1650 and 1700.

![The same country at year 200, in the game now and in the experimental model](dawn-of-peoples/same-country.jpg)

![Four communities of one world at year 200: farming, gardens, fishing in a village and in a camp](dawn-of-peoples/four-ways.jpg)

**What is asked of Connie.** Play two or three of the [worlds below](#playing-it), and say whether the early centuries read better. Then decide whether to run the confirmation on seeds 2001 to 2012, to change the model first, or to stop.

## The refined ecology

The candidate is frozen and its runs are not yet read. The declaration is [dawn-8.txt](../../tools/research/campaigns/dawn-8.txt).

## What the audit found

After Phase 7 the food, the seasons and every yearly choice of the six development worlds were written out (`societas_research --audit`, digested by [`dawn_audit.py`](../../tools/research/dawn_audit.py)) and compared with the land. Four things came from the model and not from the land. They are changed, in a mode of their own called *refined* (`--dawn refined`). Phase 7's model (`--dawn all`) still gives its histories to the last bit.

### Changed

| Found | Now | Why |
| --- | --- | --- |
| **Any river fed as many as a sea coast.** A stream of 1.5 km³ a year and a river of 200 both fed about 136 people for each cell. | A river's fish go by (flow / 8 km³)^0.6, twice the old figure at most. Seas and lakes are as they were. | Catch in rivers goes about as the square of their length ([FAO](https://www.fao.org/4/T0537E/T0537E00.htm)), and length as the 0.6th power of the land drained. Together they give about 46 people for 28 km of river at 1.5 km³ and 123 at 8. |
| **A dry year left the river's fish untouched.** | Low water costs a river's fish as much as it costs the wild food beside it. | That low water cuts the catch is well known ([FAO](https://www.fao.org/4/F9051E/F9051E07.htm)). That it does so as strongly as on land is an assumption. |
| **Hardly anyone could begin to herd.** Only people on the move could, their grass was compared with the grain they might not know how to grow, every daughter began without animals, and a village of under 150 people had no hands to tame any. | People who have animals weigh a year with herds against a year without, by the account their gathering already has. They begin at 5% better and stop at 5% worse. Villages can, and daughters keep the animals. A herd is no larger than they can mind: animals that feed 1.4 people for each herder, the engine's own figure (`kHerdLabour`). | These were errors of accounting. Herding still needs animals that live wild near by, generations of taming, and grass. |
| **A year lived off the stores was forgotten.** Only hunger counted as a bad year. | A year that brought in less than they ate is remembered, by how far short it fell. | About one community-year in twenty falls short, and in fewer than one in a hundred does anyone go hungry. |

The bound on herds was found by following single communities. In the round before it, 43 people with herds brought in food for 280, because rich grass multiplied what each pair of hands could do. Herds then made up about a quarter of all food on two seeds at year 500. With the bound they make 6 and 8%.

### Looked into, and left alone

- **Fishing first is mostly the land's doing.** The first homes are near water, and most early communities stay within reach of a river or a shore. At year 100 fish is 60% of the food, and hunting and gathering 31%. **Phase 7's "76% of people live mainly from the water" misled:** it counted whole communities by what their ground offered most of, not by what they ate.
- **Farming's lead is the engine's.** Fields feed many times more people than wild ground, so whoever farms grows. At year 500, 88% of food is from fields.
- **Few cross water because there is little to cross to.** On seeds 1, 7, 13 and 22 no other land of any size lies within 230 km of the home shores. On seed 3 it does, on shores 840 km from the first home. There the best place over water would feed people as well as the best on land (1.60 against 1.63), and loses on doubt and on the way there.
- **Few leave so as not to be all in one place.** To year 300 a usual year brings in 1.4 to 1.6 times what is eaten, and stores hold most of a year's food. Now that short years are remembered, this reason counts in 7% of yearly looks instead of 3%, and is still the strongest in no more than two foundings a world. Its weight was not raised.
- **Few come together again** because communities hardly ever shrink under 22 people. Kin send food first, hundreds of times a world. That may still be too kind.

## Strengths and weaknesses

**What it does well**

- It passed on worlds it was not made with, and by more than on the six it was.
- Every founding has reasons with numbers, kept with the world and shown in the panel.
- People, food and work add up. No one was unaccounted for at any sample of any run.
- The same history comes out of the research runner and out of the game when it is played: seed 22 reaches year 100 with 2,002 people in 29 communities in both.

**What it does not do, or does poorly**

- **Farming still wins almost everywhere.** At year 500 only one unseen seed keeps a large share of people in other livings (110, with 41%). The rest keep 3 to 15%. The engine's fields feed far more people than any other living, and nothing yet wears them out.
- **Early people are nearly all fishers.** The engine puts first homes near water, and its water is generous. In the mean, gathering is the main living of 1 to 3% of people and herding of under 1%.
- **Resilience hardly matters.** It was the strongest reason 5 times in 14,661. Bad years are rare in the early centuries, so few remember any.
- **Few come together again.** A world sees about two reunions in 500 years, and no community died out. Kin send food instead, about 1,100 times a world. That may be too kind.
- **Crossing water is rare:** 77 foundings over water in 24 worlds. Half of the worlds have one at most.
- **Peoples stay few.** Three at year 500 in the median, against one now. The model spreads people; the engine's own drift, untouched, makes them differ.
- **Three unseen seeds fell short.** 105 took to farming early (year 134) and spread later. 117 had 7 regions at year 500, as the game now has. 116 spread to 91 regions, and broke the limit on processor time (2.7 times the control, against 2.5).
- **The yearly look for a home sees one cell at a time,** 28 km across. A community is drawn at one place in it.
- **It is too slow for a long game.** To year 500 it costs a quarter more than the game now. By year 1500 it has cost 3.6 to 5.5 times as much, and one year then takes 5 to 7 seconds of processor time against about 1.4, because there are three times as many communities and none is ever merged out of view. This has to be solved before anyone could propose it as the default.
- **Seed 9 falls behind later:** 13.8 million people at year 1500 against 18.2, and 40 practices at year 1800 against 43.
- **Some things are not taken apart.** Parting and gradual settling were measured only on top of the new account of the ground. Scouting was not measured apart from parting, nor gardens apart from building.
- **The six familiar seeds are not evidence.** The model was tuned on them. Only seeds 101 to 124 tested it, and once looked at, they cannot test the next version.

## How the game does it now

*This section and the next were written before the code. Where the model differs is told under [What was built](#what-was-built).*

Read from the source at `f77eeb64`.

| Coupling | Rule today | Consequence |
| --- | --- | --- |
| Place and people | A `Group` is everyone in one cell, 780 km² at level 8. One group a cell. | A "band" of 150 and a district of 8,000 are the same object. |
| Ground and food | A group gathers over its whole cell from the first day (`survival_catch`), and wild food is new every season. | No reason to move, none to share, and nothing runs out. |
| Settling | A camp that wintered once builds a village in five seasons. It is never asked whether staying is better. | Every founder has a village by year 2. |
| Farming | A wintered village sows as soon as its fields could feed it 1.45 times. Its way of life changes in one season. | Half of all food is grain by about year 4. |
| Parting | Only a village parts, and only when its people could work more land than it has. A farmed cell feeds about 8,000. | Three groups hold 2,300 to 2,900 people at year 100, and found nobody. |
| Knowing | `best_land` reads the true yield of every cell in reach. | No scouting, no uncertainty, no failed journey. |
| Dying | Hunger never takes a group under 20 (`kMinGroup`). | A place that cannot feed anyone keeps 20 people for ever. |

The last three phases moved numbers inside these rules. The rules themselves are the limit: **the size at which a group parts is set by how much grain its cell could grow**, so nothing that happens before farming can make anyone leave.

## The proposal

Three mechanisms, each with a switch. The second and third stand on the first.

| Switch | Replaces | With |
| --- | --- | --- |
| **ground** | whole-cell catch, fresh every season | food from the ground a camp can reach, shared with whoever else works it, drawn down and growing back |
| **branch** | parting at saturation; perfect knowledge; the floor of 20 | parting for five reasons that add up, towards places somebody has seen; scouting; rejoining kin; dying out |
| **gradual** | camp to village in five seasons; all or nothing sowing | building that follows the choice to stay, and a share of work in gardens that grows or shrinks with what it returns |

### Decision flow

```
each season    who works which ground -> what it gives -> eat, store, spoil -> build (gradual)
               -> next season here, or at a place they know? -> move
               -> hungry, or next season short? -> part now (branch)
each harvest   learn (own range, kin nearby, scouts home) -> send scouts?
               -> stay as they are, or part? why, where to, who pays?
               -> too few to go on? -> rejoin kin, or end
lean season    a year here against a year's round -> how settled they mean to be (gradual)
               -> a worker in the garden against a worker in the wild -> more plots, or fewer (gradual)
```

### Ground: one account for deciding and for eating

A camp works the wild food within 10 km, falling to nothing at the edge: 105 km² a camp. *k* camps in a cell of area *A* cover `A (1 - exp(-105 k / A))`, so a second camp adds less than the first, whoever pitches it. Everyone working a cell shares that cover by camps. Water and pasture have the same form with their own reach.

- **A mobile group** strikes camp up to six times a season and loses two days each time. **A settled one** has one home ground (a district of several hamlets has more) and sends parties out, each costing it hands. Both may work the six cells round their own, at a cost.
- **The ground remembers.** Each cell keeps a reserve of wild food beside the season's growth. Taking more than the growth draws it down for everybody, and it comes back in about two years. The planet's animals are already counted over years by the living ecology, which goes on multiplying the yield.
- The same function gives the food people get, the food they expect next season, and what a site is worth.

### Branching: reasons that add up

Once a year a group weighs each place it knows against staying whole. No reason is a trigger by itself, and there is no date and no chance.

| Reason | Comes from |
| --- | --- |
| Pressure | food a head here below a prudent margin, or hunger now |
| Autonomy | tension that builds while a group is larger than its institutions hold together (about 50 people on the move, 150 in a village, more with elders, chiefs and towns), or lives by two ways at once |
| Opportunity | what a daughter would eat there against here, and what the place has that home has not |
| Resilience | bad years they remember, against how differently that place is exposed |
| Exploration | their own bent for going, when they can afford it, towards land no one of theirs lives in |

Against these stand the journey, what is uncertain about the place, the distance from kin, and what they have built. Each people has a bent, from its seed, which its own journeys then move: a good founding makes them bolder and a lost party more careful.

A daughter needs at least 22 people on both sides, food for the way and the first season, and ground that would feed it. Both halves pay. It keeps its people, practices, kinds and stories, and knows what its parent knew.

**Scouting is not settling.** A party of four leaves with food, is missing from the work, and comes back with places it saw and how sure it is of them, or does not come back. Nobody lives anywhere new because of it. Water up to 30 km can be crossed by anyone, and up to 100 km by people who have long lived by it.

**Coming together.** A group too small to go on rejoins kin whose ground can carry both. If there are none it can end, and its people with it.

### Gradual: permanence is not farming

- Each year a group compares a year in one place with a year's round, by the same account of the ground. Building follows that intention and what they can spare, over 15 to 30 years rather than five seasons, and falls down when they leave. A fishing village becomes permanent because the water carries it all year.
- Stores, warmth and the engine's own `Band`, `Camp` and `Village` are read from how much is built. A village can be given up.
- Any group that stays, and holds or finds a crop that suits the ground, may keep a garden. It grows while a worker there brings in more than one more worker in the wild would, which happens as the wild ground fills; it shrinks when it fails. Ground has to be cleared first, by people who must be fed. Their way of life is called farming only when half their work is in it.
- Births follow food, security and permanence, and not a label.

### State, saves and accounts

- **People** are moved by `found_group` and by one new function that joins two groups. Everyone who is gone is in the deaths. **Food** has a line for every movement: eaten on the way, carried, left, lost.
- **State.** A group carries its own (building intention, tension, places known, bent, garden), and the society carries the ground's reserves and the list of events. None of it exists while the switches are off.
- **Saves.** An experimental world is written under another file signature with a section of its own. This build reads both kinds, an older build refuses the experimental one in words, and an ordinary save does not change by a byte.
- **Hash.** The state hash covers the new state only when a switch is on.

### Boundaries

Kept as they are: terrain, climate, the ecology, wild crops and herds, practices, trade, peoples and their parting, war, disasters, powers, open ocean voyages, towns, and every rule above when the switches are off. The points where the new code is called are listed under [What was built](#what-was-built).

### Order of work

1. State, switches, saves and hash, with the game's own hash unchanged.
2. Ground, with its accounts. 3. Branching. 4. Gradual settling and gardens.
5. The scenarios of the assignment, each a native test. No campaign until they pass.
6. The declaration, then the Level 8 campaign on Laconia.
7. The playable demonstration, the report and the archive.

## What was built

The model is [`dawn.h`](../../sim/core/include/societas/sim/dawn.h) (every constant with its unit) and [`dawn.cpp`](../../sim/core/src/sim/dawn.cpp). A world is experimental from its first season (`Simulation::begin_dawn`) and stays so. Nothing in the game calls it.

### What a community carries

| State | Meaning | Changes |
| --- | --- | --- |
| `survival.work` | How much of a lasting village is built, 0 to 1 | Up to 0.6% a season by people who mean to stay and can spare the food; falls 3% a season where they do not |
| `stay` | How far they mean to live here all year | Each year, by at most 0.2, from a year here against a year's round |
| `tension` | Wanting a place of their own | Over about 8 years, from their number against what holds them together |
| `bent` | Readiness to go and see | Rests at 0.55; rises a little when scouts bring news or some have left |
| `lean` | Bad years remembered | Each fades over about ten |
| `known`, `party` | Up to ten places with who saw them and how sure they are; the scouts who are out | By scouting; a place nobody has seen for 60 years is forgotten |
| `learnt`, `skill`, plots | Knowing a crop, practice, and the share of work in gardens | By living beside a wild crop (20 years), sooner beside people who grow one |

The society carries what is gone from each cell's standing wild food, the counts, and up to 40,000 events with their reasons.

### Parting, exactly

Once a year, and at once when hungry, a community that could make two (22 people each) and has not parted for ten years weighs each free place it has in mind. The daughter must expect 1.15 of its needs there. The reasons are added and the costs taken away. At 0.55 or more, up to 40% of them (160 people at most, or 30% when food is short) go to the best place.

| For | Weight |
| --- | --- |
| Pressure | 0.8 × (1.25 − food a head) / 0.5, between 0 and 0.8, + up to 0.3 for hungry years |
| Autonomy | 0.5 × tension. What holds together: 55 people on the move, 100 in a village, 300 in a farming district, more with elders, chiefs and coordination |
| Opportunity | 0.6 × ln(food a head there / here), up to 0.4, + 0.08 for much better water, 0.04 for herds, 0.04 for salt |
| Resilience | 0.25 × bad years remembered × how different the place is |
| Exploration | 0.5 × readiness × food to spare, and a third of that where their people live already |

| Against | Weight |
| --- | --- |
| The journey | 0.015 a day |
| Doubt | 0.35 × how unsure they are |
| What they built | 0.075 for a full village (0.15 when all of it leaves) |

The people's stories of a place add or take a few hundredths. A tie-break of up to 0.02 comes from the seed.

### Where it touches the engine

| Interface | What changes in an experimental world | Where |
| --- | --- | --- |
| Land yield | Wild food, water and herds are cut to what they can walk to, wherever the yield is read | `cell_land` in `culture.cpp`; `normal_food`, `update_outlook_with` and the season's gathering in `society.cpp` |
| Season | Who works which ground is settled before anyone eats, and drawn down after | `season_step`: `dawn_season`, `dawn_gathered`, `dawn_parting` |
| Moving camps | A band looks at places it has seen, by the account it will eat from | `survival.cpp`, the seasonal choice of camp |
| Building, stores | Follow the choice to stay | `survival.cpp`: `dawn_settle`, `dawn_room` |
| Sowing | Gardens in place of a whole community turning farmer. Bought seed starts a garden | `survival.cpp`: `dawn_gardens` |
| Parting at saturation, moving when hungry | Replaced when `branch` is on | `society.cpp`, end of the season |
| Hunger's floor of 20 people | Gone when `branch` is on | `society.cpp`, deaths |
| Births | + up to 1% a year where there is room, + 0.4% in lasting houses, − 0.9% among fields until people keep grain dry and tend the sick | `dawn_growth` |
| Merging far communities out of view | Never, so the camera cannot reach the history | `aggregates.cpp:81` |
| Saves | Another signature (`kDawnMagic`) and a section at the end. The game opens it, and an older build refuses it in words | `simulation.cpp` |

Kept: terrain, climate, ecology, wild crops and herds, practices, trade, exchange, peoples and how they drift apart, war, disasters, stories, powers, ocean voyages, towns, workshops. A daughter is made by the engine's own `found_group`, so she keeps people, practices, kinds, language and stories as any daughter village does. A new community is not a new people: that still takes the engine's own drift.

### What differs from the proposal

- **What holds a community together** is 55 people on the move and 100 in a village, not 50 and 150. Farming districts hold 300.
- **Building** takes about 18 years for people who always can. A lasting village stands at 43% of it.
- **Bands** move up to five times a season beyond the first camp.
- **Each community has its own readiness to go**, which also sets what houses are worth to it. With one number for all, a world was all camps or all villages by a hair's breadth.
- **Kin help.** Communities with full stores carry food to hungry kin within eight days. The proposal did not have it.
- **Farmers keep the engine's harvest.** Ground is drawn down under wild food only. Fields do not tire.

### The scenarios

Each is a native test in [`dawn_test.cpp`](../../sim/tests/sim/dawn_test.cpp), on country made for it.

| Asked for | What the test shows |
| --- | --- |
| Prosperous people found a daughter before crowding | 95 well-fed people part, not from pressure, and both halves live well |
| A bad opportunity is refused | One green place in a desert: nobody founds anything, however ready they are |
| Mobile people divide, explore, return, hold many places without farming | They do, in cold country with no crop |
| A permanent fishing or gathering community sends out daughters | A village with no field founds daughters and goes on |
| A camp becomes a village, not a farm | Over many years, with its work outside the fields |
| Mixed economy grows into farming | First gardens, then half the work in them, a generation or more apart |
| Two communities share a rich country | Both eat from one account. Neither takes what the other has taken |
| A strait is a door | Over a narrow strait a foothold founds more. Wide water stops people without the craft |
| Drought | People move, part, share or die, against the same years without it. Nobody is made |
| The books | People and food agree before and after parting, joining, moving and ending |
| Repeat, save, camera, default | The same history twice; the same history through a save; the same from any view; ordinary worlds and saves unchanged |

## Playing it

It is a development build only. From the repository root:

```
tools/dawn-demo.ps1                                the worlds, and what to look for
tools/dawn-demo.ps1 -World camps                   from the first people, with the experimental model
tools/dawn-demo.ps1 -World camps -Year 200         the same world, 200 years on
tools/dawn-demo.ps1 -World camps -Year 200 -Control   the same planet and people, as the game is now
tools/dawn-demo.ps1 -Seed 5                        any other seed
```

| World | Seed | What to look for |
| --- | ---: | --- |
| `camps` | 22 | Camps and lasting villages side by side for two centuries, two river countries filling up |
| `fishers` | 13 | Villages that last without fields: at year 200 more than half of the people still live from the water |
| `gardens` | 9 | Fishing, gardens and farming at once, about a third of the people each at year 200 |
| `close` | 7 | Where the model does least: people stay close together and hardly spread before they farm |

A world is made the first time it is opened, in about 20 seconds, and kept in `build/dawn-demo`. Your own saves and settings are not touched. If you save an experimental world, the file is one of its own kind, and the panel names it whenever it is open.

**A walk of ten minutes**

1. Open `camps` at year 0 and let time run at a few years a second. The panel at the right, *Experimental: early peoples*, says how people live and why some have left. Triangles are camps, hollow squares are camps lived in all year, full squares are villages; the colour is what they live from, and the lines run from parent to daughter.
2. Press **Next founding** a few times. The panel tells what weighed for and against that move, and what each side expected to eat.
3. Press **Visit** to go down to the community in the middle of the view. A camp is a clearing with shelters, a village has houses and paths.
4. Stop near year 150 and look for one of each: a camp with no fields, a village on the water with none, a village with a few gardens, and one that farms.
5. Open `camps -Year 200 -Control` and look at the same country.
6. Try `close`, to see where it does little.

![The game at year 100 of `camps`, with the panel and the marks on the map](dawn-of-peoples/played-year-100.jpg)

**What you see, and what stands behind it**

| On screen | In the model | How true |
| --- | --- | --- |
| Shelters, houses, stores | Band, camp or village, and how much is built | The game's own models. The steps between show as the game's own building stages |
| Fields | Half of the work or more in fields | A smaller garden is not drawn as fields yet. The panel gives the share |
| Camps in deep forest | A real camp | Easily hidden by the trees from above. The mark on the map shows where it is |
| A community's place | One cell, 28 km across | Its camps are spread over the ground it works. One is drawn |
| Scouts | Four people, for up to 52 days | Told in the panel, not drawn |
| The lines | Parent to daughter | Where the parent lives now, not the path that was walked |

`--dawn-shots=<folder> --saves=<name>:<save>,...` takes the same views of several worlds in one run ([`dawn_shots.gd`](../../game/scripts/playtest/dawn_shots.gd)).

## Evidence

| | |
| --- | --- |
| Runner | commit `2c16f44b8fcf75db90a582b9798b7a2d35286dbf`, Windows, on Laconia only. The simulation in this branch is the same |
| Runs | 86: a guard of 2, a main panel of 30, a wide panel of 48, a long panel of 6. All at Level 8 |
| Store | `%LOCALAPPDATA%\societas\research-queue\phase7`, a queue for each lane, with `report.html`, `paired.csv` and `results.json` |
| Archive | `D:\Societas Research Archive\Societas-research-queue-2026-12-31-dawn-of-peoples`, with a checksum for every file beside it |

- **The declaration** is [dawn-7.txt](../../tools/research/campaigns/dawn-7.txt), sealed in every manifest before its first run. An earlier one stopped at its first unit, because the kept worker did not know the new metric. Nothing had been read. The stopped queue is kept beside the archive as `phase7-stopped`.
- **Repeats.** Seed 1 was run twice as the game now and twice with the model, and both pairs are equal in every figure of every sample. **One departure from the declaration:** it says that the guard runs each of them twice. In a manifest, `repeat: 2` names a second run and does not make two, so the guard ran each once and the main panel's run is the other. The comparison was therefore made after main-a, not before it.
- **The default game.** The controls of seeds 1, 3, 7, 9, 13 and 22 have the state hashes that the build before this work gave at year 500.
- **Seeds 2001 to 2012** were not used.
- **Processor time** was measured with three jobs side by side, while the demonstration was built and the tests ran on the same machine. Both arms of a seed ran in the same lane.

```
python tools/research/dawn_study.py keep
python tools/research/dawn_study.py declare guard main wide long
python tools/research/dawn_study.py dispatch guard          (then each lane: main-a, main-b, ...)
python tools/research/dawn_study.py verify guard main wide long
python tools/research/dawn_study.py judge
python tools/research/dawn_report.py
```

`keep` needs a clean checkout of the runner's commit, built with `scons research`.
