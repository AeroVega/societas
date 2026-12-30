# Buildings that show what happened to them

Storm-torn homes, how they are put right, and a plan for a larger library of building states. Built on [The Village Speaks](the-village-speaks.md), which named damaged buildings as its largest gap.

![The same moment without and with the new models](building-states/before-after.jpg)

## What changed

- **Homes and barns have three more states**: torn (rafters bare, the roof on the ground), mending (rafters whole, lower courses laid, a ladder up, new poles by) and patched (closed, the new covering still pale). There are 106 buildings in each state, 318 models, each at two levels of detail.
- **A storm opens some of a village's homes and they are closed again over the following year.** All are torn in the first season, most under repair in the second, and all but a few closed by the fourth. A home keeps its own hole, its spot and its pace from the storm to the patch.
- **The harder the wind, the more homes**: about a quarter at 41 m/s and nearly all at 60. A people that builds in stone loses about half as many.
- **The crews work at those homes.** They were placed by lot before.
- **Roofs stay open whatever else presses.** A village that is hungry after the storm queues at the store under torn roofs.
- **Repairs are now seen.** The world keeps its last 48 storm strikes. One great storm reaches more villages than that and hardly touches most, so the strikes that did harm were pushed out within weeks. Now a strike older than a year goes first, then the weakest wind. In the year-550 test world "mending after a storm" went from never to 42 village-seasons in five years. The save format is unchanged.

![A village, a town and a mud-brick village in the storm's season, the season after and half a year on](building-states/year.jpg)

## How a state is made

`game/assets/art/src/building_states.py` is a pass over a finished model, not a new model. It draws the whole building as before, finds its roof, cuts a ragged hole over the ridge and dresses it. Giving a family a state is one word in a table, and changing a home rebuilds its states with it.

![The models: whole, torn, mending and patched, for rows, later dwellings, homesteads and town houses](building-states/models.jpg)

In the game a state is a suffix on the family: `homestead/ell` torn is `homestead_torn/ell`. `SceneryAssets.in_state` falls back to the whole building where a model is missing, so the library can grow piece by piece.

## What is known and what is chosen

The simulation knows how hard the wind blew at a village, when, what it cost and what they build of. It does not know which homes were hit. The view picks them from the storm and the place's seed, the same ones every time, and always at least two of the eight by the square, because the storm cost the village something and that is where its people are seen.

## Cost

Radeon RX 9070 XT, High, the same storm-struck views at year 553 with the models and with their families taken out. Median frame, ms:

| View | With (two runs) | Without |
| --- | --- | --- |
| Village, 60 m up | 12.79, 12.93 | 12.90 |
| Town, 70 m up | 11.89, 11.91 | 11.85 |

The differences are within the noise between runs. Boot took 9.0 and 9.6 s with them against 9.4 s without. The files add 23 MB to the repository's art. Every model that can be drawn holds a place in an engine buffer for per-instance shader values. The new ones overflowed it, so it was doubled (1 MB more graphics memory). Low and Medium presets and slower machines were not measured.

## Checks

- Native suite: all 730 passed, two of them new. It took 211 s against a usual 140 s, with 6 workers because another Godot was running.
- `smoke`, `audio` and `flow` passed, with new checks that every state has its whole building, that the same homes stay hurt and only move forward, and that they stand where the whole ones stood. `flow` took 290 s; it took about 272 s before this work too.
- The first smoke run failed on a mistake in the new check itself, since fixed.

## Limits

- Tents, yurts, stone beehives and other homes without a thatch-slot roof stay whole. So do halls, temples, workshops and granaries.
- In a terraced row only one of the three houses is opened, and on flat-roofed rows the hole is small.
- From above about 150 m a torn roof is a dark spot; it is a sign for close views.
- The strongest storm in the test worlds blew 41 m/s. A 60 m/s storm, with most homes torn, was tested in numbers and not looked at.
- No person has judged these yet.

## The larger library

Every state below must rest on something the simulation knows, or the picture tells the player a thing that did not happen. That is what orders this list, with how often it would be seen and how much it would explain.

| Order | State | What the simulation knows | What to make |
| --- | --- | --- | --- |
| 1 | **Being built** | The town plan's homes and how many are lived in, so a new home is known the year it is added | Pegged-out ground, a bare frame, a half-laid roof. Growth is the commonest story, and homes now appear whole. |
| 2 | **Left empty** | The plan's age before the place shrank | Doors boarded, thatch sagging, garden overgrown, then the ruins that exist already |
| 3 | **After high water** | How far the river stood over the homes' ground, and that year's crop loss | A mud line on the walls, bedding and mats hung out, silt at the door. Most often seen of the disasters: 3% of village-seasons in the test world, against 0.4% for storms. |
| 4 | **Hungry** | Rations, stores and what they ate last year | Open, empty granaries and stores, thin stacks, a garden dug bare. Homes themselves should not look poorer after one bad year. |
| 5 | **Prosperous** | Years fed and goods traded a head | Fresh limewash, painted doors, a porch, a second store. Slow to come and slow to go. |
| 6 | **Raided** | When, but not whether anything burned | Broken doors and fences only. Burnt homes need the simulation to record fire first. |
| 7 | **By season** | The season and the climate | Winter fuel stacks, drying racks at harvest, snow on roofs |

Beside the states, more versions of the whole buildings would help most where one model repeats: the hall, the granary, the stalls and the terraced rows.

Two rules keep it affordable:

- **Make states by passes, not by hand.** States multiply: seven families in ten states are seventy files. Passes for walls, doors and yards can share this one's pattern.
- **Load by need before the library doubles again.** All states are loaded at the start today, which costs nothing measurable at 318 models. At a thousand, load a state's families when a world first needs them.

## For the owner's playtest

1. Stay close to a village in storm country at a season a second. Does a torn roof tell you what happened before you read the tooltip?
2. Come back half a year later. Is it clear they are recovering?
3. Is "being built" the right next state?
