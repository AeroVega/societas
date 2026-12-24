# Development guide

Use these practices when deciding what to build and how to verify it. The [roadmap](../ROADMAP.md) holds long-term direction; the [shared sprint direction](sprints/README.md#shared-direction-for-future-sprints) describes the performance workflow and its limits.

## Learn from play

Observe people who have not read the design notes playing the current opening. Record where they become curious, confused, bored or unsure what to do, and use those observations to inform priorities. Playtesting is a continuing practice, not an automatic gate on unrelated work.

## Playtest instruments

The scripts are in `game/scripts/playtest/`. Nothing here is saved with a world or changes its history.

- **Report a problem (F11)** works for any player. It writes a folder in the game's user folder, `bug_reports/<date and time>`, with the picture, the view line, the world as a save, the settings, layers and distance transitions, and the recent events. It copies the folder's path. The save is a whole world, 5 to 15 MB, so keep bundles out of the repository.
- **Open a report:** `tools/open-bundle.ps1 -Bundle <folder>` opens the game paused at the same view. Add `-Shot again.png` to take the picture again and quit, and `-Game <other checkout>/game` for a matched picture from another build.
- **A view line** (Ctrl+F11, or **Copy view**) holds the seed, year, camera pose, map, light and clouds. Paste it in the panel's **Go to copied view**, give it to a capture as `--view-line`, or use it as a view's `"view"` in a views file for `tools/settlement-shots.ps1`. [tools/playtest-december-24-views.json](../tools/playtest-december-24-views.json) holds those of the December 24 playtest.
- **Developer mode (F7)** opens a panel over the ordinary picture: the view readout, separate switches for raw cells and engine ranges, the Chronicles cap, news stops, a year to run to, layers to take away, the distance transitions under way, and the event trace. A chip stays on the screen while time is held to other rules than a player's.
- **To find what draws something wrong,** take layers away until it goes, then read the transitions list at that height.
- **The event trace** says why time stopped, what a click hit and where a flight was sent, with the code that asked. It is also `events.txt` in a report.
- **The flash check:** `tools/flash-check.ps1 -Save <save>` plays each saved view at every speed, records every frame drawn, and measures flashes against the limit of three a second in any region (WCAG 2.3.1). `-Scenes impact,moon,lightning` measures the sudden lights and `-Calm` turns on **Reduce flashes**. Run it alone: under 25 frames a second it can miss flashes and says so. It finds likely trouble and does not certify that a picture is safe.

## Give features a player purpose

For substantial features, identify the experience or player question they should make possible. Prefer a small slice that can test that idea before extending the system. Working simulation and passing tests show what a system does; play can show whether it is understandable and worth attention.

## Interpret timing checks in context

Wall-clock tests can fail because of machine load as well as a real slowdown. Report the result and conditions; investigate with a relevant comparison when useful. Do not treat a noisy timing result as proof of a regression or rerun until it passes. Correctness failures still need their own investigation. Follow the bounded performance workflow linked above.

## Match verification to risk

Choose checks that can expose likely regressions and fit the change. Use focused checks during development and broader checks when warranted. Avoid repeating long builds, full suites or visual captures without a distinct reason. Report unavailable, interrupted or inconclusive checks and their limits.

## Improve benchmark failure handling

The benchmark runner's preliminary Godot import has no timeout. Some past runs wrote complete reports before a shutdown crash; the runner currently rejects those runs and discards their temporary reports. Future work should bound the import and preserve such evidence separately with the crash clearly identified, without counting the run as successful or overwriting a previous valid report. Validate both failure and success paths when changing the runner.

## Keep history distinguishable from current direction

Reports and reviews preserve the decisions and evidence available at the time. When a rule changes, update the current guidance and active kickoffs, and mark superseded guidance in historical documents where it could be mistaken for current policy. Keep the historical findings intact.
