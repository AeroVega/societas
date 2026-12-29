# Technology web Phase 5: food, sea and reunion

Branch `tachi/phase-5-food-sea-reunion`, from main at 3954ba09 (PR #133). Draft for Connie's review.

## In brief

- Four new practices are in: smoke-houses, kitchen gardens, milking and felt, and sewn-plank ships. Ships now set out to find other peoples, and near kin who meet again are told of it.
- Tools and crafts now take people off the fields. About 98 to 99% of people farm on main at year 2,000; here it is 74 to 81%, falling from 82 to 90% at year 500. The fall is small after year 1,500, when few villages take up anything new.
- Each people now has at most one reunion. The six planets had 10 to 14 by year 2,000.
- Population at year 2,000 is 13% lower to 16% higher than main, 3% higher over the six planets together.
- The new things are hard to see in the world, and the plank ship was not captured in a picture.

## What was already there, and what is missing

The web on main has 18 practices. Four of the Phase 5 catalogue entries exist: fish weirs, tended wild
land, outrigger canoes and star paths. Voyagers settle free land on other landmasses. Peoples meet only
when their land ranges come within reach: a sea voyage never seeks other people, so two peoples parted
by the sea stay parted, and nothing records a reunion.

Missing:

- **Winter stores for those who don't farm.** A foraging or herding village holds at most 0.9 years of
  food; a farming village 1.5. Only fish have a preservation practice (drying racks).
- **A small crop beside a living from water or wild land.** A village either farms or doesn't.
- **Anything that makes herding more than grazing.** Herders have no practice of their own.
- **A hull that carries cargo.** Outriggers keep a canoe upright; nothing carries more.
- **Voyages to other people, and reunion.**

## Plan

Four new entries at the end of the web (saved by id, so earlier saves still load):

| Entry | Who works it out | What it does |
| --- | --- | --- |
| smoke-houses | a place whose meat, fish or game spoils, or who went hungry living from the wild | meat, fish and game keep longer; places that don't farm can store more |
| kitchen gardens | a settled village that doesn't farm, with a crop near | a little crop beside their living; they stay what they are |
| milking and felt | herders who went hungry, or herd through long cold winters | more food from the herd and warmer shelter; herding holds against farming |
| sewn-plank ships | boat builders with a loom or a hull who carry goods or see land across the water | longer voyages, fewer losses at sea, more settlers aboard |

A new native capability, not a practice: **voyages of contact.** A sailing port sometimes sails to
another people's shore within its reach. It opens a contact across the sea, which stays current while
ships keep going. When two peoples of common descent meet after a long time apart, the Record tells it.
Nothing forces it: no boats, no shore in reach or no sailing people means no meeting.

Art is reused from the existing structure and building models. No UI redesign and no terrain change.

## Scenarios, written before implementation

Each is a focused native test unless marked "planet", which is measured with the probe over fixed seeds.

1. **The smoke-house town.** A village living from fish and game, with timber, whose catch spoils,
   works out smoke-houses. With them it loses less food and holds more than the same village without.
2. **Grain country.** A farming village that hears of smoke-houses and lives on grain knows them and
   does not use them: knowledge forces nothing.
3. **No wood.** A village with no timber cannot keep smoke-houses, and its page says why.
4. **Gardens by the water.** A foraging village with a crop near grows a little food in gardens and stays
   a foraging village. A farming village never gardens.
5. **No seed.** Without a crop wild or held, nobody keeps gardens.
6. **Milk on dry grass.** Herders on grass get more from the herd with milking and felt, and their homes
   turn to felt tents. A village without herds has no use for it.
7. **Planks over the sea.** A port with plank ships reaches farther than the same port without, and
   cannot build them without timber and fibre.
8. **Kin across the water.** Two peoples of common descent, apart by sea for 150 years or more, meet
   again when a contact voyage reaches them: the Record names how long they were apart. Peoples out of
   reach, landlocked or not sailing never meet this way.
9. **Strangers across the water.** Unrelated peoples met by sea are recorded as a meeting, not a reunion.
10. **Off-screen and saved.** A world watched from the far side lives as one watched closely; a saved and
    reloaded world continues bit for bit.
11. **Planet.** Over seeds 1, 3, 7, 9, 13 and 22 (river valleys, coasts, many landmasses, inland grass):
    farming still dominates where land is good; some places that don't farm last for centuries; some
    planets see reunions and some don't. No target is forced onto any one planet.

## Regression risks

- A new food source that makes foraging or herding always better than farming, or stops farming spreading.
- Voyages that turn every planet into one connected world, or a reunion every few years.
- Sea contacts that start raids or wars across oceans (they are excluded).
- Older saves failing to load (new contact fields: save version 66).
- Slower simulation: contact voyages search the sea; they are limited per year.

Tuning stops after three rounds per goal.

## What was built

As planned above, with these choices settled during the work. The rules are in [Phase 5 as built](../technology-web.md#phase-5-as-built).

- A **reunion** is for near kin (parent, child or sibling peoples) out of touch for 200 years, and a people has only one. Scenario 8 above said 150 years and any common descent; 200 is what was built, and "any common descent" was dropped because every people descends from the first.
- Garden food is capped at a quarter of the village's people. The first version used the whole district's arable land and fed villages many times over.
- A save bug on main is fixed: war and raids could add to a band's want for palisades without limit, and the save then refused to load ("corrupt history of the eons"). Storm damage adds to the same kind of figure and now shares the cap.

Tuning used all three reunion rounds. The first narrowed who counts as kin (34 to 97 reunions by year 1,250 before it). The second told it once for each pair and only between near kin (29 to 191 by year 2,000 before it, 23 to 75 after). Connie judged that still too many, and the third gave each people one (10 to 14).

### Crafts employ people

Added after Connie's review of the first draft, which found that farmers stayed about the same share of the population however much a world had learned. That was so: the hands a craft takes only limited how many crafts a village kept, and were never taken off food work.

- Canals, granaries, pottery, the wheel, roads, terraces, iron and looms now let a farmer's work feed more (`saves` in `technology.toml`). The plough and metals already did.
- The hands this frees go to the village's crafts: 8% of the village for each hand its crafts take, at most 60%.
- The fields always keep enough hands to grow 1.3 rations a head where the land allows. That is a plain farm's harvest, and births are full only with that much. A village with crafts stores less than it would have with the same tools and everyone in the fields.
- Makers add timber, fibre, salt and wool for their own village. They do not yet make anything new to sell.
- A village's page and its label say how many live by crafts and trade.

Two of the three tuning rounds were used. The first kept only 1.2 rations a head. It moved more people off the fields (71 to 75% farming) and cut craft villages' births by a third; population fell 9 to 25% against the first draft on every seed.

## Evidence

Six seeds run without a player on the default presets to year 2,000, on main at 3954ba09 and on this branch. These are the simulation's own years, run by a diagnostic test (`lifeways_probe_test.cpp`), not games played with a start of the player's choosing.

**Who works the fields**, as a share of all people. Main's figure counts everyone in a farming village except those making goods for sale or at war.

| Seed | Year 500 | Year 1,000 | Year 1,500 | Year 2,000 | Main at year 2,000 |
|---|---|---|---|---|---|
| 1 | 90% | 84% | 81% | 80% | 99% |
| 3 | 82% | 79% | 80% | 79% | 99% |
| 7 | 89% | 80% | 80% | 80% | 99% |
| 9 | 88% | 78% | 75% | 74% | 98% |
| 13 | 87% | 80% | 81% | 81% | 98% |
| 22 | 88% | 87% | 83% | 81% | 99% |

The share follows what villages use, so it stops falling when they stop taking things up. At year 2,000 the plough is used in 2 to 37% of villages, copper in almost none and iron in none. A further fall needs those to spread, or the later practices of phases 6 and 7.

**Living without fields.** A village "old and unfarmed" has lived without farming for 500 years or more.

| Seed | Old unfarmed villages, people in them | Of them 1,000 years or older | Largest unfarmed village |
|---|---|---|---|
| 1 | 89,000 → 122,000 | 65 → 68 | 1,481 → 2,094 |
| 3 | 171,000 → 174,000 | 250 → 254 | 1,962 → 2,389 |
| 7 | 63,000 → 69,000 | 97 → 147 | 1,427 → 2,152 |
| 9 | 284,000 → 335,000 | 195 → 231 | 1,854 → 2,436 |
| 13 | 11,000 → 8,000 | 38 → 31 | 1,447 → 1,542 |
| 22 | 29,000 → 32,000 | 15 → 17 | 1,885 → 2,082 |

**This is a modest gain.** Villages without fields still hold under 2% of all people on every seed, on both builds.

**Meeting by sea.** On main, ships never seek other people.

| Seed | Peoples reaching each other by sea at year 2,000 | Pairs ever in contact | Reunions by year 2,000 |
|---|---|---|---|
| 1 | 1 → 20 | 134 → 235 | 14 |
| 3 | 2 → 6 | 129 → 165 | 10 |
| 7 | 2 → 11 | 120 → 210 | 10 |
| 9 | 0 → 5 | 140 → 181 | 10 |
| 13 | 0 → 23 | 352 → 590 | 14 |
| 22 | 6 → 48 | 142 → 315 | 14 |

**Who takes up what** (villages using / knowing, year 2,000):

| Seed | Smoke-houses | Gardens | Milk and felt | Plank ships |
|---|---|---|---|---|
| 1 | 742 / 9,542 | 323 / 1,633 | 116 / 346 | 864 / 8,468 |
| 3 | 1,018 / 11,428 | 606 / 3,418 | 290 / 933 | 818 / 11,163 |
| 7 | 1,101 / 8,225 | 531 / 2,611 | 24 / 77 | 556 / 6,710 |
| 9 | 734 / 4,570 | 387 / 3,068 | 269 / 1,275 | 193 / 4,690 |
| 13 | 481 / 10,744 | 292 / 1,157 | 0 / 0 | 604 / 8,959 |
| 22 | 389 / 5,966 | 162 / 1,262 | 23 / 115 | 338 / 2,695 |

Most villages that know a way do not use it, which is what knowledge without need should look like. Milk and felt is rare wherever herders are rare.

**Total population** at year 2,000 against main: +16% (seed 1), +15% (3), +2% (7), +10% (9), −13% (13) and −6% (22). A single seed's population is noisy (see the working notes), and the cause of seed 13's fall was not isolated.

## What it looks like

No new models: the new ways reuse the game's buildings, beds, tents and ships. Both pictures are from seed 9 at year 1,000, taken before the changes to crafts and reunions.

A small village with a smoke-house (lower left, with its rack) and kitchen beds (lower right):

![A village with a smoke-house and kitchen beds](phase-5-food-sea-reunion/smoke-house-and-beds.jpg)

A herding village where some huts are felt tents (the round grey-white homes near the bottom):

![A herding village with felt tents](phase-5-food-sea-reunion/felt-tents.jpg)

A village page says how many have left the fields. This is a town from seed 9 at year 1,000, on the finished code:

![A village page reading: 36 in 100 of them live by crafts and trade, the rest by their fields](phase-5-food-sea-reunion/village-page-crafts.jpg)

**The new things in the world are hard to notice.** A smoke-house is one small building in a yard. Felt tents replace only the plain huts, so large herding towns, built of houses, show none. **Plank ships are not shown in a picture:** the three harbour views taken showed a pier and posts and no boats, warehouse or boathouse, and no busy sea harbour was found to capture. The choice of model is checked by the smoke test only.

## Checks

All on the finished code.

| Check | Result |
|---|---|
| New scenarios 1 to 10, and two for the changes after review (crafts employ people; one reunion a people) | Pass |
| Full native suite | All 701 pass (171 s, usually up to 140 s) |
| Bounds-checked tests (`tools/ci.ps1 -OnlyChecked`) | All 294 pass |
| Godot smoke stage | Passes, with a new check of the boat and tent rules |
| Godot opening stage | Passes (47 s, usually up to 45 s) |
| Godot flow stage | Passes (239 s, usually up to 180 s), not marked slow |
| Godot audio stage | Passes, but marked slow (68 s, usually up to 25 s), alone on the machine too. This branch changes no audio code; it was not timed on main. |

**One pinned story changed.** "Turning a storm can spare a river at another group's cost" (`society_test.cpp`) follows seed 7 to year 300, and that history moved. The flooded village is now number 20. Turning the storm one way costs that village food, and turning it the other way does the same as sending it straight. The old story had both turns alike, so that line of the test now compares a different pair. No check was removed.

**The road check that failed in the first draft passes now.** "Watched and unwatched worlds develop alike" (`technology_web_test.cpp`) judges one seed by the timing of single discoveries. The check is unchanged, and main fails it on seed 5, so a later rule change can trip it again.

**Speed.** The same main saves at year 1,500 ran 40 years on each build, three times each, taking turns. Seeds 1, 3 and 7 took the same time or up to 3% less; seed 9 took about 7% longer (7.3 s against 7.8 s). The histories drift apart within those 40 years, so the work is not identical. A world that has lived its whole history under Phase 5 has more sea contacts, and that cost was not measured separately.

## Limits

- **Most people still farm**, three quarters or more. The share flattens after about year 1,500.
- **Living without fields stays small** in numbers: under 2% of people.
- **Crafts are a share, not named people.** No village has potters or smiths with names, a market for their wares or a way to lose them.
- **Craft villages store less** than they would with the same tools and everyone farming. What that does in droughts was not measured apart from the rest.
- **Peoples are capped at 48** on these worlds (on main too), which bounds who can meet.
- Raids and war never cross the sea.
- Herding, and so milk and felt, is rare on most seeds.
- Not built: sea gardens, pack saddles, swell lore, framed or nailed ships, and smoke-house or garden models in camps.
- Every planet tested had reunions. Nothing forces them (no ships or too wide a sea gives none, and a test holds that), but none of the six seeds was such a world.
- No person has played this. The pictures and numbers come from simulated worlds without a player.

## Playtest guide

For Connie. Two saved worlds at year 1,000 are in `C:\Users\conno\projects\societas-playtest-saves\phase-5\` (seeds 7 and 9). Copy them into `%APPDATA%\Godot\app_userdata\Societas\saves\` and they appear in the load list, on this branch. They were run without a player, so the game first asks what the people are called; any name will do. A new world, run past year 800, works too, and so does an older save.

1. **Find a people who do not farm.** Open a fishing, gathering or herding village. Read what it knows and what it uses. Is it clear why it keeps its way of living?
2. **Find smoke-houses or gardens that are known and not used.** Open the people page. Does the reason under the practice make sense?
3. **Follow one practice.** Open it from "How they do things". Who worked it out, why there, and who learned it from them?
4. **Open a large farming village.** How many does it say live by crafts and trade? Compare a young village. Does the difference feel earned?
5. **Find the Record entry "... reach ... across the sea".** Open both peoples. Under "Their neighbours", one should show "days under sail".
6. **Find "... meet again".** Did you care? Do the years apart and the distance read as history or as a status line?
7. **Look at a village with smoke-houses, gardens or felt tents, and a harbour with plank ships.** Can you tell them apart without the page?
8. **Judge the number of meetings.** Is a reunion an event, or noise?

## Phase 6 handoff

Phase 6 (counting, credit and rule) has not been started.

**Ready to build on:**

- The web takes new entries as data, with routes, needs, limited hands, reasons against, and annals that record who found a thing, why, and who learned it. Room for 10 more entries: a village's known practices are 32 bits and 22 are used.
- Peoples have `coordination`, `hierarchy`, three kinds of rule (bands, elders, chiefs), a chief's seat with stores and tribute, and tension that can bring a chief down.
- Contacts carry food, salt and goods over land, sea and middleman towns, with speech understanding between peoples. Reunion now gives two peoples a shared past to act on.
- The Record and annals are permanent and typed, so words are composed when read.

**Still to model:**

- **Counting and records.** Nothing is owed, promised or remembered as a quantity between people. Tallies and writing need something to count: stores owed to the seat, goods owed on a route, the days of a calendar.
- **Credit.** Trade is settled at once. A debt needs a creditor, a debtor, a due season, default and what follows from it.
- **Education.** Know-how lives in a village and spreads by sight, teaching or migration. There are no keepers to lose, no apprentices and no teaching that takes time from work.
- **Forms of rule.** Three kinds, chosen by thresholds on `coordination` and `hierarchy`. Leagues, councils and written law need offices, a decision that can be refused, and costs of holding power that records can lower.
- **Room in the save and the web.** `known` must grow past 32 bits before the catalogue's Phase 6 and 7 entries fit.

**Recommended slices, in order:**

1. Widen the known-practice mask and save it by id, with no new content.
2. Tallies and a season calendar, each with one visible effect: less spoiled or lost in the seat's stores, and sowing or fishing timed better.
3. Debt on one route: goods now, payment after harvest, default, and the refusal that follows. This is the first test of whether credit is fun.
4. Keepers: a few people whose work is remembering, who can be lost, and whose loss drops a practice.
5. Only then councils, leagues and law, judged by whether the same land gives different rule in different worlds.

PR #136 sketches phases 6 to 10. Its advice to follow one invention as it spreads unevenly fits slice 2.
