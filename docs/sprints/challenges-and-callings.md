# Challenges and Callings

Part of [the next level](the-next-level.md), Agency track, assignment 12. Playtest findings 11 and 12.

Work started from main at `49e22eb` on December 17, 2026. Powers That Grow and Capabilities You Can See have both landed. The [challenge library](challenges-and-callings-library.md) is the first design pass for review.

## Vision

There is always a challenge worth taking and something worth buying with what it earns. The world offers a few challenges at a time, drawn from what is happening in it: keep this valley fed through the coming drought, see these two peoples through a generation of peace, be there when the first ship reaches the far continent. Kept challenges pay mana and Acumen. Acumen buys a growing catalogue: Great People for every craft, festivals and rites, missions, monuments that outlast their builders, and instruments that sharpen the player's own sight.

## When to start

After [Powers That Grow](powers-that-grow.md) has landed, so challenges pay into the new mana curve. Coordinate with [Capabilities You Can See](capabilities-you-can-see.md) on new callings.

## Start from the current game

- `society.h`: `Promises` (three promises, "Bread for all", "Put down roots", "Many fires", each once per world, 10 mana each), `Flame` (Carry the Flame, the Third Path, the Spare Bowl), `GreatPerson`, and how Acumen is earned (2 for a kept promise or a fed generation, 1 for beating both Third Path forecasts).
- `acumen.cpp`: ten things Acumen buys: callings for granaries, canals, the plough, drying racks, the art of council and the rites of the river; two rites (lean years, guest right); two envoy missions (interpreters, reconciliation).
- `ui/promises.gd`, `flame_panel.gd`, `two_futures.gd`, `spare_bowl.gd`, `acumen.gd`.
- The [creative review](../creative-direction.md): the player's question "Who pays for the world I want?", and how each challenge was tested.
- The [engagement ideas](engagement-and-retention-ideas.md), which asked for player-led aspirations without rewards. The playtest replaces that: challenges should pay.
- The road ahead's monuments and faith ideas, and the accepted instrument idea ("mastery becomes automation" in the design notes).

## Build

- **A challenge generator.** Challenges built from templates, a place or people, and a span of time, chosen from the world's state so they are always relevant and achievable. Two or three on offer at a time; the player accepts, ignores or lets them expire. Each is judged by the simulation season by season, as the promises are, and recorded.
- **Template families** that grow with the world: stewardship (feed a valley, keep a route open, see a town to its hundredth year), peace and contact (a generation of peace, first contact, a grudge cleared), discovery (a mineral found, a sea crossed, a continent reached), restraint (a century without intervention), witness (be close by when something happens), and families that open with towns, cities and empires.
- **Rewards that scale** with difficulty, length and the size of the world, in mana or Acumen.
- **A larger Acumen catalogue:**
  - callings for more crafts, one for each capability that exists;
  - festivals and rites (harvest feasts, rites for the dead, pilgrimages that become routes, sacred groves that keep forests);
  - missions (marriage alliances, trade fairs, refuge for the displaced, a peace council that can end a war);
  - monuments a people raises at a sacred place, which stand as landmarks and later as ruins;
  - instruments for the player: a census, a trade lens, a seismograph, longer forecasts. Tie these to the views from [A Ledger for a Growing World](a-ledger-for-a-growing-world.md) where they exist.
- **Data-driven catalogues**, so a later agent can add templates and rewards without touching the engine.
- **The existing challenges stay** and become entries in the library.

## Left to you

- The template set and how the generator picks, scores and words challenges. Make sure a challenge never pays for watching people suffer.
- The reward formula and the Acumen prices, tuned with Powers That Grow's mana curve over a full game.
- Which catalogue items to build first, and how each one's effect works in the simulation. Each must be checked by the core and fit the pillar: Acumen is rare, direct influence; people take up only what fits them.
- Whether the player can write a challenge of their own from the same parts.
- How challenges are offered without cluttering the map: a panel, a voice, a sign on the place.

## Peace council

Connie approved ending a war through a peace council at a high Acumen price, with weariness required on both sides.

