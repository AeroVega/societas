# The Dawn of Peoples, Phase 7

A redesign of the first centuries of Chronicles, behind a switch the game never sets. It asks whether people who live from the ground they can walk to, and who may part for more reasons than hunger, spread, settle and diversify by themselves.

**Written before the code** (this section and the next two). What was built, and what the runs showed, follows.

## How the game does it now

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
