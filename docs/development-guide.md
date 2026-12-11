# Development guide

Use these practices when deciding what to build and how to verify it. The [roadmap](../ROADMAP.md) holds long-term direction; the [shared sprint direction](sprints/README.md#shared-direction-for-future-sprints) describes the performance workflow and its limits.

## Learn from play

Observe people who have not read the design notes playing the current opening. Record where they become curious, confused, bored or unsure what to do, and use those observations to inform priorities. Playtesting is a continuing practice, not an automatic gate on unrelated work.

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
