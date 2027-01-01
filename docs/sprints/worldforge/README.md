# The Worldforge playtest

[Watch the 19.5-second walkthrough](walkthrough.mp4) from orbit to a basin on seed 42. The game tour uses mouse events for the edits and scripted flights between views. The stills use matched camera poses. Held strokes depend on elapsed time, so the two captures can show different heights.

## What changed at the pointer

| View | Before | After |
| --- | --- | --- |
| Raise, 2,600 km across | [Instructions cover the footprint](before-orbit.jpg) | [Tool, width and height below the ring](after-orbit.jpg) |
| Lower, 160 km across | [Repeated gesture hints](before-continent.jpg) | [Selected direction and elevation](after-continent.jpg) |
| Valley, 8 km across | [Distance to the last sampled point](before-cut.jpg) | [Distance and slope to the release point](after-cut.jpg) |
| Basin, 40 km across | [Another proposed cut over the lake](before-result.jpg) | [Current ground height and lake area](after-result.jpg) |
| Weather over water | [Refusal alongside “Click once”](before-invalid.jpg) | [Reason and settings without a click prompt](after-invalid.jpg) |

## Try it

1. Start a custom planet with the guide on. [Turn the globe](start.jpg) with the right button, zoom to a coast and [choose Raise](lift.jpg). Try a click, a stationary hold and a moving stroke. Each stroke should undo in one step.
2. Skip the guide. On Land, switch between Raise and Lower. Shift-scroll changes size and Ctrl-scroll changes height. Try Move after selecting the largest Raise brush. The capped width should read 5,000 km and shrink with the first downward step.
3. At 20° N, 20° W on seed 42, draw a valley at least 20 km long. Reverse direction over a slope to check the rise and fall. Use Basin, then turn on Water preview and propose another basin. [The forecast](proposal.jpg) waits for Apply. Discard it, then switch to Rainfall and back.
4. Near [the north pole](rest.jpg), right-drag with Raise selected. The target should disappear during navigation and return on release. Left-click to change the terrain. The second tour also visited sea ice at 89.8° S on seed 106.

## Evidence and limits

The [blind playtest follow-ups](../december-29-blind-playtest-plan.md) informed the regression checks. The captures are scripted, with no new blind player session. Drainage readings describe the simulation cell. The fine shoreline can differ from that cell, and thick cloud or bright ice can still hide terrain detail.

On Laconia, two-second stationary samples after the basin edit gave median frame times of 16.86 ms before and 17.02 ms after, with 95th percentiles of 18.48 and 18.11 ms. These short samples exclude the first two timing rows and do not measure descent stalls or establish a speedup.

For a separate state comparison, seed 42 at grid level 6 and climate level 4 received Raise, Lower, Smooth, Roughen, Valley, Basin and Wetter at fixed ticks. Each gesture used twelve 50 ms steps. The baseline and edited game produced identical save bytes (SHA-256 `cf48d0589ca2736c0aad0b84f4d24d31317c073c53251a30373882b6c8616f73`).
