# A World Worth Sculpting

Sprint 3 of the [December 29 blind playtest plan](december-29-blind-playtest-plan.md): shape single lakes, rivers and valleys, not only continents.

## What changed

- **Held brush** (`game/scripts/brush_engine.gd`). A click is one full-strength dab. Held past 0.2 s, the brush keeps working at 1.5 strengths a second in steps of 0.1 s, resting or moving, at the same rate at any frame rate. Releasing stops it at once. A fast stroke is shared out along its way. After a long frame at most 0.3 s is made up.
- **Fine detail.** Brush, area and course tools have a Detail row (Broad, Local, Fine) above the size slider. Broad sizes are as before. Drainage is still worked out by the simulation.
- **Verdicts before acting** (`game/scripts/brush_check.gd`). Beside the pointer: the gesture, size and strength. Where the tool cannot work or the land is already so: a red ring, a barred or equals sign, "Can't" or "Already so", and the reason. A refused use sends no order, opens no undo step and costs nothing. A stroke over mixed ground works where it can.
- **Simulation.** A sculpting dab that moves nothing, and a ground colour that is already there, now leave no undo step and do not recompute weather or water. No save format change.

## Checks

Run on Windows, from `4203d09b`.

- `tools/smoke-test.ps1 -Only smoke`: passed, with the new `game/tests/brush_test.gd` (clicks, holds and release at 12, 30, 60, 144 and 240 fps).
- `tools/smoke-test.ps1 -Only flow`: passed. New checks in `flow_test.gd` drive the player's press, drag, hold and release: a stationary hold gave 316 m from 100 m a click at both 20 and 90 fps, nothing arrived after release, refused uses changed nothing, and a brush at a shore raised the land without filling the sea floor.
- The flow test took 245 s on the base commit and 258 s here (about 14 s are the new checks). Its recorded time is 180 s, so it already printed `SLOW` on the base commit.
- Frame times while holding the brush (windowed, vsync, 40 to 300 km): median 16.6 to 17.0 ms here and 16.3 to 16.8 ms on the base commit; worst frame 36 ms or less here and up to 43 ms there.

Failed runs before the passing flow run: a wrong `rig.frame` call and a water-edge test spot, then a flatten tolerance too tight to ever read "already so", then a refusal of basins in the sea that removed something that used to work.

## Limits

- A small basin does not always leave water at the clicked spot: the lake comes from the rain and drainage, not from the brush.
- Redrawing a river in dry headwaters is not called "already there", since no water runs there. The second pass cuts deeper.
- The Part 2 land brush is unchanged.
- At 1600 x 900 the Land card needs scrolling to reach the size slider under the Detail row.
- Nobody has played this by hand yet.

## Integration with the camera and input sprint (PR 148)

This branch does not contain PR 148 and was not tested with it. Input handlers are not edited here. On this branch the brush still takes `press(at, opposite)`.

When merging the two:

- Take PR 148's `press(at)` and keep this branch's `BRUSH` branch inside it (`_brush.press`, `_begin` for the move tool).
- `_how()` becomes `return tool`: PR 148 makes "lower" its own tool, and `flipped` then applies to resources only.
- `_dab` keeps the check and `_begin()` from here and takes PR 148's use of `tool`.
- Keep `hold(delta)` and its caller in `main.gd`, `release`, `drag`, `abort` with `_end()`, and `_place`.
- `BrushCheck` and `preview_text` already handle "lower".
- Run `tools/smoke-test.ps1 -Only smoke,flow` after the merge. The flow checks here use left-button presses.
