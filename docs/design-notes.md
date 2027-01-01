# Societas design notes

Dec 2, 2026 · @Connie

> **Read [the vision](vision.md) first.** It decides the product's direction since January 1, 2027. These notes still explain how the planet, its life, its peoples and its history were designed. What they say of Mana, Acumen, promises, challenges, scoring, powers and the player as a god is the earlier design, kept as evidence.

## The earlier question (retired)

[Who pays for the world I want?](creative-direction.md) The first playable test is an optional five-year promise in Part 2. The player chooses a priority and gets the means to act. The world judges the outcome season by season. People never hear the promise.

A weather decision has two addresses. The player can hold the source still and turn the wind, sending displaced moisture or drier air elsewhere. A river can carry that change beyond either circle. Let the player visit both places before paying, then trace the actual change in production back to the community that experienced it. A group can move away. Keep its first affected site and its current home distinct.

**Carry the Flame** follows the people who leave a home, down through the branches they send out themselves. A single extraordinary fire changes food needs where it burns. People decide when to leave. The player can see two possible futures, commit the fire for a year and discover how that choice changes a generation. A family can have enough to eat yet never learn to share the fire.

**The Third Path** asks whether the player can do better than either forecast. Count the same eight seasons, using the same definition of a meal, then show what changed beyond that score. A coast where a village might have stood can tell the story of a successful harvest.

**The Spare Bowl** lets an earlier decision matter after the player stops tending the fire. Former keepers can share real food over real routes. An elder can tell of the first gift, and the player can follow the journey back to its source. Leave room for a history in which nobody ever sends a bowl.

## The earlier pitch

Societas is a real-time god game on a planetary scale, spanning billions of years from a lifeless rock to a modern civilization. You shape the planet, and life, culture and history grow out of what you built, in the spirit of *Guns, Germs, and Steel*.

- **The player shapes the planet within the game's limits:** from hard starts to Earth-like worlds, with control over terrain, oceans, spin and orbit.
- **Geography drives everything:** the shape of continents, oceans and climate decides how life evolves, how easily a society progresses, how its culture forms and which cultures come to dominate.
- **Zoom from sandbox to surgical:** you can stay zoomed out and hands-off, or make precise tweaks to one region or climate to nudge the story.
- **Real time, not turns:** the simulation runs while you watch and intervene, with variable time speed (fast through geological eons, slow once civilizations appear).
- **An invisible god:** your actions leave fingerprints on culture, so a flood you cause can become a sacred myth that shapes behavior, but nobody ever learns you exist or worships you. No shrine to God Connie.

## Core pillar: geography shapes the consequences

Mana changes the physical world. Acumen rewards challenges and gives the player rare chances to influence people directly. The land and the choices of communities still determine which changes last.

- **What changes is what the world means:** a mountain range is a barrier to migration early on, a source of copper later, and a coal field that sparks an industrial revolution after that.
- **Economics through geography:** where resources sit, which trade routes the terrain allows, and who gets fertile land shape the economy, and culture and ideology grow out of that.
- **No placing ideologies:** you never choose where communism or capitalism appears. Politics emerge from the conditions you set.
- **A birthplace matters.** At commit the player chooses where the first people begin. Later a Great Person can teach a practice even where it cannot yet be used. A river engineer needs river farms to build working canals.

## Timeline and chapters

Part 1 is worldbuilding. At commit, the planet-defining settings lock and the age of life begins: a journey through the planet's history to its first tool-using species, in chapters the player can watch or shape. Part 2 begins with that species. Life always appears; the opening measures how difficult the world will be for its first people, not whether life can start. See the owner decisions below and the [technical design](technical-design.md) for the current implementation map.

### Two parts: worldbuilding, then intelligent life

Decided Dec 4, 2026 and prototyped: the player no longer manages every biological era.

- **Part 1 is worldbuilding.** The player shapes the planet, its orbit, spin, star and moon, for as long as they like, or starts from a preset or seed. The world sets the difficulty and plants the conditions later stories grow from.
- **The commit.** When ready, the player reviews the complete list of what will lock and chooses **Begin the age of life**. Everything planet-defining locks then: continent-scale shape, planet size, orbit, day, tilt, star, moon, total water and the air's makeup.
- **The age of life.** The billions of years between are a journey over the player's own planet: the world as built, first life, oxygen, life ashore, the land turning green, a hard age where the planet's climate brings one, and the first tool users. Each chapter has an age, a place and a cause from the simulation; the flights, the close views and the wording are authored. It plays as one continuous film that the player can pause or skip ([the age of life](age-of-life.md)). What the world asks of its people, and the Part 1 dials with the story behind each, are on a page beside their naming. The planet's timeline does not carry into Part 2's sidebar.
- **Part 2 begins with the first tool-using species.** The player names it and learns how the world shaped where it arose and what it inherits, including at least one choice the player made.
- **Powers in Part 2 are local and paid for.** The player can watch or spend mana on local weather and geography tools, including rain, clear skies, land shaping, river moves and salt. The society answers the changed conditions; the player does not direct it.
- **Detail where the species has been.** Close-up landscape renders only in regions the species has discovered, generated from the place and the seed so it is the same on every visit.

### Shaping the eons (Connie, Dec 17, 2026)

**Changed Dec 29, 2026 (the Let Life Unfold sprint).** The film no longer stops to offer the tools: the planet is shaped before the age of life. What follows records the first build. Its rules for shaping are still in the simulation, for worlds saved with changes in them.

**Built Dec 23, 2026 as the journey through the age of life.** At every chapter from first life on, the player can take up the worldbuilding tools that age allows. What that settled:

- Watching and shaping are equally good ways through. Shaping costs nothing, and nothing is lost by watching.
- The player changes conditions, never outcomes. No tool places life, and the band over the tools says what a change would do to what lies ahead.
- What has been lived through stays. An edit replans only the chapters still to come. Looking at a completed chapter again is a flight, not a return to it.
- The planet's great settings stay locked, and so do acts that would end the life that is there.
- An ice age is not an event every world gets. A hard age comes from the planet's own climate, or not at all.

The player can still act during the eons. Keep narrowing the scale as tool users approach. Let players discover what geography changes by playing the same opening two ways. The first chapter choice shelters a wild lineage on suitable ground near the future camps. The people still have to find it and learn to use it. The last migration changes how far one existing herd can range across suitable habitat before the first spring. Neither choice gives people knowledge or moves their camps. Skipping both leaves the unassisted history intact, and replay is for watching.

### Two ways to play Part 2 (built Dec 21, 2026)

At the owner's request, the player chooses how to go on when the first tool users appear. The choice is made in the naming dialog, and both modes continue on the same planet. **Sandbox** keeps the freedom of worldbuilding: every tool is free and works anywhere, land shaping reaches the scale of a mountain range and crosses the shore (people move off land the sea takes), any resource can be added or removed, including what villages hold, sow and keep, and time runs at any speed. **Chronicles** is human-centred: Mana pays for small, precise changes to the land, Acumen for what people do together, time runs at up to a week a second (a year a second until the December 24 playtest), and an intervention that makes the difference it was made for earns a 30-year jump that the player takes when they choose. The game judges each intervention by its aim: weather against the same seasons without it, a community in want carried through, a good made, a bed found, a kind taken up, a Great Person who lives to teach, a peace that lasts. In both modes the player changes conditions, not people: they can put gold in the mountain, but not dictate the gold rush. The rules live in the simulation core and are checked where commands execute.

### The society model

People, groups, culture, trade and conflict are simulated in `sim/core/include/societas/sim/`; subsystem reports are indexed in [sprints](sprints/README.md). The current loop follows these rules:

