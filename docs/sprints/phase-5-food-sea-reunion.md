# Technology web Phase 5: food, sea and reunion

Branch `tachi/phase-5-food-sea-reunion`, from main at 3954ba09 (PR #133). Draft for Connie's review.

## In brief

- Four new practices are in: smoke-houses, kitchen gardens, milking and felt, and sewn-plank ships. Ships now set out to find other peoples, and near kin who meet again are told of it.
- Old unfarmed villages hold 0 to 26% more people at year 2,000, and farming still dominates everywhere.
- Peoples reaching each other by sea rose from 0 to 6 per planet to 2 to 42. Every seed tested had 23 to 75 reunions, which may be too many.
- One native check fails (watched against unwatched roads, seed 7). It needs a decision.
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

- A **reunion** is for near kin (parent, child or sibling peoples) out of touch for 200 years, told once for each pair. Scenario 8 above said 150 years and any common descent; 200 is what was built, and "any common descent" was dropped because every people descends from the first.
- Garden food is capped at a quarter of the village's people. The first version used the whole district's arable land and fed villages many times over.
- A save bug on main is fixed: war and raids could add to a band's want for palisades without limit, and the save then refused to load ("corrupt history of the eons"). Storm damage adds to the same kind of figure and now shares the cap.

Tuning used two of the three reunion rounds. The first narrowed who counts as kin (34 to 97 reunions by year 1250 before it). The second told it once for each pair and only between near kin (29 to 191 by year 2000 before it, 23 to 75 after).

## Evidence

Six seeds run without a player on the default presets to year 2,000, on main at 3954ba09 and on this branch. These are the simulation's own years, run by a diagnostic test (`lifeways_probe_test.cpp`), not games played with a start of the player's choosing.

**Living without fields.** A village "old and unfarmed" has lived without farming for 500 years or more.

| Seed | Old unfarmed villages, people in them | Of them 1,000 years or older | Largest unfarmed village |
|---|---|---|---|
| 1 | 89,000 → 112,000 | 65 → 68 | 1,481 → 2,098 |
| 3 | 171,000 → 193,000 | 250 → 230 | 1,962 → 2,493 |
| 7 | 63,000 → 73,000 | 97 → 116 | 1,427 → 1,594 |
| 9 | 284,000 → 320,000 | 195 → 242 | 1,854 → 2,289 |
| 13 | 11,000 → 12,000 | 38 → 35 | 1,447 → 1,764 |
| 22 | 29,000 → 29,000 | 15 → 8 | 1,885 → 2,026 |

**This is a modest gain.** Farming still holds 98 to 99.8% of all people on every seed, on both builds, because it feeds far more from the same land. Larger unfarmed villages grew on every seed; the number of very old ones fell on three.

**Meeting by sea.** On main, ships never seek other people.

| Seed | Peoples reaching each other by sea at year 2,000 | Pairs ever in contact | Reunions told by year 2,000 |
|---|---|---|---|
| 1 | 1 → 34 | 134 → 212 | 57 |
| 3 | 2 → 2 | 129 → 185 | 42 |
| 7 | 2 → 19 | 120 → 219 | 63 |
| 9 | 0 → 5 | 140 → 147 | 23 |
| 13 | 0 → 22 | 352 → 449 | 42 |
| 22 | 6 → 42 | 142 → 254 | 75 |

Every seed had reunions. Seed 3, with few sailing peoples, had most of them overland.

**Who takes up what** (villages using / knowing, year 2,000):

| Seed | Smoke-houses | Gardens | Milk and felt | Plank ships |
|---|---|---|---|---|
| 1 | 707 / 8,759 | 326 / 1,818 | 122 / 347 | 747 / 6,312 |
| 3 | 1,038 / 11,554 | 585 / 3,395 | 267 / 958 | 851 / 11,233 |
| 7 | 1,036 / 8,973 | 493 / 2,075 | 6 / 19 | 512 / 8,763 |
| 9 | 710 / 4,868 | 399 / 3,589 | 240 / 554 | 182 / 5,233 |
| 13 | 500 / 10,562 | 276 / 977 | 6 / 60 | 469 / 8,845 |
| 22 | 379 / 6,520 | 214 / 2,774 | 21 / 113 | 287 / 2,535 |

Most villages that know a way do not use it, which is what knowledge without need should look like. Milk and felt is rare wherever herders are rare.

**Total population** at year 2,000 changed by +8% (seed 1), +8% (3), 0% (7), +13% (9), −21% (13) and +2% (22). A single seed's population is noisy (see the working notes), and the cause of seed 13's fall was not isolated.

## What it looks like

No new models: the new ways reuse the game's buildings, beds, tents and ships. Both pictures are from seed 9 at year 1,000.

A small village with a smoke-house (lower left, with its rack) and kitchen beds (lower right):

![A village with a smoke-house and kitchen beds](phase-5-food-sea-reunion/smoke-house-and-beds.jpg)

A herding village where some huts are felt tents (the round grey-white homes near the bottom):

![A herding village with felt tents](phase-5-food-sea-reunion/felt-tents.jpg)

**These are hard to notice.** A smoke-house is one small building in a yard. Felt tents replace only the plain huts, so large herding towns, built of houses, show none. **Plank ships are not shown in a picture:** the three harbour views taken showed a pier and posts and no boats, warehouse or boathouse, and no busy sea harbour was found to capture. The choice of model is checked by the smoke test only.

## Checks

| Check | Result |
|---|---|
| New scenarios 1 to 10 (`food_sea_reunion_test.cpp`, and a load test in `culture_test.cpp`) | Pass |
| Full native suite | **One failure** (below) |
| Godot smoke stage | Passes, with a new check of the boat and tent rules |
| Godot opening stage | Passes (59 s, usually up to 45 s) |
| Godot flow stage | Passes (268 s, usually up to 180 s), neither marked slow |

**The failing native check** is `technology_web_test.cpp`, "watched and unwatched worlds develop alike", on seed 7 at year 800. When a watched world has roads in at least 30% of the places that know them, it asks the unwatched world for at least 10%. Watched has 39% and unwatched 5.5%. On main, seed 7's watched world stays under 30%, so this check does not run there; here one chief's seat finds roads at year 464 watched and 609 unwatched. Main fails the same check on seed 5 (33% watched, 0% unwatched) and fails another check of the same scenario on seed 22. The assertion was left as it is. **This needs your decision:** keep the failing check until the timing question is fixed, or judge it over several seeds instead of one.

The suite took 258 s against a usual 140 s. Another Godot session was running on the machine, so that time says nothing either way.

**Speed.** The same main saves run 40 years on each build, taking turns: seeds 3, 7 and 22 show no difference beyond the noise between repeats (about 10%). Seed 1 at year 1,500 was about 4% slower (17.4 s against 18.1 s, three runs each). This compares worlds as main left them; a world that has lived its whole history under Phase 5 has more sea contacts, and that cost was not measured separately.

## Limits

- **Farming still dominates.** Phase 5 helps unfarmed villages a little. It does not make living without fields compete in numbers, and the roadmap's "some societies thrive for millennia without farms" was already true on main in the narrow sense that old unfarmed villages exist.
- **Reunions may still be too frequent**: up to 75 on one planet by year 2,000. One tuning round is left.
- **Peoples are capped at 48** on these worlds (on main too), which bounds who can meet.
- Raids and war never cross the sea.
- Herding, and so milk and felt, is rare on most seeds.
- Not built: sea gardens, pack saddles, swell lore, framed or nailed ships, and smoke-house or garden models in camps.
- Every planet tested had reunions. Nothing forces them (no ships or too wide a sea gives none, and a test holds that), but none of the six seeds was such a world.
- No person has played this. The pictures and numbers come from simulated worlds without a player.

## Playtest guide

For Connie. Two saved worlds at year 1,000 are in `C:\Users\conno\projects\societas-playtest-saves\phase-5\` (seeds 7 and 9). Copy them into `%APPDATA%\Godot\app_userdata\Societas\saves\` and they appear in the load list, on this branch. They were saved before the last reunion change, so a few pairs may have been told of twice. A new world, run past year 800, works too, and so does an older save.

1. **Find a people who do not farm.** Open a fishing, gathering or herding village. Read what it knows and what it uses. Is it clear why it keeps its way of living?
2. **Find smoke-houses or gardens that are known and not used.** Open the people page. Does the reason under the practice make sense?
3. **Follow one practice.** Open it from "How they do things". Who worked it out, why there, and who learned it from them?
4. **Find the Record entry "... reach ... across the sea".** Open both peoples. Under "Their neighbours", one should show "days under sail".
5. **Find "... meet again".** Did you care? Do the years apart and the distance read as history or as a status line?
6. **Look at a village with smoke-houses, gardens or felt tents, and a harbour with plank ships.** Can you tell them apart without the page?
7. **Judge the number of meetings.** Is a reunion an event, or noise?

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
