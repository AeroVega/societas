# Technology web Phase 6: counting, credit and rule

Branch `technology-web-counting-credit-rule`, from main at 1575df52 (PR #153). Phases 1 to 5 are merged.
Scenarios and risks below were written before implementation and tuning.

## Plan

Five increments, each validated before the next.

1. **Room in the web.** A village's known practices were 32 bits with 22 used. Every mask over practices
   becomes a set sized by the web itself. Saves already name each practice after the first 14 by its id.
2. **Counting and records.** Tallies, a season calendar, knotted cords, writing, common measures.
3. **Money and credit.** Goods-money and struck coin; lending food now for repayment after a harvest.
4. **Teaching and keepers.** Keepers of memory and schools, who take people from food work.
5. **Rule.** Councils and chiefs as before, a league of councils, customary and written law, and
   legitimacy that is earned and lost.

## Scenarios, written before implementation

| # | Scenario |
| --- | --- |
| 1 | A save from the Phase 5 build loads; practices beyond bit 31 survive save and reload with their annals. |
| 2 | **Different needs, different records.** A flood-plain farming town with a seat works out tallies and writing. A herding people works out knotted cords and never writes. |
| 3 | **Knows, does not take up.** A small remote village learns of writing and struck coin and uses neither; its page says why. |
| 4 | **A calendar pays.** The same village with a calendar in use lands more at harvest and loses less to flood than without. |
| 5 | **No prerequisite, no effect.** Without tallies or keepers the calendar is not used and changes nothing. |
| 6 | **Records keep stores.** A village with tallies loses less from its store than the same village without. |
| 7 | **Credit repaid.** A hungry village borrows food from a linked village with a surplus. The food leaves one store and arrives in the other. After the harvest the debt is paid, and the food in the two stores plus what was eaten adds up. |
| 8 | **Credit defaulted.** A debtor that cannot pay defaults: nothing is made from nothing, its standing falls, the creditor's people bear a grudge, and it is refused the next loan. |
| 9 | **Teaching takes hands.** A village with keepers or a school grows less food than the same village without. |
| 10 | **Lost and found again.** A hard taught craft, unused, unwritten, in an isolated village whose keepers die is lost. The same village with writing keeps it. A lost craft can be worked out again, faster than the first time. |
| 11 | **One land, two rules.** The same ground with a history of war and tribute gives a chief; with a history of trade between villages, a league or council. |
| 12 | **Rule can be refused.** A chief who takes from hungry villages loses legitimacy and is refused; one who feeds them keeps it. |
| 13 | No invention alone creates a government; no practice is granted to the world at once. |
| 14 | Same seed, same history; a saved and reloaded world continues bit for bit; watched and unwatched worlds still develop alike. |

## Regression risks

- Labour taken by keepers, or food moved by loans, lowers population or starves creditors.
- Debts that compound, or a repayment that takes a debtor's seed and kills the village.
- Records, calendars or money that make food or goods from nothing.
- Knowledge loss that strips common skills.
- Polity churn: forms changing every few years.
- Older saves failing to load (save version 68).
- Slower simulation or larger saves.

Tuning stops after three rounds per goal.

## As built

Save version 68. Older saves load: they have no loans, no keepers, and every rule starts at the middle of the legitimacy scale.

### Room in the web

A village's known practices are a `std::bitset` the size of the web, saved by length. Annals keep their practice ids. The web can hold 255 entries (an annal stores one in a byte). Before any new entry, a padded build with 42 entries saved and reloaded practices beyond bit 31 with their annals, and a seed-7 world at year 500 matched the Phase 5 build.

### Eleven practices

| Practice | What it does in the rules |
|---|---|
| Tallies | Stored food spoils or strays up to 3.6% less |
| Season calendar (needs tallies or keepers) | A season lands up to 2% more; 8% of a flood, drought or cold loss is kept |
| Knotted cords (needs tallies) | Spoils 7% less; needs fibre, no script |
| Written accounts (needs tallies) | Spoils 12% less; can be read across strange speech |
| Common weights (needs tallies) | Both ends using them gives a link the existing common-measure bonus |
| Shell money, struck coin | A village offers more of its surplus to trade, up to 30% more with coin. No goods are made |
| Lending (needs a count) | See below |
| Keepers of memory, schools | People leave the fields (about 0.6% to 1% of a village that has them); taught crafts pass faster |
| Written law (needs writing) | A chief's share breeds 30% less resentment (custom: 15%); a debtor gets one more year |

### Loans

A short village borrows food from a linked village with food to spare. The food moves from one store to the other; nothing is made. Kin villages owe what they borrowed; another people owes a tenth more, and lends only where money or a count stands between them, at peace, with enough shared speech. A debt is due after a harvest. Unpaid a year past due, it is lost to the lender, the borrower's name falls (no more loans until it heals), and another people remembers it. The first loan and first default of a world are told in the Record. A village's page lists what it owes and is owed.

### Keeping and losing

A hard taught craft (grade 3 or more) is forgotten by a village under 400 people that has not used it for 150 years, has no good records or teaching, and has no linked neighbour doing it. It can be found again, faster.

### Rule

Bands, councils and chiefs remain. A fourth form, the **league**, is councils bound by exchange: four or more villages, enough food shared and goods traded between peoples, and a third of villages able to weigh, record or remember. It has no seat, costs 1% of each harvest, lends among members on its word, and turns out 10% more strongly in war. Each rule has **legitimacy**: a chief who feeds the hungry and repaid loans raise it; a share taken from the hungry, a refusal and a lost war lower it. It sets how much resentment is borne and how long a form outlasts a weak spell.

### Seen in the game

The people page shows the form of rule, custom or written law, and legitimacy when it is notably low or high. A village's page shows keepers, debts and forgotten crafts, only when there are any. The new practices use the existing practice pages, annals and Chronicles fog.

## Evidence

Six fixed seeds to year 1,500, against the Phase 5 build (1575df52). "Uses/knows" counts villages.

| Seed | Population, Phase 5 → 6 | Work the fields | Rule (bands/councils/chiefs/leagues), Phase 5 → 6 |
|---|---|---|---|
| 1 | 14.36M → 14.61M (+2%) | 81.0% → 81.4% | 10/4/17/0 → 7/6/20/1 |
| 3 | 33.92M → 36.68M (+8%) | 79.2% → 80.0% | 24/5/18/0 → 32/2/13/1 |
| 7 | 18.84M → 18.79M (0%) | 79.8% → 80.7% | 21/6/20/0 → 20/4/23/0 |
| 9 | 18.91M → 18.08M (−4%) | 73.7% → 75.1% | 15/6/2/0 → 11/8/6/0 |
| 13 | 27.49M → 26.49M (−4%) | 81.0% → 81.1% | 16/1/29/0 → 16/2/30/0 |
| 22 | 18.36M → 19.88M (+8%) | 82.7% → 80.9% | 16/11/15/0 → 21/9/16/0 |

- Tallies are near universal and calendars common (20% to 65% of villages that know them). Knotted cords, writing and schools stay rare.
- Loans run into thousands a world and 97% to 99% are repaid.
- Each world forgot 10 to 51 crafts.
- Coin never appeared: it needs copper working, which no seed reached by 1,500 years in either build.

### Tuning

Three rounds on effect size (the first versions raised population up to 17%), two on how common writing was, and one on keeper labour and craft room (which had cut population up to 16% and halved weaving on one seed).

### One pinned test changed

"Steered weather: turning a storm can spare a river" is pinned to seed 7's history, which every rule change moves. Village 11 now lives on that river (was 20), and turning the storm right now spares it, so the last check says so.

### On and off screen

Seed 7 to year 1,000 with the camera on the far side of the planet, so every region is aggregated:

| | Phase 5, off screen | Phase 6, off screen | Phase 6, on screen |
|---|---|---|---|
| People | 27.8M | 25.0M (−10%) | 7.2M |
| Loans | none | 107 | 1,394 |
| Crafts forgotten | none | 9 | 8 |

An off-screen world already grew about four times larger than an on-screen one before this work. Off screen there are no links between villages, so a region's villages lend among themselves.

## Residual problems

- **Off screen, loans are about a tenth as common** as on screen, and the large on/off-screen population gap remains.
- **Leagues are rare** (two in six worlds at year 1,500). Chiefs still dominate, as in Phase 5. A test shows the conditions that make one.
- **Coin is untested in play.**
- **Keepers and tallies are widespread**, so their differences between places are small.
- **Records change little that a player can see** beyond the pages: no tally sticks, cords, scribes or schools are drawn.
- **Credit is food only.** No goods, land or labour are lent, and no one profits from lending within a people.
- **Law is one practice**, not a body of rules that can be disputed; a decision cannot be refused except the chief's share.
- **Saves grow** with 33 practices a village: −4% to +27% across the six worlds.
- No person has played this.

## Checks run

| Check | Result |
|---|---|
| Native suite (`tools/native-tests.ps1`) | all 735 passed, including the timed tests; 207 s on a busy reference PC, usually 140 |
| Bounds-checked suite (`tools/ci.ps1 -OnlyChecked`) | passed |
| Godot smoke, opening, audio and flow | passed; audio (83 s, usually 25; last run before the off-screen change) and flow (278 s, usually 180) ran slow on the reference PC while another Godot window was open |
| Both web validators | sound |
| Simulation time and memory, seed 7 to year 1,000, two runs each | 46 s and 46 s against 50 s and 51 s for Phase 5; peak memory about 1,000 MB for both. Phase 6 had 7% fewer villages there |

The diff review then found that a borrower was blamed when the lending village had died out; such a loan now lapses without marking anyone, with a test. The native suite ran again after that fix; the other checks, the six-seed table and the benchmark were measured before it.

New scenario tests are in `sim/tests/sim/counting_test.cpp`. Save and reload, determinism and watched/unwatched parity are covered by the existing suite, which passed.

### Traced in one world (seed 7)

| Way | First worked out | First taught | First refused |
|---|---|---|---|
| Tallies | year 298, Thukaur's Landing (food laid by for many households) | 330 | 739, New Johanali |
| Knotted cords | 457, Adund (loads over hill paths) | 510 | 608, Thuzu's Rest (no herds, long loads or hills) |
| Written accounts | 409, Hoskasali (too many households for one elder) | 668 | 509, Hoskasali itself |
| Lending | 709, Yagland (good and bad years up and down a valley) | 741 | 848, Grajok |

## Playtest guide

For Connie. Two worlds at year 1,000 (seeds 7 and 9) are in `C:\Users\conno\projects\societas-playtest-saves\phase-6\`. Copy them into `%APPDATA%\Godot\app_userdata\Societas\saves\` and load them on this branch. They were run without a player.

1. **Open Yohakali** (seed 7) and its Details. It feeds 17 keepers and owes another village food. Is the debt understandable without a manual?

![Yohakali's page: keepers, a debt, and what they know](phase-6/village_keepers_debt.jpg)

2. **Follow lending from there.** Why is it known and not used here, and where did it come from?

![The story of lending at Yohakali](phase-6/way_lending.jpg)

3. **Open written accounts at Hoskasali.** It was invented there and is not used there now. Does that read as history or as a fault?

![The story of writing at Hoskasali](phase-6/way_writing.jpg)

4. **Open the Orunu's page**, "How they do things". Do the chief, the custom and the reasons make sense?

![The rule of the Orunu](phase-6/people_rule.jpg)

5. **Watch the News for a few centuries.** It adds a line for each new way each decade. Is it now too much?
6. **Start a new world** and run it past year 800. Do records, loans or a league ever make you stop and look?

## Phase 7 handoff

Phase 7 (towns, health and power) has not been started.

**Ready to build on:**

- The web holds up to 255 entries; 33 are used.
- A village can set people aside from the fields (`hands_free`), which mills, baths, drains or healers can reuse.
- Food can be moved, owed and lost between villages, and a rule has legitimacy that public works or an epidemic could move.
- Records and written law give a town a way to administer something larger than itself.

**Still to model:**

- **Towns as places with problems.** Crowding, water and waste have no state of their own; disease comes mostly from herds.
- **Contagion along the routes** that loans, goods and voyages already travel.
- **Power.** Nothing turns water, wind or fuel into work beyond kilns and draught.

**Recommended slices, in order:**

1. One crowding disease in a great village that travels a trade route, told with where it came from.
2. One remedy a village can learn or refuse (clean water), judged by whether the difference shows.
3. Water mills: hands freed for crafts where a river and grain meet.
4. Only then furnaces and pumps, with fuel as the limit.

Before them: judge Phase 6 in play, and decide whether leagues should be more common and whether records need to be drawn.
