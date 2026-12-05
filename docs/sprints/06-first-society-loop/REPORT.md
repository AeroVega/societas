# Sprint 6 report: the first society loop

Pull request: [#15](https://github.com/AeroVega/societas/pull/15)

The brief says Connie merges. Connie's later instruction for this work was to take it through to a merged pull request, so the building agent merged it once its checks passed; every decision below is still open for review.

The brief is [06-first-society-loop.md](../06-first-society-loop.md). The working plan and phase table are in [06-first-society-loop-plan.md](../06-first-society-loop-plan.md). Every decision below is also in the decision log of [technical-design.md](../../technical-design.md), and the proposal for what a people is made of is in [design-notes.md](../../design-notes.md) ("The first society loop").

## Summary

Part 2 is now a loop that repeats: the land feeds a people, the weather tests them, the game warns of trouble before it lands, the player answers only through the weather, and the people's lives show the difference.

1. **A people on the land.** The first tool users begin as three bands of foragers in their homeland. Each group is the people of one cell of land, about 28 km across, with its numbers, its stored food and its way of life. Their food follows the land: wild food from its plant growth, more by rivers and coasts; once the first harvest has taught them to sow, rain-fed fields from its warmth and rain, and floodplain fields from its river. Well fed, they grow; crowded, some leave to found a village nearby; hungry for long, some leave for better land; starving, some die, but a people never dies out. The known land, and the homeland's close-up terrain, grow with them.
2. **Rivers.** A rules-based drainage layer: rain runs to the lowest neighbour, hollows fill and hold lakes, and runoff follows the Budyko curve, so wet, cool land sheds most of its rain and hot, dry land almost none. Rivers feed floodplain fields and flood in wet years. A river's course can be overridden (a diversion), for sprint 7's river tool; a test proves the hook.
3. **Weather that varies.** Every year has its own dry and wet regions, hundreds of kilometres across, with some memory from year to year, and the occasional cold year. A place's swings follow its climate: dry lands swing hardest. A river's year follows its whole catchment's weather.
4. **Problems that come with warning.** Four kinds arise from the simulation: a dry year (or a river running low), a flood (or waterlogged fields), a cold year, and a people outgrowing its land. In the final scripted runs the first three arose; crowding did not, because growth now stops short of it (a test covers it). Signs show on the land first: ground and fields pale or darken, a river runs thin and pale or broad and muddy, a settlement turns orange. Then a warning names the place, the physical cause and what the weather could do, with a ring on the land. Then hunger, if it comes. A problem the player ignores plays out: hunger, deaths, people leaving. The same rain called at the start of a dry growing year saves about twice what it saves two seasons later.
5. **Two weather tools.** Sprint 5's rain (now 10 mana for half a year, up to 240 mm over 250 km) and new clear skies (8 mana, half a year, up to 70% of the rain held back and a sunnier, 1.5 °C warmer season). Before the player clicks, each shows its place, reach, length, cost and each group's coming harvest before and after, and where its moved moisture goes downwind. Both work through the weather: rain swells the rivers downstream and floods them if overdone; clear skies bring a flood down and can parch the fields.
6. **Time that knows what matters.** Part 2's own speeds: a season, 1, 3, 10 and 30 years a second. The game stops itself for what matters, by the player's choice: never, on crises, on warnings and crises (the default) or on every event. A problem stops time once, and no two stops come within three game years. F fast-forwards to the next event.
7. **A record of what changed and why.** The history panel keeps each crisis and each intervention as a chain: what happened, why, what it did to the people, what it leads to, with the people before and after. Every entry can turn the view to its place.
8. **Mana from history.** A handful of moments earn mana once, each explained when it fires: the first harvest, the first village by a river, the first group beyond the homeland, a thousand people and more, the first hunger lived through. Living through hunger again, and each generation without hunger, earn a little more.
9. **The people's scoreboard.** Population (everyone), prosperity of the poorest (the food the worst-off place has for the year ahead) and happiness (the share of the last five years they ate their fill), each with a line saying what it measures.

The roughest parts:

- **Nobody has played it.** No person has played this build at the keyboard, and no independent players were available. The loop was checked by native tests, the scripted flow test, scripted half hours of play and screenshots I looked at, and an independent agent reviewed the screenshots as a new player would. See "Playtest record".
- **A long calm in the middle.** After the first villages settle, the people grow for two to four centuries (four to seven minutes at a year a second) before their land fills and trouble returns. Fast forward helps; the stretch has no decisions of its own yet.
- **Answers help, but most problems still end in some hunger.** In the scripted half hours, a player who answered every warning once cut deaths from hunger from 55,000 to 19,000, but 18 of 22 problems still reached some hunger at some point (21 of 22 when watching). Late in the game a problem covers tens of thousands of people across hundreds of kilometres, and one tool covers 250 km.

## Screenshots

The start of Part 2: three bands of foragers in the homeland, the panel with the people's dials, what to watch, mana, the weather tools and when time stops.

![The start of Part 2](p2_start.png)

Year 22: time stops for a warning. The river feeding the first village runs at 49% of its usual flow; the harvest is heading for 69% of normal. The panel names the place, the cause and what could be done (rain upstream, before the harvest).

![A crisis building](crisis_building.png)

The same moment with the interface hidden: the amber ring, the thin pale river, the village and its fields on the coast.

![The land at the warning](crisis_building_land.png)

The rain tool aimed upstream: its cost, reach and length, and what it would do (the village's harvest from 69% to 76% of normal).

![The rain previewed](crisis_preview.png)

Answered, seven months later, at the next sowing: the river is back to its usual flow, the poorest place has 138% of a year's food, and the problem is easing (the faded ring). With the advised rain the river ran at 104% of its usual flow instead of 46%, and the village went into the next year with 16 months of food instead of 11 (the native diagnostic of the same moment).

![The crisis answered](crisis_answered.png)

The record after answering: the rain, why it was called, what it did, and the people before and after.

![The record after answering](record_answered.png)

Ignored, at the same moment: the river still thin and pale, the village orange, the poorest place at 91% of a year's food, and the warning still standing. The player still has the 20 mana the answer would have spent.

![The crisis ignored](crisis_ignored.png)

![The land, ignored](crisis_ignored_land.png)

![The record, ignored](record_ignored.png)

Year 275: 103,000 people in 27 villages, their fields a patchwork on the land, the rivers of the homeland.

![The people later](people_later.png)

The same people from orbit.

![The people from orbit](people_from_orbit.png)

## How it was checked

| What | How | Result |
| --- | --- | --- |
| Native tests | `build/sim_tests`: 187 cases and 17 skipped diagnostics; 27 new (drainage 6, weather 4, society 6, society loop 9, runner 1, Part 2 tick budget 1); the eon test and the life save layout updated | All pass (754,950 assertions), run alone on the final build |
| Play-scene flow test | `tools/smoke-test.ps1`, with 23 new checks for Part 2 (listed below) | Passes |
| Visuals | `--society-shots=<dir>` (`game/scripts/society_shots.gd`), windowed at 2560 × 1417: the start, the first warning, its preview, answered and ignored from the same saved moment, the record both ways, the people later | I looked at every capture after each change; five rounds of fixes followed (listed below) |
| An independent read | A separate agent, told not to read any project documents, reviewed the eleven screenshots as a new player | See "Playtest record" |
| Scripted half hours | Native diagnostics (`--no-skip`): the default world after 3 million years of geological time, 1,800 years at the default attention, once answering every warning with the advised tool while mana lasts, once never acting | See "The sprint's test" and "Tuning from the scripted runs" |
| Frame rate | `tools/benchmark.ps1` at 2560 × 1440, fullscreen, vsync off: Part 1's eleven segments as before, and seven new Part 2 segments | See "Performance" |
| A person at the keyboard | Not done | No one has played this build |

New native tests:

- **Rivers:** runoff follows the Budyko curve (about 990 of 2,000 mm runs off a humid land, 20 to 60 of 450 mm a semi-arid one, and runoff answers rain more strongly where it is dry); rain runs downhill into rivers that reach the sea, and what leaves at the mouths is what ran off; a hollow fills to its rim and holds a lake, and in a hot, dry land the lake ends its river; a changed course moves the river, and a course in a circle or to a cell that isn't a neighbour is refused; extra runoff upstream raises the river all the way down; rivers on a real planet, the same every time.
- **Weather:** rain varies more where it is drier; a semi-arid land has a dry year about one in six, a wet land far fewer; nearby places share their years, distant ones don't, and dry years cluster; cold years come once or twice a century; the weather is the seed's own.
- **The people:** a dry year lowers a dry-land village's harvest more than a river village's, a flood drowns a floodplain, a cold year shortens a cool land's season; the commit starts the society (bands in the homeland, the calendar, mana, the normals); rain upstream raises a river downstream and clear skies lower it; watching alone, the people grow, learn to sow, spread and meet trouble that is warned of first; the same seed and commands give the same history, and a save continues exactly; rain costs mana and is refused without it.
- **The loop:** Part 2 begins at the homeland's spring (three worlds); rain at the start of a dry growing year saves about twice what it saves two seasons later; clear skies over the upper river bring its flood down; time stops for a warning by default, where the society stopped even at the top speed, never when asked not to; fast forward stops at the next event, and a pause or a speed ends it; the preview says what casting will do (to the last decimal); a hungry group leaves for better land; a people its land can't feed is warned of crowding; a people can shrink but never dies out; rain over the dry plain still brings the first harvest, which earns mana once.
- **Performance:** a 30 years a second tick in Part 2, with 599,000 people in 128 places, the society's view and a tool's preview, fits the 33 ms budget.
- **The runner:** when the age of life stops time itself, the published snapshot says so.

New flow-test checks (headless, through the play scene): Part 2 starts with mana for one rain; the people live in bands in their homeland; the rain is previewed before it is paid for, with its cost and reach; clear skies are previewed too; rain costs mana and moves moisture downwind; the rain shows on the ground while it falls; the rain brings the first harvest, which earns mana once and teaches them to sow; the season shows on the land (texture G); every group has a settlement on the land; the known land's rivers show close up; Part 2 has its own speeds and the time bar names them; fast forward stops at the next event and the banner says what happened; a game loaded in Part 2 doesn't show its last stop as news; the panel shows the three dials and what to watch; the history lists the eons and the record.

Fixed after looking at the captures:

- **The game never resumed after it stopped itself.** When the society paused time, the runner published nothing (no command had changed anything, and time no longer ran), so the view never learned of the pause. The runner now publishes when a tick pauses the simulation.
- **The globe shader no longer compiled on the GPU:** texture G's varying took it past Godot's 32. Its scalar varyings now travel four to a vector. The headless flow test can't see shader errors; the windowed captures did.
- **Rivers were straight, parallel, pale lines that ran out to sea.** The drainage runs cell to cell; drawn rivers now wander about that course, only rivers of at least 4 km³ a year are drawn, they end at the coast, and their colours are read as sRGB.
- **Settlements were large pale discs.** They are smaller and warmer, and turn orange and red with hunger. Fields were too faint to carry a warning: any village now shows at least 30% of its cell under fields.
- **Warnings arrived only after a failed harvest,** when nothing could be done. While a failing crop still grows, a warning now comes with a margin that shrinks as the harvest nears. Its record no longer repeats the harvest line, and a banner closes when time runs again.
- **A drought caused by a low river advised rain over the fields,** which barely touches floodplain fields fed from far upstream. It now points upstream, as floods do.
- **The rain's drier air downwind landed on the village it was meant to help,** and as a flat number of millimetres it bit hardest in a dry year. It is now a share of the rain (20% at most), three radii downwind.
- **The clock showed the planet's age at 30 years a second.** Part 2 always counts the people's years and their season.
- **The opening rain could miss the first harvest.** Part 2 started in whatever season the world was committed in. One capture run started partway through the people's year: the opening rain grew food for 15 people, no harvest came, mana ran out, and hunger came in year 4 with nothing to answer it. Part 2 now begins at the homeland's next spring, less than a year after the film ends, so the first rain always has a whole growing season ahead. A test checks three worlds.

## Adversarial review of the diff

A separate agent reviewed `main...HEAD` by reading the code for bugs, broken assumptions and risks to determinism, threads and saves. It ran nothing. It found nothing that threatens determinism, thread safety or memory safety, and eight things to fix, all fixed:

| Finding | Fix | Checked by |
| --- | --- | --- |
| At 30 years a second a tick spans a year. The society stopped at the season that asked for the pause, but the clock stayed at the end of the tick, so an answer to a warning could start after the harvest it was meant to save, and its preview said so. | The clock steps back to where the society stopped. | A native test runs at the top speed to the first warning; it fails without the fix |
| A problem that kept coming back added a sentence to its record entry each time (a case-sensitive check let the harvest line repeat too). Past 16 KiB a save would not load. | Each sentence is added once, and a story stops growing at 4,000 bytes. | Reading the code |
| A problem that came back counted as hunger lived through again, though no one went hungry, and could earn mana for it. | A return counts hunger afresh; its record then says "This time the harvest held". | Reading the code |
| Fast forward survived a manual pause or a change of speed, so the next event of any kind stopped time, even with attention at Never. | A pause or a speed ends a fast forward. | A native test; it fails without the fix |
| A loaded game showed its last stop's banner as if it had just happened. | Entering Part 2, by a commit or a load, marks the standing banner as seen. | A new flow-test check |
| Below 30 fps the interface could stop updating: it waited for a frame with no newer snapshot. | The interface follows each snapshot a frame later; a newer snapshot waits a frame. | The flow test and the benchmark |
| A close-up patch built on a worker thread could be installed over a new or loaded planet, and a scene change mid-build left the worker writing to a freed node. | A new or loaded planet discards the patch in the making, and leaving the tree waits for it. | Reading the code |
| The society view's cache missed about half the time (the key was compared before its low bit was set), and the record's change key could overflow a signed integer. | Both fixed. | The native and flow tests |

### What rechecking the report's claims found

After these fixes I reran every diagnostic behind this report. Two claims in its earlier draft were wrong:

- **Not every problem was warned of.** In each half hour, 7 of 16 problems began as hunger with no warning. There were two causes. A forager band's year-ahead forecast looked fine while a dry season emptied its stores (foragers live season to season). Late in the game, trouble that hit several villages in one season crossed the significance line (4% of everyone, about 40,000 people) already as hunger. Now the season under way warns too, when its expected ration is under 95%, and the line is 2% of everyone. Now 1 to 2 of 22 problems begin as hunger, and time stops 23 times in the half hour instead of 17.
- **Not all four kinds arise.** Crowding no longer arises in any run: growth stops at a 15% margin over what the land feeds, and crowding needs the land to feed less than 105% of the people. A native test now covers its path; whether it should come back is decision 14.

## The sprint's test

The test: start Part 2 on a committed default world and play 30 minutes at the society-era speeds, as a player who has not read the design notes. **No person has done this.** Here is what the scripted runs show for each step; none of it is a person's judgment.

| Step | Checked by | What the scripts show |
| --- | --- | --- |
| A lean season is signalled before it lands, within the first few minutes, with where, the cause and what could be done | Script (half-hour runs, screenshot run) | The first warning came at year 1.8 in the half-hour runs (a band of foragers facing a dry season) and at year 22 in the screenshot run (the first village, its river at 49%), 21 s of play at a year a second. Each names the place, the cause and the advice, and rings the place. In the half hours, 20 to 21 of 22 problems were warned of before hunger; 1 to 2 began as hunger (it was 7 of 16 before the fix described in "What rechecking the report's claims found"). |
| Acting visibly changes their lives for the better (or worse); doing nothing has a visible cost and the game goes on | Script and screenshots | Answering the first warning with rain upstream brought the river from 46% of its usual flow to 104%, the harvest from 61% to 68% of normal, and left them 16 months of food instead of 11. Over the half hour, answering each warning once cut deaths from hunger from 55,000 to 19,000. The record states each answer's effect. A poor answer can cost: rain over a river in a wet year floods it; the preview says so. |
| At least two more problems in 30 minutes, not all of one kind or place | Script | 22 problems in the half hour: droughts (8 to 9), cold years (12 to 13) and a flood, in different valleys. The 1,800-year timeline on the plain default world had droughts and two floods. Crowding arose only before the final tuning: growth now stops short of it, and a native test covers its path. |
| At any moment, the player can say what to watch next | Panel by design; not judged by a person | "What to watch" always shows the open warnings, or with none, the thinnest year ahead and where, and the mana still to come. Whether that answers a new player's question is unproven. |

## Retention hypothesis

The game-direction review asks for one per chapter. This is the first society chapter's:

- **The recurring question:** where will the next lean year hit, and is it worth my mana to answer it?
- **The player's interventions:** watch; call rain or clear skies, choosing where (over the fields, or over a river's upper reaches), when (early in the growing season is cheaper), and whether at all; choose how often the game stops; fast forward.
- **What can go wrong:** a dry year, a flood, a cold year, a people outgrowing its land; an answer that comes too late, floods a river, or dries the land downwind; too little mana for everyone.
- **What the player learns:** their own geography. Dry lands swing harder than wet ones; a river's year is decided upstream; cool valleys fear cold summers; a full land has no slack; early beats late.
- **Why they continue:** the people grow and spread over the land they built; each crisis is a story they had a hand in, kept in the record; mana arrives from moments in that story; the dials say whether they are doing well by everyone, not just by numbers.

What would show it wrong: players who don't notice the signs on the land until the banner; who find the stops an interruption rather than a call; who can't see what their answer did; or who are bored in the calm middle centuries. Only players can show any of these.

## Playtest record

- **Independent players: none.** No one outside the project was available.
- **A person at the keyboard: none.** I could not drive the mouse and keyboard myself. The play scene was driven by scripts: the headless flow test, and the windowed screenshot run (`society_shots.gd`), which commits the default world, calls rain on the dry plain, plays at a year a second until the first warning stops time, then answers it with the advised tool and, from a save of the same moment, ignores it.
- **What the scripts did (observation):** in the screenshot run, the first harvest came in year 1 (from the player's rain), the first warning stopped time 21 s into play at a year a second (year 22), and seven months later the answered village had 138% of a year's food against 91% when ignored. In the half hours, time stopped 23 times in 30 minutes (about once every 80 s on average), but unevenly: the first warnings came at years 1.8, 74, 175 and 335, and the rest in the last three quarters of the run.
- **What an independent agent read in the screenshots.** A separate agent, told to read no project documents, judged an earlier set of these captures as a new player. What it reported (its observations, summarised):
  - At the warning, the place was clear (the ring, the panel's "the river valley 190 km north of the homeland"), but the cause and the remedy were only in the panel's prose: a grey-tan river was the only physical sign, with no legend, and "the river's upper reaches" were not marked on the land.
  - The preview stated the cost, reach, length and expected effect, but not whether the rain would keep hunger away, and the aim point and the drier area downwind were not marked. The warning banner still covered the view while aiming.
  - The answered and ignored captures were not taken at the same time, so it could not compare them fairly; at a glance the answered one looked worse.
  - The panel contradicted itself in places: "Before: … the harvest heading for 98% of normal" against the warning's 69% (the record averaged everyone under the rain); "Nothing threatens them now" while the poorest stood at 81%; happiness at 60% in year 1; "with a year for the year ahead"; "harvest · northern spring" for a people in the southern hemisphere; "Farmers and foragers" above "0 bands of foragers".
  - Its three changes, in order: show the counterfactual plainly and remove the contradictions; put the cause and the remedy on the land; make the words readable for a first-time player.
- **What I changed after it:** the preview now says, for each group, its food ahead before and after and whether it is enough to keep hunger away; the tool's centre is marked inside its ring, and a problem answered elsewhere (a river's upper reaches) gets a second, small ring there; the banner closes while aiming; a record's "before" counts the people it answers; the panel says "No warnings now" and counts food in months up to two years; happiness starts full; the clock shows only the people's own season; the people are called farmers, foragers or both by what they are; and the answered and ignored captures are now taken at the same moment, once the harvest the warning spoke of is in. Its other points (a legend for the river colours and rings, the onboarding line's contrast, the duplicated map buttons) remain open.
- **My interpretation, not observation:**
  - The loop works mechanically: trouble is forecast from the weather, warned of in time, answerable, and the record shows what answers did.
  - The pacing is lopsided: a busy opening, a long calm middle, a dense late game. That is the biggest risk to the hypothesis.
  - The signs on the land (soil colour, river colour, settlement colour) are subtle; the banner and the ring carry most of the message.

## Tuning from the scripted runs

The first half-hour run, before tuning, stopped time 250 times in 30 minutes, and 45 of 46 warnings ended in hunger whether or not the player answered. Each change below was measured by rerunning the same half hour:

| Change | Why | Stops | Deaths from hunger, answering against watching |
| --- | --- | --- | --- |
| Before tuning | | 249 to 254 | 400,000 against 375,000 |
| A problem stops time once; no two stops within three years; growth stops at a 15% margin over what the land feeds | Populations grew until any dip meant hunger; every crisis stopped time | 26 to 33 | 216,000 against 280,000 |
| The margin applies to the land, not to labour | Growth had nearly stopped even on empty land | 30 to 31 | 218,000 against 230,000 |
| Rarer cold years (once in 60), smaller summer swings, clear skies 1.5 °C warmer | Cold years were 22 of 30 warnings, and the tools could do little about them | 36 | 208,000 against 243,000 |
| Crops lose 7 to 10% a degree in cool lands, not 24% | Villages in cool valleys swung ±20% every year and never built stores | 16 to 17 | 44,000 against 90,000 |
| Rain's drier air downwind as a share, farther away | It landed on the village it was meant to help | 16 to 17 | 50,000 against 90,000 |
| Part 2 begins at the homeland's spring; the adversarial review's fixes | The opening rain could miss the first harvest; the clock ran past self-pauses | 17 to 18 | 47,000 against 58,000 |
| The season under way warns too; warnings from 2% of everyone at risk, not 4% | 7 of 16 problems began as hunger with no warning | 23 | 19,000 against 55,000 |

The death counts swing with the start: moving Part 2's first day by part of a year changed watching's deaths from 90,000 to 58,000 with no change to the rules, so read each row against its own pair, not against the rows above.

## Performance

`tools/benchmark.ps1` at 2560 × 1440, fullscreen, vsync off, on the reference machine (Ryzen 7 7800X3D, Radeon RX 9070 XT), on the final build; the full results are in [benchmark.json](benchmark.json). Part 1's eleven segments are as in sprint 5, whose numbers are in brackets; they were measured on Dec 4, not the same day, so compare them loosely. Part 2's seven segments are new: they commit the default world and play on, so the people grow from 23,000 to about 990,000 across them.

| Segment | Average fps | 1% low fps | Worst frame | Sim tick |
| --- | --- | --- | --- | --- |
| 1 day/s | 413 (450) | 88 (102) | 13.9 ms | 16.9 ms |
| 1 month/s | 441 (497) | 92 (101) | 13.6 ms | 18.6 ms |
| 1 year/s | 437 (495) | 90 (99) | 18.5 ms | 19.0 ms |
| 10 years/s | 450 (492) | 103 (95) | 11.9 ms | 20.7 ms |
| 1,000 years/s | 440 (498) | 101 (108) | 12.4 ms | 21.4 ms |
| 1 million years/s | 443 (497) | 95 (96) | 12.7 ms | 25.9 ms |
| 1 month/s, sculpting | 433 (484) | 87 (87) | 13.9 ms | 40.9 ms |
| 1 month/s, sculpting with undo | 441 (483) | 94 (86) | 12.5 ms | 39.6 ms |
| 100,000 years/s, a volcanic age | 479 (500) | 118 (108) | 11.8 ms | 21.5 ms |
| 1 million years/s, volcanic ages | 457 (497) | 104 (95) | 10.8 ms | 28.5 ms |
| 1 month/s, comets | 452 (491) | 101 (99) | 12.2 ms | 21.4 ms |
| Part 2, a season a second, homeland | 268 | 86 | 13.3 ms | 16.1 ms |
| Part 2, a year a second, homeland | 294 | 86 | 13.4 ms | 18.0 ms |
| Part 2, 3 years a second, homeland | 271 | 85 | 13.8 ms | 15.1 ms |
| Part 2, 10 years a second, homeland | 230 | 76 | 15.7 ms | 18.5 ms |
| Part 2, 30 years a second, homeland | 192 | 69 | 19.2 ms | 18.8 ms |
| Part 2, 30 years a second, planet view | 213 | 71 | 20.0 ms | 18.6 ms |
| Part 2, a year a second, rain armed | 189 | 72 | 16.7 ms | 15.2 ms |
| Overall | 364 (489) | 80 (94) | | |

- **Every segment holds 60 fps at the 1% low,** at every society speed: the lowest is 69 fps, at 30 years a second.
- **Part 1's average is about 10% lower than sprint 5's;** its 1% lows are within a few fps either way. The globe shader gained the society's layers and rings (switched off in Part 1), which may cost something; without a same-day run of the sprint 5 build I can't separate that from day-to-day variation.
- **The first Part 2 benchmark gave 1% lows of 41 to 72 fps.** Three changes brought every segment above 60 (the decision log has the detail): the grown close-up patch is built on a worker thread, which had taken 68 to 108 ms on the main thread; the interface and the people's view follow each snapshot a frame after its textures; and texture G, the rivers' colours and the panel's words refresh at most a few times a second. A run before the adversarial review's fixes gave 61 to 90; the society view's cache, which had missed half the time, may account for the difference, though I didn't measure it alone.
- **The native tick-budget tests** pass, run alone on the final build: Part 1 at a million years a second, 22.1 ms a tick plus half of an 18.8 ms snapshot (31.5 ms against 33); Part 2 at 30 years a second with 599,000 people in 128 places, 18.3 ms plus half of a 23.1 ms snapshot with the society's view and a tool's preview (29.9 ms). Part 2's margin is thin (see "Known issues").

## Decisions for your review

Each is in the decision log with its reasoning and, where one exists, the real value.

1. **What a people is made of** (the design notes' open question, answered only for this loop): groups as the people of one 28 km cell; gathering and farming; the four rules (grow, split, move, starve); a people never dies out. **Is a group per cell the right grain, and should the first harvest still be the one door into farming?**
2. **The people's numbers:** foragers 0.25 a km² on the richest land (plus 0.2 by water), rain-fed fields 12 a km², floodplains 40 a km²; a farmer feeds 1.3 people, a forager 1.6; growth 2.5% a year (foraging 1%) when well fed, stopping at a 15% margin over what the land feeds; stores of 1.5 years for farmers and a quarter of a year for foragers, spoiling 10% a year; deaths past a 15% ration margin. **The growth is history's best rate, all the time: famine is the only check, with no disease or war. Is that the right bend for play?**
3. **The drainage:** Budyko runoff with potential evaporation `300 + 50 T`; rivers from 1.5 km³ a year; lakes that can end a river; floodplains of 3 to 25% of a river cell. On the test planet 52% of the rain on land runs off (Earth: 35%), because the climate rains more on land than Earth does.
4. **The weather:** the drier-is-more-variable rule (CV 0.4 at 200 mm, 0.15 at 1,500 mm), persistence 0.35, summer swings `0.4 + 0.8 |sin latitude|` °C, a cold year once in 60. **Are cold years now too rare, or still too common, for a cool homeland?**
5. **Warnings:** signs below 1.05 years of food ahead, warnings below 0.95 (more while a crop is failing), and also when the season under way is expected to bring rations under 95%; crises below 90% rations, only for 25 people and 2% of everyone at risk; one problem per kind within 400 km; a returning problem within 12 years continues its story. **At 2%, time stops about every 80 s in the late game. Is that a call or an interruption?**
6. **The tools:** rain 10 mana, 250 km, half a year, 240 mm at the centre (sprint 5: a year, 500 mm); clear skies 8 mana, 250 km, half a year, 70% held back, +1.5 °C. **A rule for play:** each tool moves moisture three radii downwind (rain leaves up to 20% less rain there; clear skies' held water falls there at half). **Is the downwind cost worth the confusion it can cause?**
7. **Mana:** the triggers and amounts above. Over a half hour the default world earned about 400 mana (40 rains) against 22 problems; a player who answers each warning once spends about half. **Is mana now too plentiful? A thorough player could answer most warnings twice.**
8. **Speeds and attention:** a season to 30 years a second, default a year a second; default attention "on warnings and crises", one stop per problem, none within three years.
9. **The scoreboard:** prosperity of the poorest as the worst-off place's food for the year ahead; happiness as the share of the last five years they ate their fill. **Are these the definitions you want the game to stand behind?**
10. **The record's wording and places:** places named by their land and their distance and bearing from the homeland ("the river valley 190 km north of the homeland"). No numbers a new player would need the design notes for, except percentages of normal and months of food.
11. **What the view draws that the simulation does not:** the rivers' wandering about their cell-to-cell course, the settlement marks' sizes, the field patchwork's pattern, the rings, and rivers drawn only from 4 km³ a year and only close up.
12. **At most 128 groups.** Past that the people grow denser but found no new places, so the known land stops growing (at about 600 km on the default world).
13. **Part 2 begins at the homeland's spring,** less than a year after the film ends, so the opening rain always has a whole growing season ahead. The arrival's date moves with it.
14. **Crowding is out of reach.** Growth stops at a 15% margin over what the land feeds, and a crowding problem needs the land to feed less than 105% of the people, so no run reaches it; it stays for when a land shrinks (a moved river, in sprint 7). **Should a people be able to outgrow its land again, with a weaker margin, or is famine from weather enough?**

Still open from sprints 2 to 5 (not changed this sprint):

15. Sprint 5: the milestone set; the eons' timing (is the moon's effect too small, or the shelf's too large?); where the tool users appear; life's spread; the first-harvest reward; starting mana; the plain's need (Earth's 550 mm, or the band that guarantees a wet year brings a harvest?); the homeland's starting radius; close-up terrain's generation; the film's and the homeland's presentation choices; oxygen at the commit; one "Before the age of life" slot. Sprint 6 changed the rain (above) and the speeds.
16. Sprint 4: the illustrative pace for events, whether ash and haze should cool the climate, the columns' drawn height, ash's lifetime, steam's onset, the brush mapping and the toggle keys.
17. Sprint 3: the illustrative day and year, the runaway thresholds and stages, the acts' sizes, the best-bay weight, and whether new planets should start with a moon.
18. Sprint 2: presets and difficulty, the logged distortions, the templates, True colour, the habitability bar and the climate tuning.

## Known issues and limits

- **No one has played it,** and no independent players tried it.
- **The calm middle centuries** (see the summary).
- **Most problems still end in some hunger,** answered or not; answering cuts the deaths to about a third. Early in a dry growing year, with a small village, one rain can carry it.
- **Some hunger still comes unwarned:** 1 to 2 of 22 problems in the half hour, where trouble crossed the significance line already as hunger.
- **Crowding never arises** in the final runs (decision 14).
- **The Part 2 tick budget is tight:** a tick plus half a snapshot measured 29.9 to 31.4 ms against 33 when run alone, and 33.9 ms once while the rest of the native suite ran.
- **The planet's clouds don't follow the people's weather.** A dry year shows on the ground (paler soil, thinner rivers), but the sky shows the climate's normal clouds; only the player's own rain and clear skies change the clouds.
- **Rivers are drawn only close up, and over the detailed relief,** not carved into it: close to the camera a river can cross a bump.
- **Fields and soil colour are per cell** (28 km), blended smoothly; a village's fields are a patch, not a pattern of plots around houses.
- **128 groups at most,** after which the known land stops growing.
- **Texture uploads still cost about 7 ms a snapshot** (four climate textures, as in Part 1), which sets the 1% low in both parts.
- **Developer mode** in Part 2 shows the raw cells; the society's layers are drawn only in True colour.
- **Saves from sprint 5 and earlier don't load** (save version 7), per the owner's decision on backwards compatibility.
- **The native tests' REQUIRE now stops the whole run** on failure (this build has no exceptions): one failing requirement hides the rest of the run's results until it is fixed.

## For Connie to try

1. Build a world (or take the default), press **Begin the age of life…**, watch or skip the film, and name the people.
2. Read the left panel top to bottom: the people, their three dials and what each measures, what to watch, mana and what earns it, the weather tools, and **Stop time**.
3. Press Space and watch at a year a second. Point at the dry plain with **R** and read the preview before clicking, or wait for a wet year: the first harvest teaches them to sow.
4. When time stops for a warning, read the banner and the panel, press **Show me**, and look at the land: the ring, the river, the fields, the settlement's colour. Then pick a tool, point where the advice says, read the preview, and decide.
5. Open the history (**Y**) after the problem ends: read what you did, why, what it did, and what came next.
6. Try **F** to jump to the next event, and the speeds up to 30 years a second. Try **Stop time: Never** and watch a few centuries go by.
7. Try a hard question: answer a warning late (after the harvest), or rain over a river valley in a wet year, and see what the preview and the record say.