- Food, settlement and movement follow land, climate, rivers and local weather.
- Practices, beliefs, speech and forms of rule develop through local experience and contact; there is no universal technology ladder.
- Trouble comes from local conditions and the people's circumstances. Ground events use a deterministic schedule (`sim/core/include/societas/sim/upheaval.h`).
- A kept promise or a successful 25-year watch earns 2 Acumen. Bread for all also requires a successful weather intervention during the promise for a community already at food warning or crisis. Beating both Third Path forecasts earns 1. A birth costs 2 and a rite costs 1.
- Weather is judged when the cast settles, including any wait for harvest. The intended community must gain at least 2% of a year's food and the sum across all communities must be positive. The biggest gain and loss get priority in the seasonal voices when the first food changes are counted.
- A peace council may end a single existing war once both peoples are weary. It costs 8 Acumen and follows the ordinary consequences of peace for borders, grievances and trade.
- **Mana comes from their history.** Moments they would remember: the first harvest, the first village by a river, the first to settle beyond the homeland, a thousand people and more, hard times lived through, a generation without hunger. Never enough to fix everything. Milestones run on with the world (each order of magnitude of people to 100 million, the first town, city and great city, each new land of continental size reached), and a yearly income follows the scoreboard: how many people the world holds, how well its poorest tenth eat and how secure food has been. Suffering never pays.
- **The scoreboard measures this people.** Population is everyone; prosperity of the poorest is the food the worst-off place has for the year ahead; happiness is how secure food has been over the last five years. Planetary conditions keep their own names.

### Peoples that geography sets apart

Peoples form through settlement, migration, shared experience and contact. Current rules live in `sim/core/include/societas/sim/peoples.h` and the related sprint reports. Geography shapes who has what, who can reach whom, and what happens when they meet.

- **Land has a cost to cross.** Every place takes days to cross on foot or by boat: more in mountains, desert and cold, less along rivers; a shore is a short paddle, open sea a crossing few dared. Everything about peoples follows from these costs.
- **A people is the groups that stay in touch.** Groups linked by short routes are one people, however long the chain. A cluster cut off by a mountain range, a desert, a strait or plain distance for a century, and living differently for fifty years, becomes a people of its own, with a name from the world's own sound (the player may rename it) and a way of life from its land: river farmers, farmers of rain-fed fields, herders of dry grassland, fishers of a coast, hunters and gatherers. Nobody places a culture.
- **Contact follows from what each has and lacks, and the way between.** Salt (from coasts and salt lakes) keeps stores; food goes from plenty to hunger along easy routes and is eaten on long ones. Hunger beside full stores, on an open route, brings raids, warned of a season ahead: rain on the hungry, before they raid, takes away the reason. A raid burns a place, can drive its people out, and stops trade for a generation.
- **The people speak (living chronicles, built).** A few voices a season, from the simulation's state: what each place's trouble is, as they see it. Many voices about one thing mark the real trouble; now and then a voice misreads it or wants what would harm them, and the record shows why once it is over. Nobody speaks to anyone; nobody prays.
- **The first power over the land: a river's course (built).** The player can move a river into a new channel nearby: it waters new land and dries the old, and its consequences (a flood on the new plain, hunger on the old bed) come due years later and are traced to it in the record.
- **The invisible god's fingerprints (built, one rule).** An act that turns a people's fortunes (a rain that kept hunger away, a river that came or left, a deadly flood nobody stopped) may become a story they tell about the rain, the river or the valley. A story changes one thing they do: where they settle. Stories travel with a people that splits off. Nobody learns anyone did anything.

### From bands to towns: four sprints (built Dec 7, 2026)

Four sprints extended Part 2 together; current rules live in code and their reports are in `docs/sprints/`. Each follows one pillar: if it matters to the player, the world shows it, and what moves on the land follows real state.

- **Before the First Village.** Part 2 opens on mobile bands, not villages. A band lives season to season on what it gathers, fishes or herds, and invests what it can spare in shelter, a hearth and stores; a camp that weathers a lean season can afford to become a village. Where it moves, what it leaves in a cache and when it settles follow its land, weather and luck. Bands and camps neither trade nor learn practices: those begin with the village.
- **Rivers That Matter.** A river is a road where its water can carry a boat: deep enough in that season, gentle enough to pull a load back up. Rapids, dry beds and steep reaches stop the boats; goods then change to a road at a village, find another supplier or stop. Moving a river or shaping the land changes which ways are open.
- **A Living Town.** A village shows its season of goods: what its harbour landed, what it made, what it drew from its stores when a storm closed the sea, and where its hands went instead. Carts, porters and the crane move only for goods that really moved.
- **Knowledge Travels.** Villages work out practices from their own trouble or hear of them along open routes, rivers included, and take them up only where they fit. A people's beliefs, speech and way of deciding grow from what befell it and whom it met.
- **The weather's reach bounded the opening.** The opening's groups originally settled only within the known land's farthest reach, so every trouble they met was one the player's weather could answer. That bound has been removed: groups now settle anywhere they can reach and live, and the known land follows them.

### Towns and cities (built Dec 13, 2026)

A village can become a town, city or great city under the name it had at founding. Rank describes a place's people and roles. The land it works can spread independently of rank. A smaller village on a short land or river trade link can become a district of a larger town of the same people. The district keeps its name, homes, reserves and work (`sim/core/src/sim/settlements.cpp`).

