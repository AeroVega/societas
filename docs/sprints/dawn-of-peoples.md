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
