# Plan: answering the December 24 playtest

**Source:** [Connie's playtest report](../reviews/playtest-2026-12-24.md), findings R1 to R90. **Code read at:** `b601238`.

This plan turns the playtest into one batch of small fixes and seven sprints, worked through one item at a time. Each item has a number and the findings it answers.

The causes in [Step 0](#step-0-fix-batch) were checked in the running game or in code before they were fixed, as noted there. Nothing else here has been reproduced. "Confirmed in code" means the code does what the report describes. "Likely" and "unknown" causes need a reproduction before anyone fixes them.

## What the playtest says

The loop of acting, watching and comparing works, and so do the opening, the previews and the music. Four things get in its way:

1. **Weather, a main tool, looks and sounds bad and hides the land it falls on.**
2. **Getting to a place is hard.** Look closer, Visit, Go there, double-click and the wheel each miss in their own way.
3. **Time does not behave as the player expects.** It stops often without a clear reason, runs fast enough to make the earned 30 years less valuable, and reports results in words that contradict the numbers.
4. **The game looks weakest at the height where it is played.** Close views look great, but most play happens farther out.

## Order and status

| Step | Name | What the player gets | Why here | Status |
| --- | --- | --- | --- | --- |
| 0 | [Fix batch](#step-0-fix-batch) | The blue bars are gone; Look closer goes closer; results stop contradicting themselves | Small changes with known causes | **Done** ([#PRN](https://github.com/AeroVega/societas/pull/PRN)) |
| 1 | [Clear Instruments](#sprint-1-clear-instruments) | Visual bugs that can be reproduced from a report | Every later visual sprint uses it | Not started |
| 2 | [Weather Worth Watching](#sprint-2-weather-worth-watching) | One convincing rain, with the land still visible | The strongest criticism in the report | Not started |
| 3 | [Take Me There](#sprint-3-take-me-there) | Reliable travel to any place, and a journey worth following | The camera affects every other activity | Not started |
| 4 | [Let Time Run](#sprint-4-let-time-run) | Fewer, explained stops, and a 30-year skip worth earning | Changes pacing, so it needs its own playtest | Not started |
| 5 | [Acts That Count](#sprint-5-acts-that-count) | Honest results, passes that reshape the land, places with their own names | Builds on settled pacing | Not started |
| 6 | [The Land From Playing Height](#sprint-6-the-land-from-playing-height) | Forests, rivers and farms that hold up at regional zoom | Largest rendering job | Not started |
| 7 | [Read the World](#sprint-7-read-the-world) | Larger text, real charts, a Ledger that explains itself | Independent; can move earlier | Not started |

Steps 0 to 3 are firm. Check the order of the rest after the playtests that follow Sprints 2 and 4.

## Working through the plan

1. Start a session from current `main`. Read this plan, the findings the item names, and the [shared sprint direction](README.md#shared-direction-for-future-sprints).
2. Take the first unfinished item of the current step, in the order listed. Step 0 is one pull request. In a sprint, one item is normally one pull request; combine items only when they cannot be checked apart.
3. Confirm the cause in the running game before changing anything. If it differs from this plan, correct the plan.
4. Check the result in the game at the reported place, with matched before-and-after pictures for visual changes.
5. In the same pull request, mark the item **Done** with the pull request number and update the status table.
6. End each sprint with its "Done when" checks and a short playtest guide for Connie.

Keep what the playtest praised: the opening's perspectives and music, the local panels, previews, the act-watch-compare loop, honest caveats about cause, undo, nearest-valid recovery, and the before-and-after passage summary (R5, R6, R7, R68).

## Decisions

Connie decided these on December 24, 2026.

1. **Chronicles' fastest ordinary speed is 1 week/s,** down from 1 year/s, so that being given 30 years to skip feels like a reward. The game already has this speed. The same limit applies to "run until it shows", so no button passes time faster except the earned skip. Developer mode has no cap, so agents can playtest quickly (item 1.2). Sandbox is unchanged. Connie confirms the pace in play.

   | Top speed | 2 years (most watches) | 30 years |
   | --- | --- | --- |
   | 1 year/s (today) | 2 seconds | 30 seconds |
   | 1 season/s | 8 seconds | 2 minutes |
   | **1 week/s (decided)** | 1 min 44 s | 26 minutes |

2. **Only one 30-year skip is held at a time.**
3. **Choosing a pass highlights where it would connect people, and opening it visibly changes the terrain.**
4. **Weather comes before the camera,** as a trial. It is not drawn from high altitude and beyond.

## Step 0: Fix batch

**Done** in one pull request, [#PRN](https://github.com/AeroVega/societas/pull/PRN). The causes of 0.1 to 0.8 were reproduced on a copy of Connie's year-417 save; 0.9 and 0.10 were confirmed in code. The fixes were checked in the same save, and the wording in 0.5 and 0.10 by native tests.

| # | Fix | Status | Cause, as found in the game | What changed | Findings |
| --- | --- | --- | --- | --- | --- |
| 0.1 | Remove the blue rain bars | **Done** | Two rain systems drew at once. `_make_rain` in [region_view.gd](../../game/scripts/region_view.gd) emitted flat quads about 0.6 km wide and 22 km long; [air.gdshader](../../game/assets/shaders/air.gdshader) separately draws the fine streaks. | The first system is deleted. The fine streaks remain until item 2.2. | R1, R86, R89, R90 |
| 0.2 | Calm the farms and leaves at speed | **Done** | `_sync_season` in [society_view.gd](../../game/scripts/society_view.gd) ran crops and leaves through a full year of colour every simulated year, at any speed. | Above 1 season/s, crops, leaves and the resting fields ease to one steady look and hold it. Over farms at 1 year/s, the average change between frames 0.1 s apart fell to about a sixteenth. At 1 season/s and slower the seasons still turn as before. | R56, R58, R65 |
| 0.3 | Make Look closer go closer | **Done** | `look_at_place` in [main.gd](../../game/scripts/main.gd) kept the current height unless the camera was already far out. It also aimed at the district's centre, so going closer alone would have missed the town. | `look_closer` flies to the town's own site, 1.2 to 5 km away by its population. It never moves back out. | R20 |
| 0.4 | Make Visit aim at the town | **Done** | `open_place` in [game_shell.gd](../../game/scripts/ui/shell/game_shell.gd) flew to the centre of the district. In the save, towns stood a median 4.6 km from that centre, and up to 15.6 km. | Visit flies to the town's site (`village_site`), also from a watched change and in Carry the flame. | R78 |
| 0.5 | Stop saying "no more" when a good rose | **Done** | `judge` in [modes.cpp](../../sim/core/src/sim/modes.cpp) printed that for any gain under the 10% goal. | It says what happened: "Grain rose 9.96%, just short of the 10% goal: 10,049 a year, from 9,139." It also says when a good fell or did not change. Results already written in a save keep their old words. | R66, R77, R79 |
| 0.6 | Tell apart the two Dikims | **Done** | Carry the flame ([flame_panel.gd](../../game/scripts/ui/flame_panel.gd)) labelled groups with the region's name. In the save, 87 of 93 places shared theirs with another. | The settlement's name comes first, with the region beside it. Bands without a name, and homes now gone, still show the region. | R37, R38 |
| 0.7 | Thin the highlighted route | **Done** | Hovering or following a route drew a second, near-opaque ribbon 1.2 to 4 km wide. | The highlight and the river-move preview are lines a few pixels wide at every height. Hills still hide parts of a line, and ordinary routes keep their width (item 3.5). | R28, R84 |
| 0.8 | Name the Census and Atlas requirements | **Done** | The Ledger disabled both tabs without a reason. Opened while time was paused, it also showed no rows and left both tabs looking open. | Hovering either tab names what it needs, where to take it on and its cost. The Ledger fills when opened while paused, and loading a save with it open no longer stops partway on an error. | R44 |
| 0.9 | Make Mana agree | **Done** | The top bar rounded down; the preview's "Left after" rounded to the nearest whole number. | Mana held, or left after a cost, is always rounded down. Prices show tenths when they have them. | R17, R35 |
| 0.10 | Correct singular wording | **Done** | "1 have learned", "1 communities", "1 person-years" and similar. | One helper on each side builds a count and its noun: `counted` in [eon.cpp](../../sim/core/src/sim/eon.cpp) and `Part2Hud.count` in [part2_hud.gd](../../game/scripts/ui/part2_hud.gd). Use them for new wording. | R19, R23 |

**Done when:** each fix is checked in the game at the place it was reported, and native tests cover the result wording and plurals. Both are met.

**Photosensitivity.** The season change is a plausible cause of the farm flicker, not a proven one, and item 0.2 does not settle it: at 1 season/s the whole year still passes in four seconds. The concern stays open until item 1.8 can measure flashes.

## Sprint 1: Clear Instruments

**Goal:** a coding agent can reproduce a visual problem exactly from one report, and can playtest centuries of Chronicles without waiting at the player's pace.

Developer mode (F7) is one switch for raw hex cells, full engine ranges and timings. Turning it on to inspect a visual bug replaces the surface that has the bug.

| # | Item | Findings |
| --- | --- | --- |
| 1.1 | **Separate switches** for raw cells, engine ranges and readouts, so the normal picture can be inspected. | R71 |
| 1.2 | **Fast playtesting.** Developer mode lifts the Chronicles speed cap, up to 30 years/s, for ordinary play and "run until it shows". Add running to a chosen year, and a switch that keeps news from stopping time. The cap is enforced in the simulation (`max_speed_index` in [simulation.h](../../sim/core/include/societas/sim/simulation.h)), so lift it there. It works without raw cells or engine ranges, and shows on screen when the cap is off. | R71, decision 1 |
| 1.3 | **A view readout:** camera distance and altitude in kilometres, target latitude and longitude, heading, tilt, speed, season and graphics preset. | R71 |
| 1.4 | **Copy view and go to view.** One line of text holds the seed, year and camera pose, and works in the game and the capture tools. | R71 |
| 1.5 | **A bug bundle** on one key: screenshot, view line, save, active layers and recent events in one folder. | R4, R71 |
| 1.6 | **Layer toggles and a handoff display:** switch or tint the air pass, cloud shell, rain, tree bands, roads, trade lines and terrain tiles, and show which distance transitions are active. | R64, R70, R80 |
| 1.7 | **An event trace** recording why time stopped, what a click hit and where a flight was sent. | R61, R73 |
| 1.8 | **A flash check** on captured frames: how often large areas change brightness or colour, and by how much. | R56, R58 |
| 1.9 | **A reduced-flash option** covering impacts, lightning and fast seasons. | R9, R58 |
| 1.10 | **Baseline and causes.** Save the playtest's views for before-and-after use, then work through [Reproduce first](#reproduce-first) and record a cause or "not reproduced" for each. | R16 and that table |

**Done when:** a second agent, given only a bug bundle, lands on the same view; each visual finding has a saved view or is marked not reproduced; flashes at every player speed have been measured; and an agent can reach year 400 in Chronicles without the speed cap or news stopping it.

**Leave out:** in-game editing tools and a general console.

## Sprint 2: Weather Worth Watching

**Goal:** the player can see weather arrive, see whom it reaches, and still read the land.

**What we know**

- **The whiteout is likely by design.** Ordinary clouds are thinned near the ground, but [clouds.gdshader](../../game/assets/shaders/clouds.gdshader) returns them to full opacity under a rain the player paid for. The air pass also raises cloud cover to 100% in a storm. From above, both hide the destination.
- **The rain sound is one loop,** `rain.wav`, whose volume follows distance and cloud.

| # | Item | Findings |
| --- | --- | --- |
| 2.1 | **A clear view of the target.** Clouds open around the pointer, a selected place and anything reached by Find now. Set the maximum cover by whether settlements and rivers can still be read. | R21, R85, R90 |
| 2.2 | **One weather system** that suits each height. Close up: fine streaks tied to the scene rather than the screen, splashes, ripples and wet surfaces. From regional height: slanting shafts at the storm's edge, broken cloud and darker, wetter ground. | R1, R22, R86, R88 |
| 2.3 | **No weather from high altitude.** Rain, storm cloud and wet ground fade out smoothly as the camera climbs, and are gone from high altitude up to orbit. Set the fade heights from saved views. The planet's ordinary clouds stay, without thickening for a storm. A small map marker can show where a cast is active. | Decision 4 |
| 2.4 | **Distinct looks** for rain, clear skies, drought and the longer climate powers. | R22 |
| 2.5 | **A forecast that keeps its context.** The comparison camera shows both ends of the wind transfer with the land visible. When Send rain is opened from a trouble card, always show that community's projected effect, or say that rain will not reach it. | R21, R72 |
| 2.6 | **An honest result timeline.** After casting, say when the first food effect can appear. "+0 / -0" before then reads "not counted yet". | R21 |
| 2.7 | **New rain audio,** layered by intensity and distance, varied by surface, without an audible loop. Connie chooses from samples before it is wired in. | R87 |

**Done when:** in the saved close and regional views, the target settlement, its river and its warnings stay readable through the whole storm; a slow climb to orbit shows the weather fade without a pop or a line, and none of it from high altitude; and Connie approves the look and the sound.

**Risk:** rendering cost. Time the storm views before and after, within the [three-round limit](README.md#shared-direction-for-future-sprints).

## Sprint 3: Take Me There

**Goal:** any place the game names is one action away, and following a trade route feels like a journey.

| # | Item | Findings |
| --- | --- | --- |
| 3.1 | **The focus camera** (Connie's proposal). Select a town or a point on the land; Look closer flies to a tight, centred view; the wheel zooms about that point and keeps it in view; panning releases it; Back restores the earlier view. Region to town takes few wheel steps. | R2, R11, R52, R53, R76 |
| 3.2 | **One travel function** for Visit, Look closer, Find now and Go there. It frames the actual subject, clear of the panel and minimap. A bridge event frames and marks the bridge; a valley event frames the valley. | R60, R78 |
| 3.3 | **Double-click centres the point clicked.** Today it may fly to a nearby settlement or drop to a set height ([main.gd](../../game/scripts/main.gd), `_focus_at`). | R61 |
| 3.4 | **Panels keep their own scrolling.** Reaching the end of a panel no longer moves the map. | R11, R15 |
| 3.5 | **Trade lines that explain themselves.** Dashes mean both a contact between peoples and a closed trade route. Give active, quiet, closed and contact-only their own styles, with status and last load on the route card and in the legend. Fix the yellow line's flicker once its cause is known. | R4, R80, R81, R82, R83 |
| 3.6 | **Follow a carrier.** Today [route_follower.gd](../../game/scripts/ui/route_follower.gd) moves the camera through 3 to 10 timed stops and follows nothing. Follow one carrier closely, on foot, by wagon or by boat, from source to destination. Tie the journey to a real load: goods, amount, losses and days. The simulation tracks cargo, not individual travellers, so the traveller stands for that load and must not suggest events that did not happen. When time is paused, offer to run it or replay the last load, labelled as a replay. | R30, R32 |
| 3.7 | **People you can recognise** on roads at the closest zoom, and route quotes that match the route's goods without exact repeats. | R31, R76 |

**Done when:** from ten named places across the world, one action puts the subject in the clear part of the screen; a player who has not read this plan reaches street level at Paika without help; and Connie finds a followed journey worth watching.

## Sprint 4: Let Time Run

**Goal:** time runs until something matters, and the player knows why it stopped.

**Why it keeps stopping.** Confirmed in [news.cpp](../../sim/core/src/sim/news.cpp):

- Ordinary news can stop time once every 3 years: once every 3 seconds at 1 year/s.
- News near a place the player acted on skips that limit for 25 years, within roughly 200 km of many acts. The more the player does, the more often time stops.
- "Let time run until it shows" removes neither rule.

Slowing time makes the stops rarer per minute, but does not remove them. That matches the test at 1 season/s (R75).

| # | Item | Findings |
| --- | --- | --- |
| 4.1 | **A real "run until it shows".** Only the watched result or a crisis stops it. Milestones collect in the feed for afterwards. It runs no faster than the ordinary cap (decision 1). | R67 |
| 4.2 | **A visible reason for every stop** beside the play button, with "Continue" and "Don't stop for this again". | R73, R75 |
| 4.3 | **A slower Chronicles.** Make 1 week/s the fastest ordinary speed (decision 1) by lowering `kChroniclesTopSpeed` in [modes.h](../../sim/core/include/societas/sim/modes.h). Check older saves, the speed buttons and their messages, and anything that assumes 1 year/s. Ship it with or after 4.1 and 4.6, which let long waits run without repeated clicks. Developer mode stays uncapped. | R48, R74 |
| 4.4 | **One countdown.** The top bar and panel read the same value and update together, during watches and passages, without the panel changing height. | R14, R65 |
| 4.5 | **One clear reward state:** which act earned the 30 years, that only one skip is held (decision 2), and which acts the passage summary covers. An unspent reward does not hide a newer watch in the top bar. | R15 |
| 4.6 | **Carry the flame without repeated clicks.** Add "run to the next decision", under the same speed cap, beside the single steps, and "Goal reached: finish the watch" once the goal is passed. | R39 |

**Done when:** a two-year watch started with one click ends with one stop, unless a crisis occurs; every stop names its reason; and Connie has replayed a Chronicles session and confirmed the pace.

**Risk:** pacing affects balance. At 1 week/s, reaching year 417 takes about 6 hours without skips, and a fifteen-year watch takes 13 minutes. Developer mode removes that wait for agents, not for players, so judge the pace with the cap on and look for long stretches with nothing to do. Change speed first, play it, then adjust rewards.

## Sprint 5: Acts That Count

**Goal:** the player can trust what the game says an act did, and see it in the land.

| # | Item | Findings |
| --- | --- | --- |
| 5.1 | **Three outcomes:** met the goal, helped but fell short, no measurable change. Keep the lasting physical change separate: "The river now runs here. It has not yet improved harvests." | R29, R34, R55 |
| 5.2 | **Goals that fit the act.** See the table below. | R29, R33, R34, R51, R55 |
| 5.3 | **Baselines and thresholds before spending,** in every preview, including the trade fair and the challenge rows that start at once. Use the future tense: "A pass opened" should not appear before the click. | R13, R33, R34, R55 |
| 5.4 | **Whether an act addresses the trouble shown.** At Taidadin, say if more fish is expected to relieve crowding or only add some food. | R69 |
| 5.5 | **An immediate response to an act.** After a river move, the panel reverted for about three seconds. Show that the change is under way until it lands. | R29 |
| 5.6 | **Show where a pass matters.** While choosing, highlight ground where a pass would connect people, with the places it would link and the days saved. Remote passes stay possible, with a plain warning. | R54, decision 3 |
| 5.7 | **Passes that change the terrain.** Today a pass only changes crossing times. Opening one visibly cuts a way through the ridge; closing one visibly blocks it. The change lasts and reads from regional height. Show the first travellers through when the simulation says someone has crossed. | R54, decision 3 |
| 5.8 | **A name of its own for every place.** See below. | R37, R38, R40 |
| 5.9 | **Words that agree across views.** Show the settlement with its valley where an event could be read either way. Explain food "stored" and food "ahead". Historical counts say "in year 110", not "today". Passage summaries give the true time between act and judgement. | R18, R24, R25, R49 |

**Goals for 5.2**

| Act | Problem now | Better check |
| --- | --- | --- |
| Great Person | Always succeeds if they reach 16, and says they "teach" even when the role does not | What the role does: crossings for a bridgewright (which the Record already credits later, R57), places taught for a teacher |
| Pass | Fails after two years if nobody lives there | Journeys shortened, or travellers over a longer period |
| River move | Ignores growth under 6% | Water, harvest and people, each stated |
| Rich soil | Fails at 0 grain against 0 | Say before spending that nobody here grows grain |
| Trade fair | Reports population | Cargoes and goods brought to the fair |

**Names for 5.8.** The game already has a procedural generator ([peoples.cpp](../../sim/core/src/sim/peoples.cpp)), but each world uses at most 7 opening consonants, 4 vowels and 3 endings, and nothing checks for repeats. A copy of the generator run for this plan, using one people, gave:

| Seed | Places sharing a name, of the first 200 | Of the first 1,000 |
| --- | --- | --- |
| 1 | 4 | 139 |
| 2 | 31 | 487 |
| 5 | 10 | 110 |

Widen the sounds and give each people its own style, so related peoples sound related. Reject names already used by a living or remembered place in that world. Add meaningful forms from rivers, hills, founders and parent settlements ("New Paika").

**Done when:** no result sentence contradicts its numbers; every act shows its goal before spending; an opened pass can be found by eye from regional height; and no two living settlements share a name in a 3,000-village test world.

**Risk:** cutting a pass into the terrain could disturb rivers, roads and settlements. Settle how far the simulated heights change before building 5.7.

## Sprint 6: The Land From Playing Height

**Goal:** the regional view, where most of the game is played, looks as cared for as the close view (R50).

**What we know**

- **The forest edge is a distance limit.** On High, tree cards end about 13 km from the camera, with a 4 km fade ([scenery_view.gd](../../game/scripts/scenery_view.gd)). Beyond that, the ground shader paints the forest.
- **The line across the screen has two likely causes.** The air pass fades out between about 76 and 191 km altitude, and the cloud shell sits at about 102 km, inside that range. This fits a fault at one specific zoom level.

| # | Item | Findings |
| --- | --- | --- |
| 6.1 | **Forests that carry to the horizon:** a cheap middle layer of canopy between tree cards and painted ground, matched in colour, height and shadow, with no visible ring. Prototype and measure it before the rest of the sprint. | R2, R50, R64 |
| 6.2 | **A clean passage through the clouds,** with no hard line. | R2, R70 |
| 6.3 | **Rivers with character:** width that grows clearly downstream, tributaries that join, and less parallel spacing. Check first whether the drainage or only the drawing causes the parallel look. | R2, R26 |
| 6.4 | **Accelerated time as a designed view.** At high speed, show what changes over years: fields spreading, forest retreating, roads forming, towns growing. Seasons become a gentle tint. | R56, R59, R65 |
| 6.5 | **Bridges that make sense:** visible approaches, cleared trees and a road or track at both ends. If a bridge has no route, find out why it was built. | R62, R63 |
| 6.6 | **Exposure:** recover highlights on coasts, peaks and roofs, and lift night terrain enough to read. | R9 |
| 6.7 | **Less repetition** among trees, and Knowledge map icons for mountains and trees redrawn to match the map's style. | R11, R45 |

**Done when:** in matched views at 20, 50, 100 and 200 km, Connie prefers the new view at each height; a slow zoom from orbit to town shows no ring, line or pop; and the flash check passes at every speed the player can choose.

**Risk:** this is likely the most expensive sprint to render. Do not cut features or quality to meet a number without Connie's decision.

## Sprint 7: Read the World

**Goal:** a player can read, search and compare what the game already knows.

| # | Item | Findings |
| --- | --- | --- |
| 7.1 | **A text size setting** and a higher minimum size, applied to fine print, legends, transition controls, the first-people recap, F1 and Ledger tables. Check contrast over bright land. | R3, R8 |
| 7.2 | **Real charts.** Population and food has two plots, and [society_trend.gd](../../game/scripts/ui/society_trend.gd) ignores the pointer. Add larger plots with point values, and name the place that sets the lowest reserve. Proposed set: population, births and deaths, food made and eaten, reserves, settlements by size, trade, practices, land farmed and forest left. Compare one place or people with the world, and mark the player's acts on the timeline. | R42, R43 |
| 7.3 | **A Ledger that shows full entries.** Expand a Timeline row in place, with a separate button to visit the map. Use the empty space, strengthen sort cues, show the place in Latest place, and make counts agree or explain the difference (Pottery's 7 places and 12 villages). | R46, R47 |
| 7.4 | **Shortcuts in context:** the few that apply now, near the tool. Make F1 larger and searchable, with camera basics first. | R27 |
| 7.5 | **Voices that sound like different people.** Group identical quotes with a count, avoid repeats within a place, then write more variants for common troubles. | R23, R41 |
| 7.6 | **A smoother opening:** a progress sign, a larger Skip that ends the whole sequence, a shown speed for Faster, and no unexplained black during Straight to people. | R8, R12 |
| 7.7 | **Clearer start sites:** eligible and selected markers that do not rely on green against grey. | R10 |

**Done when:** every screen in the report reads comfortably at 1080p from a normal seat; a player can answer "when did food fall, and where?" from the charts alone; and a disabled control always says how to enable it.

## Reproduce first

These have no confirmed cause. Item 1.10 investigates them; the owning item fixes them.

| Finding | Report | Where to start | Owner |
| --- | --- | --- | --- |
| R70 | Horizontal light and dark line at one zoom | Air pass fade and cloud shell | 6.2 |
| R56, R65 | Farm flicker that remains after Step 0 | Field rebuilds at speed; measure flashes | 6.4 |
| R80 | Yellow trade line flickers | Depth against terrain at several heights and angles | 3.5 |
| R61 | Double-click flew into forest | The clicked point, what was hit and the flight target | 3.3 |
| R73 | Play button would not stay on | Event trace: click lost, or a news stop | 4.2 |
| R29, R55 | White cover on pass previews; blue, white and green flashes when a river moves | Preview overlays and terrain rebuild | 5.5 |
| R28 | Two white dashes left after a river move | Old river course marker or leftover preview | 5.5 |
| R16 | Lakes 842 then 834 and sea -9 m then -2 m after undoing a basin | The world before and after undo, with time stopped | 1.10 |
| R18 | Amane's "now: 1" against 2 communities | Whether the two counts measure the same thing | 5.9 |
| R25 | Raised granaries fell from 3 users to 0 | Whether the practice was lost, the places were, or the count differs | 5.9 |
| R62 | Isolated bridge near the year-302 event | Whether the event, the bridge and a road refer to the same crossing | 6.5 |
| R47 | Searching the Timeline for "Telaya" finds nothing | The search already covers titles and event text, so check which entries it holds | 7.3 |
| R11, R14 | Lighting bands at a panel's scroll edge; panel height flicker | Captured frames while scrolling and refreshing | 3.4, 4.4 |
| R13 | Earth-like world without a moon | Preset and moon-forming impact | 7.6 |
| R36 | Kamivi practices promise an origin that is not shown | Label against the expanded content | 5.9 |

## Playtests along the way

Connie plays for about an hour, from a new world, after Sprint 2 (weather, and whether the camera should have come first), Sprint 4 (pace) and Sprint 6 (the regional view). Include someone who has not read the design notes if possible. Update the order, status and decisions here after each one.