- **A settlement is a group that grows past one cell.** Food, trade and culture still work on the group; the cells it grows into are its land.
- **Ranks follow people and roles.** Town: 5,000 people and one role; city: 20,000 and two; great city: 100,000 and three. The roles are market, port, seat of a chief, crossing and shrine. Sources: Bairoch (1988) for the urban threshold, de Vries (1984) and Chandler (1987) for cities, Modelski (2003) for great cities. Bend: a group is a whole district with its farmers, so the counts are the district's, not the walled town's.
- **Each cell is harder to take than the last (Connie, Dec 13, 2026).** A footprint can reach 37 cells (three rings), but n cells ask 2,000 × n^1.5 people (settled area grows as people to the 2/3: Ortman et al. 2014), a town may hold only its first ring, a city its second and a great city its third, and no larger town may stand within 36 km × √n (Christaller's 1933 spacing). Not every place is bound to become a metropolis; most towns stay at one to seven cells.
- **Decline leaves ruins.** A place that cannot fill its footprint gives up its outermost cell, one a year, and the empty quarter becomes a ruin. A rank falls only after ten years short.
- **A market is made by years of trade.** A place becomes a market when its trade averaged over about fifteen years reaches 3,000 goods a year, and stays one while that year's trade or the average holds 2,000: merchants come to a market they know, and keep coming through quiet years. One busy year makes no town, and a run of quiet years unmakes none.
- **The player may rename what the world named (Connie, Dec 13, 2026).** A place, a region, a volcano, a fault and a Great Person take a new name as a people does. The new name is the one used from then on, in tooltips and in what is written afterwards; what was written before keeps the old name, as history does.

### Where places stand, and how they grow (built Dec 22, 2026)

The map used to fill with places at an even distance, because every founder kept one free district on every side whatever the land was like, and wandering bands settled each gap that was left. Close up, each place was one ring of at most 76 homes near the middle of its district. Both have changed; the rules are in `settlements.h` (`founding`, `outlying`), `town_plan.h` and `settlement_sites.h`.

- **Good land holds neighbours; poor land keeps people apart.** How many of the six districts round a new village may already be lived in depends on what the land feeds, its water, how long it takes to cross and whether a market stands next door: four at most, none on ordinary dry ground, and on thin land not even the ring beyond. Founders also prefer water, a road and a market near by. River valleys and coasts fill; dry country and mountains stay thin inside a people's own land.
- **The first generations still have the pick of the country.** For 40 years after people begin to sow, the older, wider spacing holds, so the opening plays as it did.
- **A district is a main place and its hamlets.** The simulation counts the people of a district together. The view divides them: the main place carries the name, and up to 18 hamlets and farmsteads hold the rest, on the district's other good ground. The numbers add up to the district's population. Nothing about trade, food or trouble belongs to a hamlet on its own.
- **A site is chosen for its land.** Founders look over the banks, shores and open ground of their district for water (more at a confluence, a river's mouth or a sheltered bay), level land and a dry stand above the river, and lean toward the market that drew them. The site depends only on the land, so it never moves with size, zoom or a reload. Places from before save version 52 keep the ground they had.
- **A town grows from its first square.** Streets run along the water and the slope, lanes leave them, and plots line them, each with an age. A place of 300 homes is the oldest 300 plots of the same plan, so growth adds outward, fills old gaps and closes up the middle, and a shrinking place empties from its youngest plots. The first village stays in the middle of the city it became.
- **What stands on a plot comes from what the people do.** Workshops, barns, pens, markets, shrines and walls follow the place's practices, trade and roles. A place without boats has no landing, and a dry place has no waterfront.
- **Three bends.** A village has a home for every six people, but a large place has fewer homes than that: about 12 people to a home at 5,000 people and 17 at 16,000, up to 2,600 homes in all (`home_plots`). Homes per hectare are lower than in the densest walled towns of the past, because the game has single houses with gardens and no tall tenements. And the choice of land follows broad relief, not soil surveys: two banks of equal worth are decided by a small random preference that belongs to the district.

### A wider world and breathing room

Societies extend their known world as they settle: the land within 150 km of every lived-in place becomes known, and seafaring peoples can cross to other shores. Streamed quadtree tiles cover close-up detail across all known land. Known and occupied are different: a forest, coast, or ocean can be explorable without a settlement.

Keep time in the player’s hands. Fast-forward is useful through quiet stretches, especially early on. Give players a slow pace that leaves room to watch a busy harbor or explore a region in the middle and late game. Do not force a slowdown or a camera move because something happened elsewhere. Local playback can help with what the player inevitably misses.

**Normal Part 2 speed range.** The slowest unpaused speed is one simulated second per real second. Cap normal fast-forward at one Earth month per real second, using Earth units rather than the current planet’s month or season. Developer mode may keep higher speeds for testing. The age of life and local history playback have separate pacing. Check the live presets in a quiet early camp and a busy later settlement. For the first arrival, playtest one simulated hour per real second as a candidate default, not a settled preset. Check whether a player can follow a full day at the first camp without immediately reaching for fast-forward. Keep the confirmed minimum and cap. Not built as written: the game's fastest normal speed is 30 years a second. Whether the cap should stand for a world of cities is an open question in the [December 13 playtest](reviews/playtest-2026-12-13.md#questions-for-connie).

### Capabilities, not a universal ladder

Ages are optional descriptions of recognizable patterns, not mandatory steps, dates, or global unlocks. Start with small bands and make milestones visible through how people live. Later, food storage, seafaring, irrigation, and coordination between settlements can emerge in different orders. Geography creates needs and opportunities; contact can carry knowledge, and local conditions affect whether it is useful. Geography does not predetermine a society’s path.

Earth’s histories can inspire art and examples, but a Western sequence is neither the default route nor the yardstick for success. A maritime network and an inland irrigation society should both be able to thrive without ranking one as less developed. Test two places that develop and remain viable in different ways; a player should recognize the difference from settlements, routes, and daily activity rather than an era score.

### Capabilities

Eighteen capabilities share one rule set (`sim/culture.h`), and what each needs, does and says is data (`sim/core/data/technology.toml`). [The technology web](technology-web.md) explains the rules and where they lead. They are the first five practices (granaries, canals, the plough, palisades, drying racks) and pottery, weaving, copper working, bronze, iron working, the wheel, roads, masonry, terraces, fish weirs, tended wild land, outrigger canoes and star paths. Bands and camps can come to weirs and tended land; everything else needs a village. Each one is:

- worked out over generations from a need the simulation measures (spoiled grain, cold, a metal to hand, goods sent out, crowding on high ground), by any one of its routes, after an amount of work that is fixed and hidden for each region;
- learned along open links, in a few years for what can be seen and in generations for what must be taught;
- taken up only where it is worth doing and the village has what it takes (fuel, oxen, ore, people working together);
- kept up only while the village has the hands: what suits it least lapses, and it remembers why.

A few rest on others (copper working and iron working on a kiln's heat, bronze on copper working). There is no ladder: iron does not need bronze, a chief's far seat can bring roads before carts do, and a people can have terraces without the wheel.

Each capability changes a number the simulation uses, and each shows on the land or the globe. The design keeps both small. An effect is a share of a quantity that already exists (spoilage, timber need, travel cost, muster, wall strength, field area). A signal reuses a model, a material or a texture channel the views already draw.

The Great People callings for practices teach through `GroupCulture::teach(p, people)`. That call brings p and everything it rests on, and the culture's own fit and gate decide where the lesson is put to use. `culture::teachable(p)` lists the first fourteen; nobody teaches the four newest yet. The pilot and bridgewright support the existing sailing and crossing systems.

## Steering: nudge toward a living planet

Dec 3, 2026, after the first playtest. In the opening chapters, always ask how the game can nudge the player toward a planet that can host life as we know it. A planet on which a society can never develop is a dead end, not an interesting choice.

- **Much tighter limits on the orbit and planet controls.** The engine's ranges (any zone from Mercury to Saturn, eccentricity up to 1/3, tilt up to 180°, days from 6 hours to tidally locked, radius from Mars to 2.5 Earths) let the player stray far from a livable world. The player-facing ranges should sit well inside them, around values that support life.
- **Presets choose the difficulty.** Instead of free sliders, the player picks from preset planet sizes, spins and orbital characteristics. An Earth-like preset is the easy path; harsher presets, such as a small or large planet, a long or very short day, a high tilt or an eccentric orbit, are how a player asks for a harder game.
- **Earth-like defaults.** The default planet starts Earth-like: Earth's sunlight and year, Earth's tilt and day, and Earth's share of carbon dioxide in the air.
- **Nudge, don't block.** Within the allowed range, the game shows how the player's edits change the hardships the first people will face.

Decided Dec 3, 2026, before sprint 2:

- **Presets on six separate axes:** size, day length, tilt, orbit, year length and oceans each offer three or four presets labelled by difficulty, and an Earth-like button resets them all. Tidally locked is the hardest day-length preset.
- **A small tuning band in play:** presets are chosen at New game. During play the player can nudge each setting only within a tight band around the chosen preset.
- **Geological time speeds:** the barren-rock era gets speeds from 1,000 to 1 million years per second, with the climate in yearly-average mode, so the atmosphere answers sun distance through its real mechanism. Its rates start from the real ones and may be bent for play (see "Science: facts first, then distort").
- **Gravity caps relief:** brushes cannot raise terrain above a height set by surface gravity (about 9 km on Earth, higher on smaller planets), and the inspector says why.

This narrows "the planet is fully customizable" in the pitch: customization stays, but inside a range chosen so that life, and later a society, remains possible.

## Powers scale with the timescale

What you can change depends on how fast time is moving. When millions of years fly by, moving continents is believable; once a civilization is in place, it is not.

| Chapter | Time speed | Your powers |
| --- | --- | --- |
| Barren rock to first life | Eons | Orbit, sun distance, oceans, continents: forgiving and freely available |
| Complex life | Millions of years | Continents harder to move; climate and coastline tuning |
| Early intelligence | Thousands of years | Regional climate, a river's course, a single volcano |
| Civilization | Centuries to years | No continent moves; economic and human-scale nudges through geography |

Later powers must feel like new tools, not lost ones. Ideas for the civilization era, all still working through the physical world:

Decided Dec 15, 2026 (Powers That Grow): the civilization's powers are always there, with prices that rise with the people they touch (`(1 + people / 5,000)^0.4` times the base price), rather than unlocked by era. Connie confirmed that the player may bring disease: both a plague that kills in one place and spreads along trade and to near neighbours, and a crop blight, each rare and costly and previewed with who dies or loses and who is likely spared. Built: a wet, dry, warm or cold decade, a great spring, a pass opened or closed, plague and blight. Still ideas: a calm or stormy sailing season, a land bridge or ford, a harbour silted or deepened, a fertile flood.

Decided Dec 16, 2026 (Living Resources): Connie confirmed that wild ancestors of crops and herds belong in the game and that the player may spread them. Each world has seven invented wild kinds (four plants, three herd animals) with climate ranges and native areas from its seed and climate; the homeland always has one plant, growing where the first people live. A people sows or herds only a kind it holds or finds wild; kinds pass between neighbours, along trade and with migrants, only where their climate fits, so they spread along latitudes more easily than across them. Following Diamond's critics, garden plants (the land's own lesser crops, as in eastern North America and New Guinea) let any settled people farm in time, at about two-thirds of a grain's yield. The power lets a wild kind cross a barrier of 120 to 1,600 km at a price scaled by the people who could take it up. The default worlds hold 13 to 36% fewer people by year 1500 than with the old universal crop; whether that is right is open.

Decided Dec 16, 2026 (Living Resources, second part): at the owner's request, pastures show their village's herd; pioneers, voyagers, raid refugees, hungry groups and new villages weigh land by what the crops and herds they hold, or find wild there, would feed (`living::settle_value`); two wild fibre plants (cool and hot country) raise a farming village's fibre; and each herd animal carries a sickness. The sickness rises in crowded places that keep the herd, passes along trade and to neighbours, and kills a quarter of a place whose people never kept that herd against a twentieth where they did; survivors are seasoned. Keeping is judged per people, not per village. Wool is not counted, because a herd's fibre made herding peoples fibre traders and carried knowledge along that trade. Save version 37. The yearly cost rose about 7% on the planetwide save after the three allowed optimisation rounds.

Decided Dec 16, 2026 (Living Resources, third part): the owner accepted the 7% cost for now, to be won back in a later session, and will judge sickness's toll and frequency in a playtest. A place's panel shows its crop, fibre and herd, how far they are bred, and the sicknesses it came through. Kinds adapt: a kind grown outside the temperatures it thrives in is bred toward the land, 0.02 °C a year in half-degree steps, at most 5 °C, and the bred kind travels with migrants, neighbours and trade. Grain and livestock routes carry their sender's crop or herd (seed, stock and the herd's sickness), and a root crop spoils twice as fast as grain. Save version 38. Worlds are 3 to 5% larger by year 1500; the yearly cost rose about 1.4%.

Decided Dec 16, 2026 (Living Resources, fourth part): at the owner's request, wool is its own good, apart from plant fibre: a village shears the hill flock (or, half as well, the cold-country herd) it lives by; people of cold lands and weaving towns want it, and flock country can live by selling it along its own routes. A village is exposed to a herd's sickness, and loses a twentieth rather than a quarter, if it keeps the herd or has traded or neighboured with keepers for 50 years; this replaces judging keeping per people. A herd's sickness keeps going round only among 300,000 people joined by trade and neighbourhood; elsewhere it dies out, can strike again after 20 years, and kills the share born since (all after 60 years), as measles did on the Faroes in 1846. Save version 39. On seed 9 the cold-country herd's sickness now kills 2.96 million rather than 596,141, because most places had not lived near the newly tamed herd. The yearly cost rose about 5% on a seed-22 save.


- **Resources:** reveal a seam of iron or copper, or let a gold rush happen in one region.
- **Fertile land and trade:** open a floodplain or a route at the right moment.
- **Disease:** a plague hits one empire and spares its rival.
- **Climate events:** a failed harvest at just the wrong time, a stable climate that lets a society advance, or an asteroid if you play it adversarially.

### Shaping the young planet

From the sprint 2 playtest, Dec 3, 2026. Connie's changes with the mouse and brushes "felt small. It really did feel small." These decisions give the player a bigger hand in the early eons and replace knobs with events in the world.

**A bigger hand.** All four of these:

- Tools sized for the era: at geological speed, drag whole continents, raise mountain ranges, open seas.
- Planet-scale acts, like a volcanic age that pumps out carbon dioxide or a comet that delivers water.
- Show the ripple: after each change, show which hardships moved and why.
- Local wins count: a good place matters as a first home for the people, alongside regional conditions.

**Acts instead of sliders.**

- The ocean-level slider is too direct. Water changes through events in the world, which makes terraforming fun and story building rather than knobs, sliders and menus.
- Adding water: icy comets; volcanoes outgassing water vapour over millions of years.
- Removing water: cooling the planet to lock water in ice caps, water drawn into the rock at plate edges, or a hot sky leaking it to space (the riskiest, and how Venus and Mars lost theirs).

**Built Dec 23, 2026: a toolbox for a living planet.** The owner asked for far more creative power before the age of life. What that settled:

- Tools are grouped by what the player wants to do (land, water, climate, geology, riches, events), and one gesture means one thing: hold and draw, draw a path, click a place, or drag to aim.
- Digging moves no water. How much water the planet has is its own control, stated as an amount to add or take away, beside the comets and volcanic gas that do the same as events.
- A climate tool says what kind of cause it is: the planet's air, the ground's own colour, or a temporary influence that fades and is listed until it ends.
- Everything can be undone, great impacts included, by keeping the world from before (the last eight). Experiment costs nothing.
- Natural riches placed here reach the age of life. Forests, game and goods wait for life.

**The moon-forming impact.**

- In the very early game, the player can choose to cause a giant impact that makes a moon.
- The player designs the moon they want (its configuration), and the game works out the impact that would make it (body size, speed, angle), then plays it out as an animation so the player sees what must have happened.
- The impact also sets the planet's spin and tilt, so it can replace the orbit and spin sliders.
- A moon matters: big tides make tidal pools (a strong candidate for first-life cradles), it holds the tilt steady (without one the tilt and climate can swing wildly), and its pull slowly lengthens the day.

## Scoring, rewards and consequences

The Part 2 scoreboard rewards a society that does well for everyone, not just the biggest empire.

- **Population:** how many people the planet supports.
- **Prosperity of the poorest:** how wealthy the society's poorest people are.
- **Happiness:** how content the people are.

**Rewards are rare and earned.** Milestones grant mana for local tools that change physical conditions, such as weather. The player can shape the conditions people face, but does not script what they do.

**Consequences push back.** Mistakes in your geography come due: a volcano you neglected finally erupts, or bad luck strikes. With rewards come consequences, depending on how the story unfolds.

### Meaningful history

The society scoreboard above describes **how people are doing now**. It should not be asked to measure whether the world has had a remarkable history. Those are different questions and can have different answers.

Civilizations may flourish, divide, migrate, merge, decline or disappear. Disappearance is not automatically failure, and indefinite survival is not the only successful outcome. The player is not required to rescue every society or preserve one dominant civilization forever. History should matter through visible, causal consequences in the world.

Do not add a separate score for historical depth now. Revisit only after the history systems are built and play shows that players need a way to compare worlds.

### Losing: runaway Venus and Mars

From the sprint 2 playtest, Dec 3, 2026.

- Hard planets can die without the player stepping in. A losing condition is motivation to pay attention.
- Losing is a runaway past a point of no return: a Venus (heat traps water vapour, the oceans boil off and leak to space) or a Mars (ice reflects sunlight, the planet freezes and its air thins).
- The current climate thermostat always pulls the planet back to safety, so real tipping points are needed beyond it.
- Warning signs build first, subtle at the start (steaming oceans, creeping ice, a dial edging to its red zone, then an alarm), so the player can act.
- Not hardcore: the player can load an earlier save. The game saves automatically when the first warning sign appears, so there is always a "revert to last safe point" and the player doesn't have to guess where things went wrong.
- Presets no longer have to be safe: hard presets may produce planets that need saving.

## Platform and core loop

Societas is a PC game with an observe-then-act rhythm: set the planet up, press play, lean back and watch, and step in when something big happens or you choose to make it happen.

- **Platform and controls:** PC, with mouse and hotkeys. Decided Dec 13 (Connie): the default layout is a 4X one, mouse-led, with panels on the F keys and tools on numbered slots; an RTS layout (WASD and screen-edge panning) is one choice away in Options, and every key can be rebound (`game/scripts/controls.gd`).
- **The map is a globe:** a 3D planet you spin and zoom; it flattens out as you zoom in for detail.
- **Time controls:** real time, with fast-forward to the next event or milestone and a pause button.
- **Between interventions, you explore:** play detective, zooming into regions and spotting hints that something is going wrong before it gets bad.
- **Crises reward attention:** the sooner you catch a problem, the smaller its impact. Miss a hot spot under the ocean crust that an early decision left in place, and a volcano turns a calm stretch into an emergency you scramble to mitigate.
- **Readable warning signs, middle path:** clues like tremors start subtle, and your tools for reading them improve as you play.
- **Mastery becomes automation:** once you notice and mitigate something by hand (say, catching tremors early), the game rewards you with a tool that automates it, like an earthquake detector, so your attention moves on to a harder system.

### Living chronicles

Individual people's lived experiences, read region by region, are the game's hint system. They keep your finger on the pulse of a society and help when you feel stuck: the farms work, trade is stable, there are no wars, but nobody is inventing space flight.

- **Voices hint at the next nudge:** a farmer complaining that the river floods every spring, or a scholar who can't get rare metals, points to a change in the geography.
- **Fits the invisible god:** people wish and grumble to nobody in particular, and you happen to be listening.
- **Some voices mislead:** people don't always know what they need, and some want things that would harm them. These red herrings add difficulty.
- **Reading them is a skill:** one voice may be wrong, but many people across a region grumbling about the same thing likely marks the true bottleneck.

Sprint 7 built a first version for the early peoples: voices on the map close up and in a panel, grouped by place, with wrong ones explained once their trouble is over (see "Peoples that geography sets apart" above).

## A world with memory

**Direction agreed Dec 5, 2026:** a world that remembers is foundational to Societas's long-term appeal. The player should become attached to a civilization and want to watch its history unfold, feel like a god watching over an entire world, and take pride in creating a beautiful planet. The defining experience is emergent storytelling, supported by creation, stewardship and discovery.

History must be more than a timeline of text entries. It should accumulate in the world itself. A place should carry evidence of what happened there, and those traces should remain meaningful after the people who made them have changed or disappeared.

- **Consequences become memory.** An intervention can create an outcome the player did not intend. Rain that saves a harvest may be too intense and flood a valley. The flood becomes a remembered event; later generations avoid the low ground, move villages uphill, or build elevated homes. They learn through their own experience. The player does not directly teach them.
- **History changes places.** Settlements grow, move, transform, are abandoned, and may become ruins. Old roads, terraces, altered river courses, burned forests, eroded coasts and reclaimed buildings can make past events visible.
- **Memory is causal, not decorative.** A scar, ruin, custom or architectural adaptation should be traceable to an actual simulation event or accumulated condition. Do not scatter random ruins merely to make a map look old.
- **Civilizations are not immortal objectives.** Societies can rise, divide, migrate, merge, decline and disappear. Their influence can persist through descendants, shared practices, altered landscapes, routes, monuments, ruins and stories.
- **The world is worth looking at.** Prefer visual storytelling on the planet to explanatory paragraphs in dashboards. Text and data remain useful for explanation, but should point back to places and visible evidence.

### The first remembered place (sprint 8, a proposal for review)

One chain is built, end to end; everything else in this section is still direction.

- **What is remembered:** a flood that killed (20 or more dead of hunger) and that nobody answered. It becomes the story its people tell about that valley ("The year the river rose at …"), as in sprint 7, and it never fades while that people lives. A daughter people takes it with them.
- **What changes:** they no longer live on that flood ground. The villages the flood reached move their houses and granaries to the nearest terrace above the river, on the valley side, and keep farming the flood ground below. New villages of theirs pass the flood ground by for drier land, or build above the flood line from the start. Nobody tells them to; a people that never suffered the flood builds on it.
- **What the land keeps:** the old village site on the riverbank, its footings and a worn path up to the village above. It outlasts everyone who saw the flood and every notice about it. Clicked, it says what it knows (the year, the dead and the displaced, the moved river if there was one, the story), and the record opens at the chain from the site back to the flood and the river.
- **Why it matters later:** the next flood finds their granaries dry. The crop on the flood ground still drowns, so a great flood can still bring hunger, and their new villages pass by the richest land.
- **Open:** whether repeated small floods, damage without deaths or a flood the player answered should be remembered too; whether stories should fade, or be told differently by people who never saw the flood; whether a newcomer people should learn from the old site; what other events (drought, raids, a moved river's dry bed) should leave traces of their own.

### Visual variation and historical layers

The planet should feel detailed and varied without requiring an expensive unique model for every location or era. The intended direction is a reusable family of assets whose appearance is selected and combined from simulation state:

- **Biome identity:** vegetation, ground cover, rock, water edges and settlement forms appropriate to the local biome.
- **Environmental condition:** wet or dry, lush or sparse, seasonal, snowy, burned or recovering.
- **Age and history:** young settlement, mature settlement, abandoned place, ruin, and vegetation reclaiming old structures.
- **Cultural adaptation:** architecture, materials, farming patterns and infrastructure shaped by local resources, climate, history and the people who live there.

A settlement in an arid basin should not look like one in a wet tropical forest. A community with a remembered flood should eventually look different from one that never experienced it. Reuse base meshes, material and texture variants, seeded placement and overlays rather than requiring every combination to be a separate high-cost asset. Selection should be deterministic from location, seed and simulation state, so revisiting a place gives the same result unless its history has changed.

The level of detail should follow the camera: recognizable regional patterns at planetary scale, individual terrain and vegetation at regional scale, and settlement layout and architecture at close range. The performance budget remains a constraint; visual richness is not permission to make every object unique or expensive.

These are art and systems directions to prototype, not a completed asset specification.

### Three ways to look at the same world

A promising presentation model is three complementary lenses over one simulation, not three separate games. Their names and boundaries remain provisional:

- **Observer — experience the world.** A quiet, cinematic view with minimal overlays, environmental motion and lighting, a camera that makes it pleasant to follow places and events, and optional tours. The player can pause or change time speed.
- **Strategist — understand and intervene.** The fuller simulation interface: geography, climate, resources, populations, settlements, routes, warnings and intervention tools. It should help the player understand causes, trade-offs and likely consequences without implying direct control over people.
- **Historical — understand how the world became this way.** A timeline and historical inspection tools: revisit eras, compare before and after, follow migrations and routes, inspect the rise and decline of societies, and connect present-day landmarks, ruins and cultural adaptations to past events. Historical viewing should not mutate the live simulation.

These lenses are parked while the map-first Part 2 experience is tested. When revisited, they should change emphasis, camera, overlays and available inspection tools without hiding essential context arbitrarily. A player may select a settlement while observing and see a small identity card; the same place can open into deeper analysis in Strategist or its past in Historical. The existing cinematic-mode idea and living chronicles should be developed in relation to this model, not duplicated as unrelated systems.

**Society views and the ledger (A Ledger for a Growing World, Dec 15, 2026).** Part 2 has its own map views: population, peoples, settlements, trade, food, capabilities, beliefs, speech and conflict, each with a legend, laid over the painted land the way the planet's layers are (the land's shading stays under them). The planet's layers stay under **Planet**. The ledger is a full-screen book with five tabs (peoples, settlements, trade, knowledge, timeline); a row closes it and flies the camera to the place, so the map stays the centre and the book is a way to find things on it. The outliner is the short list of places and peoples the player follows, saved with the game. The lenses stay parked: the views and the ledger are tools any lens could use, not modes. The Historian, the unreliable in-world scholar accepted on Dec 9, is not the ledger's voice yet: the ledger reports what the simulation knows, exactly, and a scholar who can be wrong belongs with the news and the chronicles, where a voice is expected.

## Look and zoom levels

The art direction is about 80% stylized and painterly, 20% data-forward. The painterly world is what you see while you lean back and watch; atlas-style data layers come up when you switch into detective mode.

- **Stylized base:** soft colors, like a living diorama. It ages well and suits a small team.
- **Data overlays:** clean, map-like layers for climate, tectonics, trade and the scoreboard metrics (population, prosperity of the poorest, happiness), in the spirit of Civilization and Cities: Skylines.
- **Three zoom levels:** planet, continent and city.
- **A fourth, block-by-block level is undecided:** it costs performance and assets. The living chronicles may already give the street-level human view through stories instead of tiny 3D people.

### A planet that feels alive

From the sprint 2 playtest, Dec 3, 2026. The planet felt static in play: no visible wind, no sun in the background, no movement. Everything here still comes from the simulation (see Art direction decisions).

- A visible sun, with the day-night line sweeping across the globe.
- Clouds and weather drifting along the real wind patterns, so trade winds and storm tracks can be seen.
- Ocean currents as slow, shimmering flows, with warm and cold water showing in the colour.
- Seasons you can watch, with snow and ice advancing and retreating.

### The simulation you can see

From the sprint 3 playtest, Dec 4, 2026. The game still felt static: a volcanic age left no evidence on the planet itself, no smoke, no ash, no change in the lighting mood, only the "dry data visualization layers". What the simulation does should show on the planet, not only in the data.

- Events you can see: ash plumes and smoke drifting on the real winds and a hazier sky during a volcanic age, comet streaks and craters, steam over hot seas.
- A sky that sets the mood: hazier and redder as the air thickens, white when the planet freezes.
- An ocean currents data layer.
- Toggles to hide the moon (it blocks the view when it passes in front of the planet), the sun (its light popping in and out is distracting) and the clouds (they block the terrain).
- Clouds that aren't only an equatorial band.
- A brush mode with different brush types, including smooth and roughen. Scroll zooms, shift-scroll changes the brush size, ctrl-scroll changes the brush strength. Left click raises terrain, right click lowers it, middle click moves the camera.

### The data panel: mini maps

From the sprint 2 playtest, Dec 3, 2026. In play it was hard to see all the data at once while shaping the planet.

- A column of small flat maps on the right side of the screen, each a rectangular projection of the whole planet showing one layer (distortion at the poles is fine). The globe stays the central view.
- Every layer gets one: temperature, rainfall, wind, ice, biomes and the rest; the first-life cradles layer is replaced by one map for each hardship (Dec 8, 2026).
- **Part 1 worldbuilding:** the right-hand planetary mini-map drawer belongs here. The player can show or hide maps or hide the drawer. **Part 2 societies:** leave this drawer out. Let boundaries, icons and motion show what is happening on the map, with short details available on hover, selection or keyboard focus.
- Suggested: click a mini map to put that layer on the globe; hovering anywhere drops a matching marker on every map.

### Art direction decisions

The initial art direction was set on Dec 3, 2026, before sprint 2. The distinction between scenery and gameplay signals below supersedes the earlier ban on decoration.

- **Scenery adds life; gameplay signals tell the truth.** Decorative texture, props and ambient motion do not need their own simulation entities. Anything that looks like a gameplay signal must reflect actual state: snow follows temperature, and boats moving along a trade route mean trade is happening. A boat rocking at a dock can be scenery. Make the two visually distinct. A decorative old wall is not an inspectable trace of an event.
- **The default view is "True colour":** the planet as an astronaut thousands of kilometres up would see it, with no data layer on top. The name comes from satellite imagery, where true colour means "as the human eye sees it", and the data overlays are its false-colour counterparts.
- **Green means life.** A lifeless planet is bare rock in muted browns, greys and beiges. Green never appears in True colour before life exists, so its arrival is the visual payoff of that milestone. Potential biomes stay a data overlay.
- **No visible hexes.** The simulation runs on hex cells, but every view samples them smoothly: soft coastlines, blended colour. **Developer mode** has a switch, off at first, that strips the smoothing and artistic liberties and shows the raw cells for inspection and debugging.
- **UI: a consistent visual style, different by part.** Keep the controls timeless, neither futuristic nor antique, without requiring the same panels in every era. Part 1 supports worldbuilding; Part 2 leaves room to watch societies.

**Reference seeds,** to plant ideas, not rules to follow. The images are not kept in the repository, because none of them is ours.

- **A planetarium-style space app:** a dark instrument panel around a central globe, with data layers as small map previews beside it and a cutaway of the planet's interior. The model for the UI and for data views as companions to the globe.
- **A shaded-relief map of Alaska's Kenai Peninsula:** strongly exaggerated hillshade, warm bare rock and snow on the peaks, green only in the valleys, a pale flat sea with faint depth lines. The closest guide to True colour: relief drawn boldly, with life following water and shelter.
- **A painterly fantasy-continent map:** colour that drifts continuously with climate, from snow through cold browns to green and a desert ochre, with soft painted texture and branching rivers. Climate should read as gradients, not as bordered zones.
- **A top-down city-builder map export:** hypsometric land tints, meandering rivers, vegetation drawn as speckled density rather than flat fills. A guide for the continent-scale and data views.
- **An oblique view of a dense city-builder metropolis:** at a distance a city reads as a texture and a mass along its rivers, not as single buildings. A guide for the city zoom and for keeping its cost down.

## Science: facts first, then distort

> "Get your facts first, and then you can distort them as much as you please." Mark Twain

Dec 3, 2026. This is a guiding principle for the whole game. Every system starts from the real mechanism: what actually happens, why, and at what rate. Once that is known and modelled, the game may bend it as far as play needs, whether rates, ranges or outcomes.

- **Know the fact before bending it.** A distortion is a choice made against a known baseline, never a guess that stands in for one.
- **Write every distortion down,** with what the real value is and why the game departs from it. The star that never brightens (technical design 3.8) is the model.
- **Distort for play, not for convenience.** A bend should make the game more readable, more fun or more fair, not just make the code easier.
- **Keep it explainable.** A distorted rule must still give surprises that players can work out.

Examples from sprint 2:
- **Tidally locked worlds:** real tidal locking happens mostly around dim red dwarfs, not Sun-like stars, yet a locked world is a fascinating planet to play on. It is offered as a hard preset, and its climate may be bent so that its twilight band can hold life.
- **Carbonate-silicate thermostat:** it is modelled on its real mechanism. Its response time may be shortened if the real one is too slow to read in play.

## Simulation model: a rules-based climate model

The simulation is what makes or breaks Societas, and its value comes from detail. The planet runs on a rules-based climate model: believable and explainable, built on the rules of thumb geographers use, not real physics.

- **Why not real physics:** full fluid dynamics is enormously expensive and players couldn't read it. The goal is biomes that make sense, not exact weather.
- **Detail that matters:** elevation, latitude and poles, albedo, wind currents and ocean currents, since large-scale climate shapes society.
- **The butterfly effect:** without the warm Atlantic current reaching the British Isles, England would be far colder and the British Empire might never have existed. Players should discover effects like that.
- **Rules of thumb:** rain shadows behind mountains (the Andes leave one side dry and the other rainforest), wet and dry bands by latitude, warm and cold currents along coasts.
- **Layers that feed each other:** tectonics shapes the land, the land steers winds and ocean currents, those set the climate, the climate decides biomes, and biomes decide what life and farming can do. Change one layer and it ripples upward.
- **Each layer ticks at its own pace:** tectonics barely moves in human eras while weather updates constantly, matching how your powers shift as time slows.
- **Explainable surprises:** when something surprises the player, they can work out why.

**First playable slice (suggested):** a planet you can shape, with climate zones that respond as you change it, before life enters the picture.

## Tech stack (first pass)

Godot for the game and visuals, with the simulation core written in C++. Connie directs and Claude Code does the development.

- **Engine, Godot:** free and open source, and its scenes and scripts are plain text files that Claude Code can read and edit directly.
- **Simulation core, C++:** a billion-year planetary simulation is heavy maths, and Godot's own scripting language is slower for that. C++ is officially supported through Godot's extension system, which means better docs and fewer surprises on Godot updates. Rust was considered, but its Godot bindings are community-made.
- **Keep simulation and visuals separate:** the planet's maths runs on its own, fast and in the background, and Godot only draws what it produces.

## Setup, menus and updates

Windows first, with the easiest possible setup: download, run the executable, and the game starts.

- **Packaging:** Godot exports the game as one executable, with the C++ simulation shipped as a small library beside it.
- **Title screen first:** a classic main menu with New Game, Load Game and Options over the young system, then the planet forming ([the opening](opening.md)), then the barren rock.
- **Updates through GitHub Releases:** the game checks the repository's latest release now and then, and offers the download if a newer version is out. No Steam for now.
- **Code signing, later:** Windows SmartScreen warns people about unsigned executables, so a code-signing certificate may be worth getting before a wider release. Tabled for now: Connie is the only player and accepts the warning.

## Ending and future scope

**Direction agreed Dec 5, 2026:** the long-term experience should be sandbox-like, closer to a choose-your-own-adventure than a single prescribed race to a fixed ending. There is no required win condition that every player must pursue. The player may define an aspiration for a world, pursue several at once, change direction, or simply watch history unfold.

The player may pursue goals such as building a geographically diverse habitable world, seeing multiple civilizations coexist or compete, guiding a society toward milestones without directly controlling it, or watching isolated societies develop independently. These are examples of player-authored goals, not an exhaustive quest list.

- **Societies keep advancing:** a modern society need not look like ours. Geography shapes its culture, values and manners, but the drive is always to keep advancing.
- **Base game stays on the home planet:** scope is fenced to one planet for now.

### Owner decisions, Dec 7, 2026

Decided by Connie on Dec 7, 2026. Current implementation is in the code and sprint reports linked below.

- **Past decisions don't hold the game back.** Revisit choices when new mechanics and evidence call for it; code behavior is the current reference.
- **Slow speeds keep the world alive.** Speeds below a season exist so the player can explore the world without pausing it. The world keeps animating at them (weather, sun, land, routes and their traffic), so the player never has to stop the world to look around. The art direction leans on this: the world should feel animated and lively. Their units are the planet's own day by default, so a day a second is one of the planet's days; the existing Options row "Count Earth years, not the planet's" switches them to Earth-equivalent units. It is one control, not two. Built Dec 7: the units are the planet's own day (the one Options row switches them and the calendar to Earth's), and the player's weather fades in and out within seconds at every slow speed; at a second and a minute a second the sun and the land stay near-still, which is their true rate.
- **Town badges show trouble.** The badge sits over the affected place and shows the kind of trouble and whether hunger has begun. The clock and camera stay with the player. Hover or activate the badge to read the forecast and its cause.
- **Part 1 is rethought around how hard the society's life will be (Dec 8, 2026).** Part 1 assumes that intelligent life will arise on the planet. The world is always habitable; what the player shapes is how easily, how soon, and in what ways it will be hard for the people who arise. The question the opening answers changes from "will life start?" to "in what ways will life be difficult here?".
  - **Measure hardship, not odds of life.** The first-life cradles view and the habitability odds readout are removed from the opening; they do not stay as scaffolding. The world's hardships for a people are measured instead: scarce fertile land, harsh or swinging climate, isolation, poor soil, scarce salt, floods, droughts, volcanic and seismic risk, and how few places make a good first home. Each reading names its cause on the planet. The player's edits to the planet (shaping land and water, orbit, spin, star, moon) answer "in what ways will it be difficult?".
  - **How long intelligence takes is part of the difficulty.** A harsh world takes longer to produce the first tool users than a kind one. It is a reading the player sees and the film's length and content reflect, derived from the same hardships.
  - **The eon film tells that difficulty.** A world that will be kind to its people gets a film much like Earth's story. A hard world gets a different film that spends its time on the features that will make the game hard: the long ice age, the thin and dry interior, the strait or desert that will keep peoples apart, the volcanic belt. The film's content follows the measured hardships; its camera, timing and wording stay authored. *Since Dec 23, 2026* the journey tells the hard age the planet's own climate brings, and the hardships the people inherit are told where they are named (see "The age of life").
  - **Presets stay as difficulty.** The presets-as-difficulty idea (see "Steering") is kept, and its meaning moves from "can life start" to "how hard will the first society's life be". The player knows what they are asking for before the commit.
  - **The player chooses where the first peoples begin.** At commit, the player picks a starting place on land. The readout shows its difficulty and causes. The core checks the food and water floor (`sim/core/include/societas/sim/start.h`).
  - **A deliberate exception to the pillar (accepted by the owner, Dec 8, 2026).** Choosing the start places the first people, which the geography pillar otherwise forbids. It is allowed once, at the commit, as part of building the stage: the player chooses where the story begins, never what the people do, and never again after the commit. The film says why the people arose there ("you chose the high desert; here is what it asks of them"). Record it as a distortion with its reason when it is built.
  - **A floor for food and water (accepted, Dec 8, 2026).** A start must pass a baseline so the people do not die off at the opening. Proposed test: the place has fresh water within a short walk (a river, a lake or a spring), and its wild food, in a bad year of its own climate (about one in twenty, from the weather's local swing), still feeds the opening band for the year. The map greys out places that fail and says which part failed and by how much; it offers the nearest place that passes. Freedom stays complete in the sense that matters: a polar coast with fish and sea mammals can pass, an inland ice cap cannot, and the player can edit the planet in Part 1 until their chosen place does. The test lives in the sim, uses the same food and water models Part 2 uses, and its thresholds are set when it is built.
  - **The opening’s known land is centred on the homeland.** The 1,500 km reach is measured from the player's chosen start, as it is now from the homeland (technical design, "the opening's reach"), so every trouble the people meet is one the player's weather can still answer.
  - **Higher risk, higher reward (accepted, Dec 8, 2026; the four kinds of reward below are agreed).** A harder start earns more. Mana from milestones is scaled by the start's difficulty, from the base amount at the easiest start up to about double at the hardest (proposed; the curve is tuned in play). Only milestones reached count, so choosing a hard start earns nothing by itself and cannot be used to farm mana: the first harvest, the first village and the rest must still happen. Other rewards to consider: a larger opening store of mana to meet the first crisis; earlier instruments (see [engagement ideas](sprints/engagement-and-retention-ideas.md), idea 3), because a hard start gives more trouble to read; a mark on the world's record naming the hard start and how it went; and a founding story told by the first people about the place they chose, only when they come through a lean first generation.
  - **The Part 1 scoreboard is rethought (accepted, Dec 8, 2026).** Its dials (population as the share of the planet that can support life, prosperity of the poorest as how livable the harshest regions are, happiness as climate stability) were written for the habitability puzzle (see "Scoring, rewards and consequences"). They are replaced by three dials that show the player how their edits move the difficulty: **Ease** (how kindly the world treats a first people overall), **Time** (how long the first tool users take to appear) and **Steadiness** (how steady the climate and the land will be over the people's first millennia: floods, droughts, swings, volcanic and seismic risk). The chosen start's own difficulty is shown beside them, not folded in. Part 2's dials, which measure this people, are unchanged. Names and exact meanings are tuned against contrasting worlds and presets.
  - **Time to first intelligence is a capped quadratic (decided).** Let `D` be the world's overall difficulty from 0 (the kindest allowed world) to 1 (the hardest), then `time = T_min + (T_max − T_min) × D²`. The square keeps kind and middling worlds close to Earth's span and makes the hardest worlds noticeably slower. `T_max` is a hard cap, so no world makes the player wait without limit; the age of life can also be passed straight through. `T_min` and `T_max` are set from Earth's own history as the reference when it is built, and written down with the other distortions.
  - **How the hardships combine into readouts the player can act on (accepted structure, Dec 8, 2026).** The aim is a reading that explains itself and that the player can move with an edit.
    1. **Score each hardship on its own, with a cause.** Each of the nine hardships gets a 0 to 1 score from real simulation quantities (for example food per person in a bad year, the share of land with a swinging climate, river flood risk, distance to salt) and a named place or feature behind it. Click a hardship to see its place on the globe and a one-line reason.
    2. **Sort them into two families.** *Means* (fertile land, poor soil, salt access, few good first homes, isolation) feed **Ease**. *Swings* (harsh or swinging climate, floods, droughts, volcanic and seismic risk) feed **Steadiness**. A family reads the worse hardship more heavily than a plain average would, such as a weighted power mean, so one severe flaw is not hidden by many mild virtues.
    3. **Measure the stage and the start separately.** The planet-wide dials score the land the first people could ever reach, weighting the best places most, since the player picks the start. The start's own difficulty scores the area within 1,500 km of the chosen place. Moving the start changes only the second.
    4. **Overall difficulty `D`.** `D` combines Ease and Steadiness with the same worst-weighted rule, and Time follows from `D` by the curve above. A hard world is hard because of identifiable causes, not an opaque number.
    5. **Show the ripple.** After each edit, show which hardships moved and by how much, with the previous value kept as a ghost marker, and a short note naming the edit's effect ("the new strait cut isolation up, flood risk down"). This continues the design notes' "show the ripple" decision and replaces the live-odds flash.
    6. **Presets calibrate it.** Each preset's overall difficulty sits as a tick on the dials, so the player sees where their world falls between "Earth-like" and the hardest preset.
    7. **Per-hardship maps replace the cradles view.** In place of the first-life layer, each hardship has its own small map (see "The data panel: mini maps"); the player can show the one they are working on.
    8. **Show two families, with a detail view (decided).** The main readout shows only the two families, Ease and Steadiness, with Time and the start's difficulty beside them. A detail view opens the nine hardships, their causes and their maps. The player does not face nine rows by default.
  - **Tuning follows evidence.** The exact scores, weights and thresholds are kept beside the implementation in `sim/core/include/societas/sim/hardships.h` and `start.h`, with rationale in the relevant sprint reports.
  - **A second currency now exists.** Acumen, earned through promises, Carry the Flame and the Third Path, buys Great People, rites and envoys (see the [creative review](creative-direction.md)). Mana stays the currency of physical change. Local instruments still improve through use and do not need a currency.
- **Options keeps its new rows.** Graphics and Earth years stay. Options will become a full settings page as the game's menus grow.

### Owner decisions, Dec 9, 2026 (Restless Ground)

Decided by Connie on Dec 9, 2026 (`sim/core/include/societas/tectonics/tectonics.h` and `upheaval.h`).

- **Tectonics and volcanism are a Part 1 layer the player edits, and their effects carry into Part 2.** The design of the mechanic was delegated.
- **Plates as a map.** The planet has a plate map seeded from its terrain, with boundary kinds (ridges, rifts, subduction arcs, collision belts, transforms) and hotspots. The player edits plates and boundaries. Drift plates moves land in five-million-year steps on demand. Running the clock changes relief along the boundaries without moving the plates.
- **Tectonics may rework terrain.** Plate edits and boundaries can reshape what the player sculpted while Part 1's time runs.
- **All four Part 2 effects:** lasting ground (volcanic soils, the hardship reading from real boundaries), local volcanic winters from actual volcanoes, eruptions and earthquakes that hit peoples (built now, ahead of a disasters sprint), and a paid, local Part 2 power over the ground.
- These follow earlier rules: disasters are rare, conservative, warned of and spaced; Part 2 shows the consequences of Part 1 through play and never names the player's edits.

## Playtest, Dec 13, 2026

Connie played the build at `3f7d23d` for about two hours. The findings, their causes in the code and a brainstorm of answers are in the [playtest review](reviews/playtest-2026-12-13.md). In short:

- Worldbuilding before the age of life needs far more power, drawing on other worldbuilding sandboxes. Built Dec 23, 2026 (`game/scripts/world_hand.gd`).
- The player must be able to explore the whole world alongside the people, not only near the homeland.
- Villages should grow into towns and cities that span many places under one name.
- The player needs more meaningful ways to direct a society; mana builds up with nothing to spend it on. Built Dec 15, 2026 (`sim/core/include/societas/sim/powers.h`).
- Part 2 needs its own data views, not the worldbuilding layers carried over from Part 1.
- Notifications should narrow to the more meaningful events as a society becomes global.
- Zooming from the globe to close up should be one continuous scroll. Built Dec 13, 2026 (`game/scripts/camera_rig.gd`).
- Controls should follow standard game layouts.
- Fields look wrong, both the 3D models and the painting on the land.
- The game should not feel like it is built on hexagons. Only a switch in developer mode shows raw cells. A settlement has a stable site chosen from local relief, water and flood history. New places are spaced by what the land gives, not by a fixed ring (built Dec 22, 2026).
- Model metres follow the planet radius. Zoom reveals individual buildings, trees, people, animals and traffic. A small map marker helps the player find the site from far away.
- Fields share a single terrain pattern at every playable distance where plots resolve. A village can have fields between clusters. Towns reserve their streets and quarters, and building footprints keep out the crops. The simulation supplies farming, irrigation and plough use. Named crop species remain a future simulation decision. Fields of the marsh grain, root crop and hot-country grain show their crop (`sim/core/include/societas/sim/living.h`).
- Challenges run out fast; the library that earns mana and Acumen needs to grow a great deal, and so do the rewards Acumen buys.
- A society's technology is not visible. Built Dec 15, 2026 (`sim/core/include/societas/sim/culture.h`).

## Open questions

- [ ] Which new systems need a player-facing instrument, and how should existing warnings become clearer as the player investigates?
- [ ] How do rewards and consequences get triggered, and how are they balanced?
- [ ] How subtle should the earliest warning signs be before any tools are unlocked? Sprint 6 shows signs on the land first (ground and fields changing colour, rivers low or high, settlements changing colour), then a warning on the interface; whether that is subtle enough, or too subtle, needs players.
- [ ] Does "acts instead of sliders" cover every slider, including the orbit nudge? The moon-forming impact can replace the spin and tilt sliders; the orbit nudge was asked about on Dec 3 and not settled.
- [ ] How should mana rewards sustain play beyond the first harvest without encouraging event farming? Powers That Grow answers with a yearly income tied to how well the world is doing and milestones that scale; whether it feels right needs a playtest.
- [ ] Living Resources makes the default worlds smaller (13 to 36% fewer people by year 1500). Its spread power changes which crops people grow, but changes how many people there are by 2% at most, because garden plants and the homeland grain already feed most land nearly as well. Should garden plants yield less, the spread reach further, or carry what a world lacks entirely? The report lists the levers.
- [ ] Herd sickness's toll and frequency: the owner will judge them in a playtest of the next stable version. On seeds without herds (1, 24, 17, 5) it never rises; on seed 9 it killed 596,141 of about 10.6 million, and 2,962,254 of about 10.5 million since exposure comes from contact (fourth part). Its 7% cost is accepted for now, to be won back later; the fourth part adds about 5% more. Levers: the years of contact that make a place exposed (50), the neighbour reach (200 km), the stranger's share (a quarter).
- [ ] Wool is scarce on seed 22 (needs met 0.02 where wanted by year 1500): only villages that live by the hill flock shear it. Should farming villages that keep a flock beside their cattle shear too, or wool meet part of the fibre need? A version that sheared every flock held took the hands cold villages need for fibre.
- [ ] Does the age of life need more chapters (complex life, a mass extinction) once the simulation can show their causes?
- [ ] How does the species discover new land, and what does discovery unlock beyond close-up detail? The known land grows round every lived-in place and across the sea with voyages, and quadtree tiles stream close-up terrain across all known land.
- [ ] How often should the chronicles mislead, and should a misleading voice ever be explained before its trouble is over? Sprint 7: about one in ten voices, explained once the trouble ends.
- [ ] What historical events and accumulated conditions should leave persistent visual traces on the planet, and how should those traces affect later generations? Sprint 8 builds one: a remembered flood moves villages above the flood line and leaves the old village site (see "The first remembered place").
- [ ] What is the smallest useful set of historical asset states and biome/cultural variants that can create visible change without exceeding the performance budget?
- [ ] Should Observer, Strategist and Historical become explicit modes, and which tools and views belong to each?
- [ ] How should player-defined aspirations be represented without turning the sandbox into a fixed quest checklist?
