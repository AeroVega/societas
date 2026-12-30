# The Planet in Your Hand

[Before and after, 13 seconds](the-planet-in-your-hand/comparison.mp4) ? [Six terrain actions, 16 seconds](the-planet-in-your-hand/actions.mp4) ? [December 29 plan](december-29-blind-playtest-plan.md)

## What to try

Right-drag across either pole and keep going sideways. Release to stop. Middle-drag turns and tilts. Left-click inspects or applies the selected tool. A right click without movement still puts the tool down. Try the same gestures in Chronicles with a power selected.

On Land, choose Raise, Lower, Smooth or Roughen. Their default keys are 1, 0, 2 and 3. X selects the other named member of a pair. Shift-left-click samples a height with Flatten. In Chronicles visit a band, choose **Look closer** and then **Down to street level**. The first stop is 140 m from camp, the second 45 m. On Earth the wheel reaches about 29 m before magnification.

## Evidence

Windows, Godot 4.8 stable, Vulkan Forward+, Radeon RX 9070 XT. Base `4203d09bff46c8fcdcfc76ef0cd024cbe5a90e51`. Built the debug extension after worktree setup. The comparison uses the same local copy of `the_first_tool_users.societas`, year zero, SHA-256 `fb4247161a17758aa68634ab8479a61f1ebc60b7a99b0b99b40e60a5c6ec7fd6`. No save is included.

- At 0, 2 and 4 seconds the comparison starts at the equator, 86? north and 86? south. Each uses distances 1.5 and 0.35 radii, 180 px toward the pole and 150 px sideways. The baseline dispatches directly to the play handler. The new recording sends the same events through the viewport. The old view rotated in place. All six new drags moved the ground. A separate flow check crosses both poles at three distances and tests screen direction and speed.
- At 6 seconds both sides open Ollauto and take both closer actions. The old 320 m view stopped among trees. The new view shows shelters. The earlier ending holds for one second. Fixed 60 Hz, every other frame captured. Lighting and streaming can differ. These clips show framing and input, with no live performance claim.
- The second clip uses a separate paused seed 1 world. The tour selects slots 1, 0, 2, 3, 1, 0 and sends left strokes. The same seabed sample in district 442683 read ?3575, ?3257, ?3575, ?3480, ?3523, ?3205 and ?3523 m. The long pauses are the tour waiting for a new snapshot after a key press.
- Headless `--fixed-fps 60 -- --journey-probe=<dir> --save=<copy> --towns=3 --only=streets,slopes,back` covered 11,034 frames. Ollauto, Thothotur and Glerrox each had a shelter in the visible close mesh and returned the correct group at the projected point from all four headings. Aim errors were 0.2?0.4 m. Across the visits, three slopes, wheel zooms and interrupted return, the sampled minima were 8.4 m under the eye, 2.3 m at the near edge and 1.5 m along the sight line. The return stopped turning and tilting on takeover.
- Use `--only=grab,camp --film` instead for the recording. The full viewport test caught a queued release stopping the following grab after one frame. A previous slope check caught a sharp tilt at grade one. After accounting for the horizontal part of the slope, the largest measured step in that run fell from 0.452 to 0.143 times camera distance.

## Local checks

The 163-script check, smoke (8 s), opening (47 s), flow and Markdown links passed. Flow passed in 256 s after the lesson correction. With the extra queued-release and stroke checks it passed in 287 s and printed `SLOW` alongside two other flow runs. After both finished the rerun passed in 260 s. Another Godot job started during the rerun, so the timing comparison remains inconclusive. Godot reported leaked objects, RIDs and a resource still in use at shutdown. No Windows export, native suite, live frame-rate benchmark or new blind playtest was run.

## Integration and limits

- `main.gd` owns input and interrupts a left gesture on camera takeover. `world_hand.gd` accepts `press(at)` only. `tool` is the sculpt action, `lower` shares `raise_m` and `flipped` applies only to resources. Keep sprint 3's brush timing, stroke lifecycle, feedback and `hold(delta)` when integrating. Remove any inverse mapping in its action lookup. Keep the six Land buttons in `ui/toolbox.gd`. Merge the flow stroke checks alongside the brush tests. No simulation, save format or Chronicle progression changes.
- `camera_rig.gd` uses `drag` for mouse and keyboard movement, transports heading and projects close points in camera space. `places_view.gd` publishes accepted shelters with their chunks. If a slope rejects all shelters it tries up to four flatter sites within about 2.45 km in the same district, using the same water, footprint and overlap tests. `society_view.gd`, `travel.gd` and `ui/shell/game_shell.gd` share the visit target. The underlying district, river site and history stay unchanged.
- The locator waits for a nearby, uploaded shelter on a completed visit. This tests mesh availability and distance, not individual pixels. If no footprint fits it stays on the fallback site. The foliage shaders temporarily hide trees in a narrow strip during a held camp approach. Check the transition in other forests. Only Ollauto was visually inspected at street level. The other two camps were checked by projection, upload and picking.
- Initial close captures exposed a script type error, then obscuring trees, rejected shelter footprints and a locator projected offscreen. Two early headless invocations exited without measuring legs due to a frame cap and PowerShell argument splitting. The recorded runs above completed. The first flow run failed two Raise assertions after the test moved off its reference district. Returning the drag to that district before the stroke restored both assertions. Headless Godot also logged resource cleanup warnings at exit.
