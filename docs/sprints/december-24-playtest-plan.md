# Plan: answering the December 24 playtest

> **Not an active plan.** It was written for the earlier game. The direction since January 1, 2027 is in [the vision](../vision.md) and the next work in [Simulation First](simulation-first.md). Kept as evidence.

**Source:** [Connie's playtest report](../reviews/playtest-2026-12-24.md), findings R1 to R90. **Code read at:** `b601238`.

This plan turns the playtest into one batch of small fixes and seven sprints, worked through one item at a time. Each item has a number and the findings it answers.

The causes in [Step 0](#step-0-fix-batch) were checked in the running game or in code before they were fixed, as noted there. Sprint 1 then looked for the causes under [Reproduce first](#reproduce-first), which says what was found. Nothing else here has been reproduced. "Confirmed in code" means the code does what the report describes. "Likely" and "unknown" causes need a reproduction before anyone fixes them.

## What the playtest says

The loop of acting, watching and comparing works, and so do the opening, the previews and the music. Four things get in its way:

1. **Weather, a main tool, looks and sounds bad and hides the land it falls on.**
2. **Getting to a place is hard.** Look closer, Visit, Go there, double-click and the wheel each miss in their own way.
3. **Time does not behave as the player expects.** It stops often without a clear reason, runs fast enough to make the earned 30 years less valuable, and reports results in words that contradict the numbers.
4. **The game looks weakest at the height where it is played.** Close views look great, but most play happens farther out.

## Order and status

| Step | Name | What the player gets | Why here | Status |
| --- | --- | --- | --- | --- |
| 0 | [Fix batch](#step-0-fix-batch) | The blue bars are gone; Look closer goes closer; results stop contradicting themselves | Small changes with known causes | **Done** ([#100](https://github.com/AeroVega/societas/pull/100)) |
| 1 | [Clear Instruments](#sprint-1-clear-instruments) | Visual bugs that can be reproduced from a report | Every later visual sprint uses it | **Done** ([#102](https://github.com/AeroVega/societas/pull/102)) |
| 2 | [Weather Worth Watching](#sprint-2-weather-worth-watching) | One convincing rain, with the land still visible | The strongest criticism in the report | **Done** ([#105](https://github.com/AeroVega/societas/pull/105)) |
| 3 | [Take Me There](#sprint-3-take-me-there) | Reliable travel to any place, and a journey worth following | The camera affects every other activity | **Done** ([#106](https://github.com/AeroVega/societas/pull/106)) |
| 4 | [Let Time Run](#sprint-4-let-time-run) | Fewer, explained stops, and a 30-year skip worth earning | Changes pacing, so it needs its own playtest | **Done** ([#104](https://github.com/AeroVega/societas/pull/104)); Connie has yet to confirm the pace |
| 5 | [Acts That Count](#sprint-5-acts-that-count) | Honest results, passes that reshape the land, places with their own names | Builds on settled pacing | **Done** ([#111](https://github.com/AeroVega/societas/pull/111)); Connie has yet to play it |
| 6 | [The Land From Playing Height](#sprint-6-the-land-from-playing-height) | Forests, rivers and farms that hold up at regional zoom | Largest rendering job | **Done** ([#115](https://github.com/AeroVega/societas/pull/115)); Connie has yet to play it |
| 7 | [Read the World](#sprint-7-read-the-world) | Larger text, real charts, a Ledger that explains itself | Independent; can move earlier | **Done** ([#109](https://github.com/AeroVega/societas/pull/109)); Connie has yet to check readability and charts |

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
   | 1 year/s (before Sprint 4) | 2 seconds | 30 seconds |
   | 1 season/s | 8 seconds | 2 minutes |
   | **1 week/s (decided)** | 1 min 44 s | 26 minutes |

2. **Only one 30-year skip is held at a time.**
3. **Choosing a pass highlights where it would connect people, and opening it visibly changes the terrain.**
4. **Weather comes before the camera,** as a trial. It is not drawn from high altitude and beyond.

## Step 0: Fix batch

**Done** in one pull request, [#100](https://github.com/AeroVega/societas/pull/100). The causes of 0.1 to 0.8 were reproduced on a copy of Connie's year-417 save; 0.9 and 0.10 were confirmed in code. The fixes were checked in the same save, and the wording in 0.5 and 0.10 by native tests.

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

**Photosensitivity.** The season change is a plausible cause of the farm flicker, not a proven one, and item 0.2 does not settle it: at 1 season/s the whole year still passes in four seconds. Item 1.8 has since [measured it](#sprint-1-clear-instruments): farms pass at every speed, on one computer and in two views.

## Sprint 1: Clear Instruments

**Done** in one pull request, [#102](https://github.com/AeroVega/societas/pull/102): the instruments share one panel, one view line and one trace, and finding the causes (1.10) was the test of the rest. How to use them is in the [development guide](../development-guide.md#playtest-instruments).

**Goal:** a coding agent can reproduce a visual problem exactly from one report, and can playtest centuries of Chronicles without waiting at the player's pace.

Developer mode (F7) used to be one switch for raw hex cells, full engine ranges and timings, so turning it on to inspect a visual bug replaced the surface that had the bug. It now opens a panel over the ordinary picture.

| # | Item | Status | What it does now | Findings |
| --- | --- | --- | --- | --- |
| 1.1 | **Separate switches** | **Done** | Raw cells, engine ranges and the readout are three switches in the panel. The first two start off. | R71 |
| 1.2 | **Fast playtesting** | **Done** | Developer mode lifts the Chronicles cap to 30 years/s, runs to a chosen year, and can keep news from stopping time. All three are commands to the simulation, and a chip on the screen says when one holds. They are not saved with the world. | R71, decision 1 |
| 1.3 | **A view readout** | **Done** | Distance, altitude, latitude, longitude, heading, tilt, speed, season and graphics preset. | R71 |
| 1.4 | **Copy view and go to view** | **Done** | Ctrl+F11 copies one line with the seed, year, camera pose, map, light and clouds. The panel, the capture tools and the flash check all take it. | R71 |
| 1.5 | **A bug bundle** | **Done** | F11, in or out of developer mode, writes a folder with the picture, view line, save, settings, layers and recent events, and copies its path. `tools/open-bundle.ps1` opens it. | R4, R71 |
| 1.6 | **Layer toggles and a handoff display** | **Done** | 21 parts of the picture can be taken away one at a time. A list shows each distance transition and how far through it the view is. | R64, R70, R80 |
| 1.7 | **An event trace** | **Done** | Records why time stopped and which news did it, what a click hit, and where a flight was sent and by which code. | R61, R73 |
| 1.8 | **A flash check** | **Done** | `tools/flash-check.ps1` records every frame of a saved view at each speed, and measures how often and how strongly any region flashes against the limit of three a second (WCAG 2.3.1). | R56, R58 |
| 1.9 | **A reduced-flash option** | **Done** | **Options > Reduce flashes** dims impacts, a moon's making and the opening's collisions to about an eighth, leaves out lightning, and holds the seasons steady above 1 week/s. | R9, R58 |
| 1.10 | **Baseline and causes** | **Done** | The views are in [playtest-december-24-views.json](../../tools/playtest-december-24-views.json). The causes are under [Reproduce first](#reproduce-first). | R16 and that table |

**What the flash check found** (a Radeon RX 9070 XT at 1280 x 720, 30 to 60 frames a second). A flash is a swing of a tenth of full white and back; the limit is three in any second. The check also counts many small sparks as if they flashed together, so it is stricter than the rule. It finds likely trouble and does not prove a picture safe.

| View | Most flashes a second, over all ten speeds | Largest swing in brightness | Result |
| --- | --- | --- | --- |
| Farms from 6 km | 0.5, at 1 season/s | 10%, at 1 season/s | Pass at every speed |
| Farms from 60 km | 0 | 5%, at 1 season/s | Pass at every speed |
| The homeland from 400 km | 1.5, at 1 year/s | 15%, at 1 season/s to 3 years/s | Pass at every speed |
| The whole planet | 1.5, at 1 year/s | 23%, at 3 years/s | Pass at every speed |
| A great impact | 1 | 79%; 31% with Reduce flashes | Pass |
| Lightning | 1; 0.5 with Reduce flashes | 23%; 8% with Reduce flashes | Pass |
| **Making a moon** | **7**; 3 with Reduce flashes | 55%; 44% with Reduce flashes | **Over the limit;** at the limit with Reduce flashes |

**Decided: making a moon keeps its full light by default.** The glowing crust of the incoming body and thousands of sparks crossing the globe flicker over two thirds of a field of view for about three seconds. Reduce flashes now calms both. Connie decided on December 24 not to calm it for everyone, so without the option it stays over the limit, and the flash check is expected to fail there.

**Done when:** a second agent, given only a bug bundle, lands on the same view; each visual finding has a saved view or is marked not reproduced; flashes at every player speed have been measured; and an agent can reach year 400 in Chronicles without the speed cap or news stopping it.

- **Same view:** met by the tool, in a separate run of the game given only the bundle. The two pictures matched except for the pointer's tip and the small map's ring. No second agent has tried it yet.
- **Saved views:** met for the visual findings. R11's bands of light are marked not reproduced, with the view where they were looked for.
- **Flashes measured:** met, above.
- **Year 400:** met. From a copy of the playtest's own first save, one order ran to year 400 in 13 seconds, with no player acts and three small bands on the land. A populous world is slower: it runs as fast as the simulation can.

**Left out:** in-game editing tools and a general console.

### Playtest guide for Connie

About ten minutes, in your year-417 world.

1. **Report something.** Go to any view you dislike and press **F11**. A line at the top right gives the folder, and its path is copied. Paste that path into a message to an agent; that is the whole report.
2. **Copy a view.** Press **Ctrl+F11** and paste the line into a note. Fly away, press **F7**, and choose **Go to copied view**.
3. **See what draws a problem.** In the same panel, open **Show: Layers** and turn off **Trade lines** near Taidadin, then **Cloud shell** from about 230 km up.
4. **Run ahead.** Set a year and choose **Run to it**. The amber line says what is being held. Turn developer mode off with F7 to have the normal Chronicles cap and news stops back.
5. **Reduce flashes.** Turn on **Options > Reduce flashes** and play a year at 1 season/s. Say whether the still seasons are calmer, or too still.

**Worth telling us:** whether F11 is a key you would think to press, and whether the panel covers anything you need.

## Sprint 2: Weather Worth Watching

**Goal:** the player can see weather arrive, see whom it reaches, and still read the land.

**Done** in one pull request, [#105](https://github.com/AeroVega/societas/pull/105). Connie approved the look and the rain mix on December 24.

**What caused it,** reproduced with a rain cast over a copy of the year-417 save:

- **The whiteout from 180 to 600 km** had two parts. The simulation raised its cloud map to full cover under a cast, and [clouds.gdshader](../../game/assets/shaders/clouds.gdshader) then drew that cloud at full strength near the ground.
- **The grey wall from 20 to 100 km** came from the air pass. It treated a storm as a mood of the whole view, with haze and rain painted on the screen, so a storm had no edge and no place.
- **The rain sound was one 9-second loop,** `rain.wav`.

| # | Item | Status | What it does now | Findings |
| --- | --- | --- | --- | --- |
| 2.1 | **A clear view of the target** | **Done** | Cloud and shafts open round the middle of the view (where Find now lands), the pointer, and a place whose page is open. Rain clouds have gaps between them, and only the monsoon covers the whole sky. | R21, R85, R90 |
| 2.2 | **One weather system** | **Done** | A cast has a place and a ragged edge. Close up, streaks fall through the scene ([rain_view.gd](../../game/scripts/rain_view.gd)), ground darkens and shines, pools form, and drops leave bright rings in water and pools. There are no separate splash sprites. From regional height: shafts, broken slate cloud and darker ground. | R1, R22, R86, R88 |
| 2.3 | **No weather from high altitude** | **Done** | Everything a cast draws fades between 26 and 60 km up (`AirView.WEATHER_KM`), its sound too. The planet's own clouds no longer thicken for a cast. A map marker fades in instead, with the weather's name and the time left. | Decision 4 |
| 2.4 | **Distinct looks** | **Done** | Each of the nine weather powers, the drier or wetter air downwind, and drought has its own cloud, rain, dust, mist and light (`AirView.LOOKS`). | R22 |
| 2.5 | **A forecast that keeps its context** | **Done** | The clouds thin while a forecast is held, so both ends show their land. Opened for a community, the forecast lists that community first, or says "The rain will not reach Didain." | R21, R72 |
| 2.6 | **An honest result timeline** | **Done** | "Food production: not counted yet. The first effect can show when the harvest season ends, in 2 months (year 417)." The simulation works out the date: food is counted as a season ends, and farmers' food not in the lean season. | R21 |
| 2.7 | **New rain audio** | **Done** | Connie's approved mix, in 17 loops of different lengths that the game lays over each other ([rain_sound.gd](../../game/scripts/rain_sound.gd), made by [rain.py](../../tools/rain.py)). It follows the rain that is drawn: how hard it falls, and what is under the middle of the view (leaves, fields, water, roofs). Hard rain brings a low whistling wind. From 3 to 14 km away the drops give way to a far roar, which goes with the weather between 26 and 60 km. | R87 |

**Rendering cost:** no clear change, so no optimisation round was used. Milliseconds of GPU time a frame, before and after, from the same storm save (Radeon RX 9070 XT, High, 1920 x 1080):

| View | Before | After |
| --- | --- | --- |
| Town from 200 m (two runs each) | 31.9, 29.1 | 21.9, 30.3 |
| Town from 1 km (four runs each) | 26.8, 21.5, 26.7, 33.1 | 27.1, 31.7, 31.4, 25.3 |
| Town from 6 km (two runs each) | 14.2, 14.0 | 14.3, 11.6 |
| Region from 20 km | 14.7 | 10.5 |
| Region from 45 km | 12.5 | 12.5 |
| Region from 100 to 600 km | 8.4 to 5.7 | 8.1 to 5.7 |
| Storm's edge from 30 and 12 km | 11.3, 10.0 | 9.0, 10.2 |

Other work was running on the computer, and runs of one view differ by up to 12 ms, so a small cost close to the ground could be hidden.

**Done when:** in the saved close and regional views, the target settlement, its river and its warnings stay readable through the whole storm; a slow climb to orbit shows the weather fade without a pop or a line, and none of it from high altitude; and Connie approves the look and the sound.

- **Readable storm:** met in the [saved views](../../tools/weather-views.json). The view from 20 km was also checked at three times in one storm.
- **The climb:** met in still pictures at nine distances from 20 to 82 km, against the same views with no cast. The storm's difference falls steadily to under 0.1% of full white by 68 km. A moving climb from 4 to 700 km was then filmed; the sampled frames show no jump or line.
- **Found while filming, not fixed:** a fast climb flickers between about 60 and 150 km as bright broken cloud sweeps past. Climbing from 1.2 to 700 km in 15 seconds reaches 4 to 4.5 flashes a second by the flash check, whose limit is 3. It does so with no weather cast too (4.5, against 4.0 in the storm), so it comes from the ordinary cloud. Over 30 seconds from 4 km it passes.
- **Connie approves:** met, for both look and sound.

**Known limits**

- Only one cast or drought is drawn with an edge at a time: the nearest, with the player's own first.
- The drought look was checked only through the dry decade, which is nearly the same. The one drought found had rain over it.
- The opening round the pointer uses the same code as the one round a selected place, but has no saved picture.

### Playtest guide for Connie

About ten minutes, in your year-417 world.

1. **Cast rain** near Taidadin and stay close. Say whether it looks like rain, and whether the ground looks wet.
2. **Climb slowly** to orbit. The storm should thin and go, and a small marker should take its place.
3. **Move the pointer** over the storm from about 20 km up, then open a town's page. The cloud should clear round each.
4. **Open a place in a drought,** choose **Send rain**, and aim near it and then far away. The first line should always be about that place.
5. **Read the result** straight after casting. It should say when to look, not "+0 / -0".
6. **Try Clear skies, Sea mist and a monsoon.** Say whether you could tell them apart without the label.
7. **Listen to the rain** over a town, a river, woods and fields, then climb. Say whether each sounds like what is under you, and whether it sits well under the music.

**Worth telling us:** whether the weather fades out too low or too high, and whether the marker is enough from far away.

## Sprint 3: Take Me There

**Goal:** any place the game names is one action away, and following a trade route feels like a journey.

**Done** in one pull request, [#106](https://github.com/AeroVega/societas/pull/106), because every item uses the same camera. The causes were checked first on a copy of Connie's year-417 save, and the results at the same places. Connie has not played it yet: see [what is left for them](#sprint-3-playtest-guide).

| # | Item | Status | Cause, as found in the game | What changed | Findings |
| --- | --- | --- | --- | --- | --- |
| 3.1 | **The focus camera** (Connie's proposal) | **Done** | The wheel zoomed toward the ground under the pointer. With the pointer 110 pixels off Paika, eight steps moved the town 180 pixels aside. | After Visit, Look closer or Go there the view holds the place: the wheel zooms about it and turning goes round it, wherever the pointer is. Dragging the land lets go. Look closer has two steps, the whole town and then "Down to the streets" (320 m). Eight wheel steps now go from Look closer to the lowest view, and the town moves less than 2 pixels. The Back button reads "Your earlier view" and restores it first. Open land can be looked at closer too. | R2, R11, R52, R53, R76 |
| 3.2 | **One travel function** | **Done** | Visit stayed 319 km up, where a town is a dot. Go there and the news each framed only a point, and the panel's share of the screen was made up for by aiming beside the place. | [travel.gd](../../game/scripts/travel.gd) takes the player to a town, a bridge, a valley, open land or a record entry. The place stands in the middle of the land left between the left-hand panels and the workspace. A town is seen from 3 to 7 km by its size, a bridge from 700 m, a valley from 45 km. What has no symbol of its own is ringed and named. | R60, R78 |
| 3.3 | **Double-click centres the point clicked** | **Done** | As found in Sprint 1 (R61). | The very point clicked comes to the middle at the same height, whatever stands there. | R61 |
| 3.4 | **Panels keep their own scrolling** | **Done** | At the end of a panel's scroll the wheel passed to the map: 40 steps took the camera from 1 to 416 km. | A wheel turned over any panel stays with the panel. | R11, R15 |
| 3.5 | **Trade lines that explain themselves** | **Done** | The flicker was the ground hiding the line (R80). A closed line could also be drawn between two towns that still trade: in the save, 12 of 109 pairs with a closed way traded by another. That explains a broken line whose card reported a current load (R82). | Active is a full line, quiet is thin and faint, closed is broken, and peoples who have only met are joined by dots. The Trade legend shows all four. The route card says how the way stands, why it closed and what its last load was. A closed way is not drawn between towns that still trade. Lines keep a readable width at every height and no longer break over rises. Hills in front still hide them. | R4, R80, R81, R82, R83 |
| 3.6 | **Follow a carrier** | **Done** | As planned: the camera stopped 3 to 10 times and followed nothing. | [route_follower.gd](../../game/scripts/ui/route_follower.gd) follows a pack train or a cart with its people, a skiff or a sailing boat through the middle of the view, for about a minute. The view is low where the load sets out, changes to water, passes a village, bridge or ferry, and comes in. The card gives the goods, sent, lost, arrived, and the day. All of it is the route's last recorded load, and it is labelled as a replay. When time is paused, "Run time and follow" lets it run and goes with the next load, which is counted at the season's end. | R30, R32 |
| 3.7 | **People you can recognise**, and quotes about the route | **Done** | Carts and pack trains had no people. A route's quotes were the ends' latest words on any subject. | Two people walk with each cart and pack train within 4 km of the camera. Quotes are about trade or a good the route carries, and none repeats. Pack trains also no longer turn into carts after a visit to orbit. | R31, R76 |

**Done when:**

| Check | Result |
| --- | --- |
| From ten named places across the world, one action puts the subject in the clear part of the screen | **Met.** Tried at Paika, Taidadin, Keika, Kaveikeim, Pitan and Vividan, two Record entries, a bridge and a stretch of open land, on a 1280 by 720 window. Each stood at (604, 360), in the middle of the land left clear. |
| A player who has not read this plan reaches street level at Paika without help | **Needs a player.** The way there is a click on Paika and two presses of one button. |
| Connie finds a followed journey worth watching | **Needs Connie.** |

**Known limits:**

- A load leaves and enters a town in a straight line, and the drawn road ends at a street corner, so it can walk up to a few tens of metres beside the road there.
- A carrier is drawn larger than life, and larger again from high up, or it could not be seen.
- A route the map no longer draws (closed more than ten years ago, or replaced) is replayed from district to district.
- The save's Record no longer holds a bridge's entry. The framing was checked on three of its six bridges, but not by pressing Go there on such an entry.
- The way through a bridge follows the route's own line. Roads that miss their bridge are item 6.5.

### Sprint 3 playtest guide

About 15 minutes, on the year-417 save.

1. Click Paika, then **Look closer**, then **Down to the streets**. Turn the wheel both ways with the pointer away from the town. Press **Your earlier view**.
2. Open the Record and press **Go there** on a few entries. Is the thing it names in the middle, and marked?
3. Double-click a field, a wood and a town's name. Each should come to the middle at the same height.
4. Scroll a panel to its end and keep going. The land should not move.
5. Turn on the Trade layer. Can you tell an active, a quiet and a closed line apart without the legend?
6. Click the line between Vikain and Vakish and press **Replay the last load**. It goes overland and then by sea. Is it worth watching to the end? Is a minute too long?
7. Pause, open another route and press **Run time and follow**. Is it clear what you are waiting for?

## Sprint 4: Let Time Run

**Done** in one pull request, [#104](https://github.com/AeroVega/societas/pull/104), except that Connie has yet to confirm the pace. The items share one clock, one line of words and one countdown, so they could not be checked apart.

**Goal:** time runs until something matters, and the player knows why it stopped.

**Why it kept stopping.** Confirmed in [news.cpp](../../sim/core/src/sim/news.cpp):

- Ordinary news could stop time once every 3 years: once every 3 seconds at 1 year/s.
- News near a place the player acted on skipped that limit for 25 years, within roughly 200 km of many acts. The more the player did, the more often time stopped.
- "Let time run until it shows" removed neither rule. Only the interface knew about the wait, so the simulation went on stopping for news. In a first-year world, one click on a two-year watch stopped at 1.76 years for "A permanent village at the river valley of the homeland", before the result.

The first version of this sprint changed only the runs below and left ordinary time and the instant season steps alone. The owner rejected both on December 24, so items 4.7 and 4.8 were added.

| # | Item | Status | What it does now | Findings |
| --- | --- | --- | --- | --- |
| 4.1 | **A real "run until it shows"** | **Done** | The simulation knows what it is running to (`RunUntil` in [society.h](../../sim/core/include/societas/sim/society.h)). Only the next watched result or a crisis stops it; milestones wait in the news. A crisis is hunger, war, a raid or an upheaval that strikes a followed place, comes from the player's own act, or is large enough for the bell's setting. Pausing, changing speed and saving keep the run. | R67 |
| 4.2 | **A visible reason for every stop** | **Done** | A line under the play button says why time stopped, or what it is running to ([time_note.gd](../../game/scripts/ui/shell/time_note.gd)). It offers **Continue** and, after news, **Don't stop for this again**, which the bell undoes. The player's own pause shows no line. | R73, R75 |
| 4.3 | **A slower Chronicles** | **Done** | `kChroniclesTopSpeed` is 1 week/s. An older save stored at a faster speed opens at 1 week/s. The speed buttons, the mode choice and the messages say so. Developer mode stays uncapped, and Sandbox is unchanged. | R48, R74 |
| 4.4 | **One countdown** | **Done** | The top bar, the panel and the line below them read the same watch and change together, in watches and passages. The panel no longer rebuilds each season or jumps in height. | R14, R65 |
| 4.5 | **One clear reward state** | **Done** | The panel names the act that earned the 30 years and says only one skip is held. The top bar reads "30 years ready · 2 seasons left", so a newer watch still shows. The passage summary opens with the act that earned the years and lists the others judged meanwhile. | R15 |
| 4.6 | **Carry the flame without repeated clicks** | **Done** | **Run to the next decision** stops when a new band leaves, when the flame can be passed on again, when trouble threatens one of the family's homes, or when the watch ends. Once the goal is met the panel says "Goal reached: finish the watch", and the run goes to the end. | R39 |
| 4.7 | **Ordinary time stops only for what matters** | **Done** | At the bell's default setting, time stops for a crisis that is large, followed or touches something the player is waiting on; for a warning of one at such a place; for an act of the player's that held; and for the first harvest. Milestones wait in the news, even near an old act or among a followed people. The bell can still turn any kind on. | R73, R75 |
| 4.8 | **No way round the speed limit** | **Done** | **Next season** now lets the season run at the clock's own speed, then stops. **Up to a year** is gone; **Run to the next decision** replaces it. The simulation refuses to pass a season at once in Chronicles, so no button can. | R48 |

**Before and after**, one click on "run until it shows" for a two-year watch in a first-year world at 1920 x 1080. Both builds ran at 1 year/s with the cap off:

| | Before | After |
| --- | --- | --- |
| What stopped it | A village founding, at 1.76 years | The watched result |
| Frames in which the bar and the panel disagreed | 75 of 90 | 1 of 108 |
| Panel height, in pixels | 394, then 1,000 for 3 frames, then 388 | 394, then 388 |

**Ordinary time, before and after**, 30 years at 1 year/s with the bell's default setting:

| | Before | After |
| --- | --- | --- |
| A new world, after one act | 3 stops: a permanent village, the first harvest, pottery | 1 stop: the first harvest |
| The year-417 world, after one act | 4 stops: two of the player's rains that held, terracing, a city | 3 stops: the player's three rains that held |

**Done when:** a two-year watch started with one click ends with one stop, unless a crisis occurs; every stop names its reason; and Connie has replayed a Chronicles session and confirmed the pace.

- **One stop:** met, in the game and in a native test at the real 1 week/s with the bell set to stop for everything.
- **Every stop names its reason:** met for results, news, the flame, a passage, single steps, a playtest year, and the panels that pause time.
- **The pace:** waiting for Connie. The guide is below.

**Known limits**

- With several watches open, a run stops at the next result, whichever watch it is. The line names it. In the year-417 save, three older rains show before a new act does.
- With fewer stops, long stretches may have nothing to do. The pace playtest should look for them.
- An act that does not hold stops time only in a run; in ordinary time its result waits in Generations.
- In the game, the flame was carried only by a family that never split, so its run went straight to the end of the watch. A native test covers the stops for a new band and for passing the flame on.

**Risk:** pacing affects balance. At 1 week/s, reaching year 417 takes about 6 hours without skips, and a fifteen-year watch takes 13 minutes. Developer mode removes that wait for agents, not for players, so judge the pace with the cap on and look for long stretches with nothing to do. Change speed first, play it, then adjust rewards.

### Playtest guide for Connie

About half an hour in Chronicles, with developer mode **off** (F7) so that the cap holds.

1. **Make one change and wait.** In a new world, plant a forest or enrich the soil at your people's home, then choose **Let time run until it shows**. It takes under two minutes. Say whether that is a pleasant wait, too long, or empty.
2. **Read the stops.** Let ordinary time run for ten minutes. Each time it stops, read the line under the play button. Note any stop you did not want, and anything in the news that should have stopped it.
3. **Hold a skip.** Once a change earns 30 years, don't take them yet. Make another change, and check that the top bar shows both. Then take the years, and read how the summary begins.
4. **Carry the flame.** Light it and use **Run to the next decision** to go from choice to choice. The whole 25 years takes about 22 minutes at this speed, so stop when you have a view.
5. **Open your year-417 world.** It should run no faster than 1 week/s.

**Worth telling us:** whether 30 years now feels worth earning; where you had nothing to do; whether ordinary time now stops too often or too rarely; and whether **Next season**, about 13 seconds, is still worth pressing.

## Sprint 5: Acts That Count

**Goal:** the player can trust what the game says an act did, and see it in the land.

**Done** in one pull request, [#111](https://github.com/AeroVega/societas/pull/111). The items share one goal, one save version (56) and one preview, so they could not be checked apart. Checked on a copy of Connie's year-417 save and by native tests. Connie has not played it yet: see [the guide below](#sprint-5-playtest-guide).

| # | Item | Status | Cause, as found | What it does now | Findings |
| --- | --- | --- | --- | --- | --- |
| 5.1 | **Outcomes that match the numbers** | **Done** | An act either held or "did not hold". A river that grew a place from 1,880 to 1,970 people was told as "nothing changed", because the goal was 6%. | A judged act met its goal, helped but fell short, or changed nothing that can be measured. A fourth, "did not meet its goal", is kept for a loss, so that a shrinking place is not called unchanged. What lasts whatever the verdict ("The river runs here now") has its own line. | R29, R34, R55 |
| 5.2 | **Goals that fit the act** | **Done** | Several acts were judged by whether the place stood or traded. | The goals are in [goals.cpp](../../sim/core/src/sim/goals.cpp): see the table below. | R29, R33, R34, R51, R55 |
| 5.3 | **Baselines and thresholds before spending** | **Done** | The goal was written only after the act was paid for. | Every followed act shows **What the game will look for**, with the numbers now and the numbers it asks, and is then judged by that same goal. The trade fair and the peace council show theirs. A promise takes two steps: the first shows where it stands today. Previews use the future tense. | R13, R33, R34, R55 |
| 5.4 | **Whether an act addresses the trouble** | **Done** | Nothing linked the act to the place's trouble. | At a place in trouble, the preview says whether what the act adds could cover what is missing or only part of it. It also says when an act cannot meet its goal, such as richer soil where nobody grows grain. | R69 |
| 5.5 | **An immediate response** | **Done** | A river move threw away every terrain tile and rebuilt them together. The preview ring was opaque white and at least 4 km wide. The old bed was a cream strip 3 km wide. | A line says the change is under way until the land shows it. Only the tiles that changed are drawn again, and the old ones stay on screen until then. The ring is a few pixels wide at every height. The old bed follows the river's own bends as dark gravel, a little wider than its water was. | R28, R29, R55 |
| 5.6 | **Where a pass matters** | **Done** | Only the point under the pointer was tested. | With the tool in hand, green loops mark where a pass would shorten a way, each with the two places it links and the days before and after. The panel lists them with **Go there**. A remote pass can still be opened, with a plain warning. | R54, decision 3 |
| 5.7 | **Passes that change the terrain** | **Done** | A pass changed only the days to cross. | Opening cuts a way through the ridge. Closing brings a slope down into it. Both last and are saved, and passes in older saves are cut when they load. The first goods carried through are reported, with what they were and between whom. | R54, decision 3 |
| 5.8 | **A name of its own for every place** | **Done** | Nothing checked for repeats. | See below. | R37, R38, R40 |
| 5.9 | **Words that agree across views** | **Done** | See below. | See below. | R16, R18, R24, R25, R36, R49 |

**What each act is judged by (5.2)**

| Act | Goal |
| --- | --- |
| Great Person | What the role does: a bridge within reach for a bridgewright, sailing the open sea for a pilot, the lesson reaching a community without it for a teacher |
| Pass | Goods carried through it within ten years. If none are, the days it saves count as help that fell short |
| River move | Water, harvest and people, each stated with its own change |
| Rich soil | More grain, with a warning beforehand where none is grown |
| Trade fair | Cargoes brought to the fair. If too few come, the Acumen is returned |

**The simulated heights do not change (5.7's risk).** A pass reshapes only the finer ground that is drawn, so the climate, the rivers and the days to cross are worked out exactly as before; a pass keeps its own effect on those days. The cut keeps clear of homes and narrows at rivers. [passes.cpp](../../sim/core/src/sim/passes.cpp) holds this and the search for places, which takes about 65 ms when the tool is taken up in the year-417 world.

**Names (5.8).** Each people has its own style of sounds, close to its parent people's. A name used by any living or remembered place is never given again. Some names have a meaning: "New Paika" for a daughter village, "Paika Ford" on a river. In a test world of 3,000 villages all 3,000 names differ ([names.cpp](../../sim/core/src/sim/names.cpp)). A place that already had a name in an older save keeps it, unless another place had the same one.

**Words (5.9)**

| Finding | Now |
| --- | --- |
| R49, the panel says Taidadin and the Record "the river valley of Dikim" | New Record entries name the settlement, and their text adds its valley: "Taidadin in the river valley of Dikim". |
| R24, food stored and food ahead | A place says both: "They have food for 21 months ahead. 8 months of it is in their stores now. The rest is what they expect to harvest." |
| R25, "today" in the Record | "In year 110, 3 communities used the practice." The Record also tells that a practice has fallen out of use, and why, below 20% use instead of 12%. |
| R18, Amane's two counts, and "two years after you acted" | The Record gives both counts: communities taught in all, and those using the practice that year. A result says when it was judged and how long after the act. |
| R16, lakes and sea after an undo | The Water page says that the first change in a chapter lets the climate settle, and that undo gives back the land and not the readings from before. |
| R36, where a practice came from | "They worked it out themselves. In use since year 55." |

**Before and after**, the same river move on the year-417 save at 1600 x 900:

| | Before | After |
| --- | --- | --- |
| Longest stop | 2.4 s | 0.17 to 0.23 s |
| Terrain tiles left on screen during it | none, with a frame of bare globe | all 261 |
| Tiles built | 314 | 86 |
| The panel and Mana follow the click after | about 3 s | 0.3 to 0.6 s |

**Done when:**

| Check | Result |
| --- | --- |
| No result sentence contradicts its numbers | **Met for new results,** by native tests on the reported numbers. A result already written in a save keeps its old words. |
| Every act shows its goal before spending | **Met.** A native test compares the goal shown with the goal followed. |
| An opened pass can be found by eye from regional height | **Met** at 90 to 300 km. At 600 km it is faint. |
| No two living settlements share a name in a 3,000-village test world | **Met,** by a native test. |

**Known limits**

- Regions, volcanoes and people's own names still come from the old generator and can repeat.
- Where a river runs through a pass, the cut stops at its banks, so it reads as two cuts facing each other across the valley.
- On the year-417 save five passes were opened at suggested places and followed for ten years. One carried goods within the year. The other four shortened a way by two to three days, but nobody traded along it.
- A pass is named after its district, which is often "the river valley of" somewhere, even in high ground.

### Sprint 5 playtest guide

About twenty minutes on your year-417 save.

1. **Move a river.** Read what the game will look for before you click. After the click, say whether the wait is clear and whether anything flashed.
2. **Take up the pass tool** and look at the coast from about 500 km. Pick a green loop, read the days saved, and open it. Then go up until you can no longer find the cut.
3. **Close the same pass,** and say whether it looks blocked.
4. **Read a result.** In Generations, open an act that was judged after today. Say whether the verdict, the numbers and the line on what lasts agree.
5. **Open a place in trouble,** such as Taidadin, and compare two acts. Say whether the line about its trouble helps you choose.
6. **Start a new world** and read the names for a while. Say whether they are easy to tell apart, and whether a second people sounds different.

**Worth telling us:** whether a pass now feels worth its Mana; whether "helped, but fell short" feels fair; and any sentence that still disagrees with what you see.

## Sprint 6: The Land From Playing Height

**Goal:** the regional view, where most of the game is played, looks as cared for as the close view (R50).

**Done** in one pull request, [#115](https://github.com/AeroVega/societas/pull/115). The items share the same views and one rendering cost, so they could not be judged apart. Checked on a copy of Connie's year-417 save and on new worlds from seeds 1, 4, 7 and 22, with Gemini Neon reviewing the pictures and the frame times. Connie has not played it yet: see [the guide below](#sprint-6-playtest-guide). The same places [before and after](playing-height/before-after.jpg).

| # | Item | Status | Cause, as found | What it does now | Findings |
| --- | --- | --- | --- | --- | --- |
| 6.1 | **Forests that carry to the horizon** | **Done** | Single trees really end about 3 km from the camera, not 13: from there to 13 km stood about one tree to the square kilometre. The painted forest past them had no height, and its pattern blurred to olive within a few kilometres. From 100 to 260 km the air laid so much grey-blue over the woods that almost no green was left. | Groves, 100 m of forest each, stand from 3 to 10 km. Past them the painted canopy keeps its crowns, dark stands and glades at the same size on the screen out to the horizon. All three layers share the same stands and glades, and the wood stays green from any height. Open country keeps its pattern too; there the old one left a ring about 20 km out. | R2, R50, R64 |
| 6.2 | **A clean passage through the clouds** | **Done** | As item 1.10 found: the camera's near plane cut the cloud shell in a straight line. A film of the whole zoom, compared picture by picture, showed two more jumps: at 190 km the sea took another reflection, and at 3,900 km the detailed land replaced the globe's surface, each in a single frame. | The shell gathers from nothing as the camera climbs through it, and what lies close to the camera stays clear. The sea of the fine tiles passes into the globe's own over the shelf's edge, without straight sides. The two reflections blend, and the detailed land dissolves in over 0.7 seconds. Far land and sea fade into a pale band of air along the horizon, and the sky darkens overhead on the way up. | R2, R70 |
| 6.3 | **Rivers with character** | **Done** for new worlds; width only in older ones | **The drainage, not the drawing.** Every 28 km cell sent its water to its lowest neighbour. On ground that smooth, whole rows of cells ran side by side to the sea. | On new worlds rivers gather into valleys, join, and reach the sea together. In every world a river's line widens downstream, from about 1 pixel at its springs to 5 for a great river. | R2, R26 |
| 6.4 | **Accelerated time as a designed view** | **Done** | At 1 season/s the whole year of colour swept over the land every four seconds. Fields, roads and towns changed in jumps. **Three flickers explain R56 and R65.** From 1 year/s the snow, and at 3 to 30 years/s the cloud, came and went with each season, in a single frame each time. Where a people took up farming, fields covered its whole district for up to 1.5 seconds and vanished. | At 1 season/s the year only tints the land, and at faster speeds it holds still; the land glides over to that look once, from the season on the screen. Cloud eases from one season to the next over about 10 seconds and snow over about 5, so at years a second both hold a steady mean. Fields spread plot by plot with the wood felled ahead of them, along the valleys first, so a farmed district no longer ends in a circle. A new road fades in, and a town grows as a patch of roofs of its own size. | R56, R59, R65 |
| 6.5 | **Bridges that make sense** | **Done** | See below. | Every crossing with a route stands where its road meets the river, squarely, with the road on both banks and the trees cleared. One whose route has gone keeps a worn track on both sides. | R62, R63 |
| 6.6 | **Exposure** | **Done** | **Highlights were not clipped.** No picture of coast, peak or town had a burnt-out pixel, at noon or in low sun, in either build. What looked burnt was pale stone and snow drawn at full strength beside dark woods. At night, light came from a map with one value for each 28 km. | Pale rock on far hills is a tint and no longer a white patch. Moonlight lifts dark woods more than chalk. Each town is lit from its own place and size. Lakes from about 60 to 700 km up show some light and no longer read as holes. | R9 |
| 6.7 | **Less repetition** | **Done** | Every kind of tree was mixed evenly through every wood. The map had one drawing of each icon, in colours of its own. | Trees grow in stands of a kind and a height, about 300 m across, with strays between. The map's trees and mountains are engraved in the brown ink of the settlement symbols, with three drawings of each. | R11, R45 |

**Rivers and older worlds (6.3).** Towns, fields and roads stand on their rivers, so a world keeps the rule it was made with (save version 57). Connie's year-417 save therefore still has its parallel rivers, drawn with the new widths. On new worlds people still settle along the rivers and grow by the same rules; the totals at year 400 are higher on one seed and lower on three:

| Seed | People at year 400, old rule | New rule | Villages, old rule | New rule |
| --- | --- | --- | --- | --- |
| 1 | 21,893 | 21,749 | 180 | 132 |
| 4 | 90,656 | 75,113 | 133 | 92 |
| 7 | 116,633 | 93,536 | 88 | 86 |
| 22 | 75,784 | 78,008 | 69 | 110 |

One run of each says little about a rule: a world's history changes with any small difference in its land.

**Why a bridge stood alone (6.5).** A people builds a bridge where at least 400 goods a year cross by raft, or 1,200 by ferry, and a village of 300 or more within about 85 km can do the work. The bridge stays for good, even if trade later takes another way. So the bridge in R62 was real and in use. The picture was wrong: the model stood where the river passes nearest the middle of its district, and the road crossed somewhere else, often several times. Each road is now laid once past the rivers ([road_line.h](../../sim/core/include/societas/terrain/road_line.h)): it keeps to one bank and crosses squarely, and the bridge stands on it.

| Crossings within 540 km of the year-417 save's capital | Before | After |
| --- | --- | --- |
| Drawn where a road crosses a river | 151, many at a slant | 71, of which 70 are square |
| Away from any road | 9 | 10, on old ways that no longer carry trade |

**What it costs.** Graphics card time for one frame at 1920 × 1080 on High (RX 9070 XT), on the same save and views, the median of three runs of each build taken in turn:

| View | Before, ms | After, ms | Change | Gemini Neon allowed |
| --- | --- | --- | --- | --- |
| 20 km | 12.47 | 13.40 | +0.93 | +1.0 |
| 50 km | 11.52 | 12.17 | +0.65 | +2.0 |
| 100 km | 7.45 | 8.04 | +0.59 | +3.5 |
| 100 km, night | 7.45 | 8.00 | +0.55 | |
| 200 km | 6.47 | 7.08 | +0.61 | +3.0 |
| 260 km | 7.34 | 7.94 | +0.60 | |
| Orbit | 2.86 | 2.95 | +0.09 | |

With time running at 1 season/s from 40 km, the mean frame went from 7.6 to 8.1 ms and the longest, where an event stops time, from 41 to 43 ms. No feature was cut and no quality setting lowered to get there.

**Done when:**

| Check | Result |
| --- | --- |
| Connie prefers the new view at 20, 50, 100 and 200 km | **Open: Connie's to judge.** Gemini Neon scored the released game 4, 3.5, 3 and 3.5 out of 10 at those heights, and the new view 7.5, 8, 7.5 and 8 at the same places. It found nothing that should hold the release up |
| A slow zoom from orbit to town shows no ring, line or pop | **Met by day and by night.** Two films from 12,000 to 3 km, 720 and 360 pictures, were compared picture by picture. The two jumps they showed are gone, and none is left |
| The flash check passes at every speed | **Met.** All ten speeds at 20, 50, 100, 200, 400 and 700 km by day and at 100 km by night: 70 runs, with no flash in any but the sunset at 1 hour/s |

**Known limits**

- Worlds from older saves keep their parallel rivers.
- Seed 1's homeland is dry open country with few rivers in view, before and after.
- Between about 10 and 20 km the forest changes from standing groves to painted canopy. The colours and stands match; the height is gone.
- The bare chalk ridges at 20 km and the soft shading of the hills are what Gemini Neon still marks down most.
- The southern lights show as upright streaks at the top of the night sky from 20 km. They are drawn on purpose and were there before, but could be softer.
- The land goes over to the globe's plainer surface at 3,900 km. The change is a dissolve now, but the two still differ in colour, most in the snow.

### Sprint 6 playtest guide

About half an hour. Start on your year-417 save, then make a new world.

1. **Look along the forest** from 20, 50, 100 and 200 km, at the tilt you normally play with. Say at each height whether you prefer the new view, and where it still looks weakest.
2. **Go from orbit to a town and back,** slowly, once by day and once by night. Stop wherever you see a ring, a line or a jump, and press **F11** there.
3. **Let time run** at 1 week/s, then with developer mode on (F7) at 1 season/s and 10 years/s, from about 40 km over farmland. Say whether you can see fields, roads and towns change, and whether anything flickers or tires your eyes.
4. **Find three bridges.** Say whether each looks as if somebody uses it.
5. **Open the Knowledge map** at several heights. Say whether trees and mountains now belong to the map, and whether you still find the settlements at once.
6. **Start a new world** and look at its rivers from about 400 km. Say whether they look natural.

**Worth telling us:** whether the game feels slower anywhere, whether the towns are easy to find by day without their symbols, and whether the night is now too bright or still too dark.

## Sprint 7: Read the World

**Goal:** a player can read, search and compare what the game already knows.

**Done** in one pull request, [#109](https://github.com/AeroVega/societas/pull/109). Checked on a copy of Connie's year-417 save and a fresh world at 1920 × 1080, backed by native simulation tests and headless Godot flow tests. Connie has not played it yet: see [the guide below](#sprint-7-playtest-guide).

| # | Item | Status | What changed | Findings |
| --- | --- | --- | --- | --- |
| 7.1 | **A text size setting** and higher minimum size | **Done** | Added **Options > Text size** (`Normal 100%`, `Large 115%`, `Larger 130%`), saved in settings (`text_size`) and applied live across the shell, HUD, Ledger, F1, options and opening. Raised minimum font sizes (`MIN_FONT` 15 px, `SMALL` 16 px, `BODY` 18 px, scaled by the setting) across fine print, map and society legends, transition controls, the first-people recap, F1, news, outliner and Ledger tables, with dark scrims and outlines over bright land. | R3, R8 |
| 7.2 | **Real charts** | **Done** | Rebuilt [society_trend.gd](../../game/scripts/ui/society_trend.gd) and the Charts panel in [part2_hud.gd](../../game/scripts/ui/part2_hud.gd) with nine annual metrics: population, births and deaths, food made and eaten, food reserves (world average and lowest settlement), settlements by size, trade, practices, land farmed and forest left. Added hover crosshairs, click-to-pin point values, player act markers on the timeline, a **Compare with** selector for any living people or place, a **Lowest reserve** readout naming the settlement with a **Visit** button, and a **Lowest reserve on record** bar. Extended annual history and per-entity series in [society.h](../../sim/core/include/societas/sim/society.h), [society.cpp](../../sim/core/src/sim/society.cpp) and [sim_core.cpp](../../sim/bindings/sim_core.cpp) (save version 55, reading v51–54 saves cleanly). | R42, R43 |
| 7.3 | **A Ledger that shows full entries** | **Done** | Rebuilt [ledger_table.gd](../../game/scripts/ui/ledger_table.gd) and updated [ledger_panel.gd](../../game/scripts/ui/ledger_panel.gd): Timeline rows expand in place to show the full wrapped text, cause and follow-up alongside a **Go to map** button, disclose the 240-entry cap (acts and key milestones stay while older routine events roll off), and search across titles, details, causes and kinds. Columns expand across wide screens, active sort headers show an amber highlight bar and triangle, Knowledge **First** and **Latest place** show the settlement's name, and `knowledge_info()` in [sim_core.cpp](../../sim/bindings/sim_core.cpp) matches the Ledger count (`places >= using_now`, so Pottery reads 94 in both views on the year-417 save). Disabled controls across the HUD, Ledger, toolbox, start picker, promises and pages explain how to enable them on hover. | R44, R46, R47 |
| 7.4 | **Shortcuts in context** and larger searchable F1 | **Done** | Added compact shortcut hint strips next to active tools in [toolbox.gd](../../game/scripts/ui/toolbox.gd), [part2_hud.gd](../../game/scripts/ui/part2_hud.gd) and [layer_panel.gd](../../game/scripts/ui/shell/layer_panel.gd). Rebuilt F1 in [hud.gd](../../game/scripts/ui/hud.gd) as a 920 px searchable dialog with **Camera basics** first, keycap badges, mode-aware sections and a **Rebind keys (Options > Controls)** button. | R27 |
| 7.5 | **Voices that sound like different people** | **Done** | Grouped identical quotes at a place with a count and year range in [chronicles_panel.gd](../../game/scripts/ui/chronicles_panel.gd), stopped [place_page.gd](../../game/scripts/ui/shell/place_page.gd) from repeating a place's note quote directly beneath it, and added per-place deduplication plus 4–8 grounded variants for common troubles in [chronicles.cpp](../../sim/core/src/sim/chronicles.cpp). | R23, R41 |
| 7.6 | **A smoother opening** | **Done** | Added a progress bar, stage/time-left readout and larger high-contrast **Skip** on [formation_film.gd](../../game/scripts/opening/formation_film.gd). In Age of Life ([life_hud.gd](../../game/scripts/life/life_hud.gd), [life_journey.gd](../../game/scripts/life/life_journey.gd)), replaced dim bottom controls with high-contrast pills, added chapter progress (`Chapter X of Y`), showed `3×` on **Faster**, made **Skip to first people** and `Escape` end the whole sequence (keeping **Next chapter** for one chapter), and replaced the unexplained black wait during **Straight to people** with a centered progress card that hides stale chapter controls. Added the moon note on [new_game.gd](../../game/scripts/ui/new_game.gd) explaining that every new planet starts without a moon until formed with a giant impact under **Bodies from the sky**. | R8, R12, R13 |
| 7.7 | **Clearer start sites** | **Done** | Replaced green-against-grey land shading in [globe_common.gdshaderinc](../../game/assets/shaders/globe_common.gdshaderinc) with bright warm gold for eligible land, dark hatched slate for too-harsh land and a double-contrast selection ring. Added a 2D target reticle, pill status badge, dashed guide to the nearest valid site and a colour swatch legend in [start_picker.gd](../../game/scripts/ui/start_picker.gd). | R10 |

**Done when:**

| Check | Result |
| --- | --- |
| Every screen in the report reads comfortably at 1080p from a normal seat | **Checked in 1080p captures; needs Connie.** Verified at 1920 × 1080 across New Game, Start Picker, Charts, Ledger (Knowledge and Timeline), F1 and Voices at Normal (100%) and Large (115%) text sizes. |
| A player can answer "when did food fall, and where?" from the charts alone | **Met.** Food reserves and Food made and eaten plot the full history with hover/click pinning, name the settlement setting that year's lowest reserve with a **Visit** button, mark the player's acts, and show **Lowest reserve on record** beneath the plot. |
| A disabled control always says how to enable it | **Met.** Ledger tabs (Census/Atlas), weather powers, water/start buttons, pause/commit/promise actions and place/plan/land/route buttons all explain their requirement on hover when disabled. |

**Known limits:**

- Saves from before version 55 (including the year-417 playtest save) recorded only world population and the lowest settlement reserve per year, without the settlement's name. On those older saves, historical population, lowest reserve and player acts appear across all past years right away, while the new detailed metrics (births and deaths, food made and eaten, settlement sizes, trade, practices, land farmed, forest left, per-entity comparisons and lowest-reserve place names) record from the loaded year onward; an in-chart note says so until more than one detailed year is recorded.
- Identical quotes already stored inside an older save stay in its history and are grouped with counts in **What people say**; newly generated voices draw from the expanded deduplicated pool.

### Sprint 7 playtest guide

About ten minutes, starting on your year-417 save and then a fresh game.

1. **Try Text size.** Open **Options > Text size**, switch to **Large (115%)** and **Larger (130%)**, and check the top bar, News, Following, F1 and Ledger from your normal seat.
2. **Read the Charts.** Open **World > Charts**, switch between **Food reserves**, **Food made and eaten** and **Population**, hover across the curve, click a low point to pin it, and press **Visit** on the named lowest-reserve settlement. Try **Compare with** for a people or settlement.
3. **Check the Ledger.** Open **Knowledge** (confirm Pottery matches the Knowledge map dropdown and **Latest place** names a settlement), then open **Timeline**, click any row to expand it in place, and press **Go to map**.
4. **Press F1** and search for `zoom`, `rain` or `ledger`. Check that camera basics sit at the top and **Rebind keys** opens Controls.
5. **Read Voices.** Open **What people say** to see older repeated lines grouped with counts and newer troubles using varied quotes.
6. **Start a New Game.** Check the moon note on New Game, watch the **Formation film** progress bar and Skip button, pick a start site on the gold-vs-hatched-slate globe, and try **Faster (3×)**, **Skip to first people** and **Straight to people** in the Age of Life.

## Reproduce first

Item 1.10 looked for these on copies of Connie's saves. The owning item fixes them. "View" names an entry in [playtest-december-24-views.json](../../tools/playtest-december-24-views.json).

| Finding | Report | Cause found | View | Owner |
| --- | --- | --- | --- | --- |
| R70 | Horizontal light and dark line at one zoom | **Reproduced.** The cloud shell stands 102 km up, and the camera's near plane, 5% of the viewing distance, cuts it when the camera is just above. At 107 km altitude the shell shows beyond the cut and not before it. The line moves with the near plane, and goes with the shell off or the plane close. | `r70_line` | 6.2, done |
| (new) | Straight edges over the sea at 265 to 420 km | **Found with R70.** They are where the fine terrain tiles end and the globe's own surface, a slightly different blue, begins. | `r70_tile_edge` | 6.2, done |
| R56, R65 | Farm flicker that remains after Step 0 | **Three causes, found in Sprint 6.** Snow and cloud came and went with every season at years a second, and fields covered a whole district for up to 1.5 seconds where a people took up farming. None of them came near the flash limit, so the check passed them. At 1 season/s the whole year of colour also passed in four seconds; now it only tints the land. | `farms_6km`, `farms_60km` | 6.4, done |
| R80 | Yellow trade line flickers | **Reproduced.** Trade lines are straight strips lying 35 m above their points. Ground that rises between two points hides them, so they break and mend as the view moves. It is not two surfaces at one height. | `r80_trade_line` | 3.5, done |
| R61 | Double-click flew into forest | **Reproduced the behaviour; the reported click is not known.** A double-click on or near a place's symbol goes to that place, 250 m from its site, whatever was under the pointer. One click landed 9 km away among riverbank trees. A click clear of any place centres correctly. | `r61_double_click` | 3.3, done |
| R73 | Play button would not stay on | **Reproduced, and answered in Sprint 4.** Every press worked. News stopped time again 10 times in 10 years at 1 year/s, mostly for "A permanent village at..." | none needed | 4.2 |
| R55 | White cover on pass previews | **Reproduced.** It is the tool's own ring round the pointer: opaque white and at least 4 km wide at every height, on valid ground too. | `r55_pass_ring` | 5.5, done |
| R29 | Blue, white and green flashes when a river moves | **Reproduced.** The move throws away every terrain tile and rebuilds them all at once, which holds the picture still for about 2.3 s. For one frame after it the bare globe shows, sand and turquoise. | `r28_river_move` | 5.5, done |
| R28 | Two white dashes left after a river move | **Reproduced; it is intended.** It marks the dry old bed: a cream strip 3 km wide that fades over 50 years. The width and the hidden parts make it read as dashes. | `r28_river_move` | 5.5, done |
| R16 | Lakes 842 then 834 and sea -9 m then -2 m after undoing a basin | **Reproduced with the same numbers.** In the age of life the first edit of a chapter makes the climate settle. That brings the lakes and sea up to date: a basin one metre deep moves them as far as one of 2 km. Undo gives back the land exactly, but not the readings from before the settling. | none needed | 5.9, done |
| R18 | Amane's "now: 1" against 2 communities | **Confirmed in code.** Two counts: communities ever taught, and villages using the practice that year. | none needed | 5.9, done |
| R25 | Raised granaries fell from 3 users to 0 | **Confirmed in code, and the save agrees.** A village counts as a user from 25% use, but the Record only says a practice fell out of use, and why, below 12%. Between the two the count drops to 0 without a word. This save never recorded a loss. | none needed | 5.9, done |
| R62 | Isolated bridge near the year-302 event | **Reproduced the look; the event itself has left the Record.** The bridge is real and carries trade. [crossing_view.gd](../../game/scripts/crossing_view.gd) puts it where the river passes nearest its district's centre, and the road is laid without regard to it, so here the road runs past a few hundred metres off. A worn path to it is drawn only when a settlement is within 4 km. | `r62_bridge` | 6.5, done |
| R47 | Searching the Timeline for "Telaya" finds nothing | **Not a fault.** Her name is Teluya, and the search covers titles and text. The Timeline does leave things out without saying so: it holds 240 entries, so in this world ordinary events go back only about 25 years, beside the player's own acts and a few that are kept. | none needed | 7.3, done |
| R11 | Lighting bands at a panel's scroll edge | **Partly reproduced.** At the end of a panel's scroll the wheel passes to the map and zooms the camera. No separate bands showed; that zoom passes through the heights of the R70 line. | `r11_wheel` | 3.4, done |
| R14 | Panel height flicker | **Reproduced, and fixed in Sprint 4.** On each refresh a short panel is one frame at the height its new text would need unwrapped: 137, 515, then 137 pixels. Panels as tall as the window don't show it. | none needed | 4.4 |
| R13 | Earth-like world without a moon | **By design.** Every new planet starts without a moon, and the player makes one with an impact. The New Game page doesn't say so. | none needed | 7.6, done |
| R36 | Kamivi practices promise an origin that is not shown | **Confirmed in code and the save.** An origin shows only for a practice learned from another people. The Kamivi worked out all of theirs, and the page doesn't say that. | none needed | 5.9, done |

## Playtests along the way

Connie plays for about an hour, from a new world, after Sprint 2 (weather, and whether the camera should have come first), Sprint 4 (pace) and Sprint 6 (the regional view). Include someone who has not read the design notes if possible. Update the order, status and decisions here after each one.
