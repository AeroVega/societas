# The technology web

**Status: approved in direction by Connie on December 25, 2026. [Phase 1](#phase-1-as-built), [four new entries](#four-new-entries), [Phase 2](#phase-2-as-built), [Phase 3](#phase-3-as-built) and [Phase 4](#phase-4-as-built) are built, played by their authors, and wait for Connie's judgement. [Phase 5](#phase-5-as-built) and [Phase 6](#phase-6-as-built) are merged. [Phase 7](#phase-7-as-built) is merged. [Phase 8](#phase-8-as-built) is built and in review.** The proposal was written on December 24, 2026, against commit `90c1b2e`. Its account of "today's game" describes the game before phase 1.

This proposal replaces fourteen hand-written practices with a web that can hold hundreds, in which what a society becomes follows from its land, its past and whom it meets. It comes with:

- a [scenario catalogue](technology-web/scenarios.md) of 49 pathways;
- a [first draft of the web as data](technology-web/web.toml): 81 entries, 119 routes;
- a [design tool](../tools/technology-web.py) that checks the draft for dead ends and runs its rules on small paper worlds.

**Contents:** [Connie's decisions](#connies-decisions) · [Phase 1 as built](#phase-1-as-built) · [Four new entries](#four-new-entries) · [Phase 2 as built](#phase-2-as-built) · [Phase 3 as built](#phase-3-as-built) · [Phase 4 as built](#phase-4-as-built) · [Phase 5 as built](#phase-5-as-built) · [Phase 6 as built](#phase-6-as-built) · [Phase 7 as built](#phase-7-as-built) · [Phase 8 as built](#phase-8-as-built) · [In short](#in-short) · [What the player gets](#what-the-player-gets) · [What today's game does](#what-todays-game-does) · [How the web works](#how-the-web-works) · [Three peoples](#three-peoples-one-beginning) · [Resources](#resources) · [Speed, saves and determinism](#speed-saves-and-determinism) · [Sandbox and Chronicles](#sandbox-and-chronicles) · [The hard decisions](#the-hard-decisions) · [Roadmap](#roadmap) · [Limits](#limits-of-this-work)

## Connie's decisions

Given on December 25, 2026, after reading the proposal.

| Question | Decision |
|---|---|
| Places becoming alike | A fair criticism of the current game, and it needs fixing. |
| Rare materials | Truly scarce. They should drive long trade routes between continents, as silk did for the Silk Road. See [scarcity that makes roads](#scarcity-that-makes-roads). |
| What the player sees | Sandbox shows the whole web. Chronicles uses a fog of war: the scope of the game is revealed slowly, as the civilizations grow and become more complex. See [the fog in Chronicles](#the-fog-in-chronicles). |
| First step | Phase 1, the fourteen existing practices on the new rules. |
| What the web is for | A system of rules for how, when and why societies grow apart, and how they come together again. |

**Still open:** the pace of discovery (decision 1), which phase 1 now lets Connie judge in play, and where the difference between watched and unwatched land belongs in the order of work.

**Recommendation on watched and unwatched land:** it is not urgent as a bug, since a player would hardly notice it. It does have to be mended before long-distance trade. Land out of view barely learns, trades or meets anyone, so a road across a continent could only form where the camera happens to be. That is why it stays phase 3, before ore and long trade in phase 4.

## Phase 1 as built

The game's fourteen practices now run on the rules below. The web is data in [technology.toml](../sim/core/data/technology.toml). [webgen.py](../tools/webgen.py) checks it at every build, and a mistake in it fails the build. The wider [web.toml](technology-web/web.toml) stays a draft.

- **Routes.** A practice can have more than one way in. Iron comes from copper smiths or from potters. Roads come from cart traffic, or from a chief's seat that is days away, with no wheel.
- **Hidden amounts.** Each region takes its own fixed amount of work to come to each practice.
- **Slower word.** What can be seen passes between two trading villages in about 12 years, a taught craft in 30 and a kept one in 90. It was about four years for everything.
- **Limited hands.** A village keeps up only the crafts that suit it best, and holds on to what it already does. Towns and trade make room for more.
- **A reason against.** Each village records why it does not use something it knows. The people's page shows the commonest reason, for example *Their hands are full: other work suits them better.*
- **The first piece of fog.** In Chronicles, the ledger's Knowledge page lists a practice only after some place in the world has used it. Sandbox lists all of them.

**Did places become less alike?** Four seeds, hands off, at year 900. "Differ" compares every pair of regions: 0% means the same set of practices, 100% means nothing in common.

| Seed | Known: differ before | Known: differ now | Used: differ before | Used: differ now | People before | People now |
|---|---|---|---|---|---|---|
| 1 | 19% | 18% | 48% | 46% | 4.5 million | 4.5 million |
| 7 | 19% | 44% | 46% | 54% | 4.1 million | 3.2 million |
| 9 | 16% | 30% | 40% | 50% | 7.6 million | 5.6 million |
| 22 | 11% | 36% | 34% | 41% | 4.9 million | 3.9 million |

What regions *know* now differs about twice as much, on average 32% against 16%. What they *use* differs only a little more, 48% against 42%, and seed 1 did not improve. On seeds 7 and 22, run on to year 1300, the gap stayed open. Fourteen practices that mostly suit the same farmland leave little room for difference. The larger change has to come from new entries, above all ways of living without fields, and from scarce materials.

**Slower knowledge means fewer people:** 21 to 26% fewer at year 900 on three of the four seeds. Fewer villages have canals, which feed more people.

**Cost:** a simulated year takes about 2% longer, 44.5 ms against 43.7 (the middle of eight alternating runs from one save with about 500 villages). Saves are about 2% larger.

**Where it departs from the proposal:** a grade 0 was added for what anyone can do at once when it is needed (palisades). The grades take 2, 80, 150, 300, 500 and 900 years at full push, not 120 to 1,600, because the first tuning left regions with too few practices to differ in. Older worlds still load (decision 9). All three allowed tuning rounds are used, the third after playing (below).

### What playing it showed

Sandbox on seeds 1 and 7 (to years 440 and 814) and Chronicles on seed 9, in the real game.

| Found | Changed |
|---|---|
| A place's page said nothing about what its people know | It has a section, *What they know*: what is in use, what is known and not used with the reason, and what they are trying to solve. Chronicles shows only the trouble there, never the name of what may come of it |
| Villages gave up canals while their rivers still failed them, because other work suited them "better" | Trouble at hand now counts when a village chooses what to keep up (the third tuning round) |
| *Their hands are full* did not say with what | It names the work: *Their hands are full with granaries, pottery and weaving.* |
| The record never told of a second invention | It does: *Esasod comes to drying racks on its own*, with who had them already and that nobody taught them |
| Nothing new came between about years 125 and 440 on seed 1 | The new entries fill part of the gap |

**Not from this work, and not changed:** big news drops the clock to one year a second again and again, a village's granary "falls quiet" and returns several times, and finds of gold and copper repeat. In Chronicles, steady gifts of game, fish and soil went with all the people still living in three villages at year 220. Hands off, the same world has about 20 places by then.

**The pace in Chronicles** is still Connie's to judge. Jumping ahead whenever a deed had earned it, the first pottery came between the third and fourth jump, by about year 126.

## Four new entries

Fish weirs, tended wild land, outrigger canoes and star paths. The first two are ways of living without fields; the last two are ways to the lands beyond the sea.

| Entry | What drives people to it | What it does | What bends |
|---|---|---|---|
| **Fish weirs** | A living from fish; hungry years for those who gather | A third more food from the water (35%) | One share for river, lake and tide |
| **Tended wild land** | A living from wild food; hungry years for those who gather | A quarter more food from wild land | Burning, groves and resting the hunting grounds are one entry. The Martu studies below find the gain for small burrowed animals, not for large game |
| **Outrigger canoes** | Land not far across the water; an open coast | Less lost at sea when both ends of a route have them, and voyagers dare cross half as far again | Double canoes are not told apart |
| **Star paths** | The same, or goods that cross the sea each year | Voyagers dare cross as far as if their people had sailed for 500 years more | Swells, birds and clouds are part of it. Needs a people who already sail out of sight of land, and by one of its two routes a hull for open water |

**Bands and camps come to weirs and tended land too.** Before this, only villages could know anything. In the data an entry says `roams = true`. Farmers forget why they built weirs and let them go: *Little of their food comes from the water any more.*

**They show on the land:** a weir at the landing, a float on every other boat in the harbour, and a yard of raised stores for tended land. The last is a weak sign, since no burnt slopes or groves are drawn yet.

**What they changed.** Four seeds, hands off, at year 700, with phase 1's rules before and after the entries (and the third tuning round):

| Seed | Used: differ before | Used: differ now | People before | People now | First weirs | First tended land | First outriggers | First star paths |
|---|---|---|---|---|---|---|---|---|
| 1 | 36% | 38% | 1.33 million | 1.40 million | 424 | 457 | 448 | 477 |
| 7 | 47% | 53% | 1.23 million | 1.60 million | 256 | 353 | 389 | 542 |
| 9 | 48% | 53% | 1.79 million | 2.43 million | 207 | 264 | 574 | 466 |
| 22 | 24% | 36% | 1.26 million | 1.84 million | 229 | 260 | 558 | 557 |

- **Regions differ more in what they use**, 45% on average against 39%.
- **On seed 7, voyages now find land.** Without a player, voyagers found new shores ten times by year 800, first in 543. With the build before these entries they found none. On the other three seeds they still find none by then.
- **In the played world of seed 7**, a band that lived by weirs and tended land became the first people apart, the Jaskekali, in year 489. By year 814 there were six peoples. The Glortath, across the sea, sail outriggers in 79 of 106 villages and use no weirs.
- **Weirs stay rare among villages:** 5 to 8% use them, though on two seeds nearly all know them. Farming feeds people about a hundred times more than gathering does here, so few villages live from water. That balance belongs to phase 5.

**Cost now:** 44.9 ms a simulated year against 43.9 on main (the middle of eight alternating runs from one save made by the older build). Saves are about 4% larger, partly because that world ended with 527 places and not 517.

The figures in this section and the one above were measured before this work was merged with Sprint 6 (#115), which changes how rivers are drawn on new worlds, so a new world will not repeat them exactly.

**Limits.** No Great Person teaches the four yet. Smoke-houses, gardens and feasts, which would let a weir town last without fields, are not built.

## Phase 2 as built

Permanent typed annals and per-place causal views ("why here", "why not here", "how it got here", "what followed") now run beside the rolling 240-entry record.

- **Permanent annals (`Society::annals`).** Compact typed records (`culture::Annal`, saved by practice string id at save version 59; version 58 and older saves still load). Records firsts in a region or people (`WorkedOut`, `Learned` by trade, war front or Great Person, and `Carried` by migrants), `Lapsed` practices, and century-long refusals (`Refused`, after 100 years known without use). Each `WorkedOut` annal stores its route, top driving signal(s), and earlier prerequisite annals it rested on (`rests`); spread annals link back via `from_annal` and `from_cell`.
- **Place and people pages.** Each practice in *What they know* on a place's page (`place_page.gd`) shows its origin or refusal reason (with years unused) and opens a dedicated practice story page (`way_page.gd`). Practices on a people's page (`people_page.gd`) open the same view. Missing prerequisites (`Against::Rests`) now name the specific missing means or practice.
- **Practice story and map trail (`way_page.gd`).** Shows *Why not here* (when refused or lapsed), *Why here* (route, driving signals, clickable prerequisites it rested on), *How it got here* (chronological hop chain from birthplace to here, ringed with dates and connected by a lit trail on the map via `lit_path()` and `marks()`), and *What followed* (regions and peoples reached, later discoveries that rested on it, and lapses or refusals).
- **Chronicles fog.** `get_place_ways`, `get_way_story`, and the Knowledge layer legend (`hud.gd`) keep practices unseen by the world hidden in Chronicles mode.

## Phase 3 as built

Off-screen (merged) regions now learn, spread practices and living kinds, part into separate peoples, meet, and settle bands, and farming/herding decisions are local rather than controlled by a global switch. Save version stays 59.

- **Off-screen parting and contact (`peoples.cpp`).** Removed the merged-group shortcuts in `yearly_peoples()` so travel clustering, century parting, and contacts run identically on and off screen.
- **Off-screen economy, weather and settling (`economy.cpp`, `society.cpp`).** `yearly_trade()` computes local off-season crafts (`kHomeHands` budget) and regional/adjacent `makes_well` specialties, ore outcrops, and grain sharing for merged villages, restoring boats, smelting, craft room, and `coordination`/`polity` off screen. `step_season()` samples one `SeasonWeather` per occupied merged region each season for `aggregate_season()` (floods, droughts, winter need, granary soaking), and `aggregate_season()` runs `survival_prepare`/`survival_finish`/`survival_harvest` on mobile and non-farming groups so bands caught out of view still settle.
- **Regional knowledge and crop/herd spread (`culture.cpp`, `living.cpp`).** `yearly_culture()` summarizes practice use, livestock, sea access, and borders per region so practices spread within merged regions, across adjacent land or sailing-coast regions, and across the watched/unwatched boundary, recording permanent annals along the way. `yearly_living()` enables wild taming, garden plants, and regional crop/herd spread off screen.
- **Local farming (`living.h`, `living.cpp`, `survival.cpp`, `society.cpp`).** Replaced the global `Society::cultivation` gate in `living::settle_value()` with per-group `knows_farming()` and `knows_herding()`. Thriving foraging villages using fish weirs or tended wild land do not spontaneously domesticate wild plants while well-fed, and require a higher field margin (`1.5x` wild yield) to abandon wild food even when carrying seed.

**Watched vs unwatched (seed 7, level 7, camera moved to antipode at year 400, measured at year 800):**

| View | Peoples | Contacts | Roads known | Avg practices known | Villages | Population | Annals |
|---|---|---|---|---|---|---|---|
| Watched (full detail) | 6 | 8 | 45% | 8.5 | 269 | 2.6 million | 949 |
| Unwatched (all merged) | 4 | 4 | 14% | 10.2 | 528 | 7.5 million | 1,736 |

Before phase 3, unwatched seed 7 had 0% roads, 1 people and 0 contacts. In live play on a level-8 seed-7 world (camera moved to the opposite hemisphere at year 351 and left there until year 653), off-screen regions grew from 59 to 811 villages, parted from 1 to 3 peoples, rose from 1.27 to 9.25 average practices known (27% roads), and recorded multi-hop annals and century refusals cleanly.

**Limits.** All three allowed tuning rounds for phase 3 are used. Off-screen regions still expand faster in village count and population (528 vs 269 villages on seed 7) because `aggregate_harvest()` pools food regionally without explicit trade links and `settle_in_aggregate()` skips band-stage mortality.

## Phase 4 as built

Geological ore provinces replace the 155 km cube hash on new worlds, rare materials (`tin`, `obsidian`, `lodestone` and `gold`) are truly scarce, deposits age and run dry, and long trade roads carry scarce goods through middleman towns. Save version is 60; v51 to v59 saves still load with `ore_rule = 0` (the legacy cube hash).

- **Geological provinces and bog iron (`geology.cpp`, `society.h`).** New worlds (`WorldConfig::ore_rule = 1`) place deposits from smooth C2 3D value noise weighted by elevation, slope, basins, drainage, volcanism and seismic belts, plus shallow bog iron in wet lowlands. On seed 7, neighbouring cells differ in 1.04% (4/384) of pairs inside a 155 km cube and 1.86% (7/376) across a cube face, removing the 46–49% block seam.
- **Truly scarce materials (`economy.h`, `geology.cpp`, `culture.cpp`, `resources.cpp`).** Added `tin` (`kTin = 16`), `obsidian` (`kObsidian = 17`) and `lodestone` (`kLodestone = 18`) alongside `gold` as rare planetwide clusters (1–3 clusters per planet at least 2,100 km apart; occasionally 0 for tin, obsidian or lodestone). On seed 7: 2 tin, 3 gold, 1 obsidian and 2 lodestone clusters. `tin` alloys with `copper` for bronze (`MixedOre`, `AlloySupply`), `obsidian` boosts timber and pre-iron labour (+8%), and `lodestone` extends open-sea voyage reach (+20%).
- **Deposits that age and run out (`geology.cpp`, `economy.cpp`).** Extraction tracks per-deposit draw in `Society::ore_drawn`. Surface ore (0–40%) works at full rate; deeper veins (40–100%) slow down and require shaft/mining capability (masonry, canals, iron or stone), logging `"The <good> shafts deepen"` at 45% and `"The <good> vein ... runs dry"` at 98%, before stopping at exhaustion.
- **Long trade roads and middleman towns (`economy.cpp`, `society.cpp`, `living.cpp`).** Rare goods carry 15× farther overland than grain (`carry_of`) and earn standing demand (`gold`, `silver`, `obsidian`, `lodestone`) that scales with chiefs' seats, hierarchy and surplus. Intermediate hops on active multi-hop rare/silver routes earn brokerage (`GroupEconomy::transit`) that lets trade towns stay, grow and buy food even in poor land, and spreads herd sickness hop-by-hop along the road. In the transcontinental test, a rare good crossed 9 hops through 7 middleman towns; a barren-pass middleman town (`local_cap = 2.85`) grew from 60 to 120.6 people (`peak_transit = 501.8`), then shrank to 20 people (`transit = 0.0`) within a century after the source failed.
- **Honest start picker and UI (`start.cpp`, `trade_view.gd`, `palette.gd`, `globe_common.gdshaderinc`).** The start picker's *Stone and ore* line reports nearby ores, missing copper and ores within wider trading reach (650 km). In live Sandbox play on seed 7 (run to year 453), the start picker reported *Near the homeland: iron. Copper lies within trading range. Within wider reach: copper and lead.*, all 11 minerals and 19 goods appeared cleanly in the resource tools, land inspection and globe trade view (202 groups, 277 open routes).

**Limits.** One of three allowed tuning rounds is used. Dedicated ground models for deep shafts and obsidian quarries, and Chronicles fog descriptions for undiscovered ores (*a green stone*, *a stone that always turns to face the same way*), are not built yet.

## Phase 5 as built

Four practices and one new ability give living without fields more to stand on, and let peoples parted by the sea find each other. Save version is 66; earlier saves still load. The evidence, the limits and a playtest guide are in the [Phase 5 report](sprints/phase-5-food-sea-reunion.md).

| Practice | Who works it out | What it does |
|---|---|---|
| Smoke-houses | A place whose meat or fish spoils, or who went hungry living from the wild; it needs timber | Meat, fish and game spoil half as fast. A place that does not farm stores half as much again. |
| Kitchen gardens | A settled village that does not farm, with a crop near | A little crop beside its living, at most a quarter of its people's food. It stays a foraging or herding village. |
| Milking and felt | Herders who went hungry, or herd through long cold winters | A fifth more food from the herd, and warmer felt homes. Herding holds better against farming. |
| Sewn-plank ships | Boat builders with a loom or a good hull who carry goods or see land across the water; taught, not copied by sight | Voyages reach 30% farther than without, carry more people and goods, and lose fewer. |

- **Choice stays local.** A farming village that hears of smoke-houses or gardens knows them and does not use them. Without timber, seed, herds or a shore, the page says what is missing.
- **Voyages of contact (`peoples.cpp`).** A sailing port sometimes sends a ship to another people's shore within its reach: one chance in ten a year for each sailing people, at most three voyages a year on a planet. It prefers peoples lost or never met and skips those at war. The contact stays current while ships keep going, for 40 years after the last. Over it, ways are heard at half the pace of a traded road. Raids and war seasons never cross it.
- **Reunion.** Near kin (one came from the other, or both from the same parent) meet again when they have been out of touch for at least 200 years: since they last reached each other, or since they parted if they never have. A people has at most one reunion: after it has met kin again, later returns simply reopen the way. The Record gives the years apart, the distance and how well they understand each other. Every people descends from the first, so wider kinship does not count, and strangers who lose touch and return are not reunited.
- **Watched and unwatched.** Voyages run in the native yearly step from the peoples' own ports, not from the view.
- **Crafts employ people.** In a farming village, canals, granaries, pottery, the wheel, roads, terraces, iron and looms now let a farmer's work feed more, as the plough and the metals already did. The hands this frees go to the village's crafts, up to 8% of its people for each hand those crafts take and at most 60%. Those left on the fields can still grow 1.3 rations a head where the land allows, which is a plain farm's harvest and what full births need. Makers add timber, fibre, salt and wool for their own village. The share is worked out from what the village uses and is not saved. A village's page says how many live by crafts and trade.

**Not built** from the catalogue: sea gardens, pack saddles, swell lore, and framed or nailed ships. Camps do not show smoke-house or garden models.

## Phase 6 as built

Eleven practices let societies keep count, lend, teach and write down what is owed, and councils can bind themselves in a league. Save version is 68; earlier saves still load. The rules, numbers, limits and a playtest guide are in the [Phase 6 report](sprints/phase-6-counting-credit-rule.md).

- **Built:** tallies, a season calendar, knotted cords, written accounts, common weights, shell money, coin, lending against the harvest, keepers of memory, schools and written law; loans between villages with repayment and default; keepers taken from the fields; crafts that can be forgotten and found again; a league of councils and legitimacy.
- **Not built from the catalogue draft:** tokens as their own entry, place-value numbers, marked measures of land, banks, houses of credit, guilds, copying, and courts. These remain candidates in [web.toml](technology-web/web.toml).
- **Weak:** leagues are rare, coin has not appeared in a generated world, and records are not drawn.

## Phase 7 as built

Ten practices: wells, guarded springs, drains, tending the sick, shut gates, lifting wheels, water mills,
windmills, kilns and furnaces, and pumps. Water has two readings, enough and clean. Two human sicknesses
travel along trade links. Mills and furnaces need a site, upkeep and fuel. Save version 69.

In six fixed-seed histories the works and sicknesses arise on their own and differ between worlds. Water
shortage is mostly a dry country's trouble, where wells are dug. Mills, wells, drains, kilns and the signs of sickness show in the streets. The [sprint report](sprints/phase-7-towns-health-power.md#as-built)
has the figures, the limits and the Phase 8 handoff.

## Phase 8 as built

Eight practices: specialised workshops, water-driven forges, blast furnaces, machine tools, standard parts,
steam engines, railways and steamships. Workshops turn real stocks of iron and fuel, or fibre, into wares.
Engines, lines and fleets cost iron and timber to build and keep, and stop without them. Save version 70.

In generated worlds cloth workshops arise and spread; ironworking is rare, and no engine, line or fleet
appears without the player's hand. The [sprint report](sprints/phase-8-industry-networks.md) has the figures,
the limits and the Phase 9 handoff.

## In short

- **Rules ask for an ability, not an invention.** An open-sea voyage needs *a hull* and *a heading*. Star paths, a floating needle or reading the swell can each supply the heading. No route is compulsory, and new ones need no new rules.
- **Knowing, using and depending on something are different states.** A people can know farming for a thousand years and have good reasons not to farm.
- **A place has only so many hands.** This turned out to be the rule that keeps societies different. Without it, paper worlds became uniform.
- **Every first keeps its cause.** The world records why something appeared there, where it came from and what followed.
- **The game before phase 1 could not show this.** Practices reach nearly everyone within a few centuries, one people often fills the world for a millennium, land away from the camera almost stops learning, and causes are not kept.
- **Start small.** The first step moves the existing fourteen practices onto the new rules. It adds no content and is the point at which to judge whether the idea works.

![Six starting conditions lead by different routes to shared abilities, and from them to voyages, carts, credit and reunion](technology-web/pathways.svg)

## What the player gets

The goal is a world worth watching for hours, because its histories differ and make sense. The player should be able to pick any place and answer four questions:

1. **Why here?** "The Lilada worked out writing at Tavi because the store was full, the town was large and tokens were already in use."
2. **Why not there?** "The Kamivi know of fields. The work asks more than it gives on their shore."
3. **How did it get here?** A line on the map, from place to place, with dates.
4. **What came of it?** The carts, the market, the new seat, the empty copper town.

These follow the existing [design pillars](design-notes.md): geography shapes consequences, the player changes conditions and not people, and what matters is visible in the world. Four rules follow for the web:

- **No ladder and no score.** Entries have a *grade* for how much working out they need. It is never shown and never means "better".
- **Nothing is inevitable, and nothing is a failure.** A society with no farms, no metal or no ruler must be able to live well for as long as its conditions last.
- **Strengths fade.** Ore runs out, routes move, secrets leak and money loses its scarcity.
- **Difference is not a motive.** Two peoples fight over land, food, debt, a killing or a broken promise. A difference in language, faith or tools can slow understanding. It can never raise hostility by itself.

## What today's game does

### What already supports this

| System | What it gives the web |
|---|---|
| Practices ([culture.h](../sim/core/include/societas/sim/culture.h)) | Need, hearing, fit and fading per village. Working out and borrowing are already separate, and iron already does not need bronze. |
| Peoples ([peoples.h](../sim/core/include/societas/sim/peoples.h)) | Parting by travel time and way of life, contact, and voyages. |
| Speech | Lineage-based drift, go-betweens and loanwords. `speech_apart` already finds the last shared ancestor, which a reunion needs. |
| Living kinds ([living.h](../sim/core/include/societas/sim/living.h)) | Wild ranges, taming, strains, herd sickness and greater harm to those never exposed. |
| Trade ([economy.h](../sim/core/include/societas/sim/economy.h)) | Sixteen goods moving along real links, by land, river and sea. |
| Rule | Coordination and hierarchy as separate numbers, so a strong council without a chief is already possible. |
| Memory | The record, myths, ruins, and `first_uses` with place, people and year. |
| Player tools | Resource editing, Great People and their callings, and Chronicles' aims. |

### What stands in the way

Four seeds were run without intervention for this review (1, 7, 9 and 22). "Known" means the share of villages that know a practice.

| Finding | Evidence | Why it matters |
|---|---|---|
| **Know-how becomes uniform fast.** | On seeds 1, 9 and 22 every village knows pottery by year 300, and at least 97% know roads by year 500. A new practice takes about five years to work out and about four to cross a trade link. | There is no time for places to be different. |
| **Nearly everything is worked out once.** | In almost every case one people, rarely two, worked out each practice. These worlds also held few peoples. | Independent invention hardly occurs. |
| **One people for a very long time.** | Seed 22 is one people until after year 1300, and two at 1500. Seeds 1 and 9 are one at 900. Seed 7 has six by then. | Contrast and reunion need separate peoples. |
| **Farming is learned by the whole world at once.** | `Society::cultivation` is a single global flag, and any place farms once fields would feed it 1.2 times better. | Choosing not to farm good land is not possible. |
| **Land away from the camera nearly stops.** | Seed 7, year 900, camera moved to the far side at year 500: roads known by 0% of villages against 98%, one people against six, no contacts against 11. | History would depend on where the player looks. |
| **Causes are lost.** | The record keeps 240 entries. By year 900 it has written over 15,000, and on seeds 1 and 9 its oldest culture entry was about 10 years old. `first_uses` has no cause and no source. | The game cannot answer "why here?". |
| **Contact only follows free land.** | Voyages look for empty shores to settle. None seeks people. | Reunion happens only by accident. |
| **Prerequisites are one fixed list.** | `requires_known` is a single "all of these" mask, and each practice's fit, gate, need and wording are separate cases in code. | Alternatives are impossible, and each new practice touches many functions. |
| **Knowledge is never lost.** | Use fades and knowing does not. | No island can let go of its boats. |

The camera test is deliberately extreme: everything left the view at once. In normal play part of the world stays in full detail. The direction of the effect still matters.

### Kept, changed, added

- **Keep:** links, travel costs, speech, living kinds, coordination and hierarchy, the record, ruins and the edit tools.
- **Change:** practices become data. Knowledge becomes something a place can lose. Farming becomes a local choice. Ore generation changes shape. Distant regions keep learning and meeting.
- **Add:** causes and origins for every first, voyages of contact, reunions, several new materials, prices or money, and institutions such as schools, houses of credit and keepers.

## How the web works

### Four words

- **Signal:** a number the simulation already measures or could: hunger, flood, crowding, spare hands, ore, trade, strangers. The draft uses 27.
- **Means:** an ability at a level from 0 to 1, such as *edge*, *heat*, *hull*, *heading* or *record*. The draft uses 19.
- **Entry:** one thing a place can know. It is only data.
- **Lever:** a number in the simulation that an entry moves, such as spoilage, travel days or yield.

```mermaid
flowchart LR
  L[Land, past and neighbours] --> S[Signals]
  S -->|push| R[Routes to an entry]
  M[Means] -->|make possible| R
  R --> K[Known]
  N[Neighbours who use it] -->|seen or taught| K
  K -->|worth it here?| U[Used]
  U --> M
  U --> V[Levers]
  V --> L
```

A new entry is a row of data. Only a new signal or a new lever needs code. That is what makes hundreds of entries affordable.

### An entry

```toml
[[entry]]
id = "star_paths"
name = "star paths"
grade = 3
carry = "taught"
needs = ["hull>=0.25", "calendar>=0.4|swell_lore"]
routes = [
  { by = "which star stands over home", push = { crossing = 0.9, coast = 0.4 } },
  { by = "the desert crossed by night", push = { dry = 0.5, trade = 0.5 } },
]
gives = { heading = 0.6 }
uses = { crossing = 1.0, coast = 0.7 }
```

| Part | Meaning |
|---|---|
| `needs` | Hard requirements. Everything listed must hold, and `\|` separates alternatives. A need can be an entry, a means at a level, a material or a living kind. |
| `routes` | Separate ways in. One is enough. Each has its own extra needs, its own pushes and the words the Chronicle uses. |
| `grade` | How much working out it takes, from 1 to 5. |
| `carry` | How it spreads: by sight, by teaching, by seed, or kept secret by those who gain from it. |
| `gives` | The means it provides. |
| `uses`, `takes` | Where it is worth doing, and what it uses up. |
| `does` | The levers it moves. |

### Discovery: conditions first, chance second

Each region has a fixed, hidden amount of working-out that each entry will take there. It is drawn once from the world's seed. Every year, the open routes add progress according to how strongly conditions push. When progress reaches the hidden amount, the place knows the thing.

- **Chance sets the date, conditions set the direction.** With no push, nothing comes, however long the player waits.
- **It can be explained.** The strongest pushes along the way are kept as the cause.
- **Time steps don't matter.** The same history follows whether a year is computed in one step or many. The total is the same for a 30-year jump, and no dice are rolled each tick.
- **More regions help, with diminishing returns.** The chosen distribution (gamma, shape 3) makes the first discovery among N equally placed regions arrive sooner by roughly the cube root of N. Eight times as many regions reach it in about half the time.
- **Contact helps in two ways.** A place can learn a thing directly, or only see that it is possible, which speeds its own work.

The hidden amount belongs to a region about 220 km across, not to a village. Founding or merging villages then cannot reroll it.

### From knowing to depending

| State | Meaning | Example: iron |
|---|---|---|
| Noticed | Progress is well under way | Grey sponge in a kiln |
| Known | Someone can do it | A smith makes a knife |
| Tried | A few use it | Ploughshares in one valley |
| Used | Common enough to act on the rules | Iron axes clear the forest |
| Established | Others depend on it | Losing the smiths would mean hunger |
| Lapsed | Known and no longer used | Cheap imports closed the forge |
| Lost | No one here can do it | Only a word remains |

**Adoption is a sum of reasons.** Benefit, plus prestige, minus labour, materials, upkeep, the cost of changing, and any conflict with a belief or institution. The simulation keeps the strongest reason against, so the game can say why a place declines.

**Hands are limited.** A place can keep only so many crafts going. Towns and trade raise the number. When a better-fitting craft arrives, the worst-fitting one lapses and its goods must be bought. This gives specialization, dependence on trade and real loss.

**Loss is narrow.** Common skills are never lost. A thing is lost only if it is hard, taught, long unused, held by few people, not written or sung, and not used by any neighbour. Whether isolation really causes such losses is [disputed](technology-web/scenarios.md#facts-and-sources), so the effect should stay rare.

### How things travel

| Carry | Passes by | Slowed by | Example |
|---|---|---|---|
| Sight | Seeing it work | Distance | Wheels, weights |
| Taught | Living with someone who does it | Distance, speech, few teachers | Smelting iron, knots |
| Seed | Moving a living thing | Climate | Grain, herds |
| Kept | Escape, marriage, bribery, war | The holders' interest | Glass, sky tables |

Migrants carry everything they practise, which makes them the strongest route. Institutions act here as well: a school speeds teaching, a guild blocks it, and a ban turns crafts into exports.

### Knowledge and authority

An entry never creates a government. It changes who depends on whom.

- **Kept** knowledge that others need raises the standing of its holders and pushes `hierarchy`.
- **Shared** knowledge raises trust between villages and pushes `coordination`.
- Forecasts and promises are tested by events. Keepers whose flood date is right gain standing, and those who fail lose it.

Forms of rule are then described from three facts: how strongly places act together, how much one seat decides, and what its authority rests on: kin, knowledge, wealth, war or rite. A priest's seat, a merchant council and a war leader are three positions in that space. None is an upgrade.

### The Chronicle's memory

The rolling record of 240 entries stays for daily news. Beside it goes a small, permanent list, here called the **annals**. Each item is typed data, not text: the entry, place, year, route, strongest causes, where it came from and which earlier items it rests on. Words are made when it is read.

It holds firsts in a region or people, losses, reunions, refusals that lasted centuries and moves of influence. At an estimated 40 to 64 bytes each, 20,000 items take about 1 MB.

> *Year 1,545, Paidavai.* The first floating needle was made here.
> **Why here:** a town whose shrine sets houses to face the right way, smiths who had worked iron for 310 years, and the turning stone.
> **From:** the red hills across the sea, by way of the coast markets.
> **What followed:** eleven more regions had the needle within 1,750 years.

The entry above is composed from the paper model's log for world 4. It shows what the data must be able to say. The people's name is invented.

## Three peoples, one beginning

These come from one run of the design tool: `py -3.12 tools/technology-web.py trace 4`. **It is a paper model with 18 regions, not the game.** The dates and shares are its output. The names and the telling are added.

![Timelines of three regions that begin alike and diverge over 3,400 years](technology-web/three-peoples.svg)

| | Kamivi, the strait of fish | Lilada, the flood valley | Dikim, the high plateau |
|---|---|---|---|
| **Year 0** | No entry known | No entry known | No entry known |
| **First answer** | Weirs and smoke-houses (65) | Grain pressed into flood mud (125) | Gardens and herds (110 to 115) |
| **Turning point** | Outriggers and star paths (465, 620) | A calendar of the river (420) | Copper, runners and knotted records (415 to 720) |
| **What it became** | A league with no seat, living from the sea | A large farming state with records, credit and law | A mountain state under one strong seat |
| **Food from fields at the end** | 9% | 95% | 85% |
| **Knows and does not use** | Fields, writing, the wheel | Terraces, star paths, rope bridges | Iron, the needle, water mills |

**How they part.** The strait feeds its people without fields. They learn of gardens in 795, work a few from about 1600 to 2400, and let them go. The valley's flood makes prediction valuable, and stores make counting necessary. The Lilada write in 1050 and forge iron ten years later, long *before* they make bronze. On the plateau, distance is the problem, so runners come early and counts travel on cords.

**How they meet.** Boats first connect the two landmasses in 640, through the islands. From then on, each side holds something that is of little use alone:

- **The needle.** Lodestone lies only in the red hills of one landmass. Boats bring it over, and the first needle is made in 1545 on the *other* landmass, where smiths already work iron. In 2810 a Kamivi pilot, whose people have sailed by stars for two thousand years, makes one too.
- **Writing as an idea.** In 1275 the Kamivi make their own script after seeing marks they cannot read. They use it for some centuries and then let it go.
- **Iron on the plateau.** It arrives in 3275, over two thousand years after the Lilada first forged it. The Dikim know it and stay with bronze.

**What the game would add.** The paper model has no peoples, speech, faith, kinship or disease carried by ships. In the game, suppose the Kamivi and Lilada had parted from one people before the first village. Their meeting would then be a reunion. The Chronicle could name their last shared settlement, the words they still have in common and the years between. The Lilada would bring the sicknesses of a crowded farming valley to people who had never met them. The Kamivi would hold the only safe harbour, and would know what it was worth. Whether that ends in alliance, a tax on the strait or a war over the harbour depends on hunger, debts and what each side needs that year. It would not depend on their differing customs.

## Resources

### What is there now

- **Hidden blocks.** The kind of ore comes from a hash of 155 km cubes. Neighbouring copper and iron cells differ in 0.2 to 0.4% of cases inside a block, and in 46 to 49% across its edge.
- **Little contrast in rarity.** Median distance to the nearest bed is about 196 to 247 km for copper and 206 to 258 km for iron. Gold is nearly as common as iron. Sulfur is far rarer, at 1,650 to 1,850 km.
- **No tin.** Lead or sulfur stands in for it. Obsidian and lodestone are missing too.
- **Nothing runs out**, so nothing makes a centre of influence move.

### What to do

**Give ore a geological reason.** Take provinces from fields that already exist: plate edges, volcanic arcs, old mountain belts, basins and wetlands. Place separate deposits inside them, spaced irregularly, each with a kind, size, grade and depth. No grid appears, and a player who reads the land can guess where to look.

| Tier | Materials | Role |
|---|---|---|
| Nearly everywhere | Clay, stone, timber, bog iron | A sound living is always possible |
| Regional | Copper, iron, salt, coal, lead, silver | Uneven advantage and steady trade |
| Rare | Tin, gold, obsidian, lodestone, crystal | Long roads, secrets, sudden importance |

**Let deposits age.** Surface ore is easy and limited. Deeper ore needs shafts, then pumps. Output falls gradually, and a new find or a new method can bring a place back.

**Measure rarity by access.** What matters is how many people can get a material within a reasonable journey, at what cost, and from how many separate sources. The number of beds says little.

**Protect against dead ends in the web, not on the map.** Some starts should lack copper, and some should be hard. Every essential ability must instead have at least one route through common materials. The checker enforces this today:

- With no rare material, no grain and no animal to herd, 64 of 81 entries are still in reach.
- Losing any one rare material costs at most four entries.
- *Pulling* and *carrying* by animals do need an animal. That is accepted, because boats, porters and runners do the same work.

**Tell the player, don't even things out.** The start picker can say what a homeland has, lacks and could trade for.

### Scarcity that makes roads

Silk crossed Asia because it had five properties at once: one source, a closely held method, little weight, a long life on the road, and buyers who wanted it for standing and not for need. Few merchants travelled the whole way. Goods passed from market to market, through [people who lived by the trade](technology-web/scenarios.md#facts-and-sources). A rare ore can start such a road. So can a rare living thing or a guarded craft, and those can also be lost, copied or stolen.

**What makes something truly scarce here:**

- It has very few sources: one to three regions on a whole planet, and none on some planets.
- No neighbour can stand in for it. Another *route* to the same ability may exist, but the thing itself comes from one place.
- For a living source, the climate limits where it can be moved. For a craft, the holders decide whom they teach.

**What the simulation then needs, in this order:**

1. **Land that lives without the camera** (phase 3). The middle of a long road is nearly always out of view.
2. **Worth for its weight.** Today a good is carried because a village lacks it, over links of up to 16 days. A light, wanted thing should be worth carrying farther than grain.
3. **Resale.** A town buys what it does not need because the next town wants it. This is what turns links into a chain, and it gives the towns in between a reason to exist.
4. **Wanting for standing.** Seats, shrines and rich houses ask for rare things. Demand then grows with hierarchy and surplus, and falls with them.
5. **What travels along.** The same chain carries practices, words, beliefs and sickness. That is how a road brings societies together, and why its end is felt far away.

**What the player sees:** a thin line that lengthens town by town over centuries, a trading town growing in poor land because of where it lies, and an odd price at the far end. When the secret leaks or a sea way opens, the line moves and the towns on it shrink.

**How to test it:** in worlds where people live at both ends of a continent, or on two continents, a scarce good should cross by way of at least five towns in most of them, with no trader making the whole trip. When its source fails, at least one town on the way should lose people within a century. Scenario [49](technology-web/scenarios.md#49-the-thread-that-crossed-the-world) follows one such road.

## Speed, saves and determinism

A full village costs about 80 µs a year today. Hundreds of entries for thousands of villages cannot be checked every year, and they don't need to be.

- **Only the edge is open.** A place looks only at entries whose needs are met and which it does not know. That list is rebuilt when something it depends on changes.
- **In turns.** Each region is visited about every five years, a fifth of them each year. The hidden amounts make the result independent of how the visits fall, if progress is added for the full time elapsed and signals are averaged over it.
- **Small numbers.** Known and used entries are bit sets, so comparing two neighbours takes a few operations. Only active entries keep progress, at roughly 6 to 8 bytes each.
- **The view must not matter.** Knowledge, contact and parting run between regions, in the same way on and off the screen. Villages show the region's state and add local detail. This also mends today's difference between watched and unwatched land.
- **Target:** no more than 2% added to a simulated year on the 3,000-village benchmark world. This is a goal and has not been measured.

**Data.** The web is written as text and turned into a generated table when the game is built. `SConstruct` already generates a file this way. The core needs no parser, and a broken web fails the build, not the player's game.

**Saves.** A save stores each entry's text id with its short number. Entries can then be added or reordered without breaking worlds: a new entry starts unknown. Removing one needs a listed replacement. The first fourteen entries keep their old numbers and places in the save. Everything a village or people knows beyond them is saved by id.

**Determinism.** Hidden amounts depend only on the world seed, the region and the entry's id. Order of evaluation, threads and frame rate must not matter. Tests should compare one long run with a saved and reloaded one, and a watched world with an unwatched one.

## Sandbox and Chronicles

Both modes share one simulation and one web. There is no research menu, and nothing is unlocked by the player.

| | Sandbox | Chronicles |
|---|---|---|
| **What the player does** | Changes any condition freely: ore, kinds, rivers, straits | Uses Mana and Acumen for small, precise changes |
| **What the player sees** | The whole web, if they want it | Only what someone in this world has noticed or known |
| **Typical question** | "What if this land had no copper?" | "Tavi's smiths have no tin. What can I change?" |
| **Time** | Up to 30 years a second | A week a second, with earned 30-year jumps |

- **Views to add:** why here, why not here, where it came from (a line on the map), and what a place is working toward.
- **On the ground first.** A cart, kiln, weir or empty mine should show before any panel does. Entries without a model yet share a family look, such as "a workshop with a hot fire".
- **Hints come from voices.** "The green stone ran like water, and then the fire died" tells the player that heat is what is missing.
- **Great People** use the same data. A calling becomes a push toward one entry or one means and works only where its needs hold.
- **Pace differs sharply.** A long Chronicles session covers less than a thousand years, often far less. There the interest lies in the stages between noticing and using, so those stages need to be worth watching.

### The fog in Chronicles

Connie's decision is that Chronicles reveals the game's scope as its people widen theirs. The fog covers ideas and not only land.

| State | When | What the player sees |
|---|---|---|
| **Unseen** | Nobody has noticed it | Nothing. No blank slot, no count of what is left |
| **Glimpsed** | Someone is well on the way to it, or has heard of it | What it does or looks like, in their words: *a stone that always turns to face the same way* |
| **Known** | Someone can do it | Its name, their word for it, where and why |

What opens slowly:

- **Practices**, as in the table. Phase 1 does the first part, in the ledger.
- **Materials.** Ore is *a green stone* until someone smelts it.
- **Peoples and lands.** A far people is a rumour carried by traders before it is a name.
- **The game's own pages.** Trade opens with the first route, peoples with the first meeting, and money, writing or sickness with the first case of each. Early Chronicles then has a small screen and a few ideas, and a late world has many.

Four rules keep it fair:

- **Never hide what the player needs in order to act**, or a danger already under way.
- **Each opening is an event in the world first:** a voice, a new building, a strange cargo. The page follows.
- **What was seen stays seen.** If a people loses a craft, the player remembers it.
- **The fog depends on this world**, not on the player's earlier games. In Sandbox there is none.

The [road ahead](sprints/the-road-ahead.md#not-pursued) lists "an evidence board and causal threads" as not pursued. The views above are smaller, a short answer on the place itself, but they touch that decision. See decision 8.

## The hard decisions

Each has a recommendation, and Connie's answer can change it.

### 1. How fast should things come?

**Open.** Phase 1 uses 80, 150, 300, 500 and 900 years; play decides whether that is right. Fast discovery fills a session. Slow discovery makes it matter, and gives places time to differ. The draft uses 120, 250, 500, 900 and 1,600 years at full push for the five grades. In 40 paper worlds that puts pottery at year 40, copper smelting at 480, writing at 680, coin at 1645 and clocks at 2275 (the middle world for each).

**Recommendation:** start here. This is roughly 25 to 300 times slower than today's five years, so judge it in play first. Keep one world setting for pace.

### 2. How fast should things spread?

If too fast, every place is the same. If too slow, contact means nothing. **Recommendation:** let conveniences that can be seen spread at roughly 10 to 20 km a year and taught crafts at 1 to 3, with speech, secrecy and usefulness as brakes. These speeds are proposals and need a source each before they are built.

### 3. How do we keep societies different?

The first paper worlds became uniform: any two regions differed in only 32% of what they used, and 6% of regions lived without fields. Three changes fixed most of it:

- people living from wild food keep their numbers below what the land gives;
- a place has limited hands;
- trade is weaker with distance.

Now two regions differ in 59%, and 28% live mostly without fields. **Recommendation:** treat limited hands as a core rule, and test for difference in every tuning pass.

### 4. How strongly does the past hold?

This is the weakest part of the draft. In 40 worlds the plateau's final rank only varied from 0.68 to 0.74, and the strait stayed on wild food in 37. Land decides the outcome, and chance only moves the dates. History should matter more.

**Recommendation:** make institutions defend themselves. A council that has lasted should resist a chief, a seat should resist a council, and attachment to a way of life should grow with the generations that lived it. Events such as a failed forecast, a shared victory or a plague should be able to tip the balance. Test it by giving identical land to many worlds and asking for more than one outcome.

### 5. How viable is each way of living?

Farmed grain feeds far more people per area than anything else. If numbers alone decide, farmers win every time. **Recommendation:** do not hide that. Give fishers, herders and traders what they really had: stores, mobility, control of passages, better health, allies and goods that farmers need. Raise rich waters' yield through weirs and sea gardens, and choose fields from crowding and labour, not yield. Success means that such societies last for millennia in some worlds. It does not mean equal numbers.

### 6. How scarce is scarce?

**Decided: truly scarce.** Rare materials are truly rare, and some homelands have no copper. The safeguard is in the web, as described [above](#resources). The start picker should warn, and Sandbox can always add a deposit.

### 7. How should peoples part and meet?

Today many worlds hold a single people for a thousand years or more. **Recommendation:** first let regions *within* a people differ, since this needs no new peoples. Then review the parting rules on their own evidence. Finally, let boats seek inhabited shores.

### 8. How much of the web may the player see?

**Decided: all of it in Sandbox, a fog in Chronicles.** [The fog in Chronicles](#the-fog-in-chronicles) says how. Showing everything there would turn history into a checklist.

### 9. What happens to existing worlds?

**Settled for phases 1 to 4: they still load.** The fourteen practices kept their order, `GroupEconomy` keeps its first `kOldKinds = 16` slots while v60 appends sparse phase-4 goods (`tin`, `obsidian`, `lodestone`), middleman `transit`, `ore_drawn`, and `ore_rule`. Save version is 60 (`kOldestSaveVersion` stays 51); v51 to v59 saves load with `ore_rule = 0` so existing worlds keep their original ore layout, while new worlds use `ore_rule = 1` geological provinces.

## Roadmap

Each phase is useful alone and ends in something to judge. Phases 1 to 3 decide whether the idea works.

| Phase | What it does | Done when |
|---|---|---|
| **0. Review** (done) | Connie answers the decisions above and marks up the scenarios | The direction is agreed |
| **1. Same content, new rules** (built, with four new entries, to be judged) | The fourteen practices become data with routes, means, hidden amounts, limited hands and reasons against. New save version. | Regions differ measurably more than today, results are the same when saved and reloaded, and the cost is within the target |
| **2. A memory with causes** (built, to be judged) | Permanent annals; "why here", "why not here" and "where from" for each place | A player can explain one discovery and one refusal without help |
| **3. The world beyond the view** (built, to be judged) | Learning, contact and parting run between regions, on and off screen. Farming becomes local. | A watched and an unwatched world develop alike |
| **4. Land, ore and long roads** (built, to be judged) | Geological provinces, truly scarce materials, deposits that run out, tin, obsidian and lodestone; worth for weight, resale and wanting for standing | No blocks are measurable, a scarce good crosses a continent through at least five towns, and a centre of influence moves in some worlds |
| **5. Food, sea and reunion** (built, in review) | Gardens, smoke-houses, herds and navigation; voyages of contact; reunion entries | Some societies thrive for millennia without farms, and two related peoples meet again |
| **6. Counting, credit and rule** (built, in review) | Calendars, records, money, schools and keepers; institutions that defend themselves | The same land gives different forms of rule in different worlds |
| **7. Towns, health and power** (built) | Sanitation, contagion through trade, mills, furnaces, pumps | A town's growth and an epidemic can both be traced to causes |
| **8. Industry and networks** (built, in review) | Workshops and wares, forges and furnaces, engines, railways, steamships | One region industrialises, another prospers without, and a centre declines when its supply fails |

**Recommended next step: judge phase 8 in play before any phase 9,** starting from the [Phase 8 report](sprints/phase-8-industry-networks.md#phase-9-handoff). Art for new entries should follow in each phase and not wait for the end.

**Main risks:** differences too subtle to notice, too much to read, and tuning that never ends. Each phase should be limited to three tuning rounds, as in the [sprint rules](sprints/README.md#shared-direction-for-future-sprints), and be judged by watching a world, not only by numbers.

## Limits of this work

**The game's figures** come from four seeds with default presets and no player. One probe program, not kept in the repository, read the state directly.

**The paper model** has 18 fixed regions and very simple food, war and disease. It uses the same land every time, so it shows how the rules behave and not how often things happen on real planets. It was tuned for two rounds, at which point every entry had appeared in every one of 40 worlds, except the fire engine (3 of 40). On average a region never learned 13 of the 81 entries. "Never discovered" is thus common for a region and rare for a world. Real planets with missing materials should change that.

**The tool simplifies two rules above.** It adds up signals every five years without averaging them, and it does not record reasons against a practice.

**Not measured:** spread in kilometres, and whether any of this is fun. The last can only be judged from phase 1 on.

**History sources** were read as abstracts or summaries. They are listed with the [scenarios](technology-web/scenarios.md#facts-and-sources).

### Running the design tool

```
py -3.12 tools/technology-web.py check        # unknown names, dead ends, what each missing material costs
py -3.12 tools/technology-web.py worlds 40    # when things come, and how much regions differ
py -3.12 tools/technology-web.py trace 4      # one world's firsts, with causes
```

It needs only Python 3.11 or later. The game's own data has its own check, `py -3.12 tools/webgen.py`, which the build also runs. The paper model can be retired once the game holds the draft's entries.
