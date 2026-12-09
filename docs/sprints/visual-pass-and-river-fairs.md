# Next ideas: a visual pass and seasonal river fairs

Proposals from playtest feedback after the four merged sprints. The first three are now the [A Believable Landscape](a-believable-landscape-kickoff.md) kickoff. They are ideas to sharpen against the then-current code and `main`, not assignments. The first three are visual and interface fixes that could form one sprint; the fourth is a design idea to explore and not a commitment. Shared requirements (matched captures, the performance bar, truthful motion) are in the [shared direction](README.md#shared-direction-for-future-sprints).

The little people, growing towns and moving trade already make Societas fun to watch. The next pass should make that world more believable and give players more room to decide where to look.

## Enhancements

### 1. Make rivers look like one continuous body of water

The water texture is fine. Make the banks and water meet naturally where a tributary joins the main river, and blend the river mouth into the coast. The current hard ends make connected rivers look like separate blue strips. The water, banks and boat route should agree on where the river is. Keep existing navigation and trade behaviour intact.

**Visual check:** Capture two close-up before-and-after pairs: one actual tributary junction and one river mouth. Match the save, camera angle and zoom, with labels and route overlays off. Look for capped strips, breaks in the banks or a hard edge at the coast. Add a second angle or a short clip following a skiff through the join if a seam could hide in the stills.

### 2. Replace trouble rings with quiet town badges

Remove the rings entirely. Keep small icons above affected towns. The icon should suggest the type of trouble, with the explanation on hover or click. A warning or crisis should not automatically pause or slow time, pull the camera away or select the town. Players can still choose to pause or go look.

**Acceptance check:** Watch one town while a warning and then a crisis happen elsewhere. In both cases, time and camera stay as the player left them. When the player looks at the affected town, its badge is there to inspect. The badge should not depend on the game having paused.

This continues the open question in the [design notes](../design-notes.md#owner-decisions-dec-7-2026) about how trouble is placed and shown. Check what the current warning flow pauses or moves before changing it, and keep the forecast, its cause and the chronicle entries unchanged.

### 3. Keep terrain and foliage readable farther out

Trees and landscape detail fall away too quickly when pulling back. Keep the shape of the land and the coverage of forests clear farther into the regional view. Use cheaper distant foliage and smoother transitions where they help. The goal is a forest that still looks like a forest, rather than keeping every nearby tree model at full detail.

**Visual and performance check:** Record the same slow pullback from a wooded town or dense forest to the regional view before and after. Use the usual graphics preset and track frame times along that path. Watch in particular for the canopy thinning or popping out when the game switches to distant foliage.

## New idea to consider: seasonal river fairs

Once a year, a usually quiet landing could turn into a market day. Boats pull in from downstream, carts arrive from beyond the rapids, and temporary stalls make the landing busy for a short time. Then everyone packs up and the landing goes quiet again. You should be able to see why the fair happens at that spot: it is where river and road traffic meet.

Start with one existing landing. Let a fair happen only when trade and surplus can support it, and reuse the boats, carts and stalls already available. No player button, permanent fair building or separate economy screen. The playtest question is whether you would leave the camera there to see who shows up next year.

Under the design pillar, the fair must follow real state: the boats and carts that arrive are the ones the trade and river-passage rules already send, and a year without surplus has no fair.

This is an idea to explore, not a commitment for the next sprint.
