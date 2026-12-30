# A World That Explains Itself

This slice asks whether a player can tell what they changed, what is still missing and what to try next. It started at `c6710ac52a21123e24273eb26f941f32e4205d2f`, after PRs #146–150, and was rebased onto `d16e7d3bc7abbf7cf955eb876e9f4ca9fc5e181e` after the onboarding sprint merged. The Windows walkthrough and captures ran in Godot 4.8. The mature example uses the year-500 `n14` test world from the settlement activity sprint and the same camera at Ruedali for the salt comparison.

## Salt

- **Worldbuilding → Natural riches → Salt.** The tool puts a source on the land for later inhabitants. The land/sea verdict and brush footprint remain in the pointer readout. Placement is a source edit. It gives no one salt in store.
- **Chronicles → Place → Show salt supply.** The reading distinguishes current access, last season’s production and arrivals, and present stock. It shows salt used or sent last season, the last year’s need met and a closed supply route when the economy has one to report. Places simulated at regional scale say so.
- **Inspect the land for salt → Open a salt pan.** The chain shows what the order changes immediately, whether local access changes and what stays in store. Open the evidence for nearby communities, other sources that keep access intact and any current buyer whose supplier could lose access. From there, open each place to inspect its own reading. The separate **Lay bare salt** power still requires a dry closed hollow. Its preview shows that requirement and the source it exposes.

The economy works salt in the home or adjacent districts, with a separate basin rule. It has no salt technology prerequisite or finite salt reserve to exhaust. Stores can run out, and local access can disappear. Hands, existing trade and demand can leave a usable source idle. Observed port, land and river deliveries are read from the seasonal accounts. A potential buyer or a source on the map does not establish that a shipment took place.

In the matched scene Ruedali had no local source, made none and received 37.8 units in the preceding season. The 12-Mana edit added a source at home and left 37.8 units in store. Five seasons later it had made 16,031.9 units in the last completed season and used 2,902.5. Its yearly need met rose from about 1% to 99%. The seasonal figures were the same on reload. Those figures describe this run. The plan only predicts access and states the conditions for later production.

[Worldbuilding Salt](a-world-that-explains-itself/01-place-salt-on-land.jpg) · [Tutorial off](a-world-that-explains-itself/02-salt-supply-tutorial-off.jpg) · [Tutorial on](a-world-that-explains-itself/02-salt-supply-tutorial-on.jpg) · [Salt pan plan](a-world-that-explains-itself/03-salt-pan-plan.jpg) · [Expanded plan](a-world-that-explains-itself/04-salt-pan-evidence.jpg) · [Source after confirmation](a-world-that-explains-itself/05-salt-supply-after.jpg)

## Rain

The pinned forecast compares food in the year ahead with and without the cast. It labels possible losses and any displayed flood risk in words. The receipt keeps the original outlook beside food production the simulation has attributed to the cast. It gives a first count when one is available and shows each selected place’s source and downwind credits. Use **Where it falls** and **Downwind** to see the weather path, or turn the wind and compare before spending Mana.

At Ruedali the preview estimated 638.1 person-months gained and less than one lost across the area. After five seasons the trace credited 1,895.1 gained and 6,896.6 lost, with the largest loss at Dridaing. The local watch said Ruedali gained about 0.1% of a year’s food against its 2% goal. A local benefit and a net loss can occur together. The forecast and tally cover different windows and populations. They are evidence of a decision and what followed, with no forecast calibration implied. The original UI forecast is session-only. The cast, observed credit and watch results come from saved history and reopen normally.

[Pinned forecast](a-world-that-explains-itself/06-rain-forecast.jpg) · [Forecast beside the observed tally](a-world-that-explains-itself/08-rain-observed.jpg) · [Observed tally after reload](a-world-that-explains-itself/09-rain-reloaded.jpg)

## Interface for the other sprints

- Guided discovery can open the existing Place, Land, plan and Rain actions. The compact readouts use the same actions with the guide enabled, skipped or completed. Follow the existing weather record ID or Generations watch for the aftermath. The estimate attached to a pinned cast is present only in the current session.
- Settlement activity can continue to consume `TownFlow` through the existing activity contract for work and cargo. `get_salt_reading(group)` gives current geographic access and the selected community’s completed-season totals. `plan_resource(...).salt_access` gives before/after access for up to six nearby communities and cannot establish output, cargo or movement.

## Verification

The focused native run passed eight cases and 669 assertions. It covered salt on dry and wet land, proximity versus territory, source addition and removal, the same order refused twice, empty stores, river cargo, a buyer whose supplier loses access, a closed route, current weather advice and the rain withdrawal and reload scenario.

The windowed capture used the ordinary play scene and Chronicles mode. It exercised both guide settings, a paid salt-pan confirmation, the changed source with stock unchanged, the pinned Rain cast and its pending and observed receipts, and a named save and reload. An earlier rehearsal loaded the unnamed version of the world and showed the naming pane over the evidence. The captured Chronicles run completed naming and chose the mode first.

At the same paused camera and graphics settings on a Radeon RX 9070 XT, the median GPU time was 10.762 ms with **Salt supply** closed and 10.988 ms with it open, 118 frames each. The mean of the middle half was 10.935 and 11.023 ms respectively. This short capture overlapped headless checks. The difference is small and the sample does not establish live performance at higher simulation speeds. One hundred reads of the selected community took 0.180 ms while paused.

During development, the script check caught a malformed continuation in the receipt, and a native rebuild hit the file lock from an earlier unfiltered test invocation. Both were corrected before the focused checks. The first full walkthrough took 287 seconds and failed one assertion because selecting the same community a second time reused the already-open salt disclosure. After the test closed and reopened the page for each setting, the isolated walkthrough passed in 279 seconds. Both exceeded the historical 180-second stage time. The stage timings alone did not locate the delay. The screenshots show the earlier position of the salt disclosure, which now follows the settlement situation so an active watch cannot push it below the fold.

On the rebased branch, the script check, brush check and full Godot flow passed. It used the merged Tutorial toggle and reached the salt evidence and land action by keyboard in both settings. The flow took 284 seconds against the same local baseline of 180. The onboarding PR also exceeded its flow timing baseline on its CI runner, at 563 seconds against 290. The runner and local PC are different environments. [Onboarding PR flow run](https://github.com/AeroVega/societas/actions/runs/52694130058/job/163078367142)

## Blind playtest rubric

The capture and walkthrough were scripted. Player comprehension and an overwhelm score still need player feedback.

| Prompt | Scripted observation | Record during blind play |
| --- | --- | --- |
| Stalls or requests for help | The walkthrough reached salt evidence by keyboard and Rain history through the cast. A tall Place page could bury salt below actions and the watch. The disclosure now follows the situation. | Where the player stops or asks, and how long. |
| Mistaken interpretation | The plan shows the source changing while stock stays. The receipt labels the seasonal tally separately from the year-ahead forecast. | Whether the player thinks a pan delivers salt immediately or expects the forecast to be guaranteed. |
| Next-action confusion | Inspect the land returns to the relevant actions. The Rain view can compare winds before casting and revisit a community after a count. | What they try next and why. |
| Overwhelm, 1–10 | No player rating collected. | Ask after the compact view, then again after opening the evidence. |

Read the plan and the receipt on the same paused world before opening the details. Use a separate playthrough for trying the actions without guidance.