The first playable slice implements that decision in **Acumen → Peace council**. Select a community and its war, or use **Find a war ready for a council**. The provisional price is 8 Acumen, the cost of four Great People. A war must have run at least 32 seasons. Each people must still have a front and have lost at least a tenth of its own most recent muster strength. These thresholds give a weary stalemate a window before the usual 48-season end. The existing peace process closes the war in the Record, leaves the occupied land as it stands, and applies the usual ceasefire, trade cooldown and postwar grievances. Save version 43 adds the command for the named war.

## Scope and boundaries

### Generated challenges

**Challenges** shares a panel with the three original promises. Up to three offers refresh after eight seasons, with a basic food goal available at the opening. The draw uses the world seed and offer window. It prefers different families and skips goals with unavailable targets. Accept one generated challenge at a time. A target or route that no longer qualifies can invalidate an unaccepted offer, and the core checks again on acceptance.

The board has 49 playable definitions. They cover rations and reserves, settling a camp, cargo routes, peace between neighbours, working crafts, town and city stewardship, restraint, learning from a neighbour, mineral discovery, voyages and witnessing events. The simulation counts qualifying seasons and requires the final season to qualify for timed stewardship. Witness challenges award when the named event happens in view. Losing the named community or breaking a hard condition, such as renewed war, closes the challenge. Rewards are quoted at the offer. The definitions set base mana and 0–2 Acumen by duration and commitment. Mana uses the start difficulty and the Powers That Grow population multiplier, capped at eight times before difficulty. Save version 44 introduced the saved offers, progress, quoted rewards and latest verdict.

The full [126-entry challenge library](challenges-and-callings-library.md) is retained. To add a variation using an existing condition, append a row to `sim/core/src/sim/challenge_catalogue.inc`. The order identifies saved rules, so append entries and keep existing terms stable for in-progress saves. Empire-scale offers still need dependable eligibility and evidence before they can pay out.

The latest additions check whether a camp winters or keeps a cache, a sacred grove survives, adjacent farms hold reserves, farms on a river crossing stay fed, a gauged district gets through a low-water outlook, or potters recover timber. They also track recent grain and fish deliveries to a fair, food from distinct upstream catchments, food exchanged across a tense border, reciprocal trade during a pause in divine spending, and the continued use of a practice with a known origin. The Steps Worn by Feet starts counting pilgrimages on acceptance. A Common Measure checks actual shipments and both partners' pantries.

The [Acumen catalogue ideas](acumen-catalogue-ideas.md) retain the proposed prices and effects for more callings, rites, missions, landmarks and instruments.

Earning (challenges) and spending Acumen. Mana powers are Powers That Grow's. Keep challenges optional; the world runs the same if the player ignores them.

## Prove it

- On early, middle and planetwide saves, the challenges the generator offers across a century: how many, how varied, how many are achievable. No dead ends.
- Three challenges played to a verdict on each save, with the rewards paid and the record entries.
- Each new Acumen item used once, with its effect traced.
- Native tests for the generator's determinism, judging, rewards, the catalogue and save.
- A playtest: does the player always want something on offer?

## Handoff

The templates, the generator, the reward rules, the catalogue and each item's effect, how to add more, the long-game curve with Powers That Grow, captures, and items considered and dropped.

### First slice verification

- Built the native tests and Godot extension with Windows MinGW. Ran five native cases (2,130 assertions) covering the council, natural war resolution and round-trip behavior. All passed.
- Godot 4.8 loaded the project and ran the Acumen panel against a copy of `peoples_apart_y600.societas` on a Ryzen 7 7800X3D and Radeon RX 9070 XT. The fixture retained an existing war and supplied its Acumen and weariness. The panel spent 8 Acumen, ended the selected war, wrote a linked Record entry and preserved the result on a version 43 save and reload. The standalone script check lacked project autoloads. The focused test initially needed the runner started and the latest snapshot fetched, then used the linked entry in place of the capped Record count. The fixture helper initially matched both standard and checked object files and linked after excluding the checked objects.
- The first slice produced 126 entries, including six existing challenges and activities. It left the board, recurring rewards and wider catalogue for the subsequent work.

### Generator verification

