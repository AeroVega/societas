# A reliable journey

**Date:** December 27, 2026. **Source:** `main` at `4999bd70`. **Branch:** `connie/dec27-reliable-journey`. Sprint 3 of [the December 27 plan](december-27-playtest-plan.md), findings 31, 44, 51, 58 and 65. Connie has not played this yet.

Only the camera, travel and the ages' flights changed. The simulation, saves, the ages' timing, chapters and words did not, and the DLL is the one `main` builds.

## What was wrong

**The visit broken off for the red slinkers (65).** Reproduced. A flight shared its way over the ground out by time alone. Broken off high up and sent to an animal seen from 220 m, it made its last kilometres among the hills, moving more than its own viewing distance in a frame. The camera kept only 14 m above the land under it, but the near edge of its picture starts at least 70 m in front of it, so hills were cut open and the emptiness below them showed. On the playtest's own seed, an ordinary visit to the first camps also came to rest that way, its near edge 102 m inside a hill.

![The same flight before (top two rows) and after](a-reliable-journey/visit.jpg)

**The way back.** Back turned the view with an animation of its own. Dragging the land or starting another visit stopped the flight but not the turning, which went on by up to 114° in the test.

**The labels (44, 51).** "On the ground" was said as soon as the flight set off, and stood for a view 320 m away that the wheel could still bring to 115 m.

**The ages (31).** The camera reached the start of each low stretch going the wrong way, ran past it, doubled back and swung round to face its new way at up to 367° a second, leaning 13°.

## What changed

- **Flights** cover the ground at a pace set by their height, so the way is made high up and the camera comes down over the place. One set off in the middle of another takes over its pace instead of stopping dead. If the place turns out to stand elsewhere, the flight bends there.
- **The land stays out of the picture.** The eye rises until the near edge is above the land. On the way to a place, or holding one, the view also tilts up over a hill that would hide it.
- **Going back** is one flight, turning included. Whatever breaks it off ends all of it.
- **The closer button** says "Look closer", then "Down to street level" (or "ground level"), "Going down..." on the way and "At street level" once there. Its tooltip gives distances, and says how much closer the wheel goes.
- **`G`** flies out to the whole planet, says so, and pressed again returns the very view it left. Pressed on the way, it turns round. If the planet was turned meanwhile, it comes down on the land now in the middle.
- **Long flights can be skipped** with `End` (rebindable), or by asking for the same place again on the way. A line says so once.
- **Back** says "..., and your view there" when it also returns the view. The report's Visit button says the same in its tooltip.
- **The ages' flights** come over each place from behind it, turn along one smooth curve and lean 4° at most. **The forest is untouched:** its path is the same throughout, and its turning and lean are the same from the start of its low flight.

## Measured

`--journey-probe` flies the journeys and measures every frame. Old and new scripts ran on the same DLL and copies of the same saves.

| | Before | After |
|---|---|---|
| Visit broken off half way for the animals, seed 566522: near edge over the land, at the least | −40 m | 31 m |
| The same, broken off early: greatest step in a frame, in viewing distances | 1.07 | 0.13 |
| Seed 1, first camps, broken off at 15%: near edge, at the least | −109 m | 142 m |
| The same: line of sight to the place, at rest | 62 m under the hill | 146 m clear |
| Three steep slopes from four sides, down to the wheel's limit: line of sight, at the least | −5 m | 13 m |
| A return broken off goes on turning | 114° | 0° |
| `G` and `G` again: distance against the view left | 25 times | the same |
| Ages, fastest turn seen, seed 566522 / seed 1 (the forest's low flight aside) | 367 / 365° a second | 71 / 88° a second |
| Ages, greatest lean (the forest aside) | 13° | 4.3° |
| The camera's own work a frame, moving | 30 µs | 37 µs |

Films at a fixed step (they show the path, not live smoothness), before on the left: [visit.mp4](a-reliable-journey/visit.mp4), [ages.mp4](a-reliable-journey/ages.mp4) (circling, then the way down to first life).

![The way down to first life before (top two rows) and after](a-reliable-journey/ages.jpg)

## Findings

| Finding | Status |
|---|---|
| 65: visit broken off, clipping | Fixed for the reproduced sequence and the places tried |
| 44, 51: labels and zoom | Fixed: they follow the view and give its distance |
| 51: `G`, long flights | Fixed. Flights are no shorter (3 s at most), but can be skipped |
| 58: what Back returns | Fixed and said on the button |
| 31: the ages' roll, overshoot, direction | Improved and measured. Whether it feels right is Connie's to judge |
| 39: stable controls during a flight | Left to PR 131. The closer button keeps its place; only its words change |

## Limits

- **The playtest's Chronicles save was not found.** No December 27 save on this machine knows Ollauto. The sequence was replayed at Druexesh (`the_varathi`, seed 566522, year 118) and at the first camps of seed 1. The original saves were only copied; their checksums are unchanged.
- When finer land loads under a camera already at rest, the eye can still step up once (22 m in the test). Easing that would show the inside of the hill for a moment.
- Buildings and trees are not part of the clearance, only the land. Red slinkers can stand hidden under a canopy.
- In two of the ages' chapters the heading at the start of the close view differs from before by 4–6°.
- Live smoothness was not benchmarked. The native tests were not run, since no C++ changed.

## Checks

Smoke, opening and script checks pass on the final code, and so does the flow test with its new checks (`game/tests/journey_checks.gd`). The audio test passed before the last two camera adjustments, which it does not touch.

## Fitting in with PR 131

Both change `game_shell.gd`, `place_page.gd` and `flow_test.gd`, in different places; a trial merge had no conflicts. Whichever goes second should run the flow test again. Its guard against presses on a button that has just moved also covers the closer button.

## For Connie to try

1. From a report, press **Visit**, and before you arrive open an animal and press **Go and see them**. Do it early and late, in hilly country. Does the land ever open up, or the flight feel rushed?
2. Press **Back** all the way. Is each view the one you expected, and does the button say enough?
3. Press the closer button twice at a village on a slope. Do its words match what you see? Is "street level" close enough?
4. Press `G`, then `G` again. Then `G`, turn the planet, and `G`. Then `End` during a long flight.
5. Watch the Age of Life from the start. Are the turns calm, is a 4° lean still enough, and is the forest just as you remember it?
