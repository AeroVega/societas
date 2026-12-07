# Sprint 11 plan: the trade overhaul

The brief is [11-the-trade-overhaul.md](11-the-trade-overhaul.md); the handoff is [11-the-trade-overhaul/REPORT.md](11-the-trade-overhaul/REPORT.md). Branch `t3/sprint-11-trade-overhaul`, from `main` at `4fe25b4` (the kickoff's docs commit on top of Sprint 10's merge, `d9f5621`).

## Baseline

- **Commit `4fe25b4`.** The brief names `d9f5621`; `main` has one docs-only commit after it (the playtest feedback and this kickoff, PR #24). No code differs.
- **Build**: the extension and the native tests build from a clean worktree (godot-cpp copied from the main checkout).
- **Native tests**: 231 cases, all pass (32 diagnostics skipped), including both tick-budget tests. Part 2 at 30 years a second: tick 19.7 ms average, 22.5 worst; snapshot with the view and a preview 25.7 ms.
- **Scenario**: the default world (seed 1), watched from the start of Part 2, saved paused at year 510 by Sprint 9's generator (`-tc="peoples in motion: write*"`), as Sprint 10 used.

### What the baseline's trade does (checked in the code)

- **Trade is food between peoples, and salt as a flag.** `carry_food` (`sim/core/src/sim/peoples.cpp`) moves generic food (person-years from `Group::stores`) each season from one people's "market" (villages within `kMarketKm`, 150 km, of a contact's route end) to the other's, when the givers have more than `kKeepYears` stored and the takers expect less than `kNeedFood` of a year's food. A quarter of the surplus goes (`kTradeShare`); `1 - days / kFoodRange` of it arrives (30 days eat it all). Salt is a people-wide flag: a people with salt anywhere passes it along every peaceful contact, and every village of a people that has or gets salt spoils its stores at half the rate.
- **It does not set production.** Every village grows, herds or gathers food by its land and labour whether or not anyone trades. There is one kind of food.
- **It has no stockpiles of goods.** Only food stores (`Group::stores`); salt is never held or used up.
- **Transport costs are the route's days.** One loss rate for food; nothing else is carried.
- **No trade inside a people.** Villages of one people never share food.
- **Seafaring does not exist**, as the brief says. But the travel rule already lets routes cross water: a sea cell next to land costs 1.5 days, open sea 5 days a cell (`SocietyWorld::travel_parts`), so contact and food trade can already cross a narrow sea by "canoe".

### Sprint 9 and 10 behaviour (checked)

Captured on the baseline build from Sprint 9's year-510 save (Sprint 10's driver, stages `land` and `tools`): each people's land is tinted and outlined, the Dadeim's land outlined in their colour; relief shading, contour lines, cover patterns, fields and herds read as Sprint 10's report says; the salt tool is refused in the homeland's valley with its reason and supported in the dry basin 830 km west with its reason and the nearest village. No gap needing a fix in this sprint. In the homeland's regional view at year 510 no route between the two peoples showed (not investigated further: Sprint 11 replaces the food trade those routes drew). The playtest's "floating villages and rivers" did not show at these camera angles; it was reproduced natively and in low close-up views (item 1).

### Biomes and goods (checked against `climate.h`)

The biome list matches the brief's names; "seasonal forest" is `kBiomeSeasonalForest` ("Tropical seasonal forest"). The game has no biome-based salt: salt comes from a coast, a salt lake in dry country, or a dry closed hollow laid bare (Sprint 10). So salt follows that rule, not hot desert. Grain, livestock and fish already exist as the land's yields (fields and floodplain, pasture, water); timber and fiber are new.

### The default world's coasts (diagnostic `sprint 11: coasts and water crossings*`)

- Year 150: 4 villages, none on a coast. Year 300: 31 villages, 7 coastal. Year 500: 192 (the cap), 29 coastal (28 of the first people, 1 of the Dadeim); 37 villages have more than 1,200 mm of rain, 68 less than 450 mm.
- **A gulf east of the homeland.** The coast 90 km south-east of the homeland and the coast 470 km east are 404 km apart in a straight line, 369 km of it water; the way round by land is 15.4 days. Several other coastal pairs on the gulf have 100 to 300 km of water between them and 7 to 17 days by land.

## Decisions within the scope

