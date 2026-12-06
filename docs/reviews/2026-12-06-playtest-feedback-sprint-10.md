# Playtest feedback: the state after Sprint 10, Dec 6, 2026

Build: `main` at `d9f5621` (Sprint 10, [PR #23](https://github.com/AeroVega/societas/pull/23)). Source: the first playtest by Connie. This records what was seen and asked for. It does not decide the fixes; the design goes into [design-notes.md](../design-notes.md) and the work into [ROADMAP.md](../../ROADMAP.md) once decided.

## Interface and controls

- **Timeline bar width.** The bar at the top is not a fixed width. Its buttons move as the date text changes length. Keep the bar at a fixed width so the buttons stay put.
- **Camera and shaping conflict.** A left click to shape the land also rotates the camera at the same time. The controls for camera azimuth and elevation need rethinking so that shaping and camera movement do not share input.

## Time

- **Fastest speed is too fast.** The top speed is 1 season per second. Connie wants to slow time all the way to 1 second per second, so a player can take in the society that has formed and so that human-scale animations can play.
- **Missing intermediate speeds.** Add several speeds between 1 second per second and 1 season per second.
- **Attention.** Too many notifications pull attention around too quickly. Connie thinks slower time will help, though the notification load is a separate problem to check.

## Map and places

- **"X km from the homeland" is not a name.** Regions are described by distance from the homeland. Regions need names.
- **No orientation.** The game needs a compass that shows north, south, east and west.
- **Minimap scope.** The corner minimap shows the whole planet. It should show the continent around the player's area, at continent scale. Clicking the minimap should jump the view to an area. The minimap is also the first step toward finding places quickly.

## Settlement in a people's region

- **Every hex in a border has a village.** This is too uniform. Connie wants variety inside a people's region: some hexes with villages, some with tiny huts, some with large towns, some with only farmland, and some with nothing.
- **Settlement should follow the land.** The level of settlement should depend on:
  - the resources of the hex,
  - trade,
  - population,
  - how many people the land can support,
  - how attached the people are to that piece of land inside their borders.

## Terrain and objects

- **Floating villages and rivers.** Villages and rivers are sometimes drawn high above the ground.

## Salt (Sprint 10's "lay bare salt")

- **No hint for eligible hexes.** The player cannot see which hexes can receive the salt. Add a visual hint that marks the eligible hexes before the player picks one.

## Open questions

- The notification problem may need its own pass after time controls change. Check which notifications are needed at slow speeds before cutting any.
- The minimap needs a decision on what it shows at continent scale: the land only, or the peoples and their borders too.