- Built the Windows MinGW tests and Godot extension. Seven selected native cases passed with 2,131 assertions, including deterministic offers, expiry, active saves, exactly-once payout and a failed final season. The initial compile needed a family name disambiguated from `Contact` and a corrected namespace for `cost_scale`. The first native run also exposed inherited opening offers in the synthetic fixture. The fixture now resets its board when it replaces the opening groups.
- Ran 400 seasons without accepting a challenge on each of three worlds. Fresh seed 7 produced 149 available offers from five templates. The year-250 save produced 150 from four, and the year-1300 planetwide save produced 150 from seven. Each sampled season had at least one eligible offer. Peace and cross-border teaching did not appear in these runs. This measures eligibility and variety under the offer rules.
- The Godot 4.8 panel accepted three challenges per stage across the same opening, middle and planetwide worlds. All nine reached a kept verdict. Each preserved its active terms through a version 44 save and reload. The last three also checked the Acumen payout in Godot, and the native fixture checked the exact mana and Acumen payout. An initial opening fixture was save version 14, outside the supported range. The final runs began fresh with seed 7.
- Participant playtesting, council availability in natural wars and long-game price tuning are still open. The catalogue proposal identifies which purchases can use evidence the game already collects.

### Capability callings, trade lens and reserve charter

- The Acumen panel now offers a teacher for each of the fourteen practices. The ten newly added practice callings cost 2 Acumen and teach at ages 16, 32 and 52. Normal fit and prerequisites determine uptake, so lessons can precede a working kiln or a paved road. A pilot or bridgewright costs 3. While teaching, a pilot doubles sailing practice at a qualifying port, and a bridgewright lets a nearby crossing qualify with 25% less traffic. The usual timber, fibre, labour and coordination checks still apply.
- The 2-Acumen Trade Lens adds the most recent recorded shipment to the route's map details. It shows the cargo year, settlements passed, amounts sent and received, and freight lost. Closed routes retain their last shipment for as long as the trade network remembers the route. Older saves start recording exact shipments when trade next runs.
- The 3-Acumen Reserve Charter binds two to four connected granary settlements of one people for 25 years. In a shortfall, it sends actual grain after ordinary trade. It uses a working route, applies freight losses, and preserves six months of food at the donor. Each delivery links to the charter in the Record.
- Windows MinGW builds and 12 targeted native cases passed with 5,497 assertions. Tests exercised all fourteen practices, the pilot and bridgewright gates, a charter delivery against actual stocks, and a closed cargo manifest after load. Godot 4.8 used a copy of the year-1300 planetwide save supplied with 8 Acumen. The panel bought a charter, potter and trade lens, then exposed live cargo and preserved the purchases through a version 45 save and reload. Initial builds exposed missing namespace qualifiers, an incorrect helper signature and an out-of-scope name lookup, which were corrected.

### Further playable entries

- Seventeen challenge definitions were added to the first ten. They include a town's centenary, a second hearth founded by a real split, finding copper, cargo crossing a newly built bridge, a successful voyage with a fed colony, restored trade after war, and a hundred-year watch without spending. The colony challenge follows the specific landing reported by the simulation.
- Seven more Acumen purchases are playable. A Harvest Feast consumes real grain in a town just after harvest and keeps nine months in reserve. A Market Truce holds off raids between two trading peoples for four years and ends if war starts. A Trade Fair gathers only if at least two cargoes move that season, and returns the payment if it cannot gather.
- A Census Roll opens a ledger page populated by an annual count. A River Watcher reports extreme readings and counts occupied districts downstream. A Seismograph monitors real ground signs within 400 km. Longer Forecast extends Carry the Flame's projections from eight to sixteen seasons. The Third Path still judges the original eight. Save version 46 stores projects and census records.
- Eleven selected native cases passed with 2,260 assertions. Godot bought a fair, census and seismograph from the Acumen panel on the planetwide save and preserved the census and station on reload. The first fair check found no eligible town, so the fair now accepts any settled market with the required cargo traffic. The forecast fixture initially used a branch with the wrong parent. With a real parent and child pair, the check verified sixteen projected seasons, the original eight-season Third Path benchmark, and the full calendar.
- A 400-season run at each stage had an eligible offer every season. The opening, middle and planetwide worlds offered 8, 8 and 11 distinct definitions respectively. The headless panel accepted, saved, reloaded and completed a challenge in each world. Remaining catalogue and challenge ideas still need implementation and live playtesting.

### Witnesses, lasting works and journeys