1. **One goods model for land and sea.** Every village keeps a stock of each good, and books what it made, used, lost to spoilage, sent, received and lost to raids and floods. Food goods (grain, livestock, fish, and wild food, which isn't traded) are the parts of the existing food store, so the hunger, warning and record rules keep working on the same number. Sea routes use the same stocks and ledger.
2. **Routes between villages, not peoples.** Once a year the villages' reaches are worked out on the land (and on the sea for peoples who sail); villages whose reaches meet are linked. Each season each village that needs a good takes it from the cheapest link-path supplier that has it to spare, if enough would arrive to be worth it; it keeps its supplier while that still works and isn't much worse than a new one. Villages of different peoples trade only while their peoples are in contact and at peace. This replaces `carry_food` and the people-wide salt flag; contacts keep their counts and record entries, filled from the routes that cross between peoples.
3. **What each good does** (the smallest set that gives each a consequence):
   - **Grain** feeds people; stores well; heavy to carry overland, cheap by boat.
   - **Livestock** feeds people; fails with the pasture in a drought; walks itself overland; ships badly.
   - **Fish** feeds people; doesn't fail with the rain; spoils fast and can't travel unless salted where it is caught.
   - **Salt** preserves food: meat, fish and wild food spoil far more slowly with it, grain somewhat; light, travels far.
   - **Timber** builds granaries and houses: short of it, a village stores less and grows more slowly; heavy overland, floats on rivers and the sea; boats need it.
   - **Fiber** makes rope and sails: boats need it.
4. **Work and specialization.** People make timber, fiber and salt in the off-season, for their own needs, at no cost in food. A village whose land makes one good far better than most may put working hands into it beyond that (its *craft* share), taking them from the fields: the share rises while its good is taken by trade and its food imports arrive, and falls when no one takes the good or it goes hungry. Its people can then grow beyond what their own land feeds, on food that comes by trade: prosperous while it comes, hungry when it stops.
5. **Seafaring comes from the means, not discovery.** A people learns to sail once one of its coastal villages has had timber and fiber enough for boats for 20 years. Then its villages' reaches cross the sea, cheaply. A sea link joins only villages of the same people or of peoples in contact (known settlements). Before it, no goods cross the sea at all. The contact search for who has met whom is unchanged (people still meet by canoe along a shore), so peoples' histories don't move for this rule.
6. **What closes a sea crossing:** storm years (seeded per crossing and year, in spells), war or raids between the peoples, the supplier running out, or the sailing end short of timber and fiber to keep its boats. No player tool closes a route; the player's tools change the land and the weather. Captures and the native scenario can force a storm spell.
7. **Boats on the map stand for traffic**, not crews or cargoes: their number follows what the crossing carried in the last year.

## Phases

| Phase | Outcome | Checks |
| --- | --- | --- |
| 1. Baseline | Recorded above | Build, native tests, saves, captures, coast diagnostics |
| 2. Distinct economies (checkpoint 1) | Six goods; villages make, use, keep and lose them by their land; a ledger that closes; specialization only where trade is reliable | Native: the ledger closes for every village and good; a timber coast and a grain plain make different things; with no trade no village specializes |
| 3. Routes that emerge and change (checkpoint 2) | Surplus goes to need along the cheapest worthwhile way; routes form, strengthen, weaken, reroute | Native: a route forms and strengthens; weakens when the need goes; reroutes to a cheaper supplier; a plausible exchange prevented by transport cost (timber far over land) and by no eligible route (across the sea before sailing) |
| 4. Seafaring (checkpoint 3) | A people learns to sail from timber and fiber at a coast; a sea link joins known settlements; one crossing changes two villages' production and dependence | Native scenario on made-up land: before/after sailing; default-world diagnostic |
| 5. Disruption (checkpoint 4) | The same seeded scenario before sailing, with the route open, and with it closed; what changed in supplies, production, dependence and any other way | Native scenario; record entries traced |
| 6. The view | Routes by good on the map; boats on sea crossings; a village's and a route's goods and reasons on the pointer | Flow test checks; captures on the default world |
| 7. Feedback items 1 to 8, in order | Each in its own commit | Per item, below |
| 8. Play, measure, report | | Windows build, native suite, smoke and flow tests, benchmark against the baseline, captures, report |

## Records

### Phases 2 to 5: the economy, routes, seafaring, disruption

Built as the "Decisions" above say; the rules and numbers are in the decision log. What changed on the way, because the evidence said so:

- **Demand had to reach a village before it had anything to sell**: no village specialised until a want nobody can meet was sent to the nearest village whose land makes the good well.
- **Food inside a people became trade, not alms**: free food between villages of one people carried them through every local crisis, and Sprint 8's deadly flood no longer killed anyone.
- **Home crafts count what trade brings**, and a village leaves a good to trade when an open route brings a quarter of what it uses: otherwise imports never displaced home work.
- **Villages buy timber, fiber and salt only when their own hands fall short**: otherwise almost every village bought everything (500 routes).
- **Links reach 16 days, not 24**, and routes are laid again after each yearly rebuild (a stale path showed a river route as a sea one).
- **The ledger test found a sign error** in how flood losses were booked.
- **A broken link closes its routes at once** (storms were taking four seasons to show).

### Phase 6: the view

`game/scripts/trade_view.gd` (routes, boats, dots, the pointer), a boat badge on peoples' chips. Polished after the captures (see the report). A frame-rate regression found by the benchmark (state conversion of every route and every village's goods; the continent map's per-village draw calls) was fixed by fetching routes and goods on demand and drawing the map in the binding.

### Phase 7: the playtest's items

All eight done, each in its own commit; the report has a table. Items 2 and 4 landed before item 1 (interface only, while the native suite ran on the first trade commit).

### Phase 8

See the report.