- Eight witness templates follow actual simulation events. Use **Visit challenge** and keep the camera within 150 km of the site at regional zoom or closer. A season without the relevant event earns nothing. Camera updates are queued with player commands during an active witness challenge. A loaded world starts with a fresh view check.
- Flood Stair, Stone Circle of Seasons, Beacon on the Point, Bridge of Names, and the House of Shared Grain build at harvest when the community can supply the work. Common Harbour uses the same construction rules and requires an existing sea passage. The game places a stone structure and a Record link on the map, then keeps the structure as a lower ruin once its builders leave. The House of Shared Grain starts a real reserve charter when the member granaries still qualify.
- Pilgrimage uses an open road or working route to a sacred place and draws provisions from the travellers' stores on recurring visits. Alliance by Marriage builds familiarity and guest right through recurrent visits. Joint Water Council uses timber from both communities to maintain canals. Return of the Tide Charts shares sailing experience after visits on an existing passage. The Seed Fleet carries grain on a sea route and shares a compatible crop. Refuge Compact offers grain to displaced people who choose a reachable campsite near the host, or supplies those who are already resettled through an existing grain route.
- Version 47 saves work orders and the Record-linked landmarks, including ruins. Bridge dedications use a shared crossing that already exists. The preliminary observatory reports actual harvests, and the harbour works track use and upkeep. More specific architectural forms, downstream references, and the later development of pilgrimage routes remain playtest and implementation work.
- Windows MinGW built the tests and extension. Ten focused native cases passed with 2,165 assertions, including observation gating, construction, pilgrimage upkeep, ruins after abandonment and reload, council upkeep, and a displaced band choosing refuge before its host releases grain. An initial extension build reported a mismatched crop suitability call, which was corrected. Godot 4.8 purchased a stone circle on a copy of the year-250 save with a prepared site and supplied Acumen, displayed the completed structure, and reloaded version 47. The isolated map harness printed a shutdown ObjectDB warning after passing. A live player session and natural activation of every new agreement remain unverified.

### Orchards, measures, memorials and the Atlas

- Orchard Keeper trains growers to select local strains. It accelerates adaptation of the crop grown at the settlement after three years, and grain trade can spread those strains. The current crop model has no separate grafted fruit varieties. Keeper of Weights lowers packing and handling losses for an established pair of trading partners and pauses when trade stops.
- Names of the Dead turns an ended war or recorded loss into a map memorial and gives future elders an account to tell. The Record preserves the affected communities and casualties where known. The population model does not track a roster of individual victims. Sacred Grove uses a local sacred tradition and reduces the district's timber harvest by a fifth. The game marks the grove on the map.
- Seed Exchange draws planting grain from two farms and shares adapted strains where they suit both climates. Spring Inspection draws from existing timber stocks to maintain canal use. Mutual Aid at the Bridge draws timber from both partners to maintain approaches and reduce freight losses. The crossing system does not independently track structural wear from floods.
- Settlement Atlas costs 4 Acumen and surveys the known coast, settlements, roads and ruins on the following season. Open **Ledger → Atlas** to compare the first survey with current districts or visit a changed site. It shows both names when a settlement is renamed. Save version 48 preserves the first survey and the new projects.
- Windows MinGW built the tests and extension. Thirty selected native cases passed with 2,572 assertions, including canal timber, shared weights, two-way seed stocks, Atlas persistence and the pilgrimage acceptance baseline. Review found the earlier flood witness hook could skip spoilage for exposed stores. The corrected code scored witnesses at protected stores and the flood regressions passed. Initial builds exposed a route-helper name and two test API mistakes, which were corrected. The standalone Atlas script initially missed the Game autoload, then passed with runtime loading of the Ledger panel.
- Headless Godot 4.7.2 bought the Atlas on an older save, displayed a renamed settlement in the Ledger and preserved the comparison through a version 48 reload. The challenge panel accepted, saved, reloaded and completed one offer each in fresh seed 7, year 250 and year 1300. A 400-season run per world had an available offer every season, with 9, 11 and 15 distinct templates respectively. Let the Kilns Cool and A Practice With a Long Memory appeared naturally. The same runs before the flood fix yielded 9, 9 and 16 templates. The rarer prerequisites and the feel of the new purchases still need player sessions.
